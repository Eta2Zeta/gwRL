import json
from copy import deepcopy
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUTPUT = ROOT / "game_content/maps/gw36_manual_map.json"

DEFAULT_EDGE = {
    "neighbor_id": None,
    # One terrain is a string; combined crossing terrains are a list of strings.
    "border_terrain": "normal",
    "passable": True,
    # Reciprocal river-route connectivity, independent of combat penalties.
    "has_river": False,
    # Directional crossing on the path to the destination roundel.
    "river_crossing": False,
    "railway_connection": False,
    "gauge_change": False,
    "naval_facilities": [],
    "naval_facility_ids": [],
    "port_or_dock_connection": False,
    "canal_or_strait": None,
    "narrow_crossing": False,
    "narrow_crossings": 0,
    "special_fortification": None,
}

DEFAULT_NODE = {
    "id": None,
    "name": None,
    "type": "land",
    "terrain": "normal",
    "ipp_value": None,
    "original_owner": "Neutral",
    "current_owner": None,
    "is_city": False,
    "is_capital": False,
    "is_victory_city": False,
    "node_facilities": [],
    "node_facility_ids": [],
    "neighbors": [],
}

# Rulebook (13.2.2-13.2.5) facility types that can sit on a land-sea boundary.
NAVAL_FACILITY_TYPES = [
    "minor_port",
    "major_port",
    "minor_dockyard",
    "major_dockyard",
    "minor_shipyard",
    "major_shipyard",
    "seaplane_base",
    "submarine_base",
]
NAVAL_FACILITY_TYPE_SET = set(NAVAL_FACILITY_TYPES)
NAVAL_FACILITY_TYPE_ORDER = {name: idx for idx, name in enumerate(NAVAL_FACILITY_TYPES)}
NODE_FACILITY_TYPES = NAVAL_FACILITY_TYPES + ["airfield"]
NODE_FACILITY_TYPE_SET = set(NODE_FACILITY_TYPES)
NODE_FACILITY_TYPE_ORDER = {name: idx for idx, name in enumerate(NODE_FACILITY_TYPES)}


def normalize_naval_facility_types(facility_types):
    if not facility_types:
        return []
    if isinstance(facility_types, str):
        facility_types = [facility_types]

    normalized = []
    seen = set()
    for facility in facility_types:
        if facility is None:
            continue
        if not isinstance(facility, str):
            raise TypeError(f"Naval facility type must be a string, got {type(facility)!r}")

        key = facility.strip()
        if key not in NAVAL_FACILITY_TYPE_SET:
            raise ValueError(
                f"Unknown naval facility type '{facility}'. Valid types: {sorted(NAVAL_FACILITY_TYPE_SET)}"
            )
        if key not in seen:
            seen.add(key)
            normalized.append(key)

    normalized.sort(key=lambda name: NAVAL_FACILITY_TYPE_ORDER[name])
    return normalized


def normalize_node_facility_types(facility_types):
    if not facility_types:
        return []
    if isinstance(facility_types, str):
        facility_types = [facility_types]

    normalized = []
    seen = set()
    for facility in facility_types:
        if facility is None:
            continue
        if not isinstance(facility, str):
            raise TypeError(f"Node facility type must be a string, got {type(facility)!r}")

        key = facility.strip()
        if key not in NODE_FACILITY_TYPE_SET:
            raise ValueError(
                f"Unknown node facility type '{facility}'. Valid types: {sorted(NODE_FACILITY_TYPE_SET)}"
            )
        if key not in seen:
            seen.add(key)
            normalized.append(key)

    normalized.sort(key=lambda name: NODE_FACILITY_TYPE_ORDER[name])
    return normalized


def normalize_naval_facility_instances(facility_types, facility_ids, land_id):
    """Sort type/ID pairs together; two physical shipyards are not one type.

    Repeated types require explicit, distinct IDs. A shared physical facility
    exposed on two coast edges deliberately uses the same ID on those edges.
    """
    if isinstance(facility_types, str):
        facility_types = [facility_types]
    facility_types = list(facility_types or [])
    types = []
    for facility in facility_types:
        validated = normalize_naval_facility_types([facility])
        if len(validated) != 1:
            raise ValueError("Each naval facility instance needs a valid type")
        types.append(validated[0])
    if isinstance(facility_ids, str):
        facility_ids = [facility_ids]
    ids = list(facility_ids or [])
    if types and not ids:
        if len(types) != len(set(types)):
            raise ValueError("Repeated naval facility types require explicit distinct IDs")
        ids = [f"facility_{zone_name_part(land_id)}_{kind}" for kind in types]
    if len(types) != len(ids):
        raise ValueError("Naval facility types and IDs must have matching lengths")
    if any(not isinstance(value, str) or not value.strip() for value in ids):
        raise ValueError("Naval facility IDs must be nonempty strings")
    if len(ids) != len(set(ids)):
        raise ValueError("Duplicate naval facility IDs on one edge")
    pairs = sorted(zip(types, ids), key=lambda pair: NAVAL_FACILITY_TYPE_ORDER[pair[0]])
    return [kind for kind, _ in pairs], [identity for _, identity in pairs]


def add_node(nodes, node_id, **attrs):
    if node_id in nodes:
        raise ValueError(f"Duplicate node id: {node_id}")

    node = deepcopy(DEFAULT_NODE)
    node["id"] = node_id
    node.update(attrs)
    if node["current_owner"] is None:
        node["current_owner"] = node["original_owner"]
    node["id"] = node_id
    node["name"] = node.get("name") or node_id
    node_facilities = normalize_node_facility_types(node.get("node_facilities"))
    node_facility_ids = node.get("node_facility_ids") or []
    if isinstance(node_facility_ids, str):
        node_facility_ids = [node_facility_ids]
    else:
        node_facility_ids = list(node_facility_ids)
    if node_facilities and not node_facility_ids:
        node_part = zone_name_part(node_id)
        node_facility_ids = [f"facility_{node_part}_{facility}" for facility in node_facilities]
    if len(node_facility_ids) != len(node_facilities):
        raise ValueError(
            f"Node {node_id} node_facility_ids length ({len(node_facility_ids)}) "
            f"must match node_facilities length ({len(node_facilities)})."
        )
    node["node_facilities"] = node_facilities
    node["node_facility_ids"] = node_facility_ids
    node["neighbors"] = []
    nodes[node_id] = node
    return node


def find_edge(nodes, src, dst):
    node = nodes.get(src)
    if not node:
        return None
    for edge in node.get("neighbors", []):
        if edge["neighbor_id"] == dst:
            return edge
    return None


def zone_name_part(node_id):
    # Keep every geographic component: Somaliland and Egypt are not identities.
    return node_id.removeprefix("land_")


def set_edge(nodes, src, dst, **attrs):
    if src not in nodes or dst not in nodes:
        missing = [node_id for node_id in (src, dst) if node_id not in nodes]
        raise KeyError(f"Cannot set edge {src} -> {dst}; missing nodes: {missing}")

    node = nodes[src]
    for e in node["neighbors"]:
        if e["neighbor_id"] == dst:
            target = e
            break
    else:
        target = deepcopy(DEFAULT_EDGE)
        target["neighbor_id"] = dst
        node["neighbors"].append(target)

    for k, v in attrs.items():
        target[k] = v

    if not target["railway_connection"]:
        target["gauge_change"] = False

    naval_facilities = target.get("naval_facilities") or []
    if target.get("port_or_dock_connection") and not naval_facilities:
        naval_facilities = ["minor_port"]

    land_node = src if src.startswith("land_") else (dst if dst.startswith("land_") else src)
    naval_facilities, naval_facility_ids = normalize_naval_facility_instances(
        naval_facilities, target.get("naval_facility_ids"), land_node
    )

    target["naval_facilities"] = naval_facilities
    target["naval_facility_ids"] = naval_facility_ids
    target["port_or_dock_connection"] = bool(naval_facilities)

    narrow_crossings = target.get("narrow_crossings", 0)
    if isinstance(narrow_crossings, bool):
        narrow_crossings = int(narrow_crossings)
    elif isinstance(narrow_crossings, (int, float)):
        narrow_crossings = int(narrow_crossings)
    else:
        raise TypeError(f"Edge {src}->{dst} narrow_crossings must be numeric, got {type(narrow_crossings)!r}")
    if narrow_crossings < 0:
        raise ValueError(f"Edge {src}->{dst} narrow_crossings must be >= 0")
    if target.get("narrow_crossing") and narrow_crossings == 0:
        narrow_crossings = 1
    target["narrow_crossings"] = narrow_crossings
    target["narrow_crossing"] = bool(narrow_crossings > 0)

    return target


def link(nodes, a, b, **attrs):
    set_edge(nodes, a, b, **attrs)

    reverse_edge_attrs = dict(attrs)
    # An unreviewed reverse approach is unknown, never automatically normal/dry.
    if "border_terrain" in reverse_edge_attrs:
        reverse_edge_attrs["border_terrain"] = None
    if "river_crossing" in reverse_edge_attrs:
        reverse_edge_attrs["river_crossing"] = None
    set_edge(nodes, b, a, **reverse_edge_attrs)


def link_rail(
    nodes,
    a,
    b,
    border_terrain="normal",
    passable=True,
    river_crossing=False,
    has_river=False,
    confidence=0.78,
):
    link(
        nodes,
        a,
        b,
        border_terrain=border_terrain,
        passable=passable,
        has_river=has_river,
        river_crossing=river_crossing,
        railway_connection=True,
        gauge_change=False,
        authoring_confidence=confidence,
    )


def link_land(
    nodes,
    a,
    b,
    border_terrain="normal",
    passable=True,
    river_crossing=False,
    has_river=False,
    narrow_crossing=False,
    narrow_crossings=0,
    confidence=0.76,
):
    if narrow_crossing and narrow_crossings == 0:
        narrow_crossings = 1
    link(
        nodes,
        a,
        b,
        border_terrain=border_terrain,
        passable=passable,
        has_river=has_river,
        river_crossing=river_crossing,
        railway_connection=False,
        gauge_change=False,
        naval_facilities=[],
        naval_facility_ids=[],
        port_or_dock_connection=False,
        canal_or_strait=None,
        narrow_crossing=narrow_crossing,
        narrow_crossings=narrow_crossings,
        authoring_confidence=confidence,
    )


def link_land_sea(
    nodes,
    land,
    sea,
    port=False,
    naval_facilities=None,
    naval_facility_id=None,
    naval_facility_ids=None,
    railway_connection=False,
    passable=True,
    canal=None,
    narrow=False,
    narrow_crossings=0,
    confidence=0.76,
):
    if narrow and narrow_crossings == 0:
        narrow_crossings = 1
    if narrow_crossings > 0:
        narrow = True
    if naval_facilities is None:
        naval_facilities = ["minor_port"] if port else []
    if naval_facility_ids is None and naval_facility_id is not None:
        naval_facility_ids = [naval_facility_id]
    naval_facilities, naval_facility_ids = normalize_naval_facility_instances(
        naval_facilities, naval_facility_ids, land
    )

    link(
        nodes,
        land,
        sea,
        border_terrain="coast",
        passable=passable,
        has_river=False,
        river_crossing=False,
        railway_connection=railway_connection,
        gauge_change=False,
        naval_facilities=naval_facilities,
        naval_facility_ids=naval_facility_ids,
        port_or_dock_connection=bool(naval_facilities),
        canal_or_strait=canal,
        narrow_crossing=narrow,
        narrow_crossings=narrow_crossings,
        authoring_confidence=confidence,
    )


