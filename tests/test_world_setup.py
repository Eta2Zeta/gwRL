"""July 1936 opening inventory, including ships paid for but still in the queue."""
from collections import Counter
import hashlib
import json
import re
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
CONTENT = ROOT / "game_content"
WORLD = CONTENT / "scenarios/world_1936"
CHINA = CONTENT / "scenarios/japan_china_1936"


def read(path):
    return json.loads(path.read_text(encoding="utf-8"))


class WorldSetupTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.setup = read(WORLD / "setup.json")
        cls.map = read(CONTENT / "maps/gw36_manual_map.json")
        cls.roster = cls.setup["deployments"]
        cls.nations = cls.setup["participants"]
        catalog = CONTENT / "catalog/gw36_v43"
        cls.units = {u["id"]: u for f in ("land_air", "naval") for u in read(catalog / (f + ".json"))["units"]}
        cls.facilities = {f["id"] for f in read(catalog / "facilities.json")["facilities"]}

    def test_every_zone_has_a_distinct_display_point(self):
        board = read(WORLD / "positions.json")
        self.assertEqual(set(board["positions"]), set(self.map["nodes"]))
        self.assertEqual(len({tuple(p) for p in board["positions"].values()}), len(self.map["nodes"]))
        for zone, (x, y) in board["positions"].items():
            self.assertTrue(0 <= x < board["width"] and 0 <= y < board["height"], zone)
        marks = read(CONTENT / "maps/authoring/land_marks.json")
        for z, (x, y, _) in marks["ipp_labels"].items():
            a, b = board["positions"][z]
            self.assertLess((x-a)**2 + (y-b)**2, 75**2, z)

    def test_all_unsettled_map_and_game_rulings_have_host_choices(self):
        choices = read(WORLD / "rulings.json")
        covered = {v["source"] for v in choices.values()}
        for entry in choices.values():
            self.assertIn(entry["default"], entry["options"])
            self.assertGreaterEqual(len(entry["options"]), 2)
            self.assertTrue(entry["label"] and entry["group"])
        register = (CONTENT / "rules/clarifications.md").read_text(encoding="utf-8")
        for line in register.splitlines():
            if line.startswith("| [RCL-") and "| Open |" in line:
                self.assertIn(line.split("]")[0][3:], covered)
        questions = (ROOT / "docs/questions.md").read_text(encoding="utf-8")
        followups = set(re.findall(r"^- \[(Q-\d+) · RCL-\d+\]", questions, re.MULTILINE))
        linked = {v["follow_up"] for v in choices.values() if "follow_up" in v}
        self.assertEqual(followups, linked | {q for q in covered if q.startswith("Q-")})

    def test_national_guides_cover_all_treasuries_and_french_successors(self):
        guide = read(WORLD / "nations.json")
        participants = {n for n, row in self.nations.items() if "starting_ipp" in row}
        self.assertEqual(set(guide), participants | {"free_france", "vichy"})
        for nation, rules in guide.items():
            self.assertTrue(rules["source"] and rules["surrender"] and rules["abilities"], nation)
            self.assertTrue(all(rules["abilities"].values()), nation)

    def test_each_technology_has_a_player_summary_and_known_unlocks(self):
        catalog = CONTENT / "catalog/gw36_v43"
        tech = read(catalog / "technologies.json")["technologies"]
        units = {u["id"] for file in ("naval", "land_air") for u in read(catalog / (file + ".json"))["units"]}
        guide = read(WORLD / "technologies.json")
        self.assertEqual(set(guide), {t["id"] for t in tech})
        for item in tech:
            self.assertTrue(guide[item["id"]].strip())
            self.assertFalse(set(item["unlocks"]) - units)

    def test_monroe_markers_are_unique_seas(self):
        ids = self.setup["monroe_seas"]
        self.assertEqual(len(set(ids)), 32)
        self.assertEqual(len(ids), len(set(ids)))
        for zone in ids:
            self.assertEqual(self.map["nodes"][zone]["type"], "sea")

    def test_original_possession_and_accounts(self):
        totals = Counter()
        for key, node in self.map["nodes"].items():
            if node["type"] != "land":
                continue
            if key in self.setup["islands_pending_ruling"]:
                self.assertEqual(node["ipp_value"], 0)
                continue
            owner = self.setup["map_owners"][node["original_owner"]]
            self.assertIn(owner, self.nations)
            totals[owner] += node["ipp_value"]
        self.assertEqual(self.setup["turn_order"], [
            "germany", "ccp", "ussr", "japan", "great_britain", "france", "italy", "kmt", "usa"])
        expected = dict(germany=20, ccp=2, ussr=4, japan=16, great_britain=11, fec=5, anzac=3,
                        france=6, italy=10, kmt=6, usa=6)
        self.assertEqual({k: v["starting_ipp"] for k, v in self.nations.items() if "starting_ipp" in v}, expected)
        for k in expected:
            self.assertEqual(totals[k], self.nations[k]["full_production"], k)
        for count, seats in self.setup["seats"].items():
            self.assertEqual(set(seats.values()), set(range(1, int(count) + 1)))
            self.assertEqual(set(seats), set(expected))
            self.assertEqual({seats[c] for c in self.setup["shared_turns"]["great_britain"]}, {3})

    def test_sources_and_placements(self):
        for key, source in self.setup["sources"].items():
            self.assertEqual(hashlib.sha256((ROOT / source["path"]).read_bytes()).hexdigest(), source["sha256"], key)
        opened = Counter()
        structures = Counter()
        for nation, rows in self.roster.items():
            self.assertIn(self.nations[nation]["source"], self.setup["sources"])
            for zone, row in rows.items():
                node = self.map["nodes"][zone]
                if node["type"] == "land":
                    self.assertEqual(self.setup["map_owners"][node["original_owner"]], nation)
                for kind, count in row.items():
                    self.assertGreater(count, 0)
                    if kind in self.facilities:
                        self.assertEqual(node["type"], "land")
                        structures[kind] += count
                        continue
                    opened[nation] += count
                    classes = self.units[kind]["classes"]
                    if node["type"] == "sea" and "aircraft" in classes:
                        loads = self.setup["carrier_aircraft"][zone]
                        self.assertEqual(sum(cargo.count(kind) for cargo in loads.values()), count)
                        for carrier, cargo in loads.items():
                            self.assertIn(carrier, row)
                            self.assertLessEqual(len(cargo), self.units[carrier]["states"][0]["carrier_capacity"])
                    else:
                        self.assertEqual("naval" in classes, node["type"] == "sea", (nation, zone, kind))
        self.assertEqual(structures, dict(minor_factory=19, medium_factory=6, major_factory=15,
                                         fortification=9, coastal_artillery=8))
        self.assertEqual(sum(opened.values()), 551)
        self.assertEqual({k: opened[k] for k in self.setup["seats"]["3"]},
                         dict(germany=30, ccp=5, ussr=50, japan=56, great_britain=39, fec=18,
                              anzac=9, france=30, italy=33, kmt=12, usa=49))
        self.assertNotIn("vichy", opened)
        self.assertNotIn("free_france", opened)
        self.assertNotIn("dadao", opened)

    def test_ships_and_queues_do_not_duplicate_units(self):
        self.assertEqual(len(self.setup["ship_queues"]), 17)
        for row in self.setup["ship_queues"]:
            self.assertLessEqual(row["position"], len(self.units[row["type"]]["purchase_costs"]))
            self.assertGreater(row["position"], 0)
            self.assertIn("naval", self.units[row["type"]]["classes"])
        self.assertEqual(sum(sum(t["ships"].values()) for t in self.setup["in_port"].values()), 24)
        for sea, group in self.setup["in_port"].items():
            self.assertIn(sea, self.map["facilities"][group["facility"]]["sea_accesses"])
            self.assertNotIn("coastal_submarine", group["ships"])
            self.assertLessEqual(Counter(group["ships"]), Counter(self.roster[group["nation"]][sea]))
        self.assertEqual(self.setup["reinforcements"]["war_with_usa"]["japan"],
                         {"queue_1": {"light_carrier": 1}, "queue_2": {"light_carrier": 2}})

    def test_world_matches_retained_campaign_pieces(self):
        for row in read(CHINA / "japan_setup.json")["placements"]:
            counts = Counter()
            for stack in row["units"] + row["facilities"]:
                counts[stack["type"]] += stack["count"]
            self.assertEqual(self.roster["japan"][row["node_id"]], counts)
        for row in read(CHINA / "china_minor_setup.json")["territories"]:
            self.assertEqual(self.roster[row["owner_id"]].get(row["node_id"], {}),
                             {s["type"]: s["count"] for s in row["units"]})
