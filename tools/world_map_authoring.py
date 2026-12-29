"""Apply reviewed, explicit world-map facts without interpreting audit prose.

The historical builder supplies legacy records. Source-backed authoring operations
replace only reviewed fields. New fields are unknown until explicitly authored;
directional annotations never invent physical connections or reverse annotations.
"""

from copy import deepcopy
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
AUTHORING = ROOT / "game_content/maps/authoring"
REGIONS = ("global_review", "americas_atlantic", "europe_africa_middle_east", "asia_pacific",
           "adopted_directional_values", "verified_existing_rail_gauges", "river_routes")
NODE_DEFAULTS = {
    "name": None, "type": "land", "terrain": None, "ipp_value": None,
    "original_owner": None, "current_owner": None, "is_city": None,
    "is_capital": None, "is_victory_city": False,
    "node_facilities": [], "node_facility_ids": [], "neighbors": [],
}
EDGE_DEFAULTS = {
    "border_terrain": None, "passable": None, "has_river": None,
    "river_crossing": None, "railway_connection": None, "gauge_change": None,
    "naval_facilities": [], "naval_facility_ids": [],
    "port_or_dock_connection": False, "canal_or_strait": None,
    "narrow_crossing": False, "narrow_crossings": 0,
    "source_rail_gauge": None, "target_rail_gauge": None,
}


def load(name):
    return json.loads((AUTHORING / f"{name}.json").read_text(encoding="utf-8"))


def edge(nodes, a, b):
    return next((e for e in nodes.get(a, {}).get("neighbors", []) if e["neighbor_id"] == b), None)


def pair_key(a, b):
    return tuple(sorted((a, b)))


def derive_water_passability(src, dst, connection, review):
    """A confirmed coast or sea border gives physical access, subject to the move's rules."""
    if connection["passable"] is not None:
        return
    if f"edges/{src}/{dst}/passable" in review["field_reviews"]:
        return
    pair = review["physical_pairs"].get("|".join(pair_key(src, dst)))
    if pair and pair["status"] == "confirmed":
        connection["passable"] = True


def rail_operations(views):
    """Expand border readings grouped by the area of the board inspected."""
    gauges = {"white": "narrow", "yellow": "broad"}
    seen = set()
    for view in views:
        checks = view["checks"]
        values = {"railway_connection": checks != "none"}
        if values["railway_connection"]:
            ends = checks.split("-")
            if len(ends) > 2 or any(color not in gauges for color in ends):
                raise ValueError(f"Invalid track colors: {checks}")
            values.update(source_rail_gauge=gauges[ends[0]], target_rail_gauge=gauges[ends[-1]])
        evidence = {"source": "game_content/maps/gw36map_full.png", "rectangle": view["rectangle"]}
        for key in ("other_rectangle", "note"):
            if key in view:
                evidence[key] = view[key]
        for a, b in view["pairs"]:
            if pair_key(a, b) in seen:
                raise ValueError(f"Repeated railway reading: {a}, {b}")
            seen.add(pair_key(a, b))
            yield {
                "op": "set_edge", "phase": 55, "source_id": a, "target_id": b,
                "reciprocal": True, "values": values, "finding_ids": ["WG-043"],
                "review_status": view.get("status", "confirmed"), "evidence": [evidence],
            }


LAND_TERRAINS = {"normal", "mountain", "desert", "jungle", "marsh", "tundra"}


def terrain_values(value):
    items = value if isinstance(value, list) else [value]
    if (not items or not set(items) <= LAND_TERRAINS or len(set(items)) != len(items)
            or ("normal" in items and len(items) > 1)):
        raise ValueError(f"Invalid land terrain: {value}")
    return items


