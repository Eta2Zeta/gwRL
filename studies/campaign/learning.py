"""Bounded three-policy self play with raw vector targets and exact resume.

A rollout batch freezes all three policies. Only after its terminal or bootstrap
targets have been recorded may the live models update. A transition budget is a
collection cutoff, never a terminal condition or an alternative reward rule.
"""
from __future__ import annotations

import copy
import hashlib
import inspect
import json
import math
import os
import platform
import random
import tempfile
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Any, Callable, Mapping

import numpy as np
import torch
from torch import nn

from studies.shared.file_replace import replace_file
from studies.shared.multiplayer_mcts import (
    PLAYERS, MctsConfig, VectorMCTS, action_key, most_visited_index, probabilities, vector,
)
from .native_search import SearchTree, search_decision
from .neural import alliance_weights, distinct_networks

CHECKPOINT_SCHEMA = "campaign-learning-checkpoint-v1"
TARGET_SCHEMA = "campaign-raw-vector-target-v1"
REPLAY_TRACE_SCHEMA = "campaign-self-play-trace-v1"


class ReplayTraceWriter:
    """Append-only inspection data, deliberately separate from learner checkpoints.

    One writer describes one fresh invocation. It never changes the learner RNG
    or serializes a full position for every transition. A killed run can leave a
    valid prefix; absence of ``run_end`` explicitly means it is incomplete.
    """

    def __init__(self, path: str | Path, metadata: Mapping[str, Any]):
        self.path = Path(path)
        # The same bytes on every platform: UTF-8 with bare newlines.
        self._handle = self.path.open("x", encoding="utf-8", newline="\n")
        self({"type": "run_start", **dict(metadata),
              "verification": "initial_serialized_sha256_then_planning_keys_and_seed",
              "resume_supported": False})

    def __call__(self, record: Mapping[str, Any]) -> None:
        self._handle.write(_canonical({"schema": REPLAY_TRACE_SCHEMA, **record}) + "\n")
        self._handle.flush()

    def close(self) -> None:
        self._handle.close()


def _canonical(value: Any) -> str:
    return json.dumps(value, sort_keys=True, separators=(",", ":"), allow_nan=False)


def _fingerprint(value: Any) -> str:
    return hashlib.sha256(_canonical(value).encode()).hexdigest()


def _selected_features(action: Any) -> dict[str, Any]:
    """Materialize one selected action for diagnostics, outside neural input."""
    feature = action.features() if hasattr(action, "features") else action
    if not isinstance(feature, dict):
        raise TypeError("Campaign action features must be a JSON object")
    return feature


def _sample_index(actions: Any, policy: list[float], rng: random.Random) -> int:
    order = sorted(range(len(actions)), key=lambda index: action_key(actions[index]))
    threshold = rng.random()
    for index in order:
        threshold -= policy[index]
        if threshold < 0:
            return index
    return order[-1]


MOVES_SCHEMA = "campaign-game-moves-v1"
# Training steps of a network update between two releases of the GPU's caches, when
# something releases them during the update (CampaignLearner.release_between_steps).
# Every 5 since 25 November 2026: with 20, the training run at 256x16 of that day
# reached the supervisor's memory stop line at the start of its network updates.
RELEASE_EVERY_TRAINING_STEPS = 5


def write_move(moves: Any, line: Mapping[str, Any]) -> None:
    """One line of a game's move log, written through at once, so that a game
    process that dies leaves what its games had played. A decision writes a
    "search" line, with the search's seed and the size of the tree it kept,
    before its search, and an "action" line, with the move played, after it;
    dice write a "chance" line: the game's own seed decides them."""
    if moves is not None:
        moves.write(json.dumps(line, sort_keys=True, separators=(",", ":")) + "\n")
        moves.flush()


def _decide(env: Any, result: Any, pending: list[dict[str, Any]] | None, *, config: LearningConfig,
            rng: random.Random, batch_version: str, simulations: int,
            replay: dict[str, Any] | None = None) -> dict[str, Any]:
    """Choose the move played from a search result, keep the decision as a
    training sample in `pending` (None keeps none) and apply the move.

    In the first config.sampling_game_rounds game rounds the move is drawn from
    the visit shares at config.temperature; after them it is the most visited
    action (most_visited_index), of tied ones one drawn with `rng`. The
    training sample's policy target is the visit shares either way.
    """
    from .features import make_zone_input
    owner = env.current_decision_player()
    if owner not in PLAYERS:
        raise ValueError("A policy choice must belong to one of the three actors")
    shares = probabilities(result.policy, len(result.policy))
    if config.sampling_game_rounds is None or env.game_round() <= config.sampling_game_rounds:
        logs = [math.log(p) / config.temperature if p > 0 else -math.inf for p in shares]
        maximum = max(logs)
        sampling = probabilities([math.exp(value - maximum) for value in logs], len(logs))
        index = _sample_index(result.actions, sampling, rng)
    else:
        sampling = None
        index = most_visited_index(result.visit_counts, result.action_values, result.priors, result.actions, owner,
                                   rng)
    if pending is not None:
        # The decision's zone input, as search already evaluated it: immutable and small.
        features = result.zone_input if result.zone_input is not None else make_zone_input(env, result.actions)
        pending.append({"input": features, "owner": owner, "policy": shares, "rollout_version": batch_version})
    action = result.actions[index]
    menu = [_selected_features(choice) for choice in result.actions] if replay is not None else None
    selected = menu[index] if menu is not None else _selected_features(action)
    raw = selected.get("action")
    raw = raw if isinstance(raw, dict) else selected
    if replay is not None:
        replay.update(selected_index=index, selected_action=selected, decision_menu=menu,
            search={"visit_counts": result.visit_counts, "priors": result.priors,
                    "policy": result.policy, "sampling_policy": sampling,
                    "values": None if result.values is None else list(result.values),
                    "action_values": result.action_values, "simulations": simulations,
                    "max_depth": config.max_depth, "rollout_version": batch_version})
    event = {"kind": env.decision_kind(), "owner": owner, "action": action_key(action),
             "action_kind": raw.get("kind", "unknown"),
             "action_parameters": copy.deepcopy(raw.get("parameters", {}))}
    env.apply_action(action)
    return event


def episode_streams(learner_seed: int, environment_seed: int) -> tuple[random.Random, random.Random]:
    """One game's own search-seed and move-sampling streams.

    They depend only on the run seed and the game's environment seed, never on
    other games, so an episode plays the same in any process or batch makeup.
    """
    return (random.Random(f"campaign-episode-search:{learner_seed}:{environment_seed}"),
            random.Random(f"campaign-episode-policy:{learner_seed}:{environment_seed}"))


