"""A legal action in words and in map terms, for a person.

The engine names an action by its kind and its parameters, such as a unit's
identifier and the zones of its path. `ActionText.describe` turns one action,
as `ScheduledAction.features()` gives it, into what a person needs to choose
it: a sentence, the group it is listed under, the unit or item that acts (its
*subject*), the zone it starts from and the zone it aims at. The play server
(studies/campaign/play.py) sends every legal action of a person's decision in
this form, and the event journal of a replay uses the sentence
(`action_label` in studies/campaign/replay.py).

Nothing here decides what is legal: every description is built from an action
the engine listed, and an action of a kind this module does not know gets a
generic description from its kind and parameters.
"""
from __future__ import annotations

from collections import Counter
from typing import Any, Mapping

# The headings a person's legal actions are listed under, in display order.
GROUPS: tuple[tuple[str, str], ...] = (
    ("politics", "War and peace"),
    ("battle", "Battles"),
    ("casualty", "Casualties"),
    ("retreat", "Fight on or retreat"),
    ("fleet", "Fleet order"),
    ("research", "Research"),
    ("construction", "Pay for construction"),
    ("buy_land", "Buy land units"),
    ("buy_air", "Buy aircraft"),
    ("buy_sea", "Buy ships"),
    ("buy_facility", "Buy facilities"),
    ("buy_upgrade", "Buy upgrades"),
    ("repair", "Repairs"),
    ("rail", "Railroads"),
    ("lease", "Lend-lease"),
    ("place", "Place units and facilities"),
    ("recruit", "Recruitment and influence"),
    ("land", "Land units"),
    ("air", "Aircraft"),
    ("sea", "Ships"),
    ("cargo", "Units aboard transports"),
    ("other", "Other"),
    ("end", "End the phase"),
)
GROUP_ORDER = {key: index for index, (key, _title) in enumerate(GROUPS)}

# Kinds of action that a person may want played for every unit of a stack, one
# after another: each leaves the same decision open for the next unit.
REPEATABLE = frozenset({
    "movement_route", "naval_load", "naval_unload", "air_load", "air_unload", "air_fly", "air_land_noncombat",
    "air_end_patrol", "air_ground_attack", "air_support", "air_start_patrol", "naval_enter_port",
    "naval_force_add", "naval_screen_add", "naval_select_bombardment", "economy_place", "economy_advance",
})

# What an action does to the person's side, which the play page shows as a colour on its row and on
# the zone it aims at (web/campaign_viewer/play.css): "go", a unit or a piece ends up in a zone and
# stays there (a move, boarding, going ashore, a landing, a placement, a retreat); "attack", it starts
# or joins a battle, or a war; "air", an aircraft stays in the air; "loss", a unit is lost; "chance",
# a die decides; "money", it costs IPP; "plain", anything else, such as a fleet order or a choice of
# who takes part.
TONES = ("go", "attack", "air", "loss", "chance", "money", "plain")
ATTACK_KINDS = frozenset({
    "air_ground_attack", "air_support", "air_assault", "air_escort", "air_screen_continue", "air_blitz",
    "air_rocket_attack", "air_artillery_city_bomb", "air_bomb", "air_begin_bombing", "air_resume_bombing",
    "naval_port_attack", "naval_air_attack", "naval_patrol_attack", "naval_engage_force", "naval_reaction_engage",
    "land_begin_battle", "naval_begin_battle", "naval_begin_assault", "land_progress_battle",
    "naval_progress_battle", "land_continue_fighting", "naval_continue_fighting", "land_declare_attrition",
    "land_select_surprise_zone", "naval_select_surprise_zone", "naval_declare_assault",
    "naval_finish_shore_selection", "air_scramble", "naval_scramble", "air_intercept", "air_defend",
    "naval_sub_protected", "naval_sub_unprotected", "naval_patrol_engage", "naval_select_bombardment",
    "politics_declare_war", "politics_priority_declare", "naval_entry_declare", "naval_entry_defender_declare",
    "truce_break",
})
GO_KINDS = frozenset({
    "movement_route", "naval_route", "naval_load", "naval_unload", "air_load", "air_unload", "air_allied_load",
    "air_allied_unload", "naval_enter_port", "air_land", "air_land_noncombat", "naval_carrier_land",
    "air_end_patrol", "land_retreat_unit", "naval_retreat_unit", "land_retreat_begin", "naval_retreat_begin",
    "politics_relocate_neutral", "economy_place", "economy_lease_place", "recruitment_place_infantry",
    "recruitment_place_militia", "movement_factory_rail", "naval_evacuate_port", "naval_strategic_pickup",
    "politics_choose_capital",
})
AIR_KINDS = frozenset({"air_fly", "air_start_patrol"})
LOSS_KINDS = frozenset({
    "air_failed_landing", "land_take_casualty", "naval_take_casualty", "naval_shore_casualty",
    "air_choose_casualty", "air_choose_technology_loss", "land_casualty_accept", "naval_casualty_accept",
    "naval_shore_accept",
})
CHANCE_KINDS = frozenset({
    "economy_research", "influence_roll", "recruitment_roll", "naval_discover_raider", "land_casualty_dispute",
    "naval_casualty_dispute", "naval_shore_dispute", "naval_roll_capture",
})
MONEY_KINDS = frozenset({
    "economy_purchase", "economy_advance", "economy_repair", "economy_lease_declare", "economy_lease_deliver",
    "economy_lease_repair", "economy_lease_upgrade",
})


def tone(described: Mapping[str, Any]) -> str:
    """What the action does, one of TONES, from its kind and from whether it attacks."""
    kind = described.get("kind")
    if described.get("attacks") or described.get("war") or kind in ATTACK_KINDS:
        return "attack"
    for kinds, name in ((AIR_KINDS, "air"), (LOSS_KINDS, "loss"), (CHANCE_KINDS, "chance"), (MONEY_KINDS, "money")):
        if kind in kinds:
            return name
    return "go" if kind in GO_KINDS and described.get("to") else "plain"


PHASES = {"production": "Production", "combat_movement": "Combat Movement", "combat": "Combat",
          "non_combat_movement": "Noncombat Movement", "place_units": "Place Units"}

# What ending each phase gives up, for the confirmation a person sees.
END_PHASE_NOTES = {
    "production": "Nothing more can be bought, paid for, repaired or researched this turn.",
    "combat_movement": "No more units can be moved into attacks, and no more air missions, sea attacks or landings "
                       "declared, this turn.",
    "combat": "Every battle of this turn is over.",
    "non_combat_movement": "No more units can be moved this turn.",
    "place_units": "The turn ends: income is collected and the next nation's turn begins.",
}

# What a person is asked at each kind of decision.
PROMPTS = {
    "production": "Research first, if you can, then buy units and facilities, pay the next stage of what is being "
                  "built, and repair. End the phase when you are done.",
    "combat_movement": "Move the units that will attack: land units into enemy land, aircraft onto their missions, "
                       "ships toward sea battles and landings. To attack a land zone, choose the zone and how many "
                       "units of each stack go, or a stack and its zone. Everything else moves later, in Noncombat "
                       "Movement.",
    "combat": "Fight the battles you declared, in the order you choose. The dice are rolled for you.",
    "non_combat_movement": "Move everything that did not attack, land aircraft that are still in the air, unload "
                           "transports and bring ships into port.",
    "place_units": "Put finished units and facilities on the map, and make this turn's recruitment and influence "
                   "rolls. Ending this phase ends the turn and collects income.",
    "declaration_offer": "You may declare war now. Passing costs nothing: the offer comes back whenever the "
                         "state of the game changes.",
    "politics_declaration_priority": "Another alliance is declaring war during your turn. You may make a "
                                     "declaration of your own first.",
    "politics_evolution": "Your nation has become a major power. Choose its capital, with or without the free "
                          "factory.",
    "politics_chinese_liberation": "You captured land of the Chinese Home Country. Keep it, or give it to a "
                                   "Chinese nation.",
    "politics_neutral_relocation": "Your units stand in land that was just captured. Move them to friendly land.",
    "truce_offer_decision": "A foreign power has invaded China. Offer the KMT the Chinese Truce, or not.",
    "truce_response_decision": "The CCP offers the Chinese Truce. Accept or refuse it.",
    "land_casualty": "A hit must be taken. Choose the unit that is removed.",
    "land_casualty_consent": "You defend this zone together with another nation. Accept the proposed casualties, "
                             "or dispute them and let the dice decide.",
    "land_retreat_or_continue": "Both sides still have units. Fight another combat round, or retreat.",
    "land_retreat_destination": "Choose where each retreating unit goes.",
    "land_artillery_pairing": "Pair your artillery with a unit it supports in this combat round.",
    "land_blitz_pairing": "Your armour won quickly and may move on. Pair companions with it, or finish.",
    "air_ground_or_defend": "A battle begins where you have aircraft. Each takes part, or stays on the ground.",
    "air_scramble": "A battle begins near your airbase. Scramble the aircraft into it, or keep it on the ground.",
    "air_interception": "Bombers are coming. Intercept them with your fighters, or not.",
    "air_interception_choices": "Bombers are coming. Intercept them with your fighters, or not.",
    "air_landing": "The battle is over. Choose where the aircraft lands.",
    "air_casualty": "A hit must be taken in the air battle. Choose the aircraft that is lost.",
    "air_rail_border": "Choose which railroad out of the zone the bombs damage.",
    "naval_force_selection": "You are giving a fleet its order. Add more ships from the same sea zone, one at a "
                             "time, then choose where the fleet sails. An order cannot be cancelled; Take back "
                             "undoes your last choice.",
    "naval_movement_reaction": "Enemy ships are passing. Fight them for one combat round, or let them pass.",
    "naval_screening_force": "Enemy units block the route. Choose the ships that stay behind to fight them as "
                             "a screening force, then confirm.",
    "naval_screening_continuation": "The screening force won. Sail on along the route, or stop here.",
    "naval_entry_intent": "Your fleet meets ships of a nation you are not at war with. Declare war, or enter "
                          "in peace.",
    "naval_entry_response": "Ships of a nation you are not at war with enter your sea zone. Declare war, or "
                            "let them pass.",
    "naval_scramble": "A sea battle begins next to your base. Scramble the aircraft into it, or not.",
    "naval_submarine_participation": "A sea battle begins where you have a submarine. It takes part, or stays "
                                     "out.",
    "naval_patrol_participation": "A sea battle begins where your aircraft is on patrol. It takes part, or "
                                  "stays out.",
    "naval_destroyer_pairing": "Pair a destroyer with your patrol aircraft, or not.",
    "naval_casualty": "A hit must be taken in the sea battle. Choose the unit that takes it.",
    "naval_casualty_consent": "You defend this sea zone together with another nation. Accept the proposed "
                              "casualties, or dispute them.",
    "naval_retreat_or_continue": "Both sides still have ships. Fight another combat round, or retreat.",
    "naval_retreat_destination": "Choose where each retreating ship goes.",
    "naval_shore_selection": "Choose the warships that bombard the shore before the landing, then finish.",
    "naval_shore_casualty": "Shore fire hit your side. Choose the unit that takes the hit.",
    "naval_shore_consent": "Accept the proposed shore casualties, or dispute them.",
    "naval_strategic_pickup": "Your transports may pick up more units on their way. Pick one up, or sail on.",
    "naval_carrier_landing": "A carrier was sunk. Choose where its aircraft lands.",
    "naval_port_evacuation": "The port was damaged and its ships must put to sea.",
    "naval_raider_discovery": "A raider is in the sea zone. Try to find it, or ignore it.",
    "naval_raider_slip_choice": "Your raider was not found. Slip away, or stay.",
    "economy_rail_permission": "Another nation asks leave to build a railroad across the border into your land.",
    "recruitment_choice": "The recruitment roll succeeded. Choose what the nation gets.",
}


def words(identifier: Any) -> str:
    """An identifier as words: "tactical_bomber" becomes "Tactical Bomber"."""
    return str(identifier).replace("_", " ").strip().title()


def a(name: str) -> str:
    """A name with its article: "a Fighter", "an Infantry"."""
    return f"{'an' if name[:1].upper() in 'AEIOU' else 'a'} {name}"


def listed(items: list[str]) -> str:
    """Items in a sentence: "a", "a and b", "a, b and c"."""
    if len(items) <= 1:
        return "".join(items)
    return ", ".join(items[:-1]) + " and " + items[-1]


def counted(count: int, name: str) -> str:
    """A number of units: "3 Infantry", "2 Marines", "a Tactical Bomber"."""
    if count == 1:
        return a(name)
    same = name.split()[-1] in {"Infantry", "Artillery", "Cavalry", "Militia", "Aircraft"}
    return f"{count} {name if same else name + 's'}"