def apply_approaches(nodes, rows, field_reviews):
    """Expand complete destination rows. Never infer absence for an unlisted contact."""
    if set(rows) != {k for k, node in nodes.items() if node["type"] == "land"}:
        raise ValueError("Approach review must cover exactly the land zones")
    for dst, row in rows.items():
        zone = terrain_values(row["terrain"])
        if zone != terrain_values(nodes[dst]["terrain"]):
            raise ValueError(f"Zone and approach review disagree on terrain: {dst}")
        origins = set(row["origins"])
        if len(origins) != len(row["origins"]) or origins != {e["neighbor_id"] for e in nodes[dst]["neighbors"]}:
            raise ValueError(f"Review changed approaches into {dst}")
        if not row["glossary_page"] and not row.get("rectangle"):
            raise ValueError(f"Missing terrain source for {dst}")
        additional = row.get("additional_terrain_from", {})
        entries = row.get("entry_overrides", {})
        rivers = set(row.get("river_from", []))
        if not set(additional) <= LAND_TERRAINS - {"normal"}:
            raise ValueError(f"Unknown approach terrain: {dst}")
        if not rivers.union(entries, *additional.values()) <= origins:
            raise ValueError(f"Approach exception outside reviewed contacts: {dst}")
        for src in origins:
            incoming = edge(nodes, src, dst)
            if incoming is None:
                raise ValueError(f"Missing incoming edge: {src}->{dst}")
            extra = {kind for kind, ids in additional.items() if src in ids}
            terrains = sorted((extra | set(zone)) - {"normal"}) or ["normal"]
            if src in entries:
                terrains = terrain_values(entries[src])
            partial = incoming.pop("border_terrain_contains", None)
            if not extra <= set(terrains) or (partial and partial not in terrains):
                raise ValueError(f"Lost approach terrain: {src}->{dst}")
            path = f"edges/{src}/{dst}/"
            old = incoming.get("border_terrain")
            if old and old != "coast" and set(terrain_values(old)) == set(terrains):
                terrains = terrain_values(old)
            for key, value in (("river_crossing", src in rivers),
                               ("border_terrain", terrains[0] if len(terrains) == 1 else terrains)):
                if path + key in field_reviews and incoming.get(key) != value:
                    raise ValueError(f"Conflict with reviewed {key}: {src}->{dst}")
                incoming[key] = value


def resolve_river_routes(nodes, coverage, field_reviews):
    """Only the reviewed graph can use the absence of a traced channel as a negative."""
    borders = sorted(
        f"{a}|{b}" for a, node in nodes.items() if node["type"] == "land"
        for e in node["neighbors"] if a < (b := e["neighbor_id"]) and nodes[b]["type"] == "land"
    )
    digest = hashlib.sha256(("\n".join(borders) + "\n").encode()).hexdigest()
    if digest != coverage["reviewed_land_borders_sha256"]:
        raise ValueError("Land borders changed. Check their river routes before updating coverage.")
    for a, node in nodes.items():
        for e in node["neighbors"]:
            b = e["neighbor_id"]
            traced = "river_channel_id" in e or "river_channel_ids" in e
            if traced and (node["type"] != "land" or nodes[b]["type"] != "land"
                           or e.get("narrow_crossing") or not e["passable"]):
                raise ValueError(f"Invalid river route across {a}->{b}")
            if traced != e.get("has_river") and (e.get("has_river") or f"edges/{a}/{b}/has_river" in field_reviews):
                raise ValueError(f"Unmatched river reading: {a}->{b}")
            e["has_river"] = traced


def physical_review(row):
    """Keep regional evidence separate from the final decision for a pair."""
    sources = []
    for original in row["regional_source_reviews"]:
        source = dict(original)
        if source["relation_status"] == row["relation_status"]:
            source.pop("relation_status")
        omitted = source.pop("uncertain_fields")
        if omitted:
            source["outside_regional_review"] = omitted
        sources.append(source)
    return {"status": row["relation_status"], "source_reviews": sources}


