"""Orders to attack a land zone, as search, saves and the play server see them (src/zone_orders.cpp).

The engine's own cases are in tests/zone_orders_tests.cpp. Here: whole random games in which every order is
given part by part, the comparison of tools/check_zone_orders.py on one of them, and an order that another
alliance's decision interrupts."""
import collections
import json
import random
import unittest

from studies.campaign.curriculum import make_env
from tests.attack_positions import interrupted_attack
from tools import check_zone_orders


def passed(env):
    """Pass every declaration of war offered."""
    while env.decision_kind() == "declaration_offer":
        env.apply_action(next(action for action in env.legal_actions() if action.kind == "pass_interrupt"))
    return env


def named(env, kind):
    return [action for action in env.legal_actions() if (action.raw or {}).get("kind") == kind]


class ZoneOrderTests(unittest.TestCase):
    def test_every_attack_by_single_orders_is_reached(self):
        found = collections.Counter()
        # Sample enough positions to include multi-zone attacks after legal menus change.
        check_zone_orders.check(5, 2, found, share=0.20, rounds=5)
        self.assertGreater(found["positions"], 5)
        self.assertGreater(found["attacks on several zones"], 0)

    def test_an_order_is_given_part_by_part_in_random_play(self):
        orders, most, zones = 0, 0, set()
        env, rng = make_env(11, calendar_rounds=4), random.Random(11)
        while not env.is_terminal():
            if env.decision_kind() == "chance":
                env.resolve_chance()
                continue
            actions = env.legal_actions()
            chosen = rng.choice(actions)
            if env.decision_kind() == "combat_movement":
                kinds = {(action.raw or {}).get("kind") for action in actions}
                # No unit has an order of its own to attack a land zone, and what a page is told of the
                # attacks is what the menu offers.
                self.assertFalse(kinds & {"movement_route", "air_ground_attack", "air_support"})
                offers = env.raw.zone_orders()
                if "attack_send" not in kinds:
                    # A page also lists units left at home by an attack of this turn: they may still join it.
                    new = {(offer["nation"], offer["zone"]) for offer in offers
                           if any(not group["held"] and not group["later"] for group in offer["groups"])}
                    self.assertEqual(new, {(action.raw["nation"], action.raw["parameters"]["zone"])
                                           for action in named(env, "attack_zone")})
                    zones |= {offer["zone"] for offer in offers}
                else:
                    # An open order is the only thing to decide: how many of one group go, none to all, or
                    # one at least where no other unit has gone and none is left to ask about.
                    self.assertEqual(kinds, {"attack_send"})
                    first = actions[0].raw["parameters"]
                    self.assertIn([action.raw["parameters"]["count"] for action in actions],
                                  (list(range(first["available"] + 1)), list(range(1, first["available"] + 1))))
                    self.assertEqual([(offer["zone"], offer["open"], offer["groups"][0]["available"]) for offer in offers],
                                     [(first["zone"], True, first["available"])])
                    most = max(most, first["available"])
                    # The order is part of the state, so a saved game goes on in the middle of it.
                    if rng.random() < 0.2:
                        restored = make_env(11, calendar_rounds=4)
                        restored.restore(env.serialize())
                        self.assertEqual([action.id for action in restored.legal_actions()],
                                         [action.id for action in actions])
                orders += (chosen.raw or {}).get("kind") == "attack_zone"
            env.apply_action(chosen)
        self.assertGreater(orders, 3)
        self.assertGreater(most, 1)
        self.assertGreater(len(zones), 3)

    def test_the_rest_of_an_interrupted_order_is_asked_about_again(self):
        env = passed(interrupted_attack())
        attack = next(action for action in named(env, "attack_zone")
                      if action.raw["parameters"]["zone"] == "land_kwangtung")
        self.assertEqual(attack.raw["parameters"]["units"], {"cavalry": 1, "infantry": 3})
        # A page is told of all of them: a person says how many go, and is asked again for those that wait.
        offer = next(offer for offer in env.raw.zone_orders() if offer["zone"] == "land_kwangtung")
        self.assertEqual([(group["order"]["parameters"]["unit"], group["available"]) for group in offer["groups"]],
                         [("kmt_cavalry_4", 1), ("kmt_infantry_1", 3)])
        env.apply_action(attack)
        # The first unit's arrival brings the CCP's decision, so no more than one is asked about before it. The
        # Cavalry stays at home; then an Infantry has to go.
        for numbers in ([0, 1], [1]):
            self.assertEqual([action.raw["parameters"]["count"] for action in env.legal_actions()], numbers)
            env.apply_action(env.legal_actions()[0])
        self.assertEqual((env.decision_kind(), env.current_decision_player()), ("politics_evolution", "comintern"))
        self.assertEqual(env.observation()["state"]["action_interface"]["order"],
                         {"nation": "kmt", "zone": "land_kwangtung", "sent": 1})
        env.apply_action(env.legal_actions()[0])
        # Then the order goes on, with the group left at home before asked about again.
        asked = []
        while env.current_decision_player() == "allies" and named(env, "attack_send"):
            last = env.legal_actions()[-1].raw["parameters"]
            state = env.observation()["state"]
            asked.append((state["units"][last["unit"]]["type"], last["available"]))
            env.apply_action(env.legal_actions()[-1])
        self.assertEqual(asked, [("cavalry", 1), ("infantry", 2)])
        state = json.loads(env.raw.serialize())["state"]
        self.assertIsNone(state["action_interface"]["order"])
        self.assertEqual([(battle["zone"], len(battle["attackers"])) for battle in state["battles"].values()],
                         [("land_kwangtung", 4)])


if __name__ == "__main__":
    unittest.main()
