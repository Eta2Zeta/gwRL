#pragma once

#include "game/campaign.hpp"

namespace game::campaign {

// Orders that send units of one nation to one land zone, given in parts as a
// fleet's order is: first the nation and the zone, then, for one group of
// identical units after another, how many of them go. In Combat Movement they
// are the attacks of land units and aircraft (attack_zone, attack_send), in
// place of an order for each unit; the training order interface offers them
// (campaign_actions.cpp).
//
// What has been ordered so far is kept in State::actionInterface:
//   "order"      the order being given: its nation, its zone and how many units
//                it has sent, or null;
//   "held_back"  by nation, zone and group, how many units that could go were
//                not sent when the group was asked about. A group is asked about
//                again only when more of it can go than were held back, so each
//                attack is reached in one way.

// Units of one nation that are alike in everything but their names, and the
// orders that would send them the same way: which of them go makes no
// difference, only how many.
struct UnitGroup {
    std::string key;             // All that its units and their order share.
    std::vector<Action> orders;  // The single orders, one or more for each unit.
};

// Equal when the unit's state and type match, ignoring its id. Loaded units
// stay separate so a quantity choice never picks someone else's cargo.
std::string unitStackKey(const State&, const UnitState&);

// The single orders in groups: land units before aircraft, which may support an
// attack only once it is under way, then by unit type and where they start.
std::vector<UnitGroup> unitGroups(const State&, std::vector<Action> orders);

// Whether an order to a zone is being given.
bool zoneOrderOpen(const State&);
// The numbers of units the open order can send from the next group.
std::vector<Action> zoneOrderNumbers(const State&, const Rules& core);
// Puts the attacks as orders to a zone in place of the single orders in a list
// of legal actions.
void offerZoneOrders(const State&, const Rules& core, std::vector<Action>& actions);
// Carries out an attack_zone or an attack_send; false for any other action.
bool applyZoneOrder(State&, const Rules& core, const Action&);
// Ends the open order once no group is left to ask about.
void settleZoneOrder(State&, const Rules& core);
// Asks about every group again: dice or another player's choice may have changed
// what the moving player wants.
void reconsiderZoneOrders(State&);
void validateZoneOrders(const State&);

// The attacks that can be ordered now, for a page that shows a person a whole
// order at once: the open order's, or else one for each nation and zone. Each
// has its "nation", its "zone", whether it is "open", and the "groups" that can
// go, in the order they are asked about: the group's "name" in "held_back", the
// single "order" of its first unit, its "units" and the guns they can tow
// ("towed"), how many are "available" before any other group goes (where the
// first brings a decision of others, the order asks about the rest after it),
// whether they were held back ("held"), so that a new order does not ask about
// them, and whether they are aircraft that can go only "later", once a land unit
// has started the war.
json::Value zoneOrdersJson(const State&, const Rules& core);

}  // namespace game::campaign