# Why a unit of the side that was hit cannot take the hit now, by the limit that leaves it out
# (`eligibleHits` and `chooseHit` in src/land_combat.cpp; docs/engine/land_combat.md, section 2).
CASUALTY_LIMITS = {
    "chosen": "{units} {is} already chosen for an earlier hit of this roll.",
    "rocket": "{units} cannot be chosen: rockets are never taken as casualties (rulebook 13.1.7, page 92).",
    "bomber": "{units} cannot take this hit: of the defenders, only Fighters and Anti-aircraft Artillery fire at "
              "attacking Strategic Bombers (rulebook 10.2, Carpet Bombing, page 61).",
    "fortification": "{units} cannot take this hit: it comes from a fortification, or from the +2 a fortification "
                     "gives an infantry defender, and reaches only the attackers that crossed the fortified border "
                     "(rulebook 13.2.6, page 97).",
    "aimed": "{units} cannot take this hit: the city's anti-aircraft fire was aimed at one transport plane carrying "
             "paratroopers (rulebook 10.6.1, page 66).",
    "double": "{units} cannot take this hit: it is the second casualty of a hit on a unit landing from the sea, "
              "which counts twice in the first combat round unless the unit is a Marine (or infantry-class, once "
              "Amphibious Doctrine is developed), and only another unit that counts twice can take it "
              "(rulebook 10.8.3, page 70).",
    "landing_first": "{units} cannot take this hit while {landed} {landed_is} still fighting: in an amphibious "
                     "assault, the land units landing from the sea are taken as casualties before the other land "
                     "units, those attacking overland or dropped from the air, in every combat round "
                     "(rulebook 10.8.3, page 70).",
    "aboard": "{units} cannot be chosen apart from the transport plane carrying {them} during this fire "
              "(rulebook 10.6.1, page 66).",
    "air_only": "{units} cannot take this hit: Anti-aircraft Artillery hits only aircraft (rulebook 10.2, page 61).",
    "air_priority": "{units} cannot take this hit: in the first combat round a Fighter's hit goes to an aircraft "
                    "while any is in the battle (rulebook 10.2, Air Superiority, page 61).",
    "land_only": "{units} cannot take this hit: carpet bombing and attrition attacks hit only land units "
                 "(rulebook 10.2, page 61, and 10.5.3, page 65).",
    "transport_last": "{units} cannot take this hit yet: air transports are taken last (rulebook 10.6.1, page 65).",
    "target_selection": "{units} cannot take this hit: your Target Selection hit reaches only {classes} "
                        "(rulebook 10.2, page 62).",
    "other": "{units} cannot take this hit under the casualty rules of this battle.",
}


