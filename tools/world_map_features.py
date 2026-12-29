"""Build reviewed world features without turning special routes into neighbors.

The authoring document is deliberately independent of the historical audit
reports. Unknown geography is recorded as unknown, never supplied by a nation
name, a convenient graph path, or an unreviewed reverse direction.
"""

from copy import deepcopy
import hashlib
import json
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
FEATURE_SOURCE = ROOT / "game_content/maps/authoring/geographic_features.json"
RAIL_SOURCE = FEATURE_SOURCE.with_name("rail_regions.json")
RULES_PROFILE = "game_content/rules/map_geography_rules.json"
FEATURE_LAYERS = (
    "convoy_lines", "passages", "exceptional_routes", "narrow_crossings",
    "coast_restrictions",
)
NODE_REFERENCE_FIELDS = {
    "node_id", "land_id", "sea_id", "source_sea_id", "target_land_id",
    "land_ids", "controlling_land_ids", "sea_endpoints", "access_land_ids",
    "endpoint_ids", "via_land_ids", "blocking_sea_ids", "sea_zone_ids",
    "ordinary_edge_pairs",
}


def node_references(record):
    """Return explicit geographic references, without interpreting prose/IDs."""
    found = set()

    def flatten(value):
        if isinstance(value, str):
            found.add(value)
        elif isinstance(value, list):
            for item in value:
                flatten(item)

    def visit(value):
        if isinstance(value, dict):
            for key, item in value.items():
                if key in NODE_REFERENCE_FIELDS:
                    flatten(item)
                elif key not in ("evidence", "source", "legacy_claim"):
                    visit(item)
        elif isinstance(value, list):
            for item in value:
                visit(item)

    visit(record)
    return found


def _edges(nodes):
    return {
        (node_id, edge["neighbor_id"]): edge
        for node_id, node in nodes.items() for edge in node["neighbors"]
    }


def _require_nodes(nodes, node_ids, kind=None):
    for node_id in node_ids:
        if node_id not in nodes:
            raise ValueError(f"Geographic feature references missing node: {node_id}")
        if kind is not None and nodes[node_id]["type"] != kind:
            raise ValueError(f"Geographic feature requires {kind} node: {node_id}")


def _validate_transit_paths(crossing, nodes, edges, facilities):
    """A physical intersection is valid only on an existing border or facility access."""
    identity = crossing["id"]
    blockers = set(crossing["blocking_sea_ids"])
    paths = crossing.get("naval_transit_paths")
    if not isinstance(paths, list) or crossing.get("naval_transit_paths_review_status") != "reviewed":
        raise ValueError(f"{identity}: missing naval path review")
    seen = set()
    for path in paths:
        kind = path.get("kind") if isinstance(path, dict) else None
        if kind == "sea_border":
            seas = path.get("sea_zone_ids")
            if (not isinstance(seas, list) or len(seas) != 2
                    or any(not isinstance(s, str) for s in seas) or seas[0] == seas[1]):
                raise ValueError(f"{identity}: invalid naval border")
            _require_nodes(nodes, seas, "sea")
            a, b = sorted(seas)
            if (a, b) not in edges or (b, a) not in edges or not blockers.intersection(seas):
                raise ValueError(f"{identity}: naval border must exist and touch a blocking sea")
            key = kind, a, b
        elif kind == "facility_access":
            facility_id = path.get("facility_id")
            facility = facilities.get(facility_id) if isinstance(facility_id, str) else None
            sea = path.get("sea_id")
            if (not facility or facility["land_id"] != path.get("land_id")
                    or sea not in facility["sea_accesses"] or sea not in blockers):
                raise ValueError(f"{identity}: invalid crossing facility access")
            key = kind, facility_id, sea
        else:
            raise ValueError(f"{identity}: unknown naval path type")
        if key in seen:
            raise ValueError(f"{identity}: duplicate naval path")
        seen.add(key)


