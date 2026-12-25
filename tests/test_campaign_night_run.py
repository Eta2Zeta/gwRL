"""Long-run controls: sample share, warm starts, the last-batch time and all cores."""
from __future__ import annotations

import json
import tempfile
import time
from collections import Counter
from dataclasses import replace
from pathlib import Path
import unittest
from unittest.mock import Mock, patch

import torch

from studies.campaign.curriculum import compatibility, make_env
from studies.campaign.learning import CampaignLearner, LearningConfig, play_episode
from studies.campaign.native_search import search_decision
from studies.campaign.neural import CampaignModelConfig, CampaignPolicyValueNet, NeuralEvaluator
from studies.campaign.run import RunConfig, _learner, main
from studies.shared.multiplayer_mcts import PLAYERS, action_key, most_visited_index
from tools.record_campaign_games import game_arguments
from tools.supervise_campaign_training import CORE_ALLOWANCE, SupervisorConfig, validate_training_arguments

SMALL = ["--calendar-rounds", "1", "--batches", "1", "--transitions-per-batch", "4", "--parallel-envs", "1",
         "--simulations", "2", "--max-depth", "2", "--hidden-dim", "16"]


def manifest(run_dir: Path) -> dict:
    return json.loads((run_dir / "manifest.json").read_text())


class SampleFractionTests(unittest.TestCase):
    def play(self, fraction: float, rounds: int = 1, **settings) -> dict:
        config = CampaignModelConfig(hidden_dim=16, message_layers=1)
        torch.manual_seed(5)
        evaluator = NeuralEvaluator({player: CampaignPolicyValueNet(config).eval() for player in PLAYERS}, version="v")
        env = make_env(91, calendar_rounds=rounds)
        return play_episode(env, evaluator, config=LearningConfig(simulations=2, max_depth=2, sample_fraction=fraction,
                                                                  **settings),
                            rules_version=compatibility(env)["rules"], batch_version="v", environment_seed=91,
                            max_transitions=4000)

    def recorded(self, fraction: float, rounds: int = 1, **settings) -> tuple[dict, list]:
        """A game, and for each search: its simulations, its noise, its result and
        the game round and alliance it was made for."""
        searches = []

        def recording(env, evaluator, config, *, add_root_noise, tree=None):
            result = search_decision(env, evaluator, config, add_root_noise=add_root_noise, tree=tree)
            searches.append((config.simulations, add_root_noise, result, env.game_round(),
                             env.current_decision_player()))
            return result
        with patch("studies.campaign.learning.search_decision", recording):
            return self.play(fraction, rounds, **settings), searches

    def test_keeping_fewer_samples_plays_the_same_game_when_kept_decisions_are_searched_alike(self):
        # A kept decision gets all its simulations new, any other counts the visits of the reused tree among
        # them (count_reused_visits), and only a kept one gets exploration noise. Without both differences the
        # share of decisions kept changes nothing in the game.
        def alike(env, evaluator, config, *, add_root_noise, tree=None):
            return search_decision(env, evaluator, replace(config, count_reused_visits=False),
                                   add_root_noise=add_root_noise, tree=tree)
        with patch("studies.campaign.learning.search_decision", alike):
            everything, some = self.play(1.0, root_noise=False), self.play(.25, root_noise=False)
        self.assertTrue(everything["terminal"])
        self.assertEqual(some["events"], everything["events"])
        self.assertEqual(some["counts"], everything["counts"])
        self.assertEqual(len(everything["records"]), everything["counts"]["decisions"])
        self.assertLess(0, len(some["records"]))
        self.assertLess(len(some["records"]), len(everything["records"]) / 2)
        self.assertEqual({tuple(record["values"]) for record in some["records"]}, {tuple(everything["returns"])})

    def test_a_kept_decision_is_searched_with_its_own_simulations_and_noise(self):
        game, searches = self.recorded(.25, kept_simulations=5)
        settings = Counter((simulations, noise) for simulations, noise, *_ in searches)
        self.assertEqual(set(settings), {(5, True), (2, False)})
        self.assertEqual(settings[(5, True)], len(game["records"]))
        self.assertLess(settings[(5, True)], len(searches) / 2)

    def test_after_the_sampling_game_rounds_self_play_plays_the_most_visited_action(self):
        game, searches = self.recorded(1.0, rounds=2, sampling_game_rounds=1)
        played = [event["action"] for event in game["events"] if event["kind"] != "chance"]
        self.assertEqual(len(played), len(searches))
        rounds = [game_round for *_, game_round, _ in searches]
        self.assertEqual((rounds[0], rounds[-1]), (1, 2))
        def most_visited(result, player):
            """The actions that share the most visits, the best result for the
            alliance choosing and the highest prior: self-play draws among them."""
            first = most_visited_index(result.visit_counts, result.action_values, result.priors, result.actions,
                                       player)
            column = PLAYERS.index(player)
            rank = lambda index: (result.visit_counts[index], (result.action_values[index] or [None] * 3)[column],
                                  result.priors[index])
            return {action_key(action) for index, action in enumerate(result.actions) if rank(index) == rank(first)}
        tied = [most_visited(result, player) for _, _, result, _, player in searches]
        later = [index for index, game_round in enumerate(rounds) if game_round > 1]
        self.assertTrue(all(played[index] in tied[index] for index in later))
        first = [index for index, game_round in enumerate(rounds) if game_round == 1]
        self.assertTrue(any(played[index] not in tied[index] for index in first))

    def test_the_share_must_make_sense(self):
        for fraction in (0, -.5, 1.5):
            with self.assertRaisesRegex(ValueError, "Sample fraction"):
                LearningConfig(sample_fraction=fraction)
        with self.assertRaisesRegex(ValueError, "episode workers"):
            RunConfig(sample_fraction=.5)
        RunConfig(sample_fraction=.5, complete_episodes=True, episode_workers=2, parallel_envs=2)


class RunControlTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="campaign-night-run-")
        self.addCleanup(temporary.cleanup)
        self.directory = Path(temporary.name)

    def train(self, name: str, *extra: str) -> Path:
        run_dir = self.directory / name
        with patch("builtins.print"), patch("torch.set_num_interop_threads"):
            self.assertEqual(main(["train", "--run-dir", str(run_dir), *SMALL, *extra]), 0)
        return run_dir

    def test_a_passed_last_start_time_ends_the_run_as_completed(self):
        run_dir = self.train("late", "--batches", "5", "--no-new-batch-after", str(time.time() - 1))
        self.assertEqual(manifest(run_dir)["status"], "completed")
        self.assertEqual(manifest(run_dir)["runner"]["batch_index"], 0)

    def test_initial_models_start_a_fresh_run_from_their_weights(self):
        source = self.train("source")
        export = source / "models/generation-000001.pt"
        versions = torch.load(export, map_location="cpu", weights_only=False)["model_versions"]
        started = self.train("warm", "--seed", "7", "--initial-models", str(export))
        first = torch.load(started / "models/generation-000000.pt", map_location="cpu", weights_only=False)
        # A version is its generation and weight digest, and this run counts from zero.
        digests = {player: version.rsplit(":", 1)[1] for player, version in versions.items()}
        self.assertEqual({player: version.rsplit(":", 1)[1] for player, version in first["model_versions"].items()}, digests)
        recorded = manifest(started)["runner"]["initial_models"]
        self.assertEqual((recorded["generation"], recorded["model_versions"]), (1, versions))
        self.assertEqual(manifest(started)["runner"]["batch_index"], 1)

    def test_initial_models_must_be_the_same_network_size(self):
        source = self.train("small")
        with self.assertRaisesRegex(ValueError, "different network size"):
            self.train("other", "--hidden-dim", "32", "--initial-models", str(source / "models/generation-000001.pt"))

    def test_recorded_games_copy_the_exports_game_search_and_network(self):
        config = {"calendar_rounds": 11, "simulations": 64, "max_depth": 16, "hidden_dim": 64, "message_layers": 2, "value_scale": 100.0}
        arguments = game_arguments(config, Path("models.pt"), 9, Path("game"))
        for flag, value in (("--calendar-rounds", "11"), ("--simulations", "64"), ("--max-depth", "16"),
                            ("--hidden-dim", "64"), ("--message-layers", "2"), ("--seed", "9"), ("--initial-models", "models.pt")):
            self.assertEqual(arguments[arguments.index(flag) + 1], value)
        self.assertIn("--full-campaign", game_arguments({**config, "calendar_rounds": None}, Path("m"), 9, Path("g")))