def build():
    doc = {
        "_meta": {
            "game": "Global War 1936 v4.3",
            "description": "LLM-manual map graph built tile-by-tile from divided region images and rulebook terrain/connection semantics.",
            "schema_notes": (
                "Nodes are land/sea tiles. City status (`is_city`) is separate from terrain. "
                "Each neighbor entry describes source -> neighbor. `border_terrain` is a string or a list "
                "of simultaneous first-round terrains, e.g. [\"desert\", \"mountain\"], from the reviewed destination row. "
                "`has_river` describes a river route; `river_crossing` is a directional combat crossing. "
                "`naval_facilities` and matching `naval_facility_ids` are paired physical instances. "
                "Repeated types with distinct IDs are separate facilities; the same ID on two coast edges "
                "is one shared facility. Intrinsic facilities use `node_facilities` / `node_facility_ids`. "
                "Reviewed direct land narrow crossings have `narrow_crossing`, printed unit capacity in "
                "the legacy-named `narrow_crossings`, and `narrow_crossing_sea_zones` for all blocking seas. "
                "They are constrained crossings under rule 1.9, not unrestricted land adjacency. "
                "`railway_connection` is a reciprocal boolean regardless of the number of drawn tracks; "
                "`gauge_change` remains separate. Rule 10.6.2 (p. 67) bombs all railroads on a border together. "
                "Damage is mutable game state, not encoded by the static rail presence flag."
            ),
            "build": {
                "method": "manual_llm_transcription",
                "coverage": "manual_global_pass_v2",
            },
            "warnings": [
                "This file is manually transcribed from the map image and is intended for iterative RL environment development.",
                "Some IPP and terrain assignments remain best-effort where small labels were visually ambiguous.",
                "Canadian map-edge adjacency Mackenzie-Keewatin and Alberta-Saskatchewan-Manitoba is user-approved; the existing Alberta-Manitoba railway remains unverified. Other Canadian seam links and Ottawa ordinary sea adjacency remain unaudited.",
                "Alaska, Southeast Alaska, New England, and P1 were added as endpoints for the Canadian audit; their remaining non-Canadian connections are not fully transcribed.",
                "The China theatre audit retains unresolved Kobdo-Novosibirsk adjacency, southern Sinkiang/Himalayan contacts, and Tannu Tuva identity/home-country membership. Sinkiang-to-Eastern Kazakhstan river_crossing remains an unverified false default.",
                "Bengal and Turkestan were added as endpoints for the China audit; their non-China connections are not fully transcribed. Annam-Tonkin-to-Kwangtung jungle+mountain entry is an image interpretation, not an official edge ruling.",
                "P18 and P26 were added only as P16 boundary endpoints; their other connections are not audited. South Sakhalin and Kurile node identity/terrain remain unaudited despite their reviewed narrow crossings to Hokkaido.",
                "On reviewed direct land crossings, narrow_crossings is the printed unit capacity (legacy field name), not a count of crossings. narrow_crossing_sea_zones lists the seas that can block that crossing. Unaudited legacy coast/sea narrow flags are not sufficient movement rules.",
                "Naval facility type/ID arrays are paired instances, not sets of types: Honshu has two separate major_shipyard IDs on P15. Count shared physical IDs only once across access edges.",
            ],
        },
        "nodes": {},
    }

    nodes = {}

    # Europe sea zones
    sea_nodes = [
        ("sea_a6", "Norwegian Sea"),
        ("sea_a7", "North Atlantic Approaches"),
        ("sea_a10", "Skagerrak"),
        ("sea_a11", "Kattegat"),
        ("sea_a12", "Baltic Sea"),
        ("sea_a13", "Gulf of Bothnia"),
        ("sea_a14", "Baltic East"),
        ("sea_a20", "Celtic Sea"),
        ("sea_a21", "Irish Sea"),
        ("sea_a22", "Bay of Biscay"),
        ("sea_a23", "English Channel"),
        ("sea_a28", "Western Mediterranean Approaches"),
        ("sea_a29", "Mid-Atlantic East"),
        ("sea_a44", "Strait of Gibraltar (Atlantic)"),
        ("sea_m1", "North Western Mediterranean"),
        ("sea_m2", "Western Mediterranean"),
        ("sea_m3", "Tyrrhenian Sea"),
        ("sea_m4", "Central Mediterranean Sea"),
        ("sea_m5", "Adriatic Sea"),
        ("sea_m6", "Ionian Sea"),
        ("sea_m7", "Aegean Sea"),
        ("sea_m8", "Eastern Mediterranean"),
        ("sea_m9", "Eastern Mediterranean"),
        ("sea_m10", "Western Black Sea"),
        ("sea_m11", "Eastern Black Sea"),
        ("sea_m12", "Caspian Sea"),
        ("sea_i1", "Mozambique Channel"),
        ("sea_i2", "Sea Zone I2"),
        ("sea_i3", "Red Sea"),
        ("sea_i4", "Gulf of Aden"),
        ("sea_i5", "Red Sea South"),
        ("sea_i6", "Strait of Hormuz"),
        ("sea_i7", "Arabian Sea"),
        ("sea_i8", "Sea Zone I8"),
        ("sea_i9", "Sea Zone I9"),
        ("sea_i10", "Sea Zone I10"),
        ("sea_i11", "Bay of Bengal"),
        ("sea_i12", "Sea Zone I12"),
        ("sea_i13", "Sea Zone I13"),
        ("sea_i14", "Sea Zone I14"),
        ("sea_a1", "Hudson Bay"),
        ("sea_a2", "Baffin Bay"),
        ("sea_a15", "Labrador Sea North"),
        ("sea_a18", "Labrador Sea South"),
        ("sea_a19", "North Atlantic North-West"),
        ("sea_a24", "Great Lakes Sea Zone"),
        ("sea_a25", "North Atlantic West"),
        ("sea_a26", "North Atlantic Central West"),
        ("sea_a31", "Bermuda Approaches"),
        ("sea_a33", "Western Atlantic Trade Lanes"),
        ("sea_a35", "Central Atlantic West"),
        ("sea_a36", "Caribbean Sea North"),
        ("sea_a38", "Central Atlantic Equatorial"),
        ("sea_a39", "South Atlantic North"),
        ("sea_a40", "South Atlantic South"),
        ("sea_p5", "Gulf of Alaska"),
        ("sea_p6", "North-East Pacific"),
        ("sea_p1", "Sea Zone P1"),
        ("sea_p11", "North Pacific West"),
        ("sea_p12", "North Pacific Central"),
        ("sea_p13", "North Pacific East"),
        ("sea_p24", "North Pacific South-Central"),
        ("sea_p25", "North Pacific South-East"),
        ("sea_p28", "Pacific Off California"),
        ("sea_p30", "Eastern Pacific Tropical North"),
        ("sea_p31", "Eastern Pacific Tropical East"),
        ("sea_p2", "Sea of Okhotsk"),
        ("sea_p3", "Sea Zone P3"),
        ("sea_p7", "Sea of Japan"),
        ("sea_p8", "Kurile Sea"),
        ("sea_p9", "Sea Zone P9"),
        ("sea_p10", "Sea Zone P10"),
        ("sea_p14", "Yellow Sea"),
        ("sea_p15", "Sea of Japan"),
        ("sea_p16", "Sea Zone P16"),
        ("sea_p17", "Sea Zone P17"),
        ("sea_p18", "Sea Zone P18"),
        ("sea_p26", "Sea Zone P26"),
        ("sea_p32", "East China Sea"),
        ("sea_p33", "Sea Zone P33"),
        ("sea_p34", "Western Pacific Central"),
        ("sea_p35", "Sea Zone P35"),
        ("sea_p36", "Central Pacific"),
        ("sea_p41", "South China Sea"),
        ("sea_p42", "Sea Zone P42"),
        ("sea_p43", "Mariana Sea"),
        ("sea_p44", "Sea Zone P44"),
        ("sea_p45", "Sea Zone P45"),
        ("sea_p46", "Sea Zone P46"),
        ("sea_p47", "Sea Zone P47"),
        ("sea_p50", "Sea Zone P50"),
        ("sea_p51", "Sea Zone P51"),
        ("sea_p52", "Philippine Sea South"),
        ("sea_p53", "Sea Zone P53"),
        ("sea_p54", "Sea Zone P54"),
        ("sea_p59", "Java Sea"),
        ("sea_p60", "Celebes Sea"),
        ("sea_p61", "Arafura Sea"),
        ("sea_p62", "Coral Sea"),
        ("sea_p63", "Bismarck Sea"),
        ("sea_p64", "Solomon Sea"),
        ("sea_p65", "Southwest Pacific"),
        ("sea_p68", "Tasman Sea"),
        ("sea_p69", "New Zealand Approaches"),
    ]
    for sid, name in sea_nodes:
        add_node(
            nodes,
            sid,
            name=name,
            type="sea",
            terrain="sea",
            ipp_value=None,
            original_owner="Neutral",
        )

    # Europe land nodes (manual from region images)
    land_nodes = [
        ("land_neu_netherlands", "Netherlands", "normal", 2, "Netherlands", False, False),
        ("land_neu_belgium", "Belgium", "normal", 2, "Belgium", False, False),
        ("land_ger_western_germany", "Western Germany", "normal", 4, "Germany", False, False),
        ("land_ger_eastern_germany", "Eastern Germany", "normal", 2, "Germany", False, False),
        ("land_ger_bavaria", "Bavaria", "normal", 3, "Germany", False, False),
        ("land_ger_berlin", "Berlin", "city", 8, "Germany", True, True),
        ("land_fra_normandy", "Normandy", "normal", 1, "France", False, False),
        ("land_fra_picardy", "Picardy", "normal", 2, "France", False, False),
        ("land_fra_paris", "Paris", "city", 3, "France", True, True),
        ("land_fra_aquitaine", "Aquitaine", "normal", 1, "France", False, False),
        ("land_fra_southern_france", "Southern France", "normal", 2, "France", False, False),
        ("land_fra_alsace_lorraine", "Alsace-Lorraine", "normal", 2, "France", False, False),
        ("land_gbr_scotland", "Scotland", "mountain_border", 2, "United Kingdom", False, False),
        ("land_gbr_northern_england", "Northern England", "normal", 3, "United Kingdom", False, False),
        ("land_gbr_southern_england", "Southern England", "normal", 2, "United Kingdom", False, False),
        ("land_gbr_london", "London", "city", 3, "United Kingdom", True, True),
        ("land_ireland", "Ireland", "normal", 2, "Ireland", False, False),
        ("land_ita_northern_italy", "Northern Italy", "normal", 4, "Italy", False, False),
        ("land_ita_lazio", "Lazio", "normal", 1, "Italy", False, False),
        ("land_ita_rome", "Rome", "city", 2, "Italy", True, True),
        ("land_ita_southern_italy", "Southern Italy", "normal", 2, "Italy", False, False),
        ("land_denmark", "Denmark", "normal", 1, "Denmark", True, True),
        ("land_nor_southern_norway", "Southern Norway", "mountain", 1, "Norway", False, False),
        ("land_nor_trondelag", "Trondelag", "mountain", 1, "Norway", False, False),
        ("land_swe_norrland", "Norrland", "normal", 2, "Sweden", False, False),
        ("land_swe_gotaland", "Gotaland", "normal", 1, "Sweden", False, False),
        ("land_fin_lapland", "Lapland", "tundra", 1, "Finland", False, False),
        ("land_fin_southern_finland", "Southern Finland", "forest", 1, "Finland", True, True),
        ("land_fin_viipuri_province", "Viipuri Province", "forest", 1, "Finland", False, False),
        ("land_estonia", "Estonia", "normal", 1, "Estonia", False, False),
        ("land_latvia", "Latvia", "normal", 1, "Latvia", False, False),
        ("land_lithuania", "Lithuania", "normal", 1, "Lithuania", False, False),
        ("land_ger_konigsberg", "Konigsberg", "normal", 1, "Germany", False, False),
        ("land_pol_west_poland", "West Poland", "normal", 1, "Poland", False, False),
        ("land_pol_podlachia", "Podlachia", "normal", 1, "Poland", False, False),
        ("land_pol_lubelskie", "Lubelskie", "normal", 1, "Poland", False, False),
        ("land_pol_warsaw", "Warsaw", "city", 1, "Poland", True, True),
        ("land_pol_dolnoslaskie", "Dolnoslaskie", "normal", 1, "Poland", False, False),
        ("land_pol_east_poland", "East Poland", "normal", 1, "Poland", False, False),
        ("land_cze_bohemia", "Bohemia", "normal", 1, "Czechoslovakia", False, False),
        ("land_cze_slovakia", "Slovakia", "mountain", 1, "Czechoslovakia", False, False),
        ("land_aut_austria", "Austria", "mountain", 2, "Austria", True, False),
        ("land_hun_hungary", "Hungary", "normal", 2, "Hungary", True, False),
        ("land_rom_central_romania", "Central Romania", "mountain", 2, "Romania", False, False),
        ("land_rom_bessarabia", "Bessarabia", "normal", 1, "Romania", False, False),
        ("land_bulgaria", "Bulgaria", "normal", 1, "Bulgaria", True, False),
        ("land_yug_western_yugoslavia", "Western Yugoslavia", "mountain", 2, "Yugoslavia", False, False),
        ("land_yug_eastern_yugoslavia", "Eastern Yugoslavia", "mountain", 1, "Yugoslavia", True, False),
        ("land_albania", "Albania", "mountain", 1, "Albania", False, False),
        ("land_gre_macedonia", "Macedonia", "mountain", 1, "Greece", False, False),
        ("land_gre_thessaly", "Thessaly", "mountain", 1, "Greece", False, False),
        ("land_ita_sardinia", "Sardinia", "mountain", 1, "Italy", False, False),
        ("land_fra_corsica", "Corsica", "mountain", 1, "France", False, False),
        ("land_switzerland", "Switzerland", "mountain", 1, "Switzerland", False, False),
        ("land_esp_basque_country", "Basque Country", "mountain", 1, "Spain", False, False),
        ("land_esp_catalonia", "Catalonia", "mountain", 1, "Spain", False, False),
        ("land_esp_galicia_and_leon", "Galicia and Leon", "normal", 1, "Spain", False, False),
        ("land_portugal", "Portugal", "normal", 1, "Portugal", False, False),
        ("land_esp_madrid", "Madrid", "city", 1, "Nationalist Spain", False, False),
        ("land_esp_western_andalucia", "Western Andalucia", "normal", 1, "Spain", False, False),
        ("land_esp_eastern_andalucia", "Eastern Andalucia", "mountain", 1, "Republican Spain", False, False),
        ("land_gibraltar", "Gibraltar", "mountain", 0, "United Kingdom", False, False),
        ("land_esp_balearic_islands", "Balearic Islands", "normal", 0, "Republican Spain", False, False),

        ("land_tur_istanbul", "Istanbul", "city", 2, "Turkey", True, True),
        ("land_tur_karadeniz", "Karadeniz", "mountain", 0, "Turkey", False, False),
        ("land_tur_ankara", "Ankara", "mountain", 1, "Turkey", True, False),
        ("land_tur_akdeniz", "Akdeniz", "mountain", 0, "Turkey", False, False),
        ("land_tur_eastern_anatolia", "Eastern Anatolia", "mountain", 1, "Turkey", False, False),
        ("land_azerbaijan", "Azerbaijan", "mountain", 1, "Azerbaijan", False, False),

        ("land_usr_kola", "Kola", "tundra", 1, "Soviet Union", False, False),
        ("land_usr_karelia", "Karelia", "forest", 2, "Soviet Union", False, False),
        ("land_usr_northern_russia", "Northern Russia", "tundra", 1, "Soviet Union", False, False),
        ("land_usr_yaroslavl", "Yaroslavl", "normal", 1, "Soviet Union", False, False),
        ("land_usr_western_russia", "Western Russia", "normal", 1, "Soviet Union", False, False),
        ("land_usr_leningrad", "Leningrad", "city", 2, "Soviet Union", False, True),
        ("land_usr_moscow", "Moscow", "city", 4, "Soviet Union", True, True),
        ("land_usr_stalingrad", "Stalingrad", "city", 1, "Soviet Union", False, True),
        ("land_usr_gorky", "Gorky", "normal", 1, "Soviet Union", False, False),
        ("land_usr_smolensk", "Smolensk", "normal", 1, "Soviet Union", False, False),
        ("land_usr_northern_belorussia", "Northern Belorussia", "normal", 1, "Soviet Union", False, False),
        ("land_usr_southern_belorussia", "Southern Belorussia", "normal", 1, "Soviet Union", False, False),
        ("land_usr_western_ukraine", "Western Ukraine", "normal", 1, "Soviet Union", False, False),
        ("land_usr_kiev", "Kiev", "city", 0, "Soviet Union", False, True),
        ("land_usr_eastern_ukraine", "Eastern Ukraine", "normal", 1, "Soviet Union", False, False),
        ("land_usr_southern_ukraine", "Southern Ukraine", "normal", 1, "Soviet Union", False, False),
        ("land_usr_taurida", "Taurida", "normal", 1, "Soviet Union", False, False),
        ("land_usr_crimea", "Crimea", "normal", 1, "Soviet Union", False, False),
        ("land_usr_donets_kuban", "Donets-Kuban", "normal", 1, "Soviet Union", False, False),
        ("land_usr_kalmytskaya", "Kalmytskaya", "normal", 0, "Soviet Union", False, False),
        ("land_usr_north_caucasia", "North-Caucasia", "mountain", 3, "Soviet Union", False, False),
        ("land_usr_transcaucasia", "Transcaucasia", "mountain", 5, "Soviet Union", False, False),
        ("land_usr_tula_lipetsk", "Tula-Lipetsk", "normal", 1, "Soviet Union", False, False),
        ("land_usr_orel_kursk", "Orel-Kursk", "normal", 2, "Soviet Union", False, False),
        ("land_usr_saratov", "Saratov", "normal", 3, "Soviet Union", False, False),
        ("land_usr_kaluga_oblast", "Kaluga Oblast", "normal", 0, "Soviet Union", False, False),

        ("land_syria", "Syria", "normal", 1, "Syria", False, False),
        ("land_northern_iraq", "Northern Iraq", "desert", 1, "Iraq", False, False),
        ("land_southern_iraq", "Southern Iraq", "desert", 1, "Iraq", True, False),
        ("land_transjordan", "Transjordan", "desert", 0, "Transjordan", False, False),
        ("land_kuwait", "Kuwait", "desert", 0, "Kuwait", False, False),
        ("land_iran_northern_iran", "Northern Iran", "mountain", 1, "Iran", False, False),
        ("land_iran_southern_iran", "Southern Iran", "mountain", 2, "Iran", False, False),
        ("land_afghanistan", "Afghanistan", "mountain", 0, "Afghanistan", False, False),
        ("land_kashmir", "Kashmir", "mountain", 0, "Kashmir", False, False),
        ("land_tibet", "Tibet", "mountain", 0, "Tibet", False, False),
        ("land_nepal", "Nepal", "mountain", 0, "Nepal", False, False),
        ("land_india_punjab", "Punjab", "normal", 0, "FEC", False, False),
        ("land_india_delhi", "Delhi", "city", 1, "FEC", False, False),
        ("land_india_maharashtra", "Maharashtra", "normal", 1, "FEC", False, False),
        ("land_india_benares", "Benares", "normal", 1, "FEC", False, False),
        ("land_india_bengal", "Bengal", "jungle", 1, "FEC", False, False),
        ("land_india_calcutta", "Calcutta", "city", 3, "FEC", False, False),
        ("land_india_southern_india", "Southern India", "normal", 1, "FEC", False, False),
        ("land_india_ceylon", "Ceylon", "normal", 0, "FEC", False, False),
        ("land_burma", "Burma", "jungle", 1, "FEC", False, False),
        ("land_saudi_arabia", "Saudi Arabia", "desert", 0, "Saudi Arabia", False, False),
        ("land_qatar", "Qatar", "desert", 0, "Qatar", False, False),
        ("land_oman", "Oman", "desert", 0, "Oman", False, False),
        ("land_aden", "Aden", "desert", 0, "United Kingdom", False, False),

        ("land_can_district_of_keewatin", "District of Keewatin", "tundra", 0, "United Kingdom", False, False),
        ("land_can_baffin_island", "Baffin Island", "tundra", 0, "United Kingdom", False, False),
        ("land_can_manitoba", "Manitoba", "normal", 0, "United Kingdom", False, False),
        ("land_can_ontario", "Ontario", "normal", 2, "United Kingdom", False, False),
        ("land_can_ottawa", "Ottawa", "city", 2, "United Kingdom", False, False),
        ("land_can_quebec", "Quebec", "normal", 0, "United Kingdom", False, False),
        ("land_can_labrador", "Labrador", "normal", 0, "United Kingdom", False, False),
        ("land_can_newfoundland", "Newfoundland", "normal", 0, "United Kingdom", False, False),
        ("land_can_nova_scotia", "Nova Scotia", "normal", 1, "United Kingdom", False, False),
        ("land_can_st_pierre_island", "St. Pierre Island", "normal", 0, "France", False, False),
        ("land_can_british_columbia", "British Columbia", "mountain", 1, "United Kingdom", False, False),
        ("land_can_alberta_saskatchewan", "Alberta-Saskatchewan", "normal", 0, "United Kingdom", False, False),
        ("land_can_yukon_territory", "Yukon Territory", "mountain", 0, "United Kingdom", False, False),
        ("land_can_district_of_mackenzie", "District of Mackenzie", "mountain", 0, "United Kingdom", False, False),
        ("land_can_queen_charlotte_islands", "Queen Charlotte Islands", "mountain", 0, "United Kingdom", False, False),

        # Boundary endpoints required by the Canadian audit, not a full US audit.
        ("land_usa_alaska", "Alaska", "mountain", 1, "United States", False, False),
        ("land_usa_southeast_alaska", "Southeast Alaska", "mountain", 0, "United States", False, False),
        ("land_usa_new_england", "New England", "normal", 2, "United States", False, False),
        ("land_usa_pacific_northwest", "Pacific Northwest", "forest", 1, "United States", False, False),
        ("land_usa_western_united_states", "Western United States", "mountain", 2, "United States", False, False),
        ("land_usa_southwest_united_states", "Southwest United States", "desert", 2, "United States", False, False),
        ("land_usa_great_plains", "Great Plains", "normal", 3, "United States", False, False),
        ("land_usa_upper_midwest", "Upper Midwest", "normal", 1, "United States", False, False),
        ("land_usa_midwest", "Midwest", "normal", 2, "United States", False, False),
        ("land_usa_great_lakes", "Great Lakes", "normal", 2, "United States", False, False),
        ("land_usa_heartlands", "Heartlands", "normal", 3, "United States", False, False),
        ("land_usa_the_northeast", "The Northeast", "normal", 5, "United States", False, False),
        ("land_usa_new_york", "New York", "city", 4, "United States", False, False),
        ("land_usa_washington_dc", "Washington, D.C.", "city", 5, "United States", True, False),
        ("land_usa_appalachia", "Appalachia", "mountain", 1, "United States", False, False),
        ("land_usa_the_carolinas", "The Carolinas", "normal", 2, "United States", False, False),
        ("land_usa_southeastern_united_states", "Southeastern United States", "normal", 2, "United States", False, False),
        ("land_usa_new_orleans", "New Orleans", "normal", 2, "United States", False, False),
        ("land_usa_texas", "Texas", "normal", 3, "United States", False, False),
        ("land_usa_chicago", "Chicago", "normal", 2, "United States", False, False),
        ("land_usa_san_francisco", "San Francisco", "city", 4, "United States", False, False),

        ("land_mex_western_mexico", "Western Mexico", "mountain", 0, "Mexico", False, False),
        ("land_mex_eastern_mexico", "Eastern Mexico", "normal", 1, "Mexico", False, False),
        ("land_central_america", "Central America", "jungle", 0, "Central America", False, False),
        ("land_panama", "Panama", "jungle", 2, "Panama", False, False),
        ("land_cuba", "Cuba", "normal", 1, "Cuba", False, False),
        ("land_hispaniola", "Hispaniola", "normal", 1, "Hispaniola", False, False),
        ("land_puerto_rico", "Puerto Rico", "normal", 0, "United States", False, False),
        ("land_bermuda", "Bermuda", "normal", 0, "United Kingdom", False, False),

        ("land_colombia", "Colombia", "mountain", 1, "Colombia", False, False),
        ("land_venezuela", "Venezuela", "normal", 1, "Venezuela", False, False),
        ("land_ecuador", "Ecuador", "mountain", 1, "Ecuador", False, False),
        ("land_peru", "Peru", "mountain", 1, "Peru", False, False),
        ("land_bolivia", "Bolivia", "mountain", 1, "Bolivia", False, False),
        ("land_brazil_amazon_jungle", "Amazon Jungle", "jungle", 1, "Brazil", False, False),
        ("land_brazil_caatinga", "Caatinga", "normal", 1, "Brazil", False, False),
        ("land_brazil_rio_de_janeiro", "Rio de Janeiro", "city", 1, "Brazil", False, False),
        ("land_brazil_pampas", "Pampas", "normal", 1, "Brazil", False, False),
        ("land_paraguay", "Paraguay", "normal", 1, "Paraguay", False, False),
        ("land_uruguay", "Uruguay", "normal", 1, "Uruguay", False, False),
        ("land_buenos_aires", "Buenos Aires", "city", 1, "Argentina", True, False),
        ("land_patagonia", "Patagonia", "normal", 1, "Argentina", False, False),
        ("land_chile", "Chile", "mountain", 1, "Chile", False, False),
        ("land_rio_grande", "Rio Grande", "normal", 1, "Argentina", False, False),
        ("land_guyana", "Guyana", "jungle", 0, "Guyana", False, False),
        ("land_suriname", "Suriname", "jungle", 0, "Suriname", False, False),
        ("land_french_guiana", "French Guiana", "jungle", 0, "France", False, False),

        ("land_french_morocco", "French Morocco", "mountain", 1, "France", False, False),
        ("land_spanish_morocco", "Spanish Morocco", "mountain", 0, "Spain", False, False),
        ("land_northern_algeria", "Northern Algeria", "mountain", 0, "France", False, False),
        ("land_western_algeria", "Western Algeria", "desert", 0, "France", False, False),
        ("land_southern_algeria", "Southern Algeria", "desert", 0, "France", False, False),
        ("land_tunisia", "Tunisia", "desert", 1, "France", False, False),
        ("land_tripoli", "Tripoli", "desert", 1, "Italy", False, False),
        ("land_tripolitania", "Tripolitania", "desert", 0, "Italy", False, False),
        ("land_cyrenaica", "Cyrenaica", "desert", 1, "Italy", False, False),
        ("land_tobruk", "Tobruk", "desert", 0, "Italy", False, False),
        ("land_cyprus", "Cyprus", "mountain", 1, "United Kingdom", False, False),
        ("land_western_egypt", "Western Egypt", "desert", 1, "United Kingdom", False, False),
        ("land_upper_egypt", "Upper Egypt", "desert", 0, "United Kingdom", False, False),
        ("land_lower_egypt", "Lower Egypt", "desert", 1, "United Kingdom", False, False),
        ("land_nubia", "Nubia", "desert", 1, "United Kingdom", False, False),
        ("land_eritrea", "Eritrea", "mountain", 0, "Italy", False, False),
        ("land_abyssinia", "Abyssinia", "mountain", 0, "Ethiopia", False, False),
        ("land_french_somaliland", "French Somaliland", "desert", 0, "France", False, False),
        ("land_british_somaliland", "British Somaliland", "desert", 0, "United Kingdom", False, False),
        ("land_italian_somaliland", "Italian Somaliland", "desert", 1, "Italy", False, False),
        ("land_sudan", "Sudan", "normal", 0, "United Kingdom", False, False),
        ("land_french_sudan", "French Sudan", "desert", 0, "France", False, False),
        ("land_niger", "Niger", "desert", 0, "France", False, False),
        ("land_chad", "Chad", "desert", 0, "France", False, False),
        ("land_dahomey", "Dahomey", "normal", 0, "France", False, False),
        ("land_nigeria", "Nigeria", "normal", 0, "United Kingdom", False, False),
        ("land_cameroon", "Cameroon", "jungle", 1, "France", False, False),
        ("land_oubangui_chari", "Oubangui-Chari", "jungle", 0, "France", False, False),
        ("land_belgian_congo", "Belgian Congo", "jungle", 1, "Belgium", False, False),
        ("land_angola", "Angola", "normal", 0, "Portugal", False, False),
        ("land_tanganyika", "Tanganyika", "normal", 0, "United Kingdom", False, False),
        ("land_rhodesia", "Rhodesia", "normal", 1, "United Kingdom", False, False),
        ("land_portuguese_east_africa", "Portuguese East Africa", "normal", 1, "Portugal", False, False),
        ("land_southwest_africa", "Southwest Africa", "desert", 0, "South Africa", False, False),
        ("land_bechuanaland", "Bechuanaland", "normal", 0, "South Africa", False, False),
        ("land_cape_town", "Cape Town", "normal", 1, "South Africa", False, False),
        ("land_south_africa", "South Africa", "normal", 1, "South Africa", False, False),
        ("land_madagascar", "Madagascar", "jungle", 1, "France", False, False),
        ("land_mauritius", "Mauritius", "normal", 0, "United Kingdom", False, False),
        ("land_seychelles", "Seychelles", "normal", 0, "United Kingdom", False, False),

        ("land_usr_stalino", "Stalino", "tundra", 0, "Soviet Union", False, False),
        ("land_usr_vanavara", "Vanavara", "tundra", 0, "Soviet Union", False, False),
        ("land_usr_eastern_kazakhstan", "Eastern Kazakhstan", "normal", 0, "Soviet Union", False, False),
        ("land_usr_turkestan", "Turkestan", "normal", 0, "Soviet Union", False, False),
        ("land_usr_novosibirsk", "Novosibirsk", "city", 1, "Soviet Union", False, False),
        ("land_usr_irkutsk", "Irkutsk", "tundra", 1, "Soviet Union", False, False),
        ("land_usr_angara", "Angara", "tundra", 0, "Soviet Union", False, False),
        ("land_usr_yakutsk", "Yakutsk", "tundra", 0, "Soviet Union", False, False),
        ("land_usr_southern_yakutia", "Southern Yakutia", "tundra", 0, "Soviet Union", False, False),
        ("land_usr_magadan", "Magadan", "tundra", 0, "Soviet Union", False, False),
        ("land_usr_kamchatka", "Kamchatka", "tundra", 0, "Soviet Union", False, False),
        ("land_usr_amur", "Amur", "tundra", 0, "Soviet Union", False, False),
        ("land_usr_chita", "Chita", "tundra", 0, "Soviet Union", False, False),
        ("land_usr_buryatia", "Buryatia", "tundra", 0, "Soviet Union", False, False),
        ("land_usr_primorsky_krai", "Primorsky Krai", "tundra", 2, "Soviet Union", False, False),
        ("land_usr_north_sakhalin", "North Sakhalin", "tundra", 0, "Soviet Union", False, False),
        ("land_usr_south_sakhalin", "South Sakhalin", "tundra", 0, "Soviet Union", False, False),

        ("land_mongolia_tannu_tuva", "Tannu Tuva", "mountain", 0, "Mongolia", False, False),
        ("land_mongolia_kobdo", "Kobdo", "mountain", 0, "Mongolia", False, False),
        ("land_mongolia_ulyassutai", "Ulyassutai", "normal", 0, "Mongolia", False, False),
        ("land_mongolia_central_mongolia", "Central Mongolia", "normal", 1, "Mongolia", False, False),
        ("land_mongolia_kerulen", "Kerulen", "normal", 1, "Mongolia", False, False),

        ("land_manchuria_northern", "Northern Manchuria", "normal", 1, "Japan", False, False),
        ("land_manchuria_western", "Western Manchuria", "normal", 1, "Japan", False, False),
        ("land_manchuria_eastern", "Eastern Manchuria", "normal", 1, "Japan", False, False),
        ("land_manchuria_rehe", "Rehe", "normal", 1, "Japan", False, False),
        ("land_china_suiyuan", "Suiyuan", "mountain", 1, "Mengjiang", False, False),
        ("land_china_hopeh", "Hopeh", "normal", 1, "Zhili Clique", False, False),
        ("land_china_beiping", "Beiping", "city", 2, "Zhili Clique", False, False),
        ("land_china_shantung", "Shantung", "normal", 2, "KMT", False, False),
        ("land_china_nanking", "Nanking", "city", 2, "KMT", False, True),
        ("land_china_hunan", "Hunan", "normal", 2, "KMT", False, False),
        ("land_china_shensi", "Shensi", "mountain", 2, "CCP", False, False),
        ("land_china_szechwan", "Szechwan", "mountain", 0, "KMT", False, False),
        ("land_china_sikang", "Sikang", "mountain", 0, "Szechwan Clique", False, False),
        ("land_china_kweichow", "Kweichow", "mountain", 0, "KMT", False, False),
        ("land_china_yunnan", "Yunnan", "mountain", 1, "Yunnan Clique", False, False),
        ("land_china_tsinghai", "Tsinghai", "mountain", 0, "Ma Clique", False, False),
        ("land_china_sinkiang", "Sinkiang", "mountain", 0, "Sinkiang Clique", False, False),
        ("land_jap_tokyo", "Tokyo", "city", 2, "Japan", True, True),
        ("land_jap_honshu", "Honshu", "mountain", 2, "Japan", False, False),
        ("land_jap_hokkaido", "Hokkaido", "mountain", 1, "Japan", False, False),
        ("land_jap_kyushu", "Kyushu", "mountain", 2, "Japan", False, False),
        ("land_jap_kurile_islands", "Kurile Islands", "normal", 0, "Japan", False, False),
        ("land_korea", "Korea", "mountain", 2, "Japan", False, False),
        ("land_jap_okinawa", "Okinawa", "mountain", 0, "Japan", False, False),
        ("land_jap_volcanic_islands", "Volcanic Islands", "normal", 0, "Japan", False, False),
        ("land_formosa", "Formosa", "mountain", 2, "Japan", False, False),
        ("land_hainan", "Hainan", "mountain", 1, "Guangxi Clique", False, False),
        ("land_hong_kong", "Hong Kong", "city", 2, "FEC", False, False),
        ("land_kwangtung", "Kwangtung", "mountain", 2, "Guangxi Clique", False, False),
        ("land_annam_tonkin", "Annam-Tonkin", "jungle", 1, "France", False, False),
        ("land_cochinchina", "Cochinchina", "jungle", 1, "France", False, False),
        ("land_siam", "Siam", "jungle", 1, "Siam", False, False),
        ("land_british_malaya", "British Malaya", "jungle", 1, "FEC", False, False),
        ("land_sarawak", "Sarawak", "jungle", 0, "FEC", False, False),
        ("land_luzon_and_the_visayas", "Luzon and the Visayas", "jungle", 1, "United States", False, False),
        ("land_mindanao", "Mindanao", "jungle", 1, "United States", False, False),
        ("land_guam", "Guam", "normal", 0, "United States", False, False),
        ("land_jap_mariana_islands", "Mariana Islands", "normal", 0, "Japan", False, False),
        ("land_jap_caroline_islands", "Caroline Islands", "normal", 0, "Japan", False, False),
        ("land_usa_wake_island", "Wake Island", "normal", 0, "United States", False, False),
        ("land_palau", "Palau", "normal", 0, "Japan", False, False),

        ("land_sumatra", "Sumatra", "jungle", 2, "Netherlands", False, False),
        ("land_java", "Java", "jungle", 2, "Netherlands", False, False),
        ("land_borneo", "Borneo", "jungle", 2, "Netherlands", False, False),
        ("land_celebes", "Celebes", "jungle", 1, "Netherlands", False, False),
        ("land_timor", "Timor", "normal", 1, "Portugal", False, False),
        ("land_dutch_new_guinea", "Dutch New Guinea", "jungle", 1, "Netherlands", False, False),
        ("land_new_guinea", "New Guinea", "jungle", 1, "ANZAC", False, False),
        ("land_new_britain", "New Britain", "jungle", 1, "ANZAC", False, False),

        ("land_aus_western_australia", "Western Australia", "desert", 0, "ANZAC", False, False),
        ("land_aus_northern_territory", "Northern Territory", "desert", 0, "ANZAC", False, False),
        ("land_aus_south_australia", "South Australia", "desert", 0, "ANZAC", False, False),
        ("land_aus_queensland", "Queensland", "normal", 1, "ANZAC", False, False),
        ("land_aus_new_south_wales", "New South Wales", "normal", 2, "ANZAC", False, False),
        ("land_aus_tasmania", "Tasmania", "normal", 0, "ANZAC", False, False),
        ("land_nz_north_island", "North Island", "normal", 1, "ANZAC", False, False),
        ("land_nz_south_island", "South Island", "normal", 0, "ANZAC", False, False),
        ("land_new_caledonia", "New Caledonia", "normal", 0, "France", False, False),
        ("land_fiji", "Fiji", "normal", 0, "United Kingdom", False, False),
        ("land_new_hebrides", "New Hebrides", "normal", 0, "United Kingdom", False, False),
    ]

    for node_id, name, terrain, ipp, owner, cap, vc in land_nodes:
        is_city = terrain == "city"
        node_terrain = "normal" if is_city else terrain
        if node_id in {"land_jap_tokyo", "land_hong_kong"}:
            # City status and underlying mountain terrain are independent.
            is_city = True
            node_terrain = "mountain"
        add_node(
            nodes,
            node_id,
            name=name,
            type="land",
            terrain=node_terrain,
            ipp_value=ipp,
            original_owner=owner,
            current_owner=owner,
            is_city=is_city,
            is_capital=cap,
            is_victory_city=vc,
        )

    # Intrinsic facilities printed on the land tile itself.
    nodes["land_jap_caroline_islands"]["node_facilities"] = ["major_port", "airfield"]
    nodes["land_jap_caroline_islands"]["node_facility_ids"] = [
        "facility_caroline_islands_major_port",
        "facility_caroline_islands_airfield",
    ]
    nodes["land_hong_kong"]["node_facilities"] = ["airfield"]
    nodes["land_hong_kong"]["node_facility_ids"] = ["facility_hong_kong_airfield"]
    nodes["land_korea"]["node_facilities"] = ["airfield"]
    nodes["land_korea"]["node_facility_ids"] = ["facility_korea_airfield"]
    nodes["land_jap_tokyo"]["node_facilities"] = ["airfield"]
    nodes["land_jap_tokyo"]["node_facility_ids"] = ["facility_tokyo_airfield"]
    nodes["land_jap_honshu"]["node_facilities"] = ["airfield"]
    nodes["land_jap_honshu"]["node_facility_ids"] = ["facility_honshu_airfield"]
    nodes["land_esp_catalonia"]["node_facilities"] = ["airfield"]
    nodes["land_esp_catalonia"]["node_facility_ids"] = ["facility_catalonia_airfield"]

    # Sea-sea framework (Europe basin)
    link(nodes, "sea_a6", "sea_a7", border_terrain="sea")
    link(nodes, "sea_a7", "sea_a10", border_terrain="sea")
    link(nodes, "sea_a10", "sea_a11", border_terrain="sea")
    link(nodes, "sea_a11", "sea_a12", border_terrain="sea")
    link(nodes, "sea_a12", "sea_a13", border_terrain="sea")
    link(nodes, "sea_a13", "sea_a14", border_terrain="sea")
    link(nodes, "sea_a20", "sea_a21", border_terrain="sea")
    link(nodes, "sea_a21", "sea_a23", border_terrain="sea")
    link(nodes, "sea_a22", "sea_a23", border_terrain="sea")
    link(nodes, "sea_a22", "sea_a28", border_terrain="sea")
    link(nodes, "sea_a28", "sea_a29", border_terrain="sea")

    link(nodes, "sea_m1", "sea_a44", border_terrain="sea", canal_or_strait="Strait of Gibraltar")
    link(nodes, "sea_m1", "sea_m2", border_terrain="sea")
    link(nodes, "sea_m2", "sea_m3", border_terrain="sea")
    link(nodes, "sea_m2", "sea_m4", border_terrain="sea")
    link(nodes, "sea_m3", "sea_m5", border_terrain="sea")
    link(nodes, "sea_m4", "sea_m5", border_terrain="sea")
    link(nodes, "sea_m5", "sea_m10", border_terrain="sea")
    link(nodes, "sea_m10", "sea_m11", border_terrain="sea")
    link(nodes, "sea_m11", "sea_m12", border_terrain="sea")
    link(nodes, "sea_m10", "sea_m9", border_terrain="sea")
    link(nodes, "sea_m9", "sea_i3", border_terrain="sea")
    link(nodes, "sea_i3", "sea_i5", border_terrain="sea")
    link(nodes, "sea_i5", "sea_i4", border_terrain="sea")
    link(nodes, "sea_i3", "sea_i6", border_terrain="sea")
    link(nodes, "sea_i4", "sea_i6", border_terrain="sea")
    link(nodes, "sea_i6", "sea_i7", border_terrain="sea")
    link(nodes, "sea_i6", "sea_i11", border_terrain="sea")
    link(nodes, "sea_i11", "sea_i12", border_terrain="sea")
    link(nodes, "sea_a1", "sea_a2", border_terrain="sea")
    link(nodes, "sea_a2", "sea_a15", border_terrain="sea")
    link(nodes, "sea_a15", "sea_a18", border_terrain="sea")
    link(nodes, "sea_a18", "sea_a19", border_terrain="sea")
    link(nodes, "sea_a18", "sea_a25", border_terrain="sea")
    link(nodes, "sea_a25", "sea_a26", border_terrain="sea")
    link(nodes, "sea_a26", "sea_a31", border_terrain="sea")
    link(nodes, "sea_a31", "sea_a33", border_terrain="sea")
    link(nodes, "sea_a33", "sea_a35", border_terrain="sea")
    link(nodes, "sea_a35", "sea_a38", border_terrain="sea")
    link(nodes, "sea_a38", "sea_a39", border_terrain="sea")
    link(nodes, "sea_a39", "sea_a40", border_terrain="sea")
    link(nodes, "sea_a36", "sea_a31", border_terrain="sea")
    link(nodes, "sea_a36", "sea_a33", border_terrain="sea")

    link(nodes, "sea_p5", "sea_p6", border_terrain="sea")
    link(nodes, "sea_p6", "sea_p11", border_terrain="sea")
    link(nodes, "sea_p11", "sea_p12", border_terrain="sea")
    link(nodes, "sea_p6", "sea_p12", border_terrain="sea")
    link(nodes, "sea_p12", "sea_p13", border_terrain="sea")
    link(nodes, "sea_p12", "sea_p24", border_terrain="sea")
    link(nodes, "sea_p13", "sea_p25", border_terrain="sea")
    link(nodes, "sea_p24", "sea_p25", border_terrain="sea")
    link(nodes, "sea_p25", "sea_p28", border_terrain="sea")
    link(nodes, "sea_p28", "sea_p30", border_terrain="sea")
    link(nodes, "sea_p30", "sea_p31", border_terrain="sea")
    link(nodes, "sea_p2", "sea_p7", border_terrain="sea")
    link(nodes, "sea_p2", "sea_p8", border_terrain="sea")
    link(nodes, "sea_p2", "sea_p9", border_terrain="sea")
    link(nodes, "sea_p3", "sea_p9", border_terrain="sea")
    link(nodes, "sea_p8", "sea_p9", border_terrain="sea")
    link(nodes, "sea_p9", "sea_p10", border_terrain="sea")
    link(nodes, "sea_p9", "sea_p17", border_terrain="sea")
    link(nodes, "sea_p9", "sea_p16", border_terrain="sea")
    for neighbor in ("sea_p7", "sea_p8", "sea_p17", "sea_p18", "sea_p26", "sea_p35"):
        link(nodes, "sea_p16", neighbor, border_terrain="sea")
    link(nodes, "sea_p7", "sea_p8", border_terrain="sea")
    link(nodes, "sea_p7", "sea_p15", border_terrain="sea")
    link(nodes, "sea_p14", "sea_p32", border_terrain="sea")
    link(nodes, "sea_p15", "sea_p16", border_terrain="sea")
    link(nodes, "sea_p14", "sea_p15", border_terrain="sea")
    link(nodes, "sea_p15", "sea_p32", border_terrain="sea")
    link(nodes, "sea_p32", "sea_p41", border_terrain="sea")
    link(nodes, "sea_p15", "sea_p33", border_terrain="sea")
    link(nodes, "sea_p15", "sea_p34", border_terrain="sea")
    link(nodes, "sea_p16", "sea_p34", border_terrain="sea")
    link(nodes, "sea_p41", "sea_p42", border_terrain="sea")
    link(nodes, "sea_p41", "sea_p50", border_terrain="sea")
    link(nodes, "sea_p32", "sea_p42", border_terrain="sea")
    link(nodes, "sea_p32", "sea_p33", border_terrain="sea")
    link(nodes, "sea_p32", "sea_p43", border_terrain="sea")
    link(nodes, "sea_p33", "sea_p34", border_terrain="sea")
    link(nodes, "sea_p33", "sea_p43", border_terrain="sea")
    link(nodes, "sea_p34", "sea_p43", border_terrain="sea")
    link(nodes, "sea_p34", "sea_p35", border_terrain="sea")
    link(nodes, "sea_p34", "sea_p45", border_terrain="sea")
    link(nodes, "sea_p42", "sea_p43", border_terrain="sea")
    link(nodes, "sea_p43", "sea_p44", border_terrain="sea")
    link(nodes, "sea_p43", "sea_p45", border_terrain="sea")
    link(nodes, "sea_p43", "sea_p46", border_terrain="sea")
    link(nodes, "sea_p42", "sea_p44", border_terrain="sea")
    link(nodes, "sea_p42", "sea_p51", border_terrain="sea")
    link(nodes, "sea_p44", "sea_p46", border_terrain="sea")
    link(nodes, "sea_p44", "sea_p51", border_terrain="sea")
    link(nodes, "sea_p44", "sea_p52", border_terrain="sea")
    link(nodes, "sea_p44", "sea_p53", border_terrain="sea")
    link(nodes, "sea_p45", "sea_p46", border_terrain="sea")
    link(nodes, "sea_p46", "sea_p47", border_terrain="sea")
    link(nodes, "sea_p46", "sea_p53", border_terrain="sea")
    link(nodes, "sea_p46", "sea_p54", border_terrain="sea")
    link(nodes, "sea_p42", "sea_p50", border_terrain="sea")
    link(nodes, "sea_i12", "sea_p50", border_terrain="sea")
    link(nodes, "sea_p50", "sea_p51", border_terrain="sea")
    link(nodes, "sea_p50", "sea_p52", border_terrain="sea")
    link(nodes, "sea_p50", "sea_p59", border_terrain="sea")
    link(nodes, "sea_p59", "sea_p60", border_terrain="sea")
    link(nodes, "sea_p60", "sea_p61", border_terrain="sea")
    link(nodes, "sea_p61", "sea_p62", border_terrain="sea")
    link(nodes, "sea_p62", "sea_p63", border_terrain="sea")
    link(nodes, "sea_p63", "sea_p64", border_terrain="sea")
    link(nodes, "sea_p64", "sea_p65", border_terrain="sea")
    link(nodes, "sea_p65", "sea_p68", border_terrain="sea")
    link(nodes, "sea_p68", "sea_p69", border_terrain="sea")

    # Additional manual links
    link_rail(nodes, "land_usa_new_york", "land_usa_chicago", confidence=0.66)
    link_rail(nodes, "land_usa_san_francisco", "land_usa_chicago", confidence=0.66)

    # Core Western Europe land adjacencies
    link_rail(nodes, "land_neu_netherlands", "land_neu_belgium")
    link_rail(nodes, "land_neu_netherlands", "land_ger_western_germany")
    link_rail(nodes, "land_neu_belgium", "land_ger_western_germany")
    link_rail(nodes, "land_neu_belgium", "land_fra_picardy")

    link_rail(nodes, "land_ger_western_germany", "land_ger_eastern_germany")
    link_rail(nodes, "land_ger_western_germany", "land_ger_bavaria")
    link_rail(nodes, "land_ger_eastern_germany", "land_ger_berlin")
    link_rail(nodes, "land_ger_eastern_germany", "land_ger_bavaria")
    link_rail(nodes, "land_ger_eastern_germany", "land_ger_konigsberg")
    link_rail(nodes, "land_ger_eastern_germany", "land_pol_west_poland", river_crossing=True)

    link_rail(nodes, "land_ger_bavaria", "land_cze_bohemia")
    link_rail(nodes, "land_ger_bavaria", "land_aut_austria", border_terrain="mountain")
    link_rail(nodes, "land_ger_bavaria", "land_switzerland", border_terrain="mountain")
    link_rail(nodes, "land_ger_bavaria", "land_fra_alsace_lorraine", border_terrain="normal")

    link_rail(nodes, "land_fra_normandy", "land_fra_picardy")
    link_rail(nodes, "land_fra_normandy", "land_fra_paris")
    link_rail(nodes, "land_fra_picardy", "land_fra_paris")
    link_rail(nodes, "land_fra_paris", "land_fra_aquitaine")
    link_rail(nodes, "land_fra_paris", "land_fra_southern_france")
    link_rail(nodes, "land_fra_paris", "land_fra_alsace_lorraine")
    link_rail(nodes, "land_fra_aquitaine", "land_fra_southern_france")
    link_rail(nodes, "land_fra_alsace_lorraine", "land_fra_southern_france")
    link_rail(nodes, "land_fra_alsace_lorraine", "land_ger_western_germany", river_crossing=True)

    link_rail(nodes, "land_fra_southern_france", "land_ita_northern_italy", border_terrain="mountain")
    link_rail(nodes, "land_fra_southern_france", "land_switzerland", border_terrain="mountain")
    link_rail(nodes, "land_switzerland", "land_ita_northern_italy", border_terrain="mountain")

    # Spain
    link_land(nodes, "land_esp_madrid", "land_esp_basque_country")
    link_rail(nodes, "land_esp_madrid", "land_esp_catalonia")
    link_land(nodes, "land_esp_madrid", "land_esp_eastern_andalucia")
    link_land(nodes, "land_esp_madrid", "land_esp_western_andalucia")
    link_land(nodes, "land_esp_madrid", "land_esp_galicia_and_leon")
    link_rail(nodes, "land_esp_catalonia", "land_esp_eastern_andalucia")
    link_land(nodes, "land_esp_catalonia", "land_esp_basque_country")
    link_land(nodes, "land_esp_eastern_andalucia", "land_esp_western_andalucia")
    link_land(nodes, "land_esp_eastern_andalucia", "land_gibraltar")
    link_land(nodes, "land_esp_western_andalucia", "land_gibraltar")
    link_land(nodes, "land_esp_western_andalucia", "land_esp_galicia_and_leon")
    link_rail(nodes, "land_esp_western_andalucia", "land_portugal")

    link_rail(nodes, "land_ita_northern_italy", "land_ita_rome")
    link_rail(nodes, "land_ita_northern_italy", "land_ita_lazio")
    link_rail(nodes, "land_ita_rome", "land_ita_lazio")
    link_rail(nodes, "land_ita_lazio", "land_ita_southern_italy")
    link_rail(nodes, "land_ita_rome", "land_ita_southern_italy")

    # Scandinavia + Baltic
    link_rail(nodes, "land_nor_trondelag", "land_nor_southern_norway", border_terrain="mountain")
    link_rail(nodes, "land_nor_trondelag", "land_swe_norrland", border_terrain="tundra", confidence=0.72)
    link(nodes, "land_nor_southern_norway", "land_denmark", border_terrain="coast", narrow_crossing=True)

    link_rail(nodes, "land_swe_norrland", "land_swe_gotaland")
    link_rail(nodes, "land_swe_norrland", "land_fin_lapland")
    link_rail(nodes, "land_swe_norrland", "land_fin_southern_finland")

    link_rail(nodes, "land_fin_lapland", "land_fin_southern_finland")
    link_rail(nodes, "land_fin_southern_finland", "land_fin_viipuri_province")
    link_rail(nodes, "land_fin_viipuri_province", "land_usr_karelia")

    link_rail(nodes, "land_estonia", "land_latvia")
    link_rail(nodes, "land_latvia", "land_lithuania")
    link_rail(nodes, "land_lithuania", "land_pol_podlachia")
    link_rail(nodes, "land_lithuania", "land_pol_west_poland")
    link_rail(nodes, "land_lithuania", "land_ger_konigsberg")

    link_rail(nodes, "land_ger_konigsberg", "land_pol_west_poland", river_crossing=True)

    # Poland / Central Europe
    link_rail(nodes, "land_pol_west_poland", "land_pol_warsaw", river_crossing=True)
    link_rail(nodes, "land_pol_west_poland", "land_pol_podlachia")
    link_rail(nodes, "land_pol_west_poland", "land_pol_dolnoslaskie")
    link_rail(nodes, "land_pol_west_poland", "land_cze_bohemia")

    link_rail(nodes, "land_pol_warsaw", "land_pol_podlachia")
    link_rail(nodes, "land_pol_warsaw", "land_pol_lubelskie")
    link_rail(nodes, "land_pol_warsaw", "land_pol_dolnoslaskie")
    link_rail(nodes, "land_pol_warsaw", "land_pol_east_poland")

    link_rail(nodes, "land_pol_podlachia", "land_pol_lubelskie")
    link_rail(nodes, "land_pol_podlachia", "land_usr_northern_belorussia")

    link_rail(nodes, "land_pol_lubelskie", "land_pol_east_poland")
    link_rail(nodes, "land_pol_lubelskie", "land_usr_southern_belorussia")
    link_rail(nodes, "land_pol_lubelskie", "land_usr_western_ukraine")

    link_rail(nodes, "land_pol_dolnoslaskie", "land_pol_east_poland")
    link_rail(nodes, "land_pol_dolnoslaskie", "land_cze_bohemia")
    link_rail(nodes, "land_pol_dolnoslaskie", "land_cze_slovakia", border_terrain="mountain")

    link_rail(nodes, "land_pol_east_poland", "land_usr_western_ukraine")
    link_rail(nodes, "land_pol_east_poland", "land_cze_slovakia", border_terrain="mountain")

    link_rail(nodes, "land_cze_bohemia", "land_cze_slovakia", border_terrain="mountain")
    link_rail(nodes, "land_cze_bohemia", "land_aut_austria", border_terrain="mountain")

    link_rail(nodes, "land_cze_slovakia", "land_aut_austria", border_terrain="mountain")
    link_rail(nodes, "land_cze_slovakia", "land_hun_hungary")
    link_rail(nodes, "land_cze_slovakia", "land_rom_central_romania", border_terrain="mountain")

    link_rail(nodes, "land_aut_austria", "land_hun_hungary")
    link_rail(nodes, "land_aut_austria", "land_yug_western_yugoslavia", border_terrain="mountain")
    link_rail(nodes, "land_aut_austria", "land_ita_northern_italy", border_terrain="mountain")

    link_rail(nodes, "land_hun_hungary", "land_rom_central_romania")
    link_rail(nodes, "land_hun_hungary", "land_yug_western_yugoslavia")
    link_rail(nodes, "land_hun_hungary", "land_yug_eastern_yugoslavia")

    link_rail(nodes, "land_rom_central_romania", "land_rom_bessarabia", river_crossing=True)
    link_rail(nodes, "land_rom_central_romania", "land_bulgaria", river_crossing=True)
    link_rail(nodes, "land_rom_central_romania", "land_yug_eastern_yugoslavia")

    link_rail(nodes, "land_rom_bessarabia", "land_usr_western_ukraine")
    link_rail(nodes, "land_rom_bessarabia", "land_usr_southern_ukraine", river_crossing=True)

    link_rail(nodes, "land_bulgaria", "land_yug_eastern_yugoslavia")
    link_rail(nodes, "land_bulgaria", "land_gre_macedonia", border_terrain="mountain")
    link_rail(nodes, "land_bulgaria", "land_tur_istanbul")

    link_rail(nodes, "land_yug_western_yugoslavia", "land_yug_eastern_yugoslavia", border_terrain="mountain")
    link_rail(nodes, "land_yug_western_yugoslavia", "land_albania", border_terrain="mountain")
    link_rail(nodes, "land_yug_eastern_yugoslavia", "land_albania", border_terrain="mountain")
    link_rail(nodes, "land_yug_eastern_yugoslavia", "land_gre_macedonia", border_terrain="mountain")

    link_rail(nodes, "land_gre_macedonia", "land_gre_thessaly", border_terrain="mountain")
    link_rail(nodes, "land_gre_macedonia", "land_tur_istanbul")

    # Turkey + Caucasus
    link_rail(nodes, "land_tur_istanbul", "land_tur_karadeniz")
    link_rail(nodes, "land_tur_istanbul", "land_tur_ankara")
    link_rail(nodes, "land_tur_istanbul", "land_tur_akdeniz")
    link_rail(nodes, "land_tur_ankara", "land_tur_karadeniz")
    link_rail(nodes, "land_tur_ankara", "land_tur_akdeniz")
    link_rail(nodes, "land_tur_ankara", "land_tur_eastern_anatolia", border_terrain="mountain")
    link_rail(nodes, "land_tur_akdeniz", "land_tur_eastern_anatolia", border_terrain="mountain")
    link_rail(nodes, "land_tur_eastern_anatolia", "land_usr_transcaucasia", border_terrain="mountain")
    link_rail(nodes, "land_tur_eastern_anatolia", "land_azerbaijan", border_terrain="mountain")
    link_rail(nodes, "land_azerbaijan", "land_usr_transcaucasia", border_terrain="mountain")

    # Middle East + India
    link_rail(nodes, "land_tur_eastern_anatolia", "land_syria", border_terrain="mountain")
    link_rail(nodes, "land_tur_eastern_anatolia", "land_northern_iraq", border_terrain="mountain")
    link_rail(nodes, "land_northern_iraq", "land_southern_iraq", river_crossing=True)
    link_rail(nodes, "land_northern_iraq", "land_iran_northern_iran", border_terrain="mountain")
    link_rail(nodes, "land_southern_iraq", "land_iran_southern_iran", river_crossing=True)
    link_rail(nodes, "land_southern_iraq", "land_kuwait")
    link_rail(nodes, "land_southern_iraq", "land_transjordan")
    link_rail(nodes, "land_syria", "land_transjordan")
    link_rail(nodes, "land_syria", "land_northern_iraq")
    link_rail(nodes, "land_iran_northern_iran", "land_iran_southern_iran", border_terrain="mountain")
    link_rail(nodes, "land_iran_northern_iran", "land_afghanistan", border_terrain="mountain")
    link_rail(nodes, "land_iran_northern_iran", "land_azerbaijan", border_terrain="mountain")
    link_rail(nodes, "land_iran_southern_iran", "land_afghanistan", border_terrain="mountain")
    link_rail(nodes, "land_iran_southern_iran", "land_india_punjab", border_terrain="mountain")
    link_rail(nodes, "land_afghanistan", "land_kashmir", border_terrain="mountain")
    link_rail(nodes, "land_afghanistan", "land_india_punjab")
    link_land(nodes, "land_kashmir", "land_tibet", border_terrain="mountain", passable=False)
    link_rail(nodes, "land_kashmir", "land_nepal", border_terrain="mountain")
    link_rail(nodes, "land_kashmir", "land_india_punjab")
    link_land(nodes, "land_tibet", "land_nepal", border_terrain="mountain", passable=False)
    link_land(nodes, "land_tibet", "land_india_bengal", border_terrain="mountain", passable=False)
    link_rail(nodes, "land_india_punjab", "land_india_delhi")
    link_rail(nodes, "land_india_delhi", "land_india_maharashtra", river_crossing=True)
    link_rail(nodes, "land_india_delhi", "land_india_benares")
    link_rail(nodes, "land_india_benares", "land_india_calcutta", river_crossing=True)
    link_rail(nodes, "land_india_benares", "land_burma", border_terrain="jungle")
    link_rail(nodes, "land_india_maharashtra", "land_india_southern_india")
    link_rail(nodes, "land_india_maharashtra", "land_india_benares", river_crossing=True)
    link_rail(nodes, "land_india_southern_india", "land_india_calcutta", river_crossing=True)
    link_rail(nodes, "land_burma", "land_india_calcutta", border_terrain="jungle", river_crossing=True)

    # Canadian land audit. Every terrain/crossing value describes src -> dst.
    # Exclude tiny corner contacts, including Alberta-Pacific Northwest,
    # BC-Alaska, Yukon-Southeast Alaska, and Ottawa-New England.
    for a, b in [
        ("land_can_yukon_territory", "land_can_district_of_mackenzie"),
        ("land_can_district_of_mackenzie", "land_can_british_columbia"),
        ("land_can_district_of_mackenzie", "land_can_alberta_saskatchewan"),
        ("land_can_british_columbia", "land_usa_southeast_alaska"),
    ]:
        link_land(nodes, a, b, border_terrain="mountain")
        set_edge(nodes, b, a, border_terrain="mountain")
    link_land(nodes, "land_usa_alaska", "land_can_yukon_territory",
              border_terrain="mountain", has_river=True, river_crossing=True)
    set_edge(nodes, "land_can_yukon_territory", "land_usa_alaska", border_terrain="mountain")
    link_land(nodes, "land_can_yukon_territory", "land_can_british_columbia",
              border_terrain="mountain", has_river=True)
    set_edge(nodes, "land_can_british_columbia", "land_can_yukon_territory", border_terrain="mountain")
    for neighbor in ("land_can_alberta_saskatchewan", "land_usa_pacific_northwest"):
        link_rail(nodes, "land_can_british_columbia", neighbor, border_terrain="mountain")
        set_edge(nodes, neighbor, "land_can_british_columbia", border_terrain="mountain")

    # Explicitly accepted map-seam links. Preserve the pre-existing Alberta
    # railway until reviewed; approval of adjacency alone does not verify it.
    link_land(nodes, "land_can_district_of_mackenzie", "land_can_district_of_keewatin",
              border_terrain="tundra")
    set_edge(nodes, "land_can_district_of_keewatin", "land_can_district_of_mackenzie",
             border_terrain="mountain")
    link_rail(nodes, "land_can_alberta_saskatchewan", "land_can_manitoba")
    link_land(nodes, "land_can_manitoba", "land_can_district_of_keewatin", border_terrain="tundra")
    link_rail(nodes, "land_can_manitoba", "land_can_ontario")
    link_land(nodes, "land_can_manitoba", "land_usa_midwest")
    link_land(nodes, "land_can_ontario", "land_can_quebec")
    link_land(nodes, "land_can_quebec", "land_can_labrador")

    # Both printed tracks form one border connection (rulebook 10.6.2, p. 67).
    link_rail(nodes, "land_can_ontario", "land_can_ottawa", has_river=True)
    # User clarification: the south-bank strip is Quebec, not Ottawa/Nova Scotia.
    link_rail(nodes, "land_can_ottawa", "land_can_quebec", has_river=True)
    link_rail(nodes, "land_can_quebec", "land_can_nova_scotia")
    link_rail(nodes, "land_can_quebec", "land_usa_new_england")
    set_edge(nodes, "land_usa_new_england", "land_can_quebec", river_crossing=True)
    set_edge(nodes, "land_can_nova_scotia", "land_can_quebec", river_crossing=True)
    link_land(nodes, "land_can_nova_scotia", "land_usa_new_england")
    link_rail(nodes, "land_can_ontario", "land_usa_midwest")
    link_rail(nodes, "land_can_ontario", "land_usa_great_lakes", has_river=True, river_crossing=True)
    set_edge(nodes, "land_usa_great_lakes", "land_can_ontario", river_crossing=True)
    link_land(nodes, "land_can_ontario", "land_usa_the_northeast",
              border_terrain="mountain", has_river=True, river_crossing=True)
    set_edge(nodes, "land_usa_the_northeast", "land_can_ontario", river_crossing=True)

    # Printed narrow crossings (one each), not ordinary rail links.
    link_land(nodes, "land_can_district_of_keewatin", "land_can_baffin_island",
              border_terrain="tundra", narrow_crossings=1)
    set_edge(nodes, "land_can_baffin_island", "land_can_district_of_keewatin", border_terrain="tundra")
    link_land(nodes, "land_can_labrador", "land_can_newfoundland", narrow_crossings=1)
    link_land(nodes, "land_can_newfoundland", "land_can_st_pierre_island", narrow_crossings=1)

    # Ottawa controls the St. Lawrence Seaway. Record waterway identity apart
    # from river-route flags; control/movement restrictions require engine logic.
    for a, b in [
        ("land_can_ontario", "land_can_ottawa"),
        ("land_can_ottawa", "land_can_quebec"),
    ]:
        set_edge(nodes, a, b, canal_or_strait="St. Lawrence Seaway")
        set_edge(nodes, b, a, canal_or_strait="St. Lawrence Seaway")
    link(nodes, "sea_a24", "sea_a18", border_terrain="sea", canal_or_strait="St. Lawrence Seaway")
    set_edge(nodes, "sea_a18", "sea_a24", border_terrain="sea")

    # Remaining North America (outside the Canadian audit).
    link_rail(nodes, "land_usa_pacific_northwest", "land_usa_western_united_states", border_terrain="mountain")
    link_rail(nodes, "land_usa_western_united_states", "land_usa_southwest_united_states", border_terrain="mountain")
    link_rail(nodes, "land_usa_western_united_states", "land_usa_great_plains")
    link_rail(nodes, "land_usa_pacific_northwest", "land_usa_upper_midwest")
    link_rail(nodes, "land_usa_upper_midwest", "land_usa_great_lakes")
    link_rail(nodes, "land_usa_upper_midwest", "land_usa_midwest", river_crossing=True)
    link_rail(nodes, "land_usa_midwest", "land_usa_great_lakes")
    link_rail(nodes, "land_usa_midwest", "land_usa_heartlands", river_crossing=True)
    link_rail(nodes, "land_usa_heartlands", "land_usa_appalachia", river_crossing=True)
    link_rail(nodes, "land_usa_heartlands", "land_usa_texas")
    link_rail(nodes, "land_usa_heartlands", "land_usa_new_orleans", river_crossing=True)
    link_rail(nodes, "land_usa_great_lakes", "land_usa_chicago")
    link_rail(nodes, "land_usa_chicago", "land_usa_heartlands", river_crossing=True)
    link_rail(nodes, "land_usa_chicago", "land_usa_appalachia")
    link_rail(nodes, "land_usa_the_northeast", "land_usa_appalachia")
    link_rail(nodes, "land_usa_the_northeast", "land_usa_new_york")
    link_rail(nodes, "land_usa_the_northeast", "land_usa_washington_dc")
    link_rail(nodes, "land_usa_appalachia", "land_usa_washington_dc")
    link_rail(nodes, "land_usa_appalachia", "land_usa_the_carolinas")
    link_rail(nodes, "land_usa_the_carolinas", "land_usa_southeastern_united_states")
    link_rail(nodes, "land_usa_southeastern_united_states", "land_usa_new_orleans")
    link_rail(nodes, "land_usa_new_orleans", "land_usa_texas")
    link_rail(nodes, "land_usa_southwest_united_states", "land_usa_texas")
    link_rail(nodes, "land_usa_southwest_united_states", "land_mex_western_mexico")
    link_rail(nodes, "land_usa_southwest_united_states", "land_usa_san_francisco")
    link_rail(nodes, "land_usa_san_francisco", "land_usa_western_united_states")
    link_rail(nodes, "land_usa_great_plains", "land_usa_upper_midwest", river_crossing=True)
    link_rail(nodes, "land_usa_great_plains", "land_usa_western_united_states")
    link_rail(nodes, "land_usa_great_plains", "land_usa_texas")
    link_rail(nodes, "land_usa_new_york", "land_usa_washington_dc")
    link_rail(nodes, "land_usa_new_york", "land_usa_chicago")
    link_rail(nodes, "land_usa_washington_dc", "land_usa_the_carolinas")

    link_rail(nodes, "land_mex_western_mexico", "land_mex_eastern_mexico")
    link_rail(nodes, "land_mex_eastern_mexico", "land_usa_texas", river_crossing=True)
    link_rail(nodes, "land_mex_eastern_mexico", "land_central_america")
    link_rail(nodes, "land_central_america", "land_panama")
    link_rail(nodes, "land_cuba", "land_hispaniola")

    # South America
    link_rail(nodes, "land_colombia", "land_venezuela", river_crossing=True)
    link_rail(nodes, "land_colombia", "land_ecuador")
    link_rail(nodes, "land_colombia", "land_peru")
    link_rail(nodes, "land_colombia", "land_panama")
    link_rail(nodes, "land_venezuela", "land_guyana", river_crossing=True)
    link_rail(nodes, "land_guyana", "land_suriname", river_crossing=True)
    link_rail(nodes, "land_suriname", "land_french_guiana", river_crossing=True)
    link_rail(nodes, "land_venezuela", "land_brazil_amazon_jungle", river_crossing=True)
    link_rail(nodes, "land_ecuador", "land_peru")
    link_rail(nodes, "land_peru", "land_bolivia", border_terrain="mountain")
    link_rail(nodes, "land_peru", "land_brazil_amazon_jungle", river_crossing=True)
    link_rail(nodes, "land_bolivia", "land_paraguay")
    link_rail(nodes, "land_bolivia", "land_chile", border_terrain="mountain")
    link_rail(nodes, "land_bolivia", "land_brazil_pampas")
    link_rail(nodes, "land_paraguay", "land_brazil_pampas", river_crossing=True)
    link_rail(nodes, "land_paraguay", "land_buenos_aires", river_crossing=True)
    link_rail(nodes, "land_paraguay", "land_rio_grande", river_crossing=True)
    link_rail(nodes, "land_brazil_amazon_jungle", "land_brazil_caatinga", border_terrain="jungle")
    link_rail(nodes, "land_brazil_caatinga", "land_brazil_rio_de_janeiro")
    link_rail(nodes, "land_brazil_rio_de_janeiro", "land_brazil_pampas")
    link_rail(nodes, "land_brazil_pampas", "land_rio_grande", river_crossing=True)
    link_rail(nodes, "land_brazil_pampas", "land_uruguay", river_crossing=True)
    link_rail(nodes, "land_uruguay", "land_buenos_aires", river_crossing=True)
    link_rail(nodes, "land_buenos_aires", "land_rio_grande", river_crossing=True)
    link_rail(nodes, "land_buenos_aires", "land_patagonia")
    link_rail(nodes, "land_patagonia", "land_chile")
    link_rail(nodes, "land_chile", "land_peru", border_terrain="mountain")
    link_rail(nodes, "land_chile", "land_bolivia", border_terrain="mountain")

    # Africa
    link_rail(nodes, "land_french_morocco", "land_spanish_morocco", border_terrain="mountain")
    link_rail(nodes, "land_french_morocco", "land_northern_algeria", border_terrain="mountain")
    link_rail(nodes, "land_northern_algeria", "land_western_algeria")
    link_rail(nodes, "land_northern_algeria", "land_southern_algeria")
    link_rail(nodes, "land_western_algeria", "land_southern_algeria")
    link_rail(nodes, "land_northern_algeria", "land_tunisia")
    link_rail(nodes, "land_tunisia", "land_tripoli")
    link_rail(nodes, "land_tripoli", "land_tripolitania")
    link_rail(nodes, "land_tripolitania", "land_cyrenaica")
    link_rail(nodes, "land_cyrenaica", "land_tobruk")
    link_rail(nodes, "land_tobruk", "land_western_egypt")
    link_rail(nodes, "land_western_egypt", "land_lower_egypt", river_crossing=True)
    link_rail(nodes, "land_lower_egypt", "land_upper_egypt", river_crossing=True)
    link_rail(nodes, "land_upper_egypt", "land_nubia", river_crossing=True)
    link_rail(nodes, "land_nubia", "land_sudan", river_crossing=True)
    link_rail(nodes, "land_sudan", "land_eritrea")

    # Abyssinia map audit: each edge describes source -> neighbor; set both
    # directions explicitly. Merely touching the Nubia river is not a crossing.
    link_land(nodes, "land_abyssinia", "land_nubia", border_terrain="desert")
    set_edge(nodes, "land_nubia", "land_abyssinia", border_terrain="mountain")
    link_land(nodes, "land_abyssinia", "land_eritrea", border_terrain="mountain")
    set_edge(nodes, "land_eritrea", "land_abyssinia", border_terrain="mountain")

    # Only French Somaliland has a railway to Abyssinia. Entry from French or
    # Italian Somaliland explicitly crosses BOTH desert and mountain terrain.
    link_rail(nodes, "land_abyssinia", "land_french_somaliland", border_terrain="desert")
    set_edge(nodes, "land_french_somaliland", "land_abyssinia", border_terrain=["desert", "mountain"])
    link_land(nodes, "land_abyssinia", "land_british_somaliland", border_terrain="desert")
    set_edge(nodes, "land_british_somaliland", "land_abyssinia", border_terrain="mountain")
    link_land(nodes, "land_abyssinia", "land_italian_somaliland", border_terrain="desert")
    set_edge(nodes, "land_italian_somaliland", "land_abyssinia", border_terrain=["desert", "mountain"])

    link_land(nodes, "land_abyssinia", "land_tanganyika")
    set_edge(nodes, "land_tanganyika", "land_abyssinia", border_terrain="mountain")
    # The river is inside Sudan: crossing it applies only when entering Sudan.
    link_land(nodes, "land_abyssinia", "land_sudan", river_crossing=True)
    set_edge(nodes, "land_sudan", "land_abyssinia", border_terrain="mountain")

    link_rail(nodes, "land_french_sudan", "land_niger")
    link_rail(nodes, "land_niger", "land_chad")
    link_rail(nodes, "land_chad", "land_sudan")
    link_rail(nodes, "land_niger", "land_nigeria")
    link_rail(nodes, "land_dahomey", "land_nigeria")
    link_rail(nodes, "land_nigeria", "land_cameroon", river_crossing=True)
    link_rail(nodes, "land_cameroon", "land_oubangui_chari", river_crossing=True)
    link_rail(nodes, "land_oubangui_chari", "land_chad", river_crossing=True)
    link_rail(nodes, "land_oubangui_chari", "land_sudan", river_crossing=True)
    link_rail(nodes, "land_cameroon", "land_belgian_congo", border_terrain="jungle")
    link_rail(nodes, "land_belgian_congo", "land_oubangui_chari", border_terrain="jungle", river_crossing=True)
    link_rail(nodes, "land_belgian_congo", "land_angola", river_crossing=True)
    link_rail(nodes, "land_belgian_congo", "land_tanganyika")
    link_rail(nodes, "land_belgian_congo", "land_rhodesia", river_crossing=True)
    link_land(nodes, "land_angola", "land_rhodesia", river_crossing=True)
    link_rail(nodes, "land_angola", "land_southwest_africa")
    link_rail(nodes, "land_rhodesia", "land_tanganyika")
    link_rail(nodes, "land_rhodesia", "land_portuguese_east_africa", has_river=True)
    link_rail(nodes, "land_rhodesia", "land_bechuanaland")
    link_rail(nodes, "land_rhodesia", "land_south_africa")
    link_rail(nodes, "land_southwest_africa", "land_bechuanaland")
    link_rail(nodes, "land_bechuanaland", "land_cape_town")
    link_rail(nodes, "land_bechuanaland", "land_south_africa")
    link_rail(nodes, "land_south_africa", "land_cape_town")
    link_rail(nodes, "land_tanganyika", "land_portuguese_east_africa", river_crossing=True)

    # East Asia + Oceania
    link_rail(nodes, "land_usr_stalino", "land_usr_vanavara")
    link_rail(nodes, "land_usr_vanavara", "land_usr_irkutsk")
    link_rail(nodes, "land_usr_irkutsk", "land_usr_angara")
    link_rail(nodes, "land_usr_irkutsk", "land_usr_buryatia", river_crossing=True)
    link_rail(nodes, "land_usr_angara", "land_usr_buryatia", river_crossing=True)
    link_rail(nodes, "land_usr_angara", "land_usr_chita")
    link_rail(nodes, "land_usr_chita", "land_usr_amur")
    link_rail(nodes, "land_usr_chita", "land_usr_buryatia")
    link_rail(nodes, "land_usr_amur", "land_usr_primorsky_krai")
    link_rail(nodes, "land_usr_amur", "land_usr_yakutsk", river_crossing=True)
    link_rail(nodes, "land_usr_yakutsk", "land_usr_southern_yakutia")
    link_rail(nodes, "land_usr_yakutsk", "land_usr_magadan")
    link_rail(nodes, "land_usr_magadan", "land_usr_kamchatka")
    link_rail(nodes, "land_usr_primorsky_krai", "land_usr_buryatia")
    link_rail(nodes, "land_usr_primorsky_krai", "land_manchuria_eastern")
    link_rail(nodes, "land_usr_north_sakhalin", "land_usr_south_sakhalin")

    link_land(nodes, "land_mongolia_tannu_tuva", "land_mongolia_kobdo", border_terrain="mountain")
    link_land(nodes, "land_mongolia_tannu_tuva", "land_usr_novosibirsk")
    link_land(nodes, "land_mongolia_tannu_tuva", "land_usr_angara", river_crossing=True)
    link_land(nodes, "land_mongolia_tannu_tuva", "land_mongolia_central_mongolia", border_terrain="mountain")
    link_land(nodes, "land_mongolia_kobdo", "land_mongolia_ulyassutai")
    link_land(nodes, "land_mongolia_central_mongolia", "land_mongolia_kobdo")
    set_edge(nodes, "land_mongolia_kobdo", "land_mongolia_central_mongolia", border_terrain="mountain")
    link_land(nodes, "land_mongolia_kobdo", "land_usr_eastern_kazakhstan", river_crossing=True)
    link_land(nodes, "land_mongolia_kobdo", "land_usr_novosibirsk")
    link_land(nodes, "land_mongolia_kobdo", "land_china_sinkiang")
    link_land(nodes, "land_mongolia_ulyassutai", "land_mongolia_central_mongolia")
    link_land(nodes, "land_mongolia_central_mongolia", "land_usr_angara", river_crossing=True)
    link_land(nodes, "land_mongolia_central_mongolia", "land_usr_buryatia")
    link_land(nodes, "land_mongolia_central_mongolia", "land_usr_chita")
    link_land(nodes, "land_mongolia_central_mongolia", "land_mongolia_kerulen")
    link_land(nodes, "land_mongolia_kerulen", "land_manchuria_western", border_terrain="mountain")
    link_land(nodes, "land_mongolia_kerulen", "land_usr_chita")
    set_edge(nodes, "land_usr_chita", "land_mongolia_kerulen", border_terrain="mountain")
    link_land(nodes, "land_mongolia_kerulen", "land_china_suiyuan", border_terrain="desert")
    set_edge(nodes, "land_china_suiyuan", "land_mongolia_kerulen", border_terrain="desert")

    link_rail(nodes, "land_manchuria_northern", "land_manchuria_western")
    link_land(nodes, "land_manchuria_northern", "land_manchuria_eastern", border_terrain="mountain")
    set_edge(nodes, "land_manchuria_eastern", "land_manchuria_northern", border_terrain="mountain")
    link_rail(nodes, "land_manchuria_western", "land_manchuria_eastern")
    link_rail(nodes, "land_manchuria_western", "land_manchuria_rehe")
    link_rail(nodes, "land_manchuria_rehe", "land_manchuria_eastern")
    link_land(nodes, "land_manchuria_rehe", "land_china_suiyuan")
    link_rail(nodes, "land_manchuria_rehe", "land_china_beiping")
    link_rail(nodes, "land_manchuria_eastern", "land_korea", border_terrain="normal", river_crossing=False)
    set_edge(nodes, "land_korea", "land_manchuria_eastern", border_terrain="mountain")
    link_land(nodes, "land_korea", "land_usr_primorsky_krai", border_terrain="mountain", river_crossing=False)
    link_rail(nodes, "land_korea", "land_manchuria_rehe", border_terrain="normal")
    link_rail(nodes, "land_manchuria_northern", "land_usr_chita")
    link_land(nodes, "land_manchuria_western", "land_usr_chita")
    link_land(nodes, "land_manchuria_northern", "land_usr_amur")
    link_land(nodes, "land_usr_amur", "land_manchuria_eastern", border_terrain="mountain")

    link_land(nodes, "land_china_suiyuan", "land_china_hopeh", has_river=True)
    link_rail(nodes, "land_china_suiyuan", "land_china_beiping")
    link_rail(nodes, "land_china_hopeh", "land_china_beiping")
    link_rail(nodes, "land_china_hopeh", "land_china_shantung")
    set_edge(nodes, "land_china_shantung", "land_china_hopeh", river_crossing=True)
    link_rail(nodes, "land_china_hopeh", "land_china_shensi")
    link_land(nodes, "land_china_hopeh", "land_china_szechwan")
    link_rail(nodes, "land_china_shantung", "land_china_nanking", river_crossing=True)
    link_rail(nodes, "land_china_shantung", "land_china_hunan")
    set_edge(nodes, "land_china_shantung", "land_china_hunan", river_crossing=True)
    link_rail(nodes, "land_china_nanking", "land_china_hunan", has_river=True)
    link_rail(nodes, "land_china_hunan", "land_kwangtung", has_river=True)
    link_land(nodes, "land_china_kweichow", "land_kwangtung")
    link_land(nodes, "land_china_kweichow", "land_china_yunnan", border_terrain="mountain", has_river=True, river_crossing=True)
    link_land(nodes, "land_china_yunnan", "land_kwangtung", border_terrain="mountain")
    link_rail(nodes, "land_china_yunnan", "land_annam_tonkin", border_terrain="jungle", has_river=True)
    link_land(nodes, "land_china_yunnan", "land_burma", border_terrain="mountain", passable=False)
    link_land(nodes, "land_china_shantung", "land_china_szechwan")
    link_land(nodes, "land_china_kweichow", "land_china_szechwan", border_terrain="mountain")
    link_land(nodes, "land_china_szechwan", "land_china_shensi", border_terrain="mountain")
    link_land(nodes, "land_china_shensi", "land_china_suiyuan", border_terrain="mountain", river_crossing=True)
    link_land(nodes, "land_china_shensi", "land_china_tsinghai", border_terrain="mountain", river_crossing=True)
    link_land(nodes, "land_china_tsinghai", "land_china_szechwan")
    link_land(nodes, "land_china_tsinghai", "land_china_sikang", border_terrain="mountain", river_crossing=True)
    link_land(nodes, "land_china_sikang", "land_india_bengal", border_terrain="mountain", passable=False)
    link_land(nodes, "land_china_yunnan", "land_india_bengal", border_terrain="mountain", passable=False)
    link_land(nodes, "land_china_sikang", "land_tibet", border_terrain="mountain", has_river=True)
    link_land(nodes, "land_china_sikang", "land_china_yunnan", border_terrain="mountain", has_river=True)
    link_land(nodes, "land_china_kweichow", "land_china_sikang", border_terrain="mountain", river_crossing=True)
    link_land(nodes, "land_china_sikang", "land_china_szechwan", border_terrain="mountain")
    link_land(nodes, "land_china_tsinghai", "land_china_sinkiang", border_terrain="mountain")
    link_land(nodes, "land_china_tsinghai", "land_china_suiyuan", has_river=True)
    link_land(nodes, "land_china_tsinghai", "land_mongolia_ulyassutai", border_terrain="desert")
    link_land(nodes, "land_china_tsinghai", "land_mongolia_central_mongolia", border_terrain="desert")
    set_edge(nodes, "land_mongolia_central_mongolia", "land_china_tsinghai", border_terrain="desert")
    link_land(nodes, "land_china_sinkiang", "land_usr_eastern_kazakhstan", border_terrain="mountain")
    set_edge(nodes, "land_usr_eastern_kazakhstan", "land_china_sinkiang", border_terrain="mountain")
    link_land(nodes, "land_china_sinkiang", "land_usr_turkestan", border_terrain=["desert", "mountain"])
    set_edge(nodes, "land_usr_turkestan", "land_china_sinkiang", border_terrain="mountain")
    link_land(nodes, "land_tibet", "land_china_tsinghai", border_terrain="mountain")
    set_edge(nodes, "land_china_tsinghai", "land_tibet", border_terrain="mountain")
    link_land(nodes, "land_mongolia_ulyassutai", "land_china_sinkiang", border_terrain="desert")
    set_edge(nodes, "land_china_sinkiang", "land_mongolia_ulyassutai", border_terrain="desert")
    link_land(nodes, "land_mongolia_central_mongolia", "land_china_suiyuan", border_terrain="desert")
    set_edge(nodes, "land_china_suiyuan", "land_mongolia_central_mongolia", border_terrain="desert")
    link_land(nodes, "land_china_kweichow", "land_china_hunan", has_river=True, river_crossing=True)
    set_edge(nodes, "land_china_hunan", "land_china_kweichow", river_crossing=True)
    link_land(nodes, "land_china_hunan", "land_china_szechwan")
    link_rail(nodes, "land_kwangtung", "land_hong_kong")
    link_rail(nodes, "land_annam_tonkin", "land_kwangtung", border_terrain=["jungle", "mountain"])
    set_edge(nodes, "land_kwangtung", "land_annam_tonkin", border_terrain="jungle")
    link_land(nodes, "land_hainan", "land_kwangtung", border_terrain="mountain", narrow_crossings=1)
    for source, destination in (("land_hainan", "land_kwangtung"), ("land_kwangtung", "land_hainan")):
        set_edge(nodes, source, destination, narrow_crossing_sea_zones=["sea_p41"])
    set_edge(nodes, "land_kwangtung", "land_hainan", border_terrain="mountain")
    link_land(nodes, "land_annam_tonkin", "land_cochinchina", border_terrain="jungle")
    link_land(nodes, "land_cochinchina", "land_siam", border_terrain="jungle")
    link_land(nodes, "land_siam", "land_british_malaya", border_terrain="jungle")
    link_land(nodes, "land_siam", "land_burma", border_terrain="jungle")
    link_land(nodes, "land_sarawak", "land_borneo", border_terrain="jungle")

    # Reviewed China-theatre directional entry terrain. These only annotate
    # existing borders: source-side mountains do not imply a reverse penalty.
    mountain_entries = {
        "land_mongolia_kobdo": ["land_mongolia_central_mongolia", "land_mongolia_ulyassutai", "land_china_sinkiang", "land_usr_eastern_kazakhstan"],
        "land_mongolia_tannu_tuva": ["land_mongolia_central_mongolia", "land_mongolia_kobdo", "land_usr_novosibirsk", "land_usr_angara"],
        "land_usr_novosibirsk": ["land_mongolia_tannu_tuva"],
        "land_usr_angara": ["land_mongolia_tannu_tuva", "land_mongolia_central_mongolia"],
        "land_mongolia_central_mongolia": ["land_usr_angara", "land_usr_buryatia", "land_usr_chita"],
        "land_usr_buryatia": ["land_mongolia_central_mongolia"],
        "land_usr_chita": ["land_mongolia_central_mongolia", "land_mongolia_kerulen", "land_manchuria_northern", "land_manchuria_western"],
        "land_usr_eastern_kazakhstan": ["land_mongolia_kobdo"],
        "land_china_suiyuan": ["land_china_beiping", "land_china_hopeh", "land_manchuria_rehe"],
        "land_china_shensi": ["land_china_hopeh", "land_china_suiyuan", "land_china_tsinghai"],
        "land_china_szechwan": ["land_china_hopeh", "land_china_shantung", "land_china_hunan", "land_china_shensi", "land_china_tsinghai"],
        "land_china_kweichow": ["land_china_hunan", "land_kwangtung", "land_china_sikang", "land_china_yunnan", "land_china_szechwan"],
        "land_china_sikang": ["land_tibet", "land_china_yunnan", "land_china_szechwan"],
        "land_china_yunnan": ["land_annam_tonkin", "land_kwangtung", "land_burma"],
        "land_china_tsinghai": ["land_china_sikang", "land_china_szechwan"],
        "land_kwangtung": ["land_china_hunan", "land_china_kweichow", "land_hong_kong"],
        "land_hong_kong": ["land_kwangtung"],
        "land_manchuria_northern": ["land_usr_amur", "land_usr_chita"],
        "land_manchuria_western": ["land_usr_chita"],
        "land_manchuria_eastern": ["land_usr_primorsky_krai"],
        "land_usr_amur": ["land_manchuria_northern", "land_manchuria_eastern"],
        "land_usr_primorsky_krai": ["land_manchuria_eastern"],
        "land_korea": ["land_manchuria_eastern", "land_manchuria_rehe", "land_usr_primorsky_krai"],
    }
    combined_entries = {
        "land_china_tsinghai": ["land_mongolia_ulyassutai", "land_mongolia_central_mongolia", "land_china_sinkiang", "land_china_suiyuan"],
        "land_china_sinkiang": ["land_mongolia_kobdo", "land_mongolia_ulyassutai"],
        "land_china_suiyuan": ["land_china_tsinghai", "land_mongolia_central_mongolia", "land_mongolia_kerulen"],
    }
    for terrain, entries in [("mountain", mountain_entries), (["desert", "mountain"], combined_entries)]:
        for destination, sources in entries.items():
            for source in sources:
                if find_edge(nodes, source, destination) is None:
                    raise ValueError(f"Terrain annotation requires existing border: {source}->{destination}")
                set_edge(nodes, source, destination, border_terrain=deepcopy(terrain))

    # Rivers crossed inside the destination do not necessarily flow through
    # this border. Keep these directional combat flags separate from has_river.
    for source, destination in [
        ("land_china_shensi", "land_china_hopeh"),
        ("land_china_szechwan", "land_china_hopeh"),
        ("land_china_szechwan", "land_china_tsinghai"),
        ("land_china_szechwan", "land_china_sikang"),
        ("land_china_szechwan", "land_china_hunan"),
        ("land_kwangtung", "land_china_hunan"),
        ("land_kwangtung", "land_china_kweichow"),
    ]:
        set_edge(nodes, source, destination, river_crossing=True)

    # Japan home-country borders: Honshu wraps north/west of Tokyo.
    for a, b in (("land_jap_tokyo", "land_jap_honshu"), ("land_jap_honshu", "land_jap_kyushu")):
        link_rail(nodes, a, b, border_terrain="mountain")
        set_edge(nodes, b, a, border_terrain="mountain")
    # Rulebook 1.9: capacity is the printed number; strategic rail is forbidden.
    for a, b, capacity, seas in (
        ("land_jap_honshu", "land_jap_hokkaido", 2, ["sea_p16"]),
        ("land_jap_hokkaido", "land_usr_south_sakhalin", 1, ["sea_p7", "sea_p8", "sea_p16"]),
        ("land_jap_hokkaido", "land_jap_kurile_islands", 1, ["sea_p9", "sea_p16"]),
    ):
        link_land(nodes, a, b, border_terrain="mountain", narrow_crossings=capacity)
        set_edge(nodes, b, a, border_terrain="mountain")
        for source, destination in ((a, b), (b, a)):
            set_edge(nodes, source, destination, narrow_crossing_sea_zones=list(seas))

    link_rail(nodes, "land_luzon_and_the_visayas", "land_mindanao")
    link_rail(nodes, "land_sumatra", "land_java")
    link_rail(nodes, "land_java", "land_borneo")
    link_rail(nodes, "land_borneo", "land_celebes")
    link_rail(nodes, "land_timor", "land_aus_northern_territory")
    link_rail(nodes, "land_dutch_new_guinea", "land_new_guinea")
    link_rail(nodes, "land_new_guinea", "land_new_britain")

    link_rail(nodes, "land_aus_western_australia", "land_aus_northern_territory")
    link_rail(nodes, "land_aus_western_australia", "land_aus_south_australia")
    link_rail(nodes, "land_aus_south_australia", "land_aus_northern_territory")
    link_rail(nodes, "land_aus_south_australia", "land_aus_queensland")
    link_rail(nodes, "land_aus_south_australia", "land_aus_new_south_wales")
    link_rail(nodes, "land_aus_queensland", "land_aus_new_south_wales")
    link_rail(nodes, "land_aus_new_south_wales", "land_aus_tasmania")
    link_rail(nodes, "land_nz_north_island", "land_nz_south_island")

    # USSR west mesh
    link_rail(nodes, "land_usr_kola", "land_usr_karelia")
    link_rail(nodes, "land_usr_kola", "land_usr_northern_russia")
    link_rail(nodes, "land_usr_karelia", "land_usr_northern_russia")
    link_rail(nodes, "land_usr_karelia", "land_usr_leningrad")
    link_rail(nodes, "land_usr_northern_russia", "land_usr_yaroslavl")
    link_rail(nodes, "land_usr_northern_russia", "land_usr_western_russia")

    link_rail(nodes, "land_usr_leningrad", "land_usr_western_russia")
    link_rail(nodes, "land_usr_leningrad", "land_usr_northern_belorussia")
    link_rail(nodes, "land_usr_leningrad", "land_estonia")

    link_rail(nodes, "land_usr_western_russia", "land_usr_yaroslavl")
    link_rail(nodes, "land_usr_western_russia", "land_usr_smolensk")
    link_rail(nodes, "land_usr_western_russia", "land_usr_northern_belorussia")
    link_rail(nodes, "land_usr_western_russia", "land_usr_kaluga_oblast")
    link_rail(nodes, "land_usr_western_russia", "land_usr_moscow", river_crossing=True)

    link_rail(nodes, "land_usr_moscow", "land_usr_smolensk")
    link_rail(nodes, "land_usr_moscow", "land_usr_kaluga_oblast")
    link_rail(nodes, "land_usr_moscow", "land_usr_tula_lipetsk", river_crossing=True)
    link_rail(nodes, "land_usr_moscow", "land_usr_orel_kursk")
    link_rail(nodes, "land_usr_moscow", "land_usr_yaroslavl", river_crossing=True)

    link_rail(nodes, "land_usr_yaroslavl", "land_usr_gorky", river_crossing=True)
    link_rail(nodes, "land_usr_yaroslavl", "land_usr_moscow")

    link_rail(nodes, "land_usr_smolensk", "land_usr_northern_belorussia")
    link_rail(nodes, "land_usr_smolensk", "land_usr_southern_belorussia")
    link_rail(nodes, "land_usr_smolensk", "land_usr_kaluga_oblast")

    link_rail(nodes, "land_usr_northern_belorussia", "land_usr_southern_belorussia")
    link_rail(nodes, "land_usr_northern_belorussia", "land_latvia")

    link_rail(nodes, "land_usr_southern_belorussia", "land_usr_western_ukraine")
    link_rail(nodes, "land_usr_southern_belorussia", "land_usr_kiev")

    link_rail(nodes, "land_usr_western_ukraine", "land_usr_kiev")
    link_rail(nodes, "land_usr_western_ukraine", "land_usr_southern_ukraine")

    link_rail(nodes, "land_usr_kiev", "land_usr_eastern_ukraine", river_crossing=True)
    link_rail(nodes, "land_usr_kiev", "land_usr_southern_ukraine", river_crossing=True)
    link_rail(nodes, "land_usr_kiev", "land_usr_taurida", river_crossing=True)
    link_rail(nodes, "land_usr_kiev", "land_usr_orel_kursk")

    link_rail(nodes, "land_usr_eastern_ukraine", "land_usr_southern_ukraine")
    link_rail(nodes, "land_usr_eastern_ukraine", "land_usr_taurida")
    link_rail(nodes, "land_usr_eastern_ukraine", "land_usr_donets_kuban")
    link_rail(nodes, "land_usr_eastern_ukraine", "land_usr_orel_kursk")
    link_rail(nodes, "land_usr_eastern_ukraine", "land_usr_tula_lipetsk")

    link_rail(nodes, "land_usr_southern_ukraine", "land_usr_taurida")
    link_rail(nodes, "land_usr_southern_ukraine", "land_usr_crimea")

    link_rail(nodes, "land_usr_taurida", "land_usr_crimea")
    link_rail(nodes, "land_usr_taurida", "land_usr_donets_kuban", river_crossing=True)

    link_rail(nodes, "land_usr_crimea", "land_usr_donets_kuban")

    link_rail(nodes, "land_usr_donets_kuban", "land_usr_stalingrad")
    link_rail(nodes, "land_usr_donets_kuban", "land_usr_kalmytskaya")
    link_rail(nodes, "land_usr_donets_kuban", "land_usr_north_caucasia")

    link_rail(nodes, "land_usr_stalingrad", "land_usr_kalmytskaya", river_crossing=True)
    link_rail(nodes, "land_usr_stalingrad", "land_usr_tula_lipetsk")
    link_rail(nodes, "land_usr_stalingrad", "land_usr_saratov", river_crossing=True)
    link_rail(nodes, "land_usr_stalingrad", "land_usr_north_caucasia")

    link_rail(nodes, "land_usr_kalmytskaya", "land_usr_saratov")
    link_rail(nodes, "land_usr_kalmytskaya", "land_usr_north_caucasia")

    link_rail(nodes, "land_usr_north_caucasia", "land_usr_transcaucasia", border_terrain="mountain")
    link_rail(nodes, "land_usr_tula_lipetsk", "land_usr_orel_kursk")
    link_rail(nodes, "land_usr_tula_lipetsk", "land_usr_saratov")
    link_rail(nodes, "land_usr_gorky", "land_usr_tula_lipetsk")
    link_rail(nodes, "land_usr_gorky", "land_usr_saratov")

    # UK rail mesh
    link_rail(nodes, "land_gbr_scotland", "land_gbr_northern_england")
    link_rail(nodes, "land_gbr_northern_england", "land_gbr_southern_england")
    link_rail(nodes, "land_gbr_southern_england", "land_gbr_london")
    link_rail(nodes, "land_gbr_northern_england", "land_gbr_london")

    # Land-sea coast links with ports/docks where visible
    for lid in ["land_gbr_scotland", "land_nor_trondelag", "land_nor_southern_norway"]:
        link_land_sea(nodes, lid, "sea_a6", port=True)
    for lid in ["land_gbr_scotland", "land_nor_southern_norway", "land_denmark"]:
        link_land_sea(nodes, lid, "sea_a10", port=True)

    for lid in ["land_denmark", "land_ger_western_germany", "land_neu_netherlands", "land_neu_belgium", "land_gbr_southern_england", "land_gbr_london"]:
        link_land_sea(nodes, lid, "sea_a23", port=True)

    for lid in ["land_gbr_southern_england", "land_gbr_northern_england", "land_ireland"]:
        link_land_sea(nodes, lid, "sea_a21", port=True)

    for lid in ["land_ireland", "land_fra_normandy", "land_fra_picardy"]:
        link_land_sea(nodes, lid, "sea_a22", port=(lid != "land_fra_normandy"))

    for lid in ["land_denmark", "land_swe_gotaland", "land_ger_konigsberg", "land_ger_eastern_germany", "land_estonia", "land_usr_leningrad"]:
        link_land_sea(nodes, lid, "sea_a12", port=True)

    for lid in ["land_fin_southern_finland", "land_swe_gotaland", "land_estonia", "land_usr_kola"]:
        link_land_sea(nodes, lid, "sea_a13", port=True)

    for lid in ["land_fin_lapland", "land_swe_norrland", "land_usr_kola"]:
        link_land_sea(nodes, lid, "sea_a14", port=False)

    for lid in ["land_fra_aquitaine", "land_esp_basque_country", "land_fra_southern_france"]:
        link_land_sea(nodes, lid, "sea_a28", port=True)

    link_land_sea(nodes, "land_fra_southern_france", "sea_m1", port=True)
    link_land_sea(nodes, "land_esp_catalonia", "sea_m1", naval_facilities=["major_port"])
    link_land_sea(nodes, "land_esp_eastern_andalucia", "sea_m1", port=False)
    link_land_sea(nodes, "land_esp_eastern_andalucia", "sea_m2", naval_facilities=["minor_shipyard"])
    link_land_sea(nodes, "land_esp_western_andalucia", "sea_a44", naval_facilities=["major_port"])
    link_land_sea(nodes, "land_esp_balearic_islands", "sea_m1", port=False)
    link_land_sea(nodes, "land_fra_corsica", "sea_m3", port=True)
    link_land_sea(nodes, "land_ita_sardinia", "sea_m3", port=True)
    link_land_sea(nodes, "land_ita_northern_italy", "sea_m3", port=True)
    link_land_sea(nodes, "land_ita_rome", "sea_m3", port=True)
    link_land_sea(nodes, "land_ita_lazio", "sea_m4", port=True)
    link_land_sea(nodes, "land_ita_southern_italy", "sea_m4", port=True)
    link_land_sea(nodes, "land_ita_southern_italy", "sea_m5", port=True)
    link_land_sea(nodes, "land_yug_western_yugoslavia", "sea_m5", port=True)
    link_land_sea(nodes, "land_albania", "sea_m5", port=True)
    link_land_sea(nodes, "land_gre_macedonia", "sea_m5", port=True)

    link_land_sea(nodes, "land_bulgaria", "sea_m10", port=True)
    link_land_sea(nodes, "land_rom_bessarabia", "sea_m10", port=True)
    link_land_sea(nodes, "land_usr_crimea", "sea_m10", port=True)
    link_land_sea(nodes, "land_tur_istanbul", "sea_m10", port=True, canal="Turkish Straits")

    link_land_sea(nodes, "land_tur_karadeniz", "sea_m11", port=True)
    link_land_sea(nodes, "land_tur_akdeniz", "sea_m11", port=False)
    link_land_sea(nodes, "land_usr_taurida", "sea_m11", port=True)
    link_land_sea(nodes, "land_usr_crimea", "sea_m11", port=True)
    link_land_sea(nodes, "land_usr_north_caucasia", "sea_m11", port=True)
    link_land_sea(nodes, "land_usr_transcaucasia", "sea_m11", port=True)

    link_land_sea(nodes, "land_usr_transcaucasia", "sea_m12", port=False)
    link_land_sea(nodes, "land_azerbaijan", "sea_m12", port=False)

    link_land_sea(nodes, "land_syria", "sea_m9", port=True)
    link_land_sea(nodes, "land_transjordan", "sea_m9", port=True)
    link_land_sea(nodes, "land_southern_iraq", "sea_i7", port=True)
    link_land_sea(nodes, "land_kuwait", "sea_i7", port=True)
    link_land_sea(nodes, "land_iran_southern_iran", "sea_i7", port=True)
    link_land_sea(nodes, "land_iran_southern_iran", "sea_i6", port=True)
    link_land_sea(nodes, "land_saudi_arabia", "sea_i3", port=False)
    link_land_sea(nodes, "land_saudi_arabia", "sea_i6", port=False)
    link_land_sea(nodes, "land_qatar", "sea_i7", port=True)
    link_land_sea(nodes, "land_oman", "sea_i6", port=True)
    link_land_sea(nodes, "land_aden", "sea_i3", port=True)
    link_rail(nodes, "land_saudi_arabia", "land_oman", border_terrain="desert")
    link_rail(nodes, "land_saudi_arabia", "land_aden", border_terrain="desert")
    link_rail(nodes, "land_saudi_arabia", "land_qatar", border_terrain="desert")
    link_rail(nodes, "land_qatar", "land_oman", border_terrain="desert")

    link_land_sea(nodes, "land_india_maharashtra", "sea_i6", port=True)
    link_land_sea(nodes, "land_india_southern_india", "sea_i6", port=True)
    link_land_sea(nodes, "land_india_southern_india", "sea_i11", port=True)
    link_land_sea(nodes, "land_india_calcutta", "sea_i11", port=True)
    link_land_sea(nodes, "land_india_ceylon", "sea_i6", port=True)
    link_land_sea(nodes, "land_india_ceylon", "sea_i11", port=True)
    link_land_sea(nodes, "land_burma", "sea_i11", port=True)
    link_rail(nodes, "land_india_southern_india", "land_india_ceylon")

    # Canadian coast audit: explicit landing terrain, no inferred ports.
    for land, seas, entry_terrain in [
        ("land_can_yukon_territory", ["sea_p1"], ["tundra", "mountain"]),
        ("land_can_district_of_mackenzie", ["sea_p1"], ["tundra", "mountain"]),
        ("land_can_queen_charlotte_islands", ["sea_p6"], "mountain"),
        ("land_can_british_columbia", ["sea_p6", "sea_p13"], "mountain"),
        ("land_can_district_of_keewatin", ["sea_a1"], "tundra"),
        ("land_can_baffin_island", ["sea_a1", "sea_a2"], "tundra"),
        ("land_can_manitoba", ["sea_a1"], "normal"),
        ("land_can_ontario", ["sea_a1", "sea_a24"], "normal"),
        ("land_can_quebec", ["sea_a1", "sea_a18"], "normal"),
        ("land_can_nova_scotia", ["sea_a18", "sea_a25"], "normal"),
        ("land_can_labrador", ["sea_a2", "sea_a15", "sea_a18"], "normal"),
        ("land_can_newfoundland", ["sea_a18"], "normal"),
        ("land_can_st_pierre_island", ["sea_a18"], "normal"),
    ]:
        for sea in seas:
            link_land_sea(nodes, land, sea)
            set_edge(nodes, sea, land, border_terrain=entry_terrain)

    for land, sea, facilities, railway in [
        ("land_can_british_columbia", "sea_p13", ["major_port", "minor_shipyard"], False),
        ("land_can_ontario", "sea_a1", ["minor_port"], True),
        ("land_can_quebec", "sea_a1", ["minor_port"], False),
        ("land_can_quebec", "sea_a18", ["major_port", "minor_shipyard"], False),
        ("land_can_nova_scotia", "sea_a18", ["major_port", "minor_shipyard"], True),
    ]:
        # Update both sides without resetting the explicit landing terrain.
        for src, dst in ((land, sea), (sea, land)):
            set_edge(nodes, src, dst, naval_facilities=facilities, railway_connection=railway)

    # Other Americas coast/port links.
    link_land_sea(nodes, "land_usa_great_lakes", "sea_a24", port=True)

    link_land_sea(nodes, "land_usa_pacific_northwest", "sea_p6", port=True)
    link_land_sea(nodes, "land_usa_western_united_states", "sea_p25", port=False)
    link_land_sea(nodes, "land_usa_san_francisco", "sea_p28", port=True)
    link_land_sea(nodes, "land_usa_southwest_united_states", "sea_p30", port=True)
    link_land_sea(nodes, "land_mex_western_mexico", "sea_p30", port=True)
    link_land_sea(nodes, "land_mex_western_mexico", "sea_p31", port=True)

    link_land_sea(nodes, "land_usa_new_york", "sea_a25", port=True)
    link_land_sea(nodes, "land_usa_washington_dc", "sea_a26", port=True)
    link_land_sea(nodes, "land_usa_the_carolinas", "sea_a26", port=True)
    link_land_sea(nodes, "land_usa_southeastern_united_states", "sea_a31", port=True)
    link_land_sea(nodes, "land_usa_new_orleans", "sea_a36", port=True)
    link_land_sea(nodes, "land_bermuda", "sea_a31", port=True)
    link_land_sea(nodes, "land_cuba", "sea_a36", port=True)
    link_land_sea(nodes, "land_hispaniola", "sea_a36", port=True)
    link_land_sea(nodes, "land_puerto_rico", "sea_a36", port=True)
    link_land_sea(nodes, "land_panama", "sea_a36", port=True)
    link_land_sea(nodes, "land_panama", "sea_p31", port=True, canal="Panama Canal")
    link(nodes, "sea_a36", "sea_p31", border_terrain="sea", canal_or_strait="Panama Canal")

    link_land_sea(nodes, "land_colombia", "sea_a36", port=True)
    link_land_sea(nodes, "land_venezuela", "sea_a36", port=True)
    link_land_sea(nodes, "land_guyana", "sea_a38", port=True)
    link_land_sea(nodes, "land_suriname", "sea_a38", port=True)
    link_land_sea(nodes, "land_french_guiana", "sea_a38", port=True)
    link_land_sea(nodes, "land_brazil_caatinga", "sea_a38", port=True)
    link_land_sea(nodes, "land_brazil_rio_de_janeiro", "sea_a39", port=True)
    link_land_sea(nodes, "land_brazil_pampas", "sea_a39", port=True)
    link_land_sea(nodes, "land_uruguay", "sea_a39", port=True)
    link_land_sea(nodes, "land_buenos_aires", "sea_a40", port=True)
    link_land_sea(nodes, "land_patagonia", "sea_a40", port=True)
    link_land_sea(nodes, "land_chile", "sea_p31", port=True)

    # Africa coast/port links
    link_land_sea(nodes, "land_french_morocco", "sea_a28", port=True)
    link_land_sea(nodes, "land_spanish_morocco", "sea_a28", port=True)
    link_land_sea(nodes, "land_northern_algeria", "sea_m2", port=True)
    link_land_sea(nodes, "land_tunisia", "sea_m2", port=True)
    link_land_sea(nodes, "land_tripoli", "sea_m4", port=True)
    link_land_sea(nodes, "land_tobruk", "sea_m9", port=True)
    link_land_sea(nodes, "land_tobruk", "sea_m8", port=True)
    link_land_sea(nodes, "land_western_egypt", "sea_m9", port=True)
    link_land_sea(nodes, "land_lower_egypt", "sea_m9", port=True)
    link_land_sea(nodes, "land_upper_egypt", "sea_i5", port=True, canal="Suez Canal")
    link_land_sea(nodes, "land_lower_egypt", "sea_i5", port=True, canal="Suez Canal")
    link(nodes, "sea_m9", "sea_i5", border_terrain="sea", canal_or_strait="Suez Canal")

    link_land_sea(nodes, "land_eritrea", "sea_i5", port=True)
    link_land_sea(nodes, "land_french_somaliland", "sea_i5", port=True)
    link_land_sea(nodes, "land_british_somaliland", "sea_i4", port=True)
    link_land_sea(nodes, "land_italian_somaliland", "sea_i4", port=True)
    link_land_sea(nodes, "land_tanganyika", "sea_i4", port=True)
    link_land_sea(nodes, "land_portuguese_east_africa", "sea_i4", port=True)
    link_land_sea(nodes, "land_madagascar", "sea_i4", port=True)
    link_land_sea(nodes, "land_mauritius", "sea_i4", port=True)
    link_land_sea(nodes, "land_seychelles", "sea_i4", port=True)

    link_land_sea(nodes, "land_dahomey", "sea_a38", port=True)
    link_land_sea(nodes, "land_nigeria", "sea_a38", port=True)
    link_land_sea(nodes, "land_cameroon", "sea_a38", port=True)
    link_land_sea(nodes, "land_angola", "sea_a39", port=True)
    link_land_sea(nodes, "land_southwest_africa", "sea_a39", port=True)
    link_land_sea(nodes, "land_cape_town", "sea_a40", port=True)
    link_land_sea(nodes, "land_south_africa", "sea_a40", port=True)

    # East Asia + Oceania coast/port links
    link_land_sea(nodes, "land_usr_kamchatka", "sea_p2", port=False)
    link_land_sea(nodes, "land_usr_kamchatka", "sea_p9", port=False, narrow=True, narrow_crossings=1)
    link_land_sea(nodes, "land_usr_magadan", "sea_p2", port=False)
    link_land_sea(nodes, "land_usr_north_sakhalin", "sea_p2", port=False)
    link_land_sea(nodes, "land_usr_south_sakhalin", "sea_p8", port=True)
    link_land_sea(nodes, "land_usr_primorsky_krai", "sea_p7", port=True)
    # Audited Japanese coasts. Narrow-crossing capacities belong to land pairs,
    # not every amphibious movement over these coast edges.
    japan_coasts = [
        ("land_jap_tokyo", "sea_p16", ["major_shipyard"], True, None),
        ("land_jap_honshu", "sea_p15", ["major_shipyard", "major_shipyard"], True,
         ["facility_honshu_northwest_major_shipyard", "facility_honshu_south_major_shipyard"]),
        ("land_jap_honshu", "sea_p16", ["major_port"], True, None),
        ("land_jap_hokkaido", "sea_p7", ["major_port"], True, None),
        ("land_jap_hokkaido", "sea_p15", [], False, None),
        ("land_jap_hokkaido", "sea_p16", [], False, None),
        ("land_jap_kyushu", "sea_p15", ["major_port", "major_shipyard"], True, None),
        ("land_jap_okinawa", "sea_p33", ["minor_port", "seaplane_base"], False, None),
    ]
    for land, sea, facilities, railway, ids in japan_coasts:
        link_land_sea(nodes, land, sea, naval_facilities=facilities,
                      naval_facility_ids=ids, railway_connection=railway)
        set_edge(nodes, sea, land, border_terrain="mountain")
    link_land_sea(nodes, "land_jap_kurile_islands", "sea_p9", port=False, narrow=True, narrow_crossings=1)
    link_land_sea(nodes, "land_jap_volcanic_islands", "sea_p34", port=False)
    link_land_sea(nodes, "land_korea", "sea_p15", port=False)
    link_land_sea(nodes, "land_korea", "sea_p14", port=True, railway_connection=True)
    link_land_sea(nodes, "land_china_hopeh", "sea_p14", port=False)
    link_land_sea(nodes, "land_china_beiping", "sea_p14", port=True, railway_connection=True, confidence=0.78)
    link_land_sea(nodes, "land_manchuria_rehe", "sea_p14", naval_facilities=["major_port"], railway_connection=True)
    link_land_sea(
        nodes,
        "land_china_shantung",
        "sea_p14",
        naval_facilities=["major_port", "minor_dockyard"],
    )
    link_land_sea(
        nodes,
        "land_china_nanking",
        "sea_p14",
        naval_facilities=["major_port"],
        naval_facility_id="port_nanking_major",
        railway_connection=True,
    )
    link_land_sea(
        nodes,
        "land_china_nanking",
        "sea_p32",
        naval_facilities=["major_port"],
        naval_facility_id="port_nanking_major",
        railway_connection=True,
    )
    link_land_sea(nodes, "land_china_hunan", "sea_p32")
    link_land_sea(nodes, "land_formosa", "sea_p32", naval_facilities=["major_port"])
    link_land_sea(nodes, "land_formosa", "sea_p41", port=False)
    link_land_sea(nodes, "land_hainan", "sea_p41", port=False)
    link_land_sea(nodes, "land_kwangtung", "sea_p41", naval_facilities=["major_port"],
                  railway_connection=True)
    link_land_sea(nodes, "land_annam_tonkin", "sea_p41", naval_facilities=["minor_port"], railway_connection=True)
    set_edge(nodes, "sea_p41", "land_annam_tonkin", border_terrain="jungle")
    link_land_sea(
        nodes,
        "land_hong_kong",
        "sea_p41",
        naval_facilities=["major_dockyard"],
        naval_facility_id="facility_hong_kong_major_dockyard",
        railway_connection=True,
    )
    for land, seas in [
        ("land_korea", ["sea_p14", "sea_p15"]),
        ("land_formosa", ["sea_p32", "sea_p41"]),
        ("land_kwangtung", ["sea_p41"]),
        ("land_hainan", ["sea_p41"]),
        ("land_hong_kong", ["sea_p41"]),
    ]:
        for sea in seas:
            set_edge(nodes, sea, land, border_terrain="mountain")

    # Only the sea graph reviewed with the China/Japan theatre is normalized.
    for sea in ("sea_p7", "sea_p14", "sea_p15", "sea_p16", "sea_p32", "sea_p33", "sea_p41"):
        for edge in nodes[sea]["neighbors"]:
            neighbor = edge["neighbor_id"]
            if nodes[neighbor]["type"] == "sea":
                set_edge(nodes, sea, neighbor, border_terrain="sea")
                set_edge(nodes, neighbor, sea, border_terrain="sea")

    link_land_sea(nodes, "land_cochinchina", "sea_p50", naval_facilities=["major_port"])
    link_land_sea(nodes, "land_siam", "sea_p50", port=False)
    link_land_sea(nodes, "land_british_malaya", "sea_p50", naval_facilities=["major_dockyard"])
    link_land_sea(nodes, "land_british_malaya", "sea_i12", port=False)
    link_land_sea(nodes, "land_sarawak", "sea_p50", port=False)
    link_land_sea(nodes, "land_sarawak", "sea_p51", port=False)
    link_land_sea(nodes, "land_luzon_and_the_visayas", "sea_p42", port=True)
    link_land_sea(nodes, "land_luzon_and_the_visayas", "sea_p41", port=False)
    set_edge(nodes, "sea_p41", "land_luzon_and_the_visayas", border_terrain="jungle")
    link_land_sea(nodes, "land_luzon_and_the_visayas", "sea_p50", naval_facilities=["submarine_base"])
    link_land_sea(nodes, "land_mindanao", "sea_p50", naval_facilities=["major_port"])
    link_land_sea(nodes, "land_mindanao", "sea_p42", port=False)
    link_land_sea(nodes, "land_mindanao", "sea_p52", port=True)
    link_land_sea(nodes, "land_palau", "sea_p44", port=False)
    link_land_sea(nodes, "land_guam", "sea_p43", port=True)
    link_land_sea(nodes, "land_jap_mariana_islands", "sea_p43", port=True)
    link_land_sea(nodes, "land_jap_caroline_islands", "sea_p46", port=False)
    link_land_sea(nodes, "land_usa_wake_island", "sea_p36", port=True)
    link_land_sea(nodes, "land_sumatra", "sea_p50", naval_facilities=["minor_port"])
    link_land_sea(nodes, "land_sumatra", "sea_p59", port=True)
    link_land_sea(nodes, "land_java", "sea_p59", port=True)
    link_land_sea(nodes, "land_borneo", "sea_p59", port=True)
    link_land_sea(nodes, "land_celebes", "sea_p60", port=True)
    link_land_sea(nodes, "land_timor", "sea_p61", port=True)
    link_land_sea(nodes, "land_dutch_new_guinea", "sea_p61", port=True)
    link_land_sea(nodes, "land_new_guinea", "sea_p63", port=True)
    link_land_sea(nodes, "land_new_britain", "sea_p63", port=True)
    link_land_sea(nodes, "land_aus_western_australia", "sea_i6", port=True)
    link_land_sea(nodes, "land_aus_northern_territory", "sea_p61", port=True)
    link_land_sea(nodes, "land_aus_queensland", "sea_p62", port=True)
    link_land_sea(nodes, "land_aus_new_south_wales", "sea_p68", port=True)
    link_land_sea(nodes, "land_aus_tasmania", "sea_p68", port=True)
    link_land_sea(nodes, "land_nz_north_island", "sea_p69", port=True)
    link_land_sea(nodes, "land_nz_south_island", "sea_p69", port=True)
    link_land_sea(nodes, "land_new_caledonia", "sea_p65", port=True)
    link_land_sea(nodes, "land_fiji", "sea_p65", port=True)
    link_land_sea(nodes, "land_new_hebrides", "sea_p65", port=True)

    # Denmark straits and canal/strait annotations
    link(nodes, "sea_a10", "sea_a11", border_terrain="sea", canal_or_strait="Danish Straits")
    link(nodes, "sea_a11", "sea_a12", border_terrain="sea", canal_or_strait="Danish Straits")
    link(nodes, "land_denmark", "land_swe_gotaland", border_terrain="coast", narrow_crossing=True, canal_or_strait="Danish Straits")

    # Turkish straits (treated as canal in rules)
    link(nodes, "sea_m10", "sea_m11", border_terrain="sea", canal_or_strait="Turkish Straits")

    # Kaiser-Wilhelm Canal note between North Sea and Baltic adjacency near Western Germany
    link(nodes, "sea_a23", "sea_a12", border_terrain="sea", canal_or_strait="Kaiser-Wilhelm Kanal")

    # Ports in Germany/France/UK linked on both relevant seas
    link_land_sea(nodes, "land_ger_western_germany", "sea_a12", port=True, canal="Kaiser-Wilhelm Kanal")
    link_land_sea(nodes, "land_fra_normandy", "sea_a23", port=True)
    link_land_sea(nodes, "land_fra_picardy", "sea_a23", port=True)

    # Clean neighbors: sort and dedupe per node
    for nid, node in nodes.items():
        node_facilities = normalize_node_facility_types(node.get("node_facilities"))
        node_facility_ids = node.get("node_facility_ids") or []
        if isinstance(node_facility_ids, str):
            node_facility_ids = [node_facility_ids]
        else:
            node_facility_ids = list(node_facility_ids)

        if node_facilities and not node_facility_ids:
            node_part = zone_name_part(nid)
            node_facility_ids = [f"facility_{node_part}_{facility}" for facility in node_facilities]

        if len(node_facility_ids) != len(node_facilities):
            raise ValueError(
                f"Node {nid} node_facility_ids length ({len(node_facility_ids)}) "
                f"must match node_facilities length ({len(node_facilities)})."
            )

        node["node_facilities"] = node_facilities
        node["node_facility_ids"] = node_facility_ids

        seen = {}
        for e in node.get("neighbors", []):
            seen[e["neighbor_id"]] = e
        node["neighbors"] = [seen[k] for k in sorted(seen.keys())]

        for edge in node["neighbors"]:
            facilities = edge.get("naval_facilities") or []
            if edge.get("port_or_dock_connection") and not facilities:
                facilities = ["minor_port"]

            land_node = nid if nid.startswith("land_") else (edge["neighbor_id"] if edge["neighbor_id"].startswith("land_") else nid)
            facilities, facility_ids = normalize_naval_facility_instances(
                facilities, edge.get("naval_facility_ids"), land_node
            )

            edge["naval_facilities"] = facilities
            edge["naval_facility_ids"] = facility_ids
            edge["port_or_dock_connection"] = bool(facilities)

    # Preserve reciprocal infrastructure, with independently unknown approaches.
    for src, node in list(nodes.items()):
        for e in list(node.get("neighbors", [])):
            dst = e["neighbor_id"]
            if dst not in nodes:
                continue
            revs = [x for x in nodes[dst].get("neighbors", []) if x["neighbor_id"] == src]
            if not revs:
                reverse_defaults = {k: deepcopy(v) for k, v in e.items() if k != "neighbor_id"}
                if "border_terrain" in reverse_defaults:
                    reverse_defaults["border_terrain"] = None
                if "river_crossing" in reverse_defaults:
                    reverse_defaults["river_crossing"] = None
                set_edge(nodes, dst, src, **reverse_defaults)

    # Apply reviewed facts, then derive gauge transitions from printed gauges.
    try:
        from tools.world_map_authoring import apply_authoring, classify_unused_fields, validate_world
        from tools.world_map_features import apply_features
    except ModuleNotFoundError:  # Direct execution from the tools directory.
        from world_map_authoring import apply_authoring, classify_unused_fields, validate_world
        from world_map_features import apply_features
    doc["nodes"] = nodes
    review = apply_authoring(doc)
    apply_features(doc)
    validate_world(doc)
    classify_unused_fields(doc, review)

    # Deterministic node ordering
    doc["nodes"] = {k: doc["nodes"][k] for k in sorted(doc["nodes"])}

    with open(OUTPUT, "w", encoding="utf-8", newline="\n") as f:
        json.dump(doc, f, ensure_ascii=True, indent=2)

    review_output = OUTPUT.with_name(OUTPUT.stem + "_review.json")
    review_output.write_text(json.dumps(review, ensure_ascii=False, indent=2) + "\n", encoding="utf-8", newline="\n")

    print(f"Wrote {OUTPUT} with {len(doc['nodes'])} nodes")


if __name__ == "__main__":
    build()