def validate_features(document):
    """Validate complete feature references and their physical prerequisites."""
    nodes = document["nodes"]
    edges = _edges(nodes)
    for (a, b), edge in edges.items():
        if not {"river_channel_id", "river_channel_ids", "river_banks"}.intersection(edge):
            continue
        _require_nodes(nodes, (a, b), "land")
        if edge.get("has_river") is not True:
            raise ValueError(f"River details require a river route: {a}->{b}")
        channel = edge.get("river_channel_id")
        if "river_channel_id" in edge and not (isinstance(channel, str) and channel.strip()):
            raise ValueError(f"Invalid river channel: {a}->{b}")
        if "river_channel_ids" in edge:
            alternatives = edge["river_channel_ids"]
            if ("river_channel_id" in edge or not isinstance(alternatives, list)
                    or len(alternatives) < 2 or any(not isinstance(v, str) or not v.strip() for v in alternatives)
                    or len(set(alternatives)) != len(alternatives)):
                raise ValueError(f"Invalid parallel river channels: {a}->{b}")
        banks = edge.get("river_banks", [])
        if (not isinstance(banks, list) or any(not isinstance(bank, str) for bank in banks)
                or len(set(banks)) != len(banks)):
            raise ValueError(f"Invalid river banks: {a}->{b}")
        _require_nodes(nodes, banks, "land")
    if "facilities" in document:
        registry = document["facilities"]
        if not isinstance(registry, dict):
            raise ValueError("facilities must be an ID-keyed registry")
        for identity, facility in registry.items():
            if not isinstance(facility, dict) or facility.get("id") != identity:
                raise ValueError(f"Canonical facility key/ID mismatch: {identity}")
            _require_nodes(nodes, [facility["land_id"]], "land")
            _require_nodes(nodes, facility["sea_accesses"], "sea")
            if len(set(facility["sea_accesses"])) != len(facility["sea_accesses"]):
                raise ValueError(f"Duplicate sea access for facility: {identity}")
            for sea in facility["sea_accesses"]:
                pair = facility["land_id"], sea
                if pair not in edges:
                    raise ValueError(f"Facility sea access has no coast: {identity}, {sea}")
                edge = edges[pair]
                if identity not in edge.get("naval_facility_ids", []):
                    raise ValueError(f"Facility access is absent from compatibility coast: {identity}, {sea}")
        for (left, right), edge in edges.items():
            for kind, identity in zip(edge.get("naval_facilities", []), edge.get("naval_facility_ids", [])):
                facility = registry.get(identity)
                if facility is None or facility.get("type") != kind:
                    raise ValueError(f"Coast references absent or differently typed facility: {identity}")
                sea = right if nodes[right]["type"] == "sea" else left
                land = left if nodes[left]["type"] == "land" else right
                if facility["land_id"] != land or sea not in facility["sea_accesses"]:
                    raise ValueError(f"Coast disagrees with canonical facility access: {identity}")
    all_ids = set()
    for layer in FEATURE_LAYERS:
        records = document.get(layer, [])
        if not isinstance(records, list):
            raise ValueError(f"{layer} must be a list")
        for record in records:
            if not isinstance(record, dict) or not isinstance(record.get("id"), str):
                raise ValueError(f"{layer} records need an ID")
            identity = record["id"]
            if identity in all_ids:
                raise ValueError(f"Duplicate geographic feature ID: {identity}")
            all_ids.add(identity)
            _require_nodes(nodes, node_references(record))

    for route in document.get("convoy_lines", []):
        seas = route["sea_zone_ids"]
        if not seas or len(seas) != len(set(seas)):
            raise ValueError(f"{route['id']}: convoy needs a non-repeating ordered sea path")
        _require_nodes(nodes, seas, "sea")
        for left, right in zip(seas, seas[1:]):
            if (left, right) not in edges or (right, left) not in edges:
                raise ValueError(f"{route['id']}: convoy path lacks {left} <-> {right}")
        endpoints = route.get("endpoints", [])
        if len(endpoints) != 2:
            raise ValueError(f"{route['id']}: convoy needs two resolved endpoints")
        for endpoint, sea in zip(endpoints, (seas[0], seas[-1])):
            node_id = endpoint.get("node_id")
            if endpoint.get("kind") not in ("land", "sea") or node_id not in nodes:
                raise ValueError(f"{route['id']}: unresolved convoy endpoint")
            _require_nodes(nodes, [node_id], endpoint["kind"])
            if endpoint["kind"] == "sea" and node_id != sea:
                raise ValueError(f"{route['id']}: sea endpoint differs from path terminal")
            if endpoint["kind"] == "land" and (node_id, sea) not in edges:
                raise ValueError(f"{route['id']}: land endpoint has no terminal coast")
        cap = route.get("maximum_ipp_loss")
        if cap is not None and (type(cap) is not int or cap < 0):
            raise ValueError(f"{route['id']}: invalid convoy loss cap")
        if (cap is None) != (route.get("loss_cap_status") == "no_numeric_cap_printed"):
            raise ValueError(f"{route['id']}: convoy loss-cap status disagrees")

    for passage in document.get("passages", []):
        _require_nodes(nodes, passage["controlling_land_ids"], "land")
        _require_nodes(nodes, passage["sea_endpoints"], "sea")
        for left, right in passage["ordinary_edge_pairs"]:
            if (left, right) not in edges or (right, left) not in edges:
                raise ValueError(f"{passage['id']}: missing passage access {left} <-> {right}")

    covered = set()
    for crossing in document.get("narrow_crossings", []):
        lands, seas = crossing["land_ids"], crossing["blocking_sea_ids"]
        _require_nodes(nodes, lands, "land")
        _require_nodes(nodes, seas, "sea")
        if (len(lands) != 2 or len(set(lands)) != 2 or not seas or len(set(seas)) != len(seas)
                or type(crossing["unit_capacity"]) is not int or crossing["unit_capacity"] <= 0):
            raise ValueError(f"{crossing['id']}: invalid endpoints, blocking seas or capacity")
        for pair in (tuple(lands), tuple(reversed(lands))):
            edge = edges.get(pair)
            if (pair in covered or not edge or not edge.get("narrow_crossing")
                    or edge.get("narrow_crossing_id") != crossing["id"]
                    or edge.get("railway_connection") is not False
                    or edge.get("narrow_crossings") != crossing["unit_capacity"]
                    or edge.get("unit_capacity") != crossing["unit_capacity"]
                    or edge.get("narrow_crossing_sea_zones") != seas):
                raise ValueError(f"{crossing['id']}: crossing disagrees with land edge {pair}")
            covered.add(pair)
        _validate_transit_paths(crossing, nodes, edges, document.get("facilities", {}))
    if "narrow_crossings" in document:
        if covered != {pair for pair, edge in edges.items() if edge.get("narrow_crossing")}:
            raise ValueError("Missing narrow crossing record for a marked land edge")

    for restriction in document.get("coast_restrictions", []):
        pair = restriction["source_sea_id"], restriction["target_land_id"]
        _require_nodes(nodes, [pair[0]], "sea")
        _require_nodes(nodes, [pair[1]], "land")
        if pair not in edges:
            raise ValueError(f"{restriction['id']}: restricted coast is missing")

    for route in document.get("exceptional_routes", []):
        if route.get("ordinary_adjacency") is not False:
            raise ValueError(f"{route['id']}: exceptional route cannot grant ordinary adjacency")
        if route["kind"] == "naval_special_transit":
            left, right = route["endpoint_ids"]
            if (left, right) in edges:
                raise ValueError(f"{route['id']}: restricted transit was added as an ordinary neighbor")


