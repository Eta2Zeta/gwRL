"""Foreground campaign learning, checkpoint resume, evaluation and profiling.

Run ``python -m studies.campaign.run --help``. Defaults are deliberately bounded;
this module never launches another process or a background training job.
"""
from __future__ import annotations

import argparse
import gc
import hashlib
import json
import math
import os
import pickle
import random
import signal
import tempfile
import threading
import time
import zipfile
from collections import Counter
from contextlib import contextmanager
from dataclasses import asdict, dataclass, fields
from datetime import datetime
from pathlib import Path
from uuid import uuid4

import numpy as np
import torch

from studies.shared.file_replace import replace_file
from studies.shared.multiplayer_mcts import PLAYERS
from .curriculum import ROOT, compatibility, make_env, task_manifest
from .device_runtime import runtime_policy_for_device
from .episode_workers import EpisodeWorkers, SharedEpisodeWorkers, failed_position_name
from .evaluation import HELDOUT_SEEDS
from .learning import CampaignLearner, LearningConfig, ReplayTraceWriter, add_fresh_losses, fresh_game_losses
from .model_export import load_evaluation_models, load_initial_weights, save_model_export, validate_model_export
from .neural import (CampaignModelConfig, NeuralEvaluator, alliance_networks, alliance_weights,
                     resolve_neural_device)
from .opponent_pool import OpponentPool, expand_pool_paths

RUN_SCHEMA = "campaign-foreground-run-v1"
# Streaming single-file checkpoint container: small torch state plus chunked
# replay pickles so writing or loading a large replay buffer never buffers the
# full pickled buffer twice in memory.
CHECKPOINT_STREAM_FORMAT = "campaign-checkpoint-stream-v1"
REPLAY_CHUNK_SIZE = 2000
# How often self-play that never stops writes the inference server's totals to serving.jsonl.
SERVING_LOG_SECONDS = 60.0


@dataclass(frozen=True)
class RunConfig:
    seed: int = 1936
    calendar_rounds: int | None = 1
    batches: int = 1
    transitions_per_batch: int = 6
    parallel_envs: int = 2
    # Simulations of a search at a decision not kept as a training sample, and
    # at one that is (None: as many); LearningConfig.
    simulations: int = 2
    kept_simulations: int | None = None
    # Game rounds, from the first, whose moves self-play draws from the visit
    # shares (None: every game round); after them it plays the most visited
    # action (design document, section 4.5).
    sampling_game_rounds: int | None = None
    max_depth: int = 4
    hidden_dim: int = 16
    message_layers: int = 1
    value_scale: float = 100.0
    batch_size: int = 8
    epochs: int = 1
    learning_rate: float = 0.001
    replay_capacity: int = 512
    threads: int = 1
    checkpoint_every_waves: int | None = None
    checkpoint_interval_seconds: float = 1800.0
    complete_episodes: bool = False
    max_episodes: int | None = None
    cpu_budget: int | None = None
    neural_device: str = "cpu"
    episode_workers: int = 0
    sample_fraction: float = 1.0
    # With episode workers: games each process plays at once, their positions
    # evaluated together in the main process on neural_device. Zero plays one
    # game per process, evaluated there on CPU.
    games_per_process: int = 0
    # Self-play that never stops: the game threads play one game after another,
    # a trainer thread runs a network update after every parallel_envs finished
    # games, on neural_device beside the inference server, and the inference
    # server takes up the new networks between two inference batches (design
    # document, section 9.1).
    continuous: bool = False
    # "one": one network for all three alliances, told by its input which alliance
    # chooses, the default (docs/questions.md, Q-010); "three": a network for each
    # alliance.
    networks: str = "one"
    # The inference server runs one network's zone and position layers compiled
    # by torch.compile, for fixed numbers of states (design document, section 9.2).
    compiled_forward: bool = False
    # Simulations of a search whose positions go to the inference server in one
    # request (design document, section 4.7); LearningConfig.
    simulations_per_request: int = 1
    # A model export in models/ after every this many network updates, besides
    # the ones at the start and at every stop: at 256x16 an export takes about
    # 80 MB, and the two training runs of 22 November 2026, which exported after
    # each of their network updates, left 56 GB of exports
    # (docs/archive/records/disk_use_2026_12_06.md).
    model_export_every: int = 24
    # Historical opponent pool settings (design document, section 11).
    # opponent_fraction: share of games in which one or two seats play frozen
    # past checkpoints while only live-network seats produce training samples.
    opponent_fraction: float = 0.0
    opponent_two_seat_fraction: float = 0.5
    opponent_slots: int = 2
    opponent_games_per_slot: int = 8
    opponent_simulations: int | None = None

    def __post_init__(self):
        if not isinstance(self.neural_device, str) or self.neural_device not in {"cpu", "mps", "cuda"} and not (
                self.neural_device.startswith("cuda:") and self.neural_device[5:].isdigit()):
            raise ValueError("Neural device must be cpu, mps or an explicit CUDA device")
        positive = ("batches", "transitions_per_batch", "parallel_envs", "simulations", "max_depth",
                    "hidden_dim", "message_layers", "batch_size", "epochs",
                    "replay_capacity", "threads", "simulations_per_request", "model_export_every",
                    "opponent_slots", "opponent_games_per_slot")
        if any(type(getattr(self, key)) is not int or getattr(self, key) <= 0 for key in positive):
            raise ValueError("Run counts and dimensions must be positive integers")
        if self.kept_simulations is not None and (type(self.kept_simulations) is not int or self.kept_simulations <= 0):
            raise ValueError("Kept simulations must be a positive integer")
        if self.opponent_simulations is not None and (
                type(self.opponent_simulations) is not int or self.opponent_simulations <= 0):
            raise ValueError("Opponent simulations must be a positive integer")
        if not math.isfinite(self.opponent_fraction) or not 0.0 <= self.opponent_fraction <= 1.0:
            raise ValueError("Opponent fraction must be between 0 and 1")
        if not math.isfinite(self.opponent_two_seat_fraction) or not 0.0 <= self.opponent_two_seat_fraction <= 1.0:
            raise ValueError("Opponent two-seat fraction must be between 0 and 1")
        if self.opponent_slots > 255:
            raise ValueError("Opponent slots must be at most 255")
        if self.opponent_fraction > 0.0 and not self.continuous:
            raise ValueError("Historical opponent pool requires --continuous self-play")
        if self.sampling_game_rounds is not None and (
                type(self.sampling_game_rounds) is not int or self.sampling_game_rounds < 0):
            raise ValueError("Sampling game rounds must be a nonnegative integer")
        if self.calendar_rounds is not None and (type(self.calendar_rounds) is not int or not 1 <= self.calendar_rounds <= 11):
            raise ValueError("Curriculum horizon must be between one and eleven rounds")
        if type(self.seed) is not int or not 0 <= self.seed < 2**64:
            raise ValueError("Run seed must be an unsigned 64-bit integer")
        if type(self.complete_episodes) is not bool:
            raise ValueError("complete_episodes must be Boolean")
        if self.checkpoint_every_waves is not None and (
                type(self.checkpoint_every_waves) is not int or self.checkpoint_every_waves <= 0):
            raise ValueError("Explicit checkpoint wave interval must be a positive integer")
        if (type(self.checkpoint_interval_seconds) not in (int, float)
                or not math.isfinite(self.checkpoint_interval_seconds) or self.checkpoint_interval_seconds <= 0):
            raise ValueError("Checkpoint time interval must be positive and finite")
        if self.max_episodes is not None and (
                type(self.max_episodes) is not int or self.max_episodes <= 0 or not self.complete_episodes):
            raise ValueError("An exact episode limit requires complete episodes and a positive integer")
        if type(self.episode_workers) is not int or self.episode_workers < 0:
            raise ValueError("Episode workers must be a nonnegative integer")
        if self.episode_workers and (not self.complete_episodes or self.episode_workers > self.parallel_envs):
            raise ValueError("Episode workers play complete episodes, at most one worker per game in a batch")
        if type(self.games_per_process) is not int or self.games_per_process < 0:
            raise ValueError("Games per process must be a nonnegative integer")
        if self.games_per_process and not self.episode_workers:
            raise ValueError("Games per process needs episode workers")
        if self.sample_fraction != 1.0 and not self.episode_workers:
            raise ValueError("Only episode workers keep a share of their samples")
        if type(self.continuous) is not bool:
            raise ValueError("continuous must be Boolean")
        if type(self.compiled_forward) is not bool:
            raise ValueError("compiled_forward must be Boolean")
        if self.continuous and not self.games_per_process:
            raise ValueError("Self-play that never stops needs games per process, which share one inference server")
        if self.networks not in ("three", "one"):
            raise ValueError("networks must be three or one")
        if self.cpu_budget is not None:
            if type(self.cpu_budget) is not int or self.cpu_budget <= 0 or self.cpu_budget > (os.cpu_count() or 1):
                raise ValueError("CPU budget must fit available logical cores")
            if busy_cores(self) > self.cpu_budget:
                raise ValueError("Tensor threads, search workers and coordinator exceed CPU budget")


