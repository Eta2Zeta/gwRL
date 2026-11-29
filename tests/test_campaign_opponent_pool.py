"""Tests for historical opponent-pool inference routing, per-seat play and training."""
from __future__ import annotations

import json
from multiprocessing import Pipe, shared_memory
from pathlib import Path
import random
import tempfile
import threading
import unittest

import torch

import gwrl_cpp

from studies.campaign import run
from studies.campaign.curriculum import compatibility, make_env
from studies.campaign.features import make_zone_input
from studies.campaign.learning import LearningConfig, play_episode
from studies.campaign.model_export import load_opponent_export, save_model_export
from studies.campaign.native_search import search_decision
from studies.campaign.neural import (CampaignModelConfig, CampaignPolicyValueNet, NeuralEvaluator,
                                     alliance_networks, alliance_weights)
from studies.campaign.opponent_pool import OpponentPool
from studies.campaign.shared_evaluator import (BUFFER_BYTES, RemoteEvaluator, SharedEvaluatorServer)
from studies.shared.multiplayer_mcts import PLAYERS, MctsConfig

SEED = 1951


def _make_export(path: Path, seed: int, *, generation: int = 0, hidden_dim: int = 16,
                 message_layers: int = 1, networks: str = "one",
                 runtime_source_sha256: dict[str, str] | None = None) -> dict:
    config = run.RunConfig(seed=seed, calendar_rounds=1, hidden_dim=hidden_dim, message_layers=message_layers,
                           networks=networks, simulations=2, max_depth=2, batch_size=4, epochs=1)
    template = make_env(config.seed, calendar_rounds=1)
    learner = run._learner(config, template)
    learner.generation = generation
    runner = {
        "config": run.asdict(config),
        "task": run.task_manifest(template),
        "training_environment_seeds": [config.seed],
        "runtime_source_sha256": run.source_hashes(),
    }
    meta = save_model_export(path, learner, runner)
    if runtime_source_sha256 is not None:
        payload = torch.load(path, map_location="cpu", weights_only=False)
        payload["runtime_source_sha256"] = runtime_source_sha256
        torch.save(payload, path)
    return meta