def play_episode(env: Any, evaluator: Any, *, config: LearningConfig, rules_version: str,
                 batch_version: str, environment_seed: int, max_transitions: int,
                 moves: Any = None, seats: Mapping[str, Mapping[str, Any]] | None = None) -> dict[str, Any]:
    """Play one game to its end, or to the transition guard, with frozen policies.

    Each decision is searched in C++ (native_search.search_decision), in a
    search tree the game keeps from decision to decision (one per distinct model
    slot when `seats` mixes the live network with frozen historical opponents).
    Only live-network seats (slot 0) produce kept training samples; frozen
    opponent seats run fast searches without root noise and never enter the
    replay buffer. A finished game returns terminal-labelled samples. A game
    stopped by the guard returns no samples: complete-episode batches never
    bootstrap.

    `moves`, a text file or None, gets one JSON line per move as it is played
    (`write_move`): with the game's seed they rebuild its position, so a game
    whose process dies can be replayed to where it was
    (tools/replay_game_moves.py).
    """
    seat_map = ({player: {"slot": 0, "kind": "live", "label": "live"} for player in PLAYERS}
                if seats is None else {player: {"slot": int(seats[player]["slot"]),
                                                "kind": seats[player].get("kind", "live" if int(seats[player]["slot"]) == 0 else "opponent"),
                                                "label": str(seats[player].get("label", "live" if int(seats[player]["slot"]) == 0 else f"slot-{seats[player]['slot']}"))}
                                       for player in PLAYERS})
    search_random, policy_random = episode_streams(config.seed, environment_seed)
    # Its own stream: which decisions are kept depends only on the run seed,
    # the game's seed and the share kept. A decision is kept or not before its
    # search. A kept decision gets a full search, config.kept_simulations new
    # simulations with exploration noise; any other a fast search, without noise,
    # whose budget of config.simulations counts the visits its root holds from
    # the reused tree (Q-023, design document section 7.1).
    sample_random = random.Random(f"campaign-episode-samples:{config.seed}:{environment_seed}")
    pending: list[dict[str, Any]] = []
    events: list[dict[str, Any]] = []
    counts = dict(transitions=0, decisions=0, chance_events=0)
    # In self-play that never stops the networks can change during a game: each
    # decision records the version that answered its search's last evaluation,
    # and `network_versions` lists the decisions at which the version changed.
    network_versions: list[list[Any]] = []
    trees: dict[int, SearchTree] = {slot: SearchTree() for slot in sorted({info["slot"] for info in seat_map.values()})}
    has_slot = hasattr(evaluator, "model_slot")
    try:
        while not env.is_terminal() and counts["transitions"] < max_transitions:
            before = env.planning_key()
            if env.decision_kind() == "chance":
                env.resolve_chance()
                counts["chance_events"] += 1
                event = {"kind": "chance", "owner": None, "action": None}
                write_move(moves, {"move": counts["transitions"], "kind": "chance"})
            else:
                owner = env.current_decision_player()
                seat = seat_map[owner]
                slot = seat["slot"]
                is_live = slot == 0
                if has_slot:
                    evaluator.model_slot = slot
                elif not is_live:
                    raise ValueError("Opponent seat slots require an inference client that supports model_slot")
                draw = sample_random.random()
                kept = is_live and (draw < config.sample_fraction)
                simulations = config.search_simulations(kept) if is_live else config.opponent_search_simulations()
                noise = config.root_noise and kept
                count_reused = (not kept) if is_live else True
                tree = trees[slot]
                search = MctsConfig(
                    simulations=simulations, max_depth=config.max_depth, c_puct=config.c_puct,
                    seed=search_random.getrandbits(64), rules_version=rules_version, mode=config.mode,
                    root_dirichlet_alpha=config.root_dirichlet_alpha, root_dirichlet_epsilon=config.root_dirichlet_epsilon,
                    simulations_per_request=config.simulations_per_request, count_reused_visits=count_reused)
                move_line = {"move": counts["transitions"], "kind": "search", "search_seed": search.seed,
                             "tree": tree.size, "simulations": simulations, "root_noise": noise,
                             "count_reused_visits": count_reused, "max_depth": config.max_depth,
                             "simulations_per_request": config.simulations_per_request}
                if slot:
                    move_line["model_slot"] = slot
                write_move(moves, move_line)
                result = search_decision(env, evaluator, search, add_root_noise=noise, tree=tree)
                version = getattr(evaluator, "network_version", None) or batch_version
                if is_live and (not network_versions or network_versions[-1][1] != version):
                    network_versions.append([counts["decisions"], version])
                event = _decide(env, result, pending if kept else None, config=config, rng=policy_random,
                                batch_version=version, simulations=simulations)
                write_move(moves, {"move": counts["transitions"], "kind": "action", "action": event["action"],
                                   "network": version})
                counts["decisions"] += 1
            counts["transitions"] += 1
            event.update(before=before, after=env.planning_key(), terminal=env.is_terminal())
            events.append(event)
    finally:
        if has_slot:
            evaluator.model_slot = 0
    terminal = env.is_terminal()
    target = list(vector(env.returns())) if terminal else None
    records = [{**sample, "values": target.copy(), "target_source": "terminal", "target_schema": TARGET_SCHEMA}
               for sample in pending] if terminal else []
    out = {"terminal": terminal, "records": records, "events": events, "counts": counts,
           "returns": target, "clock": env.observation()["state"]["clock"], "wealth": env.wealth(),
           "network_versions": network_versions}
    if seats is not None:
        out["seats"] = {player: seat_map[player]["label"] for player in PLAYERS}
        out["seat_slots"] = {player: seat_map[player]["slot"] for player in PLAYERS}
    return out


def fresh_game_losses(models: Mapping[str, nn.Module], records: Any, value_scale: float) -> dict[str, dict[str, float]]:
    """How well the networks predict a finished game's kept decisions, by alliance.

    Each kept decision is rated by the network of the alliance deciding there,
    the network a search asks. Sums, so that games and network updates add up:
    `value_squared_error`, the mean over the three values of the squared
    difference between the network's values and the game's final scores, both
    divided by value_scale, as the training loss measures it;
    `policy_cross_entropy` of the network's action probabilities against the
    search's visit shares, the training target; and `policy_kl`, that
    cross-entropy less the visit shares' own entropy, which is zero only when
    the two agree. Called before the game's samples train the networks, it
    measures them on a game they have not learned from.
    """
    totals: dict[str, dict[str, float]] = {}
    with torch.inference_mode():
        for model in distinct_networks(models):
            owned = [record for record in records if models[record["owner"]] is model]
            if not owned:
                continue
            training = model.training
            model.eval()
            try:
                logits, predicted = model.forward_batch([record["input"] for record in owned])
            finally:
                model.train(training)
            target = torch.as_tensor([record["values"] for record in owned], dtype=predicted.dtype,
                                     device=predicted.device) / value_scale
            # To the host first: the Mac's GPU has no 64-bit floats.
            errors = ((predicted - target) ** 2).mean(1).cpu().double().tolist()
            for record, error, scores in zip(owned, errors, logits, strict=True):
                shares = torch.as_tensor(record["policy"], dtype=torch.float64)
                logs = torch.log_softmax(scores.cpu().double(), 0)
                cross_entropy = float(-(shares * logs).sum())
                entropy = float(-(shares[shares > 0] * shares[shares > 0].log()).sum())
                total = totals.setdefault(record["owner"], {"samples": 0, "value_squared_error": 0.0,
                                                            "policy_cross_entropy": 0.0, "policy_kl": 0.0})
                total["samples"] += 1
                total["value_squared_error"] += error
                total["policy_cross_entropy"] += cross_entropy
                total["policy_kl"] += cross_entropy - entropy
    return totals


def add_fresh_losses(parts: Any) -> dict[str, dict[str, float]]:
    """fresh_game_losses of several games, added up by alliance."""
    totals: dict[str, dict[str, float]] = {}
    for part in parts:
        for owner, values in part.items():
            total = totals.setdefault(owner, dict.fromkeys(values, 0))
            for name, value in values.items():
                total[name] += value
    return totals


