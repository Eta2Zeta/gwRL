"""Geographic features must retain their rule scope across map projections."""

from copy import deepcopy
import importlib.util
import json
from pathlib import Path
import unittest

from tools import world_map_features as features
from tools import world_map_authoring as authoring
from tools import build_theatre_scenario as theatre
from tools import build_nation_home_country_json as home


ROOT = Path(__file__).resolve().parents[1]


def edge(target):
    return {
        "neighbor_id": target, "border_terrain": "sea", "passable": True,
        "has_river": False, "river_crossing": False, "railway_connection": False,
        "gauge_change": False, "naval_facilities": [], "naval_facility_ids": [],
        "port_or_dock_connection": False, "canal_or_strait": None,
        "narrow_crossing": False, "narrow_crossings": 0,
    }


def fixture():
    nodes = {
        identity: {
            "id": identity, "name": identity, "type": kind,
            "terrain": "sea" if kind == "sea" else ["mountain", "jungle"],
            "original_owner": None if kind == "sea" else "Example",
            "current_owner": None, "node_facilities": [], "node_facility_ids": [],
            "neighbors": [],
        }
        for identity, kind in (("port", "land"), ("s1", "sea"), ("s2", "sea"), ("s3", "sea"))
    }
    for a, b in (("port", "s1"), ("s1", "s2"), ("s2", "s3")):
        nodes[a]["neighbors"].append(edge(b))
        nodes[b]["neighbors"].append(edge(a))
    return {
        "_meta": {"schema_version": 2}, "nodes": nodes,
        "convoy_lines": [{
            "id": "convoy_example", "sea_zone_ids": ["s1", "s2", "s3"],
            "endpoints": [{"kind": "land", "node_id": "port"}, {"kind": "sea", "node_id": "s3"}],
            "maximum_ipp_loss": 5, "loss_cap_status": "numeric_cap_printed",
        }],
    }