class ActionText:
    """Descriptions of actions for one scenario; `context` is `CampaignAdapter.context()`."""

    def __init__(self, context: Mapping[str, Any]):
        geography = context.get("geography", {})
        self.nodes = geography.get("nodes", {})
        # Japan's bonus for Chinese land, as the economy rules data records it (Japan's national rule
        # sheet, page 2, Wartime Bonus Income): the zones, and the IPP each brings.
        economy = ((context.get("rules") or {}).get("economy_profile") or {}).get("rules") or []
        bonus = next((rule.get("parameters") or {} for rule in economy if rule.get("id") == "japanese_china_bonus"), {})
        self.china_bonus = (list(bonus.get("zones") or ()), int(bonus.get("ipp_each") or 0))
        self.map_facilities = geography.get("facilities", {})
        self.factions = context.get("factions", {})
        catalog = context.get("catalog", {})
        self.unit_names: dict[str, str] = {}
        self.unit_classes: dict[str, tuple[str, ...]] = {}
        self.unit_values: dict[str, str] = {}
        # The same printed values one by one, for a table: attack, defence, movement, carries, aircraft.
        self.unit_stats: dict[str, dict[str, int]] = {}
        for unit in [*catalog.get("land_air", {}).get("units", []), *catalog.get("naval", {}).get("units", [])]:
            printed = (unit.get("states") or [{}])[0]  # The undamaged unit's printed values.
            self.unit_stats[unit["id"]] = {label: int(printed[key]) for key, label in (
                ("attack", "attack"), ("defense", "defence"), ("movement", "movement"), ("cargo_capacity", "carries"),
                ("carrier_capacity", "aircraft")) if isinstance(printed.get(key), int) and printed.get(key)}
            values = [f"{label} {printed[key]}" for key, label in (("attack", "attack"), ("defense", "defence"),
                                                                    ("movement", "movement")) if printed.get(key)]
            values += [f"{label} {printed[key]}" for key, label in (("cargo_capacity", "carries"),
                                                                    ("carrier_capacity", "aircraft"))
                       if printed.get(key)]
            self.unit_values[unit["id"]] = ", ".join(values)
            name = str(unit.get("name", words(unit["id"])))
            # The catalog prints some types in the plural ("Fighters"); a label names one unit.
            if name.endswith("s") and not str(unit["id"]).endswith("s"):
                name = name[:-1]
            self.unit_names[unit["id"]] = name
            self.unit_classes[unit["id"]] = tuple(unit.get("classes", ()))
        # A ship's shore bombardment value in each damage state, None where it cannot bombard (the
        # naval unit chart, rulebook 13.1.6, pages 89-90).
        self.bombardment: dict[str, list[Any]] = {
            unit["id"]: [printed.get("bombardment") for printed in unit.get("states") or ()]
            for unit in catalog.get("naval", {}).get("units", [])}
        self.facility_names = {facility["id"]: str(facility.get("name", words(facility["id"])))
                               for facility in catalog.get("facilities", {}).get("facilities", [])}
        # The facility types that turn out units, and how many a turn when undamaged:
        # factories, and shipyards for ships.
        self.producers = {facility["id"]: ("factory" if "factory_production" in facility.get("abilities", ())
                                           else "shipyard", int(facility["production_capacity"]))
                          for facility in catalog.get("facilities", {}).get("facilities", [])
                          if facility.get("production_capacity")}
        self.technology_names = {technology["id"]: str(technology.get("name", words(technology["id"])))
                                 for technology in catalog.get("technologies", {}).get("technologies", [])}
        # A technology's number for each of its four stages, from the rulebook's technology chart.
        self.technology_thresholds = {technology["id"]: list(technology.get("thresholds") or ())
                                      for technology in catalog.get("technologies", {}).get("technologies", [])}
        # What a technology gives: the catalog's description of the technology's own rule.
        self.technology_effects = {}
        for technology in catalog.get("technologies", {}).get("technologies", []):
            own = set(technology.get("abilities") or ()) | {technology["id"]}
            self.technology_effects[technology["id"]] = next(
                (str(rule.get("description", "")) for rule in technology.get("rules") or ()
                 if rule.get("id") in own and rule.get("description")), "")
        self.rows = {row["id"]: row for row in catalog.get("build_charts", {}).get("rows", [])}

    # Names -----------------------------------------------------------------

    def zone(self, identifier: Any) -> str:
        node = self.nodes.get(identifier)
        if node is None:
            return words(identifier)
        name = str(node.get("name", identifier))
        return f"sea zone {name}" if self.is_sea(identifier) else name

    def is_sea(self, identifier: Any) -> bool:
        node = self.nodes.get(identifier, {})
        return node.get("type") == "sea" or str(identifier).startswith("sea_")

    def nation(self, identifier: Any) -> str:
        faction = self.factions.get(identifier)
        if faction is not None:
            return str(faction.get("name", identifier))
        return {"axis": "the Axis", "allies": "the Allies", "comintern": "the Comintern"}.get(
            str(identifier), words(identifier))

    def the_nation(self, identifier: Any, *, capital: bool = False) -> str:
        """A nation inside a sentence: "the KMT", "Japan", "the Zhili Clique"."""
        name = self.nation(identifier)
        if name not in {"Japan", "Mongolia", "Dadao", "Tibet", "Mengjiang"} and not name.lower().startswith("the "):
            name = f"the {name}"
        return name[:1].upper() + name[1:] if capital else name

    def unit_type(self, identifier: Any) -> str:
        return self.unit_names.get(identifier) or self.facility_names.get(identifier) or words(identifier)

    def domain(self, unit_type: Any) -> str:
        classes = self.unit_classes.get(unit_type, ())
        if "naval" in classes:
            return "sea"
        if "aircraft" in classes:
            return "air"
        return "land"

    def facility(self, identifier: Any, state: Mapping[str, Any]) -> str:
        """A facility by its type and zone: "the Major Port in Formosa"."""
        record = (state.get("facilities") or {}).get(identifier) or {}
        mapped = self.map_facilities.get(identifier) or {}
        kind = record.get("type") or mapped.get("type")
        zone = record.get("zone") or mapped.get("land_id")
        if kind is None:
            return words(identifier)
        name = self.facility_names.get(kind, words(kind))
        return f"the {name} in {self.zone(zone)}" if zone else f"the {name}"

    def facility_zone(self, identifier: Any, state: Mapping[str, Any]) -> str | None:
        record = (state.get("facilities") or {}).get(identifier) or {}
        return record.get("zone") or (self.map_facilities.get(identifier) or {}).get("land_id")

    # Units -----------------------------------------------------------------

    @staticmethod
    def unit(state: Mapping[str, Any], identifier: Any) -> Mapping[str, Any] | None:
        return (state.get("units") or {}).get(identifier)

    def unit_name(self, state: Mapping[str, Any], identifier: Any, nation: Any = None) -> str:
        """A unit by its type, with its owner when that is not `nation`."""
        unit = self.unit(state, identifier)
        if unit is None:
            return words(identifier)
        name = self.unit_type(unit.get("type"))
        owner = unit.get("owner")
        return name if nation is None or owner == nation else f"{name} of {self.the_nation(owner)}"

    def unit_notes(self, state: Mapping[str, Any], unit: Mapping[str, Any], *, movement: bool = False) -> list[str]:
        """What sets a unit apart from others of its type in its zone; with
        `movement`, also a movement allowance it has partly used."""
        notes = []
        if (unit.get("turn_flags") or {}).get("air_in_flight"):
            notes.append("in the air")  # It has flown and not landed yet (`moveFlight` in src/air.cpp).
        elif (unit.get("game_flags") or {}).get("on_map"):
            notes.append("on patrol")  # On Maritime Air Patrol over a sea zone (RB 9.3.1; docs/engine/air.md, section 5).
        carrier = self.unit(state, unit.get("carried_by")) if unit.get("carried_by") else None
        if carrier is not None:
            notes.append(f"aboard {a(self.unit_type(carrier.get('type')))}")
        cargo = [self.unit_type(item.get("type")) for item in
                 (self.unit(state, identifier) for identifier in unit.get("cargo") or ()) if item is not None]
        if cargo:
            notes.append("carrying " + listed(cargo))
        if unit.get("damage"):
            notes.append(f"damaged {unit['damage']}")
        allowance, remaining = unit.get("movement_allowance"), unit.get("movement_remaining")
        if movement and isinstance(allowance, int) and isinstance(remaining, int) and 0 < remaining < allowance:
            notes.append(f"{remaining} of {allowance} movement left")
        return notes

    def stack(self, state: Mapping[str, Any], identifier: Any, *,
              movement: bool = False) -> tuple[str, str, str | None] | None:
        """A unit's stack: the key shared by the units a person cannot tell apart
        (same zone, owner, type and notes), its label and its zone."""
        unit = self.unit(state, identifier)
        if unit is None:
            return None
        notes = self.unit_notes(state, unit, movement=movement)
        label = self.unit_type(unit.get("type")) + (f" ({', '.join(notes)})" if notes else "")
        key = "|".join(["unit", str(unit.get("zone")), str(unit.get("owner")), str(unit.get("type")), *notes])
        return key, label, unit.get("zone")

    # Other records ----------------------------------------------------------

    def battle(self, state: Mapping[str, Any], identifier: Any) -> Mapping[str, Any]:
        return (state.get("battles") or {}).get(identifier) or {}

    def battle_place(self, state: Mapping[str, Any], identifier: Any) -> tuple[str | None, str]:
        """A battle's zone and how to name it: "the battle in Hopeh"."""
        battle = self.battle(state, identifier)
        zone = battle.get("zone")
        flags = battle.get("flags") or {}
        if flags.get("air_mission"):
            noun = "the air mission over"
        elif flags.get("naval_battle"):
            noun = "the sea battle in"
        elif flags.get("amphibious_preparation"):
            noun = "the landing in"
        else:
            noun = "the battle in"
        return zone, f"{noun} {self.zone(zone)}" if zone else "the battle"

    def project(self, state: Mapping[str, Any], identifier: Any) -> tuple[str, Mapping[str, Any]]:
        record = (state.get("construction") or {}).get(identifier) or {}
        return self.unit_type(record.get("type")) if record.get("type") else words(identifier), record

    def project_row(self, state: Mapping[str, Any], record: Mapping[str, Any]) -> Mapping[str, Any]:
        """The build chart row a project under construction came from: the row it
        was bought from, or for a project the scenario starts with, its owner's row
        for that type (`rowOf` in src/economy.cpp)."""
        for flag in record.get("flags") or {}:
            if str(flag).startswith("row:") and str(flag)[4:] in self.rows:
                return self.rows[str(flag)[4:]]
        owner = record.get("owner")
        status = ((state.get("nations") or {}).get(owner) or {}).get("power_status")
        return next((row for row in self.rows.values() if row.get("kind") == "purchase" and row.get("nation") == owner
                     and row.get("power_status") == status and row.get("type") == record.get("type")), {})

    def upgrade(self, state: Mapping[str, Any], record: Mapping[str, Any]) -> tuple[str, str] | None:
        """For a project that is an upgrade, the type it replaces and the type it
        gives, as names; None for any other project. The engine marks such a
        project (`unit_upgrade`, `facility_upgrade`), and its build chart row
        names the type it replaces."""
        flags = record.get("flags") or {}
        row = self.project_row(state, record)
        if not (flags.get("unit_upgrade") or flags.get("facility_upgrade") or row.get("kind") == "upgrade"):
            return None
        source = row.get("upgrades_from")
        return (self.unit_type(source) if source else "unit",
                self.unit_type(record.get("type")) if record.get("type") else "a better type")

    def income(self, state: Mapping[str, Any], nation: Any) -> dict[str, Any] | None:
        """What `nation` collects as its turn ends, as things stand, and where it comes from; None for
        a nation without a treasury. The engine adds the IPP of the land the nation holds and, for
        Japan, its bonus for Chinese land, and a major power that does not hold its capital collects
        nothing (`evaluateIncome` in src/economy.cpp; rulebook 12.9, page 82). The parts are the
        state's own (`income_components`)."""
        record = (state.get("nations") or {}).get(nation) or {}
        parts = record.get("income_components") or {}
        if record.get("treasury") is None or not parts:
            return None
        territories = state.get("territories") or {}
        held = sum(1 for territory in territories.values() if territory.get("possessor") == nation)
        said = [f"{int(parts.get('territorial', 0))} from the {held} zones {self.the_nation(nation)} holds"]
        zones, each = self.china_bonus
        if "china_control_bonus" in parts and zones:
            said.append(f"{int(parts['china_control_bonus'])} from Chinese land: +{each} for each of "
                        f"{listed([self.zone(zone) for zone in zones])} it holds")
        total = sum(int(value) for value in parts.values())
        capital = ((state.get("politics") or {}).get("capitals") or {}).get(nation)
        if record.get("power_status") == "major" and capital and (territories.get(capital) or {}).get("possessor") != nation:
            return {"total": 0, "parts": f"nothing while it does not hold its capital, {self.zone(capital)}; "
                                         f"with it, {total}: " + "; ".join(said)}
        return {"total": total, "parts": "; ".join(said)}

    def queue(self, state: Mapping[str, Any], nation: Any) -> dict[str, Any]:
        """What `nation` has bought and is having built, for a person: under
        "now" what it bought or paid a stage of in this turn, under "earlier"
        what waits from earlier turns, each as lines of a name, a number, a
        cost and what happens next; "spent", the IPP paid into them this turn;
        and "capacity", how many units and ships its factories and shipyards
        can place this turn. Read from the construction queue as the engine
        keeps it (`economy_purchase` and `economy_advance` in src/economy.cpp
        date each payment with the turn's serial)."""
        serial = int((state.get("clock") or {}).get("player_turn_serial") or 0) + 1
        now: dict[tuple, int] = {}
        earlier: dict[tuple, int] = {}
        spent = 0
        for record in (state.get("construction") or {}).values():
            if record.get("owner") != nation:
                continue
            flags = record.get("flags") or {}
            upgrade = self.upgrade(state, record)
            name = f"Upgrade: {upgrade[0]} to {upgrade[1]}" if upgrade else self.project(state, record.get("id"))[0]
            if not upgrade and record.get("site") in self.nodes:
                name += f" in {self.zone(record['site'])}"
            remaining = [int(cost) for cost in record.get("remaining_payments") or ()]
            if remaining and not flags.get("completed"):
                payments = "payment" if len(remaining) == 1 else "payments"
                after = f"{sum(remaining)} IPP still to pay, in {len(remaining)} {payments}"
            else:
                after = "placed in this turn's Place Units"
            if flags.get("economy_last_paid_turn") == serial:
                stage = int(flags.get("stages_paid") or 1)
                paid = flags.get(f"payment:{stage - 1}")
                if paid is None:
                    # A project the scenario starts with carries no list of its payments: its row has it.
                    costs = self.payments(self.project_row(state, record), None)
                    index = len(costs) - len(remaining) - 1
                    paid = costs[index] if 0 <= index < len(costs) else None
                spent += int(paid or 0)
                cost = f"{paid} IPP" if paid is not None else ""
                bought = stage == 1 and bool(flags.get("economy_purchased"))
                key = (name if bought else f"{name}: a further stage paid", cost, after)
                now[key] = now.get(key, 0) + 1
            else:
                key = (name, f"{record.get('paid_ipp', 0)} IPP paid so far", after)
                earlier[key] = earlier.get(key, 0) + 1
        lines = lambda entries: [{"text": text, "count": count, "cost": cost, "after": after}
                                 for (text, cost, after), count in entries.items()]
        territories = state.get("territories") or {}
        noted = ((state.get("nations") or {}).get(nation) or {}).get("turn_flags") or {}
        room = {"factory": 0, "shipyard": 0}
        for identifier, facility in (state.get("facilities") or {}).items():
            if facility.get("type") in self.producers \
                    and (territories.get(facility.get("zone")) or {}).get("possessor") == nation:
                made, printed = self.producers[facility["type"]]
                room[made] += int(noted.get(f"economy_production_cap:{identifier}", printed))
        parts = [f"your factories place up to {room['factory']} {'unit' if room['factory'] == 1 else 'units'}"
                 if room["factory"] else "", f"your shipyards up to {room['shipyard']} "
                 f"{'ship' if room['shipyard'] == 1 else 'ships'}" if room["shipyard"] else ""]
        capacity = " and ".join(part for part in parts if part)
        return {"spent": spent, "now": lines(now), "earlier": lines(earlier),
                "capacity": f"This turn {capacity}." if capacity else ""}

    def production_sites(self, state: Mapping[str, Any], nation: Any, row: Mapping[str, Any]) -> list[str]:
        """The zones `nation` holds with what a build chart row's unit is placed
        at once it is paid for: a factory, or for a ship a shipyard, as the row's
        own placement conditions name it. A row placed without either, such as
        Militia, has none. Whether a factory has capacity left when the unit is
        placed is the engine's to say then."""
        placement = [str(item) for item in row.get("placement") or ()]
        made = next((kind for kind in ("factory", "shipyard") if any(item.startswith(kind) for item in placement)),
                    None)
        if made is None:
            return []
        types = {kind for kind, (turns_out, _capacity) in self.producers.items() if turns_out == made}
        types = (types & set(placement)) or types  # A capital ship's row names the Major Shipyard.
        territories = state.get("territories") or {}
        zones = [facility.get("zone") for facility in (state.get("facilities") or {}).values()
                 if facility.get("type") in types
                 and (territories.get(facility.get("zone")) or {}).get("possessor") == nation]
        return list(dict.fromkeys(zones))

    def production(self, state: Mapping[str, Any], nation: Any) -> dict[str, str]:
        """For each zone `nation` holds with a factory or a shipyard, what stands
        there and how many units it can turn out this turn: the capacity the
        engine noted for the turn (`beginEconomyTurn` in src/economy.cpp), or
        the printed one outside the nation's turn."""
        territories = state.get("territories") or {}
        noted = ((state.get("nations") or {}).get(nation) or {}).get("turn_flags") or {}
        zones: dict[str, dict[tuple, int]] = {}
        for identifier, facility in (state.get("facilities") or {}).items():
            kind, zone = facility.get("type"), facility.get("zone")
            if kind not in self.producers or (territories.get(zone) or {}).get("possessor") != nation:
                continue
            made, printed = self.producers[kind]
            capacity = noted.get(f"economy_production_cap:{identifier}", printed)
            entry = (made != "factory", self.facility_names.get(kind, words(kind)), capacity)
            zones.setdefault(zone, {})
            zones[zone][entry] = zones[zone].get(entry, 0) + 1
        texts = {}
        for zone, entries in zones.items():
            parts = []
            for (ships, name, capacity), count in sorted(entries.items()):  # Factories first.
                what = ("ship" if ships else "unit") + ("" if capacity == 1 else "s")
                parts.append(f"{name} (up to {capacity} {what} this turn)" if count == 1
                             else f"{count} × {name} (up to {capacity} {what} each this turn)")
            texts[zone] = ", ".join(parts)
        return texts

    def payments(self, row: Mapping[str, Any], price: Any) -> list[int]:
        costs = [int(cost) for cost in row.get("purchase_costs") or ()]
        if price == "improved_construction_discount":
            return [max(0, cost - 1) for cost in costs]
        return costs

    @staticmethod
    def cost_text(payments: list[int]) -> str:
        if not payments:
            return ""
        if len(payments) == 1:
            return f"{payments[0]} IPP"
        return f"{payments[0]} IPP now, {sum(payments)} IPP in {len(payments)} payments"

    def route(self, path: list[str]) -> str:
        """The zones between a path's two ends: "via Honshu and sea zone P15"."""
        middle = [self.zone(zone) for zone in path[1:-1]]
        return f"via {listed(middle)}" if middle else ""

    def value(self, state: Mapping[str, Any], value: Any) -> str:
        """Any parameter value as words, for the generic description."""
        if isinstance(value, bool):
            return "yes" if value else "no"
        if isinstance(value, (list, tuple)):
            return ", ".join(self.value(state, item) for item in value)
        if isinstance(value, Mapping):
            return ", ".join(f"{words(key).lower()} {self.value(state, item)}" for key, item in value.items()
                             if item not in (None, [], {}))
        if not isinstance(value, str):
            return str(value)
        if value in self.nodes:
            return self.zone(value)
        if value in self.factions:
            return self.nation(value)
        if self.unit(state, value) is not None:
            return self.unit_name(state, value)
        if value in (state.get("facilities") or {}) or value in self.map_facilities:
            return self.facility(value, state)
        if value in (state.get("construction") or {}):
            return self.project(state, value)[0]
        if value in (state.get("battles") or {}):
            return self.battle_place(state, value)[1]
        if value in self.technology_names:
            return self.technology_names[value]
        if value in self.rows:
            return self.unit_type(self.rows[value].get("type"))
        return words(value) if "_" in value else value

    # The description ---------------------------------------------------------

    def describe(self, features: Mapping[str, Any], state: Mapping[str, Any]) -> dict[str, Any]:
        """One legal action for a person. `features` is `ScheduledAction.features()`:
        the adapter's id, kind and player, and under "action" the engine's action
        (None for a pass on a declaration offer). `state` is the observation's state.

        The result holds: "id"; "kind", the engine's kind of action; "nation";
        "group", a key of GROUPS; "subject" and "subject_label", the stack of
        units or the item that acts, or None; "unit", the acting unit, or
        "item", the project an action places or pays for; "from", the zone
        the subject is in; "to", the zone the action aims at; "text",
        what it does; "detail", what tells it from actions with the same text;
        "note", the printed values of the unit that acts, is bought or is lost,
        or a research attempt's chance; "about", what a technology gives;
        "purchase", for a unit bought for no place, its name, its payments in
        IPP (one, or one for each stage of construction) and its printed values
        one by one;
        "label", the whole as one sentence; "zones" and "units", everything it
        touches; "route", the zones a unit or fleet passes from start to end,
        when the action moves one; "repeat", whether the same may be asked for
        every unit of a stack at once; "role", "end_phase" or "pass" for those
        two; "secondary", whether it is a lesser way to a zone that a click on
        the map passes over, such as a flight that does not land; "confirm", a
        warning to show before it is played, or None; "sites",
        for a unit that is bought or paid for without a place, the zones with a
        factory or a shipyard it can be placed at later; "tone", what it does
        to the person's side, one of TONES; and, for an attack on a land zone,
        "attacks", that zone. `attacks` describes in this form the groups of
        units that can attack each zone.
        """
        raw = features.get("action") or {}
        kind = raw.get("kind") or features.get("kind")
        nation = raw.get("nation")
        parameters = raw.get("parameters") or {}
        result: dict[str, Any] = {"id": features["id"], "kind": kind, "nation": nation, "group": "other",
                                  "repeat": kind in REPEATABLE,
                                  "subject": None, "subject_label": None, "unit": None, "item": None,
                                  "from": None, "to": None,
                                  "text": words(kind), "detail": "", "note": "", "about": "", "zones": [], "units": [],
                                  "sites": [], "secondary": False, "role": None, "confirm": None}
        handler = getattr(self, f"_{kind}", None)
        if handler is not None:
            handler(result, parameters, state, nation)
        else:
            self._generic(result, parameters, state, nation)
        if result["unit"] is not None and result["subject"] is None:
            # Only where a unit is chosen to move does its remaining movement tell stacks apart.
            stack = self.stack(state, result["unit"], movement=result["group"] in {"land", "sea", "cargo"})
            if stack is not None:
                result["subject"], result["subject_label"], origin = stack
                if result["from"] is None:
                    result["from"] = origin
                if not result["note"]:
                    result["note"] = self.unit_values.get((self.unit(state, result["unit"]) or {}).get("type"), "")
        zones = [zone for zone in [result["from"], *result["zones"], result["to"]] if zone in self.nodes]
        result["zones"] = list(dict.fromkeys(zones))
        units = [unit for unit in [result["unit"], *result["units"]] if unit]
        result["units"] = list(dict.fromkeys(units))
        moves = (result["unit"] is not None or result["subject"] == "fleet|route") and result["from"] in self.nodes \
            and result["to"] in self.nodes and result["from"] != result["to"]
        result["route"] = result["zones"] if moves else []
        if kind == "naval_route" and self._into_enemy(result, state):
            result["attacks"] = result["to"]  # A fleet sailing at enemy ships in Combat Movement attacks them.
        result["tone"] = tone(result)
        text = result["text"] + (f" ({result['detail']})" if result["detail"] else "")
        if result["subject_label"]:
            place = f", {self.zone(result['from'])}" if result["from"] in self.nodes and result["unit"] else ""
            result["label"] = f"{result['subject_label']}{place}: {text}"
        else:
            result["label"] = text
        return result

    def _into_enemy(self, result: Mapping[str, Any], state: Mapping[str, Any]) -> bool:
        """Whether, in Combat Movement, the zone an action aims at holds units of a nation the acting
        nation is at war with."""
        if (state.get("clock") or {}).get("phase") != "combat_movement" or result.get("to") is None:
            return False
        enemies = set((((state.get("nations") or {}).get(result.get("nation")) or {}).get("at_war_with")) or ())
        return any(unit.get("zone") == result["to"] and unit.get("owner") in enemies
                   for unit in (state.get("units") or {}).values())

    def sort_key(self, described: Mapping[str, Any]) -> tuple:
        """Display order: by group, then subject, the lesser ways after the
        others, then by description, the shorter first."""
        return (GROUP_ORDER.get(described["group"], len(GROUPS)),
                self.zone(described["from"]) if described["from"] else "", described["subject_label"] or "",
                bool(described.get("secondary")),
                described["text"], len(described["detail"]), described["detail"], described["unit"] or "")

    def blocked(self, kind: str, described: list[Mapping[str, Any]], state: Mapping[str, Any],
                player: Any) -> str | None:
        """Why the phase cannot be ended at this decision of `player`, as far as
        the state says it; None where it can be ended, or where the decision
        is not a phase's own. The engine offers the end of a phase only when
        every rules module agrees (`phaseComplete`): in Noncombat Movement not
        while an aircraft of the mover is in the air, and in Combat Movement not
        until every aircraft in the air can land afterwards, on the airfields and
        carriers as they stand (`AirRules::phaseComplete` and
        `airLandingPlanAvailable` in src/air.cpp)."""
        if kind not in PHASES or any(item["role"] == "end_phase" for item in described):
            return None
        phase = PHASES[kind]
        nations = state.get("nations") or {}
        flying: dict[Any, Counter] = {}
        missions = Counter()
        for unit in (state.get("units") or {}).values():
            if (unit.get("turn_flags") or {}).get("air_in_flight") \
                    and (nations.get(unit.get("owner")) or {}).get("player") == player:
                flying.setdefault(unit.get("zone"), Counter())[self.unit_type(unit.get("type"))] += 1
                left = unit.get("movement_remaining")
                missions[(self.unit_type(unit.get("type")), self.zone(unit.get("zone")),
                          f"{left} {'move' if left == 1 else 'moves'} left" if isinstance(left, int) else "")] += 1
        if kind == "combat_movement" and missions:
            # Which aircraft has no landing plan is the engine's to say; the aircraft on missions are the candidates.
            where = "; ".join(", ".join(part for part in (f"{name}{f' ×{count}' if count > 1 else ''} over {zone}", left)
                                        if part) for (name, zone, left), count in missions.items())
            return (f"{phase} cannot end while an aircraft sent on a mission may have nowhere to land afterwards, "
                    f"as your airfields and carriers stand now: {where}. Take back its mission, or bring a carrier "
                    "within its reach first.")
        if kind == "non_combat_movement" and flying:
            total = sum(sum(types.values()) for types in flying.values())
            where = "; ".join(listed([name if count == 1 else f"{name} ×{count}" for name, count in types.items()])
                              + f" over {self.zone(zone)}" for zone, types in flying.items())
            return (f"{phase} cannot end while an aircraft is in the air: {where}. "
                    f"Land {'it' if total == 1 else 'each of them'} first.")
        if any(item["kind"] == "economy_finish_research" for item in described):
            return f"{phase} cannot end before research is finished."
        if kind == "place_units" and any(item["kind"] == "economy_place" for item in described):
            # `EconomyRules::phaseComplete` in src/economy.cpp: not while a project can be placed.
            return f"{phase} cannot end while something you paid for can still be placed: place what is listed here."
        if kind == "combat":
            return "Combat cannot end before every battle is fought."
        return f"{phase} cannot end yet: the rules ask for something in this list first."

    # Units that cannot act ----------------------------------------------------

    def held(self, kind: str, described: list[Mapping[str, Any]], state: Mapping[str, Any],
             nation: Any) -> list[dict[str, Any]]:
        """In Combat Movement and Noncombat Movement, the units of the moving nations that no legal
        action names as the unit that acts, with why each stays where it is, as the state records it.
        Units of one type held in one zone for the same reason make one entry, named with the notes
        that tell units apart (`unit_notes`) where they all share them: "Naval Transport" for three
        transports with different cargo. An entry holds "key", "label", "from", its zone, "units",
        "group", the heading it is listed under, "why", which completes a sentence about one unit,
        and "text", that sentence for the entry ("It lands in Hunan ...", "Each lands in Hunan ...").
        The moving nations are the decision's nation and every nation one of its actions belongs to."""
        if kind not in ("combat_movement", "non_combat_movement"):
            return []
        acting = {unit for item in described if not item.get("later")
                  for unit in item.get("members") or [item.get("unit")] if unit}
        nations = {item["nation"] for item in described if item.get("nation")} | {nation}
        entries: dict[tuple[Any, ...], dict[str, Any]] = {}
        for identifier, unit in sorted((state.get("units") or {}).items()):
            if unit.get("owner") not in nations or identifier in acting or unit.get("zone") not in self.nodes:
                continue
            carrier = self.unit(state, unit.get("carried_by")) if unit.get("carried_by") else None
            domain = self.domain(unit.get("type"))
            why = self._why_held(state, identifier, unit, carrier, kind)
            place = (unit.get("zone"), unit.get("owner"), unit.get("type"), why)
            notes = self.unit_notes(state, unit)
            entry = entries.setdefault(place, {
                "key": "held|" + "|".join(str(part) for part in place), "from": unit.get("zone"), "units": [],
                "notes": notes, "why": why, "group": "cargo" if carrier is not None and domain == "land" else domain})
            entry["units"].append(identifier)
            if entry["notes"] != notes:
                entry["notes"] = []
        for (_zone, _owner, unit_type, _why), entry in entries.items():
            notes = entry.pop("notes")
            entry["label"] = self.unit_type(unit_type) + (f" ({', '.join(notes)})" if notes else "")
            entry["text"] = f"{'Each' if len(entry['units']) > 1 else 'It'} {entry['why']}."
        # By zone, so that a list of all of them reads place by place, and in each zone by heading.
        return sorted(entries.values(), key=lambda entry: (self.zone(entry["from"]),
                                                           GROUP_ORDER.get(entry["group"], len(GROUPS)), entry["label"]))

    def _why_held(self, state: Mapping[str, Any], identifier: str, unit: Mapping[str, Any],
                  carrier: Mapping[str, Any] | None, kind: str) -> str:
        """Why a unit of the moving side has no legal action, as the rest of a sentence. The facts are
        the ones the engine's tests read (`available` in src/naval_movement.cpp, `validateSingleRoute`
        in src/movement.cpp, `navalOperationActions` in src/naval_operations.cpp), the most telling
        first; where none of them holds, what the phase offers such a unit."""
        flags = unit.get("turn_flags") or {}
        game_flags = unit.get("game_flags") or {}
        commitments = set(unit.get("commitments") or ())
        battles = state.get("battles") or {}
        domain = self.domain(unit.get("type"))
        noncombat = kind == "non_combat_movement"
        if carrier is not None:
            if "assault_declared" in commitments:
                zone = next((record.get("zone") for record in battles.values()
                             if identifier in (((record.get("data") or {}).get("cargo")) or ())), None)
                return f"lands{f' in {self.zone(zone)}' if zone else ''} in an amphibious assault, in the Combat phase"
            if noncombat and (carrier.get("turn_flags") or {}).get("naval_combat_unloaded"):  # `canUnload`
                return ("stays aboard until your next turn: its ship landed other cargo in an amphibious assault this "
                        "turn, and what is left aboard may not go ashore in Noncombat Movement (rulebook 10.8.3, "
                        "page 71)")
            return f"is aboard {a(self.unit_type(carrier.get('type')))} and moves only with it"
        if domain == "sea" and flags.get("naval_unloaded"):
            zones = [self.zone(str(key).split(":", 1)[1]) for key, value in flags.items()
                     if value and str(key).startswith("assault_zone:")]
            if zones:
                done = (f"landed its cargo in {listed(zones)} this turn" if noncombat
                        else f"is landing its cargo in {listed(zones)}")
            else:
                done = "has unloaded its cargo this turn"
            source = ("Japan's national rule sheet, page 4, Destroyer Transports" if unit.get("type") == "destroyer"
                      else "rulebook 9.4.3, page 58")
            return f"{done}, and a ship that unloads moves no further this turn ({source})"
        for battle, record in battles.items():
            if (record.get("flags") or {}).get("finished"):
                continue
            if identifier in (record.get("attackers") or ()) or identifier in (record.get("defenders") or ()):
                return f"takes part in {self.battle_place(state, battle)[1]}, fought in the Combat phase"
        if any(value and str(key).startswith("skeleton_crew") for key, value in game_flags.items()):
            return ("has a skeleton crew: its crew fell defending its port, and it may not move until the end of "
                    "your next turn (rulebook 11.5, page 78)")
        for key, value in game_flags.items():
            facility = str(key).split(":", 1)[1] if value and str(key).startswith("in_port:") else None
            if facility and ((state.get("facilities") or {}).get(facility) or {}).get("damage"):
                return (f"is in port at {self.facility(facility, state)}, which is damaged, and ships that stay in a "
                        "damaged port cannot move until it is repaired (rulebook 11.5, page 78)")
        if noncombat and "combat_move" in commitments and not flags.get("must_withdraw_from_chinese_gift"):
            # Cargo put ashore in an amphibious assault is marked as having moved in Combat Movement
            # (`naval_operations.cpp`, where an assault begins).
            done = ("landed in an amphibious assault this turn" if "amphibious_assault" in commitments
                    else "moved in Combat Movement")
            return f"{done}, and Noncombat Movement is for units that did not (rulebook 11.1, page 74)"
        if flags.get("naval_unloaded") or "transport_unloaded" in commitments:
            return "came ashore from a ship this turn, and units move no further after going ashore (rulebook 11.4.1, page 76)"
        if flags.get("air_transport_unloaded"):
            return "was unloaded from a transport aircraft this turn and moves no further"
        if "attrition" in commitments:
            return ("made an attrition attack this turn, and units that make one cannot move in the same turn "
                    "(rulebook 10.5.3, page 65)")
        if flags.get("placed_this_turn"):
            return "was placed this turn and moves from your next turn"
        if flags.get("repairing") or "repair" in commitments:
            return "is being repaired this turn"
        if flags.get("strategic_moved") or flags.get("naval_strategic_moved"):
            return "made a strategic move this turn, which ends its movement"
        remaining = unit.get("movement_remaining")
        if isinstance(remaining, int) and remaining <= 0 and unit.get("movement_allowance"):
            return "has used all its movement this turn"
        militia = unit.get("type") == "militia"
        if noncombat:
            return "has no move it may make from here" + (
                ": Militia start and end Noncombat Movement only in their Home Country (rulebook 11.1, page 74)"
                if militia else "")
        if domain == "land":
            # Combat Movement offers a land unit only attacks (docs/engine/movement.md, section 3) and
            # boarding a ship or a transport aircraft (`naval_load`, `air_load`).
            return "can neither attack from here nor board a transport" + (
                ": Militia start and end a combat move only in their Home Country (rulebook 9.2, page 54)" if militia
                else "; moves into your own or friendly land come in Noncombat Movement")
        return "has no mission it may fly from here" if domain == "air" else "has no move it may make now"

    def group_notes(self, kind: str, described: list[Mapping[str, Any]], state: Mapping[str, Any] | None = None,
                    nation: Any = None, battle: Any = None) -> dict[str, str]:
        """What a person should know before choosing under a heading, by its key: in a movement phase
        with units aboard ships that may land or go ashore, that their ship then moves no further this
        turn (rulebook 9.4.3, page 58); in Combat Movement once landings are declared, under the ships,
        how shore bombardment is chosen and which ships can give it (`bombardment_note`); at a land
        casualty, under the casualties, which units of the side that was hit cannot take the hit and why
        (`casualty_note`)."""
        notes = {}
        if kind == "land_casualty" and state is not None and battle:
            offered = [item.get("item") for item in described if item["kind"] == "land_take_casualty"]
            casualty = self.casualty_note(state, battle, offered, nation)
            if casualty:
                notes["casualty"] = casualty
        if kind in ("combat_movement", "non_combat_movement") and any(
                item["kind"] in ("naval_declare_assault", "naval_unload") for item in described):
            notes["cargo"] = ("Once a unit lands or goes ashore from a ship, that ship moves no further this turn "
                              "(rulebook 9.4.3, page 58): sail it where it should end the turn first.")
        if kind == "combat_movement" and state is not None and nation is not None:
            bombardment = self.bombardment_note(state, nation)
            if bombardment:
                notes["sea"] = bombardment
        return notes

    def own_land_next_to(self, state: Mapping[str, Any], nation: Any, zone: Any) -> list[str]:
        """The land zones that share a passable border with `zone` and that `nation` holds, by name."""
        territories = state.get("territories") or {}
        return sorted({border["neighbor_id"] for border in (self.nodes.get(zone) or {}).get("neighbors") or ()
                       if border.get("passable", True) and border.get("neighbor_id") in territories
                       and territories[border["neighbor_id"]].get("possessor") == nation}, key=self.zone)

    def zone_notes(self, kind: str, described: list[Mapping[str, Any]], state: Mapping[str, Any],
                   nation: Any) -> dict[str, dict[str, str]]:
        """What a person should know before choosing for the units of one zone, by zone and then by the
        key of the heading they are listed under. In Combat Movement, under the land units of each zone
        where a land unit of `nation` has a choice: the zones next to it that are `nation`'s own land,
        which Combat Movement never offers, since a move into them is no attack (`landRouteAttacks` in
        src/movement.cpp; docs/engine/movement.md, section 3). Land across a narrow crossing is named as
        such: outside combat only infantry-class units cross to it."""
        if kind != "combat_movement":
            return {}
        territories, units = state.get("territories") or {}, state.get("units") or {}
        zones = {item["from"] for item in described if item.get("group") == "land" and item.get("from") in territories
                 and (units.get(item.get("unit")) or {}).get("owner") == nation}
        notes = {}
        for zone in sorted(zones):
            own = self.own_land_next_to(state, nation, zone)
            if not own:
                continue
            # Land across a narrow crossing is next to the zone too, but only infantry-class units cross
            # to it outside combat (rulebook 1.9, page 16).
            narrow = {border["neighbor_id"] for border in self.nodes[zone].get("neighbors") or ()
                      if border.get("narrow_crossing")}
            plain = [self.zone(other) for other in own if other not in narrow]
            strait = [self.zone(other) for other in own if other in narrow]
            places = ", and ".join(([f"{listed(plain)}, next to {self.zone(zone)}"] if plain else []) + (
                [f"{listed(strait)}, next to {'it' if plain else self.zone(zone)} across a narrow crossing"]
                if strait else []))
            notes[zone] = {"land": f"{places}, {'is' if len(own) == 1 else 'are'} your own land. A move into your own "
                                   "land is no attack, so Combat Movement does not offer it: it is made in Noncombat "
                                   "Movement, by units that did not move in Combat Movement (rulebook 7.3, page 44, "
                                   "and 11.1, page 74)" + (", and across a narrow crossing by infantry-class units "
                                                           "only (rulebook 1.9, page 16)" if strait else "") + "."}
        return notes

    def bombardment_note(self, state: Mapping[str, Any], nation: Any) -> str:
        """Shore bombardment for the landings `nation` has declared: it is chosen in the Combat phase as
        each landing begins, up to one ship for each unit landing, from the ships in the landing's sea zone
        that can bombard (rulebook 10.8.2, page 70), as the engine offers them then (`shoreCandidates` in
        src/naval_operations.cpp). Ships still sail only in Combat Movement, so the note says which can
        bombard there now. Empty while no landing is declared."""
        landings: dict[str, list[tuple[str, int]]] = {}
        for battle in (state.get("battles") or {}).values():
            data = battle.get("data") or {}
            if battle.get("stage") == "amphibious_declared" and battle.get("attacker") == nation and data.get("sea"):
                landings.setdefault(data["sea"], []).append((battle["zone"], len(data.get("cargo") or ())))
        if not landings:
            return ""

        def bombards(unit: Mapping[str, Any]) -> bool:
            values = self.bombardment.get(unit.get("type")) or []
            damage = int(unit.get("damage") or 0)
            if damage >= len(values) or values[damage] is None:
                return False
            # Not a ship that fought a sea battle or bombards already, nor one repairing, just placed or
            # with a skeleton crew (`unavailable` in src/naval_operations.cpp).
            committed = set(unit.get("commitments") or ()) & {"naval_combat", "shore_bombardment", "repair",
                                                               "newly_placed"}
            turn, game = unit.get("turn_flags") or {}, unit.get("game_flags") or {}
            return not (committed or turn.get("placed_this_turn") or turn.get("repairing")
                        or game.get("skeleton_crew_until_own_turn"))

        kinds = [f"{self.unit_type(identifier)}s" for identifier, values in self.bombardment.items()
                 if values and values[0] is not None]
        seas = []
        for sea, targets in sorted(landings.items(), key=lambda item: self.zone(item[0])):
            places = listed([f"{self.zone(zone)} ({count} {'unit' if count == 1 else 'units'})"
                             for zone, count in sorted(targets, key=lambda target: self.zone(target[0]))])
            ships = Counter(self.unit_type(unit["type"]) for unit in (state.get("units") or {}).values()
                            if unit.get("owner") == nation and unit.get("zone") == sea and not unit.get("carried_by")
                            and bombards(unit))
            there = listed([f"{count} {name}{'s' if count > 1 else ''}" for name, count in sorted(ships.items())])
            seas.append(f"{places} from {self.zone(sea)}, where "
                        + (f"{there} can bombard now" if there else "none can bombard now"))
        return ("Shore bombardment comes in the Combat phase, as each landing begins: you choose up to one ship for "
                "each unit landing, from your ships in its sea zone that can bombard and have fought no sea battle "
                "this turn, each ship for one landing (rulebook 10.8.2, page 70). "
                f"{listed(kinds)} can bombard (rulebook 13.1.6, pages 89-90). "
                f"Your landings: {'; '.join(seas)}. To add ships, sail them there before you end Combat Movement.")

    def casualty_limits(self, state: Mapping[str, Any], battle_id: Any) -> dict[str, Any] | None:
        """The units of the side that was hit in land battle `battle_id` that may take the hit being chosen,
        and for each unit of that side the limit that leaves it out: the limits of `eligibleHits` and
        `chooseHit` in src/land_combat.cpp, applied in their order (docs/engine/land_combat.md, section 2).
        None when no hit is being chosen there."""
        battle = (state.get("battles") or {}).get(battle_id)
        if not battle:
            return None
        data = battle.get("data") or {}
        hits, index = data.get("hits"), data.get("hit_index")
        if not isinstance(hits, list) or type(index) is not int or not 0 <= index < len(hits):
            return None
        hit, units, flags = hits[index], state.get("units") or {}, battle.get("flags") or {}
        attacker_hit = bool(hit.get("victim_attacker"))
        combat_round = int(data.get("round") or 1)
        side = battle.get("attackers" if attacker_hit else "defenders") or []
        grounded = set(data.get("grounded") or ())
        retreated = set(data.get("retreated_units") or ())
        serial = int((state.get("clock") or {}).get("player_turn_serial") or 0)

        def classes(uid: Any) -> tuple[str, ...]:
            return self.unit_classes.get(units[uid].get("type"), ())

        def marked(uid: Any, mark: str) -> bool:
            unit = units[uid]
            return mark in (unit.get("commitments") or ()) or bool((unit.get("turn_flags") or {}).get(mark))

        def ground(uid: Any) -> bool:
            return "land" in classes(uid)

        def aircraft(uid: Any) -> bool:
            return "aircraft" in classes(uid)

        def fighting(uid: Any) -> bool:
            # `operational`: in the battle's zone (or attacking from next door in an attrition attack), not
            # kept out of it on the ground or by a retreat, and not an aircraft that flew another air battle.
            unit = units.get(uid)
            if unit is None or uid in grounded or uid in retreated:
                return False
            if unit.get("zone") != battle.get("zone") and not (flags.get("attrition") and attacker_hit):
                return False
            used = (unit.get("turn_flags") or {}).get("air_battle_turn")
            return not (aircraft(uid) and used == serial + 1
                        and f"air_battle:{battle_id}" not in (unit.get("commitments") or ()))

        def counts_twice(uid: Any) -> bool:
            # `doubleAmphibiousCasualty`: a land unit landing from the sea in the first combat round, other
            # than a Marine or, once its nation has Amphibious Doctrine, an infantry-class unit.
            owner = units[uid].get("owner")
            doctrine = ((state.get("nations") or {}).get(owner) or {}).get("technology_stages", {}).get(
                "amphibious_doctrine") == 4
            return (combat_round == 1 and ground(uid) and marked(uid, "amphibious_assault")
                    and units[uid].get("type") != "marine" and not ("infantry_class" in classes(uid) and doctrine))

        candidates = [uid for uid in side if fighting(uid)]
        reasons: dict[Any, str] = {}

        def keep(test, reason) -> None:
            nonlocal candidates
            for uid in candidates:
                if not test(uid):
                    reasons.setdefault(uid, reason(uid) if callable(reason) else reason)
            candidates = [uid for uid in candidates if test(uid)]

        if isinstance(hit.get("eligible"), list):
            eligible = set(hit["eligible"])
            others_reached = all(uid in eligible for uid in candidates if "strategic_bomber" not in classes(uid))

            def left_out(uid: Any) -> str:
                if hit.get("air_only"):
                    return "aimed"
                if attacker_hit and "strategic_bomber" in classes(uid) and not marked(uid, "airborne_assault") \
                        and others_reached:
                    return "bomber"
                return "fortification"
            keep(lambda uid: uid in eligible, left_out)
        pending = set(data.get("pending_dead") or ()) | set(data.get("airborne_return_fire") or ())
        keep(lambda uid: uid not in pending, "chosen")
        keep(lambda uid: "rocket" not in classes(uid), "rocket")
        if hit.get("amphibious_extra"):
            keep(counts_twice, "double")
        if attacker_hit and flags.get("amphibious_assault") and any(
                ground(uid) and marked(uid, "amphibious_assault") for uid in candidates):
            keep(lambda uid: not ground(uid) or marked(uid, "amphibious_assault"), "landing_first")
        if data.get("rolling_phase") in ("first_strike", "air_fire", "city_airborne_aaa") \
                and flags.get("airborne_assault"):
            keep(lambda uid: not (units[uid].get("carried_by") and marked(uid, "airborne_assault")), "aboard")
        if hit.get("air_only"):
            keep(aircraft, "air_only")
        if hit.get("air_priority") and any(aircraft(uid) for uid in candidates):
            keep(aircraft, "air_priority")
        if hit.get("land_only"):
            keep(ground, "land_only")
        exception = attacker_hit and combat_round == 1

        def last(uid: Any) -> bool:
            return "air_transport" in classes(uid) and not (exception and marked(uid, "airborne_assault"))
        if any(not last(uid) for uid in candidates):
            keep(lambda uid: not last(uid), "transport_last")
        target_classes = [str(name) for name in hit.get("target_classes") or ()]
        targets = [uid for uid in candidates if set(classes(uid)) & set(target_classes)]
        if hit.get("targeted") and targets:
            keep(lambda uid: uid in targets, "target_selection")
        return {"fighting": [uid for uid in side if fighting(uid)], "candidates": candidates, "reasons": reasons,
                "landed": [uid for uid in candidates if ground(uid) and marked(uid, "amphibious_assault")],
                "target_classes": target_classes, "origins": data.get("origins") or {}}

    def casualty_note(self, state: Mapping[str, Any], battle_id: Any, offered: list[Any], nation: Any) -> str:
        """Which units of the side that was hit in land battle `battle_id` the casualty choice leaves out, and
        why (`casualty_limits`). `offered` are the units the choice offers; a unit left out by none of the
        limits gets the general sentence. Empty when every unit fighting on that side is offered."""
        limits = self.casualty_limits(state, battle_id)
        if limits is None:
            return ""
        units, reasons, origins = state.get("units") or {}, limits["reasons"], limits["origins"]
        target_classes, landed = limits["target_classes"], limits["landed"]
        offered_set = set(offered)
        left = [uid for uid in limits["fighting"] if uid not in offered_set]
        if not left:
            return ""

        def aircraft(uid: Any) -> bool:
            return "aircraft" in self.unit_classes.get(units[uid].get("type"), ())

        grouped: dict[str, list[Any]] = {}
        for uid in left:
            grouped.setdefault(reasons.get(uid, "other"), []).append(uid)

        def named(ids: list[Any]) -> str:
            owners = Counter(units[uid].get("owner") for uid in ids)
            parts = []
            for owner in sorted(owners, key=str):
                mine = [uid for uid in ids if units[uid].get("owner") == owner]
                kinds = Counter(self.unit_type(units[uid].get("type")) for uid in mine)
                whose = "your" if owner == nation else f"{self.the_nation(owner)}'s"
                parts.append(f"{whose} " + listed([name if count == 1 else counted(count, name)
                                                   for name, count in sorted(kinds.items())]))
            return listed(parts)

        sentences = []
        for reason in CASUALTY_LIMITS:
            ids = grouped.get(reason)
            if not ids:
                continue
            units_text = named(ids)
            if reason == "landing_first":
                came = sorted({self.zone(origins[uid]) for uid in ids if origins.get(uid)})
                if came:
                    units_text += f", which attacked from {listed(came)},"
                text = CASUALTY_LIMITS[reason].format(
                    units=units_text, landed=f"{named(landed)} from the sea",
                    landed_is="is" if len(landed) == 1 else "are")
                if any(aircraft(uid) for uid in offered_set if uid in units):
                    text += " Aircraft can be chosen at any time."
            else:
                text = CASUALTY_LIMITS[reason].format(
                    units=units_text, them="it" if len(ids) == 1 else "them",
                    classes=listed([str(name).replace("_class", "-class units").replace("_", " ")
                                    for name in target_classes]),
                    **{"is": "is" if len(ids) == 1 else "are"})
            sentences.append(text[:1].upper() + text[1:])
        return " ".join(sentences)

    def _generic(self, result, parameters, state, nation) -> None:
        unit = parameters.get("unit")
        if self.unit(state, unit) is not None:
            result["unit"] = unit
            result["group"] = {"land": "land", "air": "air", "sea": "sea"}[self.domain(self.unit(state, unit)["type"])]
        path = parameters.get("path")
        for key in ("zone", "destination", "target", "sea"):
            if parameters.get(key) in self.nodes:
                result["to"] = parameters[key]
                break
        else:
            if isinstance(path, (list, tuple)) and path:
                result["to"] = path[-1]
            elif parameters.get("battle"):
                result["to"] = self.battle_place(state, parameters["battle"])[0]
        if isinstance(path, (list, tuple)):
            result["zones"] = list(path)
        rest = {key: value for key, value in parameters.items() if key not in {"unit", "path", "plan"}
                and value not in (None, [], {})}
        result["detail"] = "; ".join(f"{words(key).lower()} {self.value(state, value)}" for key, value in rest.items())

    # Ending a phase, declarations and politics --------------------------------

    def _end_phase(self, result, parameters, state, nation) -> None:
        phase = (state.get("clock") or {}).get("phase")
        name = PHASES.get(phase, words(phase))
        result.update(group="end", role="end_phase", text=f"End {name}",
                      confirm=f"End {name}? {END_PHASE_NOTES.get(phase, '')}".strip())

    def _pass_interrupt(self, result, parameters, state, nation) -> None:
        result.update(group="politics", role="pass", text="Declare nothing now")

    def _politics_declare_war(self, result, parameters, state, nation) -> None:
        target = parameters.get("target")
        text = f"{self.the_nation(nation, capital=True)} declares war on {self.the_nation(target)}"
        result.update(group="politics", text=text, confirm=f"{text}. A declaration of war cannot be withdrawn.")

    def _politics_priority_declare(self, result, parameters, state, nation) -> None:
        declaring = parameters.get("declaring_nation", nation)
        text = (f"{self.the_nation(declaring, capital=True)} declares war on "
                f"{self.the_nation(parameters.get('target'))} first")
        result.update(group="politics", text=text, confirm=f"{text}. A declaration of war cannot be withdrawn.")

    def _politics_priority_decline(self, result, parameters, state, nation) -> None:
        result.update(group="politics", text="Declare nothing")

    def _movement_grant_rail(self, result, parameters, state, nation) -> None:
        self._generic(result, parameters, state, nation)
        result.update(group="politics", detail="",
                      text=f"{self.the_nation(nation, capital=True)} lets its railroads be used this turn")

    def _truce_offer(self, result, parameters, state, nation) -> None:
        result.update(group="politics", text="Offer the KMT the Chinese Truce")

    def _truce_decline_offer(self, result, parameters, state, nation) -> None:
        result.update(group="politics", text="Offer no truce")

    def _truce_accept(self, result, parameters, state, nation) -> None:
        result.update(group="politics", text="Accept the Chinese Truce")

    def _truce_reject(self, result, parameters, state, nation) -> None:
        result.update(group="politics", text="Refuse the Chinese Truce")

    def _truce_break(self, result, parameters, state, nation) -> None:
        text = "Break the Chinese Truce"
        result.update(group="politics", text=text,
                      confirm=f"{text}? Battles start at once in every zone the KMT and the CCP share, and the "
                              "Truce cannot be signed again.")

    def _politics_choose_capital(self, result, parameters, state, nation) -> None:
        zone = parameters.get("zone")
        result.update(group="politics", subject=f"capital|{nation}",
                      subject_label=f"Capital of {self.the_nation(nation)}", to=zone, text=self.zone(zone),
                      detail="with the free factory" if parameters.get("factory") else "without a factory")

    def _politics_keep_capture(self, result, parameters, state, nation) -> None:
        zone = parameters.get("zone")
        result.update(group="politics", to=zone, text=f"Keep {self.zone(zone)}")

    def _politics_give_capture(self, result, parameters, state, nation) -> None:
        zone, recipient = parameters.get("zone"), parameters.get("recipient")
        text = f"Give {self.zone(zone)} to {self.the_nation(recipient)}"
        leave = " Your land units there must leave it in this turn's Noncombat Movement." \
            if parameters.get("requires_withdrawal") else ""
        result.update(group="politics", to=zone, text=text, confirm=f"{text}?{leave}")

    def _politics_relocate_neutral(self, result, parameters, state, nation) -> None:
        self._generic(result, parameters, state, nation)
        if result["to"]:
            result.update(text=f"Move to {self.zone(result['to'])}", detail="")

    def _influence_roll(self, result, parameters, state, nation) -> None:
        target, spend = parameters.get("target"), parameters.get("spend", 0)
        zones = [zone for zone, territory in (state.get("territories") or {}).items()
                 if territory.get("possessor") == target]
        result.update(group="recruit", subject=f"influence|{target}",
                      subject_label=f"Try to win over {self.the_nation(target)}",
                      text="Roll without paying" if not spend else f"Pay {spend} IPP and roll",
                      zones=zones, to=zones[0] if len(zones) == 1 else None)

    def _recruitment_roll(self, result, parameters, state, nation) -> None:
        result.update(group="recruit",
                      text=f"Roll to recruit for {self.the_nation(parameters.get('beneficiary', nation))}")

    def _recruitment_place_infantry(self, result, parameters, state, nation) -> None:
        zone = parameters.get("zone")
        result.update(group="recruit", subject="recruit|infantry", subject_label="Take an Infantry", to=zone,
                      text=f"in {self.zone(zone)}")

    def _recruitment_place_militia(self, result, parameters, state, nation) -> None:
        zones = list(parameters.get("zones") or ())
        names = [self.zone(zone) for zone in zones]
        text = f"both in {names[0]}" if len(set(zones)) == 1 and len(zones) == 2 else "in " + listed(names)
        result.update(group="recruit", subject="recruit|militia", subject_label=f"Take {len(zones)} Militia",
                      to=zones[0] if len(set(zones)) == 1 else None, zones=zones, text=text)

    def _recruitment_advance_ship(self, result, parameters, state, nation) -> None:
        name, _record = self.project(state, parameters.get("project"))
        result.update(group="recruit", text=f"Take the next stage of the {name} under construction")

    def _recruitment_repair_facility(self, result, parameters, state, nation) -> None:
        facility = parameters.get("facility") or parameters.get("target")
        result.update(group="recruit", to=self.facility_zone(facility, state),
                      text=f"Repair {self.facility(facility, state)}")

    # Land units ----------------------------------------------------------------

    def _movement_route(self, result, parameters, state, nation) -> None:
        path = list(parameters.get("path") or ())
        destination = path[-1] if path else None
        details = [self.route(path)] if len(path) > 2 else []
        mode = parameters.get("mode")
        if mode == "strategic_rail":
            details.append("by rail")
        elif mode == "blitz":
            details.append("blitz")
        elif mode == "narrow_crossing":
            details.append("across the strait")
        elif mode not in (None, "ordinary"):
            details.append(words(mode).lower())
        towed = parameters.get("towed")
        if towed:
            details.append(f"towing the {self.unit_name(state, towed)}")
        # An aircraft or a ship that rides the railroad stays listed with its own kind.
        mover = self.unit(state, parameters.get("unit")) or {}
        result.update(group=self.domain(mover.get("type")), unit=parameters.get("unit"), to=destination, zones=path,
                      units=[towed] if towed else [],
                      text=(f"Attack {self.zone(destination)}" if parameters.get("combat")
                            else f"Move to {self.zone(destination)}"),
                      detail=", ".join(detail for detail in details if detail))
        if parameters.get("combat"):
            result["attacks"] = destination

    # An order to attack a land zone, given in parts (src/zone_orders.cpp): the zone, then how many of
    # one group of units after another.

    def _attack_zone(self, result, parameters, state, nation) -> None:
        zone = parameters.get("zone")
        can_go = [counted(count, self.unit_type(kind)) for kind, count in (parameters.get("units") or {}).items()]
        result.update(group="land", to=zone, text=f"Attack {self.zone(zone)}", note=f"can go: {listed(can_go)}")
        result["attacks"] = zone

    def _attack_send(self, result, parameters, state, nation) -> None:
        count, available = parameters.get("count", 0), parameters.get("available", 0)
        single = {key: value for key, value in parameters.items()
                  if key not in ("zone", "order_kind", "count", "available")}
        # What the group's units would do is said by the order one of them would get.
        getattr(self, f"_{parameters['order_kind']}")(result, single, state, nation)
        number = "none" if not count else "it" if available == 1 else f"all {count}" if count == available \
            else f"{count} of {available}"
        result["text"] = f"send {number} to {self.zone(parameters.get('zone'))}"
        if not count:
            result.pop("attacks", None)

    def sent(self, parameters: Mapping[str, Any], state: Mapping[str, Any]) -> str:
        """The units an `attack_send` sends, as part of a sentence: "3 Infantry from Rehe"; empty for none."""
        if not parameters.get("count"):
            return ""
        unit = self.unit(state, parameters.get("unit")) or {}
        text = f"{counted(parameters['count'], self.unit_type(unit.get('type')))} from {self.zone(unit.get('zone'))}"
        if parameters.get("towed"):
            gun = a(self.unit_name(state, parameters["towed"]))
            text += f", {'towing' if parameters['count'] == 1 else 'each towing'} {gun}"
        return text

    def attacks(self, offers: list[Mapping[str, Any]], state: Mapping[str, Any]) -> list[dict[str, Any]]:
        """The groups of units that can attack each zone, as `zone_orders()` of the engine's environment
        lists them, each described as the order of its first unit, with "count", how many can go;
        "members", its units; "order", the nation, the zone and the group's name, by which the server is
        told how many go (`PlayGame.attack` in studies/campaign/play.py); "joins", whether they would join
        an attack of this turn that left them at home; and "later", whether they are aircraft that can only
        support the attack, once a land unit has started it."""
        items = []
        for offer in offers:
            for group in offer["groups"]:
                order = {"nation": offer["nation"], "zone": offer["zone"], "group": group["name"]}
                item = self.describe({"id": "|".join(["attack", *order.values()]), "kind": "play",
                                      "action": {**group["order"], "nation": offer["nation"]}}, state)
                item.update(count=group["available"], members=list(group["units"]), order=order, joins=group["held"],
                            later=group["later"], units=[*group["units"], *group["towed"]])
                items.append(item)
        return items

    def _movement_factory_rail(self, result, parameters, state, nation) -> None:
        self._generic(result, parameters, state, nation)
        result.update(group="land", text="Move the factory by rail"
                      + (f" to {self.zone(result['to'])}" if result["to"] else ""))

    def _land_declare_attrition(self, result, parameters, state, nation) -> None:
        self._generic(result, parameters, state, nation)
        zone = result["to"]
        result.update(group="land", detail="", text=f"Bombard {self.zone(zone)} without entering it")
        result["attacks"] = zone

    def _land_select_surprise_zone(self, result, parameters, state, nation) -> None:
        zone = parameters.get("zone")
        result.update(group="battle", to=zone, text=f"Make the Surprise Attack in {self.zone(zone)}")

    def _naval_select_surprise_zone(self, result, parameters, state, nation) -> None:
        zone = parameters.get("zone") or parameters.get("sea")
        result.update(group="battle", to=zone, text=f"Make the Surprise Attack in {self.zone(zone)}")

    def _boarding(self, result, parameters, state, nation, *, cargo_key: str, carrier_key: str) -> None:
        carrier = self.unit(state, parameters.get(carrier_key)) or {}
        notes = self.unit_notes(state, carrier)
        result.update(group="land", unit=parameters.get(cargo_key), to=carrier.get("zone"),
                      units=[parameters.get(carrier_key)],
                      text=f"Board the {self.unit_type(carrier.get('type'))} in {self.zone(carrier.get('zone'))}",
                      detail=", ".join(notes))

    def _naval_load(self, result, parameters, state, nation) -> None:
        self._boarding(result, parameters, state, nation, cargo_key="unit", carrier_key="transport")

    def _air_load(self, result, parameters, state, nation) -> None:
        self._boarding(result, parameters, state, nation, cargo_key="cargo", carrier_key="unit")

    def _air_allied_load(self, result, parameters, state, nation) -> None:
        self._boarding(result, parameters, state, nation, cargo_key="cargo", carrier_key="unit")

    def _naval_unload(self, result, parameters, state, nation) -> None:
        zone = parameters.get("zone")
        result.update(group="cargo", unit=parameters.get("unit"), to=zone, units=[parameters.get("transport")],
                      text=f"Go ashore in {self.zone(zone)}")

    def _air_unload(self, result, parameters, state, nation) -> None:
        carrier = self.unit(state, parameters.get("unit")) or {}
        zone = parameters.get("zone") or carrier.get("zone")
        result.update(group="cargo", unit=parameters.get("cargo"), to=zone, units=[parameters.get("unit")],
                      text=f"Leave the {self.unit_type(carrier.get('type'))} in {self.zone(zone)}")

    def _air_allied_unload(self, result, parameters, state, nation) -> None:
        self._air_unload(result, parameters, state, nation)

    def _naval_declare_assault(self, result, parameters, state, nation) -> None:
        zone = parameters.get("zone")
        result.update(group="cargo", unit=parameters.get("cargo"), to=zone, units=[parameters.get("transport")],
                      text=f"Land in {self.zone(zone)}: amphibious assault")
        result["attacks"] = zone

    # Ships ---------------------------------------------------------------------

    def _naval_start_move(self, result, parameters, state, nation) -> None:
        result.update(group="sea", unit=parameters.get("unit"), text="Start a fleet order with this ship")

    def _naval_designate_raider(self, result, parameters, state, nation) -> None:
        result.update(group="sea", unit=parameters.get("unit"), text="Name it a raider",
                      detail="a raider attacks alone")

    def _naval_remove_raider(self, result, parameters, state, nation) -> None:
        result.update(group="sea", unit=parameters.get("unit"), text="It is no longer a raider")

    def _naval_enter_port(self, result, parameters, state, nation) -> None:
        facility = parameters.get("facility")
        unit = self.unit(state, parameters.get("unit")) or {}
        detail = ""
        if unit.get("cargo"):
            detail = "its cargo goes ashore" if parameters.get("unload") else "its cargo stays aboard"
        result.update(group="sea", unit=parameters.get("unit"), to=self.facility_zone(facility, state),
                      text=f"Enter port at {self.facility(facility, state)}", detail=detail)

    def _naval_roll_capture(self, result, parameters, state, nation) -> None:
        unit = parameters.get("unit")
        zone = (self.unit(state, unit) or {}).get("zone")
        result.update(group="place", to=zone, units=[unit], item=unit,
                      text=f"Roll for the {self.unit_name(state, unit, nation)} caught in the captured port",
                      detail="1 to 9 scuttled, 10 to 12 captured")

    def _plan_zone(self, state, parameters) -> str | None:
        return self.battle(state, parameters.get("plan")).get("zone")

    def _naval_force_add(self, result, parameters, state, nation) -> None:
        unit = parameters.get("unit")
        stack = self.stack(state, unit)
        result.update(group="fleet", to=self._plan_zone(state, parameters), units=[unit], item=unit,
                      text=f"Add {a(stack[1] if stack else self.unit_name(state, unit))} to the fleet")

    def _naval_route(self, result, parameters, state, nation) -> None:
        request = parameters.get("request") or {}
        path = list(request.get("path") or ())
        origin, destination = request.get("origin_facility"), request.get("destination_facility")
        end = path[-1] if path else None
        details = []
        if len(path) > 2:
            details.append(self.route(path))
        if origin:
            details.append(f"leaving port at {self.facility(origin, state)}")
        if request.get("strategic"):
            details.append("strategic movement")
        if destination:
            target, text = self.facility_zone(destination, state), f"Sail into port at {self.facility(destination, state)}"
        elif len(path) <= 1:
            target, text = end, f"Put to sea in {self.zone(end)}" if origin else f"Stay in {self.zone(end)}"
        else:
            target, text = end, f"Sail to {self.zone(end)}"
        result.update(group="fleet", subject="fleet|route", subject_label="Send the fleet", to=target, zones=path,
                      units=list(request.get("units") or ()), text=text,
                      detail=", ".join(detail for detail in details if detail))
        result["from"] = path[0] if path else None

    def _naval_engage_force(self, result, parameters, state, nation) -> None:
        zone = self._plan_zone(state, parameters)
        result.update(group="fleet", to=zone, text=f"Attack the enemy units in {self.zone(zone)}")

    def _naval_screen_add(self, result, parameters, state, nation) -> None:
        unit = parameters.get("unit")
        result.update(group="fleet", to=self._plan_zone(state, parameters), units=[unit], item=unit,
                      text=f"Leave the {self.unit_name(state, unit)} behind in the screening force")

    def _naval_screen_remove(self, result, parameters, state, nation) -> None:
        unit = parameters.get("unit")
        result.update(group="fleet", units=[unit],
                      text=f"Take the {self.unit_name(state, unit)} out of the screening force")

    def _naval_screen_confirm(self, result, parameters, state, nation) -> None:
        result.update(group="fleet", to=self._plan_zone(state, parameters), text="The screening force is complete")

    def _naval_screen_continue_route(self, result, parameters, state, nation) -> None:
        result.update(group="fleet", text="Sail on along the route")

    def _naval_screen_stop_route(self, result, parameters, state, nation) -> None:
        result.update(group="fleet", text="Stop here")

    def _naval_reaction_engage(self, result, parameters, state, nation) -> None:
        zone = self._plan_zone(state, parameters)
        result.update(group="battle", to=zone, text=f"Fight the ships passing through {self.zone(zone)}")

    def _naval_reaction_decline(self, result, parameters, state, nation) -> None:
        result.update(group="battle", to=self._plan_zone(state, parameters), text="Let them pass")

    def _naval_entry_declare(self, result, parameters, state, nation) -> None:
        text = "Declare war and enter"
        result.update(group="politics", to=self._plan_zone(state, parameters), text=text,
                      confirm=f"{text}? A declaration of war cannot be withdrawn.")

    def _naval_entry_peaceful(self, result, parameters, state, nation) -> None:
        result.update(group="politics", to=self._plan_zone(state, parameters), text="Enter in peace")

    def _naval_entry_defender_declare(self, result, parameters, state, nation) -> None:
        text = "Declare war on the nation whose ships are entering"
        result.update(group="politics", to=self._plan_zone(state, parameters), text=text,
                      confirm=f"{text}? A declaration of war cannot be withdrawn.")

    def _naval_entry_neutral(self, result, parameters, state, nation) -> None:
        result.update(group="politics", to=self._plan_zone(state, parameters), text="Let them pass in peace")

    def _naval_strategic_pickup(self, result, parameters, state, nation) -> None:
        unit = parameters.get("unit")
        zone = (self.unit(state, unit) or {}).get("zone")
        result.update(group="fleet", to=zone, units=[unit, parameters.get("transport")],
                      text=f"Pick up the {self.unit_name(state, unit)} in {self.zone(zone)}")

    def _naval_strategic_continue(self, result, parameters, state, nation) -> None:
        result.update(group="fleet", text="Sail on without picking up more")

    # Aircraft --------------------------------------------------------------------

    def _flight(self, result, parameters, state, text: str, *, group: str = "air") -> None:
        path = list(parameters.get("path") or ())
        destination = path[-1] if path else parameters.get("destination")
        result.update(group=group, unit=parameters.get("unit"), to=destination, zones=path,
                      text=text.format(zone=self.zone(destination)), detail=self.route(path))

    def _air_fly(self, result, parameters, state, nation) -> None:
        # The aircraft stays in the air where it arrives; landing is another action.
        self._flight(result, parameters, state, "Fly to {zone} without landing")
        result["secondary"] = True

    def _air_ground_attack(self, result, parameters, state, nation) -> None:
        self._flight(result, parameters, state, "Attack {zone} from the air")
        result["attacks"] = result["to"]

    def _air_support(self, result, parameters, state, nation) -> None:
        self._flight(result, parameters, state, "Support the battle in {zone}")

    def _air_assault(self, result, parameters, state, nation) -> None:
        self._flight(result, parameters, state, "Drop the airborne troops into {zone}")
        result["attacks"] = result["to"]

    def _air_escort(self, result, parameters, state, nation) -> None:
        self._flight(result, parameters, state, "Escort the bombing mission over {zone}")

    def _air_screen_continue(self, result, parameters, state, nation) -> None:
        self._flight(result, parameters, state, "Fight the enemy fighters, then fly on to {zone}")

    def _air_blitz(self, result, parameters, state, nation) -> None:
        self._flight(result, parameters, state, "Follow the armour's blitz to {zone}")

    def _air_rocket_attack(self, result, parameters, state, nation) -> None:
        self._generic(result, parameters, state, nation)
        result.update(group="air", text=f"Rocket strike on {self.zone(result['to'])}" if result["to"]
                      else "Rocket strike")

    def _air_artillery_city_bomb(self, result, parameters, state, nation) -> None:
        self._generic(result, parameters, state, nation)
        result.update(group="land", detail="",
                      text=f"Bombard the city of {self.zone(result['to'])}" if result["to"] else "Bombard the city")

    def _air_start_patrol(self, result, parameters, state, nation) -> None:
        self._flight(result, parameters, state, "Patrol over {zone}")

    def _air_end_patrol(self, result, parameters, state, nation) -> None:
        destination = parameters.get("destination")
        path = list(parameters.get("path") or ())
        self._landing(result, parameters, state, destination, "End the patrol and land")
        result.update(zones=path, detail=self.route(path))

    def _landing(self, result, parameters, state, destination, verb: str) -> None:
        carrier = self.unit(state, destination)
        if carrier is not None:
            zone, where = carrier.get("zone"), f"on the {self.unit_type(carrier.get('type'))} in " \
                                               f"{self.zone(carrier.get('zone'))}"
            result["units"] = [destination]
        else:
            zone, where = destination, f"in {self.zone(destination)}"
        result.update(group="air", unit=parameters.get("unit"), to=zone, text=f"{verb} {where}")

    def _air_land_noncombat(self, result, parameters, state, nation) -> None:
        self._landing(result, parameters, state, parameters.get("destination"), "Land")

    def _air_land(self, result, parameters, state, nation) -> None:
        self._landing(result, parameters, state, parameters.get("destination"), "Land")

    def _naval_carrier_land(self, result, parameters, state, nation) -> None:
        self._landing(result, parameters, state, parameters.get("destination") or parameters.get("zone"), "Land")

    def _air_failed_landing(self, result, parameters, state, nation) -> None:
        unit = parameters.get("unit")
        text = "Give up this aircraft: it has nowhere to land"
        result.update(group="air", unit=unit, text=text,
                      confirm=f"Give up the {self.unit_name(state, unit)}? It is removed from the game.")

    def _air_bomb(self, result, parameters, state, nation) -> None:
        target, what = parameters.get("target"), parameters.get("kind")
        if what == "facility":
            aim = self.facility(target, state)
        elif what in ("project", "construction"):
            aim = f"the {self.project(state, target)[0]} under construction"
        elif what == "city":
            aim = "the city"
        elif what == "rail":
            aim = "a railroad"
        else:
            aim = self.value(state, target)
        path = list(parameters.get("path") or ())
        zone = path[-1] if path else None
        text = f"Bomb {aim}" + ("" if what == "facility" or zone is None else f" in {self.zone(zone)}")
        result.update(group="air", unit=parameters.get("unit"), to=zone, zones=path, text=text,
                      detail=self.route(path))

    def _naval_port_attack(self, result, parameters, state, nation) -> None:
        facility = parameters.get("facility")
        path = list(parameters.get("path") or ())
        result.update(group="air", unit=parameters.get("unit"), to=self.facility_zone(facility, state), zones=path,
                      text=f"Attack the ships in port at {self.facility(facility, state)}", detail=self.route(path))

    def _naval_air_attack(self, result, parameters, state, nation) -> None:
        sea = parameters.get("sea")
        path = list(parameters.get("path") or ())
        result.update(group="air", unit=parameters.get("unit"), to=sea, zones=path,
                      text=f"Attack the ships in {self.zone(sea)}", detail=self.route(path))

    def _naval_patrol_attack(self, result, parameters, state, nation) -> None:
        unit = parameters.get("unit")
        zone = (self.unit(state, unit) or {}).get("zone")
        result.update(group="battle", to=zone, units=[unit],
                      text=f"Attack the {self.unit_name(state, unit, nation)} on patrol over {self.zone(zone)}")

    # Battles ---------------------------------------------------------------------

    def _in_battle(self, result, parameters, state, text: str, *, group: str = "battle") -> None:
        zone, place = self.battle_place(state, parameters.get("battle"))
        result.update(group=group, to=zone, text=text.format(place=place, zone=self.zone(zone)))

    def _sides(self, state, parameters) -> str:
        battle = self.battle(state, parameters.get("battle"))
        if not battle.get("attacker") or not battle.get("defender"):
            return ""
        return f"{self.the_nation(battle['attacker'])} attacks {self.the_nation(battle['defender'])}"

    def _land_begin_battle(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "Fight {place}")
        result["detail"] = self._sides(state, parameters)

    def _naval_begin_battle(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "Fight {place}")
        result["detail"] = self._sides(state, parameters)

    def _naval_begin_assault(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "Begin {place}")

    def _air_begin_bombing(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "Begin the bombing of {zone}")

    def _air_resume_bombing(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "Carry on the bombing of {zone}")

    def _land_progress_battle(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "Carry on {place}")

    def _naval_progress_battle(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "Carry on {place}")

    def _naval_finish_battle(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "Close {place}")

    def _land_continue_fighting(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "Fight another combat round in {zone}", group="retreat")

    def _naval_continue_fighting(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "Fight another combat round in {zone}", group="retreat")

    def _land_retreat_begin(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "Retreat from {zone}", group="retreat")

    def _naval_retreat_begin(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "Retreat from {zone}", group="retreat")

    def _retreat_unit(self, result, parameters, state, nation) -> None:
        zone = parameters.get("zone")
        result.update(group="retreat", unit=parameters.get("unit"), to=zone, text=f"Retreat to {self.zone(zone)}")

    _land_retreat_unit = _retreat_unit
    _naval_retreat_unit = _retreat_unit

    def _casualty(self, result, parameters, state, nation) -> None:
        unit = parameters.get("unit")
        record = self.unit(state, unit) or {}
        stack = self.stack(state, unit)
        name = stack[1] if stack else self.unit_name(state, unit)
        if record.get("owner") not in (None, nation):
            name += f" of {self.the_nation(record.get('owner'))}"
        zone, _place = self.battle_place(state, parameters.get("battle"))
        result.update(group="casualty", to=record.get("zone") or zone, units=[unit], item=unit,
                      text=f"The {name} takes the hit", detail="your targeted hit" if parameters.get("targeted") else "",
                      note=self.unit_values.get(record.get("type"), ""))

    _land_take_casualty = _casualty
    _naval_take_casualty = _casualty
    _naval_shore_casualty = _casualty
    _air_choose_casualty = _casualty

    def _accept(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "Accept the proposed casualties", group="casualty")

    def _dispute(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "Dispute the casualties: the dice decide", group="casualty")

    _land_casualty_accept = _accept
    _naval_casualty_accept = _accept
    _naval_shore_accept = _accept
    _land_casualty_dispute = _dispute
    _naval_casualty_dispute = _dispute
    _naval_shore_dispute = _dispute

    def _unit_choice(self, result, parameters, state, nation, text: str, *, group: str = "battle") -> None:
        unit = parameters.get("unit")
        zone, place = self.battle_place(state, parameters.get("battle"))
        result.update(group=group, to=zone, units=[unit], item=unit,
                      text=text.format(unit=self.unit_name(state, unit, nation), place=place, zone=self.zone(zone)))

    def _air_defend(self, result, parameters, state, nation) -> None:
        self._unit_choice(result, parameters, state, nation, "The {unit} takes part in {place}")

    def _air_ground(self, result, parameters, state, nation) -> None:
        self._unit_choice(result, parameters, state, nation, "The {unit} stays on the ground")

    def _air_scramble(self, result, parameters, state, nation) -> None:
        self._unit_choice(result, parameters, state, nation, "Scramble the {unit} into {place}")

    def _air_decline_scramble(self, result, parameters, state, nation) -> None:
        self._unit_choice(result, parameters, state, nation, "The {unit} does not scramble")

    def _naval_scramble(self, result, parameters, state, nation) -> None:
        self._unit_choice(result, parameters, state, nation, "Scramble the {unit} into {place}")

    def _naval_decline_scramble(self, result, parameters, state, nation) -> None:
        self._unit_choice(result, parameters, state, nation, "The {unit} does not scramble")

    def _air_intercept(self, result, parameters, state, nation) -> None:
        self._unit_choice(result, parameters, state, nation, "Intercept the bombers with the {unit}")

    def _air_decline_intercept(self, result, parameters, state, nation) -> None:
        self._unit_choice(result, parameters, state, nation, "The {unit} does not intercept"
                          if parameters.get("unit") else "Do not intercept")

    def _naval_sub_protected(self, result, parameters, state, nation) -> None:
        self._unit_choice(result, parameters, state, nation, "The {unit} takes part, protected by the surface ships")

    def _naval_sub_unprotected(self, result, parameters, state, nation) -> None:
        self._unit_choice(result, parameters, state, nation, "The {unit} takes part without protection")

    def _naval_sub_decline(self, result, parameters, state, nation) -> None:
        self._unit_choice(result, parameters, state, nation, "The {unit} stays out of {place}")

    def _naval_patrol_engage(self, result, parameters, state, nation) -> None:
        self._unit_choice(result, parameters, state, nation, "The {unit} on patrol takes part in {place}")

    def _naval_patrol_decline(self, result, parameters, state, nation) -> None:
        self._unit_choice(result, parameters, state, nation, "The {unit} on patrol stays out of {place}")

    def _naval_pair_destroyer(self, result, parameters, state, nation) -> None:
        self._unit_choice(result, parameters, state, nation, "Pair the {unit} with the patrol aircraft")

    def _naval_decline_pair(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "Pair no destroyer")

    def _naval_select_bombardment(self, result, parameters, state, nation) -> None:
        self._unit_choice(result, parameters, state, nation, "The {unit} bombards the shore")

    def _naval_finish_shore_selection(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "No more ships bombard: begin {place}")

    def _naval_discover_raider(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "Roll to find the raider")

    def _naval_ignore_raider(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "Ignore the raider")

    def _naval_raider_slip(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "The raider slips away")

    def _naval_raider_stay(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "The raider stays")

    def _naval_evacuate_port(self, result, parameters, state, nation) -> None:
        self._generic(result, parameters, state, nation)
        result.update(group="sea", detail="", text="Put to sea from the damaged port"
                      + (f" into {self.zone(result['to'])}" if result["to"] else ""))

    def _naval_decline_evacuation(self, result, parameters, state, nation) -> None:
        self._generic(result, parameters, state, nation)
        result.update(group="sea", detail="", text="Stay in the damaged port")

    def _naval_finish_evacuation(self, result, parameters, state, nation) -> None:
        result.update(group="sea", text="No more ships leave the port")

    def _land_pair_artillery(self, result, parameters, state, nation) -> None:
        artillery, companion = parameters.get("artillery"), parameters.get("companion")
        zone, _place = self.battle_place(state, parameters.get("battle"))
        result.update(group="battle", to=zone, units=[artillery, companion],
                      text=f"The {self.unit_name(state, artillery, nation)} supports the "
                           f"{self.unit_name(state, companion, nation)}")

    def _land_pair_blitz(self, result, parameters, state, nation) -> None:
        self._generic(result, parameters, state, nation)
        result.update(group="battle", text="Pair a companion with the armour for its blitz")

    def _land_finish_blitz_pairing(self, result, parameters, state, nation) -> None:
        self._in_battle(result, parameters, state, "No more companions for the blitz")

    def _air_choose_rail_border(self, result, parameters, state, nation) -> None:
        neighbor = parameters.get("neighbor")
        zone, _place = self.battle_place(state, parameters.get("battle"))
        result.update(group="battle", to=neighbor, zones=[zone] if zone else [],
                      text=f"Damage the railroad from {self.zone(zone)} to {self.zone(neighbor)}")

    def _air_choose_technology_loss(self, result, parameters, state, nation) -> None:
        technology = parameters.get("technology")
        result.update(group="battle", text=f"The defender loses its progress on "
                                           f"{self.technology_names.get(technology, words(technology))}")

    # Economy ---------------------------------------------------------------------

    def _purchase_parts(self, parameters) -> tuple[Mapping[str, Any], str, str]:
        row = self.rows.get(parameters.get("row"), {})
        kind = row.get("type")
        name = self.unit_type(kind) if kind else words(parameters.get("row"))
        cost = self.cost_text(self.payments(row, parameters.get("price")))
        if parameters.get("price") not in (None, "printed", "improved_construction_discount"):
            cost += f", {words(parameters['price']).lower()}"
        return row, name, cost

    def _economy_purchase(self, result, parameters, state, nation) -> None:
        row, name, cost = self._purchase_parts(parameters)
        kind = row.get("type")
        if row.get("kind") == "upgrade":
            group = "buy_upgrade"
            source = a(self.unit_type(row["upgrades_from"])) if row.get("upgrades_from") else "a unit"
            name = f"Upgrade {source} to {name}"
        elif kind in self.facility_names:
            group = "buy_facility"
        else:
            group = {"land": "buy_land", "air": "buy_air", "sea": "buy_sea"}[self.domain(kind)]
        zone, border, second = parameters.get("zone"), parameters.get("border"), parameters.get("border2")
        label = f"{name} · {cost}" if cost else name
        if zone is None:
            # Bought for no place: it goes to a factory or a shipyard in Place Units.
            sites = self.production_sites(state, nation, row)
            result.update(group=group, text=f"Buy: {label}", note=self.unit_values.get(kind, ""), sites=sites,
                          zones=sites)
            # For a table of purchases: what is bought, its payments, and its printed values one by one.
            result["purchase"] = {"name": name, "payments": self.payments(row, parameters.get("price")),
                                  "stats": self.unit_stats.get(kind, {})}
            return
        borders = [self.zone(item) for item in (border, second) if item]
        detail = ""
        if borders:
            detail = (f"to {borders[0]}" if kind == "railroad" else "facing " + listed(borders))
        result.update(group=group, subject=f"buy|{parameters.get('row')}|{parameters.get('price')}",
                      subject_label=f"Buy: {label}", to=zone, zones=[item for item in (border, second) if item],
                      text=f"in {self.zone(zone)}", detail=detail)

    def _economy_request_rail(self, result, parameters, state, nation) -> None:
        _row, _name, cost = self._purchase_parts(parameters)
        zone, border = parameters.get("zone"), parameters.get("border")
        holder = ((state.get("territories") or {}).get(border) or {}).get("possessor")
        ask = f"Ask {self.the_nation(holder)} for leave to build" if holder else "Ask leave to build"
        result.update(group="rail", to=border, zones=[zone] if zone else [],
                      text=f"{ask} a railroad from {self.zone(zone)} into {self.zone(border)}",
                      detail=f"{cost} if allowed" if cost else "")

    def _economy_approve_rail(self, result, parameters, state, nation) -> None:
        result.update(group="rail", text="Allow the railroad")

    def _economy_decline_rail(self, result, parameters, state, nation) -> None:
        result.update(group="rail", text="Refuse the railroad")

    def _economy_advance(self, result, parameters, state, nation) -> None:
        name, record = self.project(state, parameters.get("project"))
        remaining = [int(cost) for cost in record.get("remaining_payments") or ()]
        detail = ""
        if remaining:
            detail = f"{remaining[0]} IPP" + (f", then {len(remaining) - 1} more "
                                              f"payment{'s' if len(remaining) > 2 else ''}" if len(remaining) > 1
                                              else ", the last payment")
        sites = self.production_sites(state, nation, self.project_row(state, record))
        upgrade = self.upgrade(state, record)
        what = f"upgrade of {a(upgrade[0])} to {upgrade[1]}" if upgrade else name
        result.update(group="construction", text=f"Pay the next stage of the {what}", detail=detail,
                      item=parameters.get("project"), sites=sites, zones=sites)

    def _economy_repair(self, result, parameters, state, nation) -> None:
        target, damage, endpoint = parameters.get("target"), parameters.get("damage"), parameters.get("endpoint")
        rail = (state.get("rails") or {}).get(target)
        if rail is not None:
            other = rail.get("endpoint_b") if rail.get("endpoint_a") == endpoint else rail.get("endpoint_a")
            what, zone = f"the railroad from {self.zone(endpoint)} to {self.zone(other)}", endpoint
        elif self.unit(state, target) is not None:
            unit = self.unit(state, target)
            what, zone = f"the {self.unit_name(state, target, nation)}", unit.get("zone")
            if parameters.get("facility"):
                what += f" at {self.facility(parameters['facility'], state)}"
        elif target in self.nodes:
            what, zone = f"the city of {self.zone(target)}", target
        else:
            what, zone = self.facility(target, state), self.facility_zone(target, state)
        cost = f"{damage} IPP" if damage and self.unit(state, target) is None else ("free" if damage else "")
        result.update(group="repair", to=zone, text=f"Repair {what}", detail=cost)

    def _economy_research(self, result, parameters, state, nation) -> None:
        technology, facility = parameters.get("technology"), parameters.get("facility")
        stage = (((state.get("nations") or {}).get(nation) or {}).get("technology_stages") or {}).get(technology)
        name = self.technology_names.get(technology, words(technology))
        result.update(group="research", text=f"Research {name}" + (f" (stage {stage} of 4 reached)" if stage else ""),
                      detail=f"at {self.facility(facility, state)}", units=[])
        result["site"] = facility
        # The engine passes the stage when the twelve-sided die shows at most the technology's number for the
        # stage it is at (`applyEconomyChance` in src/economy.cpp).
        thresholds = self.technology_thresholds.get(technology) or []
        if int(stage or 0) < len(thresholds):
            number = int(thresholds[int(stage or 0)])
            result["note"] = f"passes the stage on a roll of 1 to {number}: {number} chances in 12"
        result["about"] = self.technology_effects.get(technology, "")

    def _economy_finish_research(self, result, parameters, state, nation) -> None:
        result.update(group="research", text="Finish research and go on to purchases")

    def _economy_place(self, result, parameters, state, nation) -> None:
        name, record = self.project(state, parameters.get("project"))
        zone, target, facility = parameters.get("zone"), parameters.get("target"), parameters.get("facility")
        result.update(group="place", subject=f"place|{record.get('type')}|{record.get('owner')}",
                      subject_label=f"Place: {name}", item=parameters.get("project"))
        if target is not None:
            # An upgrade is no new piece: it replaces the unit or facility it is placed on.
            upgrade = self.upgrade(state, record)
            title = f"{upgrade[0]} to {upgrade[1]}" if upgrade else f"to {name}"
            result.update(subject=f"upgrade|{title}|{record.get('owner')}", subject_label=f"Upgrade: {title}")
            unit = self.unit(state, target)
            if unit is not None:
                result.update(to=unit.get("zone"), units=[target],
                              text=f"the {self.unit_name(state, target, nation)} in {self.zone(unit.get('zone'))}")
            else:
                result.update(to=self.facility_zone(target, state), text=self.facility(target, state))
        elif facility is not None:
            yard = self.facility(facility, state)
            if parameters.get("in_port"):
                result.update(to=self.facility_zone(facility, state), text=f"in port at {yard}")
            elif self.is_sea(zone):
                result.update(to=zone, zones=[self.facility_zone(facility, state) or zone],
                              text=f"at sea in {self.zone(zone)}", detail=f"built at {yard}")
            else:
                record = (state.get("facilities") or {}).get(facility) or {}
                result.update(to=zone, text=f"in {self.zone(zone)}",
                              detail=f"at its {self.facility_names.get(record.get('type'), 'factory')}")
        else:
            result.update(to=zone, text=f"in {self.zone(zone)}")
            border = [self.zone(parameters[key]) for key in ("border", "border2") if parameters.get(key)]
            if border:
                result["detail"] = "facing " + listed(border)

    def _economy_lease_declare(self, result, parameters, state, nation) -> None:
        name, _record = self.project(state, parameters.get("project"))
        result.update(group="lease", text=f"Give the {name} to {self.the_nation(parameters.get('recipient'))}")

    def _economy_lease_upgrade(self, result, parameters, state, nation) -> None:
        result.update(group="lease",
                      text=f"Pay for a militia upgrade for {self.the_nation(parameters.get('recipient'))}")

    def _economy_lease_repair(self, result, parameters, state, nation) -> None:
        target = parameters.get("target") or parameters.get("facility")
        result.update(group="lease", to=self.facility_zone(target, state),
                      text=f"Pay for the repair of {self.facility(target, state)}")

    def _economy_lease_deliver(self, result, parameters, state, nation) -> None:
        name, _record = self.project(state, parameters.get("project"))
        zone = parameters.get("zone")
        result.update(group="lease", subject=f"deliver|{parameters.get('project')}",
                      subject_label=f"Deliver the lend-lease {name}", to=zone, text=f"to {self.zone(zone)}")

    def _economy_lease_place(self, result, parameters, state, nation) -> None:
        self._generic(result, parameters, state, nation)
        result.update(group="lease", text="Place the lend-lease gift"
                      + (f" in {self.zone(result['to'])}" if result["to"] else ""))


