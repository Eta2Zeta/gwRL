"""A person's game against a network through the play server's HTTP endpoints.

A scripted stand-in for the person plays whole games against a tiny untrained
network; the saved replay and move log are checked, and so are resuming a game,
taking an action back and the server's refusals. No browser and no GPU.
"""
from http.client import HTTPConnection
import importlib.util
import json
from pathlib import Path
import random
import re
import shutil
import subprocess
import tempfile
import threading
import unittest
from unittest.mock import patch

import torch

from studies.campaign import play, run, viewer
from studies.campaign.action_text import GROUPS, PHASES, TONES, ActionText
from studies.campaign.curriculum import make_env
from studies.campaign.model_export import save_model_export
from studies.campaign.replay import frame_at, snapshot
from studies.shared.multiplayer_mcts import PLAYERS
from tests.attack_positions import interrupted_attack

ROOT = Path(__file__).resolve().parents[1]


def tiny_export(path: Path) -> None:
    """A model export of an untrained 16x1 network, as a training run writes one."""
    config = run.RunConfig(seed=7, calendar_rounds=11, hidden_dim=16, message_layers=1, simulations=2, max_depth=2,
                           batch_size=4, epochs=1)
    template = make_env(config.seed, calendar_rounds=11)
    learner = run._learner(config, template)
    save_model_export(path, learner, {"config": run.asdict(config), "task": run.task_manifest(template),
                                      "training_environment_seeds": [config.seed],
                                      "runtime_source_sha256": run.source_hashes()})


