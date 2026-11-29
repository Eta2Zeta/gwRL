"""Historical opponent pool for mixed-opponent self-play training.

Maintains an archive of frozen model exports on disk (initial seed checkpoints
plus new periodic exports produced during the run) and rotates a small fixed
number of active opponent slots on the inference server. Each in-flight game
pins its assigned opponent slot(s) until the game finishes or fails, so a
slot's weights never change underneath a running search tree.
"""
from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
import random
from typing import Any, Mapping, Sequence

from studies.shared.multiplayer_mcts import PLAYERS
from .model_export import load_opponent_export


@dataclass
class _SlotState:
    slot: int
    path: str | None = None
    label: str | None = None
    version: str | None = None
    in_use: int = 0
    assigned: int = 0
    retiring: bool = False


def expand_pool_paths(entries: Sequence[str | Path]) -> list[str]:
    """Resolve file or directory paths into a sorted, deduplicated list of .pt exports."""
    found: list[str] = []
    seen: set[str] = set()
    for raw in entries:
        path = Path(raw).resolve()
        if path.is_dir():
            candidates = sorted(path.glob("*.pt"))
            if not candidates:
                raise ValueError(f"Opponent pool directory contains no .pt exports: {path}")
        elif path.is_file():
            candidates = [path]
        else:
            raise ValueError(f"Opponent pool path does not exist: {path}")
        for item in candidates:
            key = str(item)
            if key not in seen:
                seen.add(key)
                found.append(key)
    return found


def export_label(path: str | Path) -> str:
    """Short human-readable identifier for an opponent checkpoint path."""
    p = Path(path)
    parent = p.parent.name
    if parent == "models" and p.parent.parent.name == "run":
        return f"{p.parent.parent.parent.name}/{p.name}"
    if parent:
        return f"{parent}/{p.name}"
    return p.name