# A short name for each kind of decision.
TITLES = {
    **PHASES,
    "declaration_offer": "Declare war?",
    "politics_declaration_priority": "Declare war first?",
    "politics_evolution": "Choose a capital",
    "politics_chinese_liberation": "Keep or give away captured land",
    "politics_neutral_relocation": "Move units out of captured land",
    "truce_offer_decision": "Offer the Chinese Truce?",
    "truce_response_decision": "Accept the Chinese Truce?",
    "land_casualty": "Choose a casualty",
    "naval_casualty": "Choose a casualty",
    "naval_shore_casualty": "Choose a casualty",
    "air_casualty": "Choose a casualty",
    "land_casualty_consent": "Agree on casualties",
    "naval_casualty_consent": "Agree on casualties",
    "naval_shore_consent": "Agree on casualties",
    "land_retreat_or_continue": "Fight on or retreat",
    "naval_retreat_or_continue": "Fight on or retreat",
    "land_retreat_destination": "Where to retreat",
    "naval_retreat_destination": "Where to retreat",
    "land_artillery_pairing": "Pair artillery",
    "land_blitz_pairing": "Companions for the blitz",
    "air_ground_or_defend": "Aircraft: take part or stay down",
    "air_scramble": "Scramble aircraft?",
    "naval_scramble": "Scramble aircraft?",
    "air_interception": "Intercept the bombers?",
    "air_interception_choices": "Intercept the bombers?",
    "air_landing": "Land the aircraft",
    "naval_carrier_landing": "Land the aircraft",
    "air_rail_border": "Which railroad to bomb",
    "naval_force_selection": "Fleet order",
    "naval_movement_reaction": "Ships are passing",
    "naval_screening_force": "Screening force",
    "naval_screening_continuation": "Sail on or stop",
    "naval_entry_intent": "Ships of a nation at peace",
    "naval_entry_response": "Ships of a nation at peace",
    "naval_submarine_participation": "Submarine: take part or stay out",
    "naval_patrol_participation": "Patrol aircraft: take part or stay out",
    "naval_destroyer_pairing": "Pair a destroyer",
    "naval_shore_selection": "Shore bombardment",
    "naval_strategic_pickup": "Pick up units on the way",
    "naval_port_evacuation": "Leave the damaged port",
    "naval_raider_discovery": "A raider",
    "naval_raider_slip_choice": "A raider",
    "economy_rail_permission": "Allow a railroad?",
    "recruitment_choice": "Recruitment",
}


def decision_prompt(kind: str) -> str:
    """What a person is asked at a decision of this kind."""
    return PROMPTS.get(kind, f"{words(kind)}: choose one of the legal actions.")


def decision_title(kind: str) -> str:
    """A short name for a decision of this kind."""
    return TITLES.get(kind, words(kind))