class FailedGameTests(unittest.TestCase):
    GAME = {"terminal": True, "records": [], "events": [], "returns": [1.0, -1.0, 0.0], "clock": {}, "wealth": {},
            "counts": {"transitions": 1, "decisions": 1, "chance_events": 0}, "seconds": 1.0}

    def learner(self):
        config = RunConfig(calendar_rounds=1)
        learner = _learner(config, make_env(config.seed, calendar_rounds=1))
        learner.env = make_env(config.seed, calendar_rounds=1)
        return learner

    def collect(self, failures: int, games: int = 3):
        class Workers:
            def play(_self, tasks, **_):
                return [{"root": root, "seed": seed, "failure": "RuntimeError: rules", "seconds": 1.0} if root < failures
                        else {**self.GAME, "root": root, "seed": seed} for root, seed in tasks]
        learner = self.learner()
        return learner, learner.collect_episodes(Workers(), games, 100)

    def test_a_failed_game_costs_only_that_game(self):
        learner, collection = self.collect(1)
        self.assertEqual(learner.counters["episodes"], 2)
        self.assertEqual([game["failure"] for game in collection["failed"]], ["RuntimeError: rules"])
        self.assertEqual(len(collection["results"]), 2)
        self.assertEqual(len(collection["seeds"]), 3)

    def test_a_batch_of_failures_stops_the_run(self):
        with self.assertRaisesRegex(RuntimeError, "Most of a batch"):
            self.collect(2)


class DeviceMemoryTests(unittest.TestCase):
    def test_only_a_gpu_learner_releases_memory(self):
        learner = object.__new__(CampaignLearner)
        learner._device_runtime = None
        learner.release_device_memory()
        learner._device_runtime = Mock()
        learner.release_device_memory()
        learner._device_runtime.reset.assert_called_once_with()


class AllCoresTests(unittest.TestCase):
    WORKERS = ["--threads", "1", "--parallel-envs", "13", "--episode-workers", "13", "--cpu-budget", "14"]

    def test_all_cores_needs_the_owners_go_ahead(self):
        with patch("os.cpu_count", return_value=14):
            with self.assertRaisesRegex(ValueError, f"{CORE_ALLOWANCE} cores"):
                SupervisorConfig(seconds=2, cpu_budget=14)
            config = SupervisorConfig(seconds=2, cpu_budget=14, all_cores=True)
            with self.assertRaisesRegex(ValueError, "14 cores"):
                SupervisorConfig(seconds=2, cpu_budget=15, all_cores=True)
        validate_training_arguments(self.WORKERS, config)

    def test_worker_runs_count_workers_not_threads_plus_games(self):
        with patch("os.cpu_count", return_value=14):
            config = SupervisorConfig(seconds=2, cpu_budget=14, all_cores=True)
        with self.assertRaisesRegex(ValueError, "exceed training CPU budget"):
            validate_training_arguments(["--threads", "1", "--parallel-envs", "13", "--cpu-budget", "14"], config)
        with self.assertRaisesRegex(ValueError, "exceed training CPU budget"):
            validate_training_arguments(["--threads", "1", "--parallel-envs", "14", "--episode-workers", "14",
                                         "--cpu-budget", "14"], config)


if __name__ == "__main__":
    unittest.main()