def validate_sample(sample: Any, *, labeled: bool, spec: Any) -> None:
    """Check one replay row against the zone layout `spec` its networks read.

    The input must be a zone input of that layout listing one option per policy
    entry and naming the row's owner as the deciding player. Labelled rows also
    need a complete value target with its provenance.
    """
    from .features import validate_zone_input, zone_owner
    required = {"input", "owner", "policy", "rollout_version"}
    if labeled:
        required |= {"values", "target_source", "target_schema"}
    if not isinstance(sample, dict) or set(sample) != required or sample["owner"] not in PLAYERS:
        raise ValueError("Invalid replay sample")
    if not isinstance(sample["rollout_version"], str) or not sample["rollout_version"]:
        raise ValueError("Replay sample lacks policy version")
    action_count = validate_zone_input(sample["input"], spec.version)
    if not action_count:
        raise ValueError("Replay sample must list its legal options")
    if zone_owner(sample["input"], spec) != sample["owner"]:
        raise ValueError("Replay owner differs from the deciding player its input names")
    normalized = probabilities(sample["policy"], action_count)
    if any(abs(a-b) > 1e-9 for a,b in zip(normalized, sample["policy"])):
        raise ValueError("Replay policy must already be normalized")
    if labeled:
        vector(sample["values"])
        if sample["target_source"] not in {"terminal", "bootstrap"} or sample["target_schema"] != TARGET_SCHEMA:
            raise ValueError("Invalid replay value target provenance")


def _model_digest(model: nn.Module) -> str:
    digest = hashlib.sha256()
    for name, value in sorted(model.state_dict().items()):
        tensor = value.detach().cpu().contiguous()
        digest.update(_canonical([name, str(tensor.dtype), list(tensor.shape)]).encode())
        digest.update(tensor.reshape(-1).view(torch.uint8).numpy().tobytes())
    return digest.hexdigest()


@dataclass(frozen=True, slots=True)
class LearningConfig:
    # Simulations of a search at a decision that is not kept as a training
    # sample; kept_simulations at one that is, None for as many. In-process
    # collection keeps every decision.
    simulations: int = 8
    kept_simulations: int | None = None
    max_depth: int = 16
    batch_size: int = 32
    epochs: int = 1
    learning_rate: float = 1e-3
    replay_capacity: int = 4096
    value_scale: float = 100.0
    c_puct: float = 1.5
    # Self-play draws its move from the visit shares at this temperature in the
    # first sampling_game_rounds game rounds, None for every game round, and
    # plays the most visited action after them (_decide).
    temperature: float = 1.0
    sampling_game_rounds: int | None = None
    # Exploration noise at the root of a kept decision's search.
    root_noise: bool = True
    root_dirichlet_alpha: float = 0.3
    root_dirichlet_epsilon: float = 0.25
    seed: int = 1
    mode: str = "multiplayer"
    # Share of a worker game's decisions kept as samples: a whole game holds over a
    # thousand close, strongly correlated positions.
    sample_fraction: float = 1.0
    # "one", the default: one network for all three alliances, which the input
    # tells who is choosing, and whose policy learns from every decision. "three":
    # a network for each alliance, whose policy learns from that alliance's
    # decisions.
    networks: str = "one"
    # Simulations of a search whose positions go to the inference server in one
    # request (native_search, design document section 4.7); one asks one at a time.
    simulations_per_request: int = 1
    # Simulations for frozen opponent seats in mixed-opponent self-play (None: simulations).
    opponent_simulations: int | None = None

    def __post_init__(self) -> None:
        for name in ("simulations", "max_depth", "batch_size", "epochs", "replay_capacity"):
            value = getattr(self, name)
            if type(value) is not int or value <= 0:
                raise ValueError(f"{name} must be a positive integer")
        for name in ("learning_rate", "value_scale", "temperature", "root_dirichlet_alpha"):
            if not math.isfinite(getattr(self, name)) or getattr(self, name) <= 0:
                raise ValueError(f"{name} must be positive and finite")
        if not math.isfinite(self.c_puct) or self.c_puct < 0:
            raise ValueError("c_puct must be finite and nonnegative")
        if not 0 <= self.root_dirichlet_epsilon <= 1:
            raise ValueError("Root noise mixture must be between zero and one")
        if not 0 < self.sample_fraction <= 1:
            raise ValueError("Sample fraction must be above zero and at most one")
        if self.kept_simulations is not None and (type(self.kept_simulations) is not int or self.kept_simulations <= 0):
            raise ValueError("kept_simulations must be a positive integer or None")
        if self.opponent_simulations is not None and (
                type(self.opponent_simulations) is not int or self.opponent_simulations <= 0):
            raise ValueError("opponent_simulations must be a positive integer or None")
        if self.sampling_game_rounds is not None and (
                type(self.sampling_game_rounds) is not int or self.sampling_game_rounds < 0):
            raise ValueError("sampling_game_rounds must be a nonnegative integer or None")
        if self.mode != "multiplayer":
            raise ValueError("Learning updates all three policies in multiplayer mode")
        if self.networks not in ("three", "one"):
            raise ValueError("networks must be three or one")
        if type(self.simulations_per_request) is not int or self.simulations_per_request <= 0:
            raise ValueError("simulations_per_request must be a positive integer")

    def search_simulations(self, kept: bool) -> int:
        """Simulations of the search at a decision kept as a training sample, or not."""
        return self.kept_simulations if kept and self.kept_simulations is not None else self.simulations

    def opponent_search_simulations(self) -> int:
        """Simulations for a frozen opponent seat's fast search."""
        return self.opponent_simulations if self.opponent_simulations is not None else self.simulations


class ReplayTraceCapture:
    """Record only actual transitions; full state is hashed once per episode."""

    def __init__(self, observer: Callable[[dict[str, Any]], None]):
        self.replay_observer = observer
        self._replay_roots: dict[int, dict[str, Any]] = {}
        self._replay_seeds: dict[int, int] = {}
        self._replay_contexts: set[str] = set()

    def remember_seed(self, env: Any, seed: int) -> None:
        self._replay_seeds[id(env)] = seed

    def before(self, env: Any, root: int) -> dict[str, Any] | None:
        """Start an inspection episode and remember only its past-event cursor."""
        if self.replay_observer is None:
            return None
        current = self._replay_roots.get(root)
        if current is None or current["env"] is not env:
            number = current["number"] + 1 if current else 0
            context = env.context()
            context_key = _fingerprint(context)
            if context_key not in self._replay_contexts:
                self.replay_observer({"type": "context", "context_sha256": context_key, "context": context})
                self._replay_contexts.add(context_key)
            serialized = env.serialize()  # Once per episode, never once per action.
            current = {"env": env, "number": number, "episode_id": f"{root}:{number}", "sequence": 0}
            self._replay_roots[root] = current
            self.replay_observer({"type": "episode_start", "root": root, "episode_id": current["episode_id"],
                "seed": self._replay_seeds.pop(id(env), None), "context_sha256": context_key,
                "initial_state_sha256": hashlib.sha256(serialized.encode()).hexdigest(),
                "initial_planning_key": env.planning_key(), "initial_observation": env.observation()})
        raw = getattr(env, "raw", env)
        cursor = raw.history_size() if hasattr(raw, "history_size") else None
        return {"root": root, "episode_id": current["episode_id"], "sequence": current["sequence"],
                "history_cursor": cursor}

    def after(self, env: Any, replay: dict[str, Any] | None, event: dict[str, Any]) -> None:
        if replay is None:
            return
        cursor = replay.pop("history_cursor")
        raw = getattr(env, "raw", env)
        observed = raw.history_since(cursor) if cursor is not None else None
        self.replay_observer({"type": "transition", **replay, "event": event,
            "observed_events": observed,
            "dice_verification": "recorded_past_events" if observed is not None else "seed_and_planning_key",
            "terminal_returns": list(env.returns()) if env.is_terminal() else None})
        self._replay_roots[replay["root"]]["sequence"] += 1


