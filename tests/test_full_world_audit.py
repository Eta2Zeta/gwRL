"""Independent examples from the world-map source audit.

These assertions use concrete board/glossary conclusions, not the authoring
operations or their implementation. They protect the uncertain-item boundary as
well as the corrections that originally prompted the naval re-audit.
"""

import hashlib
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
NAVAL_TYPES = {
    "minor_port", "major_port", "minor_dockyard", "major_dockyard",
    "minor_shipyard", "major_shipyard", "seaplane_base", "submarine_base",
}


class FullWorldAuditTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.document = json.loads(
            (ROOT / "game_content/maps/gw36_manual_map.json").read_text()
        )
        cls.nodes = cls.document["nodes"]
        cls.edges = {
            (source, edge["neighbor_id"]): edge
            for source, node in cls.nodes.items()
            for edge in node["neighbors"]
        }

    def edge(self, source, target):
        self.assertIn((source, target), self.edges)
        return self.edges[source, target]

    def naval_facilities(self, land_id):
        return {
            facility_id: (facility["type"], tuple(sorted(facility["sea_accesses"])))
            for facility_id, facility in self.document["facilities"].items()
            if facility["land_id"] == land_id and facility["type"] in NAVAL_TYPES
        }

    def test_complete_printed_sea_roster_and_land_identity_split(self):
        # The board has A1–A54, I1–I14, M1–M12 and P1–P78. The 79
        # missing land identities replace the one artificial Hispaniola node.
        expected_seas = {
            f"sea_{region}{number}"
            for region, count in (("a", 54), ("i", 14), ("m", 12), ("p", 78))
            for number in range(1, count + 1)
        }
        actual_seas = {
            node_id for node_id, node in self.nodes.items() if node["type"] == "sea"
        }
        self.assertEqual(actual_seas, expected_seas)
        self.assertEqual(len(actual_seas), 158)
        self.assertEqual(sum(node["type"] == "land" for node in self.nodes.values()), 381)
        self.assertNotIn("land_hispaniola", self.nodes)
        self.assertNotIn("land_gbr_shetland_islands", self.nodes)
        self.assertIn("land_shetland_islands", self.nodes)
        for node_id in ("land_haiti", "land_dominican_republic"):
            with self.subTest(node=node_id):
                self.assertEqual(self.nodes[node_id]["ipp_value"], 0)
                self.assertEqual(self.nodes[node_id]["terrain"], "mountain")
                self.assertEqual(self.naval_facilities(node_id), {})
        self.edge("land_haiti", "land_dominican_republic")
        self.edge("land_dominican_republic", "land_haiti")

    def test_egypt_has_three_distinct_printed_facilities(self):
        # EA-328–331: Alexandria-side dockyard and Red Sea port are separate
        # Lower Egypt symbols, while Western Egypt has its own major port.
        self.assertEqual(self.naval_facilities("land_western_egypt"), {
            "facility_western_egypt_major_port": ("major_port", ("sea_m8",)),
        })
        self.assertEqual(self.naval_facilities("land_lower_egypt"), {
            "facility_lower_egypt_major_dockyard": ("major_dockyard", ("sea_m8",)),
            "facility_lower_egypt_major_port": ("major_port", ("sea_i5",)),
        })
        self.assertEqual(self.naval_facilities("land_upper_egypt"), {})
        self.assertNotIn("facility_egypt_minor_port", self.document["facilities"])

    def test_empty_coastlines_do_not_acquire_phantom_ports(self):
        for land_id in (
            "land_french_morocco", "land_southwest_africa", "land_angola",
            "land_fra_corsica", "land_ita_sardinia", "land_bermuda",
            "land_suriname", "land_brazil_pampas",
        ):
            with self.subTest(land=land_id):
                self.assertEqual(self.naval_facilities(land_id), {})
                for edge in self.nodes[land_id]["neighbors"]:
                    if edge["neighbor_id"].startswith("sea_"):
                        self.assertEqual(edge["naval_facilities"], [])
                        self.assertEqual(edge["naval_facility_ids"], [])
        self.assertEqual(
            set(self.naval_facilities("land_south_africa").values()),
            {("major_port", ("sea_i1",))},
        )

    def test_dockyard_symbol_and_us_starting_ships_locate_facilities(self):
        self.assertEqual(self.naval_facilities("land_cape_town"), {
            "facility_cape_town_minor_dockyard": ("minor_dockyard", ("sea_a54",))})
        self.assertEqual(self.naval_facilities("land_mindanao"), {})
        self.assertCountEqual(self.naval_facilities("land_luzon_and_the_visayas").values(), [
            ("major_port", ("sea_p50",)), ("submarine_base", ("sea_p50",))])
        for a, b in (("land_cape_town", "sea_a54"),
                     ("land_luzon_and_the_visayas", "sea_p50")):
            self.assertEqual(self.nodes[a]["naval_facility_inventory_status"], "confirmed")
            for source, target in ((a, b), (b, a)):
                self.assertCountEqual(self.edge(source, target)["naval_facility_ids"],
                                      self.naval_facilities(a))
        self.assertIs(self.edge("land_mindanao", "sea_p50")["port_or_dock_connection"], False)

    def test_naval_symbols_match_physical_facilities(self):
        data = json.loads((ROOT / "game_content/maps/authoring/naval_facilities.json").read_text())
        marks = [f for row in data["territories"] for f in row["facilities"]]
        self.assertEqual(len({tuple(f["center"]) for f in marks}), 209)
        self.assertCountEqual([f["id"] for f in marks],
                              [k for k, f in self.document["facilities"].items() if f["type"] in NAVAL_TYPES])
        for f in marks:
            x, y = f["center"]
            self.assertTrue(any(left <= x < right and top <= y < bottom
                                for e in f["evidence"] if "rectangle" in e
                                for left, top, right, bottom in [e["rectangle"]]), f["id"])
        for key, land, seas in (
            ("queensland_minor_port", "aus_queensland", ["sea_p64"]),
            ("istanbul_minor_shipyard", "tur_istanbul", ["sea_m10"]),
            ("southern_england_seaplane_base_east", "gbr_southern_england", ["sea_a6", "sea_a23"]),
            ("donets_kuban_seaplane_base", "usr_donets_kuban", ["sea_m11"]),
            ("western_kazakhstan_minor_port", "usr_western_kazakhstan", ["sea_m12"]),
        ):
            record = self.document["facilities"]["facility_" + key]
            self.assertEqual(record["land_id"], "land_" + land)
            self.assertCountEqual(record["sea_accesses"], seas)
        self.assertEqual(self.edge("land_usr_kalmytskaya", "sea_m12")["naval_facility_ids"], [])
        for a in ("land_usr_kalmytskaya", "land_usr_stalingrad"):
            track = self.edge(a, "land_usr_western_kazakhstan")
            self.assertTrue(track["railway_connection"])
            self.assertEqual((track["source_rail_gauge"], track["target_rail_gauge"]), ("broad", "broad"))

    def test_facility_access_is_independent_of_other_coasts(self):
        # Iceland touches A3 and A4, but its anchor lies only on the A3 shore.
        self.edge("land_iceland", "sea_a3")
        self.edge("land_iceland", "sea_a4")
        self.assertEqual(
            set(self.naval_facilities("land_iceland").values()),
            {("minor_port", ("sea_a3",))},
        )
        self.assertEqual(self.edge("land_iceland", "sea_a4")["naval_facilities"], [])
        # Scotland's north port spans a sea divider; its two shipyards are
        # physically separate despite sharing a facility type.
        scotland = list(self.naval_facilities("land_gbr_scotland").values())
        self.assertCountEqual(scotland, [
            ("major_port", ("sea_a4", "sea_a6")),
            ("major_shipyard", ("sea_a4",)),
            ("major_shipyard", ("sea_a6",)),
        ])

    def test_false_shortcuts_are_removed(self):
        for source, target in (
            ("land_ger_eastern_germany", "land_ger_konigsberg"),
            ("land_pol_west_poland", "land_cze_bohemia"),
            ("land_pol_warsaw", "land_pol_podlachia"),
            ("land_pol_west_poland", "land_pol_podlachia"),
            ("land_gbr_london", "land_gbr_northern_england"),
            ("land_usa_great_lakes", "land_usa_midwest"),
            ("land_usa_chicago", "land_usa_new_york"),
            ("sea_m11", "sea_m12"),
            ("sea_a36", "sea_p31"),
        ):
            with self.subTest(pair=(source, target)):
                self.assertNotIn((source, target), self.edges)
                self.assertNotIn((target, source), self.edges)

    def test_confirmed_new_borders_and_rail_crossings(self):
        for source, target in (
            ("land_denmark", "land_ger_western_germany"),
            ("land_gbr_northern_ireland", "land_ireland"),
            ("land_nor_northern_norway", "land_swe_norrland"),
            ("land_usa_great_lakes", "land_usa_washington_dc"),
        ):
            with self.subTest(pair=(source, target)):
                self.assertIs(self.edge(source, target)["railway_connection"], True)
                self.assertIs(self.edge(target, source)["railway_connection"], True)
        self.assertEqual(
            self.edge("sea_a40", "sea_p76")["canal_or_strait"], "Panama Canal"
        )

    def test_short_land_borders_at_junctions(self):
        for a, b in (
            ("land_albania", "land_gre_thessaly"),
            ("land_angola", "land_bechuanaland"),
            ("land_azerbaijan", "land_southern_iraq"),
            ("land_chad", "land_nigeria"),
            ("land_estonia", "land_usr_northern_belorussia"),
            ("land_india_maharashtra", "land_iran_southern_iran"),
            ("land_mex_western_mexico", "land_usa_great_plains"),
            ("land_oman", "land_qatar"),
            ("land_tripoli", "land_tunisia"),
            ("land_tur_akdeniz", "land_tur_karadeniz"),
            ("land_usa_upper_midwest", "land_usa_western_united_states"),
            ("land_usr_northern_russia", "land_usr_western_russia"),
            ("land_usr_southern_yakutia", "land_usr_vanavara"),
        ):
            for source, target in ((a, b), (b, a)):
                with self.subTest(source=source, target=target):
                    edge = self.edge(source, target)
                    self.assertTrue(edge["passable"])
                    self.assertFalse(edge["railway_connection"])
                    self.assertFalse(edge["has_river"])
                    self.assertEqual(edge["river_crossing"], source == "land_azerbaijan")

    def test_syria_rail_and_river_enter_different_zones(self):
        syria = "land_syria"
        for other, rail in (("land_tur_akdeniz", True), ("land_tur_eastern_anatolia", False)):
            for a, b in ((syria, other), (other, syria)):
                edge = self.edge(a, b)
                self.assertTrue(edge["passable"])
                self.assertIs(edge["railway_connection"], rail)
                self.assertEqual(edge["source_rail_gauge"], "narrow" if rail else None)
                self.assertEqual(edge.get("river_channel_id"), None if rail else "baghdad")
                self.assertIs(edge["river_crossing"], not rail)

    def test_directed_combat_attributes_are_not_mirrored(self):
        # The adopted Abyssinia approach has additional mountain terrain only
        # when attacking inland; leaving the zone has desert terrain alone.
        self.assertEqual(
            set(self.edge("land_french_somaliland", "land_abyssinia")["border_terrain"]),
            {"desert", "mountain"},
        )
        self.assertEqual(
            self.edge("land_abyssinia", "land_french_somaliland")["border_terrain"],
            "desert",
        )
        self.assertEqual(
            set(self.edge("land_yemen", "land_aden")["border_terrain"]),
            {"desert", "mountain"},
        )
        self.assertIs(self.edge("sea_m3", "land_ita_rome")["river_crossing"], True)
        # The glossary establishes only the incoming combat penalty. It must
        # not create an outgoing penalty by mechanically mirroring the edge.
        self.assertIsNot(self.edge("land_ita_rome", "sea_m3")["river_crossing"], True)

    def test_nearby_track_does_not_imply_a_direct_railroad(self):
        for source, target in (
            ("land_gre_peloponnese", "land_gre_thessaly"),
            ("land_ivory_coast", "land_french_sudan"),
            ("land_bechuanaland", "land_cape_town"),
            ("land_usr_karelia", "land_usr_leningrad"),
            ("land_usa_great_plains", "land_usa_texas"),
            ("land_chile", "land_patagonia"),
            ("land_paraguay", "land_brazil_pampas"),
            ("land_usr_gorky", "land_usr_saratov"),
            ("land_southern_iraq", "land_transjordan"),
            ("land_azerbaijan", "land_iran_southern_iran"),
            ("land_fra_alsace_lorraine", "land_fra_picardy"),
            ("land_ger_eastern_germany", "land_pol_dolnoslaskie"),
        ):
            with self.subTest(pair=(source, target)):
                self.assertIs(self.edge(source, target)["railway_connection"], False)
                self.assertIs(self.edge(target, source)["railway_connection"], False)

    def test_point_contacts_and_intervening_zones(self):
        for source, target in (
            ("land_northern_iraq", "land_transjordan"),
            ("land_northern_iraq", "land_saudi_arabia"),
            ("land_latvia", "land_usr_leningrad"),
            ("land_esp_basque_country", "land_fra_southern_france"),
            ("land_fra_picardy", "land_ger_bavaria"),
            ("land_mauritania", "land_french_morocco"),
            ("land_can_manitoba", "land_usa_upper_midwest"),
            ("land_usr_kiev", "land_usr_orel_kursk"),
            ("land_usr_kiev", "land_usr_southern_belorussia"),
            ("land_usr_eastern_ukraine", "land_usr_tula_lipetsk"),
            ("land_usr_donets_kuban", "land_usr_stalingrad"),
        ):
            with self.subTest(unconfirmed_pair=(source, target)):
                self.assertNotIn((source, target), self.edges)
                self.assertNotIn((target, source), self.edges)

    def test_physical_review_matches_all_connections(self):
        review = json.loads((ROOT / "game_content/maps/gw36_manual_map_review.json").read_text())
        self.assertEqual(review["schema_version"], 3)
        self.assertEqual(review["authoring_sources"], {
            path.relative_to(ROOT).as_posix(): hashlib.sha256(path.read_bytes()).hexdigest()
            for path in (ROOT / "game_content/maps/authoring").glob("*.json")
        })
        self.assertEqual(review["physical_pairs"]["land_usa_great_lakes|land_usa_midwest"]["status"], "removed")
        pairs = set()
        for key, record in review["physical_pairs"].items():
            self.assertIn(record["status"], {"confirmed", "inferred_from_seam", "removed"}, key)
            if record["status"] != "removed":
                pairs.add(key)
            for source in record.get("source_reviews", []):
                self.assertNotIn("uncertain_fields", source)
                self.assertNotIn("relation_status", source)
        self.assertEqual(pairs, {"|".join(sorted(pair)) for pair in self.edges})
        self.assertEqual([row["id"] for row in review["deferred_findings"]], ["AP-094"])
        self.assertEqual(review["findings"]["AP-086"]["status"], "implemented")
        for (a, b), edge in self.edges.items():
            self.assertIsInstance(edge["passable"], bool, (a, b))
            if a.startswith("land_") and b.startswith("land_"):
                self.assertIsInstance(edge["railway_connection"], bool, (a, b))

    def test_open_map_rulings_exclude_historical_notes_and_unbuilt_routes(self):
        review = json.loads((ROOT / "game_content/maps/gw36_manual_map_review.json").read_text())
        rulings = review["open_rulings"]
        self.assertEqual(set(rulings), {"RCL-116", "RCL-117"})
        self.assertEqual(rulings["RCL-116"]["field"], "original_owner")
        self.assertCountEqual(rulings["RCL-116"]["node_ids"], [
            "land_fiji", "land_new_hebrides", "land_solomon_islands",
            "land_line_islands", "land_pitcairn_island", "land_gilbert_islands",
        ])
        self.assertEqual(rulings["RCL-117"]["field"], "rail_region_membership")
        self.assertCountEqual(rulings["RCL-117"]["node_ids"], [
            "land_aus_new_south_wales", "land_aus_northern_territory", "land_aus_queensland",
            "land_aus_south_australia", "land_aus_sydney", "land_aus_western_australia",
        ])

    def test_water_borders_keep_transit_and_landing_rules_separate(self):
        for a, b in (("sea_a3", "sea_a5"), ("sea_a5", "sea_a3")):
            self.assertIs(self.edge(a, b)["passable"], True)
            self.assertNotIn("passage_ids", self.edge(a, b))
        for a, b in (("sea_m8", "sea_i5"), ("sea_i5", "sea_m8")):
            self.assertIs(self.edge(a, b)["passable"], True)
            self.assertEqual(self.edge(a, b)["passage_ids"], ["canal_suez"])
        for a, b in (("sea_a9", "sea_p1"), ("sea_a9", "sea_a14")):
            self.assertNotIn((a, b), self.edges)
            self.assertNotIn((b, a), self.edges)
        coast = self.edge("sea_a44", "land_french_morocco")
        self.assertIs(coast["passable"], True)
        self.assertEqual(coast["naval_facilities"], [])
        reef = self.edge("sea_p64", "land_aus_queensland")
        self.assertIs(reef["passable"], True)
        self.assertIs(reef["amphibious_assault_allowed"], False)

    def test_sea_dividers_stop_at_shorelines(self):
        for a, b in (("a17", "a21"), ("a21", "a22"), ("a21", "a29"), ("m4", "m7")):
            for source, target in ((a, b), (b, a)):
                self.assertIs(self.edge("sea_" + source, "sea_" + target)["passable"], True)
        for a, b in (("a22", "a29"), ("m6", "m8")):
            self.assertNotIn(("sea_" + a, "sea_" + b), self.edges)
        for land, seas in (
            ("angola", {"a51", "a53"}), ("liberia", {"a48", "a51"}),
            ("usa_chicago", {"a24"}), ("can_ottawa", set()),
            ("esp_basque_country", {"a28", "a29"}), ("portugal", {"a35", "a44"}),
            ("colombia", {"a40", "a41", "p76"}), ("venezuela", {"a41"}), ("latvia", {"a14"}),
            ("french_morocco", {"a44", "m2"}), ("ita_sardinia", {"m1", "m2", "m3"}),
            ("ita_sicily", {"m2", "m3", "m4", "m6"}), ("gre_crete", {"m4", "m7", "m8"}),
            ("syria", {"m8", "m9"}), ("transjordan", {"m8", "i5"}),
            ("tur_karadeniz", {"m10", "m11"}), ("usr_southern_ukraine", {"m10", "m11"}),
            ("india_bengal", {"i11"}), ("british_malaya", {"i11", "i12", "p50"}),
            ("java", {"i13", "p59", "p61"}),
        ):
            with self.subTest(land=land):
                self.assertEqual({b[4:] for a, b in self.edges if a == "land_" + land
                                  and b.startswith("sea_")}, seas)

    def test_map_seam_and_short_borders(self):
        for source, target in (
            ("land_can_alberta_saskatchewan", "land_can_manitoba"),
            ("land_can_district_of_keewatin", "land_can_district_of_mackenzie"),
            ("land_mongolia_kobdo", "land_usr_novosibirsk"),
            ("land_pol_lubelskie", "land_usr_western_ukraine"),
            ("land_usa_great_plains", "land_usa_texas"),
            ("land_usa_midwest", "land_usa_upper_midwest"),
            ("land_usa_heartlands", "land_usa_upper_midwest"),
            ("land_usa_heartlands", "land_usa_great_plains"),
            ("land_usr_orel_kursk", "land_usr_donets_kuban"),
            ("sea_p42", "sea_p50"),
        ):
            with self.subTest(pair=(source, target)):
                self.edge(source, target)
                self.edge(target, source)

    def test_ordinary_barriers_and_printed_marsh_railway(self):
        for a, b in (
            ("land_rio_de_oro", "land_western_algeria"),
            ("land_western_egypt", "land_upper_egypt"),
            ("land_pol_lubelskie", "land_usr_western_ukraine"),
            ("land_usr_turkmenistan", "land_china_sinkiang"),
            ("land_brazil_amazon_jungle", "land_colombia"),
            ("land_brazil_amazon_jungle", "land_ecuador"),
        ):
            for source, target in ((a, b), (b, a)):
                edge = self.edge(source, target)
                self.assertIs(edge["passable"], False)
                self.assertIs(edge["railway_connection"], False)
        for (a, b), edge in self.edges.items():
            if a.startswith("sea_") or b.startswith("sea_"):
                self.assertIs(edge["railway_connection"], False)
            if edge["railway_connection"] and edge["passable"] is False:
                self.assertEqual({a, b}, {"land_usr_southern_belorussia", "land_usr_western_ukraine"})
        line = self.edge("land_usr_southern_belorussia", "land_usr_western_ukraine")
        self.assertIs(line["passable"], False)
        self.assertTrue(line["railway_connection"] and line["rail_through_impassable"])

    def test_tracks_follow_borders_without_skipping_intervening_zones(self):
        for source, node in self.nodes.items():
            if node["type"] == "land":
                self.assertEqual(node["printed_rail_coverage"],
                                 any(e["railway_connection"] for e in node["neighbors"]))
        for neighbor in ("land_lithuania", "land_ger_konigsberg", "land_usr_southern_belorussia"):
            self.assertFalse(self.edge("land_pol_lubelskie", neighbor)["railway_connection"])
        self.assertTrue(self.edge("land_pol_lubelskie", "land_pol_podlachia")["railway_connection"])
        self.assertTrue(self.edge("land_pol_podlachia", "land_usr_southern_belorussia")["gauge_change"])
        self.assertTrue(self.edge("land_kuwait", "land_southern_iraq")["railway_connection"])
        self.assertFalse(self.edge("land_india_delhi", "land_india_punjab")["railway_connection"])

    def test_checked_rails_and_strategic_regions(self):
        for a, b, gauge in (
            ("land_usr_saratov", "land_usr_ural", "broad"),
            ("land_iran_southern_iran", "land_india_punjab", "narrow"),
            ("land_usa_great_plains", "land_usa_heartlands", "narrow"),
        ):
            edge = self.edge(a, b)
            self.assertIs(edge["railway_connection"], True)
            self.assertEqual((edge["source_rail_gauge"], edge["target_rail_gauge"]), (gauge, gauge))
            self.assertIs(edge["gauge_change"], False)
        self.assertTrue(self.edge("land_rio_grande", "land_brazil_pampas")["gauge_change"])
        regions = self.document["rail_geography"]["memberships"]
        self.assertEqual(regions["land_india_punjab"], "asia")
        self.assertEqual(regions["land_iran_southern_iran"], "middle_east")
        self.assertEqual(regions["land_usr_ural"], "soviet_union")
        self.assertEqual(regions["land_lower_egypt"], "africa")

    def test_rail_omissions_separate_unused_borders_from_australia(self):
        rail = self.document["rail_geography"]
        missing = rail["unassigned"]
        self.assertEqual(set(missing), {k for k, v in rail["memberships"].items() if v is None})
        self.assertEqual({k for k, v in missing.items() if v["status"] == "awaiting_ruling"},
                         {k for k in self.nodes if k.startswith("land_aus_") and k != "land_aus_tasmania"})
        self.assertEqual(missing["land_panama"]["candidate_region_ids"], ["north_america", "south_america"])
        self.assertEqual(missing["land_haiti"]["candidate_region_ids"], ["north_america"])
        self.assertEqual(missing["land_borneo"]["candidate_region_ids"], ["asia"])
        self.assertEqual(missing["land_aus_tasmania"]["status"], "not_applicable")
        for land, row in missing.items():
            if row["status"] == "awaiting_ruling":
                self.assertEqual(row["ruling_id"], "RCL-117")
                continue
            links = [e for e in self.nodes[land]["neighbors"] if e["neighbor_id"].startswith("land_")]
            self.assertFalse(any(e["railway_connection"] or e["has_river"] for e in links), land)
            self.assertEqual(any(e["passable"] and not e["narrow_crossing"] for e in links),
                             row["status"] == "construction_only", land)

    def test_terrain_and_directional_rivers(self):
        self.assertEqual(self.nodes["land_greenland"]["terrain"], "tundra")
        self.assertEqual(self.nodes["land_can_baffin_island"]["terrain"], "tundra")
        self.assertEqual(self.nodes["land_azores"]["terrain"], "mountain")
        self.assertIs(self.edge("sea_a41", "land_brazil_amazon_jungle")["river_crossing"], True)
        for a, b in (("land_usr_western_russia", "land_usr_karelia"),
                     ("land_usr_yugria", "land_usr_lower_tunguska")):
            self.assertIs(self.edge(a, b)["river_crossing"], True)
            self.assertIs(self.edge(b, a)["river_crossing"], False)
        route = self.edge("land_usa_midwest", "land_usa_heartlands")
        self.assertTrue(route["has_river"])
        self.assertIs(route["river_crossing"], False)
        for a, b in (("land_usr_vyatka", "land_usr_sibir"), ("land_usr_sibir", "land_usr_vyatka")):
            self.assertIs(self.edge(a, b)["river_crossing"], True)
            self.assertIs(self.edge(a, b)["has_river"], False)
        self.assertIs(self.edge("land_usr_vyatka", "land_usr_yugria")["has_river"], True)

    def test_attack_directions_and_campaign_checks(self):
        for (a, b), edge in self.edges.items():
            self.assertIsNotNone(edge["border_terrain"], (a, b))
            self.assertNotIn("border_terrain_contains", edge)
            self.assertIsInstance(edge["river_crossing"], bool, (a, b))
            if b.startswith("sea_"):
                self.assertFalse(edge["river_crossing"], (a, b))
        # Terrain Glossary pp4, 7, 11–12 and RB §1.7 pp10–12.
        self.assertEqual(set(self.edge("land_sarawak", "land_borneo")["border_terrain"]),
                         {"mountain", "jungle"})
        self.assertEqual(self.edge("land_aus_western_australia", "land_aus_northern_territory")["border_terrain"],
                         "mountain")
        self.assertEqual(self.edge("land_fra_picardy", "land_neu_belgium")["border_terrain"], "mountain")
        self.assertEqual(self.edge("land_neu_belgium", "land_fra_picardy")["border_terrain"], "normal")
        self.assertEqual(set(self.edge("land_usr_evenkiland", "land_usr_northern_yakutia")["border_terrain"]),
                         {"tundra", "mountain"})
        self.assertFalse(self.edge("land_pol_west_poland", "land_pol_warsaw")["river_crossing"])
        self.assertTrue(self.edge("land_pol_warsaw", "land_pol_west_poland")["river_crossing"])
        self.assertFalse(self.edge("land_india_benares", "land_india_calcutta")["river_crossing"])
        self.assertTrue(self.edge("land_india_bengal", "land_india_calcutta")["river_crossing"])
        self.assertEqual(self.edge("land_aut_austria", "land_switzerland")["border_terrain"], "mountain")
        profile = json.loads((ROOT / "game_content/rules/gw36_movement_v43.json").read_text())
        for row in profile["river_crossings"]:
            self.assertIs(self.edge(row["from"], row["to"])["river_crossing"], row["river_crossing"])
        for row in profile["rail_gauges"]:
            edge = self.edge(*row["endpoints"])
            self.assertIs(edge["gauge_change"], row["gauge_change"])
            self.assertEqual(edge["source_rail_gauge"], row["gauge"])

    def test_river_routes_require_printed_continuity_across_the_border(self):
        self.assertFalse(self.edge("land_chad", "land_sudan")["has_river"])
        self.assertFalse(self.edge("land_oubangui_chari", "land_sudan")["has_river"])
        self.assertIn("land_western_egypt", self.edge("land_upper_egypt", "land_lower_egypt")["river_banks"])
        self.assertFalse(self.edge("land_upper_egypt", "land_western_egypt")["has_river"])
        self.assertTrue(self.edge("land_annam_tonkin", "land_cochinchina")["has_river"])
        self.assertEqual(self.edge("land_ita_northern_italy", "land_ita_rome")["river_channel_id"], "rome")
        self.assertEqual(self.edge("land_fra_normandy", "land_fra_paris")["river_channel_id"], "normandy")
        self.assertEqual(self.edge("land_fra_normandy", "land_fra_aquitaine")["river_channel_id"], "aquitaine")
        self.assertEqual(self.edge("land_usr_karelia", "land_usr_leningrad")["passage_ids"],
                         ["canal_baltic_white_sea"])
        syria = self.edge("land_syria", "land_southern_iraq")
        self.assertTrue(syria["passable"])
        self.assertFalse(syria["railway_connection"])
        self.assertCountEqual(syria["river_banks"], ["land_northern_iraq", "land_southern_iraq"])
        self.assertEqual(syria["river_channel_id"], self.edge("land_northern_iraq", "land_southern_iraq")["river_channel_id"])
        self.assertEqual(self.edge("land_manchuria_eastern", "land_usr_amur")["river_channel_id"], "amur")
        self.assertFalse(self.edge("land_manchuria_northern", "land_usr_chita")["has_river"])

    def test_traced_channels_and_banks(self):
        banks = ["land_usr_vanavara", "land_usr_angara"]
        self.assertEqual(self.edge(*banks)["river_banks"], banks)
        self.assertEqual(self.edge(*reversed(banks))["river_banks"], banks)
        western = self.edge(*banks)["river_channel_id"]
        eastern = self.edge("land_usr_angara", "land_usr_buryatia")["river_channel_id"]
        self.assertNotEqual(western, eastern)
        self.assertEqual(eastern, self.edge("land_usr_buryatia", "land_usr_chita")["river_channel_id"])
        danube = self.edge("land_cze_slovakia", "land_hun_hungary")
        self.assertEqual(danube["river_channel_id"], "danube")
        self.assertCountEqual(danube["river_banks"], ["land_cze_slovakia", "land_hun_hungary"])
        west = self.edge("land_tibet", "land_china_sikang")["river_channel_id"]
        east = self.edge("land_china_yunnan", "land_china_kweichow")["river_channel_id"]
        self.assertNotEqual(west, east)
        self.assertCountEqual(self.edge("land_china_sikang", "land_china_yunnan")["river_channel_ids"],
                              [west, east])
        channels = {}
        for (a, b), edge in self.edges.items():
            names = edge.get("river_channel_ids", [])
            if "river_channel_id" in edge:
                self.assertFalse(names)
                names = [edge["river_channel_id"]]
            self.assertIs(edge["has_river"], bool(names), (a, b))
            if names:
                self.assertTrue(edge["passable"] and not edge["narrow_crossing"])
                self.assertTrue(self.nodes[a]["type"] == self.nodes[b]["type"] == "land")
            for channel in names:
                links = channels.setdefault(channel, {})
                links.setdefault(a, set()).add(b)
        for name, links in channels.items():
            reached, todo = set(), {next(iter(links))}
            while todo:
                zone = todo.pop()
                reached.add(zone)
                todo.update(links[zone] - reached)
            self.assertEqual(reached, set(links), name)

    def test_land_symbols_are_complete_and_independent(self):
        for key, node in self.nodes.items():
            if node["type"] != "land":
                continue
            for flag in ("is_city", "is_capital", "is_victory_city"):
                self.assertIsInstance(node[flag], bool, key)
            self.assertEqual(node["current_owner"], node["original_owner"], key)
        for city in ("land_fin_helsinki", "land_ger_konigsberg", "land_gibraltar", "land_tobruk",
                     "land_tripoli", "land_usr_smolensk", "land_tur_ankara", "land_cape_town"):
            self.assertIs(self.nodes[city]["is_city"], True, city)
        self.assertFalse(self.nodes["land_usr_primorsky_krai"]["is_city"])
        self.assertTrue(self.nodes["land_india_calcutta"]["is_capital"])
        self.assertFalse(self.nodes["land_china_nanking"]["is_capital"])
        self.assertTrue(self.nodes["land_china_nanking"]["is_victory_city"])
        self.assertFalse(self.nodes["land_tur_istanbul"]["is_capital"])
        self.assertFalse(self.nodes["land_tur_ankara"]["is_capital"])
        self.assertEqual(self.nodes["land_usr_south_sakhalin"]["current_owner"], "Japan")
        for facility in self.document["facilities"].values():
            self.assertEqual(facility["review_status"], "confirmed", facility["id"])

    def test_original_production_matches_the_national_sheets(self):
        # RB §0.2 pp5–6 and the national sheets p1. Income at peace differs.
        for nation, total in (("United Kingdom", 25), ("FEC", 14), ("ANZAC", 7),
                              ("Soviet Union", 46), ("Germany", 20), ("Japan", 16),
                              ("France", 18), ("Italy", 10), ("United States", 63)):
            value = sum(t["ipp_value"] for t in self.nodes.values() if t["original_owner"] == nation)
            self.assertEqual(value, total, nation)
        for land in ("land_cape_town", "land_south_africa", "land_southwest_africa", "land_bechuanaland"):
            self.assertEqual(self.nodes[land]["original_owner"], "United Kingdom")
        self.assertEqual(self.nodes["land_abyssinia"]["original_owner"], "Abyssinia")
        review = json.loads((ROOT / "game_content/maps/gw36_manual_map_review.json").read_text())
        self.assertEqual({k for k, v in review["field_reviews"].items() if v["status"] == "unknown"},
                         {f"nodes/land_{k}/original_owner" for k in
                          ("pitcairn_island", "solomon_islands", "line_islands", "gilbert_islands")})

    def test_printed_original_nations(self):
        for zone, owner in (("land_esp_madrid", "Spanish Republicans"),
                            ("land_esp_balearic_islands", "Spanish Nationalists"),
                            ("land_mongolia_tannu_tuva", "Tannu Tuva"),
                            ("land_manchuria_rehe", "Japan")):
            self.assertEqual(self.nodes[zone]["original_owner"], owner)
        self.assertIsNone(self.nodes["sea_p27"]["original_owner"])
        home = json.loads((ROOT / "game_content/maps/gw36_nation_home_country.json").read_text())
        for nation in ("KMT", "CCP"):
            self.assertNotIn("land_mongolia_tannu_tuva", home["nations"][nation]["home_country_land_zone_ids"])

    def test_blocking_seas_follow_the_line_and_naval_paths_follow_the_water(self):
        rows = {c["id"].removeprefix("crossing_"): c for c in self.document["narrow_crossings"]}
        for key, seas in (
            ("denmark__swe_gotaland", ["sea_a12"]),
            ("fra_corsica__ita_sardinia", ["sea_m1"]),
            ("gibraltar__spanish_morocco", ["sea_m2"]),
            ("ita_rhodes__tur_akdeniz", ["sea_m7"]),
            ("ita_sicily__ita_southern_italy", ["sea_m3"]),
            ("java__lesser_sunda_islands", ["sea_p59", "sea_p60", "sea_p61"]),
        ):
            self.assertEqual(rows[key]["blocking_sea_ids"], seas)
        self.assertEqual(rows["fra_picardy__gbr_london"]["naval_transit_paths"], [
            {"kind": "sea_border", "sea_zone_ids": ["sea_a22", "sea_a23"]},
            {"kind": "facility_access", "facility_id": "facility_london_major_shipyard",
             "land_id": "land_gbr_london", "sea_id": "sea_a23"},
        ])
        self.assertEqual(rows["british_malaya__sumatra"]["naval_transit_paths"],
                         [{"kind": "sea_border", "sea_zone_ids": ["sea_i12", "sea_p50"]}])
        self.assertEqual(rows["usr_crimea__usr_donets_kuban"]["naval_transit_paths"][0]["facility_id"],
                         "facility_donets_kuban_major_port")
        for key in ("hainan__kwangtung", "jap_hokkaido__jap_honshu", "denmark__swe_gotaland"):
            self.assertEqual(rows[key]["naval_transit_paths"], [])
        self.assertEqual({k for k, row in rows.items() for path in row["naval_transit_paths"]
                          if path.get("sea_zone_ids") == ["sea_p7", "sea_p16"]},
                         {"jap_hokkaido__jap_kurile_islands", "jap_hokkaido__usr_south_sakhalin"})

    def test_northern_ireland_crossings(self):
        for destination in ("land_gbr_northern_england", "land_gbr_scotland"):
            crossing = self.edge("land_gbr_northern_ireland", destination)
            self.assertEqual(crossing["narrow_crossing_sea_zones"], ["sea_a17"])
            self.assertEqual(crossing["unit_capacity"], 2)
        self.assertEqual(len(self.document["narrow_crossings"]), 25)


if __name__ == "__main__":
    unittest.main()