class OpponentPool:
    """Schedules mixed-opponent seat assignments and rotates active GPU slots."""

    def __init__(self, archive_paths: Sequence[str | Path], *, model_config: Mapping[str, Any], networks: str,
                 layout_version: str, opponent_fraction: float, two_seat_fraction: float = 0.5,
                 active_slots: int = 2, games_per_slot: int = 8) -> None:
        if not 0.0 <= opponent_fraction <= 1.0:
            raise ValueError("opponent_fraction must be between 0 and 1")
        if not 0.0 <= two_seat_fraction <= 1.0:
            raise ValueError("opponent_two_seat_fraction must be between 0 and 1")
        if type(active_slots) is not int or active_slots <= 0 or active_slots > 255:
            raise ValueError("opponent_slots must be between 1 and 255")
        if type(games_per_slot) is not int or games_per_slot <= 0:
            raise ValueError("opponent_games_per_slot must be a positive integer")
        self.model_config = dict(model_config)
        self.networks = networks
        self.layout_version = layout_version
        self.opponent_fraction = float(opponent_fraction)
        self.two_seat_fraction = float(two_seat_fraction)
        self.active_slots = active_slots
        self.games_per_slot = games_per_slot
        self.archive: list[str] = []
        self._archive_set: set[str] = set()
        self._archive_versions: set[str] = set()
        self.slots: dict[int, _SlotState] = {slot: _SlotState(slot=slot) for slot in range(1, active_slots + 1)}
        for entry in expand_pool_paths(archive_paths):
            self.add_export(entry, validate=True)

    def add_export(self, path: str | Path, *, validate: bool = True) -> bool:
        """Register a frozen model export in the archive; deduplicates by path and weights."""
        resolved = str(Path(path).resolve())
        if resolved in self._archive_set:
            return False
        version = None
        if validate:
            loaded = load_opponent_export(resolved, model_config=self.model_config, networks=self.networks,
                                          layout_version=self.layout_version)
            version = loaded["version"]
            if version in self._archive_versions:
                return False
        self._archive_set.add(resolved)
        if version is not None:
            self._archive_versions.add(version)
        self.archive.append(resolved)
        return True

    def _pick_archive_path(self, rng: random.Random, *, exclude: set[str]) -> str:
        preferred = [path for path in self.archive if path not in exclude]
        choices = preferred if preferred else self.archive
        return rng.choice(choices)

    def initial_slot_payloads(self, rng: random.Random) -> dict[int, tuple[dict[str, Any], str]]:
        """Populate active slots before self-play begins and return {slot: (weights, version)}."""
        payloads: dict[int, tuple[dict[str, Any], str]] = {}
        if not self.archive:
            return payloads
        used: set[str] = set()
        for slot_id in sorted(self.slots):
            chosen = self._pick_archive_path(rng, exclude=used)
            used.add(chosen)
            loaded = load_opponent_export(chosen, model_config=self.model_config, networks=self.networks,
                                          layout_version=self.layout_version)
            state = self.slots[slot_id]
            state.path = chosen
            state.label = export_label(chosen)
            state.version = loaded["version"]
            state.in_use = 0
            state.assigned = 0
            state.retiring = False
            payloads[slot_id] = (loaded["weights"], loaded["version"])
        return payloads

    def assign_game(self, rng: random.Random) -> dict[str, dict[str, Any]]:
        """Choose live vs frozen opponent seats for one new game."""
        live = {player: {"slot": 0, "kind": "live", "label": "live"} for player in PLAYERS}
        if self.opponent_fraction <= 0.0:
            return live
        ready = [state for state in self.slots.values() if state.path is not None and not state.retiring]
        if not ready:
            # If every slot is briefly retiring while waiting for in-flight games to drain,
            # fall back to pure self-play rather than stalling game collection.
            return live
        if rng.random() >= self.opponent_fraction:
            return live
        opponent_count = 2 if rng.random() < self.two_seat_fraction else 1
        opponent_players = rng.sample(list(PLAYERS), opponent_count)
        seats = dict(live)
        used_slots: set[int] = set()
        for player in opponent_players:
            chosen = rng.choice(ready)
            seats[player] = {
                "slot": chosen.slot,
                "kind": "opponent",
                "label": chosen.label,
                "path": chosen.path,
                "version": chosen.version,
            }
            used_slots.add(chosen.slot)
        for slot_id in used_slots:
            state = self.slots[slot_id]
            state.in_use += 1
            state.assigned += 1
            if state.assigned >= self.games_per_slot and len(self.archive) > 1:
                state.retiring = True
        return seats

    def release_game(self, seats: Mapping[str, Any] | None) -> None:
        """Release slot references held by a finished, failed, or lost game."""
        if not seats:
            return
        used_slots: set[int] = set()
        for info in seats.values():
            slot_id = info["slot"] if isinstance(info, Mapping) else int(info)
            if slot_id > 0:
                used_slots.add(slot_id)
        for slot_id in used_slots:
            state = self.slots.get(slot_id)
            if state is not None and state.in_use > 0:
                state.in_use -= 1

    def rotate_idle(self, server: Any, rng: random.Random) -> list[dict[str, Any]]:
        """Load new archive checkpoints into any unloaded or drained retiring slots."""
        if not self.archive:
            return []
        rotated: list[dict[str, Any]] = []
        for slot_id in sorted(self.slots):
            state = self.slots[slot_id]
            needs_load = state.path is None or (state.retiring and state.in_use == 0)
            if not needs_load:
                continue
            other_paths = {s.path for sid, s in self.slots.items() if sid != slot_id and s.path is not None}
            exclude = set(other_paths)
            if state.path is not None:
                exclude.add(state.path)
            chosen = self._pick_archive_path(rng, exclude=exclude)
            if chosen == state.path:
                # Only one archive entry (or all others identical): keep loaded weights in place.
                state.assigned = 0
                state.retiring = False
                continue
            loaded = load_opponent_export(chosen, model_config=self.model_config, networks=self.networks,
                                          layout_version=self.layout_version)
            server.set_opponent(slot_id, loaded["weights"], loaded["version"])
            state.path = chosen
            state.label = export_label(chosen)
            state.version = loaded["version"]
            state.assigned = 0
            state.retiring = False
            rotated.append({"slot": slot_id, "path": chosen, "label": state.label, "version": state.version})
        return rotated

    def status(self) -> dict[str, Any]:
        return {
            "archive_size": len(self.archive),
            "slots": {str(sid): {"label": s.label, "in_use": s.in_use, "assigned": s.assigned, "retiring": s.retiring}
                      for sid, s in sorted(self.slots.items())},
        }