def _rail_review_status(unassigned):
    if any(row["status"] == "awaiting_ruling" for row in unassigned.values()):
        return "awaiting_ruling"
    if any(row["status"] == "construction_only" for row in unassigned.values()):
        return "construction_only"
    return "confirmed"


def rail_geography(nodes, region_ids, regions, exceptions=()):
    """Account for every land zone without assigning capacity from possession."""
    if set(regions) != set(region_ids):
        raise ValueError("Rail regions disagree with the capacity table")
    memberships = {key: None for key, node in nodes.items() if node["type"] == "land"}
    for region, lands in regions.items():
        _require_nodes(nodes, lands, "land")
        for land in lands:
            if memberships[land] is not None:
                raise ValueError(f"Duplicate rail region for {land}")
            memberships[land] = region
    unassigned = {}
    for row in exceptions:
        status = row["status"]
        if status == "construction_only":
            candidates = row.get("candidate_region_ids")
            if not candidates or not set(candidates) <= set(region_ids):
                raise ValueError("Invalid candidate rail region")
        elif status != "awaiting_ruling" or not row.get("ruling_id"):
            raise ValueError("Invalid rail region exception")
        _require_nodes(nodes, row["land_ids"], "land")
        for land in row["land_ids"]:
            if memberships[land] or land in unassigned:
                raise ValueError(f"Duplicate rail region exception for {land}")
            unassigned[land] = {k: row[k] for k in ("status", "ruling_id", "candidate_region_ids") if k in row}
    for land, region in memberships.items():
        if region:
            continue
        links = [e for e in nodes[land]["neighbors"] if nodes[e["neighbor_id"]]["type"] == "land"]
        route = any(e["railway_connection"] or e["has_river"] for e in links)
        border = any(e["passable"] and not e["narrow_crossing"] for e in links)
        if land not in unassigned:
            if route or border:
                raise ValueError(f"Missing rail region review for {land}")
            unassigned[land] = {"status": "not_applicable"}
        elif unassigned[land]["status"] == "construction_only" and (route or not border):
            raise ValueError(f"Recheck rail region after route change in {land}")
    return {
        "region_ids": region_ids,
        "membership_review_status": _rail_review_status(unassigned),
        "memberships": memberships,
        "unassigned": dict(sorted(unassigned.items())),
        "rule_id": "strategic_rail",
        "notes": "RB §11.2 p74. Only memberships supply a region. Unassigned records explain nulls. Candidates are for review if track is built.",
    }


