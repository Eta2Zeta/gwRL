"""Play a whole game of the campaign against a trained network, in the browser.

    .venv/bin/python -m studies.campaign.play

The server holds one game. A person takes one alliance; a network, loaded from
a model export, plays the other two with the C++ search on the CPU. The person
chooses from the same list of legal actions as the network
(`CampaignAdapter.legal_actions`), described in words and map terms by
studies/campaign/action_text.py. Between the person's decisions the server
rolls the dice and plays the network's decisions.

A game is saved as it is played, in its own folder: `moves.jsonl`, the seed
and every action (the move log `tools/replay_game_moves.py` reads), and
`steps.jsonl`, the events as the Campaign Observatory draws them. A game can
be closed and resumed from them. At its end the server writes `replay.json`,
which the Observatory opens, and the final scores into the move log and
`game.json`. Nothing here trains a network.

The server listens on 127.0.0.1 only, serves fixed assets and its own games,
and never uses the GPU.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import secrets
import sys
import threading
import time
from collections import Counter
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any
from urllib.parse import parse_qs, unquote, urlsplit

from studies.shared.file_replace import replace_file
from studies.shared.multiplayer_mcts import PLAYERS, MctsConfig
from .action_text import GROUPS, PHASES, ActionText, decision_prompt, decision_title, listed
from .curriculum import ROOT, compatibility, make_env, task_manifest
from .replay import SCHEMA as REPLAY_SCHEMA, apply_changes, digest, new_replay, snapshot, state_changes
from .viewer import ASSETS, BOARD_ART

GAME_SCHEMA = "campaign-human-game-v1"
MOVES_SCHEMA = "campaign-game-moves-v1"  # learning.MOVES_SCHEMA, read by tools/replay_game_moves.py
DEFAULT_GAMES = ROOT / "studies/campaign/runs/human-games"
RUNS = ROOT / "studies/campaign/runs"
SIMULATIONS = 150
# No depth limit and the training runs' exploration constant: the network searches as in the fast
# searches of self-play (design document, section 7.1), without exploration noise.
MAX_DEPTH = 100000
C_PUCT = 1.5
ROUNDS = 11
# How many manual actions of the person can be taken back in a row.
UNDO_DEPTH = 24
# The moves of one order to attack a land zone: the zone, then how many of each group of units go
# (src/zone_orders.cpp). A person gives the whole order at once (`PlayGame.attack`).
ATTACK_PARTS = ("attack_zone", "attack_send")
# The notes say how much there is to choose: the network's decisions with two or more legal
# actions in the games of docs/archive/records/play_server_2026_12_02.md, 726 and 818 as the
# Axis, 130 and 135 as the Allies, 98 and 77 as the Comintern.
ALLIANCES = {
    "axis": {"name": "Axis", "nations": "Japan, and Dadao if Japan wins over a warlord",
             "note": "The strongest side at the start and the most to do: about 750 choices a game, as the network plays it."},
    "allies": {"name": "Allies", "nations": "the KMT, and the warlords that join it",
               "note": "About 130 choices a game, as the network plays it."},
    "comintern": {"name": "Comintern", "nations": "the CCP and Mongolia",
                  "note": "The smallest side: about 90 choices a game, as the network plays it."},
}
STATIC = {"/style.css": ("style.css", "text/css; charset=utf-8"),
          "/play.css": ("play.css", "text/css; charset=utf-8"),
          "/app.js": ("app.js", "text/javascript; charset=utf-8"),
          "/model.js": ("model.js", "text/javascript; charset=utf-8"),
          "/map-layout.js": ("map-layout.js", "text/javascript; charset=utf-8"),
          "/play.js": ("play.js", "text/javascript; charset=utf-8"),
          "/play-model.js": ("play-model.js", "text/javascript; charset=utf-8")}
PAGES = {"/": "play.html", "/index.html": "play.html", "/play.html": "play.html", "/observatory": "index.html"}


def _json_bytes(value: Any) -> bytes:
    return json.dumps(value, ensure_ascii=False, separators=(",", ":"), allow_nan=False).encode()


def _write_json(path: Path, value: Any) -> None:
    """Replace a small JSON file atomically."""
    temporary = path.with_name(f".{path.name}.{os.getpid()}.tmp")
    temporary.write_text(json.dumps(value, indent=1, sort_keys=True, allow_nan=False) + "\n", encoding="utf-8")
    replace_file(temporary, path)


def code_version() -> dict[str, Any]:
    """Which code is playing: the commit, if git knows it, and a digest of the
    sources a training run fingerprints (`source_hashes` in studies/campaign/run.py)."""
    import subprocess
    from .run import source_hashes
    try:
        commit = subprocess.run(["git", "rev-parse", "HEAD"], cwd=ROOT, capture_output=True, text=True,
                                timeout=10).stdout.strip() or None
    except (OSError, subprocess.SubprocessError):
        commit = None
    return {"commit": commit, "sources_sha256": digest(source_hashes())}


def _raw(event: dict[str, Any]) -> dict[str, Any]:
    """The engine's action of a recorded event, empty for a roll of the dice or a pass."""
    return (event.get("action") or {}).get("action") or {}


def search_seed(game_seed: int, move: int) -> int:
    """The seed of the search at a game's move: the same on a resume as in the first play."""
    return int.from_bytes(hashlib.sha256(f"campaign-play-search:{game_seed}:{move}".encode()).digest()[:8], "big")


# Model exports ---------------------------------------------------------------------


def export_header(path: Path) -> dict[str, Any]:
    """What a model export says about itself, without reading its weights."""
    import torch
    value = torch.load(path, map_location="cpu", weights_only=False, mmap=True)
    if not isinstance(value, dict) or "model_config" not in value or "compatibility" not in value:
        raise ValueError(f"Not a campaign model export: {path}")
    return {"generation": value.get("generation"), "model_config": dict(value["model_config"]),
            "networks": value.get("config", {}).get("networks", "three"),
            "network_input": value["compatibility"].get("network_input")}


def find_exports(given: list[Path], *, limit: int = 30) -> list[Path]:
    """The model exports to offer: those given, files or folders, or else the
    newest under the run folders, newest first."""
    found: list[Path] = []
    for path in given:
        path = path.resolve()
        found.extend(sorted(path.glob("*.pt")) if path.is_dir() else [path])
    if not given and RUNS.is_dir():
        for pattern in ("*/models/generation-*.pt", "*/*/models/generation-*.pt", "*/*/*/models/generation-*.pt"):
            found.extend(RUNS.glob(pattern))
    unique = {path: path.stat().st_mtime for path in found if path.is_file()}
    return sorted(unique, key=lambda path: (-unique[path], str(path)))[:limit]


def load_network(path: Path, layout: str) -> dict[str, Any]:
    """A model export's network on the CPU, ready for the search.

    An export loads when its network reads the zone encoding this engine
    writes (`layout`), whatever sources wrote the export
    (`load_opponent_export` in studies/campaign/model_export.py).
    """
    import torch
    from .model_export import load_opponent_export
    from .neural import CampaignModelConfig, NeuralEvaluator, alliance_networks, distinct_networks, load_alliance_weights

    header = export_header(path)
    if header["network_input"] != layout:
        raise ValueError(f"{path.name} was trained on another network input ({header['network_input']}); "
                         f"this engine writes {layout}")
    export = load_opponent_export(path, model_config=header["model_config"], networks=header["networks"],
                                  layout_version=layout)
    with torch.random.fork_rng(devices=[]):
        models = alliance_networks(CampaignModelConfig(**header["model_config"]), header["networks"])
    load_alliance_weights(models, export["weights"])
    for model in distinct_networks(models):
        model.eval()
    return {"evaluator": NeuralEvaluator(models, version=export["version"]),
            "info": {"path": str(path), "generation": export["generation"], "version": export["version"],
                     "model_versions": export["model_versions"], "model_config": header["model_config"],
                     "networks": header["networks"]}}


def export_label(path: Path) -> str:
    try:
        relative = path.resolve().relative_to(RUNS)
        parts = [part for part in relative.parts[:-1] if part not in {"models", "run"}]
        return " / ".join([*parts, path.stem])
    except ValueError:
        return str(path)


# One game ------------------------------------------------------------------------------