def busy_cores(config: RunConfig) -> int:
    """Conservative concurrent cores: one per game process, or threads plus roots."""
    if config.episode_workers:
        # Workers play while the coordinator waits; updates run after collection,
        # or beside it, on a core of their own, in self-play that never stops.
        return max(config.episode_workers, config.threads) + 1 + int(config.continuous)
    return config.threads + config.parallel_envs + 1


def source_hashes() -> dict[str, str]:
    paths = [*sorted((ROOT / "studies/campaign").glob("*.py")),
             ROOT / "studies/shared/campaign_adapter.py", ROOT / "studies/shared/multiplayer_mcts.py",
             ROOT / "studies/shared/immutable_json.py",
             *sorted((ROOT / "include").rglob("*.hpp")), *sorted((ROOT / "src").rglob("*.cpp")),
             *sorted((ROOT / "src").rglob("*.inc"))]
    # Forward slashes, so Windows and macOS name the same sources the same way.
    return {path.relative_to(ROOT).as_posix(): hashlib.sha256(path.read_bytes()).hexdigest() for path in paths}


def _json(path: Path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    descriptor, temporary = tempfile.mkstemp(prefix=".report-", suffix=".json", dir=path.parent)
    try:
        with os.fdopen(descriptor, "w") as handle:
            handle.write(json.dumps(value, sort_keys=True, indent=2, allow_nan=False) + "\n")
            handle.flush()
            os.fsync(handle.fileno())
        replace_file(temporary, path)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)


def _record_failed_games(output: Path, runner: dict, failed: list[dict]) -> None:
    """Note each failed game; a failed position is saved beside the run, not in its checkpoint.

    A game process writes it there itself and names the file in the failure;
    a position that comes back with the failure is written here."""
    for failure in failed:
        state = failure.pop("state", None)
        if state is not None:
            position = Path("failed-positions") / failed_position_name(failure)
            (output / position).parent.mkdir(exist_ok=True)
            # UTF-8 with bare newlines: Windows would otherwise write its code page.
            (output / position).write_text(state, encoding="utf-8", newline="\n")
            failure["position"] = position.as_posix()
        runner.setdefault("failed_games", []).append({"batch": runner["batch_index"], **failure})


def _learner(config: RunConfig, template):
    device = resolve_neural_device(config.neural_device)
    runtime_policy = runtime_policy_for_device(device)
    torch.set_num_threads(config.threads)
    random.seed(config.seed)
    np.random.seed(config.seed % (2 ** 32))
    torch.manual_seed(config.seed)
    model_config = CampaignModelConfig(hidden_dim=config.hidden_dim, message_layers=config.message_layers,
        value_scale=config.value_scale)
    models = alliance_networks(model_config, config.networks, device=device)
    learning = LearningConfig(simulations=config.simulations, kept_simulations=config.kept_simulations,
        sampling_game_rounds=config.sampling_game_rounds, max_depth=config.max_depth,
        batch_size=config.batch_size, epochs=config.epochs, learning_rate=config.learning_rate,
        replay_capacity=config.replay_capacity, value_scale=config.value_scale, seed=config.seed,
        sample_fraction=config.sample_fraction, networks=config.networks,
        simulations_per_request=config.simulations_per_request,
        opponent_simulations=config.opponent_simulations)
    return CampaignLearner(models, model_config, learning, compatibility=compatibility(template),
                           runtime_policy=runtime_policy)


