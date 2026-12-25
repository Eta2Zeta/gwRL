#!/usr/bin/env python3
"""Check that the orders to a zone give every attack that orders for single units give.

In the interface for agents an attack on a land zone is an order to the zone,
then how many of each group of identical units go (src/zone_orders.cpp); in the
interface for people each unit has an order of its own. From positions in the
Combat Movement of random games, this gives a random series of attack orders
to single units, then the same units by orders to their zones, the zones in the
order of their first unit, and compares the two attacks: the units, what each
is committed to, and the battles. A difference, an attack the orders to a zone
cannot give, or a group that is not asked about, stops it.

    ./.venv/bin/python tools/check_zone_orders.py --first-seed 1 --games 8 --walks 6

It prints how many attacks it compared and how many were of each kind.
"""
from __future__ import annotations

import argparse
import collections
import json
import random
import sys
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from studies.campaign.curriculum import make_env  # noqa: E402

# The orders for one unit that an order to a zone takes the place of.
SINGLE = ("movement_route", "air_ground_attack", "air_support")
# What the unit in an order is, for the comparison of two games in which other units of its kind may have gone.
ALIKE = ("type", "owner", "zone", "movement_remaining", "movement_allowance", "turn_origin", "route", "damage",
         "commitments", "turn_flags", "game_flags", "carried_by", "cargo")


def in_both_interfaces(saved: str) -> tuple[Any, Any]:
    """A saved position in the interface for people and in the one for agents, with no order open."""
    games = []
    for training in (False, True):
        raw = make_env(1, calendar_rounds=11, training_actions=training).raw
        own, value = json.loads(raw.serialize()), json.loads(saved)
        value["rules_id"] = own["rules_id"]
        value["state"]["definition_fingerprint"] = own["state"]["definition_fingerprint"]
        value["state"].pop("action_interface", None)
        if training:
            value["state"]["action_interface"] = own["state"]["action_interface"]
        raw.restore(json.dumps(value))
        games.append(raw)
    return games[0], games[1]


def attack(raw: Any) -> str:
    """The attacks as they stand, whichever of the units alike take part."""
    state = json.loads(raw.serialize())["state"]
    units = state["units"]

    def plain(mark: str) -> str:
        name, colon, argument = mark.partition(":")
        return name + colon + (units[argument]["type"] if argument in units else argument)

    def unit(name: str) -> list[Any]:
        record = units[name]
        return [record["type"], record["owner"], record["zone"], record["route"], record["movement_remaining"],
                sorted(map(plain, record["commitments"])),
                sorted([plain(flag), value] for flag, value in record["turn_flags"].items()),
                units[record["carried_by"]]["type"] if record["carried_by"] else None]

    battles = [[battle["zone"], battle["attacker"], battle["stage"], sorted(battle["flags"]),
                sorted(map(unit, battle["attackers"]), key=json.dumps), len(battle["defenders"])]
               for battle in state["battles"].values()]
    wars = {name: record["at_war_with"] for name, record in state["nations"].items()}
    return json.dumps([sorted(map(unit, units), key=json.dumps), sorted(battles, key=json.dumps), wars], sort_keys=True)


def group_of(raw: Any, action: Any) -> tuple[Any, ...]:
    """What the units that an order could name in the place of its unit have in common."""
    state = json.loads(raw.serialize())["state"]
    parameters = action.parameters

    def alike(name: str) -> str:
        return json.dumps([state["units"][name][field] for field in ALIKE], sort_keys=True)

    battle, towed = parameters.get("battle"), parameters.get("towed")
    attrition = battle is not None and "attrition" in state["battles"][battle]["flags"]
    # An aircraft attacks alone or supports, by whether a battle stands there already: one group either way.
    ground = parameters.get("order_kind", action.kind) == "movement_route"
    return (ground, alike(parameters["unit"]), tuple(parameters["path"]), parameters.get("mode"),
            alike(towed) if towed else None, battle if attrition else None)