def apply_authoring(document):
    nodes = document["nodes"]
    sources = {}
    operations = []
    findings = {}
    for name in REGIONS:
        path = AUTHORING / f"{name}.json"
        data = load(name)
        source = path.relative_to(ROOT).as_posix()  # The same name on every platform.
        sources[source] = hashlib.sha256(path.read_bytes()).hexdigest()
        findings.update(data.get("findings", {}))
        operations.extend(dict(o, authoring_source=source) for o in data["operations"])
        if name == "verified_existing_rail_gauges":
            operations.extend(dict(o, authoring_source=source) for o in rail_operations(data["views"]))

    # A visually verified facility access independently establishes that coast.
    # This uses the re-audited symbol/access record, never a legacy port default.
    for row in load("naval_facilities")["territories"]:
        for facility in row["facilities"]:
            for sea in facility["sea_accesses"]:
                operations.append({"op":"set_edge","phase":40,
                    "source_id":row["land_id"],"target_id":sea,"reciprocal":True,
                    "values":{"passable":True},"finding_ids":facility.get("finding_ids",[]),
                    "evidence":facility.get("evidence",[]),
                    "authoring_source":"game_content/maps/authoring/naval_facilities.json"})

    global_review = load("global_review")
    rejected_pairs = {pair_key(o["source_id"], o["target_id"]) for o in operations if o["op"] == "remove_edge"}
    uncertain_pairs = {pair_key(r["source_id"], r["target_id"]) for r in global_review["physical_reviews"] if r["relation_status"] == "uncertain"}
    overlap = rejected_pairs & uncertain_pairs
    if overlap:
        raise ValueError(f"An operation would delete deferred physical pairs: {overlap}")
    review = {
        "schema_version": 3,
        "open_rulings": {
            row["ruling_id"]: {"field": row["field"], "node_ids": row["node_ids"]}
            for row in global_review["deferred_findings"] if "ruling_id" in row
        },
        "baseline_commit": "eeb5e90",
        "baseline_map_sha256": global_review["baseline_map_sha256"],
        "authoring_sources": sources,
        "legacy_field_policy": "Pair status describes the final map. Regional scope records what each source covered. See field_reviews and derived_fields for subsequent decisions.",
        "physical_pairs": {"|".join(pair_key(r["source_id"], r["target_id"])): physical_review(r)
                           for r in global_review["physical_reviews"]},
        "field_reviews": {}, "findings": findings,
        "deferred_findings": global_review["deferred_findings"],
        "skipped_annotations_on_absent_edges": [],
        "legacy_authoring_confidence": {},
        "legacy_coast_rail_spurs": [],
    }
    for src,node in nodes.items():
        for e in node["neighbors"]:
            confidence=e.pop("authoring_confidence", None)
            if confidence is not None:
                review["legacy_authoring_confidence"][f"{src}/{e['neighbor_id']}"]={"confidence":confidence,"status":"legacy_estimate_not_source_verification"}

    def annotate(path, op, fields):
        for field in fields:
            review["field_reviews"][f"{path}/{field}"] = {
                "status": op.get("review_status", "confirmed") if op.get("values", {}).get(field) is not None else "unknown",
                "finding_ids": op.get("finding_ids", []),
                "source": op["authoring_source"],
                "evidence": op.get("evidence", []),
            }

    for op in sorted(operations, key=lambda o: o["phase"]):
        kind = op["op"]
        values = deepcopy(op.get("values", {}))
        if kind in ("upsert_node", "set_node"):
            nid = op["node_id"]
            if nid not in nodes:
                if kind != "upsert_node":
                    raise ValueError(f"Attribute for missing node: {nid}")
                nodes[nid] = dict(deepcopy(NODE_DEFAULTS), id=nid)
            if 'node_facilities' in values and 'node_facility_ids' not in values:
                old_ids=dict(zip(nodes[nid].get('node_facilities',[]),nodes[nid].get('node_facility_ids',[])))
                values['node_facility_ids']=[old_ids.get(t,f"facility_{nid.removeprefix('land_')}_{t}") for t in values['node_facilities']]
            nodes[nid].update(values)
            annotate(f"nodes/{nid}", op, values)
        elif kind == "remove_node":
            nid = op["node_id"]
            nodes.pop(nid, None)
            for node in nodes.values():
                node["neighbors"] = [e for e in node["neighbors"] if e["neighbor_id"] != nid]
        elif kind in ("set_edge", "remove_edge"):
            a, b = op["source_id"], op["target_id"]
            if a == b:
                raise ValueError(f"Self connection: {a}")
            directions = [(a, b)] + ([(b, a)] if op.get("reciprocal") else [])
            if kind == "remove_edge":
                record = review["physical_pairs"].setdefault("|".join(pair_key(a, b)), {
                    "finding_ids": op["finding_ids"], "evidence": op["evidence"],
                })
                record["status"] = "removed"
                for src, dst in directions:
                    if src in nodes:
                        nodes[src]["neighbors"] = [e for e in nodes[src]["neighbors"] if e["neighbor_id"] != dst]
                continue
            if pair_key(a, b) in rejected_pairs:
                review["skipped_annotations_on_absent_edges"].append({"source_id": a, "target_id": b, "finding_ids": op.get("finding_ids", []), "reason": "Reviewed physical deletion takes precedence."})
                continue
            if a not in nodes or b not in nodes:
                raise ValueError(f"Operation references missing node: {a}, {b}")
            for src, dst in directions:
                e = edge(nodes, src, dst)
                if e is None:
                    if op["phase"] >= 50:
                        review["skipped_annotations_on_absent_edges"].append({"source_id":src,"target_id":dst,"finding_ids":op.get("finding_ids",[]),"reason":"No approved physical connection; field annotation cannot invent one."})
                        continue
                    e = dict(deepcopy(EDGE_DEFAULTS), neighbor_id=dst)
                    nodes[src]["neighbors"].append(e)
                    review["physical_pairs"]["|".join(pair_key(src,dst))] = {"status":op.get("review_status", "confirmed"),"finding_ids":op.get("finding_ids",[]),"evidence":op.get("evidence",[])}
                directional_values = deepcopy(values)
                if src == b and op.get("reciprocal"):
                    if "source_rail_gauge" in values or "target_rail_gauge" in values:
                        directional_values["source_rail_gauge"] = values.get("target_rail_gauge")
                        directional_values["target_rail_gauge"] = values.get("source_rail_gauge")
                e.update(directional_values)
                annotate(f"edges/{src}/{dst}", op, directional_values)
        else:
            raise ValueError(f"Unknown authoring operation: {kind}")

    # Never silently repair a missing reverse by copying directional terrain.
    for src, node in nodes.items():
        for e in list(node["neighbors"]):
            dst = e["neighbor_id"]
            if edge(nodes, dst, src) is None:
                raise ValueError(f"Missing independently represented reverse: {src}->{dst}")
            e.pop("special_fortification", None)
            # RB 13.2.8, p98. A shore spur is artwork, never a rail border.
            if node["type"] == "land" and nodes[dst]["type"] == "sea" and e.get("railway_connection"):
                review["legacy_coast_rail_spurs"].append({"land_id": src, "sea_id": dst})
            if node["type"] == "sea" or nodes[dst]["type"] == "sea":
                derive_water_passability(src, dst, e, review)
                e["railway_connection"] = False
            if nodes[dst]["type"] == "sea":
                e["border_terrain"] = "coast" if node["type"] == "land" else "sea"
                e["river_crossing"] = False
            if e.get("narrow_crossing"):
                e["railway_connection"] = False
            if e.get("railway_connection") is False:
                e["gauge_change"] = False
                e["source_rail_gauge"] = None
                e["target_rail_gauge"] = None
            else:
                left, right = e.get("source_rail_gauge"), e.get("target_rail_gauge")
                e["source_rail_gauge"], e["target_rail_gauge"] = left, right
                e["gauge_change"] = left != right if left and right and e.get("railway_connection") is True else None
        node["neighbors"].sort(key=lambda e:e["neighbor_id"])
        if node["type"] == "land":
            rails=[e.get("railway_connection") for e in node["neighbors"] if nodes[e["neighbor_id"]]["type"]=="land"]
            node["printed_rail_coverage"] = True if True in rails else (None if None in rails else False)

    approaches = AUTHORING / "approaches.json"
    approach_source = approaches.relative_to(ROOT).as_posix()
    review["authoring_sources"][approach_source] = hashlib.sha256(approaches.read_bytes()).hexdigest()
    apply_approaches(nodes, load("approaches")["by_destination"], review["field_reviews"])
    resolve_river_routes(nodes, load("river_routes")["coverage"], review["field_reviews"])
    document["_meta"].update({
        "schema_version": 2,
        "description": "Static world geography. Scenario files supply setup, control and active rules.",
        "build": {"method": "reviewed_authoring_operations", "coverage": "full_world"},
        "warnings": [
            "RCL-116 concerns six Pacific islands. RCL-117 concerns mainland Australian rail capacity.",
            "The review records adopted Canadian and China campaign readings and inferred connections.",
            "Physical links and special routes do not grant permission to move or attack.",
        ],
        "authoring_directory": "game_content/maps/authoring",
        "unknown_values": "A null owner on land awaits RCL-116. Sea ownership and IPP, absent passages and gauges off rail are inapplicable. See the rail geography for region status.",
        "field_review_file": "gw36_manual_map_review.json",
        "current_owner_semantics": "Current owner defaults to original possession. National sheets identify initial capitals. Scenarios set actual control and relocation.",
        "rail_semantics": "Only land borders carry rail. A crossing railroad covers the entire zone. Gauge changes require verified gauges on both sides. A railroad through impassable terrain permits strategic rail while intact, never ordinary land movement or rebuilding (RCL-039).",
    })
    review['derived_fields']={
        "rail_geography": {
            "source": "game_content/maps/authoring/rail_regions.json",
            "rule": "An omitted zone with no rail, river or ordinary land border needs no capacity. Other omissions have explicit reasons.",
        },
        "has_river": {
            "source": "game_content/maps/authoring/river_routes.json",
            "rule": "True only for a traced land waterway. The coverage record fixes the reviewed border set. A combat crossing alone cannot create a route.",
        },
        "border_terrain": {
            "source": approach_source,
            "rule": "Use the destination row for each reviewed origin. Combine entry terrain with additional approach effects. Earlier border_terrain_contains readings are preserved as evidence. Sea destinations use coast or sea.",
        },
        "river_crossing": {
            "source": approach_source,
            "rule": "Only a listed origin crosses a river on approach to the destination roundel. Sea destinations have no land combat approach. Passability is independent.",
        },
        "passable": {
            "rule": "A confirmed sea border or coast implies physical access unless the field was explicitly authored. Passage controls and landing restrictions apply separately.",
            "source": "Rulebook 0.4 p9, 1.8 pp14–15, 1.14 p17, 9.4.3 p58, 11.4.1 p76",
        },
        'gauge_change':{'rule':'Compare verified source_rail_gauge and target_rail_gauge on a confirmed railway; false if no railway, otherwise null.','finding_ids':['WG-015'],'source':'Rulebook 1.6 p10'},
        'printed_rail_coverage':{'rule':'A land-border railway covers the zone. With all land borders known, no rail means false. A shore spur alone gives no coverage.','source':'Rulebook 13.2.8 p98','finding_ids':['AM-229']},
        'sea_identity':{'rule':'Printed sea code is canonical; sea owner/city/capital/victory-city fields are inapplicable.','finding_ids':['WG-013'],'source':'Rulebook 1.2 p10'},
        "narrow_crossing_sea_zones": {
            "rule": "Project the seas touched by each marked line onto both land directions. Only the listed naval paths require passing the line.",
            "source": "game_content/maps/authoring/geographic_features.json",
            "finding_ids": ["WG-049"],
        },
        'naval_facility_arrays':{'rule':'Project the physical facility ID and type onto every sea access. A coast alone creates no facility.'},
    }
    apply_land_marks(document, review)
    apply_facilities(document, review)
    document["nodes"] = dict(sorted(nodes.items()))
    return review