class WorldMapFeatureTests(unittest.TestCase):
    def test_water_access_requires_confirmation_and_respects_explicit_fields(self):
        review = {"field_reviews": {}, "physical_pairs": {"s1|s2": {"status": "uncertain"}}}
        connection = {"passable": None}
        authoring.derive_water_passability("s2", "s1", connection, review)
        self.assertIsNone(connection["passable"])
        review["physical_pairs"]["s1|s2"]["status"] = "confirmed"
        review["field_reviews"]["edges/s2/s1/passable"] = {"status": "unknown"}
        authoring.derive_water_passability("s2", "s1", connection, review)
        self.assertIsNone(connection["passable"])
        review["field_reviews"].clear()
        authoring.derive_water_passability("s2", "s1", connection, review)
        self.assertIs(connection["passable"], True)
        connection["passable"] = False
        authoring.derive_water_passability("s2", "s1", connection, review)
        self.assertIs(connection["passable"], False)

    def test_final_review_rejects_unapplied_deletions_and_unreviewed_pairs(self):
        document = fixture()
        review = {"physical_pairs": {"s1|s2": {"status": "proposed_delete"}}}
        with self.assertRaisesRegex(ValueError, "Unapplied physical removal"):
            authoring.finalize_review(document, review)
        review["physical_pairs"]["s1|s2"]["status"] = "removed"
        with self.assertRaisesRegex(ValueError, "disagrees with final map"):
            authoring.finalize_review(document, review)
        review["physical_pairs"]["s1|s2"]["status"] = "confirmed"
        with self.assertRaisesRegex(ValueError, "port[|]s1"):
            authoring.finalize_review(document, review)

    def test_approach_review_cannot_clear_unseen_or_conflicting_origins(self):
        nodes = fixture()["nodes"]
        incoming = nodes["s1"]["neighbors"][0]
        incoming["border_terrain"] = None
        row = {"glossary_page": 3, "terrain": nodes["port"]["terrain"], "origins": []}
        with self.assertRaisesRegex(ValueError, "changed approaches"):
            authoring.apply_approaches(nodes, {"port": row}, {})
        row.update(origins=["s1"], river_from=["s2"])
        with self.assertRaisesRegex(ValueError, "outside reviewed"):
            authoring.apply_approaches(nodes, {"port": row}, {})
        row["river_from"] = ["s1"]
        with self.assertRaisesRegex(ValueError, "Conflict with reviewed"):
            authoring.apply_approaches(nodes, {"port": row}, {"edges/s1/port/river_crossing": {}})
        incoming["border_terrain_contains"] = "marsh"
        with self.assertRaisesRegex(ValueError, "Lost approach terrain"):
            authoring.apply_approaches(nodes, {"port": row}, {})

    def test_convoy_has_one_shared_limit_and_requires_complete_path(self):
        document = fixture()
        features.validate_features(document)
        self.assertEqual(document["convoy_lines"][0]["maximum_ipp_loss"], 5)
        self.assertTrue(all("maximum_ipp_loss" not in node for node in document["nodes"].values()))
        document["nodes"]["s2"]["neighbors"] = [edge("s1")]
        with self.assertRaisesRegex(ValueError, "convoy path lacks"):
            features.validate_features(document)

    def test_closed_projection_omits_entire_incomplete_convoy(self):
        document = fixture()
        manifest = {"schema_version": 1, "scenario_id": "fixture", "included_node_ids": ["port", "s1", "s2"]}
        result = theatre.extract_document(document, manifest)
        self.assertEqual(result["convoy_lines"], [])
        self.assertEqual(result["_meta"]["feature_cuts"], [{
            "layer": "convoy_lines", "id": "convoy_example", "excluded_node_ids": ["s3"],
        }])
        manifest["included_node_ids"].append("s3")
        result = theatre.extract_document(document, manifest)
        self.assertEqual(result["convoy_lines"], document["convoy_lines"])

    def test_version_two_preserves_unknown_direction_without_false_default(self):
        document = fixture()
        incoming = document["nodes"]["s1"]["neighbors"][0]
        incoming["border_terrain"] = None
        incoming["river_crossing"] = None
        manifest = {"schema_version": 1, "scenario_id": "fixture", "included_node_ids": list(document["nodes"])}
        result = theatre.extract_document(document, manifest)
        self.assertIsNone(result["nodes"]["s1"]["neighbors"][0]["river_crossing"])
        self.assertIsNone(result["nodes"]["s1"]["neighbors"][0]["border_terrain"])
        self.assertFalse(result["nodes"]["port"]["neighbors"][0]["river_crossing"])
        document["_meta"]["schema_version"] = 1
        with self.assertRaises(ValueError):
            theatre.validate_source(document)

    def test_exceptional_route_does_not_create_ordinary_movement(self):
        document = fixture()
        document["exceptional_routes"] = [{
            "id": "route_special", "kind": "naval_special_transit",
            "endpoint_ids": ["s1", "s3"], "ordinary_adjacency": False,
        }]
        features.validate_features(document)
        document["nodes"]["s1"]["neighbors"].append(edge("s3"))
        document["nodes"]["s3"]["neighbors"].append(edge("s1"))
        with self.assertRaisesRegex(ValueError, "ordinary neighbor"):
            features.validate_features(document)

    def test_unresolved_facility_inventory_stays_unknown_in_projection(self):
        document = fixture()
        for source, target in (("port", "s1"), ("s1", "port")):
            coast = next(row for row in document["nodes"][source]["neighbors"] if row["neighbor_id"] == target)
            coast["port_or_dock_connection"] = None
            coast["naval_facility_inventory_status"] = "partial"
        manifest = {"schema_version": 1, "scenario_id": "fixture", "included_node_ids": ["port", "s1"]}
        result = theatre.extract_document(document, manifest)
        for source in ("port", "s1"):
            self.assertIsNone(result["nodes"][source]["neighbors"][0]["port_or_dock_connection"])
            self.assertEqual(result["nodes"][source]["neighbors"][0]["naval_facility_inventory_status"], "partial")

        # Null is not an unrestricted substitute for an omitted boolean field.
        document["nodes"]["port"]["neighbors"][0]["naval_facility_inventory_status"] = "confirmed"
        with self.assertRaisesRegex(ValueError, "port_or_dock_connection must be a boolean"):
            theatre.validate_source(document)
        document["nodes"]["port"]["neighbors"][0]["naval_facility_inventory_status"] = "partial"
        document["_meta"]["schema_version"] = 1
        with self.assertRaisesRegex(ValueError, "port_or_dock_connection must be a boolean"):
            theatre.validate_source(document)

    def test_facility_projection_preserves_identity_and_review_status(self):
        document = fixture()
        document["facilities"] = {
            "facility_one": {"id": "facility_one", "land_id": "port", "type": "major_port", "sea_accesses": ["s1", "s3"], "review_status": "source_verified"},
            "facility_two": {"id": "facility_two", "land_id": "port", "type": "major_port", "sea_accesses": ["s1"], "review_status": "source_verified"},
            "airfield": {"id": "airfield", "land_id": "port", "type": "airfield", "sea_accesses": [], "review_status": "source_verified"},
        }
        projected, cuts = features.project_features(document, {"port", "s1"}, {})
        self.assertEqual(set(projected["facilities"]), {"facility_one", "facility_two", "airfield"})
        self.assertEqual(projected["facilities"]["facility_one"]["sea_accesses"], ["s1"])
        self.assertEqual(projected["facilities"]["facility_one"]["review_status"], "source_verified")
        self.assertIn({"layer": "facility_accesses", "id": "facility_one", "excluded_node_ids": ["s3"]}, cuts)
        self.assertEqual(document["facilities"]["facility_one"]["sea_accesses"], ["s1", "s3"])

    def test_usa_home_country_does_not_depend_on_routes_or_current_control(self):
        nodes = {identity: {"id": identity, "name": identity, "type": "land", "neighbors": [], "current_owner": "Other"} for identity in home.USA_MAINLAND_IDS}
        ids = home.contiguous_us_home(nodes)
        self.assertIn("land_usa_new_england", ids)
        self.assertEqual(len(ids), 19)
        nodes["land_usa_alaska"] = {"id": "land_usa_alaska", "name": "Alaska", "type": "land", "neighbors": []}
        nodes["land_usa_washington_dc"]["neighbors"].append({"neighbor_id": "land_usa_alaska"})
        self.assertEqual(home.contiguous_us_home(nodes), ids)

    def test_projection_requires_both_banks_of_a_retained_river(self):
        document = fixture()
        del document["convoy_lines"]
        nodes = document["nodes"]
        for key in ("a", "b"):
            nodes[key] = dict(nodes["port"], id=key, name=key, neighbors=[])
        for a, b in (("a", "b"), ("b", "a")):
            nodes[a]["neighbors"].append(dict(edge(b), border_terrain="normal",
                                             has_river=True, river_banks=["port", "b"]))
        manifest = {"schema_version": 1, "scenario_id": "fixture", "included_node_ids": ["a", "b"]}
        with self.assertRaisesRegex(ValueError, "excluded banks: port"):
            theatre.extract_document(document, manifest)
        manifest["included_node_ids"].append("port")
        result = theatre.extract_document(document, manifest)
        self.assertEqual(result["nodes"]["a"]["neighbors"][0]["river_banks"], ["port", "b"])
        link = nodes["a"]["neighbors"][0]
        link["has_river"] = False
        with self.assertRaisesRegex(ValueError, "require a river route"):
            features.validate_features(document)
        link.update(has_river=True, river_banks=["s1"])
        with self.assertRaisesRegex(ValueError, "requires land"):
            features.validate_features(document)

    def test_river_coverage_rejects_new_contacts_and_invalid_parallel_channels(self):
        nodes = fixture()["nodes"]
        nodes["b"] = dict(nodes["port"], id="b", name="b", neighbors=[edge("port")])
        nodes["port"]["neighbors"].append(edge("b"))
        coverage = authoring.load("river_routes")["coverage"]
        with self.assertRaisesRegex(ValueError, "Land borders changed"):
            authoring.resolve_river_routes(nodes, coverage, {})
        for ids in ([], ["a"], ["a", "a"], ["a", ""]):
            nodes["b"]["neighbors"][0].update(has_river=True, river_channel_ids=ids)
            with self.assertRaisesRegex(ValueError, "parallel river channels"):
                features.validate_features({"nodes": nodes})

    def test_crossing_paths_cannot_create_access_or_duplicate_a_border(self):
        src = json.loads((ROOT / "game_content/maps/gw36_manual_map.json").read_text())
        row = next(x for x in src["narrow_crossings"] if "land_gbr_london" in x["land_ids"])
        sea, port = row["naval_transit_paths"]
        for invalid in (None, [None], [dict(sea, sea_zone_ids=["sea_a22", "sea_a29"])],
                        [sea, dict(sea, sea_zone_ids=["sea_a23", "sea_a22"])],
                        [dict(port, facility_id="wrong")], [dict(port, land_id="land_ireland")],
                        [dict(port, sea_id="sea_a17")]):
            with self.subTest(paths=invalid), self.assertRaises(ValueError):
                row["naval_transit_paths"] = invalid
                features.validate_features(src)
        row["naval_transit_paths"] = [sea, port]
        row["blocking_sea_ids"] = ["sea_a23"]
        with self.assertRaisesRegex(ValueError, "disagrees with land edge"):
            features.validate_features(src)
        src["narrow_crossings"].remove(row)
        with self.assertRaisesRegex(ValueError, "Missing narrow crossing"):
            features.validate_features(src)

    def test_crossing_survives_when_only_its_naval_routes_are_cut(self):
        src = json.loads((ROOT / "game_content/maps/gw36_manual_map.json").read_text())
        row = next(x for x in src["narrow_crossings"] if "land_usr_amur" in x["land_ids"])
        manifest = {"schema_version": 1, "scenario_id": "fixture",
                    "included_node_ids": row["land_ids"] + ["sea_p2"]}
        result = theatre.extract_document(src, manifest)
        self.assertEqual(result["narrow_crossings"], [dict(row, naval_transit_paths=[])])
        cuts = [c for c in result["_meta"]["feature_cuts"] if c["layer"] == "naval_transit_paths"]
        self.assertEqual([c["excluded_node_ids"] for c in cuts], [["sea_p7"], ["land_usr_primorsky_krai"]])
        self.assertEqual([c["path"] for c in cuts], row["naval_transit_paths"])
        manifest["included_node_ids"].remove("sea_p2")
        with self.assertRaisesRegex(ValueError, "excluded blocking seas"):
            theatre.extract_document(src, manifest)

    def test_rail_regions_require_unique_land_assignments(self):
        nodes = fixture()["nodes"]
        regions = {"asia": ["port"], "europe": []}
        for invalid in ("port", "s1", "absent"):
            regions["europe"] = [invalid]
            with self.assertRaises(ValueError):
                features.rail_geography(nodes, list(regions), regions)

    def test_rail_region_exceptions_depend_on_real_land_routes(self):
        nodes = fixture()["nodes"]
        regions = {"asia": []}
        r = features.rail_geography(nodes, ["asia"], regions)
        self.assertEqual(r["unassigned"], {"port": {"status": "not_applicable"}})
        nodes["a"] = dict(nodes["port"], id="a", name="a", neighbors=[edge("port")])
        nodes["port"]["neighbors"].append(edge("a"))
        with self.assertRaisesRegex(ValueError, "Missing rail region review"):
            features.rail_geography(nodes, ["asia"], regions)
        exceptions = [{"status": "construction_only", "land_ids": ["port", "a"],
                       "candidate_region_ids": ["asia"]}]
        r = features.rail_geography(nodes, ["asia"], regions, exceptions)
        self.assertIsNone(r["memberships"]["port"])
        self.assertEqual(r["unassigned"]["a"]["candidate_region_ids"], ["asia"])
        for field in ("railway_connection", "has_river"):
            nodes["a"]["neighbors"][0][field] = True
            with self.assertRaisesRegex(ValueError, "Recheck rail region"):
                features.rail_geography(nodes, ["asia"], regions, exceptions)
            nodes["a"]["neighbors"][0][field] = False
        for invalid in (dict(exceptions[0], candidate_region_ids=["ocean"]),
                        dict(exceptions[0], land_ids=["s1"]),
                        dict(exceptions[0], status="awaiting_ruling")):
            with self.assertRaises(ValueError):
                features.rail_geography(nodes, ["asia"], regions, [invalid])

    def test_convoys_wholly_within_one_sea(self):
        lines = json.loads(features.FEATURE_SOURCE.read_text())["convoy_lines"]
        self.assertEqual(len(lines), 18)
        self.assertCountEqual([
            (row["sea_zone_ids"][0], row["beneficiary_nation_id"], row["maximum_ipp_loss"],
             [e["node_id"] for e in row["endpoints"]])
            for row in lines if len(row["sea_zone_ids"]) == 1
        ], [
            ("sea_a24", "usa", 2, ["land_usa_midwest", "land_usa_great_lakes"]),
            ("sea_m12", "ussr", 1, ["land_usr_western_kazakhstan", "sea_m12"]),
        ])

    def test_manila_line_follows_the_printed_bend(self):
        lines = json.loads(features.FEATURE_SOURCE.read_text())["convoy_lines"]
        line, = [row for row in lines if row["printed_name"] == "Manila Line"]
        self.assertEqual(line["beneficiary_nation_id"], "usa")
        self.assertEqual(line["maximum_ipp_loss"], 3)
        self.assertEqual([end["node_id"] for end in line["endpoints"]],
                         ["land_usa_san_francisco", "land_luzon_and_the_visayas"])
        self.assertEqual(line["sea_zone_ids"], [
            f"sea_p{number}" for number in (25, 24, 29, 37, 36, 35, 45, 43, 42, 51, 50)])

    def test_authored_features_keep_reef_specific(self):
        authored = json.loads(features.FEATURE_SOURCE.read_text())
        arctic = next(line for line in authored["convoy_lines"] if line["printed_name"] == "Soviet Arctic Line")
        self.assertIsNone(arctic["maximum_ipp_loss"])
        self.assertEqual(arctic["loss_cap_status"], "no_numeric_cap_printed")
        reef = authored["coast_restrictions"]
        self.assertEqual({row["source_sea_id"] for row in reef}, {"sea_p64", "sea_p71", "sea_p72"})
        self.assertTrue(all(row["amphibious_assault_allowed"] is False and "passable" not in row for row in reef))
        for crossing in authored["narrow_crossings"]:
            self.assertEqual(len(crossing["land_ids"]), 2)
            self.assertTrue(all(identity.startswith("land_") for identity in crossing["land_ids"]))
            self.assertTrue(all(identity.startswith("sea_") for identity in crossing["blocking_sea_ids"]))
        rules = json.loads((ROOT / features.RULES_PROFILE).read_text())
        self.assertIn("japan_kamikaze", rules["rules"])
        self.assertNotIn("kamikaze", authored)
        capacities = rules["rules"]["strategic_rail"]["capacity_per_player_turn"]
        self.assertEqual(set(capacities), set(authored["rail_region_ids"]))
        for layer in ("convoy_lines", "passages", "exceptional_routes", "coast_restrictions"):
            for row in authored[layer]:
                self.assertIn(row["rule_id"], rules["rules"])


if __name__ == "__main__":
    unittest.main()