def _save(path: Path, learner: CampaignLearner, runner: dict, *, backup_current=True):
    if isinstance(learner, CampaignLearner):
        learner_state = learner.checkpoint(include_replay=False)
        replay = learner.replay
    else:
        learner_state = learner.checkpoint()
        replay = []
    state_payload = {"schema": RUN_SCHEMA, "runner": runner, "learner": learner_state}
    descriptor, temporary = tempfile.mkstemp(prefix=".checkpoint-", suffix=".pt", dir=path.parent)
    try:
        with os.fdopen(descriptor, "wb") as handle:
            # Write an uncompressed ZIP64 container directly to disk: `state.pt`
            # holds the models, optimizer and runner (tiny `data.pkl`), and each
            # `replay/NNNNNN.pkl` streams REPLAY_CHUNK_SIZE samples with a fresh
            # pickler memo table so saving never holds gigabyte BytesIO copies.
            with zipfile.ZipFile(handle, mode="w", compression=zipfile.ZIP_STORED, allowZip64=True) as archive:
                with archive.open("state.pt", "w", force_zip64=True) as entry:
                    torch.save(state_payload, entry, pickle_protocol=5)
                chunks = 0
                for start in range(0, len(replay), REPLAY_CHUNK_SIZE):
                    with archive.open(f"replay/{chunks:06d}.pkl", "w", force_zip64=True) as entry:
                        pickle.Pickler(entry, protocol=5).dump(replay[start:start + REPLAY_CHUNK_SIZE])
                    chunks += 1
                manifest = {"format": CHECKPOINT_STREAM_FORMAT, "schema": RUN_SCHEMA,
                            "replay_chunks": chunks, "replay_count": len(replay)}
                archive.writestr("manifest.json", json.dumps(manifest, sort_keys=True).encode("utf-8"))
            handle.flush()
            os.fsync(handle.fileno())
        if backup_current and path.exists():
            # Keep the last fully written snapshot independently of the new
            # rename. A hard link shares immutable bytes, not another copy of
            # what may be a large replay buffer. Both names are on this volume.
            backup_descriptor, backup = tempfile.mkstemp(prefix=".checkpoint-previous-", dir=path.parent)
            os.close(backup_descriptor)
            os.unlink(backup)
            try:
                os.link(path, backup)
                replace_file(backup, path.with_name(path.name + ".previous"))
            finally:
                if os.path.exists(backup):
                    os.unlink(backup)
        replace_file(temporary, path)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)


def load_checkpoint(path: str | Path) -> Any:
    """Load a foreground-run checkpoint (streaming ZIP64 container or legacy torch.save)."""
    target = Path(path)
    if zipfile.is_zipfile(target):
        with zipfile.ZipFile(target, "r") as archive:
            if "manifest.json" in archive.namelist():
                manifest = json.loads(archive.read("manifest.json").decode("utf-8"))
                if manifest.get("format") != CHECKPOINT_STREAM_FORMAT:
                    raise ValueError("Unsupported foreground-run checkpoint")
                chunk_count = manifest.get("replay_chunks")
                expected_count = manifest.get("replay_count")
                if (type(chunk_count) is not int or chunk_count < 0
                        or type(expected_count) is not int or expected_count < 0):
                    raise ValueError("Unsupported foreground-run checkpoint")
                with archive.open("state.pt", "r") as entry:
                    value = torch.load(entry, map_location="cpu", weights_only=False)
                if not isinstance(value, dict) or not isinstance(value.get("learner"), dict):
                    raise ValueError("Unsupported foreground-run checkpoint")
                if chunk_count:
                    replay: list[Any] = []
                    for index in range(chunk_count):
                        with archive.open(f"replay/{index:06d}.pkl", "r") as entry:
                            chunk = pickle.load(entry)
                        if not isinstance(chunk, list):
                            raise ValueError("Unsupported foreground-run checkpoint")
                        replay.extend(chunk)
                    if len(replay) != expected_count:
                        raise ValueError("Checkpoint replay count disagrees with manifest")
                    value["learner"]["replay"] = replay
                elif expected_count:
                    raise ValueError("Checkpoint replay count disagrees with manifest")
                return value
    # Our own local checkpoints contain optimizer/RNG objects as well as tensors.
    return torch.load(target, map_location="cpu", weights_only=False)


def _read(path: Path):
    value = load_checkpoint(path)
    if not isinstance(value, dict) or set(value) != {"schema", "runner", "learner"} or value["schema"] != RUN_SCHEMA:
        raise ValueError("Unsupported foreground-run checkpoint")
    if value["runner"]["runtime_source_sha256"] != source_hashes():
        raise ValueError("Runtime sources changed; an explicit checkpoint migration is required")
    return value


def recovery_checkpoint_due(config: RunConfig, wave_index: int, last_saved: float, now: float) -> bool:
    """Explicit wave cadence is retained for controlled comparisons and tests.

    Normal runs use elapsed wall time, independently of game/learning progress.
    The caller advances last_saved only after a successful durable write.
    """
    if config.checkpoint_every_waves is not None:
        return wave_index % config.checkpoint_every_waves == 0
    return now - last_saved >= config.checkpoint_interval_seconds


def _config(args, saved=None):
    values = asdict(RunConfig()) if saved is None else dict(saved)
    for field in fields(RunConfig):
        override = getattr(args, field.name, None)
        if override is not None:
            if saved is not None and override != values[field.name]:
                raise ValueError(f"Resume configuration differs: {field.name}")
            values[field.name] = override
    if getattr(args, "full_campaign", False):
        if saved is not None and values["calendar_rounds"] is not None:
            raise ValueError("Cannot resume a curriculum checkpoint as a full campaign")
        values["calendar_rounds"] = None
    return RunConfig(**values)


