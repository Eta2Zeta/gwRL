#include "game/air.hpp"
#include "game/catalog.hpp"
#include "game/economy.hpp"
#include "game/land_combat.hpp"
#include "game/movement.hpp"
#include "game/naval.hpp"
#include "game/politics.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <optional>
#include <set>
#include <stdexcept>

namespace {
using namespace game::campaign;
using V = game::json::Value;
const Id p14 = "sea_p14", p16 = "sea_p16", tokyo = "land_jap_tokyo",
         honshu = "land_jap_honshu", shantung = "land_china_shantung",
         beiping = "land_china_beiping";
void check(bool value, const std::string &message) {
  if (!value)
    throw std::runtime_error(message);
}
State fixture(Phase phase = Phase::CombatMovement) {
  static const auto base =
      loadScenario(std::filesystem::path(GWRL_SOURCE_DIR) /
                   "game_content/scenarios/japan_china_1936");
  auto s = base.clone();
  s.units.clear();
  s.facilities.clear();
  s.construction.clear();
  s.repairs.clear();
  s.clock.nationIndex = 2;
  s.clock.playerTurnSerial = 2;
  s.clock.phase = phase;
  s.completedTurns[nationNumber(s, "ccp")] = s.completedTurns[nationNumber(s, "mongolia")] = 1;
  s.nations.at(nationNumber(s, "japan")).atWarWith.insert(nationNumber(s, "kmt"));
  s.nations.at(nationNumber(s, "kmt")).atWarWith.insert(nationNumber(s, "japan"));
  s.territories.at(zoneNumber(s, shantung)).possessor = nationNumber(s, "kmt");
  s.territories.at(zoneNumber(s, beiping)).possessor = nationNumber(s, "japan");
  s.captureTurnStart();
  return s;
}
void add(State &s, const Id &id, const Id &type, const Id &owner,
         const Id &zone) {
  UnitState u;
  u.id = id;
  u.type = unitTypeNumber(s, type);
  u.owner = nationNumber(s, owner);
  u.zone = u.turnOrigin = zoneNumber(s, zone);
  u.movementAllowance = u.movementRemaining =
      s.definition->catalog->stats(unitTypeNumber(s, type), 0, catalogContext(s, nationNumber(s, owner), zoneNumber(s, zone)))
          .movement;
  s.units.emplace(id, std::move(u));
}
std::shared_ptr<const Rules> rules() {
  return std::make_shared<NavalRules>(std::make_shared<PoliticsRules>(
      std::make_shared<MovementRules>(std::make_shared<LandCombatRules>(
          std::make_shared<AirRules>(std::make_shared<EconomyRules>())))));
}
Action select(
    Engine &e, const Id &kind,
    std::function<bool(const Action &)> predicate = [](const Action &) {
      return true;
    }) {
  for (const auto &a : e.legalActions())
    if (a.kind == kind && predicate(a))
      return a;
  throw std::runtime_error("Missing operation action: " + kind);
}
void choose(
    Engine &e, const Id &kind,
    std::function<bool(const Action &)> predicate = [](const Action &) {
      return true;
    }) {
  e.step(select(e, kind, std::move(predicate)));
}
bool offered(Engine &e, const Id &kind) {
  const auto actions = e.legalActions();
  return std::any_of(actions.begin(), actions.end(),
                     [&](const Action &a) { return a.kind == kind; });
}
void finishBattles(Engine &e) {
  for (int step = 0; step < 200 && !e.state().battles.empty(); ++step) {
    if (e.state().chance) {
      e.resolveChance();
      continue;
    }
    const auto actions = e.legalActions();
    check(!actions.empty(), "Naval operation stalled");
    const std::vector<Id> priorities = {"politics_keep_capture",
                                        "air_decline_scramble",
                                        "air_ground",
                                        "naval_finish_shore_selection",
                                        "land_begin_battle",
                                        "land_progress_battle",
                                        "naval_finish_battle"};
    auto chosen = actions.begin();
    for (const auto &kind : priorities) {
      const auto found =
          std::find_if(actions.begin(), actions.end(),
                       [&](const Action &a) { return a.kind == kind; });
      if (found != actions.end()) {
        chosen = found;
        break;
      }
    }
    e.step(*chosen);
  }
  check(e.state().battles.empty(), "Battle did not finish within bound");
}
void uncontestedAssaultAndReplay() {
  auto s = fixture();
  add(s, "transport", "naval_transport", "japan", p14);
  add(s, "infantry", "infantry", "japan", p14);
  attachCargo(s, "transport", "infantry");
  Engine e(s, rules(), 2);
  e.setDiceTapeForTesting(std::vector<int>(80, 1));
  const auto checkpoint = e.serialize();
  choose(e, "naval_declare_assault", [](const Action &a) {
    return a.parameters.require("zone").asString() == shantung;
  });
  check(!offered(e, "naval_declare_assault"),
        "Same cargo can declare assault twice");
  check(e.state().units.at("infantry").carriedBy == "transport",
        "Cargo unloaded before assault resolution");
  choose(e, "end_phase");
  choose(e, "naval_begin_assault");
  finishBattles(e);
  check(isNation(e.state(), e.state().territories.at(zoneNumber(e.state(), shantung)).possessor, "japan") &&
            e.state().units.at("infantry").zone == zoneNumber(e.state(), shantung) &&
            !e.state().units.at("infantry").carriedBy,
        "Uncontested assault did not land and capture");
  check(e.state().units.at("transport").movementRemaining == 0,
        "Unloading transport retained movement");
  check(Engine::replay(s.definition, rules(), checkpoint, e.state().history)
                .exactReplayIdentity() == e.exactReplayIdentity(),
        "Amphibious assault replay differs");
}
void unevolvedChinaLandsOnlyInChina() {
  // RB 14.3.1: until it evolves, KMT attacks only within Chinese Home
  // Country, so from P14 it may land on Japanese-held Beiping but not Korea.
  auto s = fixture();
  s.clock.nationIndex = 3;
  s.completedTurns[nationNumber(s, "japan")] = 1;
  s.territories.at(zoneNumber(s, "land_korea")).possessor = nationNumber(s, "japan");
  s.captureTurnStart();
  add(s, "t", "naval_transport", "kmt", p14);
  add(s, "i", "infantry", "kmt", p14);
  attachCargo(s, "t", "i");
  const auto targets = [](const State &state) {
    Engine e(state, rules());
    std::set<Id> zones;
    for (const auto &a : e.legalActions())
      if (a.kind == "naval_declare_assault")
        zones.insert(a.parameters.require("zone").asString());
    return zones;
  };
  const auto minor = targets(s);
  check(minor.contains(beiping) && !minor.contains("land_korea"),
        "Unevolved KMT could land outside Chinese Home Country");
  s.nations.at(nationNumber(s, "kmt")).powerStatus = "major";
  check(targets(s).contains("land_korea"), "Evolved KMT could not land on Korea");
}
void seaMustBeClearedBeforeAssault() {
  auto s = fixture();
  add(s, "t", "naval_transport", "japan", p14);
  add(s, "i", "infantry", "japan", p14);
  add(s, "enemy", "destroyer", "kmt", p14);
  attachCargo(s, "t", "i");
  Engine e(s, rules());
  check(!offered(e, "naval_declare_assault"),
        "Blocked sea offered an impossible assault declaration");
  choose(e, "end_phase");
  check(!offered(e, "naval_begin_assault") && offered(e, "end_phase"),
        "Blocked assault left unresolved preparation trapping the Combat phase");
  auto cleared = s.clone();
  removePoliticalUnits(cleared, {"enemy"});
  Engine eligible(cleared, rules());
  check(offered(eligible, "naval_declare_assault"),
        "Cleared launching sea did not allow an amphibious assault");
}
void waitingArmorRemainsAboardUntilFoothold() {
  auto s = fixture();
  add(s, "t", "naval_transport", "japan", p14);
  add(s, "i", "infantry", "japan", p14);
  add(s, "armor", "light_armor", "japan", p14);
  add(s, "defender", "infantry", "kmt", shantung);
  attachCargo(s, "t", "i");
  attachCargo(s, "t", "armor");
  Engine e(s, rules());
  for (const auto &cargo : {Id("i"), Id("armor")})
    choose(e, "naval_declare_assault", [&](const Action &a) {
      return a.parameters.require("zone").asString() == shantung &&
             a.parameters.require("cargo").asString() == cargo;
    });
  choose(e, "end_phase");
  choose(e, "naval_begin_assault");
  choose(e, "naval_finish_shore_selection");
  check(e.state().units.at("armor").carriedBy == "t" &&
            e.state().units.at("i").zone == zoneNumber(e.state(), shantung),
        "Second-wave armor entered first combat round");
  auto probe = e.state().clone();
  const auto battle = probe.battles.begin()->first;
  removePoliticalUnits(probe, {"i"});
  releaseAmphibiousReserves(probe, battle);
  check(probe.units.at("armor").carriedBy == "t",
        "Lost first wave destroyed or unloaded waiting cargo");
  auto foothold = e.state().clone();
  releaseAmphibiousReserves(foothold, battle);
  check(!foothold.units.at("armor").carriedBy &&
            foothold.units.at("armor").zone == zoneNumber(foothold, shantung),
        "Surviving first wave did not release armor");
}
void waitingArmorFollowsTheArmyNotAnAttritionAttack() {
  // Armor from an ordinary transport lands once the army has a foothold; an
  // attrition attack on the zone is a combat apart (RB 10.5.3).
  auto s = fixture();
  const Id hopeh = "land_china_hopeh";
  s.territories.at(zoneNumber(s, hopeh)).possessor = nationNumber(s, "japan");
  add(s, "t", "naval_transport", "japan", p14);
  add(s, "armor", "light_armor", "japan", p14);
  attachCargo(s, "t", "armor");
  add(s, "guns", "advanced_artillery", "japan", hopeh);
  add(s, "army", "infantry", "japan", hopeh);
  add(s, "defender", "infantry", "kmt", shantung);
  s.captureTurnStart();
  Engine e(s, rules());
  choose(e, "land_declare_attrition", [](const Action &a) {
    return a.parameters.require("zone").asString() == shantung;
  });
  choose(e, "movement_route", [](const Action &a) {
    return a.parameters.require("unit").asString() == "army" &&
           a.parameters.require("path").asArray().back().asString() == shantung;
  });
  choose(e, "naval_declare_assault", [](const Action &a) {
    return a.parameters.require("zone").asString() == shantung;
  });
  choose(e, "end_phase");
  choose(e, "naval_begin_assault");
  if (offered(e, "naval_finish_shore_selection"))
    choose(e, "naval_finish_shore_selection");
  int landBattles = 0;
  for (const auto &[id, b] : e.state().battles) {
    const auto *waiting = b.data.find("amphibious_waiting");
    const bool attrition = b.flags.contains(mark::attrition);
    landBattles += !attrition;
    check((waiting && !waiting->asArray().empty()) == !attrition,
          "Waiting armor was put with the attrition attack, or with no battle");
  }
  check(landBattles == 1 && e.state().battles.size() == 2,
        "The attrition attack and the army's attack are not two battles");
}
void shoreBombardmentAndCoastalFirstStrike() {
  auto s = fixture();
  add(s, "t", "naval_transport", "japan", p14);
  add(s, "i", "infantry", "japan", p14);
  add(s, "bb", "battleship", "japan", p14);
  add(s, "defender", "infantry", "kmt", shantung);
  attachCargo(s, "t", "i");
  s.facilities.insert_or_assign("coast", {
      "coast", facilityTypeNumber(s, "coastal_artillery"), zoneNumber(s, shantung), 0, {{MarkKey(mark::border, p14), 1}}});
  Engine e(s, rules());
  e.setDiceTapeForTesting({1, 12, 12});
  choose(e, "naval_declare_assault", [](const Action &a) {
    return a.parameters.require("zone").asString() == shantung;
  });
  choose(e, "end_phase");
  choose(e, "naval_begin_assault");
  choose(e, "naval_select_bombardment");
  choose(e, "naval_finish_shore_selection");
  check(e.state().chance && e.state().chance->dice.size() == 3,
        "Shore/coastal shot count incorrect");
  e.resolveChance();
  choose(e, "naval_shore_casualty");
  check(!e.state().units.contains("defender") &&
            e.state().units.at("i").zone == zoneNumber(e.state(), shantung),
        "Shore first-strike casualty survived into land combat");
  check(e.state().units.at("bb").commitments.contains(mark::shore_bombardment),
        "Bombardment usage missing");
}
void berthLocksMovementAndKeepsCargo() {
  auto s = fixture(Phase::NonCombatMovement);
  add(s, "t", "naval_transport", "japan", p16);
  add(s, "i", "infantry", "japan", p16);
  attachCargo(s, "t", "i");
  s.facilities.insert_or_assign("port", {
      "port", facilityTypeNumber(s, "major_port"), zoneNumber(s, tokyo), 0, {{MarkKey(mark::border, p16), 1}}});
  Engine e(s, rules());
  choose(e, "naval_enter_port", [](const Action &a) {
    return !a.parameters.require("unload").asBool();
  });
  check(e.state().units.at("t").zone == zoneNumber(e.state(), tokyo) &&
            e.state().units.at("i").zone == zoneNumber(e.state(), tokyo) &&
            e.state().units.at("i").carriedBy == "t",
        "Berthing broke cargo location");
  check(!offered(e, "naval_start_move"),
        "Movement offered after end-of-movement berthing");
}
void capturedShipRollPreservesDamage() {
  auto s = fixture(Phase::PlaceUnits);
  add(s, "bb", "battleship", "kmt", beiping);
  s.units.at("bb").damage = 1;
  s.units.at("bb").gameFlags[MarkKey(mark::in_port, "port")] = 1;
  s.units.at("bb").gameFlags[mark::skeleton_crew] = 1;
  s.units.at("bb").gameFlags[mark::skeleton_crew_until_own_turn] = 1;
  s.facilities.insert_or_assign("port", {"port", facilityTypeNumber(s, "major_port"), zoneNumber(s, beiping), 0, {}});
  resolveCapturedPorts(s, zoneNumber(s, beiping), nationNumber(s, "japan"));
  Engine e(s, rules());
  e.setDiceTapeForTesting({10});
  choose(e, "naval_roll_capture");
  e.resolveChance();
  check(e.state().units.at("bb").owner == nationNumber(e.state(), "japan") &&
            e.state().units.at("bb").damage == 1,
        "Capture failed to preserve damaged ship state");
  check(e.state().units.at("bb").gameFlags.at(mark::skeleton_crew_until_own_turn) ==
            navalCompletedTurns(e.state(), nationNumber(s, "japan")) + 2,
        "Captured skeleton crew did not retain the next full own-turn lock");
  auto loss = s.clone();
  Engine scuttle(loss, rules());
  scuttle.setDiceTapeForTesting({9});
  choose(scuttle, "naval_roll_capture");
  scuttle.resolveChance();
  check(!scuttle.state().units.contains("bb"), "Scuttle boundary wrong");
}
void portUnloadAlternativeNeedsOwnedCargo() {
  for (const bool ownCargo : {false, true}) {
    auto s = fixture(Phase::NonCombatMovement);
    ensureDadao(s);
    add(s, "transport", "naval_transport", "japan", p16);
    add(s, "foreign", "infantry", "dadao", p16);
    attachCargo(s, "transport", "foreign");
    if (ownCargo) {
      add(s, "own", "infantry", "japan", p16);
      attachCargo(s, "transport", "own");
    }
    s.facilities.insert_or_assign("home_port", {
        "home_port", facilityTypeNumber(s, "major_port"), zoneNumber(s, tokyo), 0, {{MarkKey(mark::border, p16), 1}}});
    Engine engine(s, rules(), 57);
    int choices = 0;
    bool unload = false;
    for (const auto &a : engine.legalActions())
      if (a.kind == "naval_enter_port" &&
          a.parameters.require("unit").asString() == "transport" &&
          a.parameters.require("facility").asString() == "home_port") {
        ++choices;
        unload |= a.parameters.require("unload").asBool();
      }
    check(choices == (ownCargo ? 2 : 1) && unload == ownCargo,
          "Port entry offers a duplicate foreign-only unload or loses owned unloading");
    if (ownCargo) {
      choose(engine, "naval_enter_port", [](const Action &a) {
        return a.parameters.require("facility").asString() == "home_port" &&
               a.parameters.require("unload").asBool();
      });
      check(!engine.state().units.at("own").carriedBy &&
                engine.state().units.at("foreign").carriedBy == "transport",
            "Port unload changed allied cargo or failed to unload owned cargo");
    }
  }
}
void temporaryCrewAndSkeletonRestriction() {
  auto s = fixture(Phase::Combat);
  add(s, "cruiser", "heavy_cruiser", "kmt", shantung);
  s.units.at("cruiser").gameFlags[MarkKey(mark::in_port, "port")] = 1;
  s.facilities.insert_or_assign("port", {"port", facilityTypeNumber(s, "major_port"), zoneNumber(s, shantung), 0, {}});
  add(s, "attacker", "infantry", "japan", shantung);
  const auto b = registerLandBattle(s, zoneNumber(s, shantung), nationNumber(s, "japan"), {"attacker"},
                                    {{"attacker", zoneNumber(s, beiping)}});
  preparePortLandDefence(s, b);
  int crews = 0;
  for (const auto &[id, u] : s.units)
    if (u.gameFlags.contains(MarkKey(mark::ship_crew, "cruiser")))
      ++crews;
  check(crews == 1 && s.battles.at(b).defenders.size() == 1,
        "Port ship fought as naval unit or supplied wrong crew");
  preparePortLandDefence(s, b);
  check(s.battles.at(b).defenders.size() == 1, "Ship crew created twice");
}
void amphibiousDoubleCasualtiesAndExemptions() {
  for (const auto &mode : {Id("ordinary"), Id("marine"), Id("doctrine")}) {
    auto s = fixture(Phase::Combat);
    add(s, "first", mode == "marine" ? "marine" : "infantry", "japan",
        shantung);
    add(s, "second", "infantry", "japan", shantung);
    add(s, "defender", "infantry", "kmt", shantung);
    for (const auto &id : {Id("first"), Id("second")})
      s.units.at(id).commitments.insert(mark::amphibious_assault);
    if (mode == "doctrine")
      s.nations.at(nationNumber(s, "japan")).technologyStages[technologyNumber(s, "amphibious_doctrine")] = 4;
    registerLandBattle(s, zoneNumber(s, shantung), nationNumber(s, "japan"), {"first", "second"},
                       {{"first", zoneNumber(s, p14)}, {"second", zoneNumber(s, p14)}});
    Engine e(s, rules());
    e.setDiceTapeForTesting({12, 12, 1});
    choose(e, "land_begin_battle");
    check(e.state().chance && e.state().chance->dice.size() == 2,
          "First assault attack volley incorrect");
    e.resolveChance();
    e.resolveChance();
    choose(e, "land_take_casualty", [](const Action &a) {
      return a.parameters.require("unit").asString() == "first";
    });
    if (mode == "ordinary") {
      check(!e.state().decisions.empty() &&
                e.state().decisions.back().kind == "land_casualty",
            "One defending hit did not require second amphibious casualty");
      choose(e, "land_take_casualty");
      check(!e.state().units.contains("first") &&
                !e.state().units.contains("second"),
            "Double casualty did not remove both first-wave infantry");
    } else {
      check(!e.state().units.contains("first") &&
                e.state().units.contains("second"),
            "Marine or doctrine infantry did not retain single-casualty "
            "exemption");
    }
  }
}
void damagedPortEvacuationSuspendsAndResumesBombing() {
  auto s = fixture();
  add(s, "bomber", "medium_bomber", "japan", beiping);
  add(s, "cruiser", "heavy_cruiser", "kmt", shantung);
  s.units.at("cruiser").gameFlags[MarkKey(mark::in_port, "port")] = 1;
  s.facilities.insert_or_assign("port", {
      "port", facilityTypeNumber(s, "major_port"), zoneNumber(s, shantung), 0, {{MarkKey(mark::border, p14), 1}}});
  Engine e(s, rules());
  e.setDiceTapeForTesting({1, 12});
  const auto checkpoint = e.serialize();
  choose(e, "air_bomb", [](const Action &a) {
    return a.parameters.require("target").asString() == "port";
  });
  choose(e, "end_phase");
  choose(e, "air_begin_bombing");
  e.resolveChance();
  check(!e.state().chance &&
            e.state().decisions.back().kind == "naval_port_evacuation" &&
            e.state().decisionPlayer() == "allies",
        "Evacuation was delayed past AA or assigned to bomber policy");
  choose(e, "naval_evacuate_port");
  check(e.state().units.at("cruiser").zone == zoneNumber(e.state(), p14),
        "Evacuating ship stayed in damaged port");
  choose(e, "air_resume_bombing");
  finishBattles(e);
  check(Engine::replay(s.definition, rules(), checkpoint, e.state().history)
                .exactReplayIdentity() == e.exactReplayIdentity(),
        "Port evacuation interrupted bombing replay");
}
void thirdPartyEvacuationUsesFleetRolesAndPreservesBombing() {
  auto s = fixture();
  add(s, "bomber", "medium_bomber", "japan", beiping);
  for (const auto &id : {Id("cruiser_a"), Id("cruiser_b"), Id("waiting")}) {
    add(s, id, "heavy_cruiser", "kmt", shantung);
    s.units.at(id).gameFlags[MarkKey(mark::in_port, "port")] = 1;
  }
  add(s, "transport", "naval_transport", "kmt", shantung);
  s.units.at("transport").gameFlags[MarkKey(mark::in_port, "port")] = 1;
  add(s, "cargo", "infantry", "kmt", shantung);
  attachCargo(s, "transport", "cargo");
  for (const auto &id : {Id("destroyer_a"), Id("destroyer_b")})
    add(s, id, "destroyer", "ccp", p14);
  add(s, "enemy_transport", "naval_transport", "ccp", p14);
  add(s, "enemy_cargo", "infantry", "ccp", p14);
  attachCargo(s, "enemy_transport", "enemy_cargo");
  s.facilities.insert_or_assign("port", {
      "port", facilityTypeNumber(s, "major_port"), zoneNumber(s, shantung), 0, {{MarkKey(mark::border, p14), 1}}});
  s.nations.at(nationNumber(s, "ccp")).atWarWith.insert(nationNumber(s, "kmt"));
  s.nations.at(nationNumber(s, "kmt")).atWarWith.insert(nationNumber(s, "ccp"));
  Engine e(s, rules());
  // Bombing damage, two shots from the outside destroyers, the evacuating
  // cruisers' return fire, round two, the last unopposed transport, then AA.
  e.setDiceTapeForTesting({1, 1, 12, 1, 12, 12, 1, 1, 12});
  const auto checkpoint = e.serialize();
  choose(e, "air_bomb", [](const Action &a) {
    return a.parameters.require("target").asString() == "port";
  });
  choose(e, "end_phase");
  choose(e, "air_begin_bombing");
  e.resolveChance();
  const auto clock = canonicalJson(e.state().toJson(false).require("clock"));
  const auto completed = e.state().completedTurns;
  for (const auto &id : {Id("cruiser_a"), Id("cruiser_b")}) {
    choose(e, "naval_evacuate_port", [&](const Action &a) {
      return a.parameters.require("unit").asString() == id;
    });
    check(!e.state().chance && e.state().decisionPlayer() == "allies" &&
              e.state().units.at(id).zone == zoneNumber(e.state(), shantung),
          "Fleet fought before the defender finished selecting its evacuation");
  }
  choose(e, "naval_evacuate_port", [](const Action &a) {
    return a.parameters.require("unit").asString() == "transport";
  });
  check(e.state().chance && e.state().chance->nation == "ccp" &&
            e.state().chance->dice.size() == 2,
        "Outside fleet did not make the first attacking volley together");
  const auto battle = e.state().chance->continuation;
  const auto &b = e.state().battles.at(battle);
  check(b.attacker == nationNumber(e.state(), "ccp") && b.defender == nationNumber(e.state(), "kmt") && b.attackers.size() == 3 &&
            b.defenders.size() == 3 &&
            b.data.require("naval_entry_origins").asArray().empty(),
        "Third-party evacuation roles, full enemy fleet, or port origin wrong");
  check(e.state().units.at("cargo").zone == zoneNumber(e.state(), p14) &&
            e.state().units.at("cargo").carriedBy == "transport" &&
            e.state().units.at("waiting").zone == zoneNumber(e.state(), shantung),
        "Three-ship limit or linked evacuation cargo wrong");
  check(!offered(e, "air_resume_bombing") && e.legalInterrupts().empty(),
        "Unrelated calendar activity escaped the immediate naval battle");
  e.resolveChance();
  check(e.state().decisionPlayer() == "allies",
        "Evacuating defender casualty belonged to the active Japan policy");
  choose(e, "naval_take_casualty", [](const Action &a) {
    return a.parameters.require("unit").asString() == "cruiser_a";
  });
  check(e.state().chance && e.state().chance->dice.size() == 2,
        "Selected defending casualty lost its return shot");
  e.resolveChance();
  check(e.state().decisionPlayer() == "comintern",
        "Third-party attacker casualty belonged to the active Japan policy");
  choose(e, "naval_take_casualty", [](const Action &a) {
    return a.parameters.require("unit").asString() == "destroyer_a";
  });
  check(e.state().chance &&
            e.state().battles.at(battle).data.require("round").asInt() == 2 &&
            !offered(e, "naval_retreat_begin"),
        "Port evacuation invented an adjacent retreat sea or a one-round cap");
  e.resolveChance();
  e.resolveChance();
  choose(e, "naval_take_casualty", [](const Action &a) {
    return a.parameters.require("unit").asString() == "destroyer_b";
  });
  e.resolveChance();
  choose(e, "naval_take_casualty");
  check(
      !e.state().units.contains("enemy_transport") &&
          !e.state().units.contains("enemy_cargo") &&
          e.state().units.contains("cargo"),
      "Enemy transport did not join the required combat or lost cargo wrongly");
  const auto cleanup = e.legalActions();
  check(cleanup.size() == 1 && cleanup.front().kind == "naval_finish_battle",
        "Bombing resumed before mandatory naval cleanup");
  choose(e, "naval_finish_battle");
  check(!offered(e, "naval_evacuate_port") && offered(e, "air_resume_bombing"),
        "Three completed escape choices restarted evacuation or lost bombing");
  choose(e, "air_resume_bombing");
  finishBattles(e);
  check(e.state().currentNationName() == "japan" &&
            canonicalJson(e.state().toJson(false).require("clock")) == clock &&
            e.state().completedTurns == completed,
        "Third-party combat advanced the active calendar or national turn");
  check(Engine::replay(s.definition, rules(), checkpoint, e.state().history)
                .exactReplayIdentity() == e.exactReplayIdentity(),
        "Third-party evacuation/bombing exact replay differs");
}
void activeEnemyAttacksEvacuationAndSelectionMayStop() {
  auto s = fixture(Phase::Combat);
  for (const auto &id : {Id("cruiser"), Id("waiting")}) {
    add(s, id, "heavy_cruiser", "kmt", shantung);
    s.units.at(id).gameFlags[MarkKey(mark::in_port, "port")] = 1;
  }
  add(s, "active_enemy", "destroyer", "japan", p14);
  add(s, "neutral", "destroyer", "mongolia", p14);
  s.nations.at(nationNumber(s, "mongolia")).atWarWith.erase(nationNumber(s, "kmt"));
  s.nations.at(nationNumber(s, "kmt")).atWarWith.erase(nationNumber(s, "mongolia"));
  s.facilities.insert_or_assign("port", {
      "port", facilityTypeNumber(s, "major_port"), zoneNumber(s, shantung), 1, {{MarkKey(mark::border, p14), 1}}});
  queueDamagedPortEvacuation(s, "port");
  Engine e(s, rules());
  e.setDiceTapeForTesting({12, 1});
  const auto checkpoint = e.serialize();
  choose(e, "naval_evacuate_port", [](const Action &a) {
    return a.parameters.require("unit").asString() == "cruiser";
  });
  choose(e, "naval_finish_evacuation");
  check(e.state().chance && e.state().chance->nation == "japan",
        "Active enemy did not become the attacking fleet");
  const auto &battle = e.state().battles.at(e.state().chance->continuation);
  check(battle.attacker == nationNumber(e.state(), "japan") && battle.defender == nationNumber(e.state(), "kmt") &&
            battle.attackers == std::vector<Id>{"active_enemy"} &&
            battle.defenders == std::vector<Id>{"cruiser"},
        "Calendar nation or neutral ships corrupted evacuation participants");
  finishBattles(e);
  check(
      e.state().units.at("waiting").zone == zoneNumber(e.state(), shantung) &&
          e.state().decisions.empty() && !offered(e, "naval_evacuate_port"),
      "Declined remaining evacuation reopened after observing battle results");
  check(Engine::replay(s.definition, rules(), checkpoint, e.state().history)
                .exactReplayIdentity() == e.exactReplayIdentity(),
        "Partial fleet selection replay differs");
}
void evacuationUsesAttackAndDefenseValues() {
  auto s = fixture(Phase::Combat);
  add(s, "carrier", "fleet_carrier", "kmt", shantung);
  s.units.at("carrier").gameFlags[MarkKey(mark::in_port, "port")] = 1;
  add(s, "outside", "coastal_defense_ship", "japan", p14);
  s.facilities.insert_or_assign("port", {
      "port", facilityTypeNumber(s, "major_port"), zoneNumber(s, shantung), 1, {{MarkKey(mark::border, p14), 1}}});
  queueDamagedPortEvacuation(s, "port");
  Engine e(s, rules());
  // A coastal defense ship attacks at 4 rather than defending at 6. The
  // evacuating carrier has no attack but defends at 2.
  e.setDiceTapeForTesting({5, 2});
  const auto checkpoint = e.serialize();
  choose(e, "naval_evacuate_port");
  const auto battle = e.state().chance->continuation;
  const auto &attacking = e.state().battles.at(battle).data.require("naval_shots");
  check(attacking.asArray().size() == 1 &&
            attacking.asArray().front().require("unit").asString() == "outside" &&
            attacking.asArray().front().require("threshold").asInt() == 4,
        "Outside fleet used its defense value or the carrier attacked");
  e.resolveChance();
  const auto &defending = e.state().battles.at(battle).data.require("naval_shots");
  check(e.state().chance && defending.asArray().size() == 1 &&
            defending.asArray().front().require("unit").asString() == "carrier" &&
            defending.asArray().front().require("threshold").asInt() == 2,
        "Evacuating carrier failed to use its defense value");
  e.resolveChance();
  check(e.state().decisionPlayer() == "axis",
        "Outside attacking fleet casualty was assigned to the evacuee");
  choose(e, "naval_take_casualty");
  finishBattles(e);
  check(e.state().units.contains("carrier") &&
            e.state().units.at("carrier").damage == 0 &&
            !e.state().units.contains("outside"),
        "Asymmetric attack/defense rolls produced the wrong evacuation result");
  check(Engine::replay(s.definition, rules(), checkpoint, e.state().history)
                .exactReplayIdentity() == e.exactReplayIdentity(),
        "Asymmetric evacuation combat replay differs");
}
void evacuatingSubmarineMakesDefendingChoicesAndSubmerges() {
  auto s = fixture(Phase::Combat);
  add(s, "sub", "submarine", "kmt", shantung);
  s.units.at("sub").gameFlags[MarkKey(mark::in_port, "base")] = 1;
  add(s, "outside", "destroyer", "japan", p14);
  s.facilities.insert_or_assign("base", {
      "base", facilityTypeNumber(s, "submarine_base"), zoneNumber(s, shantung), 1, {{MarkKey(mark::border, p14), 1}}});
  queueDamagedPortEvacuation(s, "base");
  Engine e(s, rules());
  e.setDiceTapeForTesting({12});
  const auto checkpoint = e.serialize();
  choose(e, "naval_evacuate_port");
  check(!e.state().chance &&
            e.state().decisions.back().kind == "naval_submarine_participation" &&
            e.state().decisionPlayer() == "allies" &&
            offered(e, "naval_sub_decline"),
        "Evacuating submarine lost its defending participation choice");
  choose(e, "naval_sub_protected");
  e.resolveChance();
  finishBattles(e);
  check(e.state().units.contains("sub") &&
            e.state().units.at("sub").turnFlags.at(mark::submerged) == 1 &&
            e.state().units.at("sub").zone == zoneNumber(e.state(), p14),
        "Evacuating defending submarine failed to submerge after one round");
  check(Engine::replay(s.definition, rules(), checkpoint, e.state().history)
                .exactReplayIdentity() == e.exactReplayIdentity(),
        "Evacuating submarine replay differs");
}
void evacuationScramblesOnlySupportTheDefendingFleet() {
  auto s = fixture(Phase::Combat);
  add(s, "cruiser", "heavy_cruiser", "kmt", shantung);
  s.units.at("cruiser").gameFlags[MarkKey(mark::in_port, "port")] = 1;
  add(s, "defending_fighter", "fighter", "kmt", shantung);
  add(s, "outside", "destroyer", "japan", p14);
  add(s, "attacking_fighter", "fighter", "japan", beiping);
  s.facilities.insert_or_assign("port", {
      "port", facilityTypeNumber(s, "major_port"), zoneNumber(s, shantung), 1, {{MarkKey(mark::border, p14), 1}}});
  s.facilities.insert_or_assign("defending_airbase", {
      "defending_airbase", facilityTypeNumber(s, "airbase"), zoneNumber(s, shantung), 0, {}});
  s.facilities.insert_or_assign("attacking_airbase", {
      "attacking_airbase", facilityTypeNumber(s, "airbase"), zoneNumber(s, beiping), 0, {}});
  queueDamagedPortEvacuation(s, "port");
  Engine e(s, rules());
  e.setDiceTapeForTesting({1});
  const auto checkpoint = e.serialize();
  choose(e, "naval_evacuate_port");
  check(!e.state().chance && e.state().decisionPlayer() == "allies",
        "Evacuation scramble was assigned to the outside attacking fleet");
  for (const auto &a : e.legalActions())
    check(a.parameters.require("unit").asString() == "defending_fighter",
          "The outside attacking fleet received a defensive air scramble");
  choose(e, "air_scramble");
  choose(e, "naval_progress_battle");
  const auto &battle = e.state().battles.at(e.state().chance->continuation);
  check(battle.defenders == std::vector<Id>({"cruiser", "defending_fighter"}) &&
            e.state().units.at("attacking_fighter").zone == zoneNumber(e.state(), beiping),
        "Airbase scramble joined the wrong side of evacuation combat");
  finishBattles(e);
  check(Engine::replay(s.definition, rules(), checkpoint, e.state().history)
                .exactReplayIdentity() == e.exactReplayIdentity(),
        "Evacuation defensive air scramble replay differs");
}
void multinationalOutsideFleetUsesActualCasualtyPolicies() {
  auto s = fixture(Phase::Combat);
  add(s, "cruiser", "heavy_cruiser", "kmt", shantung);
  s.units.at("cruiser").gameFlags[MarkKey(mark::in_port, "port")] = 1;
  add(s, "axis_ship", "destroyer", "japan", p14);
  add(s, "comintern_ship", "destroyer", "ccp", p14);
  s.nations.at(nationNumber(s, "ccp")).atWarWith.insert(nationNumber(s, "kmt"));
  s.nations.at(nationNumber(s, "kmt")).atWarWith.insert(nationNumber(s, "ccp"));
  s.facilities.insert_or_assign("port", {
      "port", facilityTypeNumber(s, "major_port"), zoneNumber(s, shantung), 1, {{MarkKey(mark::border, p14), 1}}});
  queueDamagedPortEvacuation(s, "port");
  Engine e(s, rules());
  e.setDiceTapeForTesting({12, 12, 4, 1, 1});
  const auto checkpoint = e.serialize();
  choose(e, "naval_evacuate_port");
  const auto &battle = e.state().battles.at(e.state().chance->continuation);
  check(battle.attackers == std::vector<Id>({"axis_ship", "comintern_ship"}) &&
            battle.defenders == std::vector<Id>{"cruiser"},
        "Role reversal omitted an enemy already required to fight outside");
  e.resolveChance();
  e.resolveChance();
  choose(e, "naval_take_casualty", [](const Action &a) {
    return a.parameters.require("unit").asString() == "axis_ship";
  });
  check(e.state().decisionPlayer() == "comintern" &&
            offered(e, "naval_casualty_accept"),
        "Second attacking policy did not consent to the joint fleet casualty");
  choose(e, "naval_casualty_accept");
  e.resolveChance();
  choose(e, "naval_take_casualty");
  e.resolveChance();
  check(e.state().decisionPlayer() == "comintern",
        "Last surviving attacking policy's casualty went to an eliminated fleet");
  choose(e, "naval_take_casualty");
  finishBattles(e);
  check(Engine::replay(s.definition, rules(), checkpoint, e.state().history)
                .exactReplayIdentity() == e.exactReplayIdentity(),
        "Multinational evacuation combat replay differs");
}
void currentTurnOutsideFleetMayRetreatToItsRealEntrySea() {
  auto s = fixture();
  const Id origin = "sea_p15";
  add(s, "bomber", "medium_bomber", "japan", beiping);
  add(s, "outside", "destroyer", "japan", origin);
  add(s, "cruiser", "heavy_cruiser", "kmt", shantung);
  s.units.at("cruiser").gameFlags[MarkKey(mark::in_port, "port")] = 1;
  s.facilities.insert_or_assign("port", {
      "port", facilityTypeNumber(s, "major_port"), zoneNumber(s, shantung), 0, {{MarkKey(mark::border, p14), 1}}});
  Engine e(s, rules());
  e.setDiceTapeForTesting({1, 12, 12, 12});
  const auto checkpoint = e.serialize();
  choose(e, "air_bomb", [](const Action &a) {
    return a.parameters.require("target").asString() == "port";
  });
  choose(e, "naval_start_move", [](const Action &a) {
    return a.parameters.require("unit").asString() == "outside";
  });
  choose(e, "naval_route", [&](const Action &a) {
    return canonicalJson(a.parameters.require("request").require("path")) ==
           canonicalJson(V(V::Array{V(origin), V(p14)}));
  });
  choose(e, "end_phase");
  choose(e, "air_begin_bombing");
  e.resolveChance();
  const auto clock = canonicalJson(e.state().toJson(false).require("clock"));
  choose(e, "naval_evacuate_port");
  e.resolveChance();
  e.resolveChance();
  check(offered(e, "naval_retreat_begin") &&
            e.state().decisionPlayer() == "axis",
        "Outside fleet lost the retreat earned by its actual combat movement");
  choose(e, "naval_retreat_begin");
  for (const auto &a : e.legalActions())
    check(a.parameters.require("zone").asString() == origin,
          "Forced evacuation combat invented an unused retreat sea");
  choose(e, "naval_retreat_unit");
  choose(e, "naval_finish_battle");
  check(e.state().units.at("outside").zone == zoneNumber(e.state(), origin) &&
            e.state().units.at("outside").movementRemaining == 0 &&
            e.state().units.at("cruiser").zone == zoneNumber(e.state(), p14) &&
            canonicalJson(e.state().toJson(false).require("clock")) == clock &&
            offered(e, "air_resume_bombing"),
        "Outside fleet retreat lost its origin, advanced the turn, or lost bombing");
  choose(e, "air_resume_bombing");
  finishBattles(e);
  check(Engine::replay(s.definition, rules(), checkpoint, e.state().history)
                .exactReplayIdentity() == e.exactReplayIdentity(),
        "Current-turn outside fleet retreat replay differs");
}
void mandatoryEvacuationDoesNotMergeOrdinaryNavalDeclarations() {
  for (const bool evacuationFirst : {false, true}) {
    auto s = fixture(Phase::Combat);
    add(s, "outside", "destroyer", "japan", p14);
    add(s, "evacuated", "heavy_cruiser", "kmt", p14);
    add(s, "ordinary_defender", "destroyer", "kmt", p14);
    const V ordinary(V::Object{
        {"context", V(Id("standard"))},
        {"defenders", V(V::Array{V(Id("ordinary_defender"))})}});
    const V evacuation(V::Object{
        {"context", V(Id("standard"))},
        {"port_evacuation", V(Id("port"))},
        {"defenders", V(V::Array{V(Id("evacuated"))})}});
    const auto first = registerNavalBattle(
        s, zoneNumber(s, p14), nationNumber(s, "japan"), {"outside"}, {},
        evacuationFirst ? evacuation : ordinary);
    const auto second = registerNavalBattle(
        s, zoneNumber(s, p14), nationNumber(s, "japan"), {"outside"}, {},
        evacuationFirst ? ordinary : evacuation);
    check(first != second && s.battles.size() == 2 &&
              s.battles.at(first).defenders.size() == 1 &&
              s.battles.at(second).defenders.size() == 1 &&
              s.battles.at(first).defenders != s.battles.at(second).defenders,
          "Mandatory evacuation merged with an ordinary pending declaration");
  }
}
void separateEvacuationSeasResolveBeforeCalendarResumes() {
  auto s = fixture(Phase::NonCombatMovement);
  const Id p15 = "sea_p15";
  s.territories.at(zoneNumber(s, tokyo)).possessor = nationNumber(s, "kmt");
  for (const auto &id : {Id("first"), Id("second")}) {
    add(s, id, "heavy_cruiser", "kmt", tokyo);
    s.units.at(id).gameFlags[MarkKey(mark::in_port, "port")] = 1;
  }
  add(s, "enemy_first", "destroyer", "ccp", p15);
  add(s, "enemy_second", "destroyer", "ccp", p16);
  s.nations.at(nationNumber(s, "ccp")).atWarWith.insert(nationNumber(s, "kmt"));
  s.nations.at(nationNumber(s, "kmt")).atWarWith.insert(nationNumber(s, "ccp"));
  s.facilities.insert_or_assign("port", {"port",
                          facilityTypeNumber(s, "major_port"),
                          zoneNumber(s, tokyo),
                          1,
                          {{MarkKey(mark::border, p15), 1}, {MarkKey(mark::border, p16), 1}}});
  queueDamagedPortEvacuation(s, "port");
  Engine e(s, rules());
  e.setDiceTapeForTesting({12, 1, 12, 1});
  const auto checkpoint = e.serialize();
  const auto clock = canonicalJson(e.state().toJson(false).require("clock"));
  choose(e, "naval_evacuate_port", [&](const Action &a) {
    return a.parameters.require("unit").asString() == "first" &&
           a.parameters.require("sea").asString() == p15;
  });
  choose(e, "naval_evacuate_port", [](const Action &a) {
    return a.parameters.require("unit").asString() == "second" &&
           a.parameters.require("sea").asString() == p16;
  });
  check(e.state().battles.size() == 2 && e.state().chance,
        "Separate sea evacuations were not retained as immediate combats");
  e.resolveChance();
  e.resolveChance();
  choose(e, "naval_take_casualty");
  choose(e, "naval_finish_battle");
  check(e.state().battles.size() == 1 && e.state().chance &&
            e.state().chance->nation == "ccp" && e.legalInterrupts().empty(),
        "First cleanup failed to start the next required evacuation combat");
  finishBattles(e);
  check(canonicalJson(e.state().toJson(false).require("clock")) == clock &&
            e.state().units.at("first").zone == zoneNumber(e.state(), p15) &&
            e.state().units.at("second").zone == zoneNumber(e.state(), p16),
        "Multiple evacuation combats changed destination or calendar");
  check(Engine::replay(s.definition, rules(), checkpoint, e.state().history)
                .exactReplayIdentity() == e.exactReplayIdentity(),
        "Multiple evacuation seas replay differs");
}
void sharedShoreCasualtiesNeedBothPolicies() {
  auto s = fixture();
  s.politics.chineseTruce = true;
  s.nations.at(nationNumber(s, "japan")).atWarWith.insert(nationNumber(s, "ccp"));
  s.nations.at(nationNumber(s, "ccp")).atWarWith.insert(nationNumber(s, "japan"));
  add(s, "t", "naval_transport", "japan", p14);
  add(s, "i", "infantry", "japan", p14);
  add(s, "bb", "battleship", "japan", p14);
  add(s, "kmt", "infantry", "kmt", shantung);
  add(s, "ccp", "infantry", "ccp", shantung);
  attachCargo(s, "t", "i");
  Engine e(s, rules());
  e.setDiceTapeForTesting({1, 1, 12});
  choose(e, "naval_declare_assault", [](const Action &a) {
    return a.parameters.require("zone").asString() == shantung;
  });
  choose(e, "end_phase");
  choose(e, "naval_begin_assault");
  choose(e, "naval_select_bombardment");
  choose(e, "naval_finish_shore_selection");
  e.resolveChance();
  choose(e, "naval_shore_casualty", [](const Action &a) {
    return a.parameters.require("unit").asString() == "kmt";
  });
  check(e.state().decisionPlayer() == "comintern" &&
            e.state().units.contains("kmt"),
        "Shore casualty bypassed other defending policy");
  choose(e, "naval_shore_dispute");
  e.resolveChance();
  check(e.state().decisionPlayer() == "comintern",
        "High-die defending policy did not receive casualty choice");
  choose(e, "naval_shore_casualty", [](const Action &a) {
    return a.parameters.require("unit").asString() == "kmt";
  });
  check(!e.state().units.contains("kmt") && e.state().units.contains("ccp"),
        "Disputed shore casualty not applied");
}
void carrierAircraftAndProtectedSubmarinesAreNotAssaultTargets() {
  auto s = fixture();
  add(s, "carrier", "fleet_carrier", "japan", p14);
  add(s, "fighter", "fighter", "japan", p14);
  attachCargo(s, "carrier", "fighter");
  add(s, "sub", "submarine", "kmt", p14);
  Engine e(s, rules());
  check(!offered(e, "naval_declare_assault"),
        "Carrier aircraft offered as landing troops");
  auto free = s.clone();
  detachCargo(free, "carrier", "fighter", zoneNumber(free, beiping));
  Engine attack(free, rules());
  check(!offered(attack, "naval_air_attack"),
        "Ordinary aircraft attacked protected submarine without MAP");
}
void portUnloadCannotBecomeRailOrAirMove() {
  auto s = fixture(Phase::NonCombatMovement);
  add(s, "t", "naval_transport", "japan", p16);
  add(s, "i", "infantry", "japan", p16);
  attachCargo(s, "t", "i");
  s.facilities.insert_or_assign("port", {
      "port", facilityTypeNumber(s, "major_port"), zoneNumber(s, tokyo), 0, {{MarkKey(mark::border, p16), 1}}});
  Engine e(s, rules());
  choose(e, "naval_enter_port", [](const Action &a) {
    return a.parameters.require("unload").asBool();
  });
  check(
      !validateRoute(e.state(),
                     {"i", zoneNumbers(e.state(), {tokyo, honshu}), MovementMode::StrategicRail, false})
           .allowed,
      "Port-unloaded infantry reused strategic movement");
}
void recordCombinedExitTrace(const Id &variant, const State &initial,
                             const Engine &engine,
                             const std::vector<int> &dice,
                             const Id &fixtureFunction =
                                 "japanToChinaVoyageAndLanding") {
  const auto *directory = std::getenv("GWRL_NAVAL_EXIT_TRACE_DIR");
  if (!directory)
    return;
  // Optional verification evidence only. Test dice/checkpoints never become
  // policy observations or rule state.
  V::Array tape;
  for (const int face : dice)
    tape.emplace_back(static_cast<double>(face));
  const V trace(V::Object{
      {"schema", V(Id("naval_combined_exit_trace_v1"))},
      {"fixture", V(fixtureFunction)},
      {"variant", V(variant)},
      {"execution_seed", V(1.0)},
      {"controlled_test_dice", V(std::move(tape))},
      {"initial_state", initial.toJson(false)},
      {"final_state", engine.state().toJson(false)},
      {"events", engine.state().toJson().require("history")},
      {"exact_replay_identity_verified", V(true)}});
  std::filesystem::create_directories(directory);
  const auto path = std::filesystem::path(directory) /
                    ("combined_" + variant + "_2026_10_23.json");
  std::ofstream output(path);
  check(bool(output), "Could not open combined naval trace evidence");
  output << canonicalJson(trace) << '\n';
  check(bool(output), "Could not write combined naval trace evidence");
}
void japanToChinaVoyageAndLanding(const Id &variant) {
  const Id p15 = "sea_p15";
  auto s = fixture();
  add(s, "transport", "naval_transport", "japan", p16);
  add(s, "screen", "heavy_cruiser", "japan", p16);
  add(s, "bombard", "battleship", "japan", p16);
  add(s, "idle", "destroyer", "japan", p16);
  add(s, "marine", "marine", "japan", honshu);
  add(s, "reinforcement", "infantry", "japan", beiping);
  add(s, "defender", "infantry", "kmt", shantung);
  if (variant != "clear")
    add(s, "blocker", "destroyer", "kmt", p15);
  if (variant == "retreat")
    add(s, "origin_enemy", "destroyer", "kmt", p16);
  s.facilities.insert_or_assign("home_shipyard", {
      "home_shipyard", facilityTypeNumber(s, "major_shipyard"), zoneNumber(s, tokyo), 0, {{MarkKey(mark::border, p16), 1}}});
  s.facilities.insert_or_assign("coast", {
      "coast", facilityTypeNumber(s, "coastal_artillery"), zoneNumber(s, shantung), 0, {{MarkKey(mark::border, p14), 1}}});
  s.captureTurnStart();
  Engine e(s, rules());
  auto tape = variant == "clear"     ? std::vector<int>{1, 12, 12}
              : variant == "retreat" ? std::vector<int>{12, 12}
                                     : std::vector<int>{1, 12, 1, 12, 12};
  // The real campaign's capture aftermath may also resolve queued warlord
  // rolls.
  tape.insert(tape.end(), 32, 1);
  e.setDiceTapeForTesting(tape);
  const auto checkpoint = e.serialize();
  choose(e, "naval_load", [](const Action &a) {
    return a.parameters.require("transport").asString() == "transport" &&
           a.parameters.require("unit").asString() == "marine";
  });
  choose(e, "naval_start_move", [](const Action &a) {
    return a.parameters.require("unit").asString() == "transport";
  });
  for (const auto &id : {Id("screen"), Id("bombard")})
    choose(e, "naval_force_add", [&](const Action &a) {
      return a.parameters.require("unit").asString() == id;
    });
  choose(e, "naval_route", [&](const Action &a) {
    return canonicalJson(a.parameters.require("request").require("path")) ==
           canonicalJson(V(V::Array{V(p16), V(p15), V(p14)}));
  });
  if (variant != "clear") {
    choose(e, "naval_screen_add", [](const Action &a) {
      return a.parameters.require("unit").asString() == "screen";
    });
    choose(e, "naval_screen_confirm");
    check(e.state().units.at("marine").carriedBy == "transport" &&
              e.state().units.at("transport").zone == zoneNumber(e.state(), p15),
          "Contested Japan-to-China voyage lost its waiting cargo");
    choose(e, "end_phase");
    choose(e, "naval_begin_battle");
    e.resolveChance();
    if (variant != "retreat")
      choose(e, "naval_take_casualty");
    e.resolveChance();
    if (variant == "retreat") {
      choose(e, "naval_retreat_begin");
      choose(e, "naval_retreat_unit");
      check(e.state().battles.empty() &&
                e.state().units.at("screen").zone == zoneNumber(e.state(), p16) &&
                e.state().units.at("transport").zone == zoneNumber(e.state(), p16) &&
                e.state().units.at("bombard").zone == zoneNumber(e.state(), p16) &&
                e.state().units.at("marine").zone == zoneNumber(e.state(), p16) &&
                e.state().units.at("marine").carriedBy == "transport" &&
                e.state().units.at("transport").movementRemaining == 0 &&
                e.state().units.at("origin_enemy").zone == zoneNumber(e.state(), p16) &&
                e.state().units.at("origin_enemy").damage == 0 &&
                isNation(e.state(), e.state().territories.at(zoneNumber(e.state(), shantung)).possessor, "kmt") &&
                !offered(e, "naval_declare_assault"),
            "Lost screening failed to return continuing ships/cargo or allowed "
            "landing");
      check(Engine::replay(s.definition, rules(), checkpoint, e.state().history)
                    .exactReplayIdentity() == e.exactReplayIdentity(),
            "Contested voyage retreat replay differs");
      recordCombinedExitTrace(variant, s, e, tape);
      return;
    }
    choose(e, "naval_screen_continue_route");
    check(e.state().clock.phase == Phase::Combat &&
              e.state().units.at("transport").zone == zoneNumber(e.state(), p14) &&
              e.state().units.at("screen").zone == zoneNumber(e.state(), p15),
          "Winning screening did not release only the continuing force");
    for (const auto &a : e.legalActions())
      check(!(a.kind == "naval_start_move" &&
              a.parameters.require("unit").asString() == "idle"),
            "Screening success granted unrelated ships a new movement phase");
  }
  choose(e, "naval_load", [](const Action &a) {
    return a.parameters.require("transport").asString() == "transport" &&
           a.parameters.require("unit").asString() == "reinforcement";
  });
  for (const auto &id : {Id("marine"), Id("reinforcement")})
    choose(e, "naval_declare_assault", [&](const Action &a) {
      return a.parameters.require("cargo").asString() == id &&
             a.parameters.require("zone").asString() == shantung;
    });
  if (variant == "clear")
    choose(e, "end_phase");
  choose(e, "naval_begin_assault");
  choose(e, "naval_select_bombardment", [](const Action &a) {
    return a.parameters.require("unit").asString() == "bombard";
  });
  choose(e, "naval_finish_shore_selection");
  check(e.state().chance && e.state().chance->dice.size() == 3,
        "Combined voyage lost eligible shore bombardment or coastal shots");
  e.resolveChance();
  choose(e, "naval_shore_casualty");
  finishBattles(e);
  check(isNation(e.state(), e.state().territories.at(zoneNumber(e.state(), shantung)).possessor, "japan") &&
            e.state().units.at("marine").zone == zoneNumber(e.state(), shantung) &&
            e.state().units.at("reinforcement").zone == zoneNumber(e.state(), shantung) &&
            !e.state().units.at("marine").carriedBy &&
            !e.state().units.at("reinforcement").carriedBy &&
            e.state().units.at("transport").movementRemaining == 0 &&
            e.state().facilities.find("coast") == e.state().facilities.end(),
        "Japan-to-China reinforcement/assault did not capture and unload "
        "exactly");
  check(e.state().currentNationName() == "japan" &&
            e.state().clock.phase == Phase::Combat &&
            e.state().clock.playerTurnSerial == 2,
        "Combined screening and amphibious trace changed the calendar");
  check(Engine::replay(s.definition, rules(), checkpoint, e.state().history)
                .exactReplayIdentity() == e.exactReplayIdentity(),
        "Japan-to-China combined voyage/landing replay differs");
  recordCombinedExitTrace(variant, s, e, tape);
}
void berthWaitsForMandatoryLandingAndWithdrawal() {
  auto s = fixture(Phase::NonCombatMovement);
  add(s, "ship", "destroyer", "japan", p16);
  add(s, "aircraft", "medium_bomber", "japan", p16);
  s.units.at("aircraft").turnFlags[mark::air_in_flight] = 1;
  s.facilities.insert_or_assign("home_port", {
      "home_port", facilityTypeNumber(s, "major_port"), zoneNumber(s, tokyo), 0, {{MarkKey(mark::border, p16), 1}}});
  for (bool restoredBerthing : {false, true}) {
    auto state = s.clone();
    if (restoredBerthing)
      state.flags[mark::naval_berthing] = 1;
    Engine e(state, rules());
    check(!offered(e, "naval_enter_port") && offered(e, "air_land_noncombat"),
          "Berthing stranded a mandatory airborne return");
    choose(e, "air_land_noncombat", [](const Action &a) {
      return a.parameters.require("destination").asString() == tokyo;
    });
    check(offered(e, "naval_enter_port"),
          "Finished landing failed to release end-of-movement berthing");
  }
  auto gift = fixture(Phase::NonCombatMovement);
  gift.territories.at(zoneNumber(gift, honshu)).possessor = nationNumber(gift, "ccp");
  add(gift, "transport", "naval_transport", "japan", p16);
  add(gift, "gift", "infantry", "japan", honshu);
  gift.units.at("gift").turnFlags[mark::must_withdraw_from_chinese_gift] = 1;
  gift.units.at("gift").commitments.insert(mark::combat_move);
  gift.facilities.insert_or_assign("home_port", s.facilities.at("home_port"));
  gift.flags[mark::naval_berthing] = 1;
  Engine e(gift, rules());
  check(!offered(e, "naval_enter_port") && offered(e, "naval_load"),
        "Restored berthing lock stranded mandatory Chinese gift withdrawal");
  choose(e, "naval_load");
  check(offered(e, "naval_enter_port"),
        "Gift boarding failed to release final berthing");
}
void adjacentLandAndAmphibiousAttacksResolveTogether() {
  auto s = fixture();
  const Id origin = "land_china_hopeh";
  s.territories.at(zoneNumber(s, origin)).possessor = nationNumber(s, "japan");
  add(s, "transport", "naval_transport", "japan", p14);
  add(s, "amphibious", "infantry", "japan", p14);
  add(s, "overland", "infantry", "japan", origin);
  add(s, "bombard", "battleship", "japan", p14);
  add(s, "defender", "infantry", "kmt", shantung);
  attachCargo(s, "transport", "amphibious");
  s.facilities.insert_or_assign("coast", {
      "coast", facilityTypeNumber(s, "coastal_artillery"), zoneNumber(s, shantung), 0, {{MarkKey(mark::border, p14), 1}}});
  s.captureTurnStart();
  Engine e(s, rules());
  std::vector<int> tape(6, 12); // Shore shots, both attackers, defender miss.
  tape.push_back(1);
  tape.push_back(12);
  tape.insert(tape.end(), 32, 1);
  e.setDiceTapeForTesting(tape);
  const auto checkpoint = e.serialize();
  choose(e, "movement_route", [&](const Action &a) {
    return a.parameters.require("unit").asString() == "overland" &&
           canonicalJson(a.parameters.require("path")) ==
               canonicalJson(V(V::Array{V(origin), V(shantung)}));
  });
  const auto land = e.state().battles.begin()->first;
  choose(e, "naval_declare_assault", [](const Action &a) {
    return a.parameters.require("zone").asString() == shantung;
  });
  choose(e, "end_phase");
  check(!offered(e, "land_begin_battle") && offered(e, "naval_begin_assault"),
        "Overland combat started before the same nation's declared landing");
  // The guard concerns this attacker and target, not every pending landing.
  for (bool otherNation : {false, true}) {
    auto independent = e.state().clone();
    for (auto &[id, b] : independent.battles)
      if (b.flags.contains(mark::amphibious_preparation)) {
        if (otherNation)
          b.attacker = nationNumber(independent, "ccp");
        else
          b.zone = zoneNumber(independent, beiping);
      }
    const auto actions = LandCombatRules().actions(independent);
    check(std::any_of(actions.begin(), actions.end(), [&](const Action &a) {
            return a.kind == "land_begin_battle" &&
                   a.parameters.require("battle").asString() == land;
          }), "Independent target or nation's preparation blocked land combat");
  }
  choose(e, "naval_begin_assault");
  choose(e, "naval_select_bombardment");
  choose(e, "naval_finish_shore_selection");
  check(e.state().chance && e.state().chance->purpose == "naval_shore_roll" &&
            e.state().units.at("amphibious").carriedBy == "transport" &&
            !e.state().units.at("overland").commitments.contains(mark::combat),
        "Land units fired or landed before shore/Coastal Artillery first strike");
  e.resolveChance();
  check(e.state().battles.size() == 1 && e.state().battles.contains(land),
        "Declared landing created a second land battle instead of merging");
  const auto &combined = e.state().battles.at(land);
  check(combined.attackers.size() == 2 &&
            combined.data.require("origins").require("overland").asString() == origin &&
            combined.data.require("origins").require("amphibious").asString() == p14 &&
            landRetreatOrigins(e.state(), combined) == std::set<ZoneId>{zoneNumber(e.state(), origin)},
        "Combined attack lost either approach or invented an amphibious retreat");
  choose(e, "land_begin_battle");
  e.resolveChance();
  e.resolveChance();
  choose(e, "land_retreat_begin");
  for (const auto &a : e.legalActions())
    check(a.kind == "land_retreat_unit" &&
              a.parameters.require("unit").asString() == "overland" &&
              a.parameters.require("zone").asString() == origin,
          "Combined retreat allowed the amphibious force to withdraw");
  choose(e, "land_retreat_unit");
  check(e.state().units.at("overland").zone == zoneNumber(e.state(), origin) &&
            e.state().units.at("amphibious").zone == zoneNumber(e.state(), shantung),
        "Overland retreat moved the amphibious attackers with it");
  finishBattles(e);
  check(isNation(e.state(), e.state().territories.at(zoneNumber(e.state(), shantung)).possessor, "japan") &&
            e.state().units.at("overland").zone == zoneNumber(e.state(), origin) &&
            e.state().units.at("amphibious").zone == zoneNumber(e.state(), shantung),
        "Remaining amphibious force failed to resolve its combined attack");
  check(Engine::replay(s.definition, rules(), checkpoint, e.state().history)
                .exactReplayIdentity() == e.exactReplayIdentity(),
        "Combined overland/amphibious preparation and retreat replay differs");
  recordCombinedExitTrace("overland_amphibious", s, e, tape,
                          "adjacentLandAndAmphibiousAttacksResolveTogether");
}
// Rule 10.8.3 (pages 70-71) has aircraft in amphibious assaults, and rule 9.1
// (page 54) sets no order of declarations: aircraft sent after the landing is
// declared start the land battle, and the landing joins it as it comes ashore
// (Q-029).
void aircraftJoinALandingDeclaredBeforeThem() {
  auto s = fixture();
  add(s, "transport", "naval_transport", "japan", p14);
  add(s, "amphibious", "infantry", "japan", p14);
  add(s, "fighter", "fighter", "japan", beiping);
  add(s, "bomber", "tactical_bomber", "japan", beiping);
  add(s, "defender", "infantry", "kmt", shantung);
  attachCargo(s, "transport", "amphibious");
  s.captureTurnStart();
  Engine e(s, rules());
  e.setDiceTapeForTesting(std::vector<int>(80, 1));
  const auto checkpoint = e.serialize();
  const auto into = [](const Id &unit) {
    return [unit](const Action &a) {
      return a.parameters.require("unit").asString() == unit &&
             a.parameters.require("path").asArray().back().asString() == shantung;
    };
  };
  choose(e, "naval_declare_assault", [](const Action &a) {
    return a.parameters.require("zone").asString() == shantung;
  });
  choose(e, "air_ground_attack", into("fighter"));
  const auto actions = e.legalActions();
  check(std::none_of(actions.begin(), actions.end(), [&](const Action &a) {
          return a.kind == "air_ground_attack" && into("bomber")(a);
        }),
        "A second aircraft was offered a second land battle in the zone");
  choose(e, "air_support", into("bomber"));
  Id land;
  for (const auto &[id, b] : e.state().battles)
    if (!b.flags.contains(mark::amphibious_preparation))
      land = id;
  check(e.state().battles.size() == 2 && !land.empty() &&
            e.state().battles.at(land).attackers == std::vector<Id>({"fighter", "bomber"}),
        "Aircraft did not start one land battle beside the declared landing");
  choose(e, "end_phase");
  check(!offered(e, "land_begin_battle") && offered(e, "naval_begin_assault"),
        "The aircraft's battle began before the landing that joins it");
  choose(e, "naval_begin_assault");
  choose(e, "naval_finish_shore_selection");
  if (e.state().chance)
    e.resolveChance();
  check(e.state().battles.size() == 1 && e.state().battles.contains(land),
        "The landing made a second land battle instead of joining the aircraft's");
  const auto &combined = e.state().battles.at(land);
  check(combined.attackers == std::vector<Id>({"fighter", "bomber", "amphibious"}) &&
            combined.data.require("origins").require("amphibious").asString() == p14 &&
            combined.flags.contains(mark::amphibious_assault),
        "The combined battle lost the aircraft or the landing");
  finishBattles(e);
  check(Engine::replay(s.definition, rules(), checkpoint, e.state().history)
                .exactReplayIdentity() == e.exactReplayIdentity(),
        "Aircraft joining a declared landing replay differs");
}
void actualNavalAirDeclarationsKeepContextAndCombatPhase() {
  for (const auto &kind : {Id("naval_air_attack"), Id("naval_port_attack"),
                           Id("naval_patrol_attack")}) {
    auto s = fixture(kind == "naval_patrol_attack" ? Phase::Combat
                                                   : Phase::CombatMovement);
    add(s, "plane",
        kind == "naval_patrol_attack" ? "seaplane" : "medium_bomber", "japan",
        kind == "naval_patrol_attack" ? p14 : beiping);
    if (kind == "naval_patrol_attack") {
      s.units.at("plane").gameFlags[mark::on_map] = 1;
      s.units.at("plane").gameFlags[mark::map_range] = 2;
    }
    add(s, "defender", "destroyer", "kmt",
        kind == "naval_port_attack" ? shantung : p14);
    if (kind == "naval_port_attack") {
      s.units.at("defender").gameFlags[MarkKey(mark::in_port, "port")] = 1;
      s.facilities.insert_or_assign("port", {
          "port", facilityTypeNumber(s, "major_port"), zoneNumber(s, shantung), 0, {{MarkKey(mark::border, p14), 1}}});
    }
    Engine e(s, rules());
    const auto checkpoint = e.serialize();
    choose(e, kind);
    check(e.state().battles.size() == 1 &&
              e.state()
                      .battles.begin()
                      ->second.data.require("context")
                      .asString() ==
                  (kind == "naval_port_attack" ? "port_attack" : "standard"),
          "Actual naval air mission serialized a boolean context");
    if (kind != "naval_patrol_attack") {
      check(e.state().units.at("plane").commitments.contains(mark::air_combat) &&
                !offered(e, "air_fly") && !offered(e, "air_land_noncombat"),
            "Declared naval aircraft received another move or landed before "
            "its battle");
      check(!offered(e, "naval_begin_battle") && offered(e, "end_phase"),
            "Declared naval air combat ran during Combat Movement or blocked "
            "Combat");
      choose(e, "end_phase");
    }
    choose(e, "naval_begin_battle");
    if (kind == "naval_port_attack")
      check(!offered(e, "naval_scramble") &&
                e.state().units.at("defender").zone == zoneNumber(e.state(), shantung),
            "A port attack allowed its ships to scramble out of the port");
    check(e.state().clock.phase == Phase::Combat && e.state().chance,
          "Actual " + kind + " declaration failed to reach combat dice (stage " +
              e.state().battles.begin()->second.stage + ")");
    check(Engine::replay(s.definition, rules(), checkpoint, e.state().history)
                  .exactReplayIdentity() == e.exactReplayIdentity(),
          "Actual naval air mission declaration replay differs");
  }
}
// RB 9.3.1: a patrol is an aircraft's whole combat move, into a sea zone
// within MAP range of the land zone or Carrier it takes off from.
void patrolsStartOnlyFromWhereAircraftTakeOff() {
  const auto patrols = [](Engine &e, const Id &zone) {
    const auto actions = e.legalActions();
    return std::any_of(actions.begin(), actions.end(), [&](const Action &a) {
      return a.kind == "air_start_patrol" &&
             a.parameters.require("path").asArray().back().asString() == zone;
    });
  };
  auto s = fixture();
  add(s, "fighter", "fighter", "japan", beiping);
  Engine landBased(s, rules());
  check(patrols(landBased, p14),
        "A Fighter could not patrol the sea zone next to its land zone");
  check(!patrols(landBased, "sea_p15") && !patrols(landBased, "sea_p32"),
        "A Fighter patrolled beyond its MAP range of one");
  // Combat Movement offers no ordinary flight to start a patrol from (RB 9.1).
  check(!offered(landBased, "air_fly"),
        "Combat Movement offered an ordinary flight that starts no combat");

  auto c = fixture();
  add(c, "carrier", "fleet_carrier", "japan", p16);
  add(c, "deck", "fighter", "japan", p16);
  attachCargo(c, "carrier", "deck");
  Engine carrierBased(c, rules());
  check(patrols(carrierBased, p16) && patrols(carrierBased, "sea_p15"),
        "A carrier Fighter could not patrol its Carrier's or the next sea zone");
  check(!patrols(carrierBased, p14) && !patrols(carrierBased, "sea_p32") &&
            !patrols(carrierBased, "sea_p33"),
        "A carrier Fighter patrolled two sea zones from its Carrier");
}
// RB 9.3.1: on patrol an aircraft attacks only Enemy naval units in its own sea
// zone, in its Combat Phase, and must end the patrol before any other use.
void patrollingAircraftAttackOnlyInTheirOwnSeaZone() {
  const auto patrol = [](State &s, const Id &zone) {
    add(s, "plane", "fighter", "japan", zone);
    auto &plane = s.units.at("plane");
    plane.gameFlags[mark::on_map] = 1;
    plane.gameFlags[mark::map_range] = 1;
    plane.turnFlags[mark::on_map] = 1;
    plane.commitments.insert(mark::maritime_air_patrol);
  };
  for (const bool patrolling : {false, true}) {
    auto s = fixture();
    if (patrolling)
      patrol(s, "sea_p15");
    else
      add(s, "plane", "fighter", "japan", beiping);
    add(s, "ship", "destroyer", "kmt", p14);
    add(s, "docked", "destroyer", "kmt", shantung);
    s.units.at("docked").gameFlags[MarkKey(mark::in_port, "port")] = 1;
    s.facilities.insert_or_assign("port", {"port", facilityTypeNumber(s, "major_port"), zoneNumber(s, shantung), 0, {{MarkKey(mark::border, p14), 1}}});
    Engine e(s, rules());
    check(offered(e, "naval_air_attack") != patrolling &&
              offered(e, "naval_port_attack") != patrolling,
          patrolling ? "A patrolling aircraft attacked outside its own sea zone"
                     : "An aircraft at its base lost its naval air and port attacks");
  }
  auto s = fixture(Phase::Combat);
  patrol(s, "sea_p15");
  add(s, "ship", "destroyer", "kmt", "sea_p15");
  Engine e(s, rules());
  check(offered(e, "naval_patrol_attack"),
        "A patrol could not attack Enemy ships in its own sea zone");
}
// A declared patrol attack waits for its battle to begin. Declaring it again
// joined the same battle and changed nothing, so search could repeat that move
// until the game stalled; another patrol in the sea zone may still join.
void declaredPatrolAttacksAreNotOfferedAgain() {
  auto s = fixture(Phase::Combat);
  for (const auto &id : {Id("first"), Id("second")}) {
    add(s, id, "fighter", "japan", "sea_p15");
    auto &plane = s.units.at(id);
    plane.gameFlags[mark::on_map] = 1;
    plane.gameFlags[mark::map_range] = 1;
    plane.turnFlags[mark::on_map] = 1;
    plane.commitments.insert(mark::maritime_air_patrol);
  }
  add(s, "ship", "destroyer", "kmt", "sea_p15");
  Engine e(s, rules());
  const auto attacks = [&](const Id &unit) {
    const auto actions = e.legalActions();
    return std::any_of(actions.begin(), actions.end(), [&](const Action &a) {
      return a.kind == "naval_patrol_attack" &&
             a.parameters.require("unit").asString() == unit;
    });
  };
  choose(e, "naval_patrol_attack", [](const Action &a) {
    return a.parameters.require("unit").asString() == "first";
  });
  check(!attacks("first") && attacks("second") &&
            offered(e, "naval_begin_battle"),
        "A declared patrol attack was offered again, or blocked another "
        "patrol or its battle");
  choose(e, "naval_patrol_attack");
  check(!attacks("second") && e.state().battles.size() == 1 &&
            e.state().battles.begin()->second.attackers.size() == 2,
        "A second patrol attack did not join the declared battle once");
}
// RCL-018 (RB 10.8.1): an amphibious assault waits on its sea zone being
// cleared. When a ship scrambled into it stays after its naval battle, or every
// transport retreats, the assault cannot go ahead; Combat used to be unable to
// end (a self-play dead end). Now Combat ends and calls the assault off with the
// cargo aboard. A transport that retreats takes its cargo out of an assault that
// goes ahead without it.
void unclearedAssaultsAreCalledOffAsCombatEnds() {
  for (const bool occupied : {false, true})
    for (const int retreating : {0, 1, 2}) {
      const auto name = std::string(occupied ? "occupied" : "clear") + " sea, " +
                        std::to_string(retreating) + " transports retreated";
      auto s = fixture();
      for (const auto &n : {Id("1"), Id("2")}) {
        add(s, "transport" + n, "naval_transport", "japan", p14);
        add(s, "infantry" + n, "infantry", "japan", p14);
        attachCargo(s, "transport" + n, "infantry" + n);
      }
      Engine declaring(s, rules(), 2);
      for (int n = 0; n < 2; ++n)
        choose(declaring, "naval_declare_assault", [](const Action &a) {
          return a.parameters.require("zone").asString() == shantung;
        });
      choose(declaring, "end_phase");
      // As the naval battle in p14 could leave things: a destroyer scrambled
      // from Shantung's port stays, and transports retreated to p15.
      auto t = declaring.state().clone();
      if (occupied) {
        add(t, "destroyer", "destroyer", "kmt", p14);
        t.units.at("destroyer").commitments.insert(MarkKey(mark::naval_scramble_origin, "port"));
        t.facilities.insert_or_assign("port", {
            "port", facilityTypeNumber(t, "major_port"), zoneNumber(t, shantung), 0, {{MarkKey(mark::border, p14), 1}}});
      }
      for (int n = 1; n <= retreating; ++n) {
        auto &transport = t.units.at("transport" + std::to_string(n));
        transport.zone = t.units.at("infantry" + std::to_string(n)).zone =
            zoneNumber(t, "sea_p15");
        transport.turnFlags[mark::naval_retreated] = 1;
        transport.commitments.insert(mark::retreated);
      }
      Engine e(t, rules(), 2);
      e.setDiceTapeForTesting(std::vector<int>(80, 1));
      const bool calledOff = occupied || retreating == 2;
      std::string kinds;
      for (const auto &a : e.legalActions())
        kinds += " " + a.kind;
      check(offered(e, "end_phase") == calledOff &&
                offered(e, "naval_begin_assault") != calledOff,
            name + ": the assault's options are wrong:" + kinds);
      if (calledOff) {
        choose(e, "end_phase");
        // Political resolution (dice, a truce offer) follows before the phase
        // moves on.
        for (int step = 0;
             step < 20 && e.state().clock.phase == Phase::Combat; ++step) {
          if (e.state().chance)
            e.resolveChance();
          else
            choose(e, offered(e, "truce_decline_offer") ? "truce_decline_offer"
                                                        : "end_phase");
        }
        check(e.state().battles.empty() &&
                  e.state().clock.phase == Phase::NonCombatMovement &&
                  e.state().units.at("infantry1").carriedBy == "transport1" &&
                  e.state().units.at("infantry2").carriedBy == "transport2" &&
                  (!occupied || e.state().units.at("destroyer").zone == zoneNumber(e.state(), shantung)),
              name + ": Combat did not end with the assault called off");
        for (const auto &a : e.legalActions()) {
          for (const auto *key : {"unit", "cargo"})
            if (const auto *unit = a.parameters.find(key))
              check(!unit->isString() ||
                        unit->asString().rfind("infantry", 0) != 0,
                    name + ": called-off cargo may debark (" + a.kind + ")");
          const auto *unload = a.parameters.find("unload");
          check(!unload || !unload->asBool(),
                name + ": called-off cargo may be unloaded in port");
        }
        continue;
      }
      choose(e, "naval_begin_assault");
      finishBattles(e);
      check(isNation(e.state(), e.state().territories.at(zoneNumber(e.state(), shantung)).possessor, "japan") &&
                e.state().units.at("infantry2").zone == zoneNumber(e.state(), shantung) &&
                (retreating == 0
                     ? e.state().units.at("infantry1").zone == zoneNumber(e.state(), shantung)
                     : e.state().units.at("infantry1").carriedBy ==
                           "transport1"),
            name + ": the assault landed the wrong cargo");
    }
}
// A land battle in the assault's zone waits for a declared landing, but not for
// one called off; beginning it drops that assault, so the landing cannot join
// later (RCL-018). Waiting for it was a random-play dead end.
void calledOffAssaultsDoNotHoldUpLandBattles() {
  auto s = fixture();
  const Id origin = "land_china_hopeh";
  s.territories.at(zoneNumber(s, origin)).possessor = nationNumber(s, "japan");
  add(s, "transport", "naval_transport", "japan", p14);
  add(s, "amphibious", "infantry", "japan", p14);
  add(s, "overland", "infantry", "japan", origin);
  attachCargo(s, "transport", "amphibious");
  s.captureTurnStart();
  Engine declaring(s, rules(), 2);
  choose(declaring, "movement_route", [&](const Action &a) {
    return a.parameters.require("unit").asString() == "overland" &&
           canonicalJson(a.parameters.require("path")) ==
               canonicalJson(V(V::Array{V(origin), V(shantung)}));
  });
  choose(declaring, "naval_declare_assault", [](const Action &a) {
    return a.parameters.require("zone").asString() == shantung;
  });
  choose(declaring, "end_phase");
  // The transport has since retreated from p14 with its cargo.
  auto t = declaring.state().clone();
  t.units.at("transport").zone = t.units.at("amphibious").zone = zoneNumber(t, "sea_p15");
  t.units.at("transport").turnFlags[mark::naval_retreated] = 1;
  t.units.at("transport").commitments.insert(mark::retreated);
  Engine e(t, rules(), 2);
  e.setDiceTapeForTesting(std::vector<int>(80, 1));
  check(offered(e, "land_begin_battle") && !offered(e, "naval_begin_assault") &&
            !offered(e, "end_phase"),
        "A called-off assault held up the land battle in its zone");
  choose(e, "land_begin_battle");
  check(std::none_of(e.state().battles.begin(), e.state().battles.end(),
                     [](const auto &entry) {
                       return entry.second.flags.contains(
                           mark::amphibious_preparation);
                     }) &&
            e.state().units.at("amphibious").carriedBy == "transport",
        "Beginning the land battle did not call off the assault");
  finishBattles(e);
  check(offered(e, "end_phase"),
        "Combat could not end after the land battle");
}
} // namespace
void militiaNeitherAttackNorLeaveHomeBySea() {
  // Militia may not be used by the Attacker and start and end their movement
  // in their Home Country (RB); land moves already enforced both.
  auto s = fixture();
  add(s, "t", "naval_transport", "japan", p14);
  add(s, "i", "infantry", "japan", p14);
  add(s, "m", "militia", "japan", p14);
  attachCargo(s, "t", "i");
  attachCargo(s, "t", "m");
  Engine e(s, rules());
  const auto actions = e.legalActions();
  const auto declares = [&](const Id &cargo) {
    return std::any_of(actions.begin(), actions.end(), [&](const Action &a) {
      return a.kind == "naval_declare_assault" && a.parameters.require("cargo").asString() == cargo;
    });
  };
  check(declares("i") && !declares("m"), "Militia were offered an amphibious assault");
  auto noncombat = s.clone();
  noncombat.clock.phase = Phase::NonCombatMovement;
  const auto unloads = navalMovementActions(noncombat);
  const auto unloadsTo = [&](const Id &cargo, const Id &zone) {
    return std::any_of(unloads.begin(), unloads.end(), [&](const Action &a) {
      return a.kind == "naval_unload" && a.parameters.require("unit").asString() == cargo &&
             a.parameters.require("zone").asString() == zone;
    });
  };
  check(unloadsTo("i", beiping) && !unloadsTo("m", beiping),
        "Militia were carried out of their Home Country");
}
void militiaEndEachMovementAshoreAtHome() {
  // Militia start and end their movement in their Home Country (RB): they do
  // not board in Combat Movement, a ship carrying them may end its move or
  // berth only where they can land at home, and Noncombat Movement waits for
  // them to be ashore.
  auto s = fixture();
  for (const auto &[id, f] : loadScenario(std::filesystem::path(GWRL_SOURCE_DIR) /
                                          "game_content/scenarios/japan_china_1936").facilities)
    if (f.zone == zoneNumber(s, honshu) || f.zone == zoneNumber(s, "land_manchuria_rehe"))
      s.facilities.insert_or_assign(id, f);
  add(s, "t", "naval_transport", "japan", "sea_p15");
  add(s, "m", "militia", "japan", honshu);
  check(!navalLoadAllowed(s, "t", "m"), "Militia boarded in Combat Movement");
  s.clock.phase = Phase::NonCombatMovement;
  check(navalLoadAllowed(s, "t", "m"), "Militia could not board in Noncombat Movement");
  attachCargo(s, "t", "m");
  check(validateNavalRoute(s, {{"t"}, zoneNumbers(s, {"sea_p15", p16}), false, false, std::nullopt, std::nullopt}).allowed,
        "A ship could not carry militia along their Home Country's coast");
  check(!validateNavalRoute(s, {{"t"}, zoneNumbers(s, {"sea_p15", p14}), false, false, std::nullopt, std::nullopt}).allowed,
        "A ship carried militia to where they cannot land at home");
  const auto berths = [](const State &state) {
    std::set<Id> zones;
    for (const auto &a : navalOperationActions(state))
      if (a.kind == "naval_enter_port")
        zones.insert(zoneName(state, state.facilities.at(a.parameters.require("facility").asString()).zone));
    return zones;
  };
  check(berths(s).contains(honshu), "Militia aboard could not berth at home");
  // Rehe's major port opens onto P14, where no Japanese Home Country coast lies.
  auto rehe = s.clone();
  rehe.units.at("t").zone = rehe.units.at("m").zone = zoneNumber(rehe, p14);
  check(!berths(rehe).contains("land_manchuria_rehe"), "Militia aboard berthed abroad");
  auto empty = rehe.clone();
  empty.units.at("t").cargo.clear();
  empty.units.at("m").carriedBy.reset();
  empty.units.at("m").zone = zoneNumber(empty, honshu);
  check(berths(empty).contains("land_manchuria_rehe"), "Fixture lacks the foreign port to refuse");
  Engine e(s, rules());
  check(!offered(e, "end_phase"), "Noncombat Movement ended with militia aboard");
  choose(e, "naval_unload", [](const Action &a) { return a.parameters.require("unit").asString() == "m"; });
  check(offered(e, "end_phase"), "Militia ashore at home still held the phase");
  // A ship that ended a strategic move unloads only at its destination port.
  auto bound = s.clone();
  bound.units.at("t").cargo.clear();
  bound.units.at("m").carriedBy.reset();
  bound.units.at("m").zone = zoneNumber(bound, honshu);
  bound.units.at("t").turnFlags[MarkKey(mark::naval_strategic_destination, "facility_rehe_major_port")] = 1;
  check(!navalLoadAllowed(bound, "t", "m"), "Militia boarded a ship bound abroad");
  bound.units.at("t").turnFlags.clear();
  bound.units.at("t").turnFlags[MarkKey(mark::naval_strategic_destination, "facility_honshu_major_port")] = 1;
  check(navalLoadAllowed(bound, "t", "m"), "Militia could not board a ship bound home");
}
void militiaStepAshoreWhenTheirShipBerths() {
  // Entering port ends the ship's move, so militia aboard land in the port's
  // land zone, which port entry requires to be at home, while other cargo may
  // stay aboard. Other ships' militia may still unload once berthing begins.
  auto s = fixture(Phase::NonCombatMovement);
  for (const auto &[id, f] : loadScenario(std::filesystem::path(GWRL_SOURCE_DIR) /
                                          "game_content/scenarios/japan_china_1936").facilities)
    if (f.zone == zoneNumber(s, honshu))
      s.facilities.insert_or_assign(id, f);
  add(s, "t", "naval_transport", "japan", "sea_p15");
  add(s, "m", "militia", "japan", honshu);
  add(s, "i", "infantry", "japan", honshu);
  add(s, "u", "naval_transport", "japan", "sea_p15");
  add(s, "n", "militia", "japan", honshu);
  attachCargo(s, "t", "m");
  attachCargo(s, "t", "i");
  attachCargo(s, "u", "n");
  Engine e(s, rules());
  choose(e, "naval_enter_port", [](const Action &a) {
    return a.parameters.require("unit").asString() == "t" && !a.parameters.require("unload").asBool();
  });
  const auto &after = e.state().units;
  check(!after.at("m").carriedBy && after.at("m").zone == zoneNumber(e.state(), honshu), "Militia stayed aboard a berthed ship");
  check(after.at("i").carriedBy == "t", "Berthing without unloading landed other cargo");
  check(!offered(e, "end_phase"), "Noncombat Movement ended with militia aboard");
  choose(e, "naval_unload", [](const Action &a) { return a.parameters.require("unit").asString() == "n"; });
  check(offered(e, "end_phase"), "Militia ashore at home still held the phase");
}
// Units that are alike in every rule are asked about together in an attack
// (unitGroups), so how a unit came must leave no mark on it once it no longer
// binds the unit: when its nation's next turn begins.
void aRideLeavesNoMarkOnceTheNextTurnBegins() {
  auto s = fixture(Phase::NonCombatMovement);
  for (const auto &[id, f] : loadScenario(std::filesystem::path(GWRL_SOURCE_DIR) /
                                          "game_content/scenarios/japan_china_1936").facilities)
    if (f.zone == zoneNumber(s, honshu))
      s.facilities.insert_or_assign(id, f);
  for (const auto &ship : {Id("t"), Id("u")})
    add(s, ship, "naval_transport", "japan", "sea_p15");
  for (const auto &unit : {Id("stayed"), Id("unloaded"), Id("berthed")})
    add(s, unit, "infantry", "japan", honshu);
  Engine e(s, rules());
  const auto load = [&](const Id &ship, const Id &unit) {
    choose(e, "naval_load", [&](const Action &a) {
      return a.parameters.require("transport").asString() == ship && a.parameters.require("unit").asString() == unit;
    });
  };
  load("t", "unloaded");
  choose(e, "naval_unload");
  load("u", "berthed");
  choose(e, "naval_enter_port", [](const Action &a) {
    return a.parameters.require("unit").asString() == "u" && a.parameters.require("unload").asBool();
  });
  for (const auto &unit : {Id("unloaded"), Id("berthed")})
    check(!e.state().units.at(unit).carriedBy && !e.state().units.at(unit).gameFlags.empty(),
          "The unit was not carried, or nothing says so for the rest of its turn");
  auto next = e.state().clone();
  next.units.at("stayed").gameFlags[mark::air_allied_loaded_turn] = static_cast<int>(next.clock.playerTurnSerial + 1);
  ++next.clock.roundIndex;
  next.clock.playerTurnSerial += next.definition->turnOrder.size();
  for (auto &[nation, turns] : next.completedTurns)
    ++turns;
  rules()->beginTurn(next);
  for (const auto &unit : {Id("stayed"), Id("unloaded"), Id("berthed")})
    check(next.units.at(unit).gameFlags.empty(), "How " + unit + " came still marks it in the next turn");
}
// The zone an attack goes into: an assault's or attrition attack's zone, or the
// end of a move's or a flight's path; and the unit that attacks.
Id attackTarget(const Action &a) {
  if (const auto *zone = a.parameters.find("zone"))
    return zone->asString();
  if (const auto *path = a.parameters.find("path"))
    return path->asArray().back().asString();
  return {};
}
Id attackingUnit(const Action &a) {
  if (const auto *cargo = a.parameters.find("cargo"))
    return cargo->asString();
  if (const auto *unit = a.parameters.find("unit"))
    return unit->asString();
  return {};
}
std::optional<Action> attackInto(Engine &e, const Id &kind, const Id &unit, const Id &zone) {
  for (const auto &a : e.legalActions())
    if (a.kind == kind && attackingUnit(a) == unit && attackTarget(a) == zone)
      return a;
  return std::nullopt;
}
// An attack the menu no longer offers is refused by its own module too.
bool refusedByRcl024(const State &s, const Action &a) {
  auto copy = s.clone();
  try {
    rules()->apply(copy, a);
  } catch (const std::exception &x) {
    return std::string(x.what()) == partnerAttackedLand;
  }
  return false;
}
bool landAttackMarked(const State &s) {
  for (const auto &[id, n] : s.nations)
    for (const auto &[key, value] : n.turnFlags)
      if (key.base() == mark::land_attack)
        return true;
  return false;
}
// Game 5967 of the training run under the land-weighted score failed on 23
// November 2026 in its search, in game round 4: in Japan's Combat Movement,
// Japan declared an assault on Manchuria-Rehe, which the KMT held and which
// was Japan's at the start, with an Artillery aboard a Naval Transport in sea
// zone P14, and Dadao attacked Rehe with an Infantry from Suiyuan. Dadao's
// battle was won first, Rehe went back to Japan, and Japan's landing then
// registered a battle of Japan against Japan. RCL-024 (RB 7.1, page 43) lets
// only the first of the two attack a land zone in a Player Turn, by any means;
// the first may add attacks of its own, and the marks go when Combat ends.
void japanAndDadaoNeverAttackOneZone() {
  const Id rehe = "land_manchuria_rehe", suiyuan = "land_china_suiyuan",
           western = "land_manchuria_western", korea = "land_korea";
  auto s = fixture();
  ensureDadao(s);
  const auto kmt = nationNumber(s, "kmt"), dadao = nationNumber(s, "dadao");
  s.nations.at(dadao).atWarWith.insert(kmt);
  s.nations.at(kmt).atWarWith.insert(dadao);
  s.territories.at(zoneNumber(s, rehe)).possessor = kmt;
  s.territories.at(zoneNumber(s, suiyuan)).possessor = dadao;
  add(s, "transport", "naval_transport", "japan", p14);
  add(s, "artillery", "artillery", "japan", p14);
  attachCargo(s, "transport", "artillery");
  add(s, "dadao_infantry", "infantry", "dadao", suiyuan);
  add(s, "dadao_fighter", "fighter", "dadao", suiyuan);
  add(s, "japanese_infantry", "infantry", "japan", western);
  add(s, "advanced_artillery", "advanced_artillery", "japan", western);
  add(s, "air_transport", "air_transport", "japan", western);
  add(s, "paratrooper", "airborne_infantry", "japan", western);
  attachCargo(s, "air_transport", "paratrooper");
  add(s, "fighter", "fighter", "japan", korea);
  add(s, "defender", "infantry", "kmt", rehe);
  s.captureTurnStart();

  // Game 5967's order: Japan's assault first. Dadao may no longer attack
  // Rehe, on foot or by air; Japan may still attack it overland too.
  {
    Engine e(s, rules());
    const auto dadaoAttack = attackInto(e, "movement_route", "dadao_infantry", rehe);
    check(dadaoAttack && attackInto(e, "air_ground_attack", "dadao_fighter", rehe),
          "Dadao could not attack Rehe before Japan did");
    choose(e, "naval_declare_assault", [&](const Action &a) { return attackTarget(a) == rehe; });
    check(!attackInto(e, "movement_route", "dadao_infantry", rehe) &&
              !attackInto(e, "air_ground_attack", "dadao_fighter", rehe),
          "Dadao was offered an attack on the zone Japan's assault attacks");
    check(refusedByRcl024(e.state(), *dadaoAttack), "Dadao's stale attack on Rehe was not refused");
    const auto overland = attackInto(e, "movement_route", "japanese_infantry", rehe);
    check(bool(overland), "Japan could not add an overland attack to its own assault");
    e.step(*overland);
    check(!attackInto(e, "air_support", "dadao_fighter", rehe),
          "Dadao's fighter was offered to support Japan's battle");
  }

  // The other order: Dadao first. Japan may attack Rehe in no way, and still
  // attacks other zones; the marks go when the Combat Phase ends.
  Engine e(s, rules(), 3);
  e.setDiceTapeForTesting(std::vector<int>(200, 1));
  const auto assault = attackInto(e, "naval_declare_assault", "artillery", rehe);
  const std::vector<std::pair<Id, Id>> japanese = {{"movement_route", "japanese_infantry"},
                                                   {"air_ground_attack", "fighter"},
                                                   {"air_assault", "air_transport"},
                                                   {"land_declare_attrition", "advanced_artillery"}};
  check(bool(assault), "Japan could not declare its assault on Rehe");
  for (const auto &[kind, unit] : japanese)
    check(bool(attackInto(e, kind, unit, rehe)), "Japan could not make a " + kind + " on Rehe before Dadao");
  choose(e, "movement_route", [&](const Action &a) {
    return attackingUnit(a) == "dadao_infantry" && attackTarget(a) == rehe;
  });
  check(e.state().nations.at(dadao).turnFlags.contains(MarkKey(mark::land_attack, rehe)),
        "Dadao's attack on Rehe was not noted");
  check(!attackInto(e, "naval_declare_assault", "artillery", rehe),
        "Japan was offered an assault on the zone Dadao attacked");
  for (const auto &[kind, unit] : japanese)
    check(!attackInto(e, kind, unit, rehe), "Japan was offered a " + kind + " on the zone Dadao attacked");
  check(refusedByRcl024(e.state(), *assault), "Japan's stale assault on Rehe was not refused");
  check(bool(attackInto(e, "naval_declare_assault", "artillery", shantung)),
        "Dadao's attack on Rehe closed another zone to Japan");
  choose(e, "end_phase");
  finishBattles(e);
  choose(e, "end_phase");
  check(!landAttackMarked(e.state()), "RCL-024's marks outlived the Combat Phase");
}
// A blitz is an attack too: Japan's armour may not blitz into a zone Dadao
// attacked earlier in the turn, even after Dadao's battle there has ended.
void noBlitzIntoTheZoneTheOtherAttacked() {
  const Id rehe = "land_manchuria_rehe", western = "land_manchuria_western";
  auto s = fixture(Phase::Combat);
  ensureDadao(s);
  s.territories.at(zoneNumber(s, rehe)).possessor = nationNumber(s, "kmt");
  add(s, "armor", "light_armor", "japan", western);
  s.units.at("armor").turnFlags[mark::blitz_eligible] = 1;
  const RouteRequest blitz{"armor", zoneNumbers(s, {western, rehe}), MovementMode::Blitz, true};
  check(validateRoute(s, blitz).allowed, "Japan's armour could not blitz into Rehe");
  s.nations.at(nationNumber(s, "dadao")).turnFlags[MarkKey(mark::land_attack, rehe)] = 1;
  const auto refusal = validateRoute(s, blitz);
  check(!refusal.allowed && refusal.reason == partnerAttackedLand,
        "Japan's armour blitzed into the zone Dadao had attacked");
  const auto actions = MovementRules().actions(s);
  check(std::none_of(actions.begin(), actions.end(), [&](const Action &a) {
          return a.kind == "movement_route" && attackTarget(a) == rehe;
        }), "A blitz into the zone Dadao had attacked was offered");
}
int main() {
  try {
    for (const auto &[name, test] :
         std::vector<std::pair<std::string, std::function<void()>>>{
             {"uncontested assault and replay", uncontestedAssaultAndReplay},
             {"unevolved China lands only in China", unevolvedChinaLandsOnlyInChina},
             {"militia stay home at sea", militiaNeitherAttackNorLeaveHomeBySea},
             {"militia end movement ashore at home", militiaEndEachMovementAshoreAtHome},
             {"militia land when their ship berths", militiaStepAshoreWhenTheirShipBerths},
             {"a ride leaves no mark in the next turn", aRideLeavesNoMarkOnceTheNextTurnBegins},
             {"sea clearance", seaMustBeClearedBeforeAssault},
             {"waiting second wave", waitingArmorRemainsAboardUntilFoothold},
             {"waiting armor beside an attrition attack", waitingArmorFollowsTheArmyNotAnAttritionAttack},
             {"shore and coastal fire", shoreBombardmentAndCoastalFirstStrike},
             {"berthing", berthLocksMovementAndKeepsCargo},
             {"port unload alternatives", portUnloadAlternativeNeedsOwnedCargo},
             {"capture and scuttle", capturedShipRollPreservesDamage},
             {"temporary ship crew", temporaryCrewAndSkeletonRestriction},
             {"amphibious double casualties",
              amphibiousDoubleCasualtiesAndExemptions},
             {"damaged port evacuation",
              damagedPortEvacuationSuspendsAndResumesBombing},
             {"third-party evacuation fleet",
              thirdPartyEvacuationUsesFleetRolesAndPreservesBombing},
             {"active enemy attacks evacuation",
              activeEnemyAttacksEvacuationAndSelectionMayStop},
             {"evacuation attack and defense values",
              evacuationUsesAttackAndDefenseValues},
             {"evacuating submarine defense",
              evacuatingSubmarineMakesDefendingChoicesAndSubmerges},
             {"evacuation defensive air scramble",
              evacuationScramblesOnlySupportTheDefendingFleet},
             {"multinational evacuation casualties",
              multinationalOutsideFleetUsesActualCasualtyPolicies},
             {"current-turn outside fleet retreat",
              currentTurnOutsideFleetMayRetreatToItsRealEntrySea},
             {"isolated evacuation declaration",
              mandatoryEvacuationDoesNotMergeOrdinaryNavalDeclarations},
             {"separate evacuation seas",
              separateEvacuationSeasResolveBeforeCalendarResumes},
             {"shared shore casualty consent",
              sharedShoreCasualtiesNeedBothPolicies},
             {"aircraft and submarine declarations",
              carrierAircraftAndProtectedSubmarinesAreNotAssaultTargets},
             {"port unload movement lock", portUnloadCannotBecomeRailOrAirMove},
             {"Japan-to-China reinforcement and landing",
              [] { japanToChinaVoyageAndLanding("clear"); }},
             {"contested reinforcement and landing",
              [] { japanToChinaVoyageAndLanding("contested"); }},
             {"contested reinforcement retreat",
              [] { japanToChinaVoyageAndLanding("retreat"); }},
             {"berthing after mandatory returns",
              berthWaitsForMandatoryLandingAndWithdrawal},
             {"combined overland/amphibious preparation and retreat",
              adjacentLandAndAmphibiousAttacksResolveTogether},
             {"aircraft join a landing declared before them",
              aircraftJoinALandingDeclaredBeforeThem},
             {"actual naval air declaration",
              actualNavalAirDeclarationsKeepContextAndCombatPhase},
             {"patrol take-off range", patrolsStartOnlyFromWhereAircraftTakeOff},
             {"patrol attacks stay in their sea zone",
              patrollingAircraftAttackOnlyInTheirOwnSeaZone},
             {"declared patrol attacks are not offered again",
              declaredPatrolAttacksAreNotOfferedAgain},
             {"uncleared assaults are called off as Combat ends",
              unclearedAssaultsAreCalledOffAsCombatEnds},
             {"called-off assaults do not hold up land battles",
              calledOffAssaultsDoNotHoldUpLandBattles},
             {"Japan and Dadao never attack one zone (game 5967)",
              japanAndDadaoNeverAttackOneZone},
             {"no blitz into the zone the other attacked",
              noBlitzIntoTheZoneTheOtherAttacked}}) {
      test();
      std::cout << "PASS " << name << '\n';
    }
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