def apply_features(document):
    """Apply global approved facts after the regional graph corrections."""
    raw = FEATURE_SOURCE.read_bytes()
    authored = json.loads(raw)
    nodes = document["nodes"]
    edges = _edges(nodes)

    for node_id, node in nodes.items():
        if node["type"] == "sea":
            node["name"] = node_id.removeprefix("sea_").upper()
            node["original_owner"] = None
            node["current_owner"] = None
            node["is_city"] = False
            node["is_capital"] = False
            node["is_victory_city"] = False
            for edge in node["neighbors"]:
                if nodes[edge["neighbor_id"]]["type"] == "sea":
                    edge["border_terrain"] = "sea"
    for update in authored["victory_city_updates"]:
        nodes[update["node_id"]]["is_victory_city"] = update["is_victory_city"]

    for layer in ("convoy_lines", "passages", "exceptional_routes", "coast_restrictions"):
        document[layer] = deepcopy(authored[layer])

    # Old free-text annotations mixed controllers, coasts and actual transits.
    # Their replacement is a typed feature; keep only the verified edge aliases.
    for edge in edges.values():
        edge["canal_or_strait"] = None
        edge.pop("passage_ids", None)
        edge.pop("special_fortification", None)
    for passage in document["passages"]:
        for left, right in passage["ordinary_edge_pairs"]:
            for pair in ((left, right), (right, left)):
                if pair not in edges:
                    raise ValueError(f"{passage['id']}: missing reviewed access edge {pair}")
                edges[pair]["canal_or_strait"] = passage["name"]
                edges[pair]["passage_ids"] = [passage["id"]]

    crossings = []
    centers = set()
    for row in authored["narrow_crossings"]:
        left, right = row["land_ids"]
        identity = "crossing_" + left.removeprefix("land_") + "__" + right.removeprefix("land_")
        x, y = row["diamond_center"]
        x0, y0, x1, y1 = row["rectangle"]
        if (x, y) in centers or not (0 <= x0 <= x < x1 <= 9900 and 0 <= y0 <= y < y1 <= 4888):
            raise ValueError(f"{identity}: misplaced or repeated crossing diamond")
        centers.add((x, y))
        for pair in ((left, right), (right, left)):
            edge = edges.get(pair)
            if not edge or not edge.get("narrow_crossing"):
                raise ValueError(f"{identity}: missing printed land crossing {pair}")
            edge["unit_capacity"] = row["unit_capacity"]
            edge["narrow_crossing_id"] = identity
            edge["narrow_crossing_sea_zones"] = list(row["blocking_sea_ids"])
        crossings.append({
            "id": identity, "land_ids": [left, right], "unit_capacity": row["unit_capacity"],
            "blocking_sea_ids": list(row["blocking_sea_ids"]), "rule_id": "narrow_crossing",
            "naval_transit_paths": deepcopy(row["naval_transit_paths"]),
            "naval_transit_paths_review_status": "reviewed",
        })
    document["narrow_crossings"] = crossings

    for restriction in document["coast_restrictions"]:
        pair = restriction["source_sea_id"], restriction["target_land_id"]
        if pair not in edges:
            raise ValueError(f"Missing Great Barrier Reef coast: {pair}")
        edges[pair]["amphibious_assault_allowed"] = False
        edges[pair]["coast_restriction_ids"] = [restriction["id"]]

    region_source = RAIL_SOURCE.read_bytes()
    rail = json.loads(region_source)
    document["rail_geography"] = rail_geography(
        nodes, authored["rail_region_ids"], rail["regions"], rail["exceptions"])
    document.setdefault("_meta", {}).update({
        "rail_regions_source": RAIL_SOURCE.relative_to(ROOT).as_posix(),
        "rail_regions_source_sha256": hashlib.sha256(region_source).hexdigest(),
        "geographic_features_source": FEATURE_SOURCE.relative_to(ROOT).as_posix(),
        "geographic_features_source_sha256": hashlib.sha256(raw).hexdigest(),
        "geographic_rules_profile": RULES_PROFILE,
        "feature_uncertainties": deepcopy(authored["deferred_schema_fields"]),
    })
    validate_features(document)
    return document