class MultiSlotInferenceTests(unittest.TestCase):
    def test_native_and_python_clients_route_slots_and_rotate_in_place(self):
        env = make_env(SEED, calendar_rounds=1)
        actions = tuple(env.legal_actions())
        actor = env.current_decision_player()
        zone = make_zone_input(env, actions)

        cfg = CampaignModelConfig(hidden_dim=16, message_layers=1)
        torch.manual_seed(101)
        live = alliance_networks(cfg, "one")
        torch.manual_seed(202)
        opp_a = alliance_networks(cfg, "one")
        torch.manual_seed(303)
        opp_b = alliance_networks(cfg, "one")

        ref_live = NeuralEvaluator(live, version="live-v0").evaluate_batch([(env, actions)])[0]
        ref_a = NeuralEvaluator(opp_a, version="opp-a").evaluate_batch([(env, actions)])[0]
        ref_b = NeuralEvaluator(opp_b, version="opp-b").evaluate_batch([(env, actions)])[0]
        self.assertNotAlmostEqual(ref_live.values[0], ref_a.values[0], places=3)
        self.assertNotAlmostEqual(ref_a.values[0], ref_b.values[0], places=3)

        for native in (True, False):
            with self.subTest(native=native):
                memories = [shared_memory.SharedMemory(create=True, size=BUFFER_BYTES) for _ in range(2)]
                pipes = [Pipe() for _ in memories]
                going = [True]
                try:
                    server = SharedEvaluatorServer(live, torch.device("cpu"), [p for p, _ in pipes],
                                                   [m.name for m in memories], overlapped=False)
                    server.network_version = "live-v0"
                    server.set_opponent(1, alliance_weights(opp_a, clone=True), "opp-a")
                    serving = threading.Thread(target=server.serve, args=(lambda: going[0],),
                                               kwargs={"until_closed": False}, daemon=True)
                    serving.start()

                    ev0 = RemoteEvaluator(pipes[0][1], memories[0].name, "init", native=native)
                    ev1 = RemoteEvaluator(pipes[1][1], memories[1].name, "init", native=native)
                    try:
                        # Slot 0 answers with live, slot 1 answers with opp_a.
                        ev0.model_slot = 0
                        ev1.model_slot = 1
                        got0 = ev0.evaluate_zone(zone, actor)
                        got1 = ev1.evaluate_zone(zone, actor)
                        self.assertEqual(ev0.network_version, "live-v0")
                        self.assertEqual(ev1.network_version, "opp-a")
                        for g, w in zip(got0.values, ref_live.values):
                            self.assertAlmostEqual(g, w, delta=1e-3)
                        for g, w in zip(got1.values, ref_a.values):
                            self.assertAlmostEqual(g, w, delta=1e-3)

                        # Same connection switching slots switches outputs and versions.
                        ev0.model_slot = 1
                        got0_opp = ev0.evaluate_zone(zone, actor)
                        self.assertEqual(ev0.network_version, "opp-a")
                        for g, w in zip(got0_opp.values, ref_a.values):
                            self.assertAlmostEqual(g, w, delta=1e-3)
                        ev0.model_slot = 0
                        got0_back = ev0.evaluate_zone(zone, actor)
                        self.assertEqual(ev0.network_version, "live-v0")
                        for g, w in zip(got0_back.values, ref_live.values):
                            self.assertAlmostEqual(g, w, delta=1e-3)

                        # Batched C++ evaluateMany also routes by model_slot (kind 2 byte 1).
                        if native:
                            ev1.model_slot = 1
                            res_a = search_decision(
                                env, ev1, MctsConfig(simulations=4, max_depth=2, seed=77,
                                                     rules_version=compatibility(env)["rules"],
                                                     simulations_per_request=2),
                                add_root_noise=False)
                            self.assertEqual(ev1.network_version, "opp-a")
                            self.assertGreater(len(res_a.actions), 0)
                    finally:
                        ev0.close()
                        ev1.close()
                    going[0] = False
                    serving.join(timeout=15)
                    self.assertFalse(serving.is_alive())
                    self.assertGreater(server.stats.opponent_evaluations, 0)
                    # Rotating slot 1 reuses the same GPU/CPU model object in place.
                    before_model = server._opponent_models[1][PLAYERS[0]]
                    server.set_opponent(1, alliance_weights(opp_b, clone=True), "opp-b")
                    self.assertIs(server._opponent_models[1][PLAYERS[0]], before_model)
                    self.assertEqual(server._opponent_versions[1], "opp-b")
                    server.close()
                finally:
                    going[0] = False
                    if "serving" in locals():
                        serving.join(timeout=15)
                    for p, c in pipes:
                        p.close()
                        c.close()
                    for m in memories:
                        m.close()
                        m.unlink()