class PlayGame:
    """One game between a person and a network, with its saved files.

    Everything but the search itself runs with `self.changed` held; a search
    runs without it, while the game waits in status "network".
    """

    def __init__(self, folder: Path, record: dict[str, Any], evaluator: Any):
        from .native_search import SearchTree
        self.folder, self.record, self.evaluator = folder, record, evaluator
        self.human = record["human"]
        self.seed = int(record["seed"])
        self.simulations = int(record["search"]["simulations"])
        self.changed = threading.Condition(threading.RLock())
        self.version = 0
        self.status = "starting"
        self.thinking: dict[str, Any] | None = None
        self.error: str | None = None
        self.result: dict[str, Any] | None = record.get("result")
        self.env = make_env(self.seed, calendar_rounds=record["calendar_rounds"])
        self.text = ActionText(self.env.context())
        self.tree = SearchTree()
        self.steps: list[bytes] = []
        self.header = b""
        self.frame: dict[str, Any] = {}
        self.last_search: dict[str, Any] | None = None
        self._decision: dict[str, Any] | None = None
        self._undo: list[dict[str, Any]] = []
        # The game as it stood after the last roll of the dice or action of the network other than a
        # pass, by number of events, from which any of the person's moves since can be taken back.
        self._base: tuple[int, Any] = (0, self.env.clone())
        # How many times the middle of the game was written anew, as when a move there is taken back,
        # and the first event each time changed: a page that has seen another history reads on from there.
        self.history = 0
        self._rewritten: list[int] = []
        # How many more of each group are to join the attack being ordered, where a roll of the dice or
        # another decision came between.
        self._wanted: dict[str, int] = {}
        self._stop = False
        self._worker: threading.Thread | None = None
        self._moves = None
        self._steps = None

    # Starting and resuming ----------------------------------------------------------

    @classmethod
    def start(cls, folder: Path, *, seed: int, human: str, network: dict[str, Any], simulations: int,
              calendar_rounds: int = ROUNDS) -> PlayGame:
        if human not in PLAYERS:
            raise ValueError("Choose the Axis, the Allies or the Comintern")
        if type(seed) is not int or not 0 <= seed < 2 ** 63:
            raise ValueError("A game's seed is a whole number from 0 to 2^63 - 1")
        if type(simulations) is not int or not 1 <= simulations <= 20000:
            raise ValueError("Simulations a decision must be between 1 and 20,000")
        folder.mkdir(parents=True, exist_ok=False)
        template = make_env(seed, calendar_rounds=calendar_rounds)
        record = {"schema": GAME_SCHEMA, "id": folder.name, "seed": str(seed), "calendar_rounds": calendar_rounds,
                  "human": human, "model": network["info"],
                  "search": {"simulations": simulations, "max_depth": MAX_DEPTH, "c_puct": C_PUCT,
                             "count_reused_visits": True, "root_noise": False, "move": "most visited action",
                             "device": "cpu"},
                  "settings": {"auto_pass": False, "auto_forced": True},
                  "compatibility": compatibility(template), "code": code_version(),
                  "started": datetime.now().isoformat(timespec="seconds"),
                  "status": "in_play", "transitions": 0, "result": None}
        game = cls(folder, record, network["evaluator"])
        env = game.env
        seat = ALLIANCES[human]["name"]
        replay = new_replay(env, {
            "title": f"You as the {seat} against network generation {network['info']['generation']} · seed {seed}",
            "origin": "game against a person", "seed": seed, "horizon_rounds": calendar_rounds,
            "policy": f"A person plays the {seat}; a network plays the other two alliances with {simulations} "
                      "simulations a decision, no exploration noise, the most visited action",
            "human": human, "game": folder.name, "model": network["info"], "search": record["search"],
            "task": task_manifest(env), "terminal": False, "live": True, "live_status": "active",
            "scope": "The actual game. Search details are recorded for the network's decisions only, and list "
                     "the actions its search visited."})
        del replay["steps"]
        game.header = _json_bytes(replay)
        game.frame = replay["initial"]
        (folder / "steps.jsonl").write_bytes(game.header + b"\n")
        first = {"schema": MOVES_SCHEMA, "root": 0, "seed": seed, "calendar_rounds": calendar_rounds,
                 "human": human, "game": folder.name, "models": network["info"]["path"],
                 "network": network["info"]["version"], "generation": network["info"]["generation"],
                 "search": record["search"], "compatibility": record["compatibility"], "code": record["code"],
                 "started": record["started"]}
        (folder / "moves.jsonl").write_bytes(_json_bytes(first) + b"\n")
        _write_json(folder / "game.json", record)
        game._open()
        return game

    @classmethod
    def resume(cls, folder: Path, network: dict[str, Any]) -> PlayGame:
        """A saved game, rebuilt from its seed and its move log."""
        record = json.loads((folder / "game.json").read_text(encoding="utf-8"))
        if record.get("schema") != GAME_SCHEMA:
            raise ValueError(f"{folder.name} is not a saved game")
        game = cls(folder, record, network["evaluator"])
        move_lines = (folder / "moves.jsonl").read_bytes().split(b"\n")
        step_lines = (folder / "steps.jsonl").read_bytes().split(b"\n")
        first = json.loads(move_lines[0])
        if first.get("schema") != MOVES_SCHEMA or int(first["seed"]) != game.seed:
            raise ValueError(f"{folder.name} has a move log of another game")
        game.header = step_lines[0]
        steps = []
        for line in step_lines[1:]:
            try:
                json.loads(line)
            except ValueError:
                break  # The last line was cut short as the server stopped.
            steps.append(line)
        # A transition counts once its move line and its step line are both whole.
        kept, moves, pending = [move_lines[0]], [], []
        for line in move_lines[1:]:
            try:
                move = json.loads(line)
            except ValueError:
                break
            if move.get("kind") == "result":
                continue
            pending.append(line)
            if move.get("kind") in ("chance", "action"):
                if len(moves) == len(steps):
                    break
                moves.append(move)
                kept.extend(pending)
                pending = []
        steps = steps[:len(moves)]
        env = game.env
        # Moves since the last roll of the dice or action of the network other than a pass can be taken back.
        last = max((number + 1 for number, move in enumerate(moves) if move["kind"] == "chance"
                    or (move.get("by") == "network" and ":pass:" not in move["action"])), default=0)
        for number, move in enumerate(moves):
            if number == last:
                game._base = (last, env.clone())
            if move["kind"] == "chance":
                env.resolve_chance()
            else:
                offered = {action.id: action for action in env.legal_actions()}
                if move["action"] not in offered:
                    raise ValueError(f"{folder.name}: move {move['move']} of its log is not legal under this engine")
                env.apply_action(offered[move["action"]])
        if last == len(moves):
            game._base = (last, env.clone())
        game.steps = steps
        game.frame = snapshot(env)
        if steps:
            last = json.loads(steps[-1])
            if last["verification"]["after"] != env.planning_key():
                raise ValueError(f"{folder.name}: its move log and its recorded events lead to different states")
        (folder / "moves.jsonl.tmp").write_bytes(b"".join(line + b"\n" for line in kept))
        replace_file(folder / "moves.jsonl.tmp", folder / "moves.jsonl")
        (folder / "steps.jsonl.tmp").write_bytes(b"".join(line + b"\n" for line in [game.header, *steps]))
        replace_file(folder / "steps.jsonl.tmp", folder / "steps.jsonl")
        record.update(status="in_play", result=None, model=network["info"])
        game.result = None
        game._open()
        return game

    def _open(self) -> None:
        self._moves = (self.folder / "moves.jsonl").open("r+b")
        self._moves.seek(0, os.SEEK_END)
        self._steps = (self.folder / "steps.jsonl").open("r+b")
        self._steps.seek(0, os.SEEK_END)

    def run(self) -> None:
        """Play on in a thread of its own until the person must choose or the game ends."""
        with self.changed:
            if self._worker is not None and self._worker.is_alive():
                return
            self._worker = threading.Thread(target=self._work, name=f"play-{self.folder.name}", daemon=True)
            self._worker.start()

    def close(self) -> None:
        with self.changed:
            self._stop = True
            self.changed.notify_all()
            worker = self._worker
        if worker is not None and worker is not threading.current_thread():
            worker.join(120)
        with self.changed:
            for handle in (self._moves, self._steps):
                if handle is not None:
                    handle.close()
            self._moves = self._steps = None

    # Playing --------------------------------------------------------------------------

    def _bump(self) -> None:
        self.version += 1
        self.changed.notify_all()

    def _work(self) -> None:
        from .native_search import search_decision
        try:
            while True:
                with self.changed:
                    if self._stop:
                        return
                    env = self.env
                    if env.is_terminal():
                        self._finish()
                        return
                    kind = env.decision_kind()
                    if kind == "chance":
                        self._transition(None, by="dice")
                        self._undo.clear()
                        self._base = (len(self.steps), env.clone())
                        continue
                    owner = env.current_decision_player()
                    actions = env.legal_actions()
                    if owner not in PLAYERS or not actions:
                        raise RuntimeError("The game has not ended, and no alliance has a legal action")
                    if owner == self.human:
                        automatic = self._automatic(kind, actions)
                        if automatic is None:
                            self.status, self.thinking = "human", None
                            self._bump()
                            return
                        self._transition(automatic, by="human", automatic=True)
                        continue
                    self.status = "network"
                    self.thinking = {"player": owner, "kind": kind, "nation": self.frame.get("current_nation"),
                                     "actions": len(actions)}
                    self._bump()
                    move = len(self.steps)
                    config = MctsConfig(simulations=self.simulations, max_depth=MAX_DEPTH, c_puct=C_PUCT,
                                        seed=search_seed(self.seed, move), mode="multiplayer",
                                        count_reused_visits=True)
                    line = {"move": move, "kind": "search", "search_seed": config.seed, "tree": self.tree.size,
                            "simulations": config.simulations, "root_noise": False, "count_reused_visits": True,
                            "max_depth": MAX_DEPTH, "simulations_per_request": 1}
                    self._moves.write(_json_bytes(line) + b"\n")
                    self._moves.flush()
                began = time.perf_counter()
                result = search_decision(env, self.evaluator, config, add_root_noise=False, tree=self.tree)
                seconds = time.perf_counter() - began
                with self.changed:
                    if self._stop:
                        return
                    chosen = result.best_action()
                    record = self._search_record(result, chosen, config)
                    record["seconds"] = round(seconds, 3)
                    self._transition(chosen, by="network", search=record)
                    if chosen.kind != "pass_interrupt":
                        self._undo.clear()
                        self._base = (len(self.steps), self.env.clone())
        except Exception as error:  # The game stays saved up to its last whole action.
            with self.changed:
                self.status, self.thinking = "failed", None
                self.error = f"{type(error).__name__}: {error}"
                self.record.update(status="failed", error=self.error, transitions=len(self.steps))
                _write_json(self.folder / "game.json", self.record)
                self._bump()

    def _automatic(self, kind: str, actions: list[Any]) -> Any:
        """The action played for the person without asking, or None: a pass on
        a declaration offer they asked not to be shown, or their only legal action."""
        settings = self.record["settings"]
        if kind == "declaration_offer" and settings.get("auto_pass"):
            offered = [action for action in actions if action.kind != "pass_interrupt"]
            # An offer of anything but declarations of war is still shown.
            if all((action.raw or {}).get("kind") == "politics_declare_war" for action in offered):
                return next(action for action in actions if action.kind == "pass_interrupt")
        if len(actions) == 1 and settings.get("auto_forced"):
            return actions[0]
        return None

    def _search_record(self, result: Any, chosen: Any, config: MctsConfig) -> dict[str, Any]:
        """What the Observatory shows of a search: its values and the actions it visited."""
        state = self.frame
        actions = []
        for index, action in enumerate(result.actions):
            if not result.visit_counts[index] and action.id != chosen.id:
                continue
            features = action.features()
            raw = features.get("action") or {}
            values = result.action_values[index]
            actions.append({"id": action.id, "label": self.text.describe(features, state)["label"],
                            "kind": raw.get("kind", features["kind"]), "parameters": raw.get("parameters", {}),
                            "visits": result.visit_counts[index], "prior": result.priors[index],
                            "policy": result.policy[index], "values": None if values is None else list(values)})
        searched = result.values is not None
        record = {"actions": actions, "values": list(result.values) if searched else None,
                  "simulations": config.simulations if searched else 0, "depth_cap": config.max_depth,
                  "legal_actions": len(result.actions), "reused_tree": bool(result.reused_root)}
        if searched:
            self.last_search = {"move": len(self.steps), "player": result.player, "values": record["values"]}
        return record

    def _transition(self, action: Any, *, by: str, search: dict[str, Any] | None = None,
                    automatic: bool = False) -> None:
        """Apply one action, or roll the waiting dice, and save it."""
        env, before = self.env, self.frame
        owner = env.current_decision_player()
        key = env.planning_key()
        number = len(self.steps)
        part: dict[str, Any] = {}
        if action is None:
            history = env.raw.history_size()
            env.resolve_chance()
            events = env.raw.history_since(history)
            features, summary, nation = None, "Resolve dice", before.get("current_nation")
            move = {"move": number, "kind": "chance"}
        else:
            features = action.features()
            raw = features.get("action") or {}
            label = self.text.describe(features, before)["label"]
            if raw.get("kind") == "attack_send":
                # Which group of units it is about, and those that go in words.
                part = {"group": env.raw.zone_orders()[0]["groups"][0]["name"],
                        "sent": self.text.sent(raw["parameters"], before)}
            env.apply_action(action)
            nation = raw.get("nation") or before.get("current_nation")
            actor = self.text.the_nation(raw["nation"], capital=True) if raw.get("nation") \
                else self.text.the_nation(owner, capital=True)
            summary = label if label.startswith(actor) else f"{actor} · {label}"
            move = {"move": number, "kind": "action", "action": action.id, "player": owner, "by": by}
            if automatic:
                move["automatic"] = True
            if by == "network":
                move["network"] = self.record["model"]["version"]
        after = snapshot(env)
        changes = state_changes(before, after)
        if apply_changes(before, changes) != after:
            raise RuntimeError("The recorded changes of an event do not rebuild the state after it")
        step = {"index": number, "kind": "chance" if action is None else "action", "actor": owner, "nation": nation,
                "action": features, "summary": summary, "clock": before["clock"], "changes": changes,
                "search": search, "by": by, **part,
                "verification": {"before": key, "after": env.planning_key(), "kind": "planning"}}
        if automatic:
            step["automatic"] = True
        if action is None:
            step["chance"] = {"request": before.get("chance"), "events": events}
            outcome = self._roll_outcome(before.get("chance") or {}, before, after)
            if outcome:
                step["outcome"] = outcome
        effects = self._losses(before, after)
        if effects:
            step["effects"] = effects
        line = _json_bytes(step)
        self._moves.write(_json_bytes(move) + b"\n")
        self._moves.flush()
        self._steps.write(line + b"\n")
        self._steps.flush()
        self.steps.append(line)
        self.frame = after
        self._decision = None
        self._bump()

    def _losses(self, before: dict[str, Any], after: dict[str, Any]) -> list[str]:
        """The units an event removed from the game, in words, by owner, type and zone."""
        gone = Counter((unit.get("owner"), unit.get("type"), unit.get("zone"))
                       for identity, unit in before["units"].items()
                       if identity not in after["units"] and not identity.startswith("ship_crew_"))
        def amount(count: int, name: str) -> str:
            return f"{count} {name}" if count > 1 else f"{'an' if name[:1] in 'AEIOU' else 'a'} {name}"

        return [f"{self.text.the_nation(owner, capital=True)} loses "
                f"{amount(count, self.text.unit_type(kind))} in {self.text.zone(zone)}"
                for (owner, kind, zone), count in sorted(gone.items(), key=str)]

    @staticmethod
    def _roll_outcome(request: dict[str, Any], before: dict[str, Any], after: dict[str, Any]) -> str | None:
        """Whether a roll outside a battle succeeded, read from what it changed."""
        purpose, nation = str(request.get("purpose", "")), request.get("nation")
        if purpose == "recruitment_roll":
            chose = any(decision.get("kind") == "recruitment_choice" for decision in after.get("decisions") or [])
            return "the roll succeeded" if chose else "the roll failed"
        if purpose == "influence_roll":
            joined = [name for name, record in after["nations"].items()
                      if (record.get("game_flags") or {}).get("incorporated")
                      and not ((before["nations"].get(name) or {}).get("game_flags") or {}).get("incorporated")]
            return "the warlord joins a side" if joined else "the roll failed"
        if purpose.startswith("economy_research:"):
            technology = purpose.partition(":")[2]
            stage = lambda state: ((state["nations"].get(nation) or {}).get("technology_stages") or {}).get(technology, 0)
            if stage(after) == stage(before):
                return "the research failed"
            reached = "the technology is complete" if stage(after) >= 4 else f"stage {stage(after)} of 4 reached"
            return f"the research succeeded: {reached}"
        return None

    def act(self, action_id: str, position: int) -> None:
        """Play the person's chosen action. `position` is the number of events the
        person had seen, so a choice made for an earlier state is refused."""
        with self.changed:
            if self.status != "human":
                raise ValueError("It is not your decision")
            if position != len(self.steps):
                raise ValueError("The game has moved on since that list of actions was shown")
            action = next((action for action in self.env.legal_actions() if action.id == action_id), None)
            if action is None:
                raise ValueError("That action is not legal now")
            self._remember()
            self._wanted = {}
            self.status = "network"
            self._transition(action, by="human")
        self.run()

    def _remember(self, first: int | None = None) -> None:
        """Note the game as it stands, for `undo`. With `first`, the game is about to be written anew
        from that event on, and what is written over is kept too."""
        first = len(self.steps) if first is None else first
        steps = self.steps[first:]
        moves = (self.folder / "moves.jsonl").read_bytes()[self._places(first)[0]:] if steps else b""
        self._undo.append({"env": self.env.clone(), "frame": self.frame, "first": first, "steps": steps,
                           "moves": moves, "last_search": self.last_search})
        del self._undo[:-UNDO_DEPTH]

    def undo(self) -> None:
        """Take back the person's last action, while nothing but passes on
        declaration offers and their own forced moves have followed it."""
        with self.changed:
            if self.status != "human" or not self._undo:
                raise ValueError("There is nothing to take back: dice were rolled or the network has acted")
            saved = self._undo.pop()
            self._cut(saved["first"])
            self.env, self.frame = saved["env"], saved["frame"]
            if saved["steps"]:  # The action had written the game anew from here on.
                self._moves.write(saved["moves"])
                self._steps.write(b"".join(line + b"\n" for line in saved["steps"]))
                for handle in (self._moves, self._steps):
                    handle.flush()
                self.steps += saved["steps"]
                self._note_rewrite(saved["first"])
            self.last_search = saved["last_search"]
            self._wanted = {}
            self._decision = None
            self.status = "network"
            self._bump()
        self.run()

    # Taking back any move ---------------------------------------------------------------------

    @staticmethod
    def _orders(events: list[dict[str, Any]]) -> list[list[dict[str, Any]]]:
        """The person's own moves among `events`, as orders: a move that opens a decision of its own, such
        as the start of a fleet order or an attack on a zone, with the moves that answer it, the fleet's
        ships and its route or the units that attack. Moves played for the person and the network's passes
        are not orders: they are made again where the game asks for them."""
        orders: list[list[dict[str, Any]]] = []
        for event in events:
            if event.get("kind") != "action" or event.get("by") != "human":
                continue
            raw = _raw(event)
            sends = raw.get("kind") == "attack_send"
            if event.get("automatic") and not sends:
                continue
            part = _raw(orders[-1][0]).get("kind") in ATTACK_PARTS if sends and orders else \
                bool(raw.get("decision")) and (event.get("action") or {}).get("kind") == "play" and bool(orders)
            if part:
                orders[-1].append(event)
            else:
                orders.append([event])
        return orders

    @staticmethod
    def _numbers(order: list[dict[str, Any]]) -> dict[str, int]:
        """How many units of each group an order to attack sends, by the group's name."""
        numbers = Counter()
        for event in order:
            if event.get("group"):
                numbers[event["group"]] += _raw(event)["parameters"]["count"]
        return dict(+numbers)

    @staticmethod
    def _identity(features: dict[str, Any]) -> str:
        """What an action does, without the number the engine gives the fleet order it is part of
        (`plan`): that number moves when an earlier fleet order is taken back."""
        raw = features.get("action") or {}
        parameters = {key: value for key, value in (raw.get("parameters") or {}).items() if key != "plan"}
        return json.dumps([features.get("kind"), features.get("player"), raw.get("kind"), raw.get("nation"),
                           parameters], sort_keys=True, separators=(",", ":"))

    def _again(self, actions: list[Any], event: dict[str, Any]) -> Any:
        """The legal action that makes the saved move `event` again, or None: the action of the same
        id, or else one that does the same in another fleet order's number."""
        recorded = event.get("action") or {}
        found = next((action for action in actions if action.id == recorded.get("id")), None)
        if found is None:
            wanted = self._identity(recorded)
            found = next((action for action in actions if self._identity(action.features()) == wanted), None)
        return found

    def _replay_order(self, env: Any, order: list[dict[str, Any]], played: list[tuple[str, bool]]) -> str:
        """Make the moves of one order again on `env`, with the moves the game plays for the person on the
        way, such as passes on declaration offers. "kept" when every move fits; "dropped" when one does
        not; "stopped" when the game reaches a roll of the dice or a decision that is not the person's."""
        if _raw(order[0]).get("kind") in ATTACK_PARTS:
            # The same numbers of the same units, whichever others are at hand now.
            nation, zone = _raw(order[0])["nation"], _raw(order[0])["parameters"]["zone"]
            while env.decision_kind() != "combat_movement":
                if env.is_terminal() or env.decision_kind() == "chance" or env.current_decision_player() != self.human:
                    return "stopped"
                automatic = self._automatic(env.decision_kind(), env.legal_actions())
                if automatic is None:
                    return "dropped"
                env.apply_action(automatic)
                played.append((automatic.id, True))
            try:
                return "stopped" if self._give_attack(env, nation, zone, self._numbers(order), played) else "kept"
            except ValueError:
                return "dropped"
        for event in order:
            while True:
                if env.is_terminal() or env.decision_kind() == "chance" or env.current_decision_player() != self.human:
                    return "stopped"
                actions = env.legal_actions()
                action = self._again(actions, event)
                if action is not None:
                    env.apply_action(action)
                    played.append((action.id, False))
                    break
                automatic = self._automatic(env.decision_kind(), actions)
                if automatic is None:
                    return "dropped"
                env.apply_action(automatic)
                played.append((automatic.id, True))
        return "kept"

    def _said(self, orders: list[list[dict[str, Any]]]) -> list[str]:
        """The moves of `orders` as the turn's list says them: without the nation at the head, and an
        attack in one sentence."""
        said = []
        for order in orders:
            if _raw(order[0]).get("kind") in ATTACK_PARTS:
                zone = self.text.zone(_raw(order[0])["parameters"]["zone"])
                said.append(f"Attack {zone} with {listed([event['sent'] for event in order if event.get('sent')])}")
            else:
                said += [re.sub(r"^(The )?[^·:]{1,24} · ", "", str(event.get("summary") or "")) for event in order]
        return said

    # Attacks ------------------------------------------------------------------------------------

    def _give_attack(self, env: Any, nation: str, zone: str, send: dict[str, int],
                     played: list[tuple[str, bool]]) -> dict[str, int]:
        """Order an attack on `env`: the zone, or the rest of an order already open, and as many units of
        each group as `send` says by the group's name (`zone_orders`). The moves go to `played`. Returns
        what is still to be sent where a roll of the dice or another decision comes first; raises
        ValueError, with the reason for a person, where not every unit can go."""
        left = {name: count for name, count in send.items() if count}
        offers = env.raw.zone_orders()
        offer = next((offer for offer in offers if (offer["nation"], offer["zone"]) == (nation, zone)), None)
        if offer is None:
            raise ValueError(f"{self.text.zone(zone)} cannot be attacked now")
        names = {group["name"]: group for group in offer["groups"]}
        if not offer["open"]:
            if not left:
                raise ValueError("Send at least one unit")
            order = next((action for action in env.legal_actions() if (action.raw or {}).get("kind") == "attack_zone"
                          and action.raw["nation"] == nation and action.raw["parameters"]["zone"] == zone), None)
            if order is not None:
                env.apply_action(order)
                played.append((order.id, False))
        while env.decision_kind() == "combat_movement":
            sends = {action.raw["parameters"]["count"]: action for action in env.legal_actions()
                     if (action.raw or {}).get("kind") == "attack_send"}
            if not sends:
                break
            group = env.raw.zone_orders()[0]["groups"][0]
            names.setdefault(group["name"], group)
            wanted = left.pop(group["name"], 0)
            count = min(wanted, max(sends))
            if count not in sends:
                raise ValueError("Send at least one unit")
            env.apply_action(sends[count])
            played.append((sends[count].id, False))
            if count < wanted:  # Only the first can go before others decide, or fewer than were asked for.
                left[group["name"]] = wanted - count
        if left and env.decision_kind() != "combat_movement" \
                and env.observation()["state"]["action_interface"]["order"] is not None:
            return left
        if left:
            stay = [self.text.sent({**names[name]["order"]["parameters"], "count": count}, self.frame)
                    if name in names else f"{count} units" for name, count in left.items()]
            raise ValueError(f"Not every unit can go to {self.text.zone(zone)}. Left over: {listed(stay)}."
                             + (" Aircraft can only support this attack: a land unit has to go too."
                                if any((names.get(name) or {}).get("later") for name in left) else ""))
        return {}

    def attack(self, nation: str, zone: str, send: dict[str, int], position: int, *,
               sure: bool = False) -> dict[str, Any] | None:
        """Order an attack of `nation` on a land zone at once: as many units of each group as `send` says,
        by the names `decision` gives the groups; the rest of an attack where one is being ordered. An
        attack of this turn on the zone that left some of these units at home is given anew with them, in
        its place. Returns None, or, where that would undo other moves and the person is not yet `sure`,
        what would be taken back, in the form of `take_back`."""
        with self.changed:
            if self.status != "human":
                raise ValueError("It is not your decision")
            if position != len(self.steps):
                raise ValueError("The game has moved on since that list of actions was shown")
            if self.env.decision_kind() != "combat_movement":
                raise ValueError("Attacks are ordered in Combat Movement")
            offer = next((offer for offer in self.env.raw.zone_orders()
                          if (offer["nation"], offer["zone"]) == (nation, zone)), None)
            home = {group["name"] for group in offer["groups"] if group["held"]} if offer else set()
            joining = {name: count for name, count in send.items() if name in home and count}
            others = {name: count for name, count in send.items() if name not in joining}
            if not joining:
                played: list[tuple[str, bool]] = []
                left = self._give_attack(self.env.clone(), nation, zone, others, played)
                self._remember()
            else:
                orders = self._orders([json.loads(line) for line in self.steps[self._base[0]:]])
                earlier = next((order for order in reversed(orders) if _raw(order[0]).get("kind") in ATTACK_PARTS
                                and (_raw(order[0])["nation"], _raw(order[0])["parameters"]["zone"]) == (nation, zone)),
                               None)
                if earlier is None:
                    raise ValueError(f"No more units can go to {self.text.zone(zone)}")
                whole = dict(Counter(self._numbers(earlier)) + Counter(joining))
                anew = self._anew({earlier[0]["index"]}, instead=(nation, zone, whole),
                                  after=(nation, zone, others) if any(others.values()) else None)
                if (anew["dropped"] or anew["unplayed"]) and not sure:
                    return self._plan(anew)
                played, left = anew["played"], anew["left"]
                self._remember(anew["first"])
                self._begin_again(anew)
            self.status = "network"
            for action_id, automatic in played:
                self._transition(next(action for action in self.env.legal_actions() if action.id == action_id),
                                 by="human", automatic=automatic)
            self._wanted = left
        self.run()
        return None

    def _anew(self, chosen: set[int], *, instead: tuple[str, str, dict[str, int]] | None = None,
              after: tuple[str, str, dict[str, int]] | None = None) -> dict[str, Any]:
        """The person's moves since the last of those rolls of the dice or actions of the network that
        `_base` follows, played again on a copy of the game without the orders that hold the events
        `chosen`: up to the "first" of them, "env"; with the attack `instead` in its place, then the
        person's later orders while they fit, then the attack `after`, the moves "played". An order whose
        moves no longer all fit is left out whole, so that no fleet order is left half given. "taken",
        "kept", "dropped" and "unplayed" hold the orders, "left" what `_give_attack` returns."""
        start, base = self._base
        events = [json.loads(line) for line in self.steps[start:]]
        orders = self._orders(events)
        taken = [order for order in orders if chosen & {event["index"] for event in order}]
        if not chosen or chosen - {event["index"] for order in taken for event in order}:
            raise ValueError("Only your own moves since the last roll of the dice or move of the network can be "
                             "taken back")
        first = taken[0][0]["index"]
        env = base.clone()
        for event in events:
            if event["index"] >= first:
                break
            env.apply_action(next(action for action in env.legal_actions() if action.id == event["action"]["id"]))
        result: dict[str, Any] = {"first": first, "env": env.clone(), "taken": taken, "kept": [], "dropped": [],
                                  "unplayed": [], "left": {}}
        played: list[tuple[str, bool]] = []
        if instead is not None:
            result["left"] = self._give_attack(env, *instead, played)
        for order in (order for order in orders if order[0]["index"] > first and order not in taken):
            if result["unplayed"] or result["left"]:
                result["unplayed"].append(order)
                continue
            saved, mark = env.clone(), len(played)
            outcome = self._replay_order(env, order, played)
            if outcome == "kept":
                result["kept"].append(order)
                continue
            env = saved
            del played[mark:]
            result["dropped" if outcome == "dropped" else "unplayed"].append(order)
        if after is not None and not result["unplayed"] and not result["left"]:
            result["left"] = self._give_attack(env, *after, played)
        return {**result, "played": played}

    def _plan(self, anew: dict[str, Any]) -> dict[str, Any]:
        """What playing the turn anew would do to the person's moves, in words."""
        return {"taken": self._said(anew["taken"]), "dependent": self._said(anew["dropped"]),
                "unplayed": self._said(anew["unplayed"]), "kept": len(self._said(anew["kept"]))}

    def _begin_again(self, anew: dict[str, Any]) -> None:
        """Go back to before the first move taken out, to save the moves as they are made again."""
        self._cut(anew["first"])
        self.env, self.frame = anew["env"], snapshot(anew["env"])
        self._note_rewrite(anew["first"])

    def _note_rewrite(self, first: int) -> None:
        self._rewritten.append(first)
        self.history = len(self._rewritten)

    def take_back(self, numbers: list[int], *, check: bool) -> dict[str, Any]:
        """Take back the person's moves numbered `numbers`, each with the rest of its order, and every
        later move of theirs that no longer fits without them; their other later moves are made again,
        as they made them (`_anew`). Only moves since the last roll of the dice or action of the network
        other than a pass can be taken back: the game from there on is the person's own doing. With
        `check`, only say what would be taken back. The answer lists the moves taken back as chosen,
        those taken back because they no longer fit ("dependent"), those not made again because the game
        reached a decision of the network's or a roll of the dice before them ("unplayed"), and how many
        moves are made again ("kept")."""
        with self.changed:
            if self.status != "human":
                raise ValueError("It is not your decision")
            anew = self._anew({int(number) for number in numbers})
            plan = self._plan(anew)
            if check:
                return plan
            self._begin_again(anew)
            for action_id, automatic in anew["played"]:
                self._transition(next(action for action in self.env.legal_actions() if action.id == action_id),
                                 by="human", automatic=automatic)
            self._undo.clear()
            self._wanted = {}
            self._decision = None
            self.status = "network"
            self._bump()
        self.run()
        return plan

    def _places(self, number: int) -> tuple[int, int]:
        """Where event `number` begins in the move log and in the file of the events."""
        lines = (self.folder / "moves.jsonl").read_bytes().split(b"\n")
        offset = len(lines[0]) + 1
        for line in lines[1:]:
            if not line or json.loads(line).get("move", -1) >= number:
                break
            offset += len(line) + 1
        return offset, len(self.header) + 1 + sum(len(line) + 1 for line in self.steps[:number])

    def _cut(self, number: int) -> None:
        """Shorten the saved game to its first `number` events: the move log, the events and their list."""
        places = self._places(number)
        del self.steps[number:]
        for handle, at in zip((self._moves, self._steps), places, strict=True):
            handle.flush()
            handle.truncate(at)
            handle.seek(at)

    def configure(self, settings: dict[str, Any]) -> None:
        with self.changed:
            for key in ("auto_pass", "auto_forced"):
                if key in settings:
                    if type(settings[key]) is not bool:
                        raise ValueError(f"{key} is true or false")
                    self.record["settings"][key] = settings[key]
            _write_json(self.folder / "game.json", self.record)
            self._decision = None
            waiting = self.status == "human"
            if waiting:
                self.status = "network"  # The decision now open may be one the new settings play.
            self._bump()
        if waiting:
            self.run()

    # What the person sees ----------------------------------------------------------------

    def _new_wars(self, trial: Any, nation: str) -> list[str]:
        """The nations `nation` is at war with in the game `trial` and is not now."""
        before = set((self.frame["nations"].get(nation) or {}).get("at_war_with") or ())
        after = set((trial.observation()["state"]["nations"].get(nation) or {}).get("at_war_with") or ())
        return sorted(after - before)

    def _attack_wars(self, item: dict[str, Any]) -> tuple[list[str], int]:
        """The nations an attack would put its nation at war with, as its first unit starts the wars, and
        how many warlords it makes pick a side."""
        order, trial = item["order"], self.env.clone()
        self._give_attack(trial, order["nation"], order["zone"], {order["group"]: 1}, [])
        return self._new_wars(trial, order["nation"]), self._warlords_choosing(trial)

    def _warlords_choosing(self, trial: Any) -> int:
        """How many unaligned warlords join a side at the end of the Combat Phase in the game `trial` and would not
        now: all of them after a foreign attack on Chinese land (`recordLandAttack`, rulebook 4.9, page 30)."""
        state = trial.observation()["state"]
        if not state["politics"]["foreign_china_war_pending"] or self.frame["politics"]["foreign_china_war_pending"]:
            return 0
        present = ({land.get("possessor") for land in state["territories"].values()}
                   | {unit["owner"] for unit in state["units"].values()})
        return sum(nation in present and row.get("power_status") == "warlord" and not row.get("alliance")
                   for nation, row in state["nations"].items())

    def decision(self) -> dict[str, Any]:
        """The person's open decision: its legal actions, described and in display order."""
        if self._decision is not None:
            return self._decision
        env, state = self.env, self.frame
        kind = env.decision_kind()
        described, wars = [], {}

        def ask_first(item: dict[str, Any], starts: tuple[list[str], int], what: str) -> None:
            enemies, warlords = starts
            if enemies:
                item["war"] = enemies
                item["confirm"] = (f"{what}. This attack puts {self.text.the_nation(item['nation'])} at war with "
                                   f"{listed([self.text.the_nation(enemy) for enemy in enemies])}.")
                if warlords:
                    item["confirm"] += (f" At the end of this Combat Phase {'each of the' if warlords > 1 else 'the'} "
                                        f"{f'{warlords} unaligned warlords' if warlords > 1 else 'unaligned warlord'} joins the KMT, "
                                        "the CCP or the Dadao Government.")

        # Attacks on land zones: every group of units that can go, for whole orders (`attack`).
        offers = env.raw.zone_orders() if kind == "combat_movement" else []
        going_on = next((offer for offer in offers if offer["open"]), None)
        for item in self.text.attacks(offers, state):
            zone = item.pop("attacks", None) or item["to"]
            order = item["order"]
            if (order["nation"], zone) not in wars:
                wars[order["nation"], zone] = ([], 0) if going_on or item["joins"] else self._attack_wars(item)
            ask_first(item, wars[order["nation"], zone], f"Attack {self.text.zone(zone)}")
            if going_on:
                item["wanted"] = min(self._wanted.get(order["group"], 0), item["count"])
            described.append(item)
        for action in env.legal_actions():
            if (action.raw or {}).get("kind") in ATTACK_PARTS:
                continue
            item = self.text.describe(action.features(), state)
            zone = item.pop("attacks", None)
            # Whom an attack puts its nation at war with is the engine's to say: an attack on land
            # that was Chinese at the start can start wars with nations that do not hold the zone.
            if zone is not None:
                if (item["nation"], zone) not in wars:
                    trial = env.clone()
                    trial.apply_action(action)
                    wars[item["nation"], zone] = self._new_wars(trial, item["nation"]), self._warlords_choosing(trial)
                ask_first(item, wars[item["nation"], zone], item["label"])
            described.append(item)
        # A research attempt names its factory only where there is a choice of factories.
        sites = {item.get("site") for item in described if item.get("site")}
        for item in described:
            if item.pop("site", None) and len(sites) == 1:
                item["label"] = item["label"].replace(f" ({item['detail']})", "")
                item["detail"] = ""
        described.sort(key=self.text.sort_key)
        nations = Counter(item["nation"] for item in described if item["nation"])
        battle = next((parameters["battle"] for action in env.legal_actions()
                       for parameters in [((action.raw or {}).get("parameters") or {})] if parameters.get("battle")),
                      None)
        note = ""
        data = ((state.get("battles") or {}).get(battle) or {}).get("data") or {}
        for hits, index in (("hits", "hit_index"), ("shore_hits", "shore_hit_index"), ("naval_hits", "naval_hit_index")):
            if isinstance(data.get(hits), list) and len(data[hits]) > 1 and type(data.get(index)) is int:
                note = f"Hit {data[index] + 1} of {len(data[hits])}."
        # An order built in parts: say what it holds so far.
        plan = next((parameters["plan"] for action in env.legal_actions()
                     for parameters in [((action.raw or {}).get("parameters") or {})] if parameters.get("plan")), None)
        chosen = (((state.get("battles") or {}).get(plan) or {}).get("data") or {}) if plan else data
        for key, words in (("selected", "In the fleet so far"), ("screening", "In the screening force so far"),
                           ("bombarding", "Bombarding the shore so far")):
            if kind in ("naval_force_selection", "naval_screening_force", "naval_shore_selection") \
                    and isinstance(chosen.get(key), list):
                names = Counter(self.text.unit_name(state, unit) for unit in chosen[key])
                held = ", ".join(f"{count} × {name}" if count > 1 else name for name, count in names.items())
                note = f"{words}: {held or 'nothing yet'}."
                break
        nation = nations.most_common(1)[0][0] if nations else state.get("current_nation")
        title, prompt, blocked = decision_title(kind), decision_prompt(kind), \
            self.text.blocked(kind, described, state, self.human)
        if going_on:
            where = self.text.zone(going_on["zone"])
            title = f"Attack on {where}"
            prompt = (f"The attack on {where} goes on: something else was decided in between. Say how many more units "
                      "of each stack go, or that no more go.")
            blocked = f"{PHASES[kind]} goes on once the attack on {where} is ordered."
        # Where units can be built: named only at a decision that offers a unit without a place.
        production = self.text.production(state, nation) if any(item["sites"] for item in described) else {}
        self._decision = {"number": len(self.steps), "kind": kind, "player": env.current_decision_player(),
                          "nation": nation,
                          "title": title, "prompt": prompt, "note": note,
                          "battle": battle, "production": production, "blocked": blocked,
                          # The zone of the attack being ordered, where something came between its parts.
                          "attack": going_on["zone"] if going_on else None,
                          # In a phase of the person's own nation: what it has bought and is having built,
                          # and what it collects as its turn ends.
                          "queue": self.text.queue(state, nation) if kind in PHASES else None,
                          "income": self.text.income(state, nation) if kind in PHASES else None,
                          # In a movement phase: the units that cannot act, and why.
                          "held": [] if going_on else self.text.held(kind, described, state, nation),
                          "group_notes": self.text.group_notes(kind, described, state, nation, battle),
                          # The same for the units of one zone, shown where that zone is chosen.
                          "zone_notes": self.text.zone_notes(kind, described, state, nation),
                          "groups": [list(group) for group in GROUPS], "actions": described}
        return self._decision

    def public(self) -> dict[str, Any]:
        record = self.record
        return {"id": record["id"], "seed": record["seed"], "human": self.human, "started": record["started"],
                "calendar_rounds": record["calendar_rounds"], "simulations": self.simulations,
                "model": {"label": export_label(Path(record["model"]["path"])),
                          "generation": record["model"]["generation"], "path": record["model"]["path"]},
                "folder": str(self.folder)}

    def response(self, since: int, history: int | None = None) -> bytes:
        """The game for the browser: its status, the person's decision if one is
        open, and every event from number `since` on; with `since` 0, also the
        replay's map, nations and initial state. `history` is the history the page
        has seen. Where the game no longer holds all the events of the page, because
        moves were taken back or the middle of the game was written anew, the events
        begin with the first that changed ("since"), and the page drops those it has
        from there on ("truncated")."""
        with self.changed:
            total = len(self.steps)
            same = min([total, *self._rewritten[history:]]) if history is not None else total
            truncated = since > same
            since = max(0, min(since, same))
            head = {"game": self.public(), "version": self.version, "total": total, "since": since,
                    "truncated": truncated,
                    "status": self.status, "thinking": self.thinking, "error": self.error, "result": self.result,
                    "settings": self.record["settings"], "undo": bool(self._undo) and self.status == "human",
                    # The first event a move of the person's can be taken back from, and which history of the
                    # game this is (`_note_rewrite`).
                    "window": self._base[0], "history": self.history,
                    "last_search": self.last_search,
                    "decision": self.decision() if self.status == "human" else None}
            parts = [_json_bytes(head)[:-1], b',"steps":[', b",".join(self.steps[since:]), b"]"]
            if since == 0:
                parts += [b',"replay":', self.header]
            return b"".join([*parts, b"}"])

    def replay_bytes(self) -> bytes:
        """The game so far as a replay the Observatory reads."""
        with self.changed:
            return self.header[:-1] + b',"steps":[' + b",".join(self.steps) + b"]}"

    # The end ---------------------------------------------------------------------------------

    def _finish(self) -> None:
        env = self.env
        returns = [float(value) for value in env.returns()]
        key = env.planning_key()
        # The move log alone must rebuild this game: play it again from the seed.
        check = make_env(self.seed, calendar_rounds=self.record["calendar_rounds"])
        self._moves.flush()
        for line in (self.folder / "moves.jsonl").read_bytes().split(b"\n")[1:]:
            move = json.loads(line) if line else {}
            if move.get("kind") == "chance":
                check.resolve_chance()
            elif move.get("kind") == "action":
                check.apply_action(next(action for action in check.legal_actions() if action.id == move["action"]))
        verified = check.is_terminal() and check.planning_key() == key and \
            [float(value) for value in check.returns()] == returns
        self.result = {"terminal": True, "human": self.human, "returns": dict(zip(PLAYERS, returns, strict=True)),
                       "wealth": env.wealth(), "transitions": len(self.steps), "final_planning_key": key,
                       "move_log_rebuilds_the_game": verified,
                       "finished": datetime.now().isoformat(timespec="seconds")}
        self._moves.write(_json_bytes({"kind": "result", **self.result}) + b"\n")
        self._moves.flush()
        replay = json.loads(self.header)
        replay["metadata"].update(terminal=True, live=False, live_status="ended", transitions=len(self.steps),
                                  observed_terminal_returns=returns, exact_replay_verified=verified,
                                  verification="the move log, played again from the seed, ends in the same state",
                                  final_state_sha256=digest(env.serialize()), final_frame_sha256=digest(self.frame))
        self.header = _json_bytes(replay)
        with (self.folder / "replay.json.tmp").open("wb") as handle:
            handle.write(self.replay_bytes() + b"\n")
        replace_file(self.folder / "replay.json.tmp", self.folder / "replay.json")
        self.record.update(status="finished", result=self.result, transitions=len(self.steps))
        _write_json(self.folder / "game.json", self.record)
        self.status, self.thinking = "finished", None
        self._undo.clear()
        self._bump()