def apply_land_marks(document, review):
    """Project the reviewed symbol inventories onto the exact roster they cover."""
    path = AUTHORING / "land_marks.json"
    source = path.relative_to(ROOT).as_posix()
    review["authoring_sources"][source] = hashlib.sha256(path.read_bytes()).hexdigest()
    data = load("land_marks")
    lands = {k: t for k, t in document["nodes"].items() if t["type"] == "land"}
    digest = hashlib.sha256(("\n".join(sorted(lands)) + "\n").encode()).hexdigest()
    if digest != data["reviewed_land_zones_sha256"]:
        raise ValueError("Land zones changed. Check the board inventories before updating coverage.")
    for key in ("city_views", "airfields", "ipp_labels", "starting_capitals", "victory_cities"):
        if set(data[key]) - lands.keys():
            raise ValueError(f"Unknown land in {key}")
    reviews = review["field_reviews"]
    for land, node in lands.items():
        prefix = f"nodes/{land}/"
        if node["ipp_value"] != data["ipp_labels"].get(land, [0, 0, 0])[2]:
            raise ValueError(f"Printed IPP disagrees in {land}")
        if prefix + "current_owner" not in reviews:
            node["current_owner"] = node["original_owner"]
        for field, roster in (("is_city", "city_views"), ("is_capital", "starting_capitals"),
                              ("is_victory_city", "victory_cities")):
            value = land in data[roster]
            if prefix + field in reviews and node[field] != value:
                raise ValueError(f"Conflicting {field} in {land}")
            node[field] = value
        if ("airfield" in node["node_facilities"]) != (land in data["airfields"]):
            raise ValueError(f"Printed airfield disagrees in {land}")
        if land in data["airfields"] and prefix + "node_facilities" not in reviews:
            reviews[prefix + "node_facilities"] = {
                "status": "confirmed", "source": source,
                "evidence": [{"source": data["sources"]["map"]["path"], "center": data["airfields"][land]}],
            }
    review["derived_fields"]["land_marks"] = {
        "source": source,
        "rule": "Use the printed income, airfield and city rosters. Victory cities follow RB §3.2 p20. Starting capital hints follow national sheets p1. Current owner defaults to original possession (RB §0.2 p7).",
    }


