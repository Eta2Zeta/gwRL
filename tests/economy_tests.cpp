#include "game/catalog.hpp"
#include "game/economy.hpp"
#include "game/movement.hpp"
#include "game/politics.hpp"

#include <algorithm>
#include <functional>
#include <iostream>
#include <stdexcept>

namespace {
using namespace game::campaign;
using V = game::json::Value;
const auto root = std::filesystem::path(GWRL_SOURCE_DIR);
const Id tokyo = "land_jap_tokyo", shensi = "land_china_shensi", nanking = "land_china_nanking",
         beiping = "land_china_beiping";
void check(bool yes, const std::string &why) {
    if (!yes)
        throw std::runtime_error(why);
}
void rejects(const std::function<void()> &f, const std::string &why) {
    try {
        f();
    } catch (const std::exception &) {
        return;
    }
    throw std::runtime_error(why);
}
const State &baseline() {
    static const auto s = loadScenario(root / "game_content/scenarios/japan_china_1936");
    return s;
}
void turn(State &s, const Id &nation, Phase phase = Phase::Production, int round = 0) {
    s.clock.roundIndex = s.clock.completedRounds = round;
    const auto &order = s.definition->turnOrder;
    s.clock.nationIndex = static_cast<int>(std::find(order.begin(), order.end(), nation) - order.begin());
    s.clock.playerTurnSerial = static_cast<std::uint64_t>(round * order.size() + s.clock.nationIndex);
    s.clock.phase = phase;
    s.clock.incomeCollected = false;
    for (std::size_t i = 0; i < order.size(); ++i)
        s.completedTurns[nationNumber(s, order[i])] = round + (i < static_cast<std::size_t>(s.clock.nationIndex));
    s.nations.at(nationNumber(s, nation)).turnFlags.clear();
    s.captureTurnStart();
    MovementRules{}.beginTurn(s);
    beginEconomyTurn(s);
}
State fixture(const Id &nation = "japan") {
    auto s = baseline().clone();
    turn(s, nation);
    return s;
}
Action pick(
    const State &s, const Id &kind,
    const std::function<bool(const Action &)> &predicate = [](const auto &) { return true; }) {
    auto options = economyActions(s);
    auto leases = lendLeaseActions(s);
    options.insert(options.end(), leases.begin(), leases.end());
    for (const auto &a : options)
        if (a.kind == kind && predicate(a))
            return a;
    throw std::runtime_error("Missing action " + kind);
}
bool offers(
    const State &s, const Id &kind,
    const std::function<bool(const Action &)> &predicate = [](const auto &) { return true; }) {
    try {
        (void)pick(s, kind, predicate);
        return true;
    } catch (...) {
        return false;
    }
}
void finishResearch(State &s) {
    if (offers(s, "economy_finish_research"))
        applyEconomyAction(s, pick(s, "economy_finish_research"));
}
void buy(State &s, const Id &row, const Id &price = "printed") {
    applyEconomyAction(s, pick(s, "economy_purchase", [&](const auto &a) {
                           return a.parameters.require("row").asString() == row &&
                                  a.parameters.require("price").asString() == price;
                       }));
}
void addUnit(State &s, const Id &id, const Id &type, const Id &nation, const Id &zone, int damage = 0) {
    UnitState u;
    u.id = id;
    u.type = unitTypeNumber(s, type);
    u.owner = nationNumber(s, nation);
    u.zone = u.turnOrigin = zoneNumber(s, zone);
    u.damage = damage;
    u.movementAllowance = u.movementRemaining =
        s.definition->catalog->stats(unitTypeNumber(s, type), damage, catalogContext(s, nationNumber(s, nation), zoneNumber(s, zone))).movement;
    s.units.emplace(id, std::move(u));
}
int paid(const State &s) {
    int n = 0;
    for (const auto &[id, p] : s.construction)
        n += p.paidIpp;
    return n;
}
void income() {
    auto s = fixture();
    check(evaluateIncome(s, nationNumber(s, "japan")).total == 15, "Japan local initial income");
    check(evaluateIncome(s, nationNumber(s, "kmt")).total == 6, "KMT initial income");
    check(evaluateIncome(s, nationNumber(s, "ccp")).total == 2, "CCP initial income");
    check(!evaluateIncome(s, nationNumber(s, "mongolia")).collectable, "Mongolia has no ordinary income");
    s.territories.at(zoneNumber(s, beiping)).possessor = nationNumber(s, "japan");
    check(evaluateIncome(s, nationNumber(s, "japan")).total == 18, "Japan gets China bonus without Major war");
    s.territories.at(zoneNumber(s, beiping)).flags[mark::city_damage] = 20;
    s.territories.at(zoneNumber(s, beiping)).flags[mark::city_ipp_lost] = 1;
    check(evaluateIncome(s, nationNumber(s, "japan")).total == 17, "City bombing changes territorial income");
    s.territories.at(zoneNumber(s, beiping)).flags[mark::city_damage] = 0;
    check(evaluateIncome(s, nationNumber(s, "japan")).total == 17, "City repair does not restore permanent IPP");
    s.territories.at(zoneNumber(s, tokyo)).possessor = nationNumber(s, "ccp");
    check(evaluateIncome(s, nationNumber(s, "japan")).total == 0 && !evaluateIncome(s, nationNumber(s, "japan")).collectable,
          "Capital loss prevents collection");
    refreshIncome(s);
    check(s.nations.at(nationNumber(s, "japan")).incomeKnown, "Income state known");
}
void stagedQueues() {
    auto s = fixture();
    finishResearch(s);
    check(paid(s) == 10, "Opening paid amount retained");
    for (const auto &id : {"japan_queue_heavy_cruiser", "japan_queue_fleet_carrier"})
        applyEconomyAction(s, pick(s, "economy_advance", [&](const auto &a) {
                               return a.parameters.require("project").asString() == id;
                           }));
    check(*s.nations.at(nationNumber(s, "japan")).treasury == 5 && paid(s) == 20, "Advance charges only actual next stages");
    check(!offers(s, "economy_advance"), "Cannot pay twice in one Player Turn");
    check(s.construction.at("japan_queue_heavy_cruiser").remainingPayments.empty() &&
              s.construction.at("japan_queue_fleet_carrier").remainingPayments == std::vector<int>{5},
          "Opening stage progression");
    s.clock.phase = Phase::PlaceUnits;
    const auto before = s.units.size();
    applyEconomyAction(s, pick(s, "economy_place", [](const auto &a) {
                           return a.parameters.require("project").asString() == "japan_queue_heavy_cruiser";
                       }));
    check(s.units.size() == before + 1 && !s.construction.contains("japan_queue_heavy_cruiser") &&
              paid(s) == 10,
          "Completed asset replaces construction once");
    EconomyRules{}.finishTurn(s);
    check(*s.nations.at(nationNumber(s, "japan")).treasury == 20, "First-turn accounting");
    EconomyRules{}.finishTurn(s);
    check(*s.nations.at(nationNumber(s, "japan")).treasury == 20, "Income cannot collect twice");
    s.validate();
    turn(s, "japan", Phase::Production, 1);
    finishResearch(s);
    applyEconomyAction(s, pick(s, "economy_advance", [](const auto &a) {
                           return a.parameters.require("project").asString() == "japan_queue_fleet_carrier";
                       }));
    s.clock.phase = Phase::PlaceUnits;
    applyEconomyAction(s, pick(s, "economy_place", [](const auto &a) {
                           return a.parameters.require("project").asString() == "japan_queue_fleet_carrier";
                       }));
    check(paid(s) == 0 && *s.nations.at(nationNumber(s, "japan")).treasury == 15,
          "Second-turn carrier completion preserves every IPP");
    s.validate();
}
void productionRepair() {
    auto s = fixture();
    s.construction.clear();
    s.nations.at(nationNumber(s, "japan")).treasury = 100;
    for (auto it = s.facilities.begin(); it != s.facilities.end();)
        if (knownFacilityTypes(s).factory(it->second.type) && it->first != "setup_japan_tokyo_major_factory")
            it = s.facilities.erase(it);
        else
            ++it;
    s.facilities.at("setup_japan_tokyo_major_factory").damage = 3;
    turn(s, "japan");
    finishResearch(s);
    check(facilityCapacity(s, nationNumber(s, "japan"), "setup_japan_tokyo_major_factory") == 2,
          "Damaged Major Factory capacity");
    applyEconomyAction(s, pick(s, "economy_repair", [](const auto &a) {
                           return a.parameters.require("target").asString() ==
                                      "setup_japan_tokyo_major_factory" &&
                                  a.parameters.require("damage").asInt() == 3;
                       }));
    buy(s, "japan_major_infantry");
    buy(s, "japan_major_infantry");
    check(!offers(
              s, "economy_purchase",
              [](const auto &a) { return a.parameters.require("row").asString() == "japan_major_infantry"; }),
          "Cannot exceed beginning capacity");
    s.clock.phase = Phase::PlaceUnits;
    while (offers(s, "economy_place"))
        applyEconomyAction(s, pick(s, "economy_place"));
    check(s.facilities.at("setup_japan_tokyo_major_factory").damage == 3,
          "Repair remains pending until placement end");
    finishEconomyPlacement(s);
    check(s.facilities.at("setup_japan_tokyo_major_factory").damage == 0 &&
              *s.nations.at(nationNumber(s, "japan")).treasury == 91,
          "Repairs and infantry conserve 9 IPP");
    check(facilityCapacity(s, nationNumber(s, "japan"), "setup_japan_tokyo_major_factory") == 0,
          "Repair cannot increase same-turn production");
    turn(s, "japan", Phase::Production, 1);
    check(facilityCapacity(s, nationNumber(s, "japan"), "setup_japan_tokyo_major_factory") == 5,
          "Next-turn repaired capacity");
    s.validate();
}
void decentralizedAndMilitia() {
    auto s = fixture("ccp");
    s.nations.at(nationNumber(s, "ccp")).treasury = 30;
    buy(s, "ccp_minor_infantry");
    buy(s, "ccp_minor_cavalry");
    s.clock.phase = Phase::PlaceUnits;
    check(offers(s, "economy_place",
                 [](const auto &a) { return a.parameters.require("zone").asString() == shensi; }),
          "CCP decentralized placement without factory/supply");
    while (offers(s, "economy_place"))
        applyEconomyAction(s, pick(s, "economy_place"));
    turn(s, "ccp");
    s.territories.at(zoneNumber(s, nanking)).possessor = nationNumber(s, "ccp");
    s.territories.at(zoneNumber(s, nanking)).flags[mark::last_possession_change_turn] =
        static_cast<int>(s.clock.playerTurnSerial);
    buy(s, "ccp_minor_infantry");
    s.clock.phase = Phase::PlaceUnits;
    check(!offers(s, "economy_place",
                  [](const auto &a) { return a.parameters.require("zone").asString() == nanking; }),
          "Captured this turn cannot receive decentralized production");
    auto j = fixture();
    j.construction.clear();
    j.nations.at(nationNumber(j, "japan")).treasury = 100;
    finishResearch(j);
    int purchases = 0;
    while (offers(j, "economy_purchase", [](const auto &a) {
        return a.parameters.require("row").asString() == "japan_major_militia";
    })) {
        buy(j, "japan_major_militia");
        check(++purchases < 100, "Militia purchasing must have finite per-zone capacity");
    }
    check(purchases > 0, "Militia placement capacity available");
}
void research() {
    auto s = fixture();
    s.nations.at(nationNumber(s, "japan")).technologyStages[technologyNumber(s, "radar")] = 2;
    turn(s, "japan", Phase::Production, 5);
    check(!offers(s, "economy_research",
                  [](const auto &a) { return a.parameters.require("technology").asString() == "radar"; }),
          "January1939 stageIII locked");
    turn(s, "japan", Phase::Production, 6);
    applyEconomyAction(s, pick(s, "economy_research", [](const auto &a) {
                           return a.parameters.require("technology").asString() == "radar";
                       }));
    const auto r = *s.chance;
    s.chance.reset();
    applyEconomyChance(s, r, ChanceOutcome{{{1}}});
    check(s.nations.at(nationNumber(s, "japan")).technologyStages.at(technologyNumber(s, "radar")) == 3, "Research advances exact stage");
    check(!offers(s, "economy_research",
                  [](const auto &a) { return a.parameters.require("technology").asString() == "radar"; }),
          "Research technology once per calendar turn");
    auto t = fixture();
    t.nations.at(nationNumber(t, "japan")).technologyStages[technologyNumber(t, "airborne_doctrine")] = 3;
    addUnit(t, "airborne", "airborne_infantry", "japan", tokyo);
    applyEconomyAction(t, pick(t, "economy_research", [](const auto &a) {
                           return a.parameters.require("technology").asString() == "airborne_doctrine";
                       }));
    const auto req = *t.chance;
    t.chance.reset();
    applyEconomyChance(t, req, ChanceOutcome{{{1}}});
    check(t.units.at("airborne").type == knownUnitTypes(s).elite_airborne_infantry, "Technology conversion immediate");
    t.validate();
    auto f = fixture();
    f.nations.at(nationNumber(f, "japan")).technologyStages[technologyNumber(f, "improved_factories")] = 4;
    check(facilityCapacity(f, nationNumber(f, "japan"), "setup_japan_tokyo_major_factory") == 8,
          "Technology capacity benefit immediate");
}
void constructionAndCapture() {
    auto s = fixture();
    s.construction.clear();
    s.nations.at(nationNumber(s, "japan")).treasury = 100;
    finishResearch(s);
    applyEconomyAction(s, pick(s, "economy_purchase", [](const auto &a) {
                           return a.parameters.require("row").asString() == "japan_major_major_factory" &&
                                  a.parameters.require("zone").asString() == tokyo;
                       }));
    const auto id = s.construction.begin()->first;
    turn(s, "japan", Phase::Production, 1);
    finishResearch(s);
    applyEconomyAction(s, pick(s, "economy_advance"));
    check(s.construction.at(id).paidIpp == 12, "Facility two paid stages");
    auto five = s.clone();
    damageConstruction(five, id, 5);
    check(five.construction.at(id).remainingPayments == std::vector<int>({6, 6}) &&
              five.construction.at(id).flags.at(mark::damage) == 2 && five.construction.at(id).paidIpp == 12,
          "Printed five-damage setback example preserves cumulative paid");
    damageConstruction(s, id, 6);
    check(!s.construction.contains(id), "Printed six-damage construction destruction example");
    auto c = fixture();
    c.facilities.at("setup_japan_tokyo_major_factory").damage = 12;
    changePossession(c, zoneNumber(c, tokyo), nationNumber(c, "ccp"), PossessionCause::Capture, nationNumber(c, "ccp"));
    check(c.facilities.at("setup_japan_tokyo_major_factory").type == facilityTypeNumber(s, "minor_factory") &&
              c.facilities.at("setup_japan_tokyo_major_factory").damage == 12,
          "Captured Major Factory downgrades retaining original damage cap");
    c.validate();
    changePossession(c, zoneNumber(c, tokyo), nationNumber(c, "japan"), PossessionCause::Liberation, nationNumber(c, "japan"));
    check(c.facilities.at("setup_japan_tokyo_major_factory").type == facilityTypeNumber(s, "major_factory"),
          "Original owner recovers factory tier");
    c.validate();
}
void cityAndRailRepair() {
    auto s = fixture();
    s.nations.at(nationNumber(s, "japan")).treasury = 100;
    s.territories.at(zoneNumber(s, tokyo)).flags[mark::city_damage] = 25;
    s.territories.at(zoneNumber(s, tokyo)).flags[mark::city_ipp_lost] = 1;
    finishResearch(s);
    applyEconomyAction(s, pick(s, "economy_repair", [](const auto &a) {
                           return a.parameters.require("target").asString() == tokyo &&
                                  a.parameters.require("damage").asInt() == 25;
                       }));
    s.validate();
    s.clock.phase = Phase::PlaceUnits;
    finishEconomyPlacement(s);
    check(s.territories.at(zoneNumber(s, tokyo)).flags.at(mark::city_damage) == 0 && effectiveTerritorialIpp(s, zoneNumber(s, tokyo)) == 1 &&
              *s.nations.at(nationNumber(s, "japan")).treasury == 75,
          "City repairs cost actual damage without restoring IPP");
    turn(s, "japan", Phase::Production, 1);
    s.territories.at(zoneNumber(s, tokyo)).flags[mark::city_destroyed] = 1;
    s.territories.at(zoneNumber(s, tokyo)).flags[mark::city_damage] = 60;
    finishResearch(s);
    check(!offers(s, "economy_repair",
                  [](const auto &a) { return a.parameters.require("target").asString() == tokyo; }),
          "Destroyed city cannot repair");
    const auto rail = std::find_if(s.rails.begin(), s.rails.end(), [&](const auto &item) {
        return isNation(s, s.territories.at(item.second.endpointA).possessor, "japan");
    });
    check(rail != s.rails.end(), "Owned rail fixture");
    const auto id = rail->first;
    const auto own = rail->second.endpointA, other = rail->second.endpointB;
    rail->second.damageByEndpoint[own] = 1;
    rail->second.damageByEndpoint[other] = 1;
    applyEconomyAction(s, pick(s, "economy_repair", [&](const auto &a) {
                           return a.parameters.require("target").asString() == id &&
                                  a.parameters.require("endpoint").asString() == zoneName(s, own);
                       }));
    s.validate();
    s.clock.phase = Phase::PlaceUnits;
    finishEconomyPlacement(s);
    check(s.rails.at(id).damageByEndpoint.at(own) == 0 && s.rails.at(id).damageByEndpoint.at(other) == 1,
          "Rail repair preserves opposite side damage");
    s.validate();
}
void ladaoLease() {
    auto s = fixture();
    s.construction.clear();
    ensureDadao(s);
    s.territories.at(zoneNumber(s, beiping)).possessor = nationNumber(s, "dadao");
    turn(s, "japan");
    s.nations.at(nationNumber(s, "japan")).treasury = 100;
    finishResearch(s);
    check(s.definition->factions.at("dadao").homeCountry.empty(), "Dadao general homeland unchanged");
    check(lendLeasePermitted(s, nationNumber(s, "japan"), nationNumber(s, "dadao")), "Named Japan-to-Dadao permission");
    buy(s, "japan_major_infantry");
    const auto id = s.construction.begin()->first;
    applyEconomyAction(s, pick(s, "economy_lease_declare", [&](const auto &a) {
                           return a.parameters.require("project").asString() == id &&
                                  a.parameters.require("recipient").asString() == "dadao";
                       }));
    check(!offers(s, "economy_lease_upgrade",
                  [](const auto &a) { return a.parameters.require("recipient").asString() == "dadao"; }),
          "Only one declaration per recipient per PlayerTurn");
    s.clock.phase = Phase::PlaceUnits;
    const auto count = s.units.size();
    applyEconomyAction(s, pick(s, "economy_lease_deliver", [](const auto &a) {
                           return a.parameters.require("zone").asString() == beiping;
                       }));
    check(s.units.size() == count + 1 && !s.construction.contains(id),
          "RCL010 delivers in Dadao possessed Chinese HomeCountry");
    check(std::any_of(s.units.begin(), s.units.end(),
                      [&](const auto &x) {
                          return x.second.owner == nationNumber(s, "dadao") && x.second.zone == zoneNumber(s, beiping) &&
                                 x.second.type == knownUnitTypes(s).infantry;
                      }),
          "Delivered unit has recipient identity");
    s.validate();
}
void sharedShipyardRepair() {
    auto s = fixture();
    s.construction.clear();
    s.nations.at(nationNumber(s, "japan")).treasury = 100;
    for (auto it = s.facilities.begin(); it != s.facilities.end();)
        if (knownFacilityTypes(s).shipyard(it->second.type) && it->first != "facility_tokyo_major_shipyard")
            it = s.facilities.erase(it);
        else
            ++it;
    const auto seas = navalFacilitySeaZones(s, "facility_tokyo_major_shipyard");
    check(!seas.empty(), "Shipyard coast");
    addUnit(s, "repair_carrier", "fleet_carrier", "japan", zoneName(s, seas.front()), 1);
    turn(s, "japan");
    finishResearch(s);
    applyEconomyAction(s, pick(s, "economy_repair", [](const auto &a) {
                           return a.parameters.require("target").asString() == "repair_carrier";
                       }));
    check(*s.nations.at(nationNumber(s, "japan")).treasury == 100 &&
              facilityCapacity(s, nationNumber(s, "japan"), "facility_tokyo_major_shipyard") == 4,
          "Capital repair costs zero IPP and shares shipyard slots");
    for (int i = 0; i < 4; ++i)
        buy(s, "japan_major_destroyer");
    check(!offers(s, "economy_purchase",
                  [](const auto &a) {
                      return a.parameters.require("row").asString() == "japan_major_destroyer";
                  }),
          "Shared repair reservation limits ship production");
    s.clock.phase = Phase::PlaceUnits;
    while (offers(s, "economy_place"))
        applyEconomyAction(s, pick(s, "economy_place"));
    finishEconomyPlacement(s);
    check(s.units.at("repair_carrier").damage == 0 && *s.nations.at(nationNumber(s, "japan")).treasury == 72,
          "Four ships cost28; one carrier repairfree");
    s.validate();
}
void upgradesDiscountsAndCaps() {
    auto s = fixture();
    s.construction.clear();
    s.nations.at(nationNumber(s, "japan")).treasury = 100;
    s.nations.at(nationNumber(s, "japan")).technologyStages[technologyNumber(s, "improved_construction")] = 4;
    finishResearch(s);
    const auto target = "setup_japan_kyushu_medium_factory";
    applyEconomyAction(
        s, pick(s, "economy_purchase", [&](const auto &a) {
            return a.parameters.require("row").asString() == "japan_major_medium_factory_to_major_factory" &&
                   a.parameters.require("price").asString() == "improved_construction_discount";
        }));
    check(*s.nations.at(nationNumber(s, "japan")).treasury == 95, "Improved Construction discounts facility upgrade");
    s.clock.phase = Phase::PlaceUnits;
    applyEconomyAction(s, pick(s, "economy_place", [&](const auto &a) {
                           return a.parameters.require("target").asString() == target;
                       }));
    check(s.facilities.at(target).type == facilityTypeNumber(s, "major_factory") && facilityCapacity(s, nationNumber(s, "japan"), target) == 3,
          "Upgraded factory retains starting tier capacity this turn");
    turn(s, "japan", Phase::Production, 1);
    check(facilityCapacity(s, nationNumber(s, "japan"), target) == 5, "Upgraded capacity next turn");
    finishResearch(s);
    buy(s, "japan_major_battleship", "improved_construction_combine");
    check(s.construction.begin()->second.paidIpp == 12 &&
              s.construction.begin()->second.remainingPayments == std::vector<int>{6},
          "Combine original first two stages without simultaneous discount");
    buy(s, "japan_major_marine");
    buy(s, "japan_major_marine");
    check(
        !offers(s, "economy_purchase",
                [](const auto &a) { return a.parameters.require("row").asString() == "japan_major_marine"; }),
        "National specialty cap executes");
    check(!offers(s, "economy_purchase",
                  [](const auto &a) {
                      return a.parameters.require("row").asString() == "japan_major_medium_armor";
                  }),
          "1940 unit gate executes");
}
void foreignRailConsent() {
    auto s = fixture();
    s.construction.clear();
    s.nations.at(nationNumber(s, "japan")).treasury = 100;
    ensureDadao(s);
    const Id from = "land_manchuria_rehe", to = "land_china_suiyuan";
    s.territories.at(zoneNumber(s, to)).possessor = nationNumber(s, "dadao");
    turn(s, "japan");
    finishResearch(s);
    auto request = pick(s, "economy_request_rail", [&](const auto &a) {
        return a.parameters.require("zone").asString() == from &&
               a.parameters.require("border").asString() == to;
    });
    const auto cash = *s.nations.at(nationNumber(s, "japan")).treasury;
    applyEconomyAction(s, request);
    check(!s.decisions.empty() && s.decisions.back().nation == "dadao" &&
              *s.nations.at(nationNumber(s, "japan")).treasury == cash,
          "Foreign owner consent before spending");
    applyEconomyAction(s, pick(s, "economy_decline_rail"));
    check(s.construction.empty(), "Declined railroad leaves no construction");
    applyEconomyAction(s, request);
    applyEconomyAction(s, pick(s, "economy_approve_rail"));
    check(s.construction.size() == 1 && *s.nations.at(nationNumber(s, "japan")).treasury < cash,
          "Approved railroad purchases at actual terrain cost");
    s.clock.phase = Phase::PlaceUnits;
    const auto count = s.rails.size();
    applyEconomyAction(s, pick(s, "economy_place"));
    check(s.rails.size() == count + 1, "Dynamic railroad created once");
    s.validate();
}
// RCL-019: a border has at most one railroad, so none is offered where one
// stands, damaged or not, or is being built; a railroad is named by its border.
bool railroadOffered(const State &s, const Id &a, const Id &b) {
    return offers(s, "economy_purchase", [&](const Action &x) {
        const auto *zone = x.parameters.find("zone");
        const auto *border = x.parameters.find("border");
        return zone && border &&
               s.definition->catalog->row(x.parameters.require("row").asString()).type == facilityTypeNumber(s, "railroad") &&
               ((zone->asString() == a && border->asString() == b) ||
                (zone->asString() == b && border->asString() == a));
    });
}
void noRailAcrossWater() {
    auto s = fixture();
    s.construction.clear();
    s.nations.at(nationNumber(s, "japan")).treasury = 100;
    finishResearch(s);
    const Id honshu = "land_jap_honshu", hokkaido = "land_jap_hokkaido";
    check(!railroadOffered(s, honshu, hokkaido), "No railroad across the Honshu-Hokkaido narrow crossing");

    auto purchase = pick(s, "economy_purchase", [&](const Action &a) {
        return s.definition->catalog->row(a.parameters.require("row").asString()).type == facilityTypeNumber(s, "railroad");
    });
    auto params = purchase.parameters.asObject();
    params["zone"] = honshu;
    params["border"] = hokkaido;
    purchase.parameters = V(std::move(params));
    purchase.id = purchase.kind + ":" + contentDigest(canonicalJson(purchase.parameters));
    rejects([&] { applyEconomyAction(s, purchase); }, "Reject a railroad order spanning the sea");

    // A different possessor cannot make a sea crossing a land border by consenting.
    ensureDadao(s);
    s.territories.at(zoneNumber(s, hokkaido)).possessor = nationNumber(s, "dadao");
    turn(s, "japan");
    finishResearch(s);
    check(!offers(s, "economy_request_rail", [&](const Action &a) {
              return a.parameters.require("zone").asString() == honshu &&
                     a.parameters.require("border").asString() == hokkaido;
          }), "A narrow crossing cannot request railroad permission");
}

void oneRailroadPerBorder() {
    auto s = fixture();
    s.construction.clear();
    s.nations.at(nationNumber(s, "japan")).treasury = 100;
    finishResearch(s);
    // Japan holds both sides of this railroad; without it, Japan could build one there.
    const auto rail = std::find_if(s.rails.begin(), s.rails.end(), [&](const auto &item) {
        auto without = s.clone();
        without.rails.erase(item.first);
        return isNation(s, s.territories.at(item.second.endpointA).possessor, "japan") &&
               isNation(s, s.territories.at(item.second.endpointB).possessor, "japan") &&
               railroadOffered(without, zoneName(s, item.second.endpointA), zoneName(s, item.second.endpointB));
    });
    check(rail != s.rails.end(), "A Japanese border railroad that could otherwise be built");
    const auto id = rail->first;
    const auto a = zoneName(s, rail->second.endpointA), b = zoneName(s, rail->second.endpointB);
    check(id == railroadId(b, a) && a < b, "Setup railroads are named by their border");
    check(!railroadOffered(s, a, b), "No second railroad beside an undamaged one");
    s.rails.at(id).damageByEndpoint[zoneNumber(s, a)] = 1;
    check(!railroadOffered(s, a, b), "No second railroad beside a damaged one: repair it instead");
    check(offers(s, "economy_repair", [&](const Action &x) {
              return x.parameters.require("target").asString() == id &&
                     x.parameters.require("endpoint").asString() == a;
          }),
          "The damaged side can be repaired");

    // A railroad bought on an empty border: no second one while it is built or after.
    const auto first = pick(s, "economy_purchase", [&](const Action &x) {
        return s.definition->catalog->row(x.parameters.require("row").asString()).type == facilityTypeNumber(s, "railroad");
    });
    const auto zone = first.parameters.require("zone").asString();
    const auto border = first.parameters.require("border").asString();
    applyEconomyAction(s, first);
    check(!railroadOffered(s, zone, border), "No second railroad on a border under construction");
    s.clock.phase = Phase::PlaceUnits;
    applyEconomyAction(s, pick(s, "economy_place"));
    const auto built = railroadId(zone, border);
    check(s.rails.contains(built) && zoneName(s, s.rails.at(built).endpointA) == std::min(zone, border) &&
              zoneName(s, s.rails.at(built).endpointB) == std::max(zone, border),
          "A railroad built in play is named by its border");
    s.validate();
    turn(s, "japan", Phase::Production, 1);
    finishResearch(s);
    check(!railroadOffered(s, zone, border), "No second railroad beside one built in play");

    // State checks refuse a second railroad on a border, or one named otherwise.
    auto renamed = s.clone();
    auto copy = renamed.rails.at(built);
    renamed.rails.erase(built);
    copy.id = "economy_rail_1";
    renamed.rails.emplace(copy.id, copy);
    rejects([&] { renamed.validate(); }, "A railroad must be named by its border");
    auto doubled = s.clone();
    copy = doubled.rails.at(built);
    copy.id = "rail_second";
    doubled.rails.emplace(copy.id, copy);
    rejects([&] { doubled.validate(); }, "A border holds one railroad");
}
void leaseCredits() {
    auto s = fixture();
    s.construction.clear();
    s.nations.at(nationNumber(s, "japan")).treasury = 100;
    ensureDadao(s);
    s.territories.at(zoneNumber(s, beiping)).possessor = nationNumber(s, "dadao");
    addUnit(s, "dadao_militia", "militia", "dadao", beiping);
    turn(s, "japan");
    finishResearch(s);
    applyEconomyAction(s, pick(s, "economy_lease_upgrade", [](const auto &a) {
                           return a.parameters.require("recipient").asString() == "dadao";
                       }));
    s.clock.phase = Phase::PlaceUnits;
    applyEconomyAction(s, pick(s, "economy_lease_deliver", [](const auto &a) {
                           return a.parameters.require("zone").asString() == beiping;
                       }));
    check(!offers(s, "economy_lease_place"), "Recipient upgrade waits until next recipient placement phase");
    turn(s, "japan", Phase::PlaceUnits, 1);
    check(offers(s, "economy_lease_place"),
          "Dadao upgrade available in next Japan-controlled placement slot");
    applyEconomyAction(s, pick(s, "economy_lease_place"));
    check(s.units.at("dadao_militia").type == knownUnitTypes(s).infantry && *s.nations.at(nationNumber(s, "japan")).treasury == 98,
          "Delivered militia credit upgrades recipient for2paidIPP");
    s.validate();
    auto r = fixture();
    r.construction.clear();
    r.nations.at(nationNumber(r, "japan")).treasury = 100;
    ensureDadao(r);
    r.territories.at(zoneNumber(r, beiping)).possessor = nationNumber(r, "dadao");
    FacilityState f;
    f.id = "dadao_damaged_base";
    f.type = facilityTypeNumber(r, "airbase");
    f.zone = zoneNumber(r, beiping);
    f.damage = 2;
    r.facilities.emplace(f.id, f);
    turn(r, "japan");
    finishResearch(r);
    applyEconomyAction(r, pick(r, "economy_lease_repair", [](const auto &a) {
                           return a.parameters.require("target").asString() == "dadao_damaged_base";
                       }));
    r.clock.phase = Phase::PlaceUnits;
    applyEconomyAction(r, pick(r, "economy_lease_deliver", [](const auto &a) {
                           return a.parameters.require("zone").asString() == beiping;
                       }));
    finishEconomyPlacement(r);
    check(r.facilities.at(f.id).damage == 2, "Lend-leased repairs wait recipient next turn");
    turn(r, "japan", Phase::PlaceUnits, 1);
    finishEconomyPlacement(r);
    check(r.facilities.at(f.id).damage == 0 && *r.nations.at(nationNumber(r, "japan")).treasury == 98,
          "Funded recipient facility repair conserves2IPP");
    r.validate();
}
void accountingReplay() {
    auto state = fixture();
    finishResearch(state);
    auto rules = std::make_shared<EconomyRules>();
    Engine engine(state, rules, 9);
    const auto checkpoint = engine.serialize();
    const auto count = engine.state().history.size();
    auto purchase = pick(engine.state(), "economy_purchase", [](const auto &a) {
        return a.parameters.require("row").asString() == "japan_major_infantry";
    });
    engine.step(purchase);
    const auto copy = Engine::restore(state.definition, rules, engine.serialize());
    check(copy.exactReplayIdentity() == engine.exactReplayIdentity(),
          "Economy checkpoint includes paid queues/cash");
    std::vector<Event> events(engine.state().history.begin() + static_cast<std::ptrdiff_t>(count),
                              engine.state().history.end());
    const auto replay = Engine::replay(state.definition, rules, checkpoint, events);
    check(replay.exactReplayIdentity() == engine.exactReplayIdentity(), "Economy action replay exact");
    auto all = Engine::start(baseline().clone(), rules, 19);
    int actions = 0;
    while (!all.state().terminal) {
        const auto legal = all.legalActions();
        const auto research = std::find_if(legal.begin(), legal.end(),
                                           [](const auto &a) { return a.kind == "economy_finish_research"; });
        const auto end =
            std::find_if(legal.begin(), legal.end(), [](const auto &a) { return a.kind == "end_phase"; });
        check(research != legal.end() || end != legal.end(),
              "Accounting-only fixture must advance all44nationalturns");
        all.step(research != legal.end() ? *research : *end);
        check(++actions < 300, "Accounting fixture finite");
    }
    check(*all.state().nations.at(nationNumber(all.state(), "japan")).treasury == 180 && *all.state().nations.at(nationNumber(all.state(), "kmt")).treasury == 72 &&
              *all.state().nations.at(nationNumber(all.state(), "ccp")).treasury == 24,
          "Eleven complete rounds collect exact territorial accounts");
    check(paid(all.state()) == 10, "Unadvanced opening queue paid value unchanged throughout");
}

void board(State &s, const Id &carrier, const Id &cargo) {
    s.units.at(cargo).carriedBy = carrier;
    s.units.at(cargo).zone = s.units.at(carrier).zone;
    s.units.at(carrier).cargo.push_back(cargo);
}
// RCL-021: an upgrade may not leave a transport carrying a unit it may not
// carry. It waits on the build queue for a suitable unit (RB 12.3).
void upgradesKeepCargo() {
    auto s = fixture();
    s.construction.clear();
    s.nations.at(nationNumber(s, "japan")).treasury = 100;
    addUnit(s, "airlift", "air_transport", "japan", tokyo);
    addUnit(s, "flown", "infantry", "japan", tokyo);
    board(s, "airlift", "flown");
    addUnit(s, "airlift_militia", "air_transport", "japan", tokyo);
    addUnit(s, "flown_militia", "militia", "japan", tokyo);
    board(s, "airlift_militia", "flown_militia");
    addUnit(s, "ship", "naval_transport", "japan", tokyo);
    s.units.at("ship").gameFlags[MarkKey(mark::in_port, "facility_tokyo_major_shipyard")] = 1;
    addUnit(s, "first", "infantry", "japan", tokyo);
    addUnit(s, "second", "infantry", "japan", tokyo);
    board(s, "ship", "first");
    board(s, "ship", "second");
    addUnit(s, "ashore", "infantry", "japan", tokyo);
    finishResearch(s);
    buy(s, "japan_major_infantry_to_motorized_infantry");
    buy(s, "japan_major_infantry_to_motorized_infantry");
    buy(s, "japan_major_militia_to_infantry");
    s.clock.phase = Phase::PlaceUnits;
    const auto offered = [&](const Id &target, const Id &type) {
        return offers(s, "economy_place", [&](const auto &a) {
            const auto *t = a.parameters.find("target");
            return t && t->asString() == target &&
                   s.construction.at(a.parameters.require("project").asString()).type == buildTypeNumber(s, type);
        });
    };
    check(!offered("flown", "motorized_infantry"),
          "Upgrade offered that would leave an air transport carrying motorized infantry");
    check(offered("flown_militia", "infantry"), "Militia aboard an air transport may become infantry");
    check(offered("first", "motorized_infantry") && offered("second", "motorized_infantry") &&
              offered("ashore", "motorized_infantry"),
          "Upgrade withheld from a unit whose transport could carry the result");
    applyEconomyAction(s, pick(s, "economy_place", [](const auto &a) {
                           return a.parameters.require("target").asString() == "first";
                       }));
    check(s.units.at("first").type == knownUnitTypes(s).motorized_infantry, "Upgrade aboard a naval transport not applied");
    check(!offered("second", "motorized_infantry"),
          "Upgrade offered that would leave a naval transport two units that are not infantry-class");
    check(offered("ashore", "motorized_infantry") && !offered("flown", "motorized_infantry"),
          "Remaining upgrade lost its suitable unit or reached the air cargo");
    s.validate();
}
void upgradesWaitAtSea() {
    auto s = fixture();
    s.construction.clear();
    s.nations.at(nationNumber(s, "japan")).treasury = 100;
    addUnit(s, "ship", "naval_transport", "japan", tokyo);
    addUnit(s, "sailor", "infantry", "japan", tokyo);
    addUnit(s, "sailor_militia", "militia", "japan", tokyo);
    board(s, "ship", "sailor");
    board(s, "ship", "sailor_militia");
    const auto sea = navalFacilitySeaZones(s, "facility_tokyo_major_shipyard").front();
    for (const Id id : {"ship", "sailor", "sailor_militia"})
        s.units.at(id).zone = sea;
    finishResearch(s);
    buy(s, "japan_major_infantry_to_motorized_infantry");
    buy(s, "japan_major_militia_to_infantry");
    s.clock.phase = Phase::PlaceUnits;
    const auto offered = [&](const Id &target, const Id &type) {
        return offers(s, "economy_place", [&](const auto &a) {
            const auto *t = a.parameters.find("target");
            return t && t->asString() == target &&
                   s.construction.at(a.parameters.require("project").asString()).type == buildTypeNumber(s, type);
        });
    };
    // A Supply Path reaches the sea zone, so only the land-zone rule withholds these.
    check(inSupply(s, nationNumber(s, "japan"), sea), "Fixture sea zone is out of supply");
    check(!offered("sailor", "motorized_infantry") && !offered("sailor_militia", "infantry"),
          "Upgrade offered to a unit aboard a ship at sea, which is in no land zone (RB 12.3)");
    s.validate();
    for (const Id id : {"ship", "sailor", "sailor_militia"})
        s.units.at(id).zone = zoneNumber(s, tokyo);
    s.units.at("ship").gameFlags[MarkKey(mark::in_port, "facility_tokyo_major_shipyard")] = 1;
    check(offered("sailor", "motorized_infantry") && offered("sailor_militia", "infantry"),
          "Upgrade withheld from cargo aboard a ship in port, which stands in the port's land zone");
    s.validate();
}
void replacementUpgradeAndEliteLease() {
    auto s = fixture();
    s.construction.clear();
    s.nations.at(nationNumber(s, "japan")).treasury = 100;
    addUnit(s, "militia_original", "militia", "japan", tokyo);
    addUnit(s, "militia_replacement", "militia", "japan", tokyo);
    finishResearch(s);
    buy(s, "japan_major_militia_to_infantry");
    s.units.erase("militia_original");
    s.clock.phase = Phase::PlaceUnits;
    applyEconomyAction(s, pick(s, "economy_place", [](const auto &a) {
                           return a.parameters.require("target").asString() == "militia_replacement";
                       }));
    check(s.units.at("militia_replacement").type == knownUnitTypes(s).infantry,
          "Purchased upgrade can select another surviving suitable unit");
    s.validate();
    auto e = fixture();
    e.construction.clear();
    e.nations.at(nationNumber(e, "japan")).treasury = 100;
    ensureDadao(e);
    e.territories.at(zoneNumber(e, beiping)).possessor = nationNumber(e, "dadao");
    e.nations.at(nationNumber(e, "japan")).technologyStages[technologyNumber(e, "airborne_doctrine")] = 4;
    turn(e, "japan");
    finishResearch(e);
    buy(e, "japan_major_elite_airborne_infantry");
    applyEconomyAction(e, pick(e, "economy_lease_declare", [](const auto &a) {
                           return a.parameters.require("recipient").asString() == "dadao";
                       }));
    e.clock.phase = Phase::PlaceUnits;
    applyEconomyAction(e, pick(e, "economy_lease_deliver", [](const auto &a) {
                           return a.parameters.require("zone").asString() == beiping;
                       }));
    check(std::any_of(e.units.begin(), e.units.end(),
                      [&](const auto &item) {
                          return item.second.owner == nationNumber(e, "dadao") && item.second.zone == zoneNumber(e, beiping) &&
                                 item.second.type == knownUnitTypes(s).airborne_infantry;
                      }),
          "Explicit RB47 EliteAirborne lend-lease exception downgrades for receiver without doctrine");
    e.validate();
}

} // namespace
int main() {
    try {
        int count = 0;
        for (const auto &test : {income, stagedQueues, productionRepair, decentralizedAndMilitia, research,
                                 constructionAndCapture, cityAndRailRepair, ladaoLease, sharedShipyardRepair,
                                 upgradesDiscountsAndCaps, foreignRailConsent, noRailAcrossWater, oneRailroadPerBorder,
                                 leaseCredits, accountingReplay,
                                 replacementUpgradeAndEliteLease, upgradesKeepCargo, upgradesWaitAtSea}) {
            test();
            ++count;
        }
        std::cout << count << " economy fixture groups passed\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << "Economy test failure: " << e.what() << '\n';
        return 1;
    }
}
