#include "game/zone_orders.hpp"

#include "game/air.hpp"
#include "game/catalog.hpp"
#include "game/movement.hpp"
#include "game/politics.hpp"
#include "game/position_facts.hpp"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <tuple>

namespace game::campaign {
namespace {
using V = json::Value;
using O = V::Object;

constexpr char orderField[] = "order", heldField[] = "held_back";
constexpr char zoneKind[] = "attack_zone", sendKind[] = "attack_send";

void require(bool yes, const char* message) {
    if (!yes) throw std::runtime_error(message);
}
V number(int value) { return V(static_cast<double>(value)); }
bool flagged(const Marks& flags, const MarkKey& key) { return flags.value(key) != 0; }

struct ZoneOrder {
    NationId nation;
    ZoneId zone;
    int sent{0};  // Units the order has sent so far; an order sends at least one.
};

std::optional<ZoneOrder> openOrder(const State& s) {
    const auto* order = s.actionInterface.find(orderField);
    if (!order || order->isNull()) return std::nullopt;
    return ZoneOrder{nationNumber(s, order->require("nation").asString()), zoneNumber(s, order->require("zone").asString()),
                     order->require("sent").asInt()};
}
void setField(State& s, const char* field, V value) {
    auto data = std::move(s.actionInterface).asObject();
    data.insert_or_assign(field, std::move(value));
    s.actionInterface = V(std::move(data));
}
void setOrder(State& s, const ZoneOrder& order) {
    setField(s, orderField, V(O{{"nation", V(nationName(s, order.nation))}, {"zone", V(zoneName(s, order.zone))},
                                {"sent", number(order.sent)}}));
}

// Someone else decides, dice roll or a battle must be fought before the moving
// player orders on.
bool interrupted(const State& s) {
    return s.terminal || s.chance || !s.decisions.empty() || flagged(s.flags, mark::immediate_land_battles) ||
           flagged(s.flags, mark::immediate_naval_battles);
}

const Id& unitOf(const Action& order) { return order.parameters.require("unit").asString(); }
const Id* towedBy(const Action& order) {
    const auto* towed = order.parameters.find("towed");
    return towed ? &towed->asString() : nullptr;
}
bool isFlight(const Action& order) { return order.kind != "movement_route"; }
// Whether an action is one unit's attack on a land zone, the last of its path.
bool attacksLand(const Action& order) {
    return order.kind == "movement_route" || order.kind == "air_ground_attack" || order.kind == "air_support";
}
ZoneId targetOf(const State& s, const Action& order) {
    return zoneNumber(s, order.parameters.require("path").asArray().back().asString());
}

// Everything about a unit but its name and its type.
void describe(const State& s, const UnitState& u, std::string& out) {
    const auto add = [&](int value) { (out += ' ') += std::to_string(value); };
    const auto zone = [&](ZoneId id) { (out += ' ') += zoneName(s, id); };
    const auto marks = [&](const Marks& all) {
        for (const auto& [mark, value] : all) {
            (out += ' ') += mark.name();
            add(value);
        }
        out += ';';
    };
    (out += ' ') += nationName(s, u.owner);
    zone(u.zone);
    zone(u.turnOrigin);
    add(u.movementRemaining.value_or(-1));
    add(u.movementAllowance.value_or(-1));
    add(u.damage);
    for (const auto passed : u.route) zone(passed);
    out += ';';
    for (const auto& mark : u.commitments) (out += ' ') += mark.name();
    out += ';';
    marks(u.turnFlags);
    marks(u.gameFlags);
    if (u.carriedBy) (out += "on ") += *u.carriedBy;
    if (!u.cargo.empty()) (out += "carrying as ") += u.id;
}

std::string groupKey(const State& s, const Action& order) {
    const auto& p = order.parameters;
    const auto& unit = s.units.at(unitOf(order));
    std::string key(isFlight(order) ? "1 " : "0 ");
    (key += unitTypeName(s, unit.type)) += '|';
    for (const auto& zone : p.require("path").asArray()) (key += zone.asString()) += '>';
    if (const auto* mode = p.find("mode")) key += mode->asString();
    if (const auto* towed = towedBy(order)) {
        const auto& gun = s.units.at(*towed);
        (key += "|tows ") += unitTypeName(s, gun.type);
        describe(s, gun, key);
    }
    // An aircraft starts its nation's battle for the zone or joins it, whichever
    // the case is; an attrition attack on the zone is another battle.
    if (const auto* battle = p.find("battle"); battle && flagged(s.battles.at(battle->asString()).flags, mark::attrition))
        (key += "|joins ") += battle->asString();
    key += '|';
    describe(s, unit, key);
    return key;
}
// A group's name in the record of what was held back.
std::string groupName(const State& s, const UnitGroup& group) {
    const auto& order = group.orders.front();
    return unitTypeName(s, s.units.at(unitOf(order)).type) + ' ' + order.parameters.require("path").asArray().front().asString() +
           ' ' + contentDigest(group.key).substr(0, 12);
}

// How many of the group can have an order each: a towed gun goes with one unit.
int unitsOf(const UnitGroup& group) {
    std::set<Id> units, towed;
    for (const auto& order : group.orders) {
        units.insert(unitOf(order));
        if (const auto* gun = towedBy(order)) towed.insert(*gun);
    }
    return static_cast<int>(towed.empty() ? units.size() : std::min(units.size(), towed.size()));
}

std::vector<UnitGroup> groupsOf(const State& s, const ZoneOrder& order, bool flights) {
    return unitGroups(s, flights ? airAttackOrders(s, order.nation, order.zone) : landAttackOrders(s, order.nation, order.zone));
}
// The group with this key as it stands now, if any of it can still be sent.
std::optional<UnitGroup> groupNow(const State& s, const ZoneOrder& order, const std::string& key, bool flights) {
    for (auto& group : groupsOf(s, order, flights))
        if (group.key == key) return std::move(group);
    return std::nullopt;
}

// Gives up to `count` units of the group their single orders, each through the
// rules' own order, and returns how many got one. It stops once someone else
// decides or dice roll. With `relist` it takes each order from the orders that
// are legal after the last, and so stops when none is left.
int sendUnits(State& s, const Rules& core, const ZoneOrder& order, UnitGroup group, int count, bool relist) {
    std::set<Id> gone;
    int sent = 0;
    while (sent < count) {
        const auto next = std::find_if(group.orders.begin(), group.orders.end(), [&](const Action& single) {
            const auto* gun = towedBy(single);
            return !gone.contains(unitOf(single)) && !(gun && gone.contains(*gun));
        });
        if (next == group.orders.end()) break;
        const Action single = std::move(*next);
        group.orders.erase(next);
        gone.insert(unitOf(single));
        if (const auto* gun = towedBy(single)) gone.insert(*gun);
        core.apply(s, single);
        ++sent;
        if (interrupted(s)) break;
        // The first aircraft of an attack starts its battle, which the others support.
        if (sent < count && (relist || single.kind == "air_ground_attack")) {
            auto rest = groupNow(s, order, group.key, isFlight(single));
            if (!rest) break;
            group = std::move(*rest);
        }
    }
    return sent;
}

// Whether the nation's land battle for the zone is on already, with the wars
// that its first unit started.
bool underWay(const State& s, const ZoneOrder& order) {
    return std::any_of(s.battles.begin(), s.battles.end(), [&](const auto& entry) {
        const auto& b = entry.second;
        return b.zone == order.zone && b.attacker == order.nation && !flagged(b.flags, mark::attrition) &&
               !flagged(b.flags, mark::air_mission) && !flagged(b.flags, mark::naval_battle) &&
               !flagged(b.flags, mark::amphibious_preparation) && !flagged(b.flags, mark::finished);
    });
}

// How many of the group can be sent now, one after another.
int sendable(const State& s, const Rules& core, const ZoneOrder& order, const UnitGroup& group) {
    const int units = unitsOf(group);
    if (units <= 1) return units;
    const auto& first = group.orders.front();
    // Two orders use up what the next one needs: a narrow crossing's capacity,
    // and a carrier's seat for an aircraft that cannot land ashore afterwards.
    std::vector<ZoneId> path;
    for (const auto& zone : first.parameters.require("path").asArray()) path.push_back(zoneNumber(s, zone.asString()));
    const bool limited = isFlight(first) ? !flightLandsAshore(s, unitOf(first), path)
                                         : first.parameters.require("mode").asString() == toString(MovementMode::NarrowCrossing);
    if (!limited && underWay(s, order)) return units;
    State probe = s.clone();
    if (limited) return sendUnits(probe, core, order, group, units, true);
    // The first unit may start a war. Then only it can go before others decide,
    // or the rest may not go at all.
    sendUnits(probe, core, order, group, 1, false);
    if (interrupted(probe)) return 1;
    const auto rest = groupNow(probe, order, group.key, isFlight(first));
    return 1 + (rest ? unitsOf(*rest) : 0);
}

const O* heldBack(const State& s, NationId nation, ZoneId zone) {
    const auto* all = s.actionInterface.find(heldField);
    const auto* zones = all ? all->find(nationName(s, nation)) : nullptr;
    const auto* groups = zones ? zones->find(zoneName(s, zone)) : nullptr;
    return groups ? &groups->asObject() : nullptr;
}
// Whether more of the group can go than were held back when it was asked about.
bool unasked(const State& s, const Rules& core, const ZoneOrder& order, const UnitGroup& group) {
    const auto* held = heldBack(s, order.nation, order.zone);
    if (!held) return true;
    const auto found = held->find(groupName(s, group));
    return found == held->end() ||
           (unitsOf(group) > found->second.asInt() && sendable(s, core, order, group) > found->second.asInt());
}

// The attacks among these orders, taken out of the list, by attacker and zone.
std::map<std::pair<NationId, ZoneId>, std::vector<Action>> takeAttacks(const State& s, std::vector<Action>& actions) {
    // An aircraft's order names the nation whose turn it is, so the attacker is the unit's owner.
    std::map<std::pair<NationId, ZoneId>, std::vector<Action>> attacks;
    std::erase_if(actions, [&](Action& action) {
        if (!attacksLand(action)) return false;
        const auto nation = s.units.at(unitOf(action)).owner;
        const auto zone = targetOf(s, action);
        attacks[{nation, zone}].push_back(std::move(action));
        return true;
    });
    return attacks;
}

struct Question {
    UnitGroup group;
    bool last{false};  // No other group is left to ask about.
};
// The first group the order has still to ask about.
std::optional<Question> nextQuestion(const State& s, const Rules& core, const ZoneOrder& order) {
    const PositionScope scope(s);
    std::optional<Question> result;
    for (const bool flights : {false, true})
        for (auto& group : groupsOf(s, order, flights)) {
            if (!unasked(s, core, order, group)) continue;
            if (result) return result;
            result = Question{std::move(group), false};
            if (order.sent > 0) return result;  // Whether others follow matters only until a unit goes.
        }
    if (result) result->last = true;
    return result;
}

Action zoneAction(const State& s, NationId nation, const Id& kind, Id id, O parameters) {
    Action action;
    action.id = std::move(id);
    action.kind = kind;
    action.player = politicalPlayer(s, nation);
    action.nation = nationName(s, nation);
    action.parameters = V(std::move(parameters));
    return action;
}

void giveNumber(State& s, const Rules& core, ZoneOrder order, const Action& action) {
    const auto& p = action.parameters;
    const int count = p.require("count").asInt(), available = p.require("available").asInt();
    const auto& kind = p.require("order_kind").asString();
    // The action carries the first unit's own order, which tells the group.
    O single = p.asObject();
    for (const auto* field : {"zone", "order_kind", "count", "available"}) single.erase(field);
    const auto wanted = canonicalJson(V(std::move(single)));
    auto groups = groupsOf(s, order, kind != "movement_route");
    const auto group = std::find_if(groups.begin(), groups.end(), [&](const UnitGroup& g) {
        return g.orders.front().kind == kind && canonicalJson(g.orders.front().parameters) == wanted;
    });
    require(group != groups.end() && count >= 0 && count <= available, "No such units to send");
    const auto name = groupName(s, *group);
    require(sendUnits(s, core, order, std::move(*group), count, false) == count, "Fewer units could be sent than ordered");
    order.sent += count;
    setOrder(s, order);
    if (interrupted(s) || count == available) return;
    const auto* all = s.actionInterface.find(heldField);
    O nations = all->asObject();
    O zones = nations.contains(action.nation) ? nations.at(action.nation).asObject() : O{};
    const auto& zone = zoneName(s, order.zone);
    O held = zones.contains(zone) ? zones.at(zone).asObject() : O{};
    held.insert_or_assign(name, number(available - count));
    zones.insert_or_assign(zone, V(std::move(held)));
    nations.insert_or_assign(action.nation, V(std::move(zones)));
    setField(s, heldField, V(std::move(nations)));
}
}  // namespace

std::vector<UnitGroup> unitGroups(const State& s, std::vector<Action> orders) {
    std::map<std::string, std::vector<Action>> groups;
    for (auto& order : orders) groups[groupKey(s, order)].push_back(std::move(order));
    std::vector<UnitGroup> result;
    for (auto& [key, singles] : groups) {
        // Units go in the order of their names, whatever order they are listed in.
        std::sort(singles.begin(), singles.end(), [](const Action& a, const Action& b) {
            const auto *first = towedBy(a), *second = towedBy(b);
            return std::forward_as_tuple(unitOf(a), first ? *first : Id{}) < std::forward_as_tuple(unitOf(b), second ? *second : Id{});
        });
        result.push_back({key, std::move(singles)});
    }
    return result;
}

bool zoneOrderOpen(const State& s) {
    const auto* order = s.actionInterface.find(orderField);
    return order && !order->isNull();
}

std::vector<Action> zoneOrderNumbers(const State& s, const Rules& core) {
    std::vector<Action> result;
    const auto order = openOrder(s);
    if (!order || interrupted(s)) return result;
    const auto question = nextQuestion(s, core, *order);
    if (!question) return result;
    const auto& single = question->group.orders.front();
    const int available = sendable(s, core, *order, question->group);
    for (int count = order->sent == 0 && question->last ? 1 : 0; count <= available; ++count) {
        O parameters = single.parameters.asObject();
        parameters.emplace("zone", V(zoneName(s, order->zone)));
        parameters.emplace("order_kind", V(single.kind));
        parameters.emplace("count", number(count));
        parameters.emplace("available", number(available));
        const V content(parameters);
        result.push_back(zoneAction(s, order->nation, sendKind, std::string(sendKind) + ':' + contentDigest(canonicalJson(content)),
                                    std::move(parameters)));
    }
    return result;
}

void offerZoneOrders(const State& s, const Rules& core, std::vector<Action>& actions) {
    if (s.clock.phase != Phase::CombatMovement || interrupted(s)) return;
    for (auto& [target, orders] : takeAttacks(s, actions)) {
        const ZoneOrder order{target.first, target.second, 0};
        std::map<Id, std::set<Id>> units;  // By type.
        const auto count = [&](const Action& single) {
            units[unitTypeName(s, s.units.at(unitOf(single)).type)].insert(unitOf(single));
        };
        if (!heldBack(s, order.nation, order.zone))
            for (const auto& single : orders) count(single);
        else
            for (const auto& group : unitGroups(s, std::move(orders)))
                if (unasked(s, core, order, group))
                    for (const auto& single : group.orders) count(single);
        if (units.empty()) continue;
        O numbers;
        for (const auto& [type, names] : units) numbers.emplace(type, number(static_cast<int>(names.size())));
        const auto& zone = zoneName(s, order.zone);
        actions.push_back(zoneAction(s, order.nation, zoneKind,
                                     std::string(zoneKind) + ':' + nationName(s, order.nation) + ':' + zone,
                                     O{{"zone", V(zone)}, {"units", V(std::move(numbers))}}));
    }
}

bool applyZoneOrder(State& s, const Rules& core, const Action& action) {
    if (action.kind == zoneKind) {
        require(!zoneOrderOpen(s), "An order to another zone is being given");
        setOrder(s, {nationNumber(s, action.nation), zoneNumber(s, action.parameters.require("zone").asString()), 0});
        return true;
    }
    if (action.kind != sendKind) return false;
    const auto order = openOrder(s);
    require(order && nationName(s, order->nation) == action.nation &&
                zoneName(s, order->zone) == action.parameters.require("zone").asString(),
            "No such order is being given");
    giveNumber(s, core, *order, action);
    return true;
}

void settleZoneOrder(State& s, const Rules& core) {
    const auto order = openOrder(s);
    if (order && !interrupted(s) && !nextQuestion(s, core, *order)) setField(s, orderField, V(nullptr));
}

void reconsiderZoneOrders(State& s) {
    if (const auto* held = s.actionInterface.find(heldField); held && !held->asObject().empty()) setField(s, heldField, V(O{}));
}

void validateZoneOrders(const State& s) {
    const auto& order = s.actionInterface.require(orderField);
    const auto& held = s.actionInterface.require(heldField);
    require(held.isObject(), "Units held back must be listed by nation");
    require((order.isNull() && held.asObject().empty()) || s.clock.phase == Phase::CombatMovement,
            "Orders to a zone belong to Combat Movement");
    const auto landZone = [&](const Id& name) {
        const auto zone = findZone(s, name);
        return zone && s.territories.contains(*zone);
    };
    if (!order.isNull()) {
        require(order.isObject() && order.asObject().size() == 3, "An order to a zone has unknown or missing fields");
        const auto &nation = order.require("nation"), &zone = order.require("zone"), &sent = order.require("sent");
        require(nation.isString() && hasNation(s, nation.asString()) && zone.isString() && landZone(zone.asString()) &&
                    sent.isNumber() && sent.asInt() >= 0,
                "Invalid order to a zone");
    }
    for (const auto& [nation, zones] : held.asObject()) {
        require(hasNation(s, nation) && zones.isObject() && !zones.asObject().empty(), "Units held back name an unknown nation");
        for (const auto& [zone, groups] : zones.asObject()) {
            require(landZone(zone) && groups.isObject() && !groups.asObject().empty(), "Units held back name an unknown zone");
            for (const auto& [group, count] : groups.asObject())
                require(!group.empty() && count.isNumber() && count.asInt() > 0, "Invalid number of units held back");
        }
    }
}

json::Value zoneOrdersJson(const State& s, const Rules& core) {
    V::Array result;
    if (s.clock.phase != Phase::CombatMovement || interrupted(s)) return V(std::move(result));
    const PositionScope scope(s);
    const auto open = openOrder(s);
    const auto add = [&](const ZoneOrder& order, const std::vector<UnitGroup>& groups) {
        V::Array offers;
        std::set<std::string> listed;
        const auto offer = [&](const State& now, const UnitGroup& group, bool later) {
            const bool held = !unasked(now, core, order, group);
            const auto name = groupName(now, group);
            if ((open && held) || !listed.insert(name).second) return;
            std::set<Id> units, towed;
            for (const auto& single : group.orders) {
                units.insert(unitOf(single));
                if (const auto* gun = towedBy(single)) towed.insert(*gun);
            }
            const auto names = [](const std::set<Id>& all) {
                V::Array list;
                for (const auto& id : all) list.emplace_back(id);
                return V(std::move(list));
            };
            const auto& single = group.orders.front();
            const int all = unitsOf(group);
            int available = sendable(now, core, order, group);
            if (available < all) {  // Where the first brings a decision of others, the rest can go after it.
                State probe = now.clone();
                sendUnits(probe, core, order, group, 1, false);
                if (interrupted(probe)) available = all;
            }
            offers.push_back(V(O{{"name", V(name)},
                {"order", V(O{{"kind", V(single.kind)}, {"parameters", single.parameters}})}, {"units", names(units)},
                {"towed", names(towed)}, {"available", number(available)}, {"held", V(held)}, {"later", V(later)}}));
        };
        for (const auto& group : groups) offer(s, group, false);
        if (!open && !underWay(s, order)) {
            State begun = s.clone();
            sendUnits(begun, core, order, groups.front(), 1, false);
            if (!interrupted(begun))
                for (const auto& group : groupsOf(begun, order, true)) offer(begun, group, true);
        }
        result.push_back(V(O{{"nation", V(nationName(s, order.nation))}, {"zone", V(zoneName(s, order.zone))},
                             {"open", V(open.has_value())}, {"groups", V(std::move(offers))}}));
    };
    if (open) {
        auto groups = groupsOf(s, *open, false);
        for (auto& flights : groupsOf(s, *open, true)) groups.push_back(std::move(flights));
        add(*open, groups);
    } else {
        auto actions = core.actions(s);
        for (auto& [target, orders] : takeAttacks(s, actions))
            add({target.first, target.second, 0}, unitGroups(s, std::move(orders)));
    }
    return V(std::move(result));
}

}  // namespace game::campaign