def finalize_review(document, review):
    """Check decisions against the resulting graph and list outstanding map rulings."""
    nodes = document["nodes"]
    present = {f"{a}|{b}" for a, node in nodes.items()
               for link in node["neighbors"] if a < (b := link["neighbor_id"])}
    retained = set()
    for key, record in review["physical_pairs"].items():
        if record["status"] == "proposed_delete":
            raise ValueError(f"Unapplied physical removal: {key}")
        if record["status"] != "removed":
            retained.add(key)
    if present != retained:
        raise ValueError(f"Physical review disagrees with final map: {sorted(present ^ retained)}")
    meta = document["_meta"]
    for name in ("geographic_features_source", "rail_regions_source"):
        review["authoring_sources"][meta[name]] = meta[name + "_sha256"]
    for land, row in document["rail_geography"]["unassigned"].items():
        if row["status"] == "awaiting_ruling":
            ruling = review["open_rulings"].setdefault(
                row["ruling_id"], {"field": "rail_region_membership", "node_ids": []})
            ruling["node_ids"].append(land)

    # Null values can mean the field has no use on this zone or border.
    for path, info in review["field_reviews"].items():
        if info["status"] != "unknown":
            continue
        parts = path.split("/")
        if parts[0] == "nodes":
            node = nodes[parts[1]]
            if parts[-1] == "ipp_value" and node["type"] == "sea":
                info["status"] = "not_applicable"
            elif parts[-1] == "node_facility_ids" and node["node_facility_ids"]:
                info["status"] = "derived"
        else:
            _, src, dst, field = parts
            link = edge(nodes, src, dst)
            if field in ("source_rail_gauge", "target_rail_gauge") and link["railway_connection"] is False:
                info["status"] = "not_applicable"
            elif field == "canal_or_strait" and not link.get("passage_ids"):
                info["status"] = "not_applicable"