def train(args) -> int:
    if getattr(args, "record_replay", False) and args.resume:
        raise ValueError("--record-replay currently requires a fresh run; existing replay prefixes are preserved")
    loaded = _read(args.resume) if args.resume else None
    resuming = loaded is not None
    config = _config(args, loaded["runner"]["config"] if loaded else None)
    if config.episode_workers and getattr(args, "record_replay", False):
        raise ValueError("--record-replay uses the in-process collector; run without --episode-workers")
    output = (args.run_dir or (args.resume.parent if args.resume else ROOT / "studies/campaign/runs" /
              f"{datetime.now():%Y%m%d-%H%M%S}-{uuid4().hex[:8]}" )).resolve()
    continuing_here = args.resume is not None and output == args.resume.parent.resolve()
    if not continuing_here and output.exists() and any(output.iterdir()):
        raise ValueError("Choose an empty run directory; existing results are preserved")
    output.mkdir(parents=True, exist_ok=True)
    template = make_env(config.seed, calendar_rounds=config.calendar_rounds)
    learner = _learner(config, template)
    runner = loaded["runner"] if loaded else {
        "config": asdict(config), "runtime_source_sha256": source_hashes(),
        "batch_index": 0, "wave_index": 0, "training_environment_seeds": [],
        "task": task_manifest(template), "updates": [], "batch_sizes": [],
        "active_episode_seeds": [], "total_waves": 0,
        "episode_wave_limit": config.transitions_per_batch, "budget_extensions": []}
    if loaded:
        learner.restore(loaded["learner"], env_template=template, copy_replay=False)
    elif getattr(args, "initial_models", None) is not None:
        runner["initial_models"] = load_initial_weights(args.initial_models, learner)
    if not loaded and getattr(args, "opponent_pool", None):
        runner["opponent_pool"] = expand_pool_paths(args.opponent_pool)
    opponent_pool = (OpponentPool(runner.get("opponent_pool", []), model_config=learner.model_config,
                                  networks=config.networks, layout_version=learner.layout_version,
                                  opponent_fraction=config.opponent_fraction,
                                  two_seat_fraction=config.opponent_two_seat_fraction,
                                  active_slots=config.opponent_slots,
                                  games_per_slot=config.opponent_games_per_slot)
                     if config.opponent_fraction > 0.0 else None)
    # Restore owns its committed state. Keeping the input archive alive pins
    # every original replay row even after the learner evicts those examples.
    loaded = None
    if resuming:
        gc.collect()
    extension = getattr(args, "extend_episode_budget", None)
    if extension is not None:
        old_limit = runner["episode_wave_limit"]
        if not config.complete_episodes or extension <= old_limit:
            raise ValueError("An episode budget extension must increase the existing complete-episode limit")
        runner["budget_extensions"].append({"old_limit": old_limit, "new_limit": extension,
                                           "batch": runner["batch_index"], "wave": runner["wave_index"]})
        runner["episode_wave_limit"] = extension
    stopped = False
    exhausted = False
    signal_name = None

    def request_stop(number, _frame):
        nonlocal stopped, signal_name
        stopped, signal_name = True, signal.Signals(number).name

    # A Windows supervisor asks for a stop with Ctrl+Break, which arrives as SIGBREAK.
    stop_signals = (signal.SIGINT, signal.SIGTERM, *([signal.SIGBREAK] if hasattr(signal, "SIGBREAK") else []))
    old_handlers = {number: signal.signal(number, request_stop) for number in stop_signals}
    manifest_path, checkpoint_path = output / "manifest.json", output / "checkpoint.pt"
    recovering_previous = resuming and args.resume.resolve() == checkpoint_path.with_name(
        checkpoint_path.name + ".previous").resolve()
    started = time.perf_counter()
    initial_waves = runner["total_waves"]
    initial_transitions = learner.counters["transitions"]
    replay_writer = None
    timings = {name: 0.0 for name in (
        "collection", "learning_updates", "checkpoint_save", "model_export", "progress_reporting")}
    checkpoint_saves = 0
    model_exports = 0
    latest_model_export = None
    last_checkpoint_time = time.monotonic()
    workers = None

    @contextmanager
    def measure(name):
        before = time.perf_counter()
        try:
            yield
        finally:
            timings[name] += time.perf_counter() - before

    def save_checkpoint(path):
        nonlocal recovering_previous, checkpoint_saves, last_checkpoint_time
        with measure("checkpoint_save"):
            # A caller explicitly recovering the backup has not vouched for
            # the newest file. Do not overwrite that known-good backup with it.
            _save(path, learner, runner, backup_current=not (recovering_previous and path == checkpoint_path))
            checkpoint_saves += 1
            if path == checkpoint_path:
                recovering_previous = False
                last_checkpoint_time = time.monotonic()

    def export_model():
        nonlocal latest_model_export, model_exports
        relative = Path("models") / f"generation-{learner.generation:06d}.pt"
        with measure("model_export"):
            if (output / relative).exists():
                metadata = validate_model_export(output / relative, learner, runner)
            else:
                metadata = save_model_export(output / relative, learner, runner)
                model_exports += 1
        latest_model_export = {**metadata, "path": relative.as_posix()}
        if opponent_pool is not None:
            exported_path = str((output / relative).resolve())
            if opponent_pool.add_export(exported_path, validate=True):
                runner["opponent_pool"] = list(opponent_pool.archive)

    def export_if_due():
        # After a network update: every config.model_export_every network updates.
        if learner.generation % config.model_export_every == 0:
            export_model()

    def factory(seed):
        runner["training_environment_seeds"].append(seed)
        return make_env(seed, calendar_rounds=config.calendar_rounds)

    def persist(status, *, recovery=True):
        if recovery:
            save_checkpoint(checkpoint_path)
        with measure("progress_reporting"):
            _json(manifest_path, {"schema": RUN_SCHEMA, "status": status,
                "checkpoint": checkpoint_path.name, "runner": runner, "counters": learner.counters,
                "latest_model_export": latest_model_export,
                "checkpoint_saves_this_invocation": checkpoint_saves,
                "model_exports_this_invocation": model_exports,
                "recovery_policy": {"interval_seconds": config.checkpoint_interval_seconds,
                                    "explicit_wave_override": config.checkpoint_every_waves,
                                    "save_after_each_update": False},
                "replay_trace": replay_writer.path.name if replay_writer else None,
                "software": {"torch": torch.__version__, "device": config.neural_device, "threads": config.threads,
                             "rules_device": "cpu", "search_device": "cpu",
                             "network_input": learner.layout_version},
                "resources": {"logical_cores": os.cpu_count(), "cpu_budget": config.cpu_budget,
                              "conservative_thread_budget": busy_cores(config),
                              "episode_workers": config.episode_workers,
                              "interop_threads": torch.get_num_interop_threads(),
                              "device_runtime": learner._device_runtime.stats()
                                  if learner._device_runtime is not None else None},
                "elapsed_seconds_this_invocation": time.perf_counter() - started,
                "timings_seconds_this_invocation": dict(timings),
                "collection_transitions_per_second_this_invocation":
                    (learner.counters["transitions"] - initial_transitions) / timings["collection"]
                    if timings["collection"] else None,
                # Timing is an invocation report, never deterministic runner
                # state. This snapshot excludes its own JSON write and later
                # progress output; subsequent reports include earlier writes.
                "timing_scope": "After initialization, non-overlapping buckets through this snapshot; "
                                "current report write and later output excluded; learning includes finish_batch.",
                "full_target_game": runner["task"]["full_target_game"],
                "limits": "Bounded training and bootstrapped cutoffs are not evidence of strategic strength."})

    def progress(event, collection=None, episodes=None):
        with measure("progress_reporting"):
            value = {"event": event, "batch": runner["batch_index"], "wave": runner["wave_index"],
                     "counters": learner.counters.copy(), "elapsed_seconds": time.perf_counter() - started,
                     "clocks": [env.observation()["state"]["clock"] for env in learner.parallel_envs],
                     "terminal": [env.is_terminal() for env in learner.parallel_envs],
                     "last_actions": collection["events"] if collection else [],
                     "terminal_returns": [list(env.returns()) if env.is_terminal() else None
                                          for env in learner.parallel_envs]}
            if episodes is not None:
                value["episodes"] = episodes
            print(json.dumps(value, sort_keys=True), flush=True)
            with (output / "progress.jsonl").open("a") as handle:
                handle.write(json.dumps(value, sort_keys=True) + "\n")
                handle.flush()

    def self_play_never_stops() -> bool:
        """Self-play that never stops; returns whether a game reached the transition guard.

        The game threads play one game after another, fed new seeds as they finish.
        A finished game's training samples join the replay buffer at once
        (`accept_episode`). After every config.parallel_envs finished games a
        trainer thread runs one network update, while the games go on with the
        networks they have. When it is done, the inference server takes up the new
        networks between two inference batches, for every game at once, and the
        run exports them and saves a checkpoint when one is due; only then can the
        next network update start. Games in play when the run stops are lost.
        """
        last_start = getattr(args, "no_new_batch_after", None)
        state = {"version": learner.network_version(), "root": len(runner["training_environment_seeds"]),
                 "fed": 0, "accepted": 0, "finished": [], "failed": 0, "feeding": True, "exhausted": False,
                 "mark": None, "logged": time.perf_counter()}
        pool_rng = random.Random(f"campaign-opponent-pool:{config.seed}:{runner['batch_index']}:{state['root']}")
        initial_opponents = opponent_pool.initial_slot_payloads(pool_rng) if opponent_pool is not None else None

        def serving_mark(server):
            # The inference server's totals now, to time its work while an update runs and between updates.
            stats = server.stats
            return (time.perf_counter(), stats.evaluations, stats.rounds, stats.forward_seconds, stats.idle_seconds)

        def serving_between(before, after):
            seconds, evaluations, rounds, forward, idle = (b - a for a, b in zip(before, after))
            return {"seconds": seconds, "evaluations": evaluations, "inference_batches": rounds,
                    "answering_seconds": forward, "idle_seconds": idle}

        def log_serving(server):
            # The inference server's totals once a minute, in serving.jsonl: what it has
            # answered while the games play, which a network update's report shows only
            # when one ends. Rates are the differences between two lines.
            now = time.perf_counter()
            if now - state["logged"] < SERVING_LOG_SECONDS:
                return
            state["logged"] = now
            stats = server.stats
            line = {"time": datetime.now().isoformat(timespec="seconds"), "seconds": round(now - started, 1),
                    "requests": stats.requests, "evaluations": stats.evaluations,
                    "opponent_evaluations": stats.opponent_evaluations, "inference_batches": stats.rounds,
                    "states": sum(size * count for size, count in stats.positions_per_pass.items()),
                    "answering_seconds": round(stats.forward_seconds, 3), "idle_seconds": round(stats.idle_seconds, 3),
                    "receiving_seconds": round(stats.receive_seconds, 3),
                    "replying_seconds": round(stats.reply_seconds, 3),
                    "games_finished": state["accepted"], "network_updates": runner["batch_index"],
                    "updating": trainer["thread"] is not None}
            with (output / "serving.jsonl").open("a") as handle:
                handle.write(json.dumps(line) + "\n")
        trainer = {"thread": None, "result": None, "error": None, "seconds": 0.0, "episodes": [],
                   "weights": None, "version": None}

        def live_weights():
            return alliance_weights(learner.models, clone=True)

        def feed():
            if (not state["feeding"] or stopped or runner["batch_index"] >= config.batches
                    or (last_start is not None and time.time() >= last_start)):
                state["feeding"] = False
                return None
            seed = learner.environment_random.getrandbits(63)
            runner["training_environment_seeds"].append(seed)
            task = {"root": state["root"], "seed": seed, "batch_version": state["version"],
                    "max_transitions": runner["episode_wave_limit"]}
            if opponent_pool is not None:
                task["seats"] = opponent_pool.assign_game(pool_rng)
            state["root"] += 1
            state["fed"] += 1
            return task

        def start_update(server):
            episodes, state["finished"], state["failed"] = state["finished"], [], 0
            learner.action_history.clear()  # Only the events of games since this update began.
            trainer.update(result=None, error=None, episodes=episodes, started=serving_mark(server),
                           before=state["mark"])

            def work():
                began = time.perf_counter()
                try:
                    trainer["result"] = learner.update()
                    # Read here, where nothing else touches the live networks.
                    trainer["weights"], trainer["version"] = live_weights(), learner.network_version()
                except BaseException as error:  # Raised again in the serving thread.
                    trainer["error"] = error
                trainer["seconds"] = time.perf_counter() - began

            # The trainer works on the inference server's device beside it. Until it
            # ends, the inference server runs no compiled layers, and the device's
            # caches are released only by the inference server's thread, between two
            # of its inference batches, while the trainer waits for it: on the Mac's
            # GPU a compiled layer or a release beside the trainer's work deadlocks
            # or aborts the process (answer_as_written, device_runtime).
            if learner._device_runtime is not None:
                learner._device_runtime.hold()
                learner.release_between_steps = server.release_between_steps
            server.answer_as_written(True)
            trainer["thread"] = threading.Thread(target=work, name="campaign-trainer", daemon=True)
            trainer["thread"].start()

        def finish_update(server):
            nonlocal stopped, signal_name
            trainer["thread"].join()
            trainer["thread"] = None
            learner.release_between_steps = None
            if learner._device_runtime is not None:
                learner._device_runtime.held = False
            if trainer["error"] is not None:
                if learner._device_runtime is not None:
                    learner._device_runtime.release()
                raise trainer["error"]
            # Release MPS training buffers while no other thread touches the
            # device (trainer has joined and server runs non-overlapped while
            # as_written holds), keeping steady inference and checkpoint saves
            # well within the memory allowance.
            gc.collect()
            learner.release_device_memory()
            timings["learning_updates"] += trainer["seconds"]
            serving = {}
            if server is not None:
                ended = serving_mark(server)
                serving["during_update"] = serving_between(trainer["started"], ended)
                if trainer["before"] is not None:
                    serving["before_update"] = serving_between(trainer["before"], trainer["started"])
                server.take_up(trainer["weights"], trainer["version"])
                server.answer_as_written(False)
                state["mark"] = serving_mark(server)
            state["version"] = trainer["version"]
            episodes = trainer["episodes"]
            samples = sum(len(result["records"]) for result in episodes)
            update_entry = {
                "rollout": {"samples": samples, "terminal_samples": samples, "bootstrap_samples": 0,
                            "terminal": True, "games": len(episodes),
                            "rollout_versions": sorted({version for result in episodes
                                                        for _, version in result["network_versions"]})},
                "update": trainer["result"], "update_seconds": trainer["seconds"], "serving": serving,
                "fresh_games": add_fresh_losses(result["fresh_losses"] for result in episodes),
                "elapsed_seconds": time.perf_counter() - started, "counters": learner.counters.copy(),
                "evaluator": workers.report(server),
                "episodes": [{"root": result["root"], "seed": result["seed"], "terminal": result["terminal"],
                              "transitions_this_batch": result["counts"]["transitions"],
                              "decisions_by_actor": dict(Counter(event["owner"] for event in result["events"]
                                                                 if event["owner"] is not None)),
                              "action_counts": dict(Counter(event.get("action_kind", event["kind"])
                                                            for event in result["events"])),
                              "clock": result["clock"], "wealth": result["wealth"],
                              "observed_terminal_returns": result["returns"], "worker_seconds": result["seconds"],
                              "network_versions": result["network_versions"],
                              "fresh_losses": result["fresh_losses"],
                              **({"seats": result["seats"]} if "seats" in result else {})} for result in episodes]}
            if opponent_pool is not None:
                update_entry["opponent_pool"] = opponent_pool.status()
            runner["updates"].append(update_entry)
            runner["batch_index"] += 1
            runner["total_waves"] += 1  # A network update counts as one wave, as a worker batch does.
            learner.counters["batches"] += 1
            export_if_due()
            persist("running", recovery=recovery_checkpoint_due(config, runner["batch_index"],
                                                                last_checkpoint_time, time.monotonic()))
            progress("update")
            if args.stop_after_waves is not None and runner["total_waves"] - initial_waves >= args.stop_after_waves:
                stopped, signal_name = True, "bounded_smoke_stop"

        def keep_playing(server, records):
            # Each finished game's record leaves the list as it is read: kept, the
            # records of every game played would grow memory without end.
            while records:
                result = records.pop(0)
                if opponent_pool is not None:
                    opponent_pool.release_game(result.get("seat_slots") or result.get("seats"))
                state["accepted"] += 1
                if "failure" in result:
                    _record_failed_games(output, runner, [result])
                    state["failed"] += 1
                    if state["failed"] * 2 > config.parallel_envs:
                        raise RuntimeError(f"Most of a network update's games failed, last with {result['failure']}")
                elif not result["terminal"]:
                    state["exhausted"] = True  # The transition guard ended it, as in a batch.
                else:
                    # How well the networks now serving predict this game, before it trains them.
                    result["fresh_losses"] = fresh_game_losses(server.models, result["records"],
                                                               learner.config.value_scale)
                    learner.accept_episode(result)
                    state["finished"].append(result)
            if trainer["thread"] is not None and not trainer["thread"].is_alive():
                finish_update(server)
            if opponent_pool is not None:
                opponent_pool.rotate_idle(server, pool_rng)
            log_serving(server)
            if stopped or state["exhausted"] or runner["batch_index"] >= config.batches:
                return False
            if trainer["thread"] is None:
                played_out = not state["feeding"] and state["accepted"] >= state["fed"]
                if len(state["finished"]) >= config.parallel_envs or (played_out and state["finished"]):
                    start_update(server)
                elif played_out:
                    return False  # Nothing left to play or to train on.
            return True

        nested = ("checkpoint_save", "model_export", "progress_reporting")
        before = sum(timings[name] for name in nested)
        began = time.perf_counter()
        workers.play_continuously(feed, weights=live_weights(), version=state["version"], keep_playing=keep_playing,
                                  initial_opponents=initial_opponents)
        # Self-play's own time, without the exports and checkpoints saved between two
        # inference batches; network updates ran beside it and are timed apart.
        timings["collection"] += time.perf_counter() - began - (sum(timings[name] for name in nested) - before)
        if trainer["thread"] is not None:
            finish_update(None)
        return state["exhausted"]

    try:
        if config.episode_workers:
            if learner.env is None:
                learner.env = template  # Reference context only; workers play from their own seeds.
            # Game processes write a failed game's position here themselves
            # (_keep_failed_position), and each game's moves as it plays them
            # (_open_move_log); the training process copies a crashed game
            # process's crash report (keep_crash_report).
            settings = dict(calendar_rounds=config.calendar_rounds, model_config=learner.model_config,
                            learning_config=asdict(learner.config), rules_version=learner.compatibility["rules"],
                            failed_positions=str(output / "failed-positions"), game_moves=str(output / "game-moves"))
            workers = (SharedEpisodeWorkers(config.episode_workers, config.games_per_process,
                                            device=resolve_neural_device(config.neural_device),
                                            runtime_policy=learner._device_runtime,
                                            compiled_forward=config.compiled_forward,
                                            crash_reports=str(output / "crash-reports"), **settings)
                       if config.games_per_process else EpisodeWorkers(config.episode_workers, **settings))
        if getattr(args, "record_replay", False):
            replay_writer = ReplayTraceWriter(output / "replay.jsonl", {
                "kind": "training", "config": asdict(config), "task": runner["task"],
                "runtime_source_sha256": runner["runtime_source_sha256"],
                "model_config": learner.model_config, "initial_model_versions": learner.model_versions()})
            learner.set_replay_observer(replay_writer)
        if not resuming:
            export_model()
            save_checkpoint(output / "initial.pt")
            persist("initialized")
        else:
            # Preserve already published generation files when restoring an
            # earlier recovery point. The current recovery generation, rather
            # than a possibly newer manifest/export, is authoritative here.
            export_model()
        last_start = getattr(args, "no_new_batch_after", None)
        if config.continuous:
            exhausted = self_play_never_stops()
        while (not config.continuous and runner["batch_index"] < config.batches and not stopped
               and (last_start is None or time.time() < last_start or learner.frozen_models is not None)
               and (config.max_episodes is None or learner.counters["episodes"] < config.max_episodes
                    or learner.frozen_models is not None)):
            if workers is not None:
                # Worker batches start, finish and checkpoint as a whole; an
                # interrupted or guarded batch is discarded and replays exactly.
                count = config.parallel_envs
                if config.max_episodes is not None:
                    count = min(count, config.max_episodes - learner.counters["episodes"])
                # The learner keeps only this training iteration's events, which the
                # progress report reads; all of a run's would fill memory within days.
                learner.action_history.clear()
                with measure("collection"):
                    collection = learner.collect_episodes(workers, count, runner["episode_wave_limit"],
                                                          stop=lambda: stopped)
                if collection is None:
                    break
                runner["active_episode_seeds"] = collection["seeds"]
                if collection["exhausted"]:
                    exhausted = True
                    break
                runner["training_environment_seeds"].extend(collection["seeds"])
                _record_failed_games(output, runner, collection["failed"])
                runner["total_waves"] += 1
                episodes = [{"root": result["root"], "seed": result["seed"], "terminal": result["terminal"],
                             "transitions_this_batch": result["counts"]["transitions"],
                             "decisions_by_actor": dict(Counter(e["owner"] for e in result["events"]
                                                                if e["owner"] is not None)),
                             "action_counts": dict(Counter(e.get("action_kind", e["kind"]) for e in result["events"])),
                             "clock": result["clock"], "wealth": result["wealth"],
                             "observed_terminal_returns": result["returns"], "worker_seconds": result["seconds"]}
                            for result in collection["results"]]
                progress("episodes_completed", episodes=episodes)
                with measure("learning_updates"):
                    rollout = learner.finish_batch()
                    update = learner.update()
                    learner.release_device_memory()
                runner["updates"].append({"rollout": rollout, "update": update, "episodes": episodes})
                if config.games_per_process:
                    runner["updates"][-1]["evaluator"] = workers.report()
                runner["batch_index"] += 1
                export_if_due()
                persist("running", recovery=recovery_checkpoint_due(
                    config, runner["batch_index"], last_checkpoint_time, time.monotonic()))
                progress("update")
                if args.stop_after_waves is not None and runner["total_waves"] - initial_waves >= args.stop_after_waves:
                    stopped, signal_name = True, "bounded_smoke_stop"
                continue
            if learner.frozen_models is None:
                with measure("collection"):
                    learner.action_history.clear()  # Only this training iteration's events.
                    if config.complete_episodes or not learner.parallel_envs:
                        root_count = config.parallel_envs
                        if config.max_episodes is not None:
                            root_count = min(root_count, config.max_episodes - learner.counters["episodes"])
                        roots = [learner._new_env(factory) for _ in range(root_count)]
                        runner["active_episode_seeds"] = runner["training_environment_seeds"][-root_count:]
                    else:
                        roots = learner.parallel_envs
                    learner.begin_batch_many(roots)
            limit = runner["episode_wave_limit"] if config.complete_episodes else config.transitions_per_batch
            while runner["wave_index"] < limit and not stopped:
                if config.complete_episodes and all(env.is_terminal() for env in learner.parallel_envs):
                    break
                with measure("collection"):
                    result = learner.collect_many(1, None if config.complete_episodes else factory)
                runner["batch_sizes"].extend(result.get("inference_batch_sizes", []))
                runner["wave_index"] += 1
                progress("episode_completed" if any(event["terminal"] for event in result["events"]) else "rollout", result)
                completed_waves = runner["total_waves"] + 1
                runner["total_waves"] = completed_waves
                if recovery_checkpoint_due(config, runner["wave_index"], last_checkpoint_time, time.monotonic()):
                    persist("running")
                if args.stop_after_waves is not None and completed_waves - initial_waves >= args.stop_after_waves:
                    stopped, signal_name = True, "bounded_smoke_stop"
            if not stopped:
                if config.complete_episodes and not all(env.is_terminal() for env in learner.parallel_envs):
                    exhausted = True
                    break
                with measure("progress_reporting"):
                    history = learner.action_history
                    episodes = []
                    for index, env in enumerate(learner.parallel_envs):
                        events = [event for event in history if event["root"] == index]
                        episodes.append({"root": index, "seed": runner["active_episode_seeds"][index],
                            "terminal": env.is_terminal(), "transitions_this_batch": len(events),
                            "decisions_by_actor": dict(Counter(e["owner"] for e in events if e["owner"] is not None)),
                            "action_counts": dict(Counter(e.get("action_kind", e["kind"]) for e in events)),
                            "clock": env.observation()["state"]["clock"], "wealth": env.wealth(),
                            "observed_terminal_returns": list(env.returns()) if env.is_terminal() else None})
                with measure("learning_updates"):
                    rollout = learner.finish_batch()
                    if config.complete_episodes and rollout["bootstrap_samples"]:
                        raise RuntimeError("Complete-episode training must never create bootstrap labels")
                    update = learner.update()
                runner["updates"].append({"rollout": rollout, "update": update, "episodes": episodes})
                runner["batch_index"] += 1
                runner["wave_index"] = 0
                export_if_due()
                persist("running", recovery=False)
                progress("update")
        status = "interrupted" if stopped else "episode_budget_exhausted" if exhausted else "completed"
        # The network a run stops with is exported whatever model_export_every
        # says, so that its last export is its final network and a run that has
        # ended for good keeps it without its checkpoints (AGENTS.md).
        export_model()
        persist(status)
        progress(status)
        if replay_writer is not None:
            replay_writer({"type": "run_end", "status": status, "stop_reason": signal_name,
                           "counters": learner.counters.copy()})
        print(json.dumps({"run_dir": str(output), "status": status,
                          "stop_reason": signal_name, "checkpoint": str(checkpoint_path)}, sort_keys=True), flush=True)
        return 130 if stopped else 2 if exhausted else 0
    finally:
        if workers is not None:
            workers.terminate()  # Idle between batches; mid-batch games are discarded.
        if replay_writer is not None:
            replay_writer.close()
        for number, handler in old_handlers.items():
            signal.signal(number, handler)


