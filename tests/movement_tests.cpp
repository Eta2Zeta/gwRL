#include "game/air.hpp"
#include "game/catalog.hpp"
#include "game/land_combat.hpp"
#include "game/movement.hpp"
#include "game/naval.hpp"
#include "game/politics.hpp"

#include <algorithm>
#include <functional>
#include <iostream>
#include <stdexcept>

namespace {
using namespace game::campaign;
using V = game::json::Value;
using O = V::Object;
using A = V::Array;
V str(const char *s) { return V(std::string(s)); }
void check(bool ok, const std::string &why) {
  if (!ok)
    throw std::runtime_error(why);
}
void rejects(const std::function<void()> &fn, const std::string &why) {
  try {
    fn();
  } catch (const std::exception &) {
    return;
  }
  throw std::runtime_error(why);
}
const State &baseline() {
  static const auto s = loadScenario(std::filesystem::path(GWRL_SOURCE_DIR) /
                                     "game_content/scenarios/japan_china_1936");
  return s;
}
struct Puzzle {
  O nodes;
  O owners;
  O regions;
  Puzzle() {
    for (const auto *id : {"a", "b", "c", "d", "e", "enemy"})
      land(id, id == std::string("enemy") ? "kmt" : "japan");
  }
  void land(const Id &id, const Id &owner) {
    nodes[id] = V(O{{"id", V(id)},
                    {"name", V(id)},
                    {"type", str("land")},
                    {"terrain", str("normal")},
                    {"is_city", V(false)},
                    {"ipp_value", V(1.0)},
                    {"original_owner", V(owner)},
                    {"neighbors", V(A{})}});
    owners[id] = V(owner);
    regions[id] = str("asia");
  }
  void sea(const Id &id) {
    nodes[id] = V(O{{"id", V(id)},
                    {"type", str("sea")},
                    {"terrain", str("sea")},
                    {"neighbors", V(A{})}});
  }
  void nodeField(const Id &id, const Id &key, V value) {
    auto n = nodes.at(id).asObject();
    n[key] = std::move(value);
    nodes[id] = V(std::move(n));
  }
  void oneEdge(const Id &a, const Id &b, O extra = {}) {
    auto n = nodes.at(a).asObject();
    auto neighbors = n.at("neighbors").asArray();
    O e{{"neighbor_id", V(b)},        {"border_terrain", str("normal")},
        {"passable", V(true)},        {"has_river", V(false)},
        {"river_crossing", V(false)}, {"railway_connection", V(false)},
        {"gauge_change", V(false)},   {"narrow_crossing", V(false)}};
    for (auto &[k, v] : extra)
      e[k] = std::move(v);
    neighbors.emplace_back(std::move(e));
    n["neighbors"] = V(std::move(neighbors));
    nodes[a] = V(std::move(n));
  }
  void link(const Id &a, const Id &b, O extra = {}) {
    oneEdge(a, b, extra);
    oneEdge(b, a, std::move(extra));
  }
  State state(Phase phase = Phase::NonCombatMovement) {
    auto s = baseline().clone();
    Definition def = *s.definition;
    def.scenarioId = "route_puzzle";
    def.geography = V(O{{"nodes", V(nodes)},
                        {"facilities", V(O{})},
                        {"rail_geography", V(O{{"memberships", V(regions)}})}});
    auto rules = def.rules.asObject();
    rules.erase("faction_index");
    rules.erase("movement_profile");
    def.rules = V(std::move(rules));
    for (auto &[id, f] : def.factions)
      f.homeCountry.clear();
    def.factions.at("japan").homeCountry = {"a"};
    def.factions.at("kmt").homeCountry = {"enemy"};
    s.definition = freezeDefinition(std::move(def));
    s.units.clear();
    s.facilities.clear();
    s.rails.clear();
    s.construction.clear();
    s.repairs.clear();
    s.decisions.clear();
    s.battles.clear();
    s.battleOrder.clear();
    s.chance.reset();
    s.flags.clear();
    s.history.clear();
    s.politics = PoliticalState{};
    s.politics.capitals[nationNumber(s, "japan")] = zoneNumber(s, "a");
    s.territories.clear();
    for (const auto &[id, owner] : owners)
      s.territories[zoneNumber(s, id)].possessor = nationNumber(s, owner.asString());
    s.clock.nationIndex = 2;
    s.clock.playerTurnSerial = 2;
    s.clock.phase = phase;
    s.clock.roundIndex = s.clock.completedRounds = 0;
    s.clock.incomeCollected = false;
    for (std::size_t i = 0; i < s.definition->turnOrder.size(); ++i)
      s.completedTurns[nationNumber(s, s.definition->turnOrder[i])] = i < 2 ? 1 : 0;
    s.nations.at(nationNumber(s, "japan")).atWarWith = {nationNumber(s, "kmt")};
    s.nations.at(nationNumber(s, "kmt")).atWarWith = {nationNumber(s, "japan")};
    s.captureTurnStart();
    return s;
  }
};
void unit(State &s, const Id &id, const Id &zone, const Id &type = "infantry",
          const Id &owner = "japan", int movement = -1) {
  UnitState u;
  u.id = id;
  u.owner = nationNumber(s, owner);
  u.type = unitTypeNumber(s, type);
  u.zone = u.turnOrigin = zoneNumber(s, zone);
  u.movementAllowance = u.movementRemaining =
      movement >= 0 ? std::optional<int>(movement)
                    : s.definition->catalog
                          ->stats(unitTypeNumber(s, type), 0, catalogContext(s, nationNumber(s, owner), zoneNumber(s, zone)))
                          .movement;
  s.units.insert_or_assign(id, std::move(u));
}
void port(State &s, const Id &id, const Id &zone, const std::vector<Id> &seas,
          const Id &type = "minor_port") {
  FacilityState f;
  f.id = id;
  f.type = facilityTypeNumber(s, type);
  f.zone = zoneNumber(s, zone);
  for (const auto &sea : seas)
    f.flags[MarkKey(mark::border, sea)] = 1;
  s.facilities.insert_or_assign(id, std::move(f));
}
Action offered(const MovementRules &rules, const State &s, const Id &id,
               const std::vector<Id> &path, MovementMode mode) {
  for (const auto &a : rules.actions(s))
    if (a.kind == "movement_route" &&
        a.parameters.require("unit").asString() == id &&
        a.parameters.require("mode").asString() == toString(mode)) {
      std::vector<Id> candidate;
      for (const auto &x : a.parameters.require("path").asArray())
        candidate.push_back(x.asString());
      if (candidate == path)
        return a;
    }
  throw std::runtime_error("Expected route was not offered");
}

void directionalTerrain() {
  Puzzle p;
  p.link("a", "b");
  p.oneEdge("b", "c",
            {{"border_terrain", str("mountain")}, {"river_crossing", V(true)}});
  p.oneEdge("c", "b");
  p.link("c", "d");
  auto s = p.state();
  unit(s, "tank", "b", "light_armor");
  const auto entered =
      validateRoute(s, {"tank", zoneNumbers(s, {"b", "c"}), MovementMode::Ordinary, false});
  check(entered.allowed && entered.exhaustsMovement && entered.approach.river,
        "Directional mountain/river entry lost");
  check(!validateRoute(s,
                       {"tank", zoneNumbers(s, {"b", "c", "d"}), MovementMode::Ordinary, false})
             .allowed,
        "Tank traversed terrain that ends movement");
  unit(s, "reverse", "c", "light_armor");
  check(validateRoute(
            s, {"reverse", zoneNumbers(s, {"c", "b", "a"}), MovementMode::Ordinary, false})
            .allowed,
        "Origin terrain leaked into reverse entry");
  unit(s, "horse", "b", "cavalry");
  check(validateRoute(s,
                      {"horse", zoneNumbers(s, {"b", "c", "d"}), MovementMode::Ordinary, false})
            .allowed,
        "Cavalry mountain movement exemption missing");
  auto def = *s.definition;
  auto nodes = def.geography.require("nodes").asObject();
  auto c = nodes.at("c").asObject();
  c["terrain"] = V(A{str("mountain"), str("desert")});
  nodes["c"] = V(std::move(c));
  auto g = def.geography.asObject();
  g["nodes"] = V(std::move(nodes));
  def.geography = V(std::move(g));
  s.definition = freezeDefinition(std::move(def));
  check(!validateRoute(
             s, {"horse", zoneNumbers(s, {"b", "c", "d"}), MovementMode::Ordinary, false})
             .allowed,
        "Cavalry mountain exemption incorrectly erased desert");
}
void hostileStopsAndOrigins() {
  Puzzle p;
  p.link("a", "b");
  p.link("b", "enemy", {{"river_crossing", V(true)}});
  p.link("c", "enemy");
  p.link("enemy", "d");
  auto s = p.state(Phase::CombatMovement);
  unit(s, "west", "a", "light_armor", "japan", 3);
  unit(s, "north", "c", "infantry");
  check(
      !validateRoute(
           s, {"west", zoneNumbers(s, {"a", "b", "enemy", "d"}), MovementMode::Ordinary, true})
           .allowed,
      "Unresolved enemy zone did not stop movement");
  MovementRules rules;
  rules.apply(s, offered(rules, s, "west", {"a", "b", "enemy"},
                         MovementMode::Ordinary));
  rules.apply(
      s, offered(rules, s, "north", {"c", "enemy"}, MovementMode::Ordinary));
  check(s.battles.size() == 1 &&
            s.battles.begin()->second.attackers.size() == 2,
        "Contingents did not join one pending battle");
  const auto &origins = s.battles.begin()->second.data.require("origins");
  check(origins.require("west").asString() == "b" &&
            origins.require("north").asString() == "c",
        "Approach origins collapsed to one source");
  check(s.units.at("west").turnOrigin == zoneNumber(s, "a") &&
            s.units.at("west").movementRemaining == 1,
        "Turn origin or exact movement lost");
  check(!validateRoute(s, {"west", zoneNumbers(s, {"enemy", "d"}), MovementMode::Ordinary, true}).allowed,
        "Segmenting public actions bypassed the unresolved hostile-zone stop");
  const auto following = rules.actions(s);
  check(std::none_of(following.begin(), following.end(), [](const Action &a) {
    return a.kind == "movement_route" && a.parameters.require("unit").asString() == "west";
  }), "A committed attacker was offered a second movement before its battle resolved");
  const auto restored = State::fromJson(s.definition, s.toJson());
  check(restored.planningKey() == s.planningKey(),
        "Pending movement/battle failed checkpoint roundtrip");
}
void railGaugeDamageCapacity() {
  Puzzle p;
  p.link("a", "b", {{"railway_connection", V(true)}});
  p.link("b", "c",
         {{"railway_connection", V(true)}, {"gauge_change", V(true)}});
  p.regions["c"] = str("soviet_union");
  auto s = p.state();
  unit(s, "one", "a");
  unit(s, "two", "a");
  s.rails["ab"] = {"ab", zoneNumber(s, "a"), zoneNumber(s, "b"), {}};
  s.rails["bc"] = {"bc", zoneNumber(s, "b"), zoneNumber(s, "c"), {}};
  check(!validateRoute(
             s, {"one", zoneNumbers(s, {"a", "b", "c"}), MovementMode::StrategicRail, false})
             .allowed,
        "Gauge change accepted without technology");
  s.nations.at(nationNumber(s, "japan")).technologyStages[technologyNumber(s, "improved_logistics")] = 4;
  const auto route = validateRoute(
      s, {"one", zoneNumbers(s, {"a", "b", "c"}), MovementMode::StrategicRail, false});
  check(route.allowed && route.regions.size() == 2,
        "Improved Logistics or cross-region accounting missing");
  MovementRules rules;
  rules.apply(s, offered(rules, s, "one", {"a", "b", "c"},
                         MovementMode::StrategicRail));
  check(
      validateRoute(s, {"two", zoneNumbers(s, {"a", "b"}), MovementMode::StrategicRail, false})
          .allowed,
      "Improved Logistics did not add one regional move");
  // Unit two reaches b by an ordinary move, so its rail move there is not
  // offered (user decision, 5 November 2026). Applied directly, it still uses
  // up the regional move Improved Logistics added.
  rejects([&] { offered(rules, s, "two", {"a", "b"}, MovementMode::StrategicRail); },
          "Rail move offered where an ordinary move reaches the same zone");
  auto rail = offered(rules, s, "two", {"a", "b"}, MovementMode::Ordinary);
  auto railParameters = rail.parameters.asObject();
  railParameters["mode"] = str("strategic_rail");
  rail.parameters = V(std::move(railParameters));
  rules.apply(s, rail);
  unit(s, "three", "a");
  check(!validateRoute(
             s, {"three", zoneNumbers(s, {"a", "b"}), MovementMode::StrategicRail, false})
             .allowed,
        "Asia capacity did not apply after crossing regions");
  auto bombed = p.state();
  unit(bombed, "u", "a");
  bombed.rails["ab"] = {"ab", zoneNumber(bombed, "a"), zoneNumber(bombed, "b"), {{zoneNumber(bombed, "b"), 1}}};
  check(!inSupply(bombed, nationNumber(bombed, "japan"), zoneNumber(bombed, "b")), "Bombed rail remained a Supply Path");
  check(!validateRoute(bombed,
                       {"u", zoneNumbers(bombed, {"a", "b"}), MovementMode::StrategicRail, false})
             .allowed,
        "Bombed rail remained usable for strategic movement");
  bombed.rails.at("ab").damageByEndpoint.clear();
  bombed.flags[MarkKey(mark::logistics_damaged_turn, "ab")] = 3;
  check(!inSupply(bombed, nationNumber(bombed, "japan"), zoneNumber(bombed, "b")),
        "Repair this turn restored continuously undamaged supply");
  check(
      validateRoute(bombed,
                    {"u", zoneNumbers(bombed, {"a", "b"}), MovementMode::StrategicRail, false})
          .allowed,
      "Current undamaged rail incorrectly barred ordinary strategic rail use");
}
void immobileRailAndContinuousPossession() {
  Puzzle p;
  p.link("a", "b", {{"railway_connection", V(true)}});
  auto s = p.state();
  unit(s, "militia", "a", "militia");
  s.units.at("militia").movementRemaining = 0;
  check(validateRoute(
            s, {"militia", zoneNumbers(s, {"a", "b"}), MovementMode::StrategicRail, false})
                .allowed == false,
        "Militia Home Country endpoint restriction missing");
  auto def = *s.definition;
  def.factions.at("japan").homeCountry.insert("b");
  s.definition = freezeDefinition(std::move(def));
  check(validateRoute(
            s, {"militia", zoneNumbers(s, {"a", "b"}), MovementMode::StrategicRail, false})
            .allowed,
        "Zero ordinary movement prevented strategic rail");
  s.units.at("militia").commitments.insert(mark::attrition);
  check(!validateRoute(
             s, {"militia", zoneNumbers(s, {"a", "b"}), MovementMode::StrategicRail, false})
             .allowed,
        "Attrition unit moved by strategic rail");
  s.units.at("militia").commitments.clear();
  s.territories.at(zoneNumber(s, "b")).flags[mark::last_possession_change_turn] = 2;
  check(!heldSinceTurnStart(s, nationNumber(s, "japan"), zoneNumber(s, "b")) &&
            !validateRoute(
                 s, {"militia", zoneNumbers(s, {"a", "b"}), MovementMode::StrategicRail, false})
                 .allowed,
        "Recaptured territory passed possession timing");
  check(!heldSinceNationTurnStart(s, nationNumber(s, "japan"), zoneNumber(s, "b")),
        "Captured base became eligible before first own turn");
  s.nations.at(nationNumber(s, "japan")).gameFlags[mark::logistics_last_turn_start] = 3;
  check(!heldSinceNationTurnStart(s, nationNumber(s, "japan"), zoneNumber(s, "b")),
        "Same-turn capture satisfied own-turn age");
  s.nations.at(nationNumber(s, "japan")).gameFlags[mark::logistics_last_turn_start] = 7;
  check(heldSinceNationTurnStart(s, nationNumber(s, "japan"), zoneNumber(s, "b")),
        "Base held across next own turn stayed unavailable");
}
void printedRailAcrossMarshes() {
  Puzzle p;
  p.link("a", "b", {{"passable", V(false)}, {"railway_connection", V(true)},
                    {"rail_through_impassable", V(true)}});
  auto s = p.state();
  unit(s, "u", "a");
  const auto a = zoneNumber(s, "a"), b = zoneNumber(s, "b");
  s.rails["ab"] = {"ab", a, b, {}};
  const auto crosses = [&](MovementMode mode) {
    return validateRoute(s, {"u", {a, b}, mode, false}).allowed;
  };
  check(!passableLandBorder(s, a, b) && !crosses(MovementMode::Ordinary) &&
            !crosses(MovementMode::StrategicRiver),
        "Printed railway opened the marsh to other movement");
  check(crosses(MovementMode::StrategicRail), "Intact marsh railroad blocked");
  s.rails.at("ab").damageByEndpoint[a] = 1;
  check(!crosses(MovementMode::StrategicRail), "Damaged marsh railroad allowed");
  s.rails.clear();
  check(!crosses(MovementMode::StrategicRail) && !railUndamaged(s, a, b),
        "Destroyed marsh railroad restored from printed artwork");
}
void riverBanksAndImpassableRoads() {
  Puzzle p;
  p.link("a", "b",
         {{"has_river", V(true)}, {"river_banks", V(A{str("enemy")})}});
  p.link("b", "c",
         {{"passable", V(false)}, {"border_terrain", str("impassable")}});
  auto s = p.state();
  unit(s, "u", "a");
  check(!riverRouteAvailable(s, nationNumber(s, "japan"), zoneNumber(s, "a"), zoneNumber(s, "b")) &&
            !inSupply(s, nationNumber(s, "japan"), zoneNumber(s, "b")),
        "Enemy river bank did not cut supply");
  check(
      !validateRoute(s, {"u", zoneNumbers(s, {"a", "b"}), MovementMode::StrategicRiver, false})
           .allowed,
      "Enemy bank allowed strategic river move");
  s.nations.at(nationNumber(s, "japan")).atWarWith.clear();
  s.nations.at(nationNumber(s, "kmt")).atWarWith.clear();
  check(riverRouteAvailable(s, nationNumber(s, "japan"), zoneNumber(s, "a"), zoneNumber(s, "b")) && inSupply(s, nationNumber(s, "japan"), zoneNumber(s, "b")),
        "Neutral bank incorrectly prevented river use");
  unit(s, "v", "b");
  check(!validateRoute(s, {"v", zoneNumbers(s, {"b", "c"}), MovementMode::Ordinary, false})
             .allowed,
        "Impassable/supply-only road became ordinary land adjacency");
}
void seaRangeRefreshAndSharedPorts() {
  Puzzle p;
  for (int i = 0; i < 6; ++i)
    p.sea("s" + std::to_string(i));
  for (int i = 0; i < 4; ++i)
    p.link("s" + std::to_string(i), "s" + std::to_string(i + 1));
  auto s = p.state();
  port(s, "source", "a", {"s0"});
  port(s, "destination", "b", {"s3"});
  check(!inSupply(s, nationNumber(s, "japan"), zoneNumber(s, "b")), "Minor port exceeded range two");
  s.nations.at(nationNumber(s, "japan")).technologyStages[technologyNumber(s, "improved_logistics")] = 4;
  check(inSupply(s, nationNumber(s, "japan"), zoneNumber(s, "b")),
        "Improved Logistics did not extend supply by one");
  s.nations.at(nationNumber(s, "japan")).technologyStages.clear();
  port(s, "refresh", "c", {"s2"});
  check(inSupply(s, nationNumber(s, "japan"), zoneNumber(s, "b")),
        "Naval facility failed to refresh sea supply range");
  s.facilities.at("refresh").damage = 1;
  check(!inSupply(s, nationNumber(s, "japan"), zoneNumber(s, "b")), "Damaged port refreshed supply");
  s.facilities.at("refresh").damage = 0;
  s.facilities.at("refresh").flags[mark::placed_this_turn] = 1;
  check(!inSupply(s, nationNumber(s, "japan"), zoneNumber(s, "b")), "New port immediately supplied route");
  s.facilities.at("refresh").flags.clear();
  s.facilities.at("refresh").flags[MarkKey(mark::border, "s2")] = 1;
  s.facilities.at("refresh").flags[MarkKey(mark::border, "s5")] = 1;
  s.facilities.at("destination").flags.clear();
  s.facilities.at("destination").flags[MarkKey(mark::border, "s5")] = 1;
  check(!inSupply(s, nationNumber(s, "japan"), zoneNumber(s, "b")),
        "Shared port teleported supply between unconnected sea accesses");
}
void noSecondSeaLeg() {
  Puzzle p;
  p.sea("s0");
  p.sea("s1");
  p.link("b", "c", {{"railway_connection", V(true)}});
  auto s = p.state();
  port(s, "source", "a", {"s0"});
  port(s, "landfall", "b", {"s0"});
  port(s, "second_departure", "c", {"s1"});
  port(s, "destination", "d", {"s1"});
  check(inSupply(s, nationNumber(s, "japan"), zoneNumber(s, "c")), "Land route after landfall missing");
  check(!inSupply(s, nationNumber(s, "japan"), zoneNumber(s, "d")), "Supply returned to sea after landfall");
}
void blockadeSurfaceOnly() {
  Puzzle p;
  p.sea("s0");
  p.sea("s1");
  auto s = p.state();
  port(s, "shared", "enemy", {"s0", "s1"});
  for (int i = 0; i < 3; ++i)
    unit(s, "blockader" + std::to_string(i), "s0", "destroyer");
  unit(s, "sub", "s0", "submarine", "kmt");
  check(seaBlockaded(s, nationNumber(s, "kmt"), zoneNumber(s, "s0")),
        "Enemy submarine incorrectly prevented surface blockade");
  check(!facilityBlockaded(s, nationNumber(s, "kmt"), "shared"),
        "One access incorrectly blockaded shared facility");
  unit(s, "surface", "s0", "destroyer", "kmt");
  check(!seaBlockaded(s, nationNumber(s, "kmt"), zoneNumber(s, "s0")),
        "Enemy surface warship did not prevent blockade");
  s.units.erase("surface");
  for (int i = 3; i < 6; ++i)
    unit(s, "blockader" + std::to_string(i), "s1", "destroyer");
  check(facilityBlockaded(s, nationNumber(s, "kmt"), "shared"),
        "Both blockaded sea accesses failed to block facility");
  s.nations.at(nationNumber(s, "japan")).atWarWith.clear();
  s.nations.at(nationNumber(s, "kmt")).atWarWith.clear();
  check(!facilityBlockaded(s, nationNumber(s, "kmt"), "shared"),
        "Peacetime fleet blockaded neutral facilities");
}
void narrowCrossings() {
  Puzzle p;
  p.sea("s0");
  p.link("a", "b",
         {{"narrow_crossing", V(true)},
          {"unit_capacity", V(1.0)},
          {"narrow_crossing_id", str("crossing")},
          {"narrow_crossing_sea_zones", V(A{str("s0")})}});
  auto s = p.state();
  unit(s, "one", "a");
  unit(s, "two", "a");
  MovementRules rules;
  check(!validateRoute(s, {"one", zoneNumbers(s, {"a", "b"}), MovementMode::Ordinary, false})
             .allowed,
        "Narrow crossing treated as ordinary land edge");
  rules.apply(
      s, offered(rules, s, "one", {"a", "b"}, MovementMode::NarrowCrossing));
  check(s.units.at("one").movementRemaining == 0 &&
            !validateRoute(
                 s, {"two", zoneNumbers(s, {"a", "b"}), MovementMode::NarrowCrossing, false})
                 .allowed,
        "Crossing capacity or full-move cost missing");
  auto blocked = p.state();
  unit(blocked, "u", "a");
  unit(blocked, "enemy_ship", "s0", "destroyer", "kmt");
  check(!validateRoute(blocked,
                       {"u", zoneNumbers(blocked, {"a", "b"}), MovementMode::NarrowCrossing, false})
             .allowed,
        "Enemy ship did not close narrow crossing");
}
void sourceOverlayAndClosedBoundary() {
  auto s = baseline().clone();
  s.captureTurnStart();
  for (const auto &[a, n] : s.definition->geography.require("nodes").asObject())
    if (s.territories.contains(zoneNumber(s, a))) {
      check(railRegion(s, zoneNumber(s, a)) == "asia",
            "Included territory assigned outside Asia");
      for (const auto &e : n.require("neighbors").asArray())
        if (s.territories.contains(zoneNumber(s, e.require("neighbor_id").asString())))
          check(borderApproach(s, zoneNumber(s, a), zoneNumber(s, e.require("neighbor_id").asString()))
                    .riverKnown,
                "Unreviewed retained river approach");
    }
  check(!burmaRoadOpen(s) && !burmaRoadOpen(s, true) &&
            !ccpSovietRailConnected(s, zoneNumber(s, "land_china_shensi")),
        "Closed map fabricated Burma/Ledo/USSR connection");
  check(inSupply(s, nationNumber(s, "japan"), zoneNumber(s, "land_jap_tokyo")) &&
            inSupply(s, nationNumber(s, "japan"), zoneNumber(s, "land_korea")),
        "Retained Japanese home/coastal supply failed");
}
void unevolvedChinaStaysHome() {
  // RB 14.3.1: until it evolves, KMT moves and attacks only within Chinese
  // Home Country and the sea zones next to it. Korea and P15 are outside it.
  auto s = baseline().clone();
  s.units.clear();
  s.clock.phase = Phase::CombatMovement;
  s.clock.nationIndex = 3;
  s.nations.at(nationNumber(s, "japan")).atWarWith.insert(nationNumber(s, "kmt"));
  s.nations.at(nationNumber(s, "kmt")).atWarWith.insert(nationNumber(s, "japan"));
  s.territories.at(zoneNumber(s, "land_manchuria_rehe")).possessor = nationNumber(s, "kmt");
  s.territories.at(zoneNumber(s, "land_manchuria_eastern")).possessor = nationNumber(s, "japan");
  s.territories.at(zoneNumber(s, "land_korea")).possessor = nationNumber(s, "japan");
  s.captureTurnStart();
  unit(s, "i", "land_manchuria_rehe", "infantry", "kmt");
  const auto attack = [&](const Id &zone) {
    return validateRoute(s, {"i", zoneNumbers(s, {"land_manchuria_rehe", zone}), MovementMode::Ordinary, true});
  };
  check(attack("land_manchuria_eastern").allowed, "KMT could not attack within Chinese Home Country");
  check(attack("land_korea").reason == "Unevolved CCP and KMT stay within Chinese Home Country",
        "Unevolved KMT attacked Korea");
  check(aircraftFlightAccess(s, nationNumber(s, "kmt"), zoneNumber(s, "sea_p14"), true) && !aircraftFlightAccess(s, nationNumber(s, "kmt"), zoneNumber(s, "sea_p15"), true),
        "Unevolved KMT aircraft were not kept beside Chinese Home Country");
  check(aircraftFlightAccess(s, nationNumber(s, "japan"), zoneNumber(s, "sea_p15"), true), "The limit applied beyond CCP and KMT");
  s.nations.at(nationNumber(s, "kmt")).powerStatus = "major";
  check(attack("land_korea").allowed && aircraftFlightAccess(s, nationNumber(s, "kmt"), zoneNumber(s, "sea_p15"), true),
        "Evolved KMT still kept to Chinese Home Country");
}
void cargoAndWithdrawal() {
  Puzzle p;
  p.sea("s0");
  p.link("a", "s0");
  p.link("a", "b");
  auto s = p.state(Phase::Combat);
  unit(s, "inf1", "a");
  unit(s, "inf2", "a");
  unit(s, "inf3", "a");
  for (auto &[id, u] : s.units)
    u.movementRemaining = 0;
  check(withdrawalEligibleRecipients(s, nationNumber(s, "japan"), zoneNumber(s, "a")).empty(),
        "Immobile conquering units received unproved withdrawal permission");
  unit(s, "ship", "s0", "naval_transport");
  check(withdrawalEligibleRecipients(s, nationNumber(s, "japan"), zoneNumber(s, "a")).empty(),
        "Transport capacity not shared among withdrawing units");
  s.units.erase("inf3");
  check(withdrawalEligibleRecipients(s, nationNumber(s, "japan"), zoneNumber(s, "a")).size() == 2,
        "Adjacent two-slot transport failed withdrawal proof");
  attachCargo(s, "ship", "inf1");
  check(s.units.at("inf1").zone == zoneNumber(s, "s0") &&
            s.units.at("inf1").carriedBy == "ship",
        "Cargo not linked to carrier location");
  rejects([&] { attachCargo(s, "ship", "inf1"); }, "Duplicate cargo accepted");
  auto restored = State::fromJson(s.definition, s.toJson());
  check(restored.planningKey() == s.planningKey(),
        "Cargo checkpoint changed state");
  detachCargo(s, "ship", "inf1", zoneNumber(s, "b"));
  check(!s.units.at("inf1").carriedBy && s.units.at("inf1").zone == zoneNumber(s, "b"),
        "Cargo unloading failed");
}
void giftWithdrawalRequiresExecutableSharedLoading() {
  Puzzle p;
  p.sea("s0");
  p.link("a", "s0");
  auto s = p.state(Phase::Combat);
  unit(s, "inf", "a");
  unit(s, "ship", "s0", "naval_transport");
  auto &inf = s.units.at("inf");
  inf.route = zoneNumbers(s, {"enemy", "a"});
  inf.commitments.insert(mark::combat_move);
  inf.commitments.insert(mark::combat);
  inf.movementRemaining = 0;
  check(withdrawalEligibleRecipients(s, nationNumber(s, "japan"), zoneNumber(s, "a")).size() == 2,
        "Gift's printed noncombat exception did not allow boarding a fresh transport");
  auto unloaded = s;
  unloaded.units.at("ship").turnFlags[mark::naval_unloaded] = 1;
  check(withdrawalEligibleRecipients(unloaded, nationNumber(s, "japan"), zoneNumber(unloaded, "a")).empty(),
        "Transport already unloaded this turn falsely proved Chinese gift withdrawal");
  auto amphibious = s;
  amphibious.units.at("inf").turnFlags[mark::naval_unloaded] = 1;
  amphibious.units.at("inf").commitments.insert(mark::transport_unloaded);
  check(withdrawalEligibleRecipients(amphibious, nationNumber(s, "japan"), zoneNumber(amphibious, "a")).empty(),
        "Amphibiously unloaded cargo falsely proved another movement after debarking");
  s.clock.phase = Phase::NonCombatMovement;
  s.territories.at(zoneNumber(s, "a")).possessor = nationNumber(s, "ccp");
  s.units.at("inf").turnFlags[mark::must_withdraw_from_chinese_gift] = 1;
  check(navalLoadAllowed(s, "ship", "inf"), "Proved loading became impossible after the unaligned gift");
  const auto actions = navalMovementActions(s);
  const auto load = std::find_if(actions.begin(), actions.end(), [](const Action &a) {
    return a.kind == "naval_load" && a.parameters.require("unit").asString() == "inf";
  });
  check(load != actions.end(), "Executable withdrawal loading action was not exposed");
  check(applyNavalMovementAction(s, *load) && s.units.at("inf").carriedBy == "ship" &&
            !s.units.at("inf").turnFlags.contains(mark::must_withdraw_from_chinese_gift),
        "Actual loading failed to complete the mandatory gift withdrawal");
}
void pendingGiftsShareTheSameTransportCapacity() {
  Puzzle p;
  p.sea("s0");
  p.sea("s1");
  p.link("a", "s0"); p.link("b", "s0"); p.link("s0", "s1");
  auto s = p.state(Phase::Combat);
  unit(s, "old1", "a"); unit(s, "old2", "a"); unit(s, "new", "b");
  unit(s, "ship", "s0", "naval_transport");
  for (const auto &id : {"old1", "old2", "new"}) s.units.at(id).movementRemaining = 0;
  s.units.at("old1").turnFlags[mark::must_withdraw_from_chinese_gift] = 1;
  s.units.at("old2").turnFlags[mark::must_withdraw_from_chinese_gift] = 1;
  check(withdrawalEligibleRecipients(s, nationNumber(s, "japan"), zoneNumber(s, "b")).empty(),
        "Two Chinese gifts double-booked the same physical transport slots");
  s.units.erase("new");
  s.clock.phase = Phase::NonCombatMovement;
  s.territories.at(zoneNumber(s, "a")).possessor = nationNumber(s, "ccp");
  MovementRules rules(std::make_shared<NavalRules>());
  const auto actions = rules.actions(s);
  check(std::any_of(actions.begin(), actions.end(), [](const Action &a) { return a.kind == "naval_load"; }),
        "Mandatory gift loading was hidden");
  check(std::none_of(actions.begin(), actions.end(), [](const Action &a) { return a.kind == "naval_start_move"; }),
        "Optional ship movement could abandon the only mandatory withdrawal transport");
}
void giftWithdrawalsKeepEachOthersTransportPlaces() {
  // Two units with no movement left need both places of the only transport; a
  // third can walk out. Boarding it would strand one of the others (seed
  // 1115574949320731536 of the 2 November speed test reached that dead end).
  Puzzle p;
  p.sea("s0");
  p.link("a", "s0"); p.link("a", "b");
  auto s = p.state(Phase::NonCombatMovement);
  unit(s, "stuck1", "a"); unit(s, "stuck2", "a"); unit(s, "walker", "a", "infantry", "japan", 1);
  unit(s, "ship", "s0", "naval_transport");
  for (const auto &id : {"stuck1", "stuck2", "walker"}) {
    s.units.at(id).commitments.insert(mark::combat_move);
    s.units.at(id).turnFlags[mark::must_withdraw_from_chinese_gift] = 1;
  }
  s.units.at("stuck1").movementRemaining = s.units.at("stuck2").movementRemaining = 0;
  s.territories.at(zoneNumber(s, "a")).possessor = nationNumber(s, "ccp");
  MovementRules rules(std::make_shared<NavalRules>());
  const auto offers = [&](const State &state, const Id &kind, const Id &unit) {
    const auto actions = rules.actions(state);
    return std::any_of(actions.begin(), actions.end(), [&](const Action &a) {
      return a.kind == kind && a.parameters.require("unit").asString() == unit;
    });
  };
  check(offers(s, "naval_load", "stuck1") && offers(s, "naval_load", "stuck2"),
        "Withdrawals that need the transport were hidden");
  check(!offers(s, "naval_load", "walker"), "A unit that can walk out took another withdrawal's transport place");
  check(offers(s, "movement_route", "walker"), "The walking withdrawal was hidden");
  const auto actions = rules.actions(s);
  rules.apply(s, *std::find_if(actions.begin(), actions.end(), [](const Action &a) {
    return a.kind == "naval_load" && a.parameters.require("unit").asString() == "stuck1";
  }));
  check(offers(s, "naval_load", "stuck2") && !offers(s, "naval_load", "walker") &&
            offers(s, "movement_route", "walker"),
        "The remaining transport place went to the unit that can walk");
}
void pairedBlitz() {
  Puzzle p;
  p.link("a", "enemy");
  auto s = p.state(Phase::Combat);
  unit(s, "armor", "a", "light_armor");
  unit(s, "support", "a", "self_propelled_artillery");
  s.units.at("armor").turnFlags[mark::blitz_eligible] = 1;
  s.units.at("support").turnFlags[mark::blitz_eligible] = 1;
  s.units.at("support").commitments.insert(MarkKey(mark::blitz_with, "armor"));
  check(
      !validateRoute(s, {"support", zoneNumbers(s, {"a", "enemy"}), MovementMode::Blitz, true})
           .allowed,
      "Companion blitzed independently before armor");
  MovementRules rules;
  rules.apply(s,
              offered(rules, s, "armor", {"a", "enemy"}, MovementMode::Blitz));
  check(validateRoute(s, {"support", zoneNumbers(s, {"a", "enemy"}), MovementMode::Blitz, true})
            .allowed,
        "Paired support could not follow armor approach");
}
void factoryRelocation() {
  Puzzle p;
  p.link("a", "b", {{"railway_connection", V(true)}});
  auto s = p.state();
  auto def = *s.definition;
  def.factions.at("japan").homeCountry.insert("b");
  s.definition = freezeDefinition(std::move(def));
  FacilityState f;
  f.id = "factory";
  f.type = facilityTypeNumber(s, "major_factory");
  f.zone = zoneNumber(s, "a");
  f.damage = 2;
  s.facilities.insert_or_assign(f.id, f);
  check(!validateFactoryRailRoute(s, "factory", zoneNumbers(s, {"a", "b"})).allowed,
        "Factory moved without Improved Logistics");
  s.nations.at(nationNumber(s, "japan")).technologyStages[technologyNumber(s, "improved_logistics")] = 4;
  check(validateFactoryRailRoute(s, "factory", zoneNumbers(s, {"a", "b"})).allowed,
        "Eligible damaged factory could not relocate");
  s.facilities.at("factory").flags[mark::researched_this_turn] = 1;
  check(!validateFactoryRailRoute(s, "factory", zoneNumbers(s, {"a", "b"})).allowed,
        "Research factory moved in same turn");
  s.facilities.at("factory").flags.clear();
  MovementRules rules;
  const auto options = rules.actions(s);
  const auto a =
      std::find_if(options.begin(), options.end(), [](const auto &x) {
        return x.kind == "movement_factory_rail";
      });
  check(a != options.end(), "Factory rail action missing");
  rules.apply(s, *a);
  check(s.facilities.at("factory").zone == zoneNumber(s, "b") &&
            s.facilities.at("factory").damage == 2 &&
            s.facilities.at("factory").flags.at(mark::moved_this_turn) == 1,
        "Factory relocation lost damage or restriction");
  unit(s, "u", "a");
  check(!validateRoute(s, {"u", zoneNumbers(s, {"a", "b"}), MovementMode::StrategicRail, false})
             .allowed,
        "Major factory failed to consume two rail moves");
}
Action offeredTow(const MovementRules &rules, const State &s, const Id &motor,
                  const Id &artillery, const std::vector<Id> &path) {
  for (const auto &a : rules.actions(s))
    if (a.kind == "movement_route" &&
        a.parameters.require("unit").asString() == motor &&
        a.parameters.find("towed") &&
        a.parameters.require("towed").asString() == artillery) {
      std::vector<Id> p;
      for (const auto &z : a.parameters.require("path").asArray())
        p.push_back(z.asString());
      if (p == path)
        return a;
    }
  throw std::runtime_error("Expected paired towing route was not offered");
}
void pairedTowingMovesWithoutChangingCatalogStats() {
  Puzzle p;
  p.link("a", "b");
  p.link("b", "c");
  auto s = p.state();
  unit(s, "motor", "a", "motorized_infantry");
  unit(s, "gun", "a", "artillery");
  MovementRules rules;
  const auto action = offeredTow(rules, s, "motor", "gun", {"a", "b", "c"});
  rules.apply(s, action);
  check(s.units.at("motor").zone == zoneNumber(s, "c") && s.units.at("gun").zone == zoneNumber(s, "c") &&
            s.units.at("motor").movementRemaining == 0 &&
            s.units.at("gun").movementRemaining == 0,
        "Two-zone towing failed to move/exhaust both partners");
  check(!s.units.at("gun").carriedBy && s.units.at("motor").cargo.empty(),
        "Towing incorrectly used transport cargo");
  check(s.definition->catalog->stats(knownUnitTypes(s).artillery, 0, catalogContext(s, nationNumber(s, "japan")))
                .movement == 1,
        "Towing rewrote ordinary artillery catalog movement");
}
void segmentedTowBudgetAndOneToOnePairing() {
  Puzzle p;
  p.link("a", "b");
  p.link("b", "c");
  auto s = p.state();
  unit(s, "motor", "a", "motorized_infantry");
  unit(s, "second", "b", "motorized_infantry");
  unit(s, "gun", "a", "anti_aircraft_artillery");
  MovementRules rules;
  rules.apply(s, offeredTow(rules, s, "motor", "gun", {"a", "b"}));
  check(!validateRoute(s, {"gun", zoneNumbers(s, {"b", "c"}), MovementMode::Ordinary, false})
             .allowed,
        "Towed gun used boosted remaining movement without its partner");
  check(
      !validateRoute(
           s, {"second", zoneNumbers(s, {"b", "c"}), MovementMode::Ordinary, false, Id("gun")})
           .allowed,
      "Gun changed towing partner during same turn");
  rules.apply(s, offeredTow(rules, s, "motor", "gun", {"b", "c"}));
  check(s.units.at("gun").movementRemaining == 0 &&
            s.units.at("motor").movementRemaining == 0,
        "Segmented tow gained additional movement");
}
void towingRespectsTerrainAndCommitments() {
  Puzzle p;
  p.link("a", "b", {{"border_terrain", str("mountain")}});
  p.link("b", "c");
  auto s = p.state();
  unit(s, "motor", "a", "motorized_infantry");
  unit(s, "gun", "a", "advanced_artillery");
  check(
      !validateRoute(
           s,
           {"motor", zoneNumbers(s, {"a", "b", "c"}), MovementMode::Ordinary, false, Id("gun")})
           .allowed,
      "Towing crossed terrain that ends movement");
  MovementRules rules;
  rules.apply(s, offeredTow(rules, s, "motor", "gun", {"a", "b"}));
  check(s.units.at("gun").movementRemaining == 0 &&
            s.units.at("motor").movementRemaining == 0,
        "Terrain did not exhaust both tow partners");
  for (const auto commitment :
       {mark::attrition, mark::repair, mark::transport_unloaded}) {
    auto t = p.state();
    unit(t, "motor", "a", "motorized_infantry");
    unit(t, "gun", "a", "artillery");
    t.units.at("gun").commitments.insert(commitment);
    check(
        !validateRoute(
             t, {"motor", zoneNumbers(t, {"a", "b"}), MovementMode::Ordinary, false, Id("gun")})
             .allowed,
        "Towing bypassed committed artillery restriction");
  }
}
void combatTowingRegistersBothApproachesAndReplays() {
  Puzzle p;
  p.link("a", "b");
  p.link("b", "enemy", {{"river_crossing", V(true)}});
  auto s = p.state(Phase::CombatMovement);
  unit(s, "motor", "a", "motorized_infantry");
  unit(s, "gun", "a", "advanced_artillery");
  auto rules = std::make_shared<MovementRules>();
  Engine e(s, rules, 9);
  const auto checkpoint = e.serialize();
  e.step(offeredTow(*rules, e.state(), "motor", "gun", {"a", "b", "enemy"}));
  check(e.state().battles.size() == 1,
        "Combat tow did not register one combined attack");
  const auto &b = e.state().battles.begin()->second;
  check(b.attackers == std::vector<Id>({"motor", "gun"}) &&
            b.data.require("origins").require("motor").asString() == "b" &&
            b.data.require("origins").require("gun").asString() == "b",
        "Towed contingent lost actual approach origins");
  check(e.state().units.at("gun").commitments.contains(mark::combat_move),
        "Towed gun was not committed to combat movement");
  auto replay =
      Engine::replay(s.definition, rules, checkpoint, e.state().history);
  check(replay.exactReplayIdentity() == e.exactReplayIdentity(),
        "Paired combat towing failed exact replay");
}
std::vector<std::vector<Id>> offeredPaths(const MovementRules &rules, const State &s, const Id &id) {
  std::vector<std::vector<Id>> out;
  for (const auto &a : rules.actions(s))
    if (a.kind == "movement_route" && a.parameters.require("unit").asString() == id) {
      std::vector<Id> path;
      for (const auto &x : a.parameters.require("path").asArray())
        path.push_back(x.asString());
      out.push_back(std::move(path));
    }
  std::sort(out.begin(), out.end());
  return out;
}
// RB 9.1: Combat Movement declares combats. A land move into the mover's own
// or friendly land waits for Noncombat Movement.
void combatMovementOnlyStartsCombats() {
  Puzzle p;
  p.link("a", "b");
  p.link("b", "enemy");
  p.link("a", "c");
  MovementRules rules;
  auto s = p.state(Phase::CombatMovement);
  unit(s, "armor", "a", "light_armor", "japan", 2);
  check(offeredPaths(rules, s, "armor") == std::vector<std::vector<Id>>{{"a", "b", "enemy"}},
        "Combat Movement offered a move that starts no combat, or lost an attack through friendly land");
  Action reposition;
  reposition.id = "reposition";
  reposition.kind = "movement_route";
  reposition.nation = reposition.player = "japan";
  reposition.parameters = V(O{{"unit", str("armor")}, {"path", V(A{str("a"), str("b")})},
                              {"mode", V(toString(MovementMode::Ordinary))}, {"combat", V(true)}});
  const auto before = canonicalJson(s.toJson());
  rejects([&] { rules.apply(s, reposition); }, "A Combat Movement move into friendly land was applied");
  check(canonicalJson(s.toJson()) == before, "A refused Combat Movement move changed the state");
  auto later = p.state(Phase::NonCombatMovement);
  unit(later, "armor", "a", "light_armor", "japan", 2);
  const auto moves = offeredPaths(rules, later, "armor");
  check(std::find(moves.begin(), moves.end(), std::vector<Id>{"a", "b"}) != moves.end() &&
            std::find(moves.begin(), moves.end(), std::vector<Id>{"a", "c"}) != moves.end(),
        "Noncombat Movement lost a repositioning move");
}
// RB 4.6 and 11.1: land a minor's alignment handed over this turn may be
// entered outside combat at once; land captured this turn may not.
void alignedLandOpensAtOnce() {
  Puzzle p;
  p.land("w", "warlord_suiyuan");
  p.link("a", "w");
  MovementRules rules;
  const auto enters = [&](const State &s) {
    const auto paths = offeredPaths(rules, s, "infantry");
    return std::find(paths.begin(), paths.end(), std::vector<Id>{"a", "w"}) != paths.end();
  };
  auto before = p.state(Phase::NonCombatMovement);
  unit(before, "infantry", "a");
  unit(before, "fighter", "a", "fighter");
  check(!enters(before) && !airLandingAvailable(before, "fighter", "w"),
        "Noncombat Movement entered a warlord's land");
  auto aligned = before.clone();
  incorporateNation(aligned, nationNumber(aligned, "warlord_suiyuan"), nationNumber(aligned, "japan"));
  check(enters(aligned) && airLandingAvailable(aligned, "fighter", "w"),
        "Land that joined Japan this turn could not be entered or landed on");
  auto captured = before.clone();
  changePossession(captured, zoneNumber(captured, "w"), nationNumber(captured, "japan"), PossessionCause::Capture, nationNumber(captured, "japan"));
  check(!enters(captured) && !airLandingAvailable(captured, "fighter", "w"),
        "Land captured this turn was entered or landed on");
  auto joinedThenCaptured = before.clone();
  incorporateNation(joinedThenCaptured, nationNumber(joinedThenCaptured, "warlord_suiyuan"), nationNumber(joinedThenCaptured, "kmt"));
  changePossession(joinedThenCaptured, zoneNumber(joinedThenCaptured, "w"), nationNumber(joinedThenCaptured, "japan"), PossessionCause::Capture, nationNumber(joinedThenCaptured, "japan"));
  check(!enters(joinedThenCaptured) && !airLandingAvailable(joinedThenCaptured, "fighter", "w"),
        "Land captured after aligning this turn was entered or landed on");
}
void lendLeaseDestinationException() {
  Puzzle p;
  p.sea("s0");
  p.link("a", "b", {{"railway_connection", V(true)}});
  auto s = p.state();
  s.nations.at(nationNumber(s, "japan")).atWarWith.clear();
  s.nations.at(nationNumber(s, "kmt")).atWarWith.clear();
  port(s, "source", "b", {"s0"});
  port(s, "recipient", "enemy", {"s0"});
  check(!inSupply(s, nationNumber(s, "japan"), zoneNumber(s, "enemy")),
        "Ordinary supply gained neutral recipient facility permission");
  check(lendLeaseSupplyRoute(s, nationNumber(s, "japan"), nationNumber(s, "kmt"), zoneNumber(s, "enemy")).connected,
        "Lend-lease final-recipient facility exception missing");
  check(!lendLeaseSupplyRoute(s, nationNumber(s, "japan"), nationNumber(s, "kmt"), zoneNumber(s, "enemy"), true).connected,
        "Naval lend-lease traveled over inland rail");
  port(s, "home_port", "a", {"s0"});
  check(lendLeaseSupplyRoute(s, nationNumber(s, "japan"), nationNumber(s, "kmt"), zoneNumber(s, "enemy"), true).connected,
        "Naval lend-lease could not leave Home Country port");
}
} // namespace
// A rail move to a zone the same unit reaches by an ordinary move would only
// spend rail capacity and end the unit's movement, so it is not offered (user
// decision, 5 November 2026). Rail moves beyond ordinary reach stay.
void railOnlyBeyondOrdinaryReach() {
  Puzzle p;
  p.link("a", "b", {{"railway_connection", V(true)}});
  p.link("b", "c", {{"railway_connection", V(true)}});
  p.link("c", "d", {{"railway_connection", V(true)}});
  auto s = p.state();
  for (const auto &[id, from, to] :
       std::vector<std::tuple<Id, Id, Id>>{{"ab", "a", "b"}, {"bc", "b", "c"}, {"cd", "c", "d"}})
    s.rails[id] = {id, zoneNumber(s, from), zoneNumber(s, to), {}};
  unit(s, "slow", "a", "infantry", "japan", 1);
  unit(s, "fast", "a", "infantry", "japan", 2);
  MovementRules rules;
  const auto railTo = [&](const Id &unitId) {
    std::set<Id> ends;
    for (const auto &a : rules.actions(s))
      if (a.kind == "movement_route" &&
          a.parameters.require("unit").asString() == unitId &&
          a.parameters.require("mode").asString() == "strategic_rail")
        ends.insert(a.parameters.require("path").asArray().back().asString());
    return ends;
  };
  offered(rules, s, "slow", {"a", "b"}, MovementMode::Ordinary);
  check(railTo("slow") == std::set<Id>{"c", "d"},
        "Rail offered within ordinary reach, or not past it");
  offered(rules, s, "fast", {"a", "b", "c"}, MovementMode::Ordinary);
  check(railTo("fast") == std::set<Id>{"d"},
        "Rail offered within a two-move unit's ordinary reach");
  rules.apply(s, offered(rules, s, "slow", {"a", "b", "c"}, MovementMode::StrategicRail));
  check(s.units.at("slow").zone == zoneNumber(s, "c"), "Offered rail move did not apply");
}
int main() {
  try {
    for (const auto &[name, fn] :
         std::vector<std::pair<std::string, std::function<void()>>>{
             {"directional terrain", directionalTerrain},
             {"unevolved China stays home", unevolvedChinaStaysHome},
             {"hostile stops and origins", hostileStopsAndOrigins},
             {"rail gauge damage capacity", railGaugeDamageCapacity},
             {"printed rail through marshes", printedRailAcrossMarshes},
             {"immobile rail possession timing",
              immobileRailAndContinuousPossession},
             {"river banks and roads", riverBanksAndImpassableRoads},
             {"range refresh shared ports", seaRangeRefreshAndSharedPorts},
             {"no second sea leg", noSecondSeaLeg},
             {"surface blockade", blockadeSurfaceOnly},
             {"narrow crossings", narrowCrossings},
             {"source overlay closed boundary", sourceOverlayAndClosedBoundary},
             {"cargo withdrawal", cargoAndWithdrawal},
             {"gift executable loading", giftWithdrawalRequiresExecutableSharedLoading},
             {"gift shared reservations", pendingGiftsShareTheSameTransportCapacity},
             {"gift withdrawals keep transport places", giftWithdrawalsKeepEachOthersTransportPlaces},
             {"paired blitz", pairedBlitz},
             {"factory relocation", factoryRelocation},
             {"paired towing", pairedTowingMovesWithoutChangingCatalogStats},
             {"segmented towing", segmentedTowBudgetAndOneToOnePairing},
             {"tow terrain/commitments", towingRespectsTerrainAndCommitments},
             {"combat tow/replay",
              combatTowingRegistersBothApproachesAndReplays},
             {"lend-lease destination exception",
              lendLeaseDestinationException},
             {"combat movement only starts combats", combatMovementOnlyStartsCombats},
             {"aligned land opens at once", alignedLandOpensAtOnce},
             {"rail only beyond ordinary reach", railOnlyBeyondOrdinaryReach}}) {
      fn();
      std::cout << "PASS " << name << '\n';
    }
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