def apply_facilities(document, review):
    data = load("naval_facilities")
    nodes = document["nodes"]
    registry = {}
    centers = set()
    reviewed_lands = {r["land_id"] for r in data["territories"]}
    for src,node in nodes.items():
        for e in node["neighbors"]:
            if src in reviewed_lands or e["neighbor_id"] in reviewed_lands:
                e["naval_facilities"], e["naval_facility_ids"] = [], []
                e["port_or_dock_connection"] = False
    for row in data["territories"]:
        land = row["land_id"]
        if land not in nodes:
            raise ValueError(f"Facility roster references absent territory: {land}")
        n=nodes[land]
        n['naval_facility_inventory_status']='partial' if row['review_status'] in ('uncertain','type_unresolved') else 'confirmed'
        # Node arrays are intrinsic facilities only, not unlocated naval ports.
        pairs=[(t,i) for t,i in zip(n.get("node_facilities",[]),n.get("node_facility_ids",[])) if t=="airfield"]
        if "airfield" in n.get("node_facilities",[]) and not pairs:
            pairs=[("airfield",f"facility_{land.removeprefix('land_')}_airfield")]
        n["node_facilities"],n["node_facility_ids"]=[t for t,i in pairs],[i for t,i in pairs]
        for facility in row["facilities"]:
            f = deepcopy(facility)
            center = tuple(f.pop("center"))
            if (len(center) != 2 or any(type(v) is not int or not 0 <= v < size
                                        for v, size in zip(center, (9900, 4888)))
                    or center in centers or f["land_id"] != land):
                raise ValueError(f"Invalid or repeated naval symbol for {land}: {center}")
            centers.add(center)
            if f["id"] in registry:
                raise ValueError(f"Physical facility ID collision: {f['id']}")
            registry[f["id"]]=f
            for sea in f["sea_accesses"]:
                for a,b in ((land,sea),(sea,land)):
                    e=edge(nodes,a,b)
                    if e is None:
                        raise ValueError(f"Facility {f['id']} has no independently reviewed coast {a}->{b}")
                    e["naval_facilities"].append(f["type"])
                    e["naval_facility_ids"].append(f["id"])
                    e["port_or_dock_connection"]=True
    for unresolved in data['unresolved_facilities']:
        lands=[unresolved['land_id']] if unresolved.get('land_id') else unresolved['candidate_land_ids']
        seas=unresolved.get('verified_sea_accesses',unresolved.get('sea_accesses',[]))
        for land in lands:
            for sea in seas:
                for a,b in ((land,sea),(sea,land)):
                    e=edge(nodes,a,b)
                    if e is None:raise ValueError(f'Unresolved facility has missing verified coast: {a}->{b}')
                    e['naval_facility_inventory_status']='partial'
                    if not e['naval_facility_ids']:e['port_or_dock_connection']=None
    for land,n in nodes.items():
        if n["type"]!='land':continue
        types=n.get("node_facilities",[])
        ids=n.get("node_facility_ids",[])
        if len(types)!=len(ids):
            ids=[f"facility_{land.removeprefix('land_')}_{t}" for t in types]
            n["node_facility_ids"]=ids
        for kind,fid in zip(types,ids):
            if kind!='airfield':raise ValueError(f"Unlocated naval facility retained: {land}/{kind}")
            ref=review['field_reviews'].get(f'nodes/{land}/node_facilities')
            registry[fid]={'id':fid,'land_id':land,'type':kind,'sea_accesses':[],
                           'review_status':'confirmed' if ref else 'legacy_unreviewed',
                           'source_review':ref}
    document["facilities"]=dict(sorted(registry.items()))
    review["unresolved_facilities"]=data["unresolved_facilities"]
    review["facility_id_migrations"]=data["id_migrations"]
    review["authoring_sources"]["game_content/maps/authoring/naval_facilities.json"]=hashlib.sha256((AUTHORING/'naval_facilities.json').read_bytes()).hexdigest()