def evaluate_command(args) -> int:
    from .evaluation import evaluate, validate_heldout_seeds
    torch.set_num_threads(1)
    requested_device = getattr(args, "neural_device", None)
    loaded = (load_evaluation_models(args.checkpoint) if requested_device is None else
              load_evaluation_models(args.checkpoint, device=requested_device))
    config = RunConfig(**loaded["config"])
    torch.set_num_threads(config.threads)
    template = make_env(config.seed, calendar_rounds=config.calendar_rounds)
    versions = loaded["model_versions"]
    version = hashlib.sha256(json.dumps(versions, sort_keys=True).encode()).hexdigest()
    evaluation_device = next(loaded["models"][PLAYERS[0]].parameters()).device
    device_runtime = runtime_policy_for_device(evaluation_device)
    evaluator = NeuralEvaluator(loaded["models"], version=version, runtime_policy=device_runtime)
    seeds = [int(value) for value in args.seeds.split(",")]
    targets = PLAYERS if args.target == "all" else (args.target,)
    separation = validate_heldout_seeds({player: seeds for player in PLAYERS},
                                      [config.seed, *loaded["training_environment_seeds"]])
    report = {"schema": "campaign-evaluation-bundle-v1", "task": task_manifest(template),
              "training_seed": config.seed, "seed_separation": separation,
              "model_versions": versions,
              "execution": {"rules": "cpu", "search": "cpu", "neural_device":
                            str(next(loaded["models"][PLAYERS[0]].parameters()).device)},
              "results": []}
    for player in targets:
        result = evaluate(lambda seed: make_env(seed, calendar_rounds=config.calendar_rounds), evaluator,
            target_player=player, seeds=seeds, baseline_style=args.baseline_style,
            simulations=args.simulations, max_depth=args.max_depth, max_transitions=args.max_transitions,
            target_script=args.target_script)
        report["results"].append(result)
        print(json.dumps({"target": player, "terminal_games": result["terminal_games"],
                          "truncated_games": result["truncated_games"]}), flush=True)
    report["execution"]["device_runtime"] = device_runtime.stats() if device_runtime else None
    _json(args.output, report)
    print(json.dumps({"output": str(args.output)}), flush=True)
    return 0