class OpponentPoolUnitTests(unittest.TestCase):
    def test_load_opponent_export_allows_older_sources_and_checks_compatibility(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            good = root / "old_source.pt"
            _make_export(good, 10, generation=5, runtime_source_sha256={"old.cpp": "deadbeef"})
            template = make_env(10, calendar_rounds=1)
            cfg = run.RunConfig(seed=10, calendar_rounds=1, hidden_dim=16, message_layers=1)
            learner = run._learner(cfg, template)

            loaded = load_opponent_export(good, model_config=learner.model_config, networks="one",
                                          layout_version=learner.layout_version)
            self.assertEqual(loaded["generation"], 5)
            self.assertEqual(set(loaded["weights"]), set(PLAYERS))

            wrong_size = root / "big.pt"
            _make_export(wrong_size, 11, hidden_dim=32, message_layers=1)
            with self.assertRaisesRegex(ValueError, "network size"):
                load_opponent_export(wrong_size, model_config=learner.model_config, networks="one",
                                     layout_version=learner.layout_version)

            wrong_net = root / "three.pt"
            _make_export(wrong_net, 12, networks="three")
            with self.assertRaisesRegex(ValueError, "number of networks"):
                load_opponent_export(wrong_net, model_config=learner.model_config, networks="one",
                                     layout_version=learner.layout_version)

    def test_pool_deduplicates_refcounts_retires_and_rotates(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            e1, e2, e3 = root / "e1.pt", root / "e2.pt", root / "e3.pt"
            e1_dup = root / "e1_copy.pt"
            _make_export(e1, 101, generation=1)
            _make_export(e2, 202, generation=2)
            _make_export(e3, 303, generation=3)
            e1_dup.write_bytes(e1.read_bytes())

            template = make_env(101, calendar_rounds=1)
            learner = run._learner(run.RunConfig(seed=101, calendar_rounds=1, hidden_dim=16, message_layers=1), template)
            pool = OpponentPool([e1, e1_dup, e2, e3], model_config=learner.model_config, networks="one",
                                layout_version=learner.layout_version, opponent_fraction=1.0,
                                two_seat_fraction=0.5, active_slots=1, games_per_slot=2)
            # Duplicate weights file is deduplicated.
            self.assertEqual(len(pool.archive), 3)

            rng = random.Random(42)
            payloads = pool.initial_slot_payloads(rng)
            self.assertEqual(list(payloads), [1])
            first_path = pool.slots[1].path

            class FakeServer:
                def __init__(self):
                    self.loaded = []

                def set_opponent(self, slot, weights, version):
                    self.loaded.append((slot, version))

            server = FakeServer()
            g1 = pool.assign_game(rng)
            g2 = pool.assign_game(rng)
            self.assertTrue(pool.slots[1].retiring)
            self.assertEqual(pool.slots[1].in_use, 2)
            # While retiring and still in use, assign_game falls back to pure live and rotate_idle waits.
            g3 = pool.assign_game(rng)
            self.assertTrue(all(info["slot"] == 0 for info in g3.values()))
            self.assertEqual(pool.rotate_idle(server, rng), [])

            pool.release_game(g1)
            self.assertEqual(pool.rotate_idle(server, rng), [])
            pool.release_game(g2)
            rotated = pool.rotate_idle(server, rng)
            self.assertEqual(len(rotated), 1)
            self.assertNotEqual(pool.slots[1].path, first_path)
            self.assertFalse(pool.slots[1].retiring)
            self.assertEqual(pool.slots[1].in_use, 0)


class MixedSeatPlayAndRunTests(unittest.TestCase):
    def test_play_episode_keeps_samples_only_for_live_seats(self):
        env = make_env(SEED, calendar_rounds=1)
        cfg = CampaignModelConfig(hidden_dim=16, message_layers=1)
        torch.manual_seed(11)
        live = alliance_networks(cfg, "one")
        torch.manual_seed(22)
        opp = alliance_networks(cfg, "one")

        memory = shared_memory.SharedMemory(create=True, size=BUFFER_BYTES)
        server_end, client_end = Pipe()
        going = [True]
        try:
            server = SharedEvaluatorServer(live, torch.device("cpu"), [server_end], [memory.name], overlapped=False)
            server.network_version = "live-v0"
            server.set_opponent(1, alliance_weights(opp, clone=True), "opp-v1")
            serving = threading.Thread(target=server.serve, args=(lambda: going[0],),
                                       kwargs={"until_closed": False}, daemon=True)
            serving.start()

            ev = RemoteEvaluator(client_end, memory.name, "init")
            seats = {
                "axis": {"slot": 1, "kind": "opponent", "label": "opp-v1"},
                "allies": {"slot": 0, "kind": "live", "label": "live"},
                "comintern": {"slot": 1, "kind": "opponent", "label": "opp-v1"},
            }
            lcfg = LearningConfig(simulations=2, kept_simulations=4, max_depth=2, sample_fraction=1.0,
                                  opponent_simulations=2, simulations_per_request=2)
            try:
                result = play_episode(env, ev, config=lcfg, rules_version=compatibility(env)["rules"],
                                      batch_version="live-v0", environment_seed=SEED, max_transitions=2000,
                                      seats=seats)
            finally:
                ev.close()
                going[0] = False
                serving.join(timeout=15)
                server.close()

            self.assertTrue(result["terminal"])
            self.assertEqual(result["seats"], {"axis": "opp-v1", "allies": "live", "comintern": "opp-v1"})
            self.assertGreater(len(result["records"]), 0)
            # Only the live seat ("allies") may contribute training samples.
            self.assertEqual({r["owner"] for r in result["records"]}, {"allies"})
            self.assertGreater(server.stats.opponent_evaluations, 0)
        finally:
            going[0] = False
            if "serving" in locals():
                serving.join(timeout=15)
            server_end.close()
            client_end.close()
            memory.close()
            memory.unlink()

    def test_continuous_train_and_resume_with_opponent_pool(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            seeds_dir = root / "seed-pool"
            seeds_dir.mkdir()
            _make_export(seeds_dir / "seed-a.pt", 501, generation=10)
            _make_export(seeds_dir / "seed-b.pt", 502, generation=20)
            run_dir = root / "train-run"

            code = run.main([
                "train", "--run-dir", str(run_dir),
                "--calendar-rounds", "1", "--complete-episodes", "--continuous",
                "--batches", "2", "--parallel-envs", "2", "--episode-workers", "1", "--games-per-process", "2",
                "--transitions-per-batch", "2000", "--simulations", "2", "--kept-simulations", "4",
                "--opponent-simulations", "2", "--sample-fraction", "1.0",
                "--max-depth", "2", "--hidden-dim", "16", "--message-layers", "1",
                "--batch-size", "4", "--epochs", "1", "--replay-capacity", "512",
                "--simulations-per-request", "2", "--model-export-every", "1",
                "--opponent-fraction", "1.0", "--opponent-two-seat-fraction", "0.5",
                "--opponent-slots", "1", "--opponent-games-per-slot", "2",
                "--opponent-pool", str(seeds_dir),
                "--stop-after-waves", "1",
            ])
            self.assertEqual(code, 130)
            manifest = json.loads((run_dir / "manifest.json").read_text())
            self.assertEqual(len(manifest["runner"]["updates"]), 1)
            u0 = manifest["runner"]["updates"][0]
            self.assertIn("opponent_pool", u0)
            self.assertGreaterEqual(u0["opponent_pool"]["archive_size"], 3)
            self.assertGreater(u0["evaluator"]["opponent_evaluations"], 0)
            self.assertTrue(all("seats" in ep for ep in u0["episodes"]))
            self.assertTrue(any(any(label != "live" for label in ep["seats"].values()) for ep in u0["episodes"]))

            # Resume rejects passing --opponent-pool again, and resumes cleanly without it.
            with self.assertRaisesRegex(ValueError, "fresh run"):
                run.main(["train", "--resume", str(run_dir / "checkpoint.pt"),
                          "--opponent-pool", str(seeds_dir)])

            code2 = run.main(["train", "--resume", str(run_dir / "checkpoint.pt")])
            self.assertEqual(code2, 0)
            manifest2 = json.loads((run_dir / "manifest.json").read_text())
            self.assertEqual(manifest2["status"], "completed")
            self.assertEqual(len(manifest2["runner"]["updates"]), 2)
            self.assertGreaterEqual(manifest2["runner"]["updates"][-1]["opponent_pool"]["archive_size"], 4)


if __name__ == "__main__":
    unittest.main()
