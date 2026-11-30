from __future__ import annotations

import copy
import hashlib
import json
import math
import os
import random
import selectors
import signal
import subprocess
import sys
import tempfile
import threading
import time
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

import numpy as np
import torch

from studies.shared.multiplayer_mcts import PLAYERS

ROOT = Path(__file__).resolve().parents[1]


class CampaignRunTests(unittest.TestCase):
    """Real two-root runner continuations, including a delivered OS signal."""

    flags = ["--batches", "2", "--transitions-per-batch", "2", "--parallel-envs", "2",
             "--simulations", "1", "--max-depth", "2", "--hidden-dim", "8",
             "--message-layers", "1", "--batch-size", "4",
             "--epochs", "1", "--replay-capacity", "32", "--threads", "1",
             "--seed", "1947", "--checkpoint-every-waves", "1", "--calendar-rounds", "1"]

    @classmethod
    def setUpClass(cls):
        cls.old_threads = torch.get_num_threads()
        cls.old_random = (random.getstate(), np.random.get_state(), torch.get_rng_state())
        cls.temporary = tempfile.TemporaryDirectory(prefix="campaign-cli-tests-")
        cls.directory = Path(cls.temporary.name)
        cls.reference_dir = cls.directory / "uninterrupted"
        result = cls.command(["--run-dir", str(cls.reference_dir), *cls.flags])
        if result.returncode != 0:
            cls.temporary.cleanup()
            raise AssertionError(f"Real CLI reference run failed: {result.stdout[-3000:]} {result.stderr[-1000:]}")
        cls.reference = cls.read(cls.reference_dir / "checkpoint.pt")

    @classmethod
    def tearDownClass(cls):
        cls.temporary.cleanup()
        random.setstate(cls.old_random[0])
        np.random.set_state(cls.old_random[1])
        torch.set_rng_state(cls.old_random[2])
        torch.set_num_threads(cls.old_threads)

    @staticmethod
    def environment():
        return {**os.environ, "PYTHONHASHSEED": "0", "OMP_NUM_THREADS": "1"}

    @classmethod
    def command(cls, args):
        return subprocess.run([sys.executable, "-m", "studies.campaign.run", "train", *args],
                              cwd=ROOT, env=cls.environment(), capture_output=True, text=True, timeout=60)

    @staticmethod
    def read(path):
        from studies.campaign import run
        return run.load_checkpoint(path)

    @staticmethod
    def files(directory):
        return {str(path.relative_to(directory)): hashlib.sha256(path.read_bytes()).hexdigest()
                for path in directory.rglob("*") if path.is_file()}

    def assert_tree_equal(self, expected, actual, path="learner"):
        if isinstance(expected, torch.Tensor):
            self.assertTrue(torch.equal(expected, actual), f"Tensor differs at {path}")
        elif isinstance(expected, np.ndarray):
            self.assertTrue(np.array_equal(expected, actual), f"Array differs at {path}")
        elif isinstance(expected, dict):
            self.assertEqual(set(expected), set(actual), f"Keys differ at {path}")
            for key in expected:
                self.assert_tree_equal(expected[key], actual[key], f"{path}.{key}")
        elif isinstance(expected, (list, tuple)):
            self.assertEqual(type(expected), type(actual), f"Sequence type differs at {path}")
            self.assertEqual(len(expected), len(actual), f"Length differs at {path}")
            for index, (first, second) in enumerate(zip(expected, actual, strict=True)):
                self.assert_tree_equal(first, second, f"{path}[{index}]")
        else:
            self.assertTrue(expected == actual, f"Value differs at {path}")

    def assert_completed_matches_reference(self, directory):
        actual = self.read(directory / "checkpoint.pt")
        # Wall timing belongs to invocation reports/progress, outside the full
        # learner checkpoint. Every learner field, including execution RNG,
        # optimizer moments and active CampaignAdapters, must match exactly.
        self.assert_tree_equal(self.reference["learner"], actual["learner"])
        self.assert_tree_equal(self.reference["runner"], actual["runner"], "runner")
        manifest = json.loads((directory / "manifest.json").read_text())
        self.assertEqual(manifest["status"], "completed")
        self.assert_invocation_timings(manifest)

    def assert_invocation_timings(self, manifest):
        timings = manifest["timings_seconds_this_invocation"]
        self.assertEqual(set(timings), {"collection", "learning_updates", "checkpoint_save", "model_export",
                                        "progress_reporting"})
        self.assertTrue(all(math.isfinite(value) and value >= 0 for value in timings.values()))
        for name in ("collection", "learning_updates", "checkpoint_save"):
            self.assertGreater(timings[name], 0)
        self.assertLessEqual(sum(timings.values()), manifest["elapsed_seconds_this_invocation"])
        self.assertGreater(manifest["collection_transitions_per_second_this_invocation"], 0)
        self.assertNotIn("timings_seconds_this_invocation", manifest["runner"])

    def test_record_replay_is_opt_in_and_preserves_training_and_resume_files(self):
        self.assertFalse((self.reference_dir / "replay.jsonl").exists())
        directory = self.directory / "recorded"
        result = self.command(["--run-dir", str(directory), *self.flags, "--record-replay"])
        self.assertEqual(result.returncode, 0, result.stderr[-3000:])
        actual = self.read(directory / "checkpoint.pt")
        self.assert_tree_equal(self.reference["learner"], actual["learner"])
        records = [json.loads(line) for line in (directory / "replay.jsonl").read_text().splitlines()]
        self.assertEqual(records[0]["type"], "run_start")
        self.assertEqual(records[-1]["type"], "run_end")
        self.assertEqual(records[-1]["status"], "completed")
        self.assertEqual(records[0]["verification"], "initial_serialized_sha256_then_planning_keys_and_seed")
        transitions = [record for record in records if record["type"] == "transition"]
        # The learner keeps only the last training iteration's events: the log's last ones.
        history = actual["learner"]["action_history"]
        self.assertTrue(0 < len(history) < len(transitions))
        self.assertEqual([record["event"] for record in transitions][-len(history):], history)
        self.assertEqual(len(transitions), actual["learner"]["counters"]["transitions"])
        starts = [record for record in records if record["type"] == "episode_start"]
        self.assertEqual([record["seed"] for record in starts], actual["runner"]["training_environment_seeds"])
        manifest = json.loads((directory / "manifest.json").read_text())
        self.assertEqual(manifest["replay_trace"], "replay.jsonl")
        before = self.files(directory)
        rejected = self.command(["--resume", str(directory / "checkpoint.pt"), "--record-replay"])
        self.assertNotEqual(rejected.returncode, 0)
        self.assertIn("requires a fresh run", rejected.stderr)
        self.assertEqual(before, self.files(directory))

    def test_completed_manifest_reports_wall_time_outside_deterministic_checkpoint(self):
        manifest = json.loads((self.reference_dir / "manifest.json").read_text())
        self.assert_invocation_timings(manifest)
        self.assertIn("studies/shared/immutable_json.py", self.reference["runner"]["runtime_source_sha256"])
        self.assertAlmostEqual(manifest["collection_transitions_per_second_this_invocation"],
                               self.reference["learner"]["counters"]["transitions"] /
                               manifest["timings_seconds_this_invocation"]["collection"])
        self.assertNotIn("timings_seconds_this_invocation", self.reference["runner"])
        self.assertNotIn("timings_seconds_this_invocation", self.reference["learner"])

    def test_real_two_root_cli_updates_all_actors_and_resume_matches_uninterrupted(self):
        directory = self.directory / "bounded-resume"
        stopped = self.command(["--run-dir", str(directory), *self.flags, "--stop-after-waves", "3"])
        self.assertEqual(stopped.returncode, 130, stopped.stderr[-3000:])
        checkpoint = self.read(directory / "checkpoint.pt")
        self.assertEqual(checkpoint["runner"]["batch_index"], 1)
        self.assertEqual(checkpoint["runner"]["wave_index"], 1)
        self.assertEqual(checkpoint["learner"]["generation"], 1)
        self.assertIsNotNone(checkpoint["learner"]["frozen_models"])
        self.assertEqual(len(checkpoint["learner"]["parallel_envs"]), 2)
        for player in PLAYERS:
            self.assertTrue(checkpoint["learner"]["optimizers"][player]["state"], "Adam state was not populated")
        resumed = self.command(["--resume", str(directory / "checkpoint.pt")])
        self.assertEqual(resumed.returncode, 0, resumed.stderr[-3000:])
        self.assert_completed_matches_reference(directory)
        self.assertTrue(any(size > 1 for size in self.reference["runner"]["batch_sizes"]))
        self.assertEqual(self.reference["learner"]["generation"], 2)
        self.assertEqual(len(self.reference["runner"]["updates"]), 2)
        # Compare against the actual seeded initial graph models, not merely a
        # generation counter which could advance without any parameter update.
        from studies.campaign.run import RunConfig, _learner
        from studies.campaign.curriculum import make_env
        config = RunConfig(**self.reference["runner"]["config"])
        initial = _learner(config, make_env(config.seed, calendar_rounds=config.calendar_rounds))
        for player in PLAYERS:
            trained = self.reference["learner"]["models"][player]
            self.assertTrue(any(not torch.equal(tensor, trained[name])
                                for name, tensor in initial.models[player].state_dict().items()),
                            f"Real training left {player} unchanged")

    def assert_signal_resume(self, stop_signal):
        directory = self.directory / f"signal-resume-{stop_signal.name}"
        command = [sys.executable, "-m", "studies.campaign.run", "train", "--run-dir", str(directory), *self.flags]
        process = subprocess.Popen(command, cwd=ROOT, env=self.environment(), stdout=subprocess.PIPE,
                                   stderr=subprocess.STDOUT, text=True, bufsize=1)
        output, sent = [], False
        deadline = time.monotonic() + 60
        try:
            with selectors.DefaultSelector() as selector:
                selector.register(process.stdout, selectors.EVENT_READ)
                while time.monotonic() < deadline:
                    if not selector.select(timeout=min(0.1, max(0, deadline - time.monotonic()))):
                        if process.poll() is not None:
                            break
                        continue
                    line = process.stdout.readline()
                    if not line:
                        break
                    output.append(line)
                    try:
                        item = json.loads(line)
                    except json.JSONDecodeError:
                        continue
                    if item.get("event") == "rollout":
                        process.send_signal(stop_signal)
                        sent = True
                        break
            tail, _ = process.communicate(timeout=max(0.1, deadline - time.monotonic()))
            output.append(tail)
            self.assertTrue(sent, "No flushed rollout was observed before the bounded signal deadline")
            self.assertEqual(process.returncode, 130, "".join(output)[-3000:])
        finally:
            if process.poll() is None:
                process.kill()
                process.communicate(timeout=5)
            if process.stdout is not None:
                process.stdout.close()
        manifest = json.loads((directory / "manifest.json").read_text())
        self.assertEqual(manifest["status"], "interrupted")
        checkpoint = self.read(directory / "checkpoint.pt")
        self.assertIsNotNone(checkpoint["learner"]["frozen_models"])
        self.assertGreater(checkpoint["learner"]["counters"]["transitions"], 0)
        self.assertTrue(any(json.loads(line).get("stop_reason") == stop_signal.name
                            for line in "".join(output).splitlines() if line.startswith("{")))
        resumed = self.command(["--resume", str(directory / "checkpoint.pt")])
        self.assertEqual(resumed.returncode, 0, resumed.stderr[-3000:])
        self.assert_completed_matches_reference(directory)

    @unittest.skipIf(sys.platform == "win32", "POSIX signals and pipe selection; see the Ctrl+Break test")
    def test_sigint_after_first_flushed_rollout_saves_then_resumes_exactly(self):
        self.assert_signal_resume(signal.SIGINT)

    @unittest.skipIf(sys.platform == "win32", "POSIX signals and pipe selection; see the Ctrl+Break test")
    def test_sigterm_after_first_flushed_rollout_saves_then_resumes_exactly(self):
        self.assert_signal_resume(signal.SIGTERM)

    @unittest.skipUnless(sys.platform == "win32", "Windows console stop requests")
    def test_ctrl_break_after_first_flushed_rollout_saves_then_resumes_exactly(self):
        # A Windows supervisor's safe stop: Ctrl+Break to the runner's own process group.
        directory = self.directory / "signal-resume-SIGBREAK"
        command = [sys.executable, "-m", "studies.campaign.run", "train", "--run-dir", str(directory), *self.flags]
        process = subprocess.Popen(command, cwd=ROOT, env=self.environment(), stdout=subprocess.PIPE,
                                   stderr=subprocess.STDOUT, text=True, bufsize=1,
                                   creationflags=subprocess.CREATE_NEW_PROCESS_GROUP)
        output, sent = [], False
        watchdog = threading.Timer(60, process.kill)  # Windows pipes cannot be selected with a timeout.
        watchdog.start()
        try:
            for line in process.stdout:
                output.append(line)
                if not sent and line.startswith("{") and json.loads(line).get("event") == "rollout":
                    process.send_signal(signal.CTRL_BREAK_EVENT)
                    sent = True
            process.wait(timeout=60)
            self.assertTrue(sent, "No flushed rollout was observed before the bounded signal deadline")
            self.assertEqual(process.returncode, 130, "".join(output)[-3000:])
        finally:
            watchdog.cancel()
            if process.poll() is None:
                process.kill()
                process.wait(timeout=5)
            process.stdout.close()
        manifest = json.loads((directory / "manifest.json").read_text())
        self.assertEqual(manifest["status"], "interrupted")
        checkpoint = self.read(directory / "checkpoint.pt")
        self.assertIsNotNone(checkpoint["learner"]["frozen_models"])
        self.assertGreater(checkpoint["learner"]["counters"]["transitions"], 0)
        self.assertTrue(any(json.loads(line).get("stop_reason") == "SIGBREAK"
                            for line in "".join(output).splitlines() if line.startswith("{")))
        resumed = self.command(["--resume", str(directory / "checkpoint.pt")])
        self.assertEqual(resumed.returncode, 0, resumed.stderr[-3000:])
        self.assert_completed_matches_reference(directory)

    def test_sigkill_resumes_last_complete_checkpoint_without_partial_update(self):
        directory = self.directory / "killed-resume"
        command = [sys.executable, "-m", "studies.campaign.run", "train", "--run-dir", str(directory), *self.flags]
        process = subprocess.Popen(command, cwd=ROOT, env=self.environment(), stdout=subprocess.DEVNULL,
                                   stderr=subprocess.PIPE, text=True)
        deadline = time.monotonic() + 60
        try:
            while time.monotonic() < deadline and process.poll() is None:
                manifest_path = directory / "manifest.json"
                if manifest_path.is_file():
                    manifest = json.loads(manifest_path.read_text())
                    if manifest["status"] == "running" and manifest["runner"]["wave_index"] >= 1:
                        process.kill()
                        break
                time.sleep(0.01)
            _, error = process.communicate(timeout=max(0.1, deadline - time.monotonic()))
            # Windows reports the exit code Popen.kill terminates with, not a signal.
            self.assertEqual(process.returncode, 1 if sys.platform == "win32" else -signal.SIGKILL, error[-3000:])
        finally:
            if process.poll() is None:
                process.kill()
                process.communicate(timeout=5)
            if process.stderr is not None:
                process.stderr.close()
        checkpoint = self.read(directory / "checkpoint.pt")
        self.assertIsNotNone(checkpoint["learner"]["frozen_models"])
        self.assertGreater(checkpoint["learner"]["counters"]["transitions"], 0)
        self.assertEqual(checkpoint["learner"]["generation"], 0)
        self.assertTrue((directory / "checkpoint.pt.previous").is_file())
        resumed = self.command(["--resume", str(directory / "checkpoint.pt")])
        self.assertEqual(resumed.returncode, 0, resumed.stderr[-3000:])
        self.assert_completed_matches_reference(directory)

    def test_previous_checkpoint_recovers_unfinished_games_if_latest_is_corrupt(self):
        directory = self.directory / "previous-checkpoint-resume"
        stopped = self.command(["--run-dir", str(directory), *self.flags, "--stop-after-waves", "3"])
        self.assertEqual(stopped.returncode, 130, stopped.stderr[-3000:])
        previous = directory / "checkpoint.pt.previous"
        backup = self.read(previous)
        self.assertIsNotNone(backup["learner"]["frozen_models"])
        self.assertEqual(len(backup["learner"]["parallel_envs"]), 2)
        (directory / "checkpoint.pt").write_bytes(b"injected damaged newest checkpoint")
        resumed = self.command(["--resume", str(previous)])
        self.assertEqual(resumed.returncode, 0, resumed.stderr[-3000:])
        self.assert_completed_matches_reference(directory)

    def test_source_config_and_nonempty_directory_rejection_preserve_files(self):
        expected = self.files(self.reference_dir)
        mismatch = self.command(["--resume", str(self.reference_dir / "checkpoint.pt"), "--learning-rate", "0.002"])
        self.assertNotEqual(mismatch.returncode, 0)
        self.assertIn("Resume configuration differs: learning_rate", mismatch.stderr)
        self.assertEqual(self.files(self.reference_dir), expected)
        directory = self.directory / "incompatible-source"
        directory.mkdir()
        source_checkpoint = copy.deepcopy(self.reference)
        source_checkpoint["runner"]["runtime_source_sha256"]["studies/campaign/run.py"] = "0" * 64
        path = directory / "checkpoint.pt"
        torch.save(source_checkpoint, path)
        before = self.files(directory)
        source_mismatch = self.command(["--resume", str(path)])
        self.assertNotEqual(source_mismatch.returncode, 0)
        self.assertIn("Runtime sources changed", source_mismatch.stderr)
        self.assertEqual(self.files(directory), before)
        occupied = self.directory / "occupied"
        occupied.mkdir()
        (occupied / "keep.txt").write_text("Existing experiment and personal notes must survive.\n")
        before = self.files(occupied)
        rejection = self.command(["--run-dir", str(occupied), *self.flags])
        self.assertNotEqual(rejection.returncode, 0)
        self.assertIn("Choose an empty run directory", rejection.stderr)
        self.assertEqual(self.files(occupied), before)
        redirected_resume = self.command(["--resume", str(self.reference_dir / "checkpoint.pt"),
                                          "--run-dir", str(occupied)])
        self.assertNotEqual(redirected_resume.returncode, 0)
        self.assertIn("Choose an empty run directory", redirected_resume.stderr)
        self.assertEqual(self.files(occupied), before)
        self.assertEqual(self.files(self.reference_dir), expected)