class CampaignLearner:
    """Owns live models, replay, RNG, and an optional active CampaignAdapter.

    ``compatibility`` must contain scenario/rules/schema fingerprints. It may
    also contain curriculum, opponent or source versions, all checked exactly.
    Checkpoints are trusted local Torch files, not an untrusted import format.
    """

    def __init__(self, models: Mapping[str, nn.Module], model_config: Any,
                 config: LearningConfig | None = None, *, compatibility: Mapping[str, Any],
                 replay_observer: Callable[[dict[str, Any]], None] | None = None,
                 runtime_policy: Any = None):
        self.config = config or LearningConfig()
        self.model_config = copy.deepcopy(asdict(model_config))
        self.compatibility = json.loads(_canonical(dict(compatibility)))
        if any(not isinstance(self.compatibility.get(name), str) or not self.compatibility[name]
               for name in ("scenario", "rules", "schema")):
            raise ValueError("Scenario, rules and schema fingerprints are required")
        if set(models) != set(PLAYERS):
            raise ValueError("Learning requires all three actor policies")
        if self.model_config.get("value_scale") != self.config.value_scale:
            raise ValueError("Model and learner must use the same positive value scale")
        self.models = dict(models)
        if self.config.networks == "one":
            if len({id(model) for model in self.models.values()}) != 1:
                raise ValueError("One network must serve all three alliances")
        elif len({id(model) for model in self.models.values()}) != 3:
            raise ValueError("Actor policies must be separate model instances")
        if any(asdict(getattr(model, "config", None)) != self.model_config for model in self.models.values()):
            raise ValueError("Every actor model configuration must match the learner model configuration")
        layouts = {getattr(getattr(model, "spec", None), "version", None) for model in self.models.values()}
        if len(layouts) != 1 or None in layouts:
            raise ValueError("Every actor model must read the same zone layout")
        self.zone_spec = self.models[PLAYERS[0]].spec
        self.layout_version = self.zone_spec.version
        if self.compatibility.get("network_input", self.layout_version) != self.layout_version:
            raise ValueError("The models read another zone layout than the environment writes")
        from .device_runtime import runtime_policy_for_device
        self._mps_actor_count = sum(next(model.parameters()).device.type == "mps"
                                    for model in distinct_networks(self.models))
        self._device_runtime = (runtime_policy if runtime_policy is not None else
                                runtime_policy_for_device("mps") if self._mps_actor_count else None)
        # Called every RELEASE_EVERY_TRAINING_STEPS training steps of an update, when set:
        # in self-play that never stops, the inference server's release of the GPU's
        # caches (SharedEvaluatorServer.release_between_steps).
        self.release_between_steps: Callable[[], Any] | None = None
        self.optimizers = self._optimizers(self.models)
        self.policy_random = random.Random(self.config.seed)
        self.search_random = random.Random(self.config.seed ^ 0x9E3779B97F4A7C15)
        self.replay_random = random.Random(self.config.seed ^ 0xD1B54A32D192ED03)
        self.environment_random = random.Random(self.config.seed ^ 0x94D049BB133111EB)
        self.env: Any = None
        self.parallel_envs: list[Any] = []
        self.parallel_pending: list[list[dict[str, Any]]] = []
        self.replay: list[dict[str, Any]] = []
        self.pending: list[dict[str, Any]] = []
        self.batch_records: list[dict[str, Any]] = []
        self.frozen_models: dict[str, nn.Module] | None = None
        self.frozen_versions: dict[str, str] | None = None
        self.batch_version: str | None = None
        self.generation = 0
        self.counters = dict(transitions=0, decisions=0, chance_events=0,
                             episodes=0, batches=0, updates=0)
        self.action_history: list[dict[str, Any]] = []
        self._episodes_terminal: bool | None = None
        # Inspection-only callbacks are never checkpointed or restored. Their
        # absence leaves collection unchanged and performs no replay conversion.
        self.set_replay_observer(replay_observer)

    def _optimizer(self, model: nn.Module) -> torch.optim.Optimizer:
        return torch.optim.Adam(model.parameters(), lr=self.config.learning_rate)

    def _optimizers(self, models: Mapping[str, nn.Module]) -> dict[str, torch.optim.Optimizer]:
        """One optimizer for each network, under the name of every alliance it serves."""
        made: dict[int, torch.optim.Optimizer] = {}
        for player in PLAYERS:
            if id(models[player]) not in made:
                made[id(models[player])] = self._optimizer(models[player])
        return {player: made[id(models[player])] for player in PLAYERS}

    def _new_env(self, factory: Callable[..., Any]) -> Any:
        """Seed-aware factories need no hidden external episode/seed counter.

        A zero-argument factory remains supported and must be stateless for
        exact continuation. The recommended factory accepts one seed argument.
        """
        seed = self.environment_random.getrandbits(63)
        try:
            signature = inspect.signature(factory)
            signature.bind(seed)
        except (TypeError, ValueError):
            env = factory()
            seed = None
        else:
            env = factory(seed)
        if self.replay_capture is not None and seed is not None:
            self.replay_capture.remember_seed(env, seed)
        return env

    def set_replay_observer(self, observer: Callable[[dict[str, Any]], None] | None) -> None:
        """Attach a new inspection segment without altering checkpoint state."""
        self.replay_capture = ReplayTraceCapture(observer) if observer is not None else None

    def _replay_before(self, env: Any, root: int) -> dict[str, Any] | None:
        return self.replay_capture.before(env, root) if self.replay_capture is not None else None

    def _replay_after(self, env: Any, replay: dict[str, Any] | None, event: dict[str, Any]) -> None:
        if self.replay_capture is not None:
            self.replay_capture.after(env, replay, event)

    def model_versions(self) -> dict[str, str]:
        digests = {id(model): _model_digest(model) for model in distinct_networks(self.models)}
        return {player: f"{player}:generation-{self.generation}:{digests[id(self.models[player])]}"
                for player in PLAYERS}

    def _evaluator(self):
        from .neural import NeuralEvaluator
        if self.frozen_models is None or self.batch_version is None:
            raise ValueError("No frozen rollout batch is active")
        return NeuralEvaluator(self.frozen_models, version=self.batch_version,
                               runtime_policy=self._device_runtime)

    def begin_batch(self, env: Any = None) -> None:
        if self.frozen_models is not None:
            raise ValueError("Finish the current rollout batch before starting another")
        if env is not None:
            self.env = env
        if self.env is None:
            raise ValueError("A rollout needs an environment")
        self.parallel_envs, self.parallel_pending = [], []
        self._freeze_policies()

    def network_version(self) -> str:
        """The version a training sample records for the live networks, as a frozen batch's."""
        return _fingerprint({"models": self.model_versions(), "mode": self.config.mode,
                             "model_config": self.model_config, "compatibility": self.compatibility})

    def _freeze_policies(self) -> None:
        # One copy of each network: a network serving all three alliances stays one.
        self.frozen_models = copy.deepcopy(self.models)
        for model in self.frozen_models.values():
            model.eval()
        self.frozen_versions = self.model_versions()
        self.batch_version = self.network_version()
        self.pending, self.batch_records = [], []

    def accept_episode(self, result: Mapping[str, Any]) -> int:
        """A finished game's training samples join the replay buffer at once.

        For self-play that never stops, where no batch is frozen: the game's
        samples, labelled with its final scores, go to the end of the replay buffer,
        and its counts and actions are added. Returns the number of samples.
        """
        if self.frozen_models is not None or self.pending or self.batch_records:
            raise ValueError("A frozen rollout batch is active")
        if not result.get("terminal"):
            raise ValueError("Only a finished game's samples are accepted")
        for record in result["records"]:
            self._validate_sample(record, labeled=True)
        self.replay = (self.replay + list(result["records"]))[-self.config.replay_capacity:]
        for name in ("transitions", "decisions", "chance_events"):
            self.counters[name] += result["counts"][name]
        self.counters["episodes"] += 1
        self.action_history.extend({**event, "root": result["root"]} for event in result["events"])
        return len(result["records"])

    def begin_batch_many(self, envs: Any = None) -> None:
        roots = list(envs) if envs is not None else self.parallel_envs.copy()
        if not roots:
            raise ValueError("Parallel collection needs at least one environment")
        contexts = {_fingerprint(env.context()) for env in roots}
        if len(contexts) != 1 or len({id(env) for env in roots}) != len(roots):
            raise ValueError("Parallel roots must be independent environments with the same static context")
        self.begin_batch(roots[0])
        self.parallel_envs = roots
        self.parallel_pending = [[] for _ in roots]

    def _label_pending(self, values: Any, source: str) -> None:
        self._label_samples(self.pending, values, source)
        self.pending = []

    def _label_samples(self, samples: list[dict[str, Any]], values: Any, source: str) -> None:
        target = list(vector(values))
        if source not in {"terminal", "bootstrap"}:
            raise ValueError("Targets must identify their terminal or bootstrap source")
        for sample in samples:
            self.batch_records.append({**sample, "values": target.copy(), "target_source": source,
                                       "target_schema": TARGET_SCHEMA})

    def _search_config(self) -> MctsConfig:
        # In-process collection keeps every decision as a training sample.
        return MctsConfig(
            simulations=self.config.search_simulations(True), max_depth=self.config.max_depth,
            c_puct=self.config.c_puct, seed=self.search_random.getrandbits(64),
            rules_version=self.compatibility["rules"], mode=self.config.mode,
            root_dirichlet_alpha=self.config.root_dirichlet_alpha,
            root_dirichlet_epsilon=self.config.root_dirichlet_epsilon)

    def _apply_search_result(self, env: Any, result: Any, pending: list[dict[str, Any]],
                             replay: dict[str, Any] | None = None) -> dict[str, Any]:
        event = _decide(env, result, pending, config=self.config, rng=self.policy_random,
                        batch_version=self.batch_version, simulations=self.config.search_simulations(True),
                        replay=replay)
        self.counters["decisions"] += 1
        return event

    def collect(self, max_transitions: int, env_factory: Callable[..., Any] | None = None) -> dict[str, Any]:
        """Advance at most this many real action/chance transitions, without updates."""
        if type(max_transitions) is not int or max_transitions < 0:
            raise ValueError("Collection budget must be a nonnegative integer")
        if self.frozen_models is None:
            self.begin_batch()
        if self.parallel_envs:
            raise ValueError("Use collect_many for a parallel rollout batch")
        evaluator = self._evaluator()
        events = []
        for _ in range(max_transitions):
            if self.env.is_terminal():
                if self.pending:
                    self._label_pending(self.env.returns(), "terminal")
                    self.counters["episodes"] += 1
                if env_factory is None:
                    break
                replacement = self._new_env(env_factory)
                if _fingerprint(replacement.context()) != _fingerprint(self.env.context()):
                    raise ValueError("A rollout batch cannot mix scenario/rules contexts")
                self.env = replacement
                if self.env.is_terminal():
                    raise ValueError("Environment factory returned a terminal starting position")
            before = self.env.planning_key()
            replay = self._replay_before(self.env, 0)
            if self.env.decision_kind() == "chance":
                self.env.resolve_chance()
                self.counters["chance_events"] += 1
                event = {"kind": "chance", "owner": None, "action": None}
            else:
                owner = self.env.current_decision_player()
                if owner not in PLAYERS:
                    raise ValueError("A policy choice must belong to one of the three actors")
                result = VectorMCTS(evaluator, self._search_config()).search(
                    self.env, add_root_noise=self.config.root_noise, reuse_root=False)
                event = self._apply_search_result(self.env, result, self.pending, replay)
            self.counters["transitions"] += 1
            event.update(before=before, after=self.env.planning_key(), terminal=self.env.is_terminal())
            events.append(event)
            self.action_history.append(event)
            self._replay_after(self.env, replay, event)
            if self.env.is_terminal():
                self._label_pending(self.env.returns(), "terminal")
                self.counters["episodes"] += 1
        return {"transitions": len(events), "events": events, "terminal": self.env.is_terminal(),
                "pending_samples": len(self.pending), "batch_samples": len(self.batch_records)}

    def collect_many(self, transitions_per_env: int, env_factory: Callable[..., Any] | None = None) -> dict[str, Any]:
        """Batch inference across actual independent rollout roots.

        Every root gets at most ``transitions_per_env`` real transitions. Chance
        consumes a real transition and is resolved solely by that root's rules
        RNG. Checkpoint boundaries are between complete search waves.
        """
        from .batching import BatchStats, search_many
        if type(transitions_per_env) is not int or transitions_per_env < 0:
            raise ValueError("Per-environment budget must be a nonnegative integer")
        if self.frozen_models is None:
            self.begin_batch_many()
        if not self.parallel_envs:
            raise ValueError("Begin a parallel batch before collect_many")
        evaluator = self._evaluator()
        counts = [0] * len(self.parallel_envs)
        events, metrics = [], []

        def record(index, before, event, replay):
            env = self.parallel_envs[index]
            self.counters["transitions"] += 1
            counts[index] += 1
            event.update(root=index, before=before, after=env.planning_key(), terminal=env.is_terminal())
            events.append(event)
            self.action_history.append(event)
            self._replay_after(env, replay, event)
            if env.is_terminal():
                self._label_samples(self.parallel_pending[index], env.returns(), "terminal")
                self.parallel_pending[index] = []
                self.counters["episodes"] += 1

        for _ in range(transitions_per_env):
            decision_indices = []
            decision_replays = {}
            for index, env in enumerate(self.parallel_envs):
                if env.is_terminal():
                    if env_factory is None:
                        continue
                    replacement = self._new_env(env_factory)
                    if replacement.is_terminal() or _fingerprint(replacement.context()) != _fingerprint(env.context()):
                        raise ValueError("Parallel factory must return a nonterminal compatible environment")
                    env = self.parallel_envs[index] = replacement
                    if index == 0:
                        self.env = env
                replay = self._replay_before(env, index)
                if env.decision_kind() == "chance":
                    before = env.planning_key()
                    env.resolve_chance()
                    self.counters["chance_events"] += 1
                    record(index, before, {"kind": "chance", "owner": None, "action": None}, replay)
                else:
                    if env.current_decision_player() not in PLAYERS:
                        raise ValueError("Parallel choice lacks an entitled actor")
                    decision_indices.append(index)
                    decision_replays[index] = replay
            if decision_indices:
                stats = BatchStats()
                results = search_many([self.parallel_envs[index] for index in decision_indices], evaluator,
                                      configs=[self._search_config() for _ in decision_indices],
                                      add_root_noise=self.config.root_noise, stats=stats)
                metrics.append(asdict(stats))
                for index, result in zip(decision_indices, results, strict=True):
                    env = self.parallel_envs[index]
                    before = env.planning_key()
                    replay = decision_replays[index]
                    event = self._apply_search_result(env, result, self.parallel_pending[index], replay)
                    record(index, before, event, replay)
        return {"transitions": sum(counts), "transitions_per_env": counts, "events": events,
                "terminal": [env.is_terminal() for env in self.parallel_envs],
                "pending_samples": [len(rows) for rows in self.parallel_pending],
                "batch_samples": len(self.batch_records), "inference": metrics,
                "inference_batch_sizes": [size for stat in metrics for size in stat["batch_sizes"]]}

    def _sample(self, actions: Any, policy: list[float]) -> int:
        return _sample_index(actions, policy, self.policy_random)

    def begin_episode_batch(self) -> None:
        """Freeze all three policies for complete episodes played by worker processes.

        ``env`` stays a reference position whose static context checkpoints
        verify; workers play the batch's games from their own seeds.
        """
        if self.frozen_models is not None:
            raise ValueError("Finish the current rollout batch before starting another")
        if self.env is None:
            raise ValueError("Episode batches need a reference environment for context checks")
        self.parallel_envs, self.parallel_pending = [], []
        self._freeze_policies()
        self._episodes_terminal = None

    def abandon_batch(self) -> None:
        """Drop an unfinished frozen batch; nothing it collected is kept."""
        self.frozen_models, self.frozen_versions, self.batch_version = None, None, None
        self.pending, self.batch_records = [], []
        self.parallel_envs, self.parallel_pending = [], []
        self._episodes_terminal = None

    def collect_episodes(self, workers: Any, count: int, max_transitions: int, *,
                         stop: Callable[[], bool] = lambda: False) -> dict[str, Any] | None:
        """Play this many complete episodes in worker processes and keep their samples.

        Each episode draws only from its own random streams, so results do not
        depend on the number of workers. Nothing is recorded unless every episode
        finishes; a stop request or the transition guard abandons the batch and
        rewinds the environment-seed stream, so the batch replays exactly later.
        Returns None when stopped.
        """
        if type(count) is not int or count <= 0 or type(max_transitions) is not int or max_transitions <= 0:
            raise ValueError("Episode count and transition guard must be positive integers")
        if self.frozen_models is None:
            self.begin_episode_batch()
        if self.parallel_envs or self.pending:
            raise ValueError("An in-process rollout batch is active")
        before = self.environment_random.getstate()
        seeds = [self.environment_random.getrandbits(63) for _ in range(count)]
        weights = alliance_weights(self.frozen_models)
        results = workers.play(list(enumerate(seeds)), weights=weights, batch_version=self.batch_version,
                               max_transitions=max_transitions, stop=stop)
        failed = [result for result in results or [] if "failure" in result]
        if len(failed) * 2 > count:
            raise RuntimeError(f"Most of a batch's games failed, first with {failed[0]['failure']}")
        results = None if results is None else [result for result in results if "failure" not in result]
        if results is None or not all(result["terminal"] for result in results):
            self.environment_random.setstate(before)
            self.abandon_batch()
            return None if results is None else {"seeds": seeds, "exhausted": True, "results": results}
        for result in results:
            for record in result["records"]:
                self._validate_sample(record, labeled=True)
            self.batch_records.extend(result["records"])
            for name in ("transitions", "decisions", "chance_events"):
                self.counters[name] += result["counts"][name]
            self.counters["episodes"] += 1
            self.action_history.extend({**event, "root": result["root"]} for event in result["events"])
        self._episodes_terminal = True
        return {"seeds": seeds, "exhausted": False, "results": results, "failed": failed}

    def finish_batch(self) -> dict[str, Any]:
        if self.frozen_models is None:
            raise ValueError("No rollout batch is active")
        if self.parallel_envs:
            for index, env in enumerate(self.parallel_envs):
                samples = self.parallel_pending[index]
                if samples:
                    actions = list(env.legal_actions()) if env.decision_kind() not in {"chance", "terminal"} else []
                    values = env.returns() if env.is_terminal() else self._evaluator().evaluate(env, actions).values
                    self._label_samples(samples, values, "terminal" if env.is_terminal() else "bootstrap")
                    self.parallel_pending[index] = []
        elif self.pending:
            if self.env.is_terminal():
                self._label_pending(self.env.returns(), "terminal")
            else:
                # No zero return, fake terminal, clipping, shaping or discount.
                actions = list(self.env.legal_actions()) if self.env.decision_kind() != "chance" else []
                self._label_pending(self._evaluator().evaluate(self.env, actions).values, "bootstrap")
        records = self.batch_records
        self.replay = (self.replay + records)[-self.config.replay_capacity:]
        result = {"samples": len(records), "terminal_samples": sum(r["target_source"] == "terminal" for r in records),
                  "bootstrap_samples": sum(r["target_source"] == "bootstrap" for r in records),
                  "terminal": (self._episodes_terminal if self._episodes_terminal is not None
                               else all(env.is_terminal() for env in self.parallel_envs) if self.parallel_envs
                               else self.env.is_terminal()),
                  "rollout_version": self.batch_version}
        self.pending, self.batch_records = [], []
        self.frozen_models, self.frozen_versions, self.batch_version = None, None, None
        self._episodes_terminal = None
        self.counters["batches"] += 1
        return result

    def update(self) -> dict[str, Any]:
        """Fit all value heads; policy targets only train their actual owner."""
        if self.frozen_models is not None:
            raise ValueError("Cannot update policies while a rollout batch is frozen")
        if not self.replay:
            return {"updated": False, "samples": 0, "losses": {}}
        from .neural import _conditional_log_softmax
        # Each network with the alliances whose decisions train its policy: each
        # alliance's own network, or one network for all three.
        trained = ([("all", self.models[PLAYERS[0]], self.optimizers[PLAYERS[0]], PLAYERS)]
                   if self.config.networks == "one" else
                   [(player, self.models[player], self.optimizers[player], (player,)) for player in PLAYERS])
        losses: dict[str, list[dict[str, float]]] = {name: [] for name, _, _, _ in trained}
        for step in range(self.config.epochs):
            samples = self.replay_random.sample(self.replay, min(self.config.batch_size, len(self.replay)))
            for name, model, optimizer, owners in trained:
                model.train()
                optimizer.zero_grad(set_to_none=True)
                # Every position trains the value head, while only the network
                # its owner uses has a policy target. Values do not read the
                # options, so the other actors' rows are passed without them.
                inputs = [sample["input"] if sample["owner"] in owners
                          else sample["input"].without_actions() for sample in samples]
                logits, predicted = model.forward_batch(inputs)
                target = torch.as_tensor([sample["values"] for sample in samples], dtype=predicted.dtype,
                                         device=predicted.device) / self.config.value_scale
                value_loss = torch.mean((predicted - target) ** 2)
                owned = [index for index, sample in enumerate(samples) if sample["owner"] in owners]
                if owned:
                    # Each owned position's cross-entropy against its own menu,
                    # as one log-softmax per menu over all of them at once
                    # rather than one small device call per position.
                    counts = [len(logits[index]) for index in owned]
                    desired = np.concatenate([np.asarray(samples[index]["policy"], dtype=np.float64)
                                              for index in owned])
                    if len(desired) != sum(counts):
                        raise ValueError("A policy target does not match its legal menu")
                    scores = torch.cat([logits[index] for index in owned])
                    rows = torch.as_tensor(np.repeat(np.arange(len(owned)), counts), device=scores.device)
                    picked = _conditional_log_softmax(scores, rows, len(owned))
                    policy_loss = -(torch.as_tensor(desired, dtype=scores.dtype, device=scores.device)
                                    * picked).sum() / len(owned)
                else:
                    policy_loss = value_loss.new_zeros(())
                loss = value_loss + policy_loss
                # One device read for the check and the record.
                policy_value, value_value, total = torch.stack(
                    (policy_loss.detach(), value_loss.detach(), loss.detach())).tolist()
                if not math.isfinite(total):
                    raise ValueError("Nonfinite learning loss")
                loss.backward()
                losses[name].append({"policy": policy_value, "value": value_value,
                                     "total": total, "policy_samples": len(owned)})
            # No network changes until the gradients of all of them have been formed.
            for _, model, optimizer, _ in trained:
                optimizer.step()
                model.eval()
            if self._device_runtime is not None and self._mps_actor_count:
                # All actor gradients and updates have completed; no pending
                # autograd work is discarded by compilation-cache housekeeping.
                self._device_runtime.completed(self._mps_actor_count)
            if self.release_between_steps is not None and (step + 1) % RELEASE_EVERY_TRAINING_STEPS == 0:
                self.release_between_steps()
        self.generation += 1
        self.counters["updates"] += 1
        return {"updated": True, "samples": min(self.config.batch_size, len(self.replay)), "losses": losses,
                "generation": self.generation, "model_versions": self.model_versions()}

    def release_device_memory(self) -> None:
        """Between phases: game processes need the memory the GPU keeps cached."""
        if self._device_runtime is not None:
            self._device_runtime.reset()

    def run_batch(self, env_factory: Callable[..., Any], max_transitions: int) -> dict[str, Any]:
        if self.env is None:
            self.env = self._new_env(env_factory)
        if self.frozen_models is None:
            self.begin_batch()
        collection = self.collect(max_transitions, env_factory)
        rollout = self.finish_batch()
        return {"collection": collection, "rollout": rollout, "update": self.update(),
                "counters": self.counters.copy()}

    def run_batch_many(self, env_factory: Callable[..., Any], transitions_per_env: int,
                       parallel_envs: int = 2) -> dict[str, Any]:
        if type(parallel_envs) is not int or parallel_envs <= 0:
            raise ValueError("Parallel environment count must be positive")
        if self.parallel_envs and len(self.parallel_envs) != parallel_envs:
            raise ValueError("Existing parallel rollout count differs; use an explicit new batch")
        if self.frozen_models is None:
            roots = self.parallel_envs or [self._new_env(env_factory) for _ in range(parallel_envs)]
            self.begin_batch_many(roots)
        elif not self.parallel_envs:
            raise ValueError("Cannot resume a scalar batch as a parallel rollout")
        collection = self.collect_many(transitions_per_env, env_factory)
        rollout = self.finish_batch()
        return {"collection": collection, "rollout": rollout, "update": self.update(),
                "counters": self.counters.copy()}

    def _metadata(self) -> dict[str, Any]:
        return {"config": asdict(self.config), "model_config": self.model_config, "input_layout": self.layout_version,
                "compatibility": self.compatibility, "players": list(PLAYERS), "target_schema": TARGET_SCHEMA,
                "software": {"python": platform.python_version(), "numpy": np.__version__, "torch": torch.__version__,
                             "torch_threads": torch.get_num_threads(),
                             "devices": {p: str(next(self.models[p].parameters()).device) for p in PLAYERS}}}

    def checkpoint(self, *, include_replay: bool = True) -> dict[str, Any]:
        """Snapshot also works halfway through a frozen rollout batch.

        Streaming checkpoint writers pass include_replay=False and serialize
        self.replay directly in chunks without deep-copying the whole buffer.
        """
        payload = copy.deepcopy({
            "schema": CHECKPOINT_SCHEMA, "metadata": self._metadata(),
            "models": {p: self.models[p].state_dict() for p in PLAYERS}, "model_versions": self.model_versions(),
            "optimizers": {p: self.optimizers[p].state_dict() for p in PLAYERS},
            "frozen_models": {p: self.frozen_models[p].state_dict() for p in PLAYERS} if self.frozen_models else None,
            "frozen_versions": self.frozen_versions, "batch_version": self.batch_version,
            "replay": [], "pending": self.pending, "batch_records": self.batch_records,
            "generation": self.generation, "counters": self.counters, "action_history": self.action_history,
            "env": self.env.serialize() if self.env is not None else None,
            "env_context": _fingerprint(self.env.context()) if self.env is not None else None,
            "parallel_envs": [{"state": env.serialize(), "context": _fingerprint(env.context())}
                              for env in self.parallel_envs],
            "parallel_pending": self.parallel_pending,
            "rng": {"python": random.getstate(), "numpy": np.random.get_state(), "torch": torch.get_rng_state(),
                    "cuda": torch.cuda.get_rng_state_all() if torch.cuda.is_available() else [],
                    "mps": torch.mps.get_rng_state() if any(
                        next(model.parameters()).device.type == "mps" for model in self.models.values()) else None,
                    "policy": self.policy_random.getstate(), "search": self.search_random.getstate(),
                    "replay": self.replay_random.getstate(), "environment": self.environment_random.getstate()},
        })
        if include_replay:
            payload["replay"] = copy.deepcopy(self.replay)
        return payload

    def _validate_sample(self, sample: Any, *, labeled: bool) -> None:
        validate_sample(sample, labeled=labeled, spec=self.zone_spec)

    def restore(self, payload: Mapping[str, Any], *, env_template: Any = None, copy_replay: bool = True) -> None:
        """Validate staged replacements before changing models, environment or RNG.

        Callers that just loaded a checkpoint from disk and immediately discard
        `payload` may pass copy_replay=False to avoid duplicating a large replay
        buffer in RAM; validation still completes before any learner field changes.
        """
        if copy_replay or "replay" not in payload:
            value = copy.deepcopy(dict(payload))  # Zone inputs are immutable and copy as themselves.
        else:
            replay_ref = payload["replay"]
            value = copy.deepcopy({key: item for key, item in payload.items() if key != "replay"})
            value["replay"] = list(replay_ref) if isinstance(replay_ref, list) else replay_ref
        expected = {"schema", "metadata", "models", "model_versions", "optimizers", "frozen_models",
                    "frozen_versions", "batch_version", "replay", "pending", "batch_records", "generation",
                    "counters", "action_history", "env", "env_context", "rng", "parallel_envs", "parallel_pending"}
        if set(value) != expected or value["schema"] != CHECKPOINT_SCHEMA or value["metadata"] != self._metadata():
            raise ValueError("Incompatible campaign learning checkpoint metadata")
        if type(value["generation"]) is not int or value["generation"] < 0:
            raise ValueError("Invalid model generation")
        if set(value["counters"]) != set(self.counters) or any(type(n) is not int or n < 0 for n in value["counters"].values()):
            raise ValueError("Invalid learning counters")
        for name in ("replay", "pending", "batch_records"):
            if not isinstance(value[name], list):
                raise ValueError("Invalid replay container")
            for sample in value[name]:
                self._validate_sample(sample, labeled=name != "pending")
        if len(value["replay"]) > self.config.replay_capacity:
            raise ValueError("Replay exceeds configured capacity")
        if value["counters"]["updates"] != value["generation"]:
            raise ValueError("Update counter and model generation disagree")
        if (set(value["models"]) != set(PLAYERS) or set(value["optimizers"]) != set(PLAYERS)
                or set(value["model_versions"]) != set(PLAYERS)):
            raise ValueError("Checkpoint must contain all actor states")
        if self.config.networks == "one" and len({value["model_versions"][player].rsplit(":", 1)[-1]
                                                  for player in PLAYERS}) != 1:
            raise ValueError("One network's checkpoint names different weights for the alliances")
        # Copies that keep one network shared by the three alliances, as the live ones.
        models = copy.deepcopy(self.models)
        optimizers = self._optimizers(models)
        for player in PLAYERS:
            models[player].load_state_dict(value["models"][player], strict=True)
            if value["model_versions"].get(player) != f"{player}:generation-{value['generation']}:{_model_digest(models[player])}":
                raise ValueError("Model version does not match weights")
            for tensor in models[player].state_dict().values():
                if tensor.is_floating_point() and not torch.isfinite(tensor).all():
                    raise ValueError("Checkpoint contains nonfinite model weights")
            expected_groups = [{key: item for key, item in group.items() if key != "params"}
                               for group in optimizers[player].param_groups]
            optimizers[player].load_state_dict(value["optimizers"][player])
            for group, expected_group in zip(optimizers[player].param_groups, expected_groups, strict=True):
                if {key: item for key, item in group.items() if key != "params"} != expected_group:
                    raise ValueError("Optimizer hyperparameters differ from configuration")
                for parameter in group["params"]:
                    state = optimizers[player].state.get(parameter, {})
                    for key, item in state.items():
                        if isinstance(item, torch.Tensor):
                            if not torch.isfinite(item).all() or (key != "step" and item.shape != parameter.shape):
                                raise ValueError("Invalid optimizer tensor state")
            models[player].eval()
        frozen = None
        if value["frozen_models"] is not None:
            if set(value["frozen_models"]) != set(PLAYERS) or set(value["frozen_versions"] or {}) != set(PLAYERS):
                raise ValueError("Frozen rollout must contain all actor policies")
            if self.config.networks == "one" and len({value["frozen_versions"][player].rsplit(":", 1)[-1]
                                                      for player in PLAYERS}) != 1:
                raise ValueError("One network's frozen rollout names different weights for the alliances")
            frozen = copy.deepcopy(models)
            for player in PLAYERS:
                frozen[player].eval()
                frozen[player].load_state_dict(value["frozen_models"][player], strict=True)
                if any(tensor.is_floating_point() and not torch.isfinite(tensor).all()
                       for tensor in frozen[player].state_dict().values()):
                    raise ValueError("Nonfinite frozen policy weights")
                expected_version = f"{player}:generation-{value['generation']}:{_model_digest(frozen[player])}"
                if value["frozen_versions"][player] != expected_version:
                    raise ValueError("Frozen policy version does not match weights")
            expected_version = _fingerprint({"models": value["frozen_versions"], "mode": self.config.mode,
                                             "model_config": self.model_config, "compatibility": self.compatibility})
            if value["batch_version"] != expected_version:
                raise ValueError("Rollout batch identity is incompatible")
            if any(s["rollout_version"] != expected_version for name in ("pending", "batch_records") for s in value[name]):
                raise ValueError("Pending rollout contains mixed policy generations")
        elif value["batch_version"] is not None or value["frozen_versions"] is not None or value["pending"] or value["batch_records"]:
            raise ValueError("Pending rollout lacks frozen policies")
        env = None
        if value["env"] is not None:
            template = env_template if env_template is not None else self.env
            if template is None or _fingerprint(template.context()) != value["env_context"]:
                raise ValueError("Checkpoint requires a compatible environment template")
            env = template.clone()
            env.restore(value["env"])
            if _fingerprint(env.context()) != value["env_context"]:
                raise ValueError("Restored environment static context differs")
        elif value["env_context"] is not None or frozen is not None:
            raise ValueError("Active rollout environment is missing")
        parallel = []
        if not isinstance(value["parallel_envs"], list) or not isinstance(value["parallel_pending"], list):
            raise ValueError("Invalid parallel rollout state")
        if len(value["parallel_envs"]) != len(value["parallel_pending"]):
            raise ValueError("Parallel pending samples do not match environment count")
        for item, samples in zip(value["parallel_envs"], value["parallel_pending"], strict=True):
            if env is None or not isinstance(item, dict) or set(item) != {"state", "context"}:
                raise ValueError("Invalid parallel environment checkpoint")
            if item["context"] != value["env_context"] or not isinstance(samples, list):
                raise ValueError("Parallel rollout contexts differ")
            replacement = env.clone()
            replacement.restore(item["state"])
            if _fingerprint(replacement.context()) != item["context"]:
                raise ValueError("Parallel environment context differs after restore")
            for sample in samples:
                self._validate_sample(sample, labeled=False)
                if frozen is None or sample["rollout_version"] != value["batch_version"]:
                    raise ValueError("Parallel pending sample lacks the frozen batch policy")
            parallel.append(replacement)
        if parallel:
            if value["pending"] or parallel[0].serialize() != env.serialize():
                raise ValueError("Parallel primary environment state disagrees")
            env = parallel[0]
        has_samples = (any(value[name] for name in ("replay", "pending", "batch_records"))
                       or any(value["parallel_pending"]))
        if has_samples and env is None:
            raise ValueError("Replay requires an environment with a verified static context")
        rng = value["rng"]
        if set(rng) != {"python", "numpy", "torch", "cuda", "mps", "policy", "search", "replay", "environment"}:
            raise ValueError("Incomplete random-generator checkpoint")
        random.Random().setstate(rng["python"])
        np.random.RandomState().set_state(rng["numpy"])
        torch.Generator().set_state(rng["torch"])
        local_rngs = {}
        for name in ("policy", "search", "replay", "environment"):
            local_rngs[name] = random.Random()
            local_rngs[name].setstate(rng[name])
        if len(rng["cuda"]) != torch.cuda.device_count():
            raise ValueError("CUDA random-generator devices differ")
        for index, state in enumerate(rng["cuda"]):
            torch.Generator(device=f"cuda:{index}").set_state(state)
        needs_mps = any(next(model.parameters()).device.type == "mps" for model in models.values())
        if needs_mps != (rng["mps"] is not None):
            raise ValueError("MPS random-generator devices differ")
        if needs_mps:
            expected_mps = torch.mps.get_rng_state()
            if rng["mps"].dtype != expected_mps.dtype or rng["mps"].shape != expected_mps.shape:
                raise ValueError("Invalid MPS random-generator state")
        # All parsing, compatibility and object loading succeeded. Commit once.
        if self._device_runtime is not None:
            self._device_runtime.reset()
        self.models, self.optimizers, self.env = models, optimizers, env
        self.parallel_envs, self.parallel_pending = parallel, value["parallel_pending"]
        self.frozen_models, self.frozen_versions, self.batch_version = frozen, value["frozen_versions"], value["batch_version"]
        self.replay, self.pending, self.batch_records = value["replay"], value["pending"], value["batch_records"]
        self.generation, self.counters, self.action_history = value["generation"], value["counters"], value["action_history"]
        self.policy_random, self.search_random, self.replay_random = local_rngs["policy"], local_rngs["search"], local_rngs["replay"]
        self.environment_random = local_rngs["environment"]
        random.setstate(rng["python"])
        np.random.set_state(rng["numpy"])
        torch.set_rng_state(rng["torch"])
        if rng["cuda"]:
            torch.cuda.set_rng_state_all(rng["cuda"])
        if needs_mps:
            torch.mps.set_rng_state(rng["mps"])

    def save_checkpoint(self, path: str | Path) -> None:
        target = Path(path)
        target.parent.mkdir(parents=True, exist_ok=True)
        handle, temporary = tempfile.mkstemp(prefix=f".{target.name}.", dir=target.parent)
        os.close(handle)
        try:
            torch.save(self.checkpoint(), temporary, pickle_protocol=5)
            replace_file(temporary, target)
        finally:
            if os.path.exists(temporary):
                os.unlink(temporary)

    def load_checkpoint(self, path: str | Path, *, env_template: Any = None) -> None:
        # This format contains optimizer/RNG Python objects from our own runner.
        self.restore(torch.load(path, map_location="cpu", weights_only=False), env_template=env_template)