# The server -----------------------------------------------------------------------------------


class PlaySession:
    """The one game the server holds, and what it can start or resume."""

    def __init__(self, games: Path, exports: list[Path], *, simulations: int = SIMULATIONS):
        self.games, self.given, self.simulations = games, exports, simulations
        self.lock = threading.RLock()
        self.game: PlayGame | None = None
        self.layout = compatibility(make_env(0, calendar_rounds=ROUNDS))["network_input"]
        self._headers: dict[tuple[str, float], dict[str, Any] | str] = {}
        self._networks: dict[str, dict[str, Any]] = {}

    def exports(self) -> list[dict[str, Any]]:
        listed = []
        for path in find_exports(self.given):
            key = (str(path), path.stat().st_mtime)
            if key not in self._headers:
                try:
                    self._headers[key] = export_header(path)
                except Exception as error:  # A file that is no export is listed as one that cannot be played.
                    self._headers[key] = f"{type(error).__name__}: {error}"
            header = self._headers[key]
            entry = {"path": str(path), "label": export_label(path),
                     "modified": datetime.fromtimestamp(key[1]).isoformat(timespec="minutes")}
            if isinstance(header, str):
                entry.update(playable=False, reason=header)
            else:
                size = header["model_config"]
                entry.update(generation=header["generation"], playable=header["network_input"] == self.layout,
                             size=f"{size.get('hidden_dim')}x{size.get('message_layers')}",
                             reason=None if header["network_input"] == self.layout
                             else "trained on an earlier network input")
            listed.append(entry)
        return listed

    def saved(self) -> list[dict[str, Any]]:
        games = []
        for path in sorted(self.games.glob("*/game.json"), reverse=True) if self.games.is_dir() else []:
            try:
                record = json.loads(path.read_text(encoding="utf-8"))
            except (OSError, ValueError):
                continue
            if record.get("schema") != GAME_SCHEMA:
                continue
            current = self.game is not None and self.game.folder == path.parent
            if current:
                events = len(self.game.steps)
            elif record["status"] == "finished":
                events = record.get("transitions", 0)
            else:  # A game left unfinished: one saved event a line, after the line of the replay's start.
                try:
                    events = max(0, (path.parent / "steps.jsonl").read_bytes().count(b"\n") - 1)
                except OSError:
                    events = 0
            games.append({"id": record["id"], "human": record["human"], "seed": record["seed"],
                          "started": record["started"], "status": record["status"], "transitions": events,
                          "model": export_label(Path(record["model"]["path"])), "current": current,
                          "replay": (path.parent / "replay.json").is_file()})
        return games

    def options(self) -> dict[str, Any]:
        with self.lock:
            exports = self.exports()
            default = next((entry["path"] for entry in exports if entry["playable"]), None)
            return {"alliances": [{"id": key, **value} for key, value in ALLIANCES.items()],
                    "exports": exports, "games": self.saved(), "game": self.game.public() if self.game else None,
                    "defaults": {"export": default, "simulations": self.simulations,
                                 "seed": str(secrets.randbelow(2 ** 31))},
                    "games_folder": str(self.games)}

    def network(self, path: Path) -> dict[str, Any]:
        key = f"{path.resolve()}:{path.stat().st_mtime}"
        if key not in self._networks:
            self._networks = {key: load_network(path.resolve(), self.layout)}  # One network in memory at a time.
        return self._networks[key]

    def _replace(self, game: PlayGame) -> PlayGame:
        if self.game is not None:
            self.game.close()
        self.game = game
        game.run()
        return game

    def start(self, *, alliance: str, seed: int, export: str, simulations: int | None = None) -> PlayGame:
        with self.lock:
            allowed = {entry["path"] for entry in self.exports()}
            if export not in allowed:
                raise ValueError("Choose one of the listed model exports")
            network = self.network(Path(export))
            stamp = datetime.now().strftime("%Y-%m-%d-%H%M%S")
            folder = self.games / f"{stamp}-{alliance}-seed-{seed}"
            if self.game is not None:
                self.game.close()
                self.game = None
            return self._replace(PlayGame.start(folder, seed=seed, human=alliance, network=network,
                                                simulations=self.simulations if simulations is None else simulations))

    def resume(self, identity: str) -> PlayGame:
        with self.lock:
            folder = (self.games / identity).resolve()
            if folder.parent != self.games.resolve() or not (folder / "game.json").is_file():
                raise ValueError("No such saved game")
            if self.game is not None and self.game.folder == folder:
                return self.game
            record = json.loads((folder / "game.json").read_text(encoding="utf-8"))
            if record.get("status") == "finished":
                raise ValueError("That game is finished: watch its replay in the Observatory")
            path = Path(record["model"]["path"])
            if not path.is_file():
                raise ValueError(f"The game's model export is gone: {path}")
            network = self.network(path)
            if self.game is not None:
                self.game.close()
                self.game = None
            return self._replace(PlayGame.resume(folder, network))

    def close(self) -> None:
        with self.lock:
            if self.game is not None:
                self.game.close()

    # The Observatory's catalog: this server's games.

    def replays(self) -> dict[str, Any]:
        with self.lock:
            entries = []
            for game in self.saved():
                if not game["current"] and not game["replay"]:
                    continue
                seat = ALLIANCES[game["human"]]["name"]
                entries.append({"id": game["id"], "title": f"You as the {seat} · seed {game['seed']} · {game['started']}",
                                "steps": game["transitions"], "terminal": game["status"] == "finished",
                                "live": game["current"] and game["status"] != "finished",
                                "origin": "game against a person"})
            return {"replays": entries}

    def replay(self, identity: str) -> tuple[bytes, str] | None:
        with self.lock:
            if self.game is not None and self.game.folder.name == identity:
                return self.game.replay_bytes(), f'W/"{identity}-{self.game.version}"'
            path = (self.games / identity / "replay.json").resolve()
            if path.parent.parent != self.games.resolve() or not path.is_file():
                return None
            info = path.stat()
            return path.read_bytes(), f'W/"{info.st_mtime_ns:x}-{info.st_size:x}"'