class CampaignAtomicCheckpointTests(unittest.TestCase):
    def test_previous_checkpoint_is_valid_and_failed_write_preserves_both(self):
        from studies.campaign import run
        with tempfile.TemporaryDirectory(prefix="campaign-checkpoint-tests-") as temporary:
            path = Path(temporary) / "checkpoint.pt"
            previous = path.with_name(path.name + ".previous")
            learner = SimpleNamespace(checkpoint=lambda: {"fixture": "learner"})
            run._save(path, learner, {"generation": 0})
            self.assertFalse(previous.exists())
            first = path.read_bytes()
            run._save(path, learner, {"generation": 1})
            self.assertEqual(previous.read_bytes(), first)
            self.assertEqual(CampaignRunTests.read(previous)["runner"], {"generation": 0})
            second = path.read_bytes()

            def fail_write(_value, handle, **_kwargs):
                handle.write(b"incomplete checkpoint")
                raise OSError("injected disk write failure")

            with patch.object(run.torch, "save", side_effect=fail_write):
                with self.assertRaisesRegex(OSError, "injected disk write failure"):
                    run._save(path, learner, {"generation": 2})
            self.assertEqual(path.read_bytes(), second)
            self.assertEqual(previous.read_bytes(), first)
            self.assertEqual({item.name for item in Path(temporary).iterdir()},
                             {"checkpoint.pt", "checkpoint.pt.previous"})
            path.write_bytes(b"damaged newest snapshot")
            run._save(path, learner, {"generation": 2}, backup_current=False)
            self.assertEqual(previous.read_bytes(), first)
            self.assertEqual(CampaignRunTests.read(path)["runner"], {"generation": 2})

    def test_streaming_checkpoint_chunks_replay_and_validates_manifest(self):
        import zipfile
        from studies.campaign import run
        from studies.campaign.curriculum import make_env
        config = run.RunConfig(seed=1942, calendar_rounds=1, batches=1, transitions_per_batch=8,
                               parallel_envs=1, simulations=2, max_depth=2, hidden_dim=16, message_layers=1,
                               batch_size=4, epochs=1, replay_capacity=64, threads=1, cpu_budget=None)
        template = make_env(config.seed, calendar_rounds=config.calendar_rounds)
        learner = run._learner(config, template)
        learner.run_batch(lambda seed: make_env(seed, calendar_rounds=1), 6)
        self.assertGreaterEqual(len(learner.replay), 3)
        runner = {"config": {"seed": 1942}, "runtime_source_sha256": run.source_hashes(), "batch_index": 1}
        with tempfile.TemporaryDirectory(prefix="campaign-stream-tests-") as temporary:
            path = Path(temporary) / "checkpoint.pt"
            with patch.object(run, "REPLAY_CHUNK_SIZE", 2):
                run._save(path, learner, runner)
            with zipfile.ZipFile(path, "r") as archive:
                names = set(archive.namelist())
                self.assertIn("manifest.json", names)
                self.assertIn("state.pt", names)
                manifest = json.loads(archive.read("manifest.json").decode("utf-8"))
                self.assertEqual(manifest["format"], run.CHECKPOINT_STREAM_FORMAT)
                self.assertEqual(manifest["replay_count"], len(learner.replay))
                self.assertGreaterEqual(manifest["replay_chunks"], 2)
                for index in range(manifest["replay_chunks"]):
                    self.assertIn(f"replay/{index:06d}.pkl", names)
            loaded = run.load_checkpoint(path)
            self.assertEqual(len(loaded["learner"]["replay"]), len(learner.replay))
            resumed = run._learner(config, template)
            resumed.restore(loaded["learner"], env_template=template, copy_replay=False)
            self.assertEqual(len(resumed.replay), len(learner.replay))
            for original, restored in zip(learner.replay, resumed.replay, strict=True):
                self.assertTrue(original["input"] == restored["input"])
                self.assertEqual(original["policy"], restored["policy"])
                self.assertEqual(original["values"], restored["values"])
            # Corrupting replay_count in manifest.json must be rejected.
            tampered = Path(temporary) / "tampered.pt"
            with zipfile.ZipFile(path, "r") as src, zipfile.ZipFile(tampered, "w") as dst:
                for info in src.infolist():
                    data = src.read(info.filename)
                    if info.filename == "manifest.json":
                        bad = json.loads(data.decode("utf-8"))
                        bad["replay_count"] += 1
                        data = json.dumps(bad).encode("utf-8")
                    dst.writestr(info.filename, data)
            with self.assertRaisesRegex(ValueError, "replay count disagrees"):
                run.load_checkpoint(tampered)


if __name__ == "__main__":
    unittest.main()
