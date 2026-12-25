"""Positions in Combat Movement for tests of attacks on land zones, made from the start of a game."""
from __future__ import annotations

import json
from typing import Any

from studies.campaign.curriculum import make_env

TURN_ORDER = ("ccp", "mongolia", "japan", "kmt")


def combat_movement(nation: str, zones: dict[str, list[str]], units: list[tuple[str, str, str]], *,
                    wars: tuple[tuple[str, str], ...] = (), seed: int = 1951, rounds: int = 11) -> Any:
    """The Combat Movement of a nation's first turn: `zones` names zones that change hands, by nation,
    and `units` every land unit on the map, as nation, type and zone; the setup's infantry gives the rest."""
    env = make_env(seed, calendar_rounds=rounds)
    value = json.loads(env.raw.serialize())
    state = value["state"]
    turn = TURN_ORDER.index(nation)
    state["clock"].update(nation_index=turn, player_turn_serial=str(turn), phase="combat_movement")
    state["completed_turns"] = {name: int(TURN_ORDER.index(name) < turn) for name in state["completed_turns"]}
    for owner, held in zones.items():
        for zone in held:
            state["territories"][zone]["possessor"] = owner
    model = next(unit for unit in state["units"].values() if unit["type"] == "infantry" and unit["owner"] == "japan")
    moves = {"cavalry": 2}
    state["units"] = {}
    for number, (owner, kind, zone) in enumerate(units, 1):
        name = f"{owner}_{kind}_{number}"
        state["units"][name] = {**model, "id": name, "owner": owner, "type": kind, "zone": zone, "turn_origin": zone,
                                "movement_allowance": moves.get(kind, 1), "movement_remaining": moves.get(kind, 1)}
    for first, second in wars:
        for one, other in ((first, second), (second, first)):
            state["nations"][one]["at_war_with"] = sorted({*state["nations"][one]["at_war_with"], other})
    state["turn_start"]["possessions"] = {zone: record["possessor"] for zone, record in state["territories"].items()}
    state["turn_start"]["units"] = {name: [unit["owner"], unit["zone"]] for name, unit in state["units"].items()}
    env.raw.restore(json.dumps(value))
    return env


def interrupted_attack(**settings: Any) -> Any:
    """The KMT may attack Kwangtung. The first of its units there brings the warlord of Kwangtung over to
    the CCP at once; the CCP then holds 13 IPP of land and chooses its capital before anything else goes on
    (`recordLandAttack` and `refreshPoliticalState` in src/politics.cpp)."""
    return combat_movement("kmt", {
        "ccp": ["land_china_shensi", "land_china_shantung", "land_china_beiping", "land_china_hopeh",
                "land_china_hunan", "land_china_nanking"],
        "kmt": ["land_china_kweichow", "land_china_szechwan"],
    }, [*[("kmt", "infantry", "land_china_kweichow")] * 3, ("kmt", "cavalry", "land_china_kweichow"),
        ("warlord_kwangtung_hainan", "infantry", "land_kwangtung")], wars=(("ccp", "kmt"),), **settings)