def validate_world(document):
    nodes=document['nodes']
    symmetric = ("passable", "has_river", "river_channel_id", "river_channel_ids", "river_banks",
                 "railway_connection", "rail_through_impassable", "gauge_change",
                 "naval_facilities", "naval_facility_ids", "narrow_crossing",
                 "narrow_crossings", "narrow_crossing_sea_zones")
    for a,n in nodes.items():
        seen=set()
        for e in n['neighbors']:
            b=e['neighbor_id']
            if b not in nodes or b==a or b in seen:raise ValueError(f'Invalid adjacency {a}->{b}')
            seen.add(b)
            reverse=edge(nodes,b,a)
            if reverse is None:raise ValueError(f'Missing reverse {a}->{b}')
            for k in symmetric:
                if e.get(k)!=reverse.get(k):raise ValueError(f'Asymmetric {k}: {a}->{b}: {e.get(k)!r}/{reverse.get(k)!r}')
            rail = e.get("railway_connection") is True
            if rail:
                gauges = (e["source_rail_gauge"], e["target_rail_gauge"])
                if not set(gauges) <= {"narrow", "broad"} or e["gauge_change"] != (gauges[0] != gauges[1]):
                    raise ValueError(f"Missing or inconsistent printed gauges: {a}->{b}")
                if gauges != (reverse["target_rail_gauge"], reverse["source_rail_gauge"]):
                    raise ValueError(f"Reversed railway gauges disagree: {a}->{b}")
            if rail and (e.get("narrow_crossing") or n["type"] != "land" or nodes[b]["type"] != "land"):
                raise ValueError(f'Rail crosses forbidden land route: {a}->{b}')
            # RCL-039 allows a printed line across a barrier while it exists.
            if (e.get("rail_through_impassable") is True) != (rail and e["passable"] is False):
                raise ValueError(f'Impassable rail annotation disagrees: {a}->{b}')
    if edge(nodes,'sea_a9','sea_p1') or edge(nodes,'sea_a9','sea_a14'):
        raise ValueError('Exceptional transit leaked into ordinary adjacency')
