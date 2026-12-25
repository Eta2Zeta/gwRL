#include "game/air.hpp"
#include "game/campaign_actions.hpp"
#include "game/campaign_audit.hpp"
#include "game/catalog.hpp"
#include "game/movement.hpp"
#include "game/naval.hpp"
#include "game/politics.hpp"
#include "game/zone_orders.hpp"

#include <algorithm>
#include <functional>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>

// Orders to a zone in Combat Movement (zone_orders.hpp): that they allow every
// attack the single orders of campaignRules() allow, each in one way, and what
// happens to an order that someone else's decision interrupts.
namespace {
using namespace game::campaign;
using V = game::json::Value;
using O = V::Object;
using A = V::Array;
const Id beiping = "land_china_beiping", hopeh = "land_china_hopeh", shantung = "land_china_shantung",
         rehe = "land_manchuria_rehe", suiyuan = "land_china_suiyuan", hainan = "land_hainan",
         kwangtung = "land_kwangtung", kweichow = "land_china_kweichow", p14 = "sea_p14", korea = "land_korea";

void check(bool yes, const std::string& message) {
    if (!yes) throw std::runtime_error(message);
}
void rejects(const std::function<void()>& callback, const std::string& message) {
    try {
        callback();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error(message);
}

const State& scenario() {
    static const auto source = loadScenario(std::filesystem::path(GWRL_SOURCE_DIR) /
                                            "game_content/scenarios/japan_china_1936");
    return source;
}
void war(State& s, const Id& first, const Id& second) {
    s.nations.at(nationNumber(s, first)).atWarWith.insert(nationNumber(s, second));
    s.nations.at(nationNumber(s, second)).atWarWith.insert(nationNumber(s, first));
}
// Combat Movement of a nation's turn, with Japan at war with the KMT and no units.
State fixture(const Id& actor = "japan") {
    auto s = scenario().clone();
    s.units.clear();
    s.facilities.clear();
    s.construction.clear();
    s.repairs.clear();
    const auto& order = s.definition->turnOrder;
    const auto turn = std::find(order.begin(), order.end(), actor) - order.begin();
    s.clock.nationIndex = static_cast<int>(turn);
    s.clock.playerTurnSerial = static_cast<std::uint64_t>(turn);
    s.clock.phase = Phase::CombatMovement;
    for (std::size_t n = 0; n < order.size(); ++n)
        s.completedTurns[nationNumber(s, order[n])] = n < static_cast<std::size_t>(turn) ? 1 : 0;
    war(s, "japan", "kmt");
    s.captureTurnStart();
    return s;
}
void possess(State& s, const Id& nation, const std::vector<Id>& zones) {
    for (const auto& zone : zones) s.territories.at(zoneNumber(s, zone)).possessor = nationNumber(s, nation);
}
void add(State& s, const Id& id, const Id& type, const Id& zone, const Id& owner = "japan") {
    UnitState u;
    u.id = id;
    u.type = unitTypeNumber(s, type);
    u.owner = nationNumber(s, owner);
    u.zone = u.turnOrigin = zoneNumber(s, zone);
    u.movementAllowance = u.movementRemaining =
        s.definition->catalog->stats(u.type, 0, catalogContext(s, u.owner, u.zone)).movement;
    s.units.emplace(id, std::move(u));
}
void add(State& s, int count, const Id& type, const Id& zone, const Id& owner = "japan") {
    for (int n = 1; n <= count; ++n) add(s, owner + '_' + type + '_' + std::to_string(n) + '_' + zone, type, zone, owner);
}
void aboard(State& s, const Id& carrier, const std::vector<Id>& planes) {
    for (const auto& plane : planes) {
        add(s, plane, "fighter", zoneName(s, s.units.at(carrier).zone));
        attachCargo(s, carrier, plane);
    }
}

Engine agents(const State& s) { return Engine(s, trainingCampaignRules(), 7); }
Engine people(const State& s) { return Engine(s, campaignRules(), 7); }
using Predicate = std::function<bool(const Action&)>;
const Predicate any = [](const Action&) { return true; };
std::vector<Action> offered(const Engine& e, const Id& kind, const Predicate& matches = any) {
    std::vector<Action> found;
    for (auto& a : e.legalActions())
        if (a.kind == kind && matches(a)) found.push_back(a);
    return found;
}
void choose(Engine& e, const Id& kind, const Predicate& matches = any) {
    const auto found = offered(e, kind, matches);
    check(!found.empty(), "Missing action " + kind);
    e.step(found.front());
}
Predicate at(const Id& zone, const Id& nation = "japan") {
    return [=](const Action& a) { return a.nation == nation && a.parameters.require("zone").asString() == zone; };
}
int numberOf(const Action& a, const char* field) { return a.parameters.require(field).asInt(); }
// Answers the open order's question about the units of this type.
void send(Engine& e, const Id& type, int count) {
    const auto menu = e.legalActions();
    const auto& unit = menu.front().parameters.require("unit").asString();
    check(menu.front().kind == "attack_send", "No question about how many units go");
    check(unitTypeName(e.state(), e.state().units.at(unit).type) == type, "The question is not about " + type);
    choose(e, "attack_send", [&](const Action& a) { return numberOf(a, "count") == count; });
}

// What stands where after the orders and in which battle, whatever the units' names.
std::string attack(const State& s) {
    const auto mark = [&](const MarkKey& key) {
        const auto name = key.name();
        const auto colon = name.find(':');
        if (colon == std::string::npos) return name;
        const auto argument = name.substr(colon + 1);
        return name.substr(0, colon + 1) + (s.units.contains(argument) ? unitTypeName(s, s.units.at(argument).type) : argument);
    };
    const auto describe = [&](const Id& id) {
        const auto& u = s.units.at(id);
        std::string out = unitTypeName(s, u.type) + ' ' + nationName(s, u.owner) + ' ' + zoneName(s, u.zone) + ' ' +
                          std::to_string(u.movementRemaining.value_or(-1));
        for (const auto zone : u.route) out += '>' + zoneName(s, zone);
        std::multiset<std::string> marks;
        for (const auto& key : u.commitments) marks.insert(mark(key));
        for (const auto& [key, value] : u.turnFlags) marks.insert(mark(key) + '=' + std::to_string(value));
        for (const auto& name : marks) out += ' ' + name;
        return u.carriedBy ? out + " on " + unitTypeName(s, s.units.at(*u.carriedBy).type) : out;
    };
    std::multiset<std::string> parts;
    for (const auto& [id, unit] : s.units) parts.insert(describe(id));
    for (const auto& [id, b] : s.battles) {
        std::string out = "battle " + zoneName(s, b.zone) + ' ' + nationName(s, b.attacker) + ' ' + b.stage;
        std::multiset<std::string> sides;
        for (const auto& [key, value] : b.flags) sides.insert(mark(key));
        for (const auto& unit : b.attackers) sides.insert(describe(unit));
        for (const auto& side : sides) out += " [" + side + ']';
        parts.insert(out);
    }
    std::string all;
    for (const auto& part : parts) (all += part) += '\n';
    return all;
}

const std::set<Id> single {"movement_route", "air_ground_attack", "air_support"};
// Every attack on the zone that single orders reach.
std::set<std::string> bySingleOrders(const State& s, const Id& zone) {
    std::set<std::string> seen {attack(s)};
    std::vector<Engine> open;
    open.push_back(people(s));
    while (!open.empty()) {
        const auto now = std::move(open.back());
        open.pop_back();
        for (const auto& a : now.legalActions()) {
            if (!single.contains(a.kind) || a.parameters.require("path").asArray().back().asString() != zone) continue;
            auto next = now.clone();
            next.step(a);
            if (seen.insert(attack(next.state())).second) open.push_back(std::move(next));
        }
    }
    return seen;
}
// Every attack on the zone that orders to it reach, and in how many ways each.
std::map<std::string, int> byZoneOrders(const State& s, const Id& zone) {
    std::map<std::string, int> ways;
    std::vector<Engine> open;
    open.push_back(agents(s));
    while (!open.empty()) {
        const auto now = std::move(open.back());
        open.pop_back();
        const bool ordering = zoneOrderOpen(now.state());
        if (!ordering) ++ways[attack(now.state())];
        for (const auto& a : now.legalActions()) {
            check(!single.contains(a.kind), "A single attack order is still offered");
            check(!ordering || a.kind == "attack_send", "An open order offers something else");
            if (a.kind != "attack_send" && !(a.kind == "attack_zone" && a.parameters.require("zone").asString() == zone)) continue;
            auto next = now.clone();
            next.step(a);
            open.push_back(std::move(next));
        }
    }
    return ways;
}
void everyAttackInOneWay(const std::string& name, const State& s, const Id& zone, std::size_t least) {
    const auto wanted = bySingleOrders(s, zone);
    const auto given = byZoneOrders(s, zone);
    check(wanted.size() >= least, name + ": the case has only " + std::to_string(wanted.size()) + " attacks");
    for (const auto& state : wanted) check(given.contains(state), name + ": orders to the zone miss the attack\n" + state);
    for (const auto& [state, ways] : given) {
        check(wanted.contains(state), name + ": orders to the zone make an attack that single orders do not:\n" + state);
        check(ways == 1, name + ": " + std::to_string(ways) + " ways to the attack\n" + state);
    }
}

void everyAttackIsReachedInOneWay() {
    auto s = fixture();
    possess(s, "japan", {beiping, rehe});
    possess(s, "kmt", {hopeh});
    add(s, 2, "infantry", beiping);
    add(s, 1, "cavalry", beiping);
    add(s, 2, "motorized_infantry", beiping);
    add(s, 2, "artillery", beiping);  // Moves with a motorized unit that tows it, or with infantry by itself.
    add(s, 1, "infantry", hopeh, "kmt");
    s.captureTurnStart();
    everyAttackInOneWay("land units and guns that can be towed", s, hopeh, 30);

    // Either nation attacks a zone in a turn, never both (RCL-024).
    s = fixture();
    ensureDadao(s);
    war(s, "dadao", "kmt");
    possess(s, "japan", {beiping});
    possess(s, "dadao", {suiyuan});
    possess(s, "kmt", {hopeh});
    add(s, 2, "infantry", beiping);
    add(s, 3, "infantry", suiyuan, "dadao");
    add(s, 1, "infantry", hopeh, "kmt");
    s.captureTurnStart();
    everyAttackInOneWay("Japan or the Dadao Government", s, hopeh, 6);

    // Two fighters in one sea zone need the two seats of their carriers again;
    // those that can land ashore do not.
    s = fixture();
    possess(s, "japan", {beiping});
    possess(s, "kmt", {hopeh});
    add(s, 1, "infantry", beiping);
    add(s, 2, "fighter", beiping);
    add(s, "carrier", "light_carrier", p14);
    aboard(s, "carrier", {"deck"});
    add(s, 1, "infantry", hopeh, "kmt");
    s.captureTurnStart();
    everyAttackInOneWay("aircraft that attack or support", s, hopeh, 8);

    // A landing the fleet has declared: aircraft can only support it.
    s = fixture();
    possess(s, "japan", {beiping});
    possess(s, "kmt", {shantung});
    add(s, "transport", "naval_transport", p14);
    add(s, "landing", "infantry", p14);
    attachCargo(s, "transport", "landing");
    add(s, 2, "fighter", beiping);
    add(s, 1, "infantry", shantung, "kmt");
    s.captureTurnStart();
    auto fleet = agents(s);
    choose(fleet, "naval_declare_assault", at(shantung));
    everyAttackInOneWay("aircraft that support a landing", fleet.state(), shantung, 3);

    // An attrition attack from the next zone is a combat apart, which no
    // aircraft joins (RB 10.5.3): they attack as if there were none.
    s = fixture();
    possess(s, "japan", {beiping});
    possess(s, "kmt", {hopeh});
    add(s, 1, "advanced_artillery", beiping);
    add(s, 1, "infantry", beiping);
    add(s, 2, "fighter", beiping);
    add(s, 1, "infantry", hopeh, "kmt");
    s.captureTurnStart();
    auto guns = agents(s);
    choose(guns, "land_declare_attrition", at(hopeh));
    everyAttackInOneWay("aircraft beside an attrition attack", guns.state(), hopeh, 5);

    // One Marine a turn crosses from Hainan (map.json, unit_capacity).
    s = fixture();
    possess(s, "japan", {hainan});
    possess(s, "kmt", {kwangtung});
    add(s, 3, "marine", hainan);
    add(s, 1, "fighter", hainan);
    add(s, 1, "infantry", kwangtung, "kmt");
    s.captureTurnStart();
    everyAttackInOneWay("a Narrow Crossing", s, kwangtung, 4);
    auto crossing = agents(s);
    choose(crossing, "attack_zone", at(kwangtung));
    check(numberOf(crossing.legalActions().front(), "available") == 1, "A Narrow Crossing took more units than its capacity");
}

void anOrderAsksGroupByGroup() {
    auto s = fixture();
    possess(s, "japan", {beiping, rehe});
    possess(s, "kmt", {hopeh});
    add(s, 3, "infantry", beiping);
    add(s, 1, "cavalry", beiping);
    add(s, "tired", "cavalry", beiping);
    s.units.at("tired").movementRemaining = 1;  // Any difference between units makes two groups of them.
    add(s, 1, "cavalry", rehe);                 // So does the way they come.
    add(s, 1, "fighter", beiping);
    add(s, 1, "infantry", hopeh, "kmt");
    s.captureTurnStart();
    auto e = agents(s);
    const auto zones = offered(e, "attack_zone", at(hopeh));
    check(zones.size() == 1 && zones.front().id == "attack_zone:japan:" + hopeh, "Not one order for one zone");
    check(canonicalJson(zones.front().parameters.require("units")) == R"({"cavalry":3,"fighter":1,"infantry":3})",
          "The order does not say which units could go");
    e.step(zones.front());
    check(!e.legalActions().empty() && e.legalInterrupts().empty(), "A declaration interrupts an order that is being given");
    std::vector<std::pair<Id, int>> asked;
    while (zoneOrderOpen(e.state())) {
        const auto menu = e.legalActions();
        check(std::all_of(menu.begin(), menu.end(), [](const Action& a) { return a.kind == "attack_send"; }),
              "An open order offers something else");
        const auto& p = menu.front().parameters;
        asked.emplace_back(unitTypeName(e.state(), e.state().units.at(p.require("unit").asString()).type), numberOf(menu.front(), "available"));
        const int least = numberOf(menu.front(), "count");
        check(menu.size() == static_cast<std::size_t>(asked.back().second - least + 1) && least == 0,
              "The numbers of units to send are not none to all");
        e.step(menu.front());
        if (asked.size() == 4) break;
    }
    // Land units before aircraft, by type. The aircraft is the last that can
    // go, and an order sends at least one unit.
    check(asked == std::vector<std::pair<Id, int>>({{"cavalry", 1}, {"cavalry", 1}, {"cavalry", 1}, {"infantry", 3}}),
          "The groups are not asked about in their order");
    const auto last = e.legalActions();
    check(last.size() == 1 && numberOf(last.front(), "count") == 1 && last.front().parameters.require("order_kind").asString() == "air_ground_attack",
          "An order could end without sending a unit");
    e.step(last.front());
    check(!zoneOrderOpen(e.state()) && e.state().battles.size() == 1, "The order did not end with its last group");

    // Every unit goes by the order it would have had alone, in the order of their names.
    auto many = agents(s), one = people(s);
    choose(many, "attack_zone", at(hopeh));
    while (zoneOrderOpen(many.state())) many.step(many.legalActions().back());
    for (bool more = true; more;) {
        more = false;
        for (const auto& a : one.legalActions())
            if (single.contains(a.kind) && a.parameters.require("path").asArray().back().asString() == hopeh) {
                one.step(a);
                more = true;
                break;
            }
    }
    check(attack(many.state()) == attack(one.state()), "All units together attack in another way than one by one");
}

void whatWasHeldBackIsNotAskedAgain() {
    auto s = fixture();
    possess(s, "japan", {beiping, rehe});
    possess(s, "kmt", {hopeh, suiyuan});
    add(s, 3, "infantry", beiping);
    add(s, 1, "infantry", hopeh, "kmt");
    add(s, 1, "infantry", suiyuan, "kmt");
    s.captureTurnStart();
    auto e = agents(s);
    choose(e, "attack_zone", at(hopeh));
    send(e, "infantry", 1);
    const auto& held = e.state().actionInterface.require("held_back").require("japan").require(hopeh).asObject();
    check(!zoneOrderOpen(e.state()) && held.size() == 1 && held.begin()->second.asInt() == 2, "The units held back are not recorded");
    check(offered(e, "attack_zone", at(hopeh)).empty(), "The same attack could be ordered in a second way");
    choose(e, "attack_zone", at(suiyuan));
    send(e, "infantry", 1);
    check(offered(e, "attack_zone").empty() && offered(e, "end_phase").size() == 1, "An order for fewer units of a group asked about it again");
    // More of the group than were held back can go: it is asked about again.
    auto more = e.state().clone();
    for (const auto& id : {Id("new_1"), Id("new_2")}) add(more, id, "infantry", beiping);
    more.captureTurnStart();
    for (auto& [id, unit] : more.units) unit.turnOrigin = zoneNumber(more, isNation(more, unit.owner, "japan") ? beiping : zoneName(more, unit.zone));
    auto again = agents(more);
    check(offered(again, "attack_zone", at(hopeh)).size() == 1, "Units that can go now were not offered");
    choose(e, "end_phase");
    check(e.state().actionInterface.require("held_back").asObject().empty(), "What was held back outlived the phase");
}

// The KMT attacks Kwangtung's warlord, who then joins the CCP and lifts it to
// 13 IPP: the CCP chooses its capital before the rest of the attack can go
// (refreshPoliticalState, politics.cpp).
void aDecisionOfOthersInterruptsAnOrder() {
    auto s = fixture("kmt");
    possess(s, "ccp", {"land_china_shensi", shantung, beiping, hopeh, "land_china_hunan", "land_china_nanking"});
    possess(s, "kmt", {kweichow, "land_china_szechwan"});
    add(s, 3, "infantry", kweichow, "kmt");
    add(s, 1, "cavalry", kweichow, "kmt");
    const auto warlord = nationName(s, *s.territories.at(zoneNumber(s, kwangtung)).possessor);
    check(isWarlord(warlord), "Kwangtung does not start as a warlord's");
    add(s, 1, "infantry", kwangtung, warlord);
    war(s, "ccp", "kmt");
    s.captureTurnStart();
    auto e = agents(s);
    choose(e, "attack_zone", at(kwangtung, "kmt"));
    check(offered(e, "attack_send").size() == 2 && numberOf(e.legalActions().front(), "available") == 1,
          "More units were promised than can go before the CCP decides");
    send(e, "cavalry", 0);
    send(e, "infantry", 1);
    check(e.state().decisionPlayer() == "comintern" && zoneOrderOpen(e.state()), "The CCP's decision did not interrupt the order");
    const auto saved = e.serialize();
    auto restored = Engine::restore(s.definition, trainingCampaignRules(), saved);
    check(restored.exactReplayIdentity() == e.exactReplayIdentity(), "An interrupted order was lost when saved");
    choose(e, "politics_choose_capital");
    // The rest is asked about again, also what was held back before the interruption.
    check(zoneOrderOpen(e.state()) && e.state().decisionPlayer() == "allies", "The rest of the order was lost");
    send(e, "cavalry", 1);
    send(e, "infantry", 2);
    check(!zoneOrderOpen(e.state()) && e.state().battles.size() == 1 && e.state().battles.begin()->second.attackers.size() == 4,
          "The rest of the order did not join the attack");
}

void openOrdersAreSavedReplayedAndChecked() {
    auto s = fixture();
    possess(s, "japan", {beiping});
    possess(s, "kmt", {hopeh});
    add(s, 3, "infantry", beiping);
    add(s, 2, "cavalry", beiping);
    add(s, 1, "infantry", hopeh, "kmt");
    s.captureTurnStart();
    auto e = agents(s);
    const auto start = e.serialize();
    choose(e, "attack_zone", at(hopeh));
    const auto key = e.planningKey();
    send(e, "cavalry", 1);
    check(e.planningKey() != key && canonicalJson(e.state().observation().require("action_interface")) == canonicalJson(e.state().actionInterface),
          "An open order is not part of the state");
    check(Engine::restore(s.definition, trainingCampaignRules(), e.serialize()).exactReplayIdentity() == e.exactReplayIdentity() &&
              Engine::replay(s.definition, trainingCampaignRules(), start, e.state().history).exactReplayIdentity() == e.exactReplayIdentity(),
          "An open order was lost when saved or replayed");
    const auto menu = e.legalActions();
    rejects([&] { e.step(zoneOrderNumbers(agents(s).state(), *campaignRules()).at(0)); }, "Units were sent without an order");
    auto forged = menu.back();
    auto p = forged.parameters.asObject();
    p["count"] = V(9.0);
    forged.parameters = V(std::move(p));
    rejects([&] { e.step(forged); }, "More units were sent than there are");
    const auto valid = e.state().actionInterface.asObject();
    const auto broken = [&](const char* field, V value) {
        auto state = e.state().clone();
        auto data = valid;
        data[field] = std::move(value);
        state.actionInterface = V(std::move(data));
        return state;
    };
    const auto order = valid.at("order").asObject();
    const auto without = [&](const char* field) {
        auto copy = order;
        copy.erase(field);
        return V(std::move(copy));
    };
    const auto with = [&](const char* field, V value) {
        auto copy = order;
        copy[field] = std::move(value);
        return V(std::move(copy));
    };
    e.state().validate();
    for (const auto& value : {V(true), without("sent"), with("nation", V("atlantis")), with("zone", V(p14)), with("sent", V(-1.0)), with("note", V("x"))})
        rejects([&] { broken("order", value).validate(); }, "A malformed order passed validation: " + canonicalJson(value));
    for (const auto& value : {V(A{}), V(O{{"atlantis", V(O{{hopeh, V(O{{"infantry", V(1.0)}})}})}}), V(O{{"japan", V(O{{p14, V(O{{"infantry", V(1.0)}})}})}}),
                              V(O{{"japan", V(O{{hopeh, V(O{{"infantry", V(0.0)}})}})}})})
        rejects([&] { broken("held_back", value).validate(); }, "Malformed units held back passed validation: " + canonicalJson(value));
    auto later = e.state().clone();
    later.clock.phase = Phase::Combat;
    rejects([&] { later.validate(); }, "An order to a zone outlived Combat Movement");
}

// The lists for one zone and nation are the whole menu's orders for them.
void ordersForAZoneAreThoseOfTheWholeMenu() {
    auto s = scenario().clone();
    ensureDadao(s);
    s.clock.nationIndex = 2;
    s.clock.playerTurnSerial = 2;
    s.clock.phase = Phase::CombatMovement;
    s.completedTurns[nationNumber(s, "ccp")] = s.completedTurns[nationNumber(s, "mongolia")] = 1;
    war(s, "japan", "kmt");
    war(s, "dadao", "kmt");
    add(s, 2, "infantry", rehe, "dadao");
    s.captureTurnStart();
    auto e = people(s);
    for (int order = 0; order < 2; ++order) {
        std::map<std::pair<NationId, ZoneId>, std::set<Id>> whole;
        for (const auto& a : e.legalActions())
            if (single.contains(a.kind))
                whole[{e.state().units.at(a.parameters.require("unit").asString()).owner,
                       zoneNumber(e.state(), a.parameters.require("path").asArray().back().asString())}].insert(a.id);
        check(whole.size() > 5, "The case has too few zones to attack");
        for (const auto& nation : {Id("japan"), Id("dadao")})
            for (const auto& [zone, territory] : e.state().territories) {
                std::set<Id> listed;
                for (const auto& orders : {landAttackOrders(e.state(), nationNumber(s, nation), zone), airAttackOrders(e.state(), nationNumber(s, nation), zone)})
                    for (const auto& a : orders) check(listed.insert(a.id).second, "An order was listed twice");
                const auto found = whole.find({nationNumber(s, nation), zone});
                check(listed == (found == whole.end() ? std::set<Id> {} : found->second),
                      "The orders of " + nation + " for " + zoneName(s, zone) + " are not those of the whole menu");
            }
        choose(e, order ? "movement_route" : "air_ground_attack");  // And again with an attack under way.
    }
}
}  // namespace

int main() {
    try {
        for (const auto& [name, test] : std::vector<std::pair<Id, std::function<void()>>>{
                {"every attack in one way", everyAttackIsReachedInOneWay},
                {"group by group", anOrderAsksGroupByGroup},
                {"units held back", whatWasHeldBackIsNotAskedAgain},
                {"interruption by another player", aDecisionOfOthersInterruptsAnOrder},
                {"saves, replays and validation", openOrdersAreSavedReplayedAndChecked},
                {"orders for one zone", ordersForAZoneAreThoseOfTheWholeMenu}}) {
            test();
            std::cout << "PASS " << name << '\n';
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