def compare(people: Any, agents: Any, rng: random.Random, found: collections.Counter[str]) -> None:
    """One random attack, ordered both ways."""
    wanted: dict[tuple[str, str], collections.Counter[tuple[Any, ...]]] = {}
    for _ in range(rng.choice((1, 2, 3, 5, 8, 13, 40))):
        menu = [action for action in people.legal_actions() if action.kind in SINGLE]
        if wanted and rng.random() < 0.6:  # Often a further unit for a zone already attacked.
            menu = [action for action in menu if action.parameters["path"][-1] in {zone for _, zone in wanted}] or menu
        if not menu:
            break
        order = rng.choice(menu)
        after = people.clone()
        after.apply_action(order)
        if after.decision_kind() != "combat_movement":
            break  # A roll of the dice or another's decision comes first; both interfaces wait for it.
        nation = json.loads(people.serialize())["state"]["units"][order.parameters["unit"]]["owner"]
        target = nation, order.parameters["path"][-1]
        wanted.setdefault(target, collections.Counter())[group_of(people, order)] += 1
        found[f"{order.kind}{' over a crossing' if order.parameters.get('mode') == 'narrow_crossing' else ''}"] += 1
        people = after
    if not wanted:
        return
    given = 0
    while any(sum(groups.values()) for groups in wanted.values()):
        orders = {(action.nation, action.parameters["zone"]): action for action in agents.legal_actions()
                  if action.kind == "attack_zone"}
        target = next((target for target, groups in wanted.items() if sum(groups.values()) and target in orders), None)
        given += 1
        if target is None or given > 3 * len(wanted) + 3:
            raise AssertionError(f"Orders to a zone cannot give the attack on {wanted}")
        agents.apply_action(orders[target])
        while (menu := agents.legal_actions()) and menu[0].kind == "attack_send":
            group = group_of(agents, menu[0])
            count = min(wanted[target][group], menu[-1].parameters["available"])
            sent = next((action for action in menu if action.parameters["count"] == count), None)
            if sent is None:
                raise AssertionError(f"{count} of {menu[-1].parameters} cannot be sent")
            wanted[target][group] -= count
            agents.apply_action(sent)
    if attack(people) != attack(agents):
        raise AssertionError(f"The attack on {sorted(wanted)} differs between the two ways to order it")
    found["attacks"] += 1
    found["attacks on several zones"] += len(wanted) > 1
    found["attacks by two nations"] += len({nation for nation, _ in wanted}) > 1


def check(seed: int, walks: int, found: collections.Counter[str], *, share: float = 0.04, rounds: int = 11) -> None:
    """The comparison at a share of the Combat Movement decisions of one random game."""
    env, rng = make_env(seed, calendar_rounds=rounds), random.Random(seed)
    while not env.is_terminal():
        if env.decision_kind() == "chance":
            env.resolve_chance()
            continue
        actions = env.legal_actions()
        if env.decision_kind() == "combat_movement" and rng.random() < share \
                and any(":attack_zone:" in action.id for action in actions):
            people, agents = in_both_interfaces(env.raw.serialize())
            found["positions"] += 1
            for walk in range(walks):
                compare(people.clone(), agents.clone(), random.Random(f"{seed}:{found['positions']}:{walk}"), found)
        going_on = [action for action in actions if not action.id.endswith(":play:end_phase")] or actions
        env.apply_action(rng.choice(going_on if rng.random() < 0.97 else actions))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--first-seed", type=int, default=1)
    parser.add_argument("--games", type=int, default=8)
    parser.add_argument("--walks", type=int, default=6, help="random attacks compared at each position")
    arguments = parser.parse_args()
    found: collections.Counter[str] = collections.Counter()
    for seed in range(arguments.first_seed, arguments.first_seed + arguments.games):
        check(seed, arguments.walks, found)
        print(f"game {seed}: {dict(found)}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