def move_log_tool():
    spec = importlib.util.spec_from_file_location("replay_game_moves", ROOT / "tools/replay_game_moves.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class PlayServerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.threads = torch.get_num_threads()
        cls.scratch = tempfile.TemporaryDirectory()
        cls.export = Path(cls.scratch.name) / "models" / "generation-000000.pt"
        tiny_export(cls.export)
        torch.set_num_threads(1)

    @classmethod
    def tearDownClass(cls):
        torch.set_num_threads(cls.threads)
        cls.scratch.cleanup()

    def serve(self, name: str):
        session = play.PlaySession(Path(self.scratch.name) / name, [self.export], simulations=2)
        server = play.make_server(session, port=0)
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        self.addCleanup(thread.join, 5)
        self.addCleanup(session.close)
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        return session, server

    def call(self, server, path, body=None, *, headers=None):
        connection = HTTPConnection("127.0.0.1", server.server_port, timeout=60)
        try:
            sent = dict(headers or {})
            if body is None:
                connection.request("GET", path, headers=sent)
            else:
                sent.setdefault("Content-Type", "application/json")
                connection.request("POST", path, body=json.dumps(body), headers=sent)
            response = connection.getresponse()
            data = response.read()
            kind = response.getheader("Content-Type", "")
            return response.status, json.loads(data) if kind.startswith("application/json") and data else data
        finally:
            connection.close()

    def settled(self, server, state):
        """Follow the game until the person must choose or it is over, collecting the events."""
        events = list(state.get("steps", []))
        while state["status"] in ("network", "starting"):
            total = state["total"]
            status, state = self.call(server, f"/api/play/state?game={state['game']['id']}&since={total}"
                                              f"&version={state['version']}&wait=20")
            self.assertEqual(status, 200)
            self.assertEqual(state["since"], total)
            events.extend(state["steps"])
        return state, events

    def perform(self, server, state, item, rng=None):
        """Give the order of one thing on the page's list: an attack whole, with units of its other groups by
        `rng`; anything else as its own action. What the page would do with the answer is left to `kept`."""
        body = {"position": state["total"], "game": state["game"]["id"], "since": state["total"],
                "history": state["history"]}
        if not item.get("order"):
            return self.call(server, "/api/play/act", {**body, "action": item["id"]})
        nation, zone = item["order"]["nation"], item["order"]["zone"]
        send = {item["order"]["group"]: 1}
        for group in state["decision"]["actions"]:
            if rng and (group.get("order") or {}).get("zone") == zone and group["order"]["nation"] == nation:
                send[group["order"]["group"]] = rng.randint(int(group is item), group["count"])
        return self.call(server, "/api/play/attack", {**body, "nation": nation, "zone": zone, "send": send, "sure": True})

    @staticmethod
    def kept(steps, state, events):
        """The events a page holds after an answer: from its "since" on, the answer's take their place."""
        return [*steps[:state["since"]], *events]

    def test_a_scripted_person_plays_a_whole_game_and_it_is_saved(self):
        session, server = self.serve("whole-game")
        self.assertEqual(server.server_address[0], "127.0.0.1")
        status, page = self.call(server, "/")
        self.assertEqual(status, 200)
        self.assertIn(b"Play the campaign", page)
        for asset in ("/play.js", "/play-model.js", "/play.css", "/app.js", "/model.js", "/style.css", "/observatory"):
            self.assertEqual(self.call(server, asset)[0], 200, asset)
        status, options = self.call(server, "/api/play/options")
        self.assertEqual(status, 200)
        self.assertEqual([alliance["id"] for alliance in options["alliances"]], list(PLAYERS))
        self.assertEqual([(entry["path"], entry["playable"], entry["size"]) for entry in options["exports"]],
                         [(str(self.export.resolve()), True, "16x1")])
        self.assertIsNone(options["game"])
        self.assertEqual(self.call(server, "/api/play/state")[1], {"game": None})

        status, state = self.call(server, "/api/play/new", {"alliance": "axis", "seed": 1951,
                                                            "export": options["exports"][0]["path"], "simulations": 2})
        self.assertEqual(status, 200, state)
        game = state["game"]
        self.assertEqual((game["human"], game["seed"], game["simulations"]), ("axis", "1951", 2))
        replay = state["replay"]
        self.assertEqual(replay["schema"], "campaign-replay-v1")
        self.assertEqual(replay["metadata"]["human"], "axis")
        reference = make_env(1951, calendar_rounds=11)
        self.assertEqual(replay["initial"], snapshot(reference))

        rng = random.Random(1951)
        steps, chosen, kinds, took_back, group_keys = [], 0, set(), False, {key for key, _ in GROUPS}
        attacks, sample = 0, []
        state, events = self.settled(server, state)
        steps.extend(events)
        while state["status"] == "human":
            decision = state["decision"]
            actions = decision["actions"]
            self.assertEqual(decision["player"], "axis")
            self.assertEqual(decision["number"], state["total"])
            self.assertEqual(len({action["id"] for action in actions}), len(actions))
            self.assertTrue(all(action["label"] and action["group"] in group_keys for action in actions))
            # Every zone named for a unit bought without a place has its factory or shipyard named.
            self.assertLessEqual({zone for action in actions for zone in action["sites"]}, set(decision["production"]))
            # A phase that cannot be ended says why; one that can, or a question inside a phase, says nothing.
            can_end = any(action["role"] == "end_phase" for action in actions)
            self.assertEqual(bool(decision["blocked"]), decision["kind"] in PHASES and not can_end, decision["kind"])
            # In a phase of its own, the nation's purchases and what it is having built come with the decision.
            if decision["kind"] in PHASES:
                self.assertEqual(set(decision["queue"]), {"spent", "now", "earlier", "capacity"})
            else:
                self.assertIsNone(decision["queue"])
            kinds.add(decision["kind"])
            if len(sample) < 150:
                sample.append(decision)
            if chosen == 0:
                # A choice made for an earlier state, and one that is not on the list, change nothing.
                refused = self.call(server, "/api/play/act", {"action": actions[0]["id"], "position": state["total"] + 1,
                                                              "game": game["id"], "since": state["total"]})
                self.assertEqual(refused[0], 400)
                refused = self.call(server, "/api/play/act", {"action": "not-an-action", "position": state["total"],
                                                              "game": game["id"], "since": state["total"]})
                self.assertEqual(refused[0], 400)
            # The stand-in ends a phase one time in six, and otherwise plays any legal action.
            end = next((action for action in actions if action["role"] == "end_phase"), None)
            # Aircraft that can only support an attack are listed with it and cannot go alone.
            action = end if end is not None and rng.random() < 1 / 6 else \
                rng.choice([action for action in actions if not action.get("later")])
            before, held, mark = state, list(steps), rng.getstate()
            status, state = self.perform(server, before, action, rng)
            if action.get("order") and status == 400:
                # Two groups of the attack can need the same way home; the page says so and nothing changes.
                self.assertIn("Not every unit can go", state["error"])
                rng.setstate(mark)
                status, state = self.perform(server, before, action)
            self.assertEqual(status, 200, state)
            chosen += 1
            first = state["since"]
            state, events = self.settled(server, state)
            steps = self.kept(steps, {"since": first}, events)
            self.assertEqual(len(steps), state["total"])
            self.assertEqual(steps[first]["by"], "human")
            if action.get("order"):
                attacks += 1
                self.assertEqual((steps[first]["action"]["action"] or {}).get("kind"), "attack_zone")
                self.assertTrue(any(step.get("sent") for step in steps[first:]))
            else:
                self.assertEqual((first, steps[first]["action"]["id"]), (before["total"], action["id"]))
            if state["undo"] and not took_back and chosen > 20:
                # Taking the action back restores the same decision, and playing it again goes on from there.
                status, undone = self.call(server, "/api/play/undo", {"game": game["id"], "since": state["total"],
                                                                      "history": state["history"]})
                self.assertEqual(status, 200, undone)
                self.assertTrue(undone["truncated"])
                cut = undone["since"]
                undone, events = self.settled(server, undone)
                self.assertEqual(self.kept(steps, {"since": cut}, events), held)
                self.assertEqual([item["id"] for item in undone["decision"]["actions"]],
                                 [item["id"] for item in actions])
                rng.setstate(mark)
                status, state = self.perform(server, undone, action, rng)
                if status == 400:
                    status, state = self.perform(server, undone, action)
                self.assertEqual(status, 200, state)
                first = state["since"]
                state, events = self.settled(server, state)
                steps = self.kept(held, {"since": first}, events)
                took_back = True
        self.assertEqual(state["status"], "finished", state.get("error"))
        self.assertTrue(took_back)
        self.assertGreater(attacks, 2)
        self.assertGreaterEqual(len(kinds), 6, kinds)

        # The result, and the three files of the finished game.
        result = state["result"]
        self.assertEqual(result["human"], "axis")
        self.assertTrue(result["move_log_rebuilds_the_game"])
        folder = Path(game["folder"])
        self.assertEqual({path.name for path in folder.iterdir()},
                         {"game.json", "moves.jsonl", "steps.jsonl", "replay.json"})
        record = json.loads((folder / "game.json").read_text())
        self.assertEqual((record["status"], record["human"], record["result"]["returns"]),
                         ("finished", "axis", result["returns"]))

        saved = viewer.read_replay(folder / "replay.json")
        self.assertEqual(saved["steps"], steps)
        self.assertEqual(saved["initial"], replay["initial"])
        self.assertTrue(saved["metadata"]["terminal"] and saved["metadata"]["exact_replay_verified"])
        final = frame_at(saved, len(saved["steps"]))
        self.assertTrue(final["terminal"])
        self.assertEqual(final["wealth"], result["wealth"])
        scores = {player: final["wealth"][player]["wealth"] - sum(final["wealth"][other]["wealth"]
                                                                   for other in PLAYERS if other != player)
                  for player in PLAYERS}
        for player in PLAYERS:
            self.assertAlmostEqual(scores[player], result["returns"][player], places=9)
        searched = [step for step in saved["steps"] if step["by"] == "network" and step["search"]["values"]]
        self.assertTrue(searched)
        self.assertTrue(all(any(row["id"] == step["action"]["id"] for row in step["search"]["actions"])
                            for step in searched))
        self.assertTrue(all(step["search"] is None for step in saved["steps"] if step["by"] != "network"))

        # The move log names the seat, every action and the result, and the tool that reads training's logs rebuilds it.
        tool = move_log_tool()
        header, moves = tool.read_log(folder / "moves.jsonl")
        self.assertEqual((header["schema"], header["seed"], header["human"], header["calendar_rounds"]),
                         ("campaign-game-moves-v1", 1951, "axis", 11))
        played = [move for move in moves if move["kind"] in ("action", "chance")]
        self.assertEqual(len(played), len(steps))
        self.assertEqual([move.get("action") for move in played],
                         [step["action"]["id"] if step["action"] else None for step in steps])
        # Each choice is one move of the log, but for an attack, whose moves are the zone and each group's number:
        # the choice taken back left the log, and playing it again put it back.
        self.assertGreater(len([move for move in played if move.get("by") == "human" and not move.get("automatic")]), chosen)
        self.assertEqual({move["player"] for move in played if move.get("by") == "human"}, {"axis"})
        self.assertEqual({move["player"] for move in played if move.get("by") == "network"}, {"allies", "comintern"})
        self.assertEqual(moves[-1]["kind"], "result")
        self.assertEqual(moves[-1]["returns"], result["returns"])
        rebuilt = tool.replay(header, moves)
        self.assertEqual((rebuilt["outcome"], rebuilt["terminal"], rebuilt["played"]), ("replayed", True, len(steps)))
        self.assertTrue(rebuilt["matches_recorded_result"])
        self.assertEqual(rebuilt["final_planning_key"], result["final_planning_key"])

        # The Observatory's catalog on this server lists the game, and its recording is the saved replay.
        status, catalog = self.call(server, "/api/replays")
        self.assertEqual([(entry["id"], entry["terminal"]) for entry in catalog["replays"]], [(game["id"], True)])
        status, recording = self.call(server, f"/api/replays/{game['id']}")
        self.assertEqual((status, recording["steps"] == steps), (200, True))

        # The page-level checks read real decisions of this game too, when Node.js is here.
        if shutil.which("node"):
            self.assertTrue(any(action.get("order") for decision in sample for action in decision["actions"]))
            decisions = Path(self.scratch.name) / "decisions.json"
            decisions.write_text(json.dumps(sample))
            checked = subprocess.run(["node", str(ROOT / "tools/verify_campaign_play.mjs"), str(decisions)],
                                     capture_output=True, text=True)
            self.assertEqual(checked.returncode, 0, checked.stdout + checked.stderr)

    def test_a_game_resumes_from_its_saved_moves(self):
        session, server = self.serve("resumed")
        export = str(self.export.resolve())
        status, state = self.call(server, "/api/play/new", {"alliance": "comintern", "seed": 2024, "export": export})
        self.assertEqual(status, 200, state)
        game = state["game"]
        status, state = self.call(server, "/api/play/settings", {"auto_pass": True, "game": game["id"],
                                                                 "since": state["total"]})
        self.assertEqual((status, state["settings"]["auto_pass"]), (200, True))
        state, _ = self.settled(server, state)
        rng = random.Random(3)
        for _ in range(12):
            self.assertEqual(state["status"], "human")
            self.assertNotEqual(state["decision"]["kind"], "declaration_offer")  # Passed for the person.
            action = rng.choice([action for action in state["decision"]["actions"] if not action.get("later")])
            status, state = self.perform(server, state, action)
            self.assertEqual(status, 200, state)
            state, _ = self.settled(server, state)
        total, decision = state["total"], state["decision"]
        status, whole = self.call(server, "/api/play/state?since=0")
        session.close()
        folder = Path(game["folder"])
        # A server that stopped in mid-write leaves a cut last line; the game resumes from the last whole action.
        with (folder / "moves.jsonl").open("ab") as handle:
            handle.write(b'{"move":' + str(total).encode() + b',"kind":"act')

        again = play.PlaySession(folder.parent, [self.export], simulations=2)
        self.addCleanup(again.close)
        listed = again.options()["games"]
        self.assertEqual([(entry["id"], entry["status"], entry["human"]) for entry in listed],
                         [(game["id"], "in_play", "comintern")])
        resumed = again.resume(game["id"])
        with resumed.changed:
            resumed.changed.wait_for(lambda: resumed.status == "human", timeout=30)
        restored = json.loads(resumed.response(0))
        self.assertEqual(restored["total"], total)
        self.assertEqual(restored["steps"], whole["steps"])
        self.assertEqual(restored["replay"]["initial"], whole["replay"]["initial"])
        self.assertTrue(restored["settings"]["auto_pass"])
        self.assertEqual([action["id"] for action in restored["decision"]["actions"]],
                         [action["id"] for action in decision["actions"]])
        resumed.act(next(action["id"] for action in decision["actions"] if not action.get("order")), total)
        with resumed.changed:
            resumed.changed.wait_for(lambda: resumed.status in ("human", "finished"), timeout=30)
        self.assertGreater(len(resumed.steps), total)
        header, moves = move_log_tool().read_log(folder / "moves.jsonl")
        self.assertEqual(len([move for move in moves if move["kind"] in ("action", "chance")]), len(resumed.steps))

    def test_a_move_is_taken_back_with_the_moves_that_need_it(self):
        session, server = self.serve("taken-back")
        status, state = self.call(server, "/api/play/new", {"alliance": "axis", "seed": 20261209,
                                                            "export": str(self.export.resolve())})
        self.assertEqual(status, 200, state)
        game = state["game"]
        status, state = self.call(server, "/api/play/settings", {"auto_pass": True, "game": game["id"],
                                                                 "since": state["total"]})
        state, _ = self.settled(server, state)

        def make(choose):
            """Play the first of the person's actions that `choose` accepts; its event's number."""
            nonlocal state
            action = next(action for action in state["decision"]["actions"] if choose(action))
            number = state["total"]
            status, state = self.perform(server, state, action)
            self.assertEqual(status, 200, state)
            state, _ = self.settled(server, state)
            return number

        while (state["decision"]["kind"], state["decision"]["nation"]) != ("combat_movement", "japan"):
            actions = state["decision"]["actions"]
            chosen = next((action for action in actions if action["role"] == "end_phase"
                           or action["kind"] == "economy_finish_research"), actions[0])
            make(lambda action: action is chosen)
        # An attack overland starts the war; an Infantry from Korea boards the transport in sea zone P15,
        # which sails to sea zone P32 and lands it in Hunan; a Destroyer sails to sea zone P41.
        make(lambda action: action["kind"] == "movement_route" and action["tone"] == "attack")
        board = make(lambda action: action["kind"] == "naval_load" and action["from"] == "land_korea"
                     and action["to"] == "sea_p15")
        boarded = json.loads(session.game.steps[board])["action"]["action"]["parameters"]
        cargo, transport = boarded["unit"], boarded["transport"]
        start = make(lambda action: action["kind"] == "naval_start_move" and action["unit"] == transport)
        make(lambda action: action["kind"] == "naval_route" and action["text"] == "Sail to sea zone P32"
             and not action["detail"])
        make(lambda action: action["kind"] == "naval_declare_assault" and action["to"] == "land_china_hunan")
        make(lambda action: action["kind"] == "naval_start_move" and action["subject_label"] == "Destroyer"
             and action["from"] == "sea_p15")
        make(lambda action: action["kind"] == "naval_route" and action["text"] == "Sail to sea zone P41")
        total, window = state["total"], state["window"]
        self.assertLess(window, board)

        # Asked first: the fleet order is taken back whole, the landing goes with it, the Destroyer's
        # order is made again.
        status, answer = self.call(server, "/api/play/take-back", {"moves": [start], "check": True, "game": game["id"]})
        self.assertEqual(status, 200, answer)
        self.assertEqual(answer["plan"], {
            "taken": ["Naval Transport (carrying Infantry), sea zone P15: Start a fleet order with this ship",
                      "Send the fleet: Sail to sea zone P32"],
            "dependent": ["Infantry (aboard a Naval Transport), sea zone P32: Land in Hunan: amphibious assault"],
            "unplayed": [], "kept": 2})
        self.assertEqual(session.game.history, 0)
        self.assertEqual(len(session.game.steps), total, "a check changes nothing")
        self.assertEqual(self.call(server, "/api/play/take-back", {"moves": [window - 1], "check": True})[0], 400)

        status, state = self.call(server, "/api/play/take-back", {"moves": [start], "game": game["id"],
                                                                  "since": total})
        self.assertEqual(status, 200, state)
        state, _ = self.settled(server, state)
        self.assertEqual((state["history"], state["total"]), (1, total - 3))
        units = session.game.frame["units"]
        self.assertEqual((units[transport]["zone"], units[transport]["cargo"]), ("sea_p15", [cargo]))
        self.assertEqual((units[cargo]["carried_by"], units[cargo]["commitments"]), (transport, []))
        self.assertEqual([battle["zone"] for battle in session.game.frame["battles"].values()], ["land_china_beiping"],
                         "the attack overland stands, and no landing is declared")
        destroyer = [unit for unit in units.values() if unit["type"] == "destroyer" and unit["zone"] == "sea_p41"]
        self.assertEqual(len(destroyer), 1, "the Destroyer's order was made again")
        # The move log alone rebuilds the game as it now is.
        key = session.game.env.planning_key()
        session.close()
        again = play.PlaySession(Path(self.scratch.name) / "taken-back", [self.export], simulations=2)
        self.addCleanup(again.close)
        resumed = again.resume(game["id"])
        with resumed.changed:
            resumed.changed.wait_for(lambda: resumed.status == "human", timeout=30)
        self.assertEqual(resumed.env.planning_key(), key)
        self.assertEqual(len(resumed.steps), total - 3)
        self.assertEqual(json.loads(resumed.response(0))["window"], window)

    def test_an_attack_that_starts_wars_asks_first_and_names_them(self):
        session, _server = self.serve("wars")
        game = session.start(alliance="axis", seed=7, export=str(self.export.resolve()))

        def waiting():
            with game.changed:
                game.changed.wait_for(lambda: game.status in ("human", "finished", "failed"), timeout=60)
                self.assertEqual(game.status, "human", game.error)
                return game.decision(), len(game.steps)

        # Japan's first Combat Movement: before it, end every phase and finish research.
        decision, position = waiting()
        while decision["kind"] != "combat_movement":
            action = next((item for item in decision["actions"]
                           if item["role"] == "end_phase" or item["kind"] == "economy_finish_research"),
                          decision["actions"][0])
            game.act(action["id"], position)
            decision, position = waiting()
        self.assertEqual(decision["nation"], "japan")
        attacks = [item for item in decision["actions"] if item.get("war")]
        self.assertTrue(attacks)
        self.assertTrue(all("at war with" in item["confirm"] and item["to"].startswith("land_") for item in attacks))
        attack = next(item for item in attacks if item["to"] == "land_china_beiping" and item["kind"] == "movement_route")
        # Beiping is a warlord's, and land that was Chinese at the start: the attack is on all of China
        # that Japan is not at war with yet, far more than the zone's holder.
        self.assertIn("warlord_beiping_hopeh", attack["war"])
        self.assertGreater(len(attack["war"]), 3)
        self.assertIn("at war with", attack["confirm"])
        self.assertIn("the Zhili Clique", attack["confirm"])
        # And every unaligned warlord then picks a side (rulebook 4.9), which costs Japan more than most battles bring.
        self.assertIn("At the end of this Combat Phase each of the 8 unaligned warlords joins the KMT, the CCP or the Dadao",
                      attack["confirm"])
        at_war = set(game.frame["nations"]["japan"]["at_war_with"])
        self.assertFalse(at_war & set(attack["war"]))
        game.attack("japan", "land_china_beiping", {attack["order"]["group"]: 1}, position)
        decision, _position = waiting()
        self.assertEqual(set(game.frame["nations"]["japan"]["at_war_with"]) - at_war, set(attack["war"]))
        # Once at war, a further attack starts no war and asks nothing.
        again = [item for item in decision["actions"] if item.get("order") and item["to"] in
                 ("land_china_beiping", "land_china_suiyuan")]
        self.assertTrue(again)
        self.assertTrue(all(item["confirm"] is None and "war" not in item for item in again))

    @staticmethod
    def waiting(game):
        """The person's next decision and the number of events before it."""
        with game.changed:
            game.changed.wait_for(lambda: game.status in ("human", "finished", "failed"), timeout=60)
            if game.status != "human":
                raise AssertionError(game.error or game.status)
            return game.decision(), len(game.steps)

    def turn(self, game):
        """The person's moves of the turn since the last roll of the dice or move of the network, in words."""
        return game._said(game._orders([json.loads(line) for line in game.steps[game._base[0]:]]))

    def test_an_attack_is_one_order_that_can_grow_and_be_taken_back(self):
        session, _server = self.serve("whole-attacks")
        game = session.start(alliance="axis", seed=7, export=str(self.export.resolve()))
        game.configure({"auto_pass": True})
        decision, position = self.waiting(game)
        while (decision["kind"], decision["nation"]) != ("combat_movement", "japan"):
            game.act(next((item for item in decision["actions"] if item["role"] == "end_phase"
                           or item["kind"] == "economy_finish_research"), decision["actions"][0])["id"], position)
            decision, position = self.waiting(game)

        def groups(zone):
            return {item["order"]["group"]: item for item in decision["actions"] if (item.get("order") or {}).get("zone") == zone}

        beiping = groups("land_china_beiping")
        infantry = next(name for name, item in beiping.items() if item["subject_label"] == "Infantry" and item["count"] > 1)
        fighter = next(name for name, item in beiping.items() if item["subject_label"].startswith("Fighter"))
        self.assertTrue(beiping[fighter]["later"], "aircraft cannot start this war")
        # What cannot be done is said, and changes nothing.
        start, before = game.env.planning_key(), len(game.steps)
        for send, reason in (({fighter: 1}, "Send at least one unit|a land unit has to go too"), ({}, "Send at least one unit"),
                             ({infantry: 99}, "Not every unit can go to Beiping. Left over: "), ({"nobody": 1, infantry: 1}, "Left over: 1 unit")):
            with self.assertRaisesRegex(ValueError, reason):
                game.attack("japan", "land_china_beiping", send, position)
        self.assertEqual((game.env.planning_key(), len(game.steps)), (start, before))

        # A land unit and a fighter go in one order; the fighter supports the war the land unit starts.
        self.assertIsNone(game.attack("japan", "land_china_beiping", {infantry: 1, fighter: 1}, position))
        decision, position = self.waiting(game)
        first = self.turn(game)[-1]
        self.assertRegex(first, r"^Attack Beiping with an Infantry from \w+ and a Fighter from ")
        steps = [json.loads(line) for line in game.steps[before:]]
        self.assertEqual({step["action"]["action"]["kind"] for step in steps}, {"attack_zone", "attack_send"})
        self.assertEqual([step["group"] for step in steps if step.get("sent")], [infantry, fighter])
        battle = next(iter(game.frame["battles"].values()))
        self.assertEqual((battle["zone"], len(battle["attackers"])), ("land_china_beiping", 2))
        ordered = game.env.planning_key()

        # Another attack; then a second Infantry joins the first attack in its place, and the later order stands.
        other = next(item for item in decision["actions"] if item.get("order") and not item["later"] and not item["joins"]
                     and item["order"]["zone"] != "land_china_beiping" and item["order"]["group"] not in (infantry, fighter))
        game.attack("japan", other["order"]["zone"], {other["order"]["group"]: 1}, position)
        decision, position = self.waiting(game)
        second, history = self.turn(game)[-1], game.history
        self.assertTrue(groups("land_china_beiping")[infantry]["joins"])
        self.assertIsNone(game.attack("japan", "land_china_beiping", {infantry: 1}, position))
        decision, position = self.waiting(game)
        self.assertEqual(self.turn(game)[-2:], [first.replace("an Infantry", "2 Infantry"), second])
        self.assertEqual(game.history, history + 1)
        # The page that has seen the earlier history is told where the game changed.
        answer = json.loads(game.response(position, history))
        self.assertTrue(answer["truncated"])
        self.assertEqual((answer["since"], len(answer["steps"])), (before + answer["since"] - before, position - answer["since"]))
        self.assertEqual(answer["steps"][-1]["index"], position - 1)
        self.assertFalse(json.loads(game.response(position, game.history))["truncated"])

        # Undo gives back the attack as it was before the Infantry joined, then each order in turn.
        game.undo()
        self.waiting(game)
        self.assertEqual(self.turn(game)[-2:], [first, second])
        game.undo()
        decision, position = self.waiting(game)
        self.assertEqual(game.env.planning_key(), ordered)
        # Taking the first order back leaves a later one that still fits.
        game.attack("japan", other["order"]["zone"], {other["order"]["group"]: 1}, position)
        self.waiting(game)
        plan = game.take_back([before], check=True)
        self.assertEqual((plan["taken"], len(plan["dependent"]) + plan["kept"]), ([first], 1))
        game.take_back([before], check=False)
        self.waiting(game)
        self.assertNotIn(first, self.turn(game))
        self.assertEqual(second in self.turn(game), bool(plan["kept"]))

    def test_an_attack_that_others_interrupt_goes_on_with_the_units_still_wanted(self):
        session, _server = self.serve("interrupted")
        with patch.object(play, "make_env", lambda seed, calendar_rounds: interrupted_attack(seed=seed, rounds=calendar_rounds)):
            game = session.start(alliance="allies", seed=7, export=str(self.export.resolve()))
        game.configure({"auto_pass": True})
        decision, position = self.waiting(game)
        while decision["kind"] != "combat_movement":  # The network may declare war first, which asks the KMT too.
            game.act(decision["actions"][-1]["id"], position)
            decision, position = self.waiting(game)
        self.assertEqual((decision["nation"], decision["attack"]), ("kmt", None))
        groups = {item["subject_label"]: item for item in decision["actions"]
                  if (item.get("order") or {}).get("zone") == "land_kwangtung"}
        self.assertEqual({label: item["count"] for label, item in groups.items()}, {"Cavalry": 1, "Infantry": 3})
        names = {label: item["order"]["group"] for label, item in groups.items()}
        game.attack("kmt", "land_kwangtung", {names["Infantry"]: 3}, position)
        # The first Infantry brings the CCP's choice of a capital, which the network makes; the page then
        # asks about the rest, with the two Infantry still wanted.
        decision, position = self.waiting(game)
        chosen = json.loads(game.steps[-1])
        self.assertEqual((chosen["by"], chosen["actor"], chosen["action"]["action"]["kind"]),
                         ("network", "comintern", "politics_choose_capital"))
        self.assertEqual((decision["attack"], decision["title"], decision["held"]), ("land_kwangtung", "Attack on Kwangtung", []))
        self.assertIn("goes on", decision["prompt"])
        self.assertEqual({item["subject_label"]: (item["count"], item["wanted"]) for item in decision["actions"]},
                         {"Cavalry": (1, 0), "Infantry": (2, 2)})
        self.assertIn("the attack on Kwangtung", decision["blocked"])
        game.attack("kmt", "land_kwangtung", {names["Infantry"]: 2}, position)
        decision, _position = self.waiting(game)
        self.assertIsNone(decision["attack"])
        self.assertEqual([(battle["zone"], len(battle["attackers"])) for battle in game.frame["battles"].values()],
                         [("land_kwangtung", 3)])

    def test_only_this_machine_and_only_listed_things(self):
        session, server = self.serve("refusals")
        self.assertEqual(self.call(server, "/", headers={"Host": "elsewhere.example"})[0], 403)
        self.assertEqual(self.call(server, "/api/play/new", {"alliance": "axis", "seed": 1, "export": "x"},
                                   headers={"Origin": "https://elsewhere.example"})[0], 403)
        for path in ("/AGENTS.md", "/studies/campaign/play.py", "/api/replays/../../AGENTS.md", "/api/replays/none"):
            self.assertEqual(self.call(server, path)[0], 404, path)
        export = str(self.export.resolve())
        for body in ({"alliance": "neutral", "seed": 1, "export": export},
                     {"alliance": "axis", "seed": 1, "export": str(ROOT / "AGENTS.md")},
                     {"alliance": "axis", "seed": -4, "export": export},
                     {"alliance": "axis", "seed": 1, "export": export, "simulations": 10 ** 9}):
            status, answer = self.call(server, "/api/play/new", body)
            self.assertEqual(status, 400, body)
            self.assertTrue(answer["error"])
        self.assertEqual(self.call(server, "/api/play/act", {"action": "x", "position": 0})[0], 400)
        self.assertEqual(self.call(server, "/api/play/resume", {"id": "../whole-game"})[0], 400)
        self.assertIsNone(session.game)
        self.assertFalse((Path(self.scratch.name) / "refusals").exists())


def items(env, text, state):
    """The decision's actions as the page lists them: with the units that can attack a zone in place of
    the order to attack it."""
    return [text.describe(action.features(), state) for action in env.legal_actions()
            if (action.raw or {}).get("kind") != "attack_zone"] + text.attacks(env.raw.zone_orders(), state)


def attack(env, item, count=1):
    """Order the attack of one item of `ActionText.attacks` with `count` of its units and nobody else."""
    order = item["order"]
    env.apply_action(next(action for action in env.legal_actions() if (action.raw or {}).get("kind") == "attack_zone"
                          and (action.raw["nation"], action.raw["parameters"]["zone"]) == (order["nation"], order["zone"])))
    while (env.legal_actions()[0].raw or {}).get("kind") == "attack_send":
        wanted = count if env.raw.zone_orders()[0]["groups"][0]["name"] == order["group"] else 0
        env.apply_action(next(action for action in env.legal_actions() if action.raw["parameters"]["count"] == wanted))


def japan_decision(env, text, kind):
    """Play on, passing offers, ending phases and finishing research, to Japan's
    next decision of this kind: the state, the legal actions and their descriptions."""
    while True:
        if env.decision_kind() == "chance":
            env.resolve_chance()
            continue
        actions = env.legal_actions()
        state = snapshot(env)
        if env.decision_kind() == kind and state["current_nation"] == "japan" \
                and env.current_decision_player() == "axis":
            return state, actions, sorted(items(env, text, state), key=text.sort_key)
        env.apply_action(next((action for action in actions if action.kind == "pass_interrupt"), None)
                         or next((action for action in actions if action.id.endswith(":play:end_phase")
                                  or (action.raw or {}).get("kind") == "economy_finish_research"), actions[0]))


class ActionTextTests(unittest.TestCase):
    def test_every_legal_action_of_random_play_is_described(self):
        env = make_env(77, calendar_rounds=2)
        text = ActionText(env.context())
        nodes = env.context()["geography"]["nodes"]
        rng = random.Random(77)
        groups = {key for key, _ in GROUPS}
        described, kinds, tones, whys, casualties, own_land, sent = 0, set(), set(), set(), 0, 0, set()
        while not env.is_terminal():
            if env.decision_kind() == "chance":
                env.resolve_chance()
                continue
            state = snapshot(env)
            actions = env.legal_actions()
            for action in actions:
                item = text.describe(action.features(), state)
                self.assertEqual(item["id"], action.id)
                self.assertIn(item["group"], groups)
                self.assertTrue(item["label"].strip() and item["text"].strip())
                self.assertNotIn("_", item["label"], item)  # No identifier reaches a person.
                self.assertTrue(all(zone in nodes for zone in item["zones"]))
                self.assertTrue(all(zone in nodes for zone in item["sites"]))
                self.assertTrue(item["to"] is None or item["to"] in nodes)
                self.assertEqual(item["role"] == "end_phase", action.id.endswith(":play:end_phase"))
                self.assertEqual(item["role"] == "pass", action.kind == "pass_interrupt")
                # The colour of its row and of the zone it aims at: an attack is always one.
                self.assertIn(item["tone"], TONES)
                if item.get("attacks") or item.get("confirm") and "war" in str(item["confirm"]):
                    self.assertEqual(item["tone"], "attack", item["label"])
                if item["kind"] in ("air_land", "air_land_noncombat", "naval_load", "naval_unload", "economy_place"):
                    self.assertEqual(item["tone"], "go", item["label"])
                if item.get("purchase"):
                    self.assertTrue(item["purchase"]["name"] and item["purchase"]["payments"], item["label"])
                kinds.add(item["kind"])
                tones.add(item["tone"])
                described += 1
            # In a movement phase every unit of the moving nations either acts or is listed with why.
            kind = env.decision_kind()
            sending = {item["text"] for item in (text.describe(action.features(), state) for action in actions)
                       if item["kind"] == "attack_send"}
            sent |= {re.sub(r"\d+", "N", sentence.split(" to ")[0]) for sentence in sending}
            if kind in ("combat_movement", "non_combat_movement") and not sending:
                listing = items(env, text, state)
                nation = state["current_nation"]
                acting = {unit for item in listing if not item.get("later")
                          for unit in item.get("members") or [item["unit"]] if unit}
                held = text.held(kind, listing, state, nation)
                listed = [unit for entry in held for unit in entry["units"]]
                moving = {item["nation"] for item in listing if item["nation"]} | {nation}
                self.assertEqual(len(listed), len(set(listed)))
                self.assertFalse(acting & set(listed))
                self.assertEqual(set(listed) | (acting & set(state["units"])),
                                 {unit for unit, record in state["units"].items() if record["owner"] in moving})
                for entry in held:
                    self.assertIn(entry["group"], groups)
                    self.assertNotIn("_", entry["text"] + entry["label"], entry)
                    self.assertTrue(entry["text"].startswith("Each " if len(entry["units"]) > 1 else "It "))
                    whys.add(entry["why"].split(" (")[0].split(":")[0].split(";")[0])
            # In Combat Movement no land move the engine offers ends in land the page names as the
            # mover's own, next to where the unit stands.
            if kind == "combat_movement" and not sending:
                for zone, notes in text.zone_notes(kind, listing, state, nation).items():
                    self.assertNotIn("_", notes["land"])
                    own_land += 1
                for item in listing:
                    if item["kind"] == "movement_route" and item["unit"] in state["units"]:
                        owner = state["units"][item["unit"]]["owner"]
                        self.assertNotIn(item["to"], text.own_land_next_to(state, owner, item["from"]), item["label"])
            # At a land casualty, the page's limits leave exactly the units the engine offers.
            if kind == "land_casualty":
                battle = actions[0].raw["parameters"]["battle"]
                offered = {action.raw["parameters"]["unit"] for action in actions}
                self.assertEqual(set(text.casualty_limits(state, battle)["candidates"]), offered)
                self.assertNotIn("_", text.casualty_note(state, battle, sorted(offered), actions[0].raw["nation"]))
                casualties += 1
            env.apply_action(rng.choice(actions))
        self.assertGreater(casualties, 0)
        self.assertGreater(own_land, 0)
        self.assertGreater(described, 5000)
        self.assertGreater(len(kinds), 30)
        self.assertLessEqual({"go", "attack", "air", "money", "chance", "plain"}, tones)
        self.assertGreater(len(whys), 3, whys)
        self.assertEqual(sent, {"send none", "send it", "send N of N", "send all N"})

    def test_a_unit_bought_for_no_place_names_the_zones_that_can_build_it(self):
        env = make_env(7, calendar_rounds=2)
        text = ActionText(env.context())
        # Japan's first purchases: before them, pass every offer, end every phase and finish research.
        while True:
            if env.decision_kind() == "chance":
                env.resolve_chance()
                continue
            actions = env.legal_actions()
            if any((action.raw or {}).get("kind") == "economy_purchase" and action.raw.get("nation") == "japan"
                   for action in actions):
                break
            env.apply_action(next((action for action in actions if action.kind == "pass_interrupt"), None)
                             or next((action for action in actions if action.id.endswith(":play:end_phase")
                                      or (action.raw or {}).get("kind") == "economy_finish_research"), actions[0]))
        state = snapshot(env)
        described = [text.describe(action.features(), state) for action in actions]
        placeless = {item["text"].split(" · ")[0]: item for item in described if item["to"] is None}
        factories = {"land_jap_tokyo", "land_jap_kyushu", "land_manchuria_rehe"}
        shipyards = {"land_jap_tokyo", "land_jap_kyushu", "land_jap_honshu"}
        # The build chart places a land unit or an aircraft at a factory and a ship at a shipyard.
        self.assertEqual(set(placeless["Buy: Infantry"]["sites"]), factories)
        self.assertEqual(set(placeless["Buy: Fighter"]["sites"]), factories)
        self.assertEqual(set(placeless["Buy: Destroyer"]["sites"]), shipyards)
        self.assertEqual(set(placeless["Buy: Battleship"]["sites"]), shipyards)
        self.assertEqual(set(placeless["Pay the next stage of the Fleet Carrier"]["sites"]), shipyards)
        self.assertEqual(placeless["Buy: Militia"]["sites"], [])  # Militia needs no factory.
        self.assertEqual(placeless["Buy: Upgrade an Infantry to Motorized Infantry"]["sites"], [])
        self.assertTrue(all(item["zones"] == item["sites"] for item in placeless.values()))
        # For the page's table of purchases: the name, each payment and the printed values one by one.
        self.assertEqual(placeless["Buy: Infantry"]["purchase"],
                         {"name": "Infantry", "payments": [3], "stats": {"attack": 2, "defence": 4, "movement": 1}})
        self.assertEqual(placeless["Buy: Battleship"]["purchase"]["payments"], [6, 6, 6])
        self.assertEqual(placeless["Buy: Naval Transport"]["purchase"]["stats"]["carries"], 2)
        self.assertTrue(all(item["tone"] == "money" for item in placeless.values() if item["role"] != "end_phase"))
        # A facility is bought for its own zone, whatever stands there.
        self.assertTrue(all(not item["sites"] for item in described if item["to"] is not None))
        # What Japan collects as its turn ends, and where that comes from.
        self.assertEqual(text.income(state, "japan"), {
            "total": 15, "parts": "15 from the 11 zones Japan holds; 0 from Chinese land: +1 for each of Beiping, "
                                  "Hopeh, Shantung, Nanking, Hunan and Kwangtung it holds"})
        self.assertIsNone(text.income(state, "mongolia"))  # Mongolia keeps no treasury.
        production = text.production(state, "japan")
        self.assertEqual(set(production), factories | shipyards)
        self.assertEqual(production["land_manchuria_rehe"], "Minor Factory (up to 1 unit this turn)")
        self.assertEqual(production["land_jap_honshu"], "2 × Major Shipyard (up to 5 ships each this turn)")
        self.assertEqual(production["land_jap_tokyo"],
                         "Major Factory (up to 5 units this turn), Major Shipyard (up to 5 ships this turn)")

    def test_an_upgrade_is_named_as_an_upgrade_where_it_is_placed(self):
        env = make_env(7, calendar_rounds=2)
        text = ActionText(env.context())
        # Japan buys the upgrade of a Militia to Infantry in its first Production.
        state, actions, described = japan_decision(env, text, "production")
        # A research attempt says which rolls pass the stage, and the engine passes exactly those.
        research = {item["id"]: item for item in described if item["kind"] == "economy_research"}
        self.assertTrue(research)
        # It says what the technology gives, from the catalog, and is coloured as a roll of the die.
        self.assertTrue(all(item["about"] and item["tone"] == "chance" for item in research.values()))
        numbers = set()
        for action in actions:
            if action.id not in research:
                continue
            technology = action.raw["parameters"]["technology"]
            number = int(re.fullmatch(r"passes the stage on a roll of 1 to (\d+): \1 chances in 12",
                                      research[action.id]["note"]).group(1))
            if number in numbers:
                continue  # One technology for each number is enough.
            numbers.add(number)
            for face in (1, number, number + 1, 12):
                copy = env.clone()
                copy.apply_action(next(item for item in copy.legal_actions() if item.id == action.id))
                copy.apply_chance_outcome(copy.planning_key(), [[face]])
                stage = (snapshot(copy)["nations"]["japan"].get("technology_stages") or {}).get(technology) or 0
                self.assertEqual(stage, int(face <= number), (technology, face))
        self.assertEqual(numbers, {7, 8, 9})
        while not any(item["kind"] == "economy_purchase" for item in described):  # Research comes first.
            env.apply_action(next(action for action in actions
                                  if (action.raw or {}).get("kind") == "economy_finish_research"))
            state, actions, described = japan_decision(env, text, "production")
        self.assertEqual(text.queue(state, "japan")["now"], [])
        bought = next(item for item in described if item["text"].startswith("Buy: Upgrade a Militia to Infantry"))
        env.apply_action(next(action for action in actions if action.id == bought["id"]))
        # What is bought shows at once, with what waits from before the game and what the factories can place.
        state, actions, described = japan_decision(env, text, "production")
        queue = text.queue(state, "japan")
        self.assertEqual(queue["now"], [{"text": "Upgrade: Militia to Infantry", "count": 1, "cost": "2 IPP",
                                         "after": "placed in this turn's Place Units"}])
        self.assertEqual(queue["spent"], 2)
        self.assertEqual(queue["earlier"], [
            {"text": "Fleet Carrier", "count": 1, "cost": "5 IPP paid so far",
             "after": "10 IPP still to pay, in 2 payments"},
            {"text": "Heavy Cruiser", "count": 1, "cost": "5 IPP paid so far",
             "after": "5 IPP still to pay, in 1 payment"}])
        self.assertEqual(queue["capacity"],
                         "This turn your factories place up to 9 units and your shipyards up to 20 ships.")
        # Paying the Heavy Cruiser's last stage moves it under this turn, with its price from the build chart.
        stage = next(item for item in described if item["text"] == "Pay the next stage of the Heavy Cruiser")
        env.apply_action(next(action for action in actions if action.id == stage["id"]))
        state, actions, described = japan_decision(env, text, "production")
        queue = text.queue(state, "japan")
        self.assertIn({"text": "Heavy Cruiser: a further stage paid", "count": 1, "cost": "5 IPP",
                       "after": "placed in this turn's Place Units"}, queue["now"])
        self.assertEqual(queue["spent"], 7)
        self.assertEqual([line["text"] for line in queue["earlier"]], ["Fleet Carrier"])
        # In Place Units it is no Infantry to place: it replaces a Militia, and each row names one.
        state, actions, described = japan_decision(env, text, "place_units")
        placements = [item for item in described if item["kind"] == "economy_place"
                      and item["subject_label"].startswith("Upgrade")]
        self.assertTrue(placements)
        self.assertEqual({item["subject_label"] for item in placements}, {"Upgrade: Militia to Infantry"})
        self.assertTrue(all(item["text"].startswith("the Militia in ") and item["to"].startswith("land_")
                            for item in placements))
        self.assertTrue(all(item["label"] == f"Upgrade: Militia to Infantry: {item['text']}" for item in placements))
        # What is paid for must be placed before the phase can end, and the reason says so.
        self.assertFalse(any(item["role"] == "end_phase" for item in described))
        self.assertEqual(text.blocked("place_units", described, state, "axis"),
                         "Place Units cannot end while something you paid for can still be placed: "
                         "place what is listed here.")
        env.apply_action(next(action for action in actions if action.id == placements[0]["id"]))
        state, actions, described = japan_decision(env, text, "place_units")
        self.assertFalse(any(item["subject_label"].startswith("Upgrade") for item in described
                             if item["kind"] == "economy_place"))
        # The Heavy Cruiser is still to place, so the phase still cannot end.
        ship = next(item for item in described if item["kind"] == "economy_place")
        self.assertEqual(ship["subject_label"], "Place: Heavy Cruiser")
        self.assertFalse(any(item["role"] == "end_phase" for item in described))
        env.apply_action(next(action for action in actions if action.id == ship["id"]))
        state, actions, described = japan_decision(env, text, "place_units")
        self.assertFalse(any(item["kind"] == "economy_place" for item in described))
        self.assertTrue(any(item["role"] == "end_phase" for item in described))
        self.assertEqual([line["text"] for line in text.queue(state, "japan")["earlier"]], ["Fleet Carrier"])

    def test_an_aircraft_sent_beyond_its_return_is_why_combat_movement_cannot_end(self):
        env = make_env(20261209, calendar_rounds=2)
        text = ActionText(env.context())
        state, actions, described = japan_decision(env, text, "combat_movement")
        # An attack overland starts the war that opens attacks from the air; both are coloured as attacks.
        overland = next(item for item in described if item["kind"] == "movement_route" and item.get("attacks"))
        self.assertEqual(overland["tone"], "attack")
        attack(env, overland)
        state, actions, described = japan_decision(env, text, "combat_movement")
        missions = [item for item in described if item["kind"] == "air_ground_attack" and not item["joins"]]
        self.assertTrue(missions and all(item["tone"] == "attack" for item in missions))
        # The longest flight leaves the aircraft with no airfield or carrier in reach after its battle.
        far = max(missions, key=lambda item: len(item["route"]))
        attack(env, far)
        state, actions, described = japan_decision(env, text, "combat_movement")
        self.assertFalse(any(item["role"] == "end_phase" for item in described))
        unit = state["units"][far["unit"]]
        left = unit["movement_remaining"]
        self.assertEqual(text.blocked("combat_movement", described, state, "axis"),
                         "Combat Movement cannot end while an aircraft sent on a mission may have nowhere to land "
                         f"afterwards, as your airfields and carriers stand now: {text.unit_type(unit['type'])} over "
                         f"{text.zone(far['to'])}, {left} {'move' if left == 1 else 'moves'} left. Take back its "
                         "mission, or bring a carrier within its reach first.")

    def test_a_ship_that_lands_its_cargo_moves_no_further_and_the_page_says_why(self):
        env = make_env(20261209, calendar_rounds=2)
        text = ActionText(env.context())

        def now():
            state = snapshot(env)
            return state, items(env, text, state)

        def play(item):
            env.apply_action(next(action for action in env.legal_actions() if action.id == item["id"]))

        def offered(items, unit):
            return any(item["kind"] == "naval_start_move" and item["unit"] == unit for item in items)

        note = ("Once a unit lands or goes ashore from a ship, that ship moves no further this turn "
                "(rulebook 9.4.3, page 58): sail it where it should end the turn first.")
        # Japan goes to war with China overland, puts an Infantry from Korea aboard its transport in
        # sea zone P15 and sails it to sea zone P32, beside Hunan.
        state, actions, described = japan_decision(env, text, "combat_movement")
        attack(env, next(item for item in described if item["kind"] == "movement_route" and item.get("attacks")))
        state, described = now()
        load = next(item for item in described if item["kind"] == "naval_load" and item["from"] == "land_korea"
                    and item["to"] == "sea_p15")
        cargo, transport = load["unit"], load["units"][1]
        play(load)
        self.assertEqual(text.group_notes("combat_movement", now()[1]), {})  # Nothing aboard can land yet.
        play(next(item for item in now()[1] if item["kind"] == "naval_start_move" and item["unit"] == transport))
        play(next(item for item in now()[1] if item["kind"] == "naval_route" and item["text"] == "Sail to sea zone P32"
                  and not item["detail"]))
        state, described = now()
        landing = next(item for item in described if item["kind"] == "naval_declare_assault"
                       and item["to"] == "land_china_hunan")
        # Before the landing: the ship may still sail, and the heading of the units aboard warns what landing costs.
        self.assertTrue(offered(described, transport))
        self.assertEqual(text.group_notes("combat_movement", described), {"cargo": note})
        play(landing)
        state, described = now()
        self.assertFalse(offered(described, transport))
        held = {unit: entry for entry in text.held("combat_movement", described, state, "japan")
                for unit in entry["units"]}
        self.assertEqual((held[transport]["group"], held[transport]["from"], held[transport]["label"]),
                         ("sea", "sea_p32", "Naval Transport (carrying Infantry)"))
        self.assertEqual(held[transport]["text"], "It is landing its cargo in Hunan, and a ship that unloads moves "
                                                  "no further this turn (rulebook 9.4.3, page 58).")
        self.assertEqual((held[cargo]["group"], held[cargo]["text"]),
                         ("cargo", "It lands in Hunan in an amphibious assault, in the Combat phase."))
        # A unit with no attack in reach and nothing to board says so; a Militia, why it may not attack.
        reasons = {state["units"][unit]["type"]: entry["text"] for unit, entry in held.items()
                   if state["units"][unit]["zone"].startswith("land_")}
        self.assertTrue(reasons["infantry"].endswith("can neither attack from here nor board a transport; moves "
                                                     "into your own or friendly land come in Noncombat Movement."))
        self.assertTrue(reasons["militia"].endswith("can neither attack from here nor board a transport: Militia "
                                                    "start and end a combat move only in their Home Country "
                                                    "(rulebook 9.2, page 54)."))
        # A Destroyer sails on to sea zone P41, where no port of Japan's lies.
        destroyer = next(item for item in described if item["kind"] == "naval_start_move"
                         and item["subject_label"] == "Destroyer" and item["from"] == "sea_p15")["unit"]
        play(next(item for item in described if item["kind"] == "naval_start_move" and item["unit"] == destroyer))
        play(next(item for item in now()[1] if item["kind"] == "naval_route" and item["text"] == "Sail to sea zone P41"))
        # Under the ships: shore bombardment is chosen as the landing begins in the Combat phase, from the ships
        # that can bombard in its sea zone then, so the note says which are there now; a Battleship sails in.
        state, described = now()
        bombardment = text.group_notes("combat_movement", described, state, "japan")["sea"]
        self.assertTrue(bombardment.startswith("Shore bombardment comes in the Combat phase, as each landing "
                                               "begins: you choose up to one ship for each unit landing"))
        self.assertIn("Your landings: Hunan (1 unit) from sea zone P32, where none can bombard now.", bombardment)
        play(next(item for item in described if item["kind"] == "naval_start_move"
                  and item["unit"] == "setup_japan_sea_p15_battleship_1"))
        play(next(item for item in now()[1] if item["kind"] == "naval_route" and item["text"] == "Sail to sea zone P32"))
        state, described = now()
        self.assertIn("Your landings: Hunan (1 unit) from sea zone P32, where 1 Battleship can bombard now.",
                      text.group_notes("combat_movement", described, state, "japan")["sea"])
        # In Noncombat Movement the transport still may not sail, nor the Destroyer, which moved in Combat Movement.
        state, actions, described = japan_decision(env, text, "non_combat_movement")
        self.assertFalse(offered(described, transport) or offered(described, destroyer))
        held = {unit: entry for entry in text.held("non_combat_movement", described, state, "japan")
                for unit in entry["units"]}
        self.assertEqual(held[transport]["why"], "landed its cargo in Hunan this turn, and a ship that unloads "
                                                 "moves no further this turn (rulebook 9.4.3, page 58)")
        self.assertEqual(held[destroyer]["text"], "It moved in Combat Movement, and Noncombat Movement is for units "
                                                  "that did not (rulebook 11.1, page 74).")

    def test_an_aircraft_left_in_the_air_is_why_noncombat_movement_cannot_end(self):
        env = make_env(7, calendar_rounds=2)
        text = ActionText(env.context())

        def japan(kind):
            return japan_decision(env, text, kind)

        # An aircraft sent on patrol stays over its sea zone, named as on patrol, and holds no phase up.
        state, actions, described = japan("combat_movement")
        patrol = next(item for item in described if item["kind"] == "air_start_patrol")
        env.apply_action(next(action for action in actions if action.id == patrol["id"]))
        state, actions, described = japan("non_combat_movement")
        patrolling = [item for item in described if item["unit"] == patrol["unit"]]
        self.assertEqual({item["kind"] for item in patrolling}, {"air_end_patrol"})
        self.assertTrue(all(item["subject_label"].endswith("(on patrol)") for item in patrolling))
        self.assertTrue(any(item["role"] == "end_phase" for item in described))
        self.assertIsNone(text.blocked("non_combat_movement", described, state, "axis"))
        # A flight that does not land is told from a landing, and listed after the landings of its stack.
        flight = next(item for item in described if item["kind"] == "air_fly" and item["to"].startswith("land_")
                      and item["unit"] != patrol["unit"])
        self.assertTrue(flight["text"].endswith("without landing") and flight["secondary"])
        stack = [item for item in described if item["subject"] == flight["subject"]]
        landings = [item for item in stack if item["kind"] == "air_land_noncombat"]
        self.assertTrue(landings and not any(item["secondary"] for item in landings))
        self.assertLess(max(stack.index(item) for item in landings),
                        min(stack.index(item) for item in stack if item["secondary"]))
        self.assertNotIn("in the air", flight["subject_label"])
        # Once it has flown without landing, the phase cannot end, and the reason names the aircraft.
        env.apply_action(next(action for action in actions if action.id == flight["id"]))
        state, actions, described = japan("non_combat_movement")
        self.assertFalse(any(item["role"] == "end_phase" for item in described))
        reason = text.blocked("non_combat_movement", described, state, "axis")
        kind = text.unit_type(state["units"][flight["unit"]]["type"])
        self.assertEqual(reason, f"Noncombat Movement cannot end while an aircraft is in the air: {kind} over "
                                 f"{text.zone(flight['to'])}. Land it first.")
        airborne = [item for item in described if item["unit"] == flight["unit"]]
        self.assertTrue(airborne and all(item["subject_label"] == f"{kind} (in the air)" for item in airborne))
        # Landed, it lets the phase end again.
        landing = next(item for item in airborne if item["kind"] == "air_land_noncombat")
        env.apply_action(next(action for action in actions if action.id == landing["id"]))
        state, actions, described = japan("non_combat_movement")
        self.assertTrue(any(item["role"] == "end_phase" for item in described))
        self.assertIsNone(text.blocked("non_combat_movement", described, state, "axis"))

    def test_a_casualty_choice_says_which_units_cannot_take_the_hit(self):
        # The owner's battle of 6 December 2026 in Shantung, combat round 3: Japan's Infantry came overland
        # from Hunan, its Marine from the sea, its Tactical Bomber from the air, and the KMT hit back.
        text = ActionText(make_env(1, calendar_rounds=1).context())
        zone = "land_china_shantung"

        def unit(kind, *commitments):
            return {"type": kind, "owner": "japan", "zone": zone, "commitments": ["combat_move", *commitments],
                    "turn_flags": {}}
        units = {"infantry-1": unit("infantry"), "infantry-2": unit("infantry"),
                 "marine": unit("marine", "amphibious_assault"), "bomber": unit("tactical_bomber")}
        hit = {"victim_attacker": True, "firing_nation": "kmt", "targeted": False, "target_classes": [],
               "eligible": list(units)}
        battle = {"zone": zone, "attacker": "japan", "defender": "kmt", "attackers": list(units), "defenders": [],
                  "flags": {"amphibious_assault": 1},
                  "data": {"round": 3, "hits": [hit], "hit_index": 0, "pending_dead": [],
                           "origins": {"infantry-1": "land_china_hunan", "infantry-2": "land_china_hunan",
                                       "marine": "sea_p14"}}}
        state = {"units": units, "battles": {"battle": battle}, "clock": {"player_turn_serial": "18"},
                 "nations": {"japan": {"technology_stages": {}}}}
        limits = text.casualty_limits(state, "battle")
        self.assertEqual(sorted(limits["candidates"]), ["bomber", "marine"])
        self.assertEqual(limits["reasons"], {"infantry-1": "landing_first", "infantry-2": "landing_first"})
        note = text.casualty_note(state, "battle", ["marine", "bomber"], "japan")
        self.assertEqual(note, "Your 2 Infantry, which attacked from Hunan, cannot take this hit while your Marine "
                               "from the sea is still fighting: in an amphibious assault, the land units landing from "
                               "the sea are taken as casualties before the other land units, those attacking overland "
                               "or dropped from the air, in every combat round (rulebook 10.8.3, page 70). Aircraft "
                               "can be chosen at any time.")
        described = [{"kind": "land_take_casualty", "item": uid} for uid in ("marine", "bomber")]
        self.assertEqual(text.group_notes("land_casualty", described, state, "japan", "battle"), {"casualty": note})
        # Once the Marine is gone, the Infantry can take hits, and the note has nothing to say.
        battle["attackers"].remove("marine")
        self.assertEqual(sorted(text.casualty_limits(state, "battle")["candidates"]),
                         ["bomber", "infantry-1", "infantry-2"])
        self.assertEqual(text.casualty_note(state, "battle", ["infantry-1", "infantry-2", "bomber"], "japan"), "")

    def test_combat_movement_names_the_own_land_next_to_a_zone(self):
        # The owner's question of 8 December 2026: Japan's Infantry in Hopeh was offered attacks on Suiyuan and
        # Szechwan, but no move into Shensi, which Japan had taken from the CCP in its turn before.
        text = ActionText(make_env(1, calendar_rounds=1).context())
        territories = {zone: {"possessor": holder} for zone, holder in (
            ("land_china_hopeh", "japan"), ("land_china_beiping", "japan"), ("land_china_shantung", "japan"),
            ("land_china_shensi", "japan"), ("land_china_suiyuan", "ccp"), ("land_china_szechwan", "kmt"))}
        state = {"territories": territories,
                 "units": {"infantry": {"type": "infantry", "owner": "japan", "zone": "land_china_hopeh"}}}
        described = [{"kind": "movement_route", "group": "land", "unit": "infantry", "from": "land_china_hopeh",
                      "to": to} for to in ("land_china_suiyuan", "land_china_szechwan")]
        self.assertEqual(text.own_land_next_to(state, "japan", "land_china_hopeh"),
                         ["land_china_beiping", "land_china_shantung", "land_china_shensi"])
        self.assertEqual(text.zone_notes("combat_movement", described, state, "japan"), {"land_china_hopeh": {
            "land": "Beiping, Shantung and Shensi, next to Hopeh, are your own land. A move into your own land is no "
                    "attack, so Combat Movement does not offer it: it is made in Noncombat Movement, by units that "
                    "did not move in Combat Movement (rulebook 7.3, page 44, and 11.1, page 74)."}})
        # Noncombat Movement offers such moves, so it has no such note; nor has a zone whose neighbours are all
        # someone else's.
        self.assertEqual(text.zone_notes("non_combat_movement", described, state, "japan"), {})
        for zone in ("land_china_beiping", "land_china_shantung", "land_china_shensi"):
            territories[zone]["possessor"] = "kmt"
        self.assertEqual(text.zone_notes("combat_movement", described, state, "japan"), {})
        # Land across a narrow crossing is named as such: outside combat only infantry-class units cross.
        territories.update({zone: {"possessor": holder} for zone, holder in (
            ("land_kwangtung", "japan"), ("land_hainan", "japan"), ("land_china_hunan", "japan"),
            ("land_china_kweichow", "kmt"), ("land_china_yunnan", "kmt"))})
        state["units"]["infantry"]["zone"] = "land_kwangtung"
        described = [{"kind": "movement_route", "group": "land", "unit": "infantry", "from": "land_kwangtung",
                      "to": "land_china_kweichow"}]
        self.assertEqual(text.zone_notes("combat_movement", described, state, "japan"), {"land_kwangtung": {
            "land": "Hunan, next to Kwangtung, and Hainan, next to it across a narrow crossing, are your own land. A "
                    "move into your own land is no attack, so Combat Movement does not offer it: it is made in "
                    "Noncombat Movement, by units that did not move in Combat Movement (rulebook 7.3, page 44, and "
                    "11.1, page 74), and across a narrow crossing by infantry-class units only (rulebook 1.9, "
                    "page 16)."}})


if __name__ == "__main__":
    unittest.main()