def profile_command(args) -> int:
    from .evaluation import profile
    loaded = _read(args.checkpoint)
    config = RunConfig(**loaded["runner"]["config"])
    template = make_env(config.seed, calendar_rounds=config.calendar_rounds)
    learner = _learner(config, template)
    learner.restore(loaded["learner"], env_template=template, copy_replay=False)
    loaded = None
    gc.collect()
    versions = learner.model_versions()
    version = hashlib.sha256(json.dumps(versions, sort_keys=True).encode()).hexdigest()
    evaluator = NeuralEvaluator(learner.models, version=version, runtime_policy=learner._device_runtime)
    envs = learner.parallel_envs or [template]
    report = profile(envs, evaluator, repeats=args.repeats)
    report.update(task=task_manifest(template), model_versions=versions,
                  software={"torch": torch.__version__, "device": config.neural_device, "threads": config.threads})
    _json(args.output, report)
    print(json.dumps({"output": str(args.output), "actual_state_unchanged": report["actual_state_unchanged"]}), flush=True)
    return 0


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    training = commands.add_parser("train", help="Bounded foreground vector-MCTS self-play")
    training.add_argument("--run-dir", type=Path)
    training.add_argument("--resume", type=Path, help="Only a trusted local checkpoint produced by this runner")
    training.add_argument("--record-replay", action="store_true",
                          help="Write real choices, search preferences and observed events to replay.jsonl (fresh runs only)")
    training.add_argument("--stop-after-waves", type=int, help="Safe bounded interruption for resume verification")
    training.add_argument("--no-new-batch-after", type=float,
                          help="Epoch seconds: finish the running batch, then end as completed")
    training.add_argument("--initial-models", type=Path,
                          help="Model export whose weights start a fresh run; nothing else of that run carries over")
    training.add_argument("--opponent-pool", action="append", type=Path, default=None,
                          help="Seed frozen model export file or directory for historical opponent self-play "
                               "(may be repeated; matters only to a fresh run, as --initial-models does)")
    training.add_argument("--extend-episode-budget", type=int,
                          help="Explicitly increase the resumable complete-episode transition guard")
    for field in fields(RunConfig):
        if field.name == "neural_device":
            training.add_argument("--neural-device", default=None,
                                  help="cpu (default), mps (Apple GPU) or cuda[:index]; rules/search remain CPU")
            continue
        if field.name == "complete_episodes":
            training.add_argument("--complete-episodes", action=argparse.BooleanOptionalAction, default=None,
                                  help="Freeze each batch until all games finish; a guard saves without updating")
            continue
        if field.name == "networks":
            training.add_argument("--networks", choices=("one", "three"), default=None,
                                  help="One network for all three alliances (one, the default) or a "
                                       "network for each alliance (three)")
            continue
        if field.name == "compiled_forward":
            training.add_argument("--compiled-forward", action=argparse.BooleanOptionalAction, default=None,
                                  help="Compile the inference server's zone and position layers for fixed "
                                       "numbers of states (one network)")
            continue
        if field.name == "continuous":
            training.add_argument("--continuous", action=argparse.BooleanOptionalAction, default=None,
                                  help="Self-play that never stops: network updates run beside the games, "
                                       "one after every --parallel-envs finished games")
            continue
        kind = float if field.name in {"value_scale", "learning_rate", "checkpoint_interval_seconds",
                                       "sample_fraction", "opponent_fraction",
                                       "opponent_two_seat_fraction"} else int
        training.add_argument("--" + field.name.replace("_", "-"), type=kind, default=None)
    training.add_argument("--full-campaign", action="store_true", help="Use the original July1936–July1941 target")
    evaluation = commands.add_parser("evaluate", help="Held-out fixed-opponent games without training noise")
    evaluation.add_argument("--checkpoint", type=Path, required=True)
    evaluation.add_argument("--neural-device", default=None,
                            help="Explicit evaluation device; never changes a saved learning checkpoint")
    evaluation.add_argument("--output", type=Path, required=True)
    evaluation.add_argument("--target", choices=["all", *PLAYERS], default="all")
    evaluation.add_argument("--seeds", default=",".join(map(str, HELDOUT_SEEDS)),
                            help="Comma-separated game seeds; the 24 held-out seeds by default")
    evaluation.add_argument("--baseline-style", choices=["balanced", "cautious"], default="balanced")
    evaluation.add_argument("--target-script", choices=["balanced", "cautious"])
    evaluation.add_argument("--simulations", type=int, default=2)
    evaluation.add_argument("--max-depth", type=int, default=4)
    evaluation.add_argument("--max-transitions", type=int, default=40)
    profiling = commands.add_parser("profile", help="Bounded real-state operations and batched inference")
    profiling.add_argument("--checkpoint", type=Path, required=True)
    profiling.add_argument("--output", type=Path, required=True)
    profiling.add_argument("--repeats", type=int, default=3)
    args = parser.parse_args(argv)
    if torch.get_num_interop_threads() != 1:
        torch.set_num_interop_threads(1)
    if getattr(args, "stop_after_waves", None) is not None and args.stop_after_waves < 1:
        parser.error("--stop-after-waves must be positive")
    return {"train": train, "evaluate": evaluate_command, "profile": profile_command}[args.command](args)


if __name__ == "__main__":
    raise SystemExit(main())