def project_features(source, included, extracted_nodes):
    """Project complete routes; record cuts without inventing route fragments.

    Facilities keep their physical IDs. Their local sea-access list is projected
    like their corresponding coast edges, with removed accesses in the cut log.
    An intrinsic facility has no sea accesses and remains with its land node.
    """
    projected, cuts = {}, []
    retained_feature_ids = set()
    for layer in FEATURE_LAYERS:
        if layer not in source:
            continue
        projected[layer] = []
        for record in source[layer]:
            kept = deepcopy(record)
            # A lost sea route cannot take a retained land crossing with it.
            paths = kept.pop("naval_transit_paths") if layer == "narrow_crossings" else None
            missing = sorted(node_references(kept) - included)
            if missing:
                cuts.append({"layer": layer, "id": record["id"], "excluded_node_ids": missing})
                continue
            if paths is not None:
                kept["naval_transit_paths"] = []
                for path in paths:
                    outside = sorted(node_references(path) - included)
                    if outside:
                        cuts.append({"layer": "naval_transit_paths", "id": record["id"],
                                     "path": path, "excluded_node_ids": outside})
                    else:
                        kept["naval_transit_paths"].append(path)
            projected[layer].append(kept)
            retained_feature_ids.add(record["id"])
    if "facilities" in source:
        projected["facilities"] = {}
        for facility_id, facility in source["facilities"].items():
            if facility["land_id"] not in included:
                cuts.append({"layer": "facilities", "id": facility_id, "excluded_node_ids": [facility["land_id"]]})
                continue
            seas = facility.get("sea_accesses", [])
            retained_seas = [sea for sea in seas if sea in included]
            excluded_seas = [sea for sea in seas if sea not in included]
            if excluded_seas:
                cuts.append({"layer": "facility_accesses", "id": facility_id, "excluded_node_ids": excluded_seas})
            if seas and not retained_seas:
                continue
            retained = deepcopy(facility)
            retained["sea_accesses"] = retained_seas
            projected["facilities"][facility_id] = retained
    if "rail_geography" in source:
        rail = deepcopy(source["rail_geography"])
        rail["memberships"] = {node_id: value for node_id, value in rail.get("memberships", {}).items() if node_id in included}
        rail["unassigned"] = {k: v for k, v in rail.get("unassigned", {}).items() if k in included}
        rail["membership_review_status"] = _rail_review_status(rail["unassigned"])
        projected["rail_geography"] = rail
    for node_id, node in extracted_nodes.items():
        for edge in node["neighbors"]:
            for feature_id in edge.get("passage_ids", []):
                if feature_id not in retained_feature_ids:
                    raise ValueError(f"{node_id}: retained passage requires excluded controller/access nodes: {feature_id}")
            if "facilities" in projected:
                for facility_id in edge.get("naval_facility_ids", []):
                    if facility_id not in projected["facilities"]:
                        raise ValueError(f"{node_id}: retained coast references missing facility {facility_id}")
    return projected, sorted(cuts, key=lambda row: (row["layer"], row["id"]))