def page(name: str) -> bytes:
    text = (ASSETS / name).read_text(encoding="utf-8")
    if not BOARD_ART.is_file():
        text = text.replace('href="./campaign-map.png"', 'data-missing="true"')
    return text.encode()


def make_server(session: PlaySession, *, port: int = 8770) -> ThreadingHTTPServer:
    class Handler(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"

        def log_message(self, _format, *_args):
            pass

        def _reply(self, status: int, body: bytes, kind: str = "application/json; charset=utf-8",
                   etag: str | None = None) -> None:
            self.send_response(status)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-cache")
            self.send_header("X-Content-Type-Options", "nosniff")
            self.send_header("Referrer-Policy", "no-referrer")
            if etag:
                self.send_header("ETag", etag)
            self.end_headers()
            if self.command != "HEAD":
                self.wfile.write(body)

        def _fail(self, status: int, message: str) -> None:
            self._reply(status, _json_bytes({"error": message}))

        def _local(self) -> bool:
            """Only this machine's own pages may talk to the server."""
            host = self.headers.get("Host", "").rpartition(":")[0] or self.headers.get("Host", "")
            if host.lower() not in {"127.0.0.1", "localhost"}:
                self._reply(403, b"Local play server host required", "text/plain; charset=utf-8")
                return False
            origin = self.headers.get("Origin")
            if self.command == "POST" and origin is not None and urlsplit(origin).hostname not in {"127.0.0.1", "localhost"}:
                self._reply(403, b"Requests from other sites are refused", "text/plain; charset=utf-8")
                return False
            return True

        def do_HEAD(self):
            self.do_GET()

        def do_GET(self):
            if not self._local():
                return
            url = urlsplit(self.path)
            path, query = unquote(url.path), parse_qs(url.query)
            try:
                if path in PAGES:
                    self._reply(200, page(PAGES[path]), "text/html; charset=utf-8")
                elif path in STATIC:
                    name, kind = STATIC[path]
                    self._reply(200, (ASSETS / name).read_bytes(), kind)
                elif path == "/campaign-map.png":
                    if not BOARD_ART.is_file():
                        self._reply(404, b"Campaign map artwork is missing", "text/plain; charset=utf-8")
                        return
                    info = BOARD_ART.stat()
                    etag = f'W/"{info.st_mtime_ns:x}-{info.st_size:x}"'
                    if self.headers.get("If-None-Match") == etag:
                        self._reply(304, b"", "image/png", etag)
                    else:
                        self._reply(200, BOARD_ART.read_bytes(), "image/png", etag)
                elif path == "/api/play/options":
                    self._reply(200, _json_bytes(session.options()))
                elif path == "/api/play/state":
                    self._state(query)
                elif path == "/api/replays":
                    self._reply(200, _json_bytes(session.replays()))
                elif path.startswith("/api/replays/") and path.count("/") == 3:
                    found = session.replay(path.rsplit("/", 1)[1])
                    if found is None:
                        self._reply(404, b"Unknown recording", "text/plain; charset=utf-8")
                    elif self.headers.get("If-None-Match") == found[1]:
                        self._reply(304, b"", etag=found[1])
                    else:
                        self._reply(200, found[0], etag=found[1])
                else:
                    self._reply(404, b"Not found", "text/plain; charset=utf-8")
            except (OSError, ValueError, KeyError) as error:
                self._fail(500, f"{type(error).__name__}: {error}")

        def _state(self, query: dict[str, list[str]]) -> None:
            game = session.game
            if game is None:
                self._reply(200, _json_bytes({"game": None}))
                return
            since = int(query.get("since", ["0"])[0])
            history = int(query["history"][0]) if query.get("history") else None
            known = query.get("version", [None])[0]
            wait = min(25.0, float(query.get("wait", ["0"])[0]))
            if query.get("game", [game.folder.name])[0] != game.folder.name:
                since, known, history = 0, None, None  # The page shows another game.
            deadline = time.monotonic() + wait
            with game.changed:
                while known is not None and str(game.version) == known and session.game is game:
                    left = deadline - time.monotonic()
                    if left <= 0:
                        break
                    game.changed.wait(left)
            self._reply(200, game.response(since, history))

        def do_POST(self):
            if not self._local():
                return
            path = unquote(urlsplit(self.path).path)
            try:
                length = int(self.headers.get("Content-Length", "0"))
                if not 0 <= length <= 65536:
                    raise ValueError("Request too large")
                body = json.loads(self.rfile.read(length) or b"{}")
                if not isinstance(body, dict):
                    raise ValueError("Send a JSON object")
                if path == "/api/play/new":
                    game = session.start(alliance=str(body.get("alliance")), seed=int(body.get("seed")),
                                         export=str(body.get("export")),
                                         simulations=int(body["simulations"]) if body.get("simulations") else None)
                elif path == "/api/play/resume":
                    game = session.resume(str(body.get("id")))
                else:
                    game = session.game
                    if game is None:
                        raise ValueError("No game is open")
                    if path == "/api/play/act":
                        game.act(str(body.get("action")), int(body.get("position", -1)))
                        # Most actions are answered at once; a search goes on while the page waits for it.
                        with game.changed:
                            game.changed.wait_for(lambda: game.status != "network", timeout=0.3)
                    elif path == "/api/play/attack":
                        send = body.get("send")
                        if not isinstance(send, dict) or any(type(count) is not int or count < 0 for count in send.values()):
                            raise ValueError("Say how many units of each group go")
                        plan = game.attack(str(body.get("nation")), str(body.get("zone")), send,
                                           int(body.get("position", -1)), sure=bool(body.get("sure")))
                        if plan is not None:
                            self._reply(200, _json_bytes({"plan": plan}))
                            return
                        with game.changed:
                            game.changed.wait_for(lambda: game.status != "network", timeout=0.3)
                    elif path == "/api/play/undo":
                        game.undo()
                        with game.changed:
                            game.changed.wait_for(lambda: game.status != "network", timeout=0.3)
                    elif path == "/api/play/take-back":
                        moves = body.get("moves")
                        if not isinstance(moves, list) or not moves or any(type(move) is not int for move in moves):
                            raise ValueError("Name the moves to take back by their numbers")
                        plan = game.take_back(moves, check=bool(body.get("check")))
                        if body.get("check"):
                            self._reply(200, _json_bytes({"plan": plan}))
                            return
                        with game.changed:
                            game.changed.wait_for(lambda: game.status != "network", timeout=0.3)
                    elif path == "/api/play/settings":
                        game.configure(body)
                        with game.changed:
                            game.changed.wait_for(lambda: game.status != "network", timeout=0.3)
                    else:
                        self._reply(404, b"Not found", "text/plain; charset=utf-8")
                        return
                if body.get("game") != game.folder.name:
                    self._reply(200, game.response(0))
                    return
                history = body.get("history")
                self._reply(200, game.response(int(body.get("since", 0)), history if type(history) is int else None))
            except (ValueError, TypeError, KeyError, FileExistsError) as error:
                self._fail(400, str(error))
            except OSError as error:
                self._fail(500, f"{type(error).__name__}: {error}")

    server = ThreadingHTTPServer(("127.0.0.1", port), Handler)
    server.daemon_threads = True
    return server


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--models", type=Path, action="append", default=[],
                        help="A model export, or a folder of them, to offer; repeat for several. "
                             "Without it: the newest exports under studies/campaign/runs")
    parser.add_argument("--games-dir", type=Path, default=DEFAULT_GAMES, help="Where games are saved")
    parser.add_argument("--simulations", type=int, default=SIMULATIONS,
                        help="Simulations of the network's search at a decision, counting the visits its "
                             "reused tree already holds; the start page can change it for a game")
    parser.add_argument("--threads", type=int, default=1, help="CPU threads of the network's forward passes")
    parser.add_argument("--port", type=int, default=8770, help="Local port; 0 selects an available port")
    parser.add_argument("--resume", help="Open this saved game, by its folder's name, at once")
    args = parser.parse_args(argv)
    if not 1 <= args.threads <= 4:
        parser.error("--threads is between 1 and 4")
    missing = [str(path) for path in args.models if not path.exists()]
    if missing:
        parser.error("No such model export or folder: " + ", ".join(missing))
    import torch
    torch.set_num_threads(args.threads)
    try:
        session = PlaySession(args.games_dir.resolve(), args.models, simulations=args.simulations)
        if args.resume:
            session.resume(args.resume)
        server = make_server(session, port=args.port)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(f"Play the campaign: http://127.0.0.1:{server.server_port}/", flush=True)
    print(f"Games are saved under {session.games}. Ctrl-C stops this local server; a game resumes from its "
          "saved moves.", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
        session.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
