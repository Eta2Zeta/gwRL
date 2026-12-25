#include "game/air.hpp"
#include "game/catalog.hpp"
#include "game/economy.hpp"
#include "game/land_combat.hpp"
#include "game/movement.hpp"
#include "game/politics.hpp"

#include <algorithm>
#include <functional>
#include <iostream>
#include <stdexcept>

namespace {
using namespace game::campaign;
const Id beiping = "land_china_beiping", hopeh = "land_china_hopeh",
         shensi = "land_china_shensi", shantung = "land_china_shantung",
         nanking = "land_china_nanking";
void check(bool ok, const std::string &why) {
  if (!ok)
    throw std::runtime_error(why);
}
State fixture(Phase phase = Phase::CombatMovement) {
  static const auto initial =
      loadScenario(std::filesystem::path(GWRL_SOURCE_DIR) /
                   "game_content/scenarios/japan_china_1936");
  auto s = initial.clone();
  s.units.clear();
  s.facilities.clear();
  s.construction.clear();
  s.repairs.clear();
  s.battles.clear();
  s.battleOrder.clear();
  s.decisions.clear();
  s.chance.reset();
  s.history.clear();
  s.clock.nationIndex = 2;
  s.clock.playerTurnSerial = 2;
  s.clock.phase = phase;
  s.completedTurns[nationNumber(s, "ccp")] = s.completedTurns[nationNumber(s, "mongolia")] = 1;
  s.territories.at(zoneNumber(s, beiping)).possessor = nationNumber(s, "japan");
  s.territories.at(zoneNumber(s, shantung)).possessor = nationNumber(s, "japan");
  s.territories.at(zoneNumber(s, hopeh)).possessor = nationNumber(s, "kmt");
  s.nations.at(nationNumber(s, "japan")).atWarWith.insert(nationNumber(s, "kmt"));
  s.nations.at(nationNumber(s, "kmt")).atWarWith.insert(nationNumber(s, "japan"));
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
  s.units.insert_or_assign(id, std::move(u));
}
std::shared_ptr<const Rules> rules() {
  return std::make_shared<PoliticsRules>(
      std::make_shared<MovementRules>(std::make_shared<LandCombatRules>(
          std::make_shared<AirRules>(std::make_shared<EconomyRules>()))));
}
Action select(
    const std::vector<Action> &actions, const Id &kind,
    const std::function<bool(const Action &)> &match = [](const Action &) {
      return true;
    }) {
  const auto a =
      std::find_if(actions.begin(), actions.end(),
                   [&](const auto &x) { return x.kind == kind && match(x); });
  if (a == actions.end())
    throw std::runtime_error("Missing action " + kind);
  return *a;
}
void choose(
    Engine &e, const Id &kind,
    const std::function<bool(const Action &)> &match = [](const Action &) {
      return true;
    }) {
  e.step(select(e.legalActions(), kind, match));
}
void declareRocket(Engine &e) {
  choose(e, "air_rocket_attack", [](const auto &a) {
    return a.parameters.require("target").asString() == "factory";
  });
  choose(e, "end_phase");
  choose(e, "air_begin_bombing");
}
void rocketRadarBeforeDamage() {
  auto s = fixture();
  add(s, "rocket", "strategic_rocket", "japan", beiping);
  s.facilities.insert_or_assign("factory", {"factory", facilityTypeNumber(s, "major_factory"), zoneNumber(s, hopeh), 0, {}});
  s.nations.at(nationNumber(s, "kmt")).technologyStages[technologyNumber(s, "radar")] = 4;
  Engine hit(s, rules());
  hit.setDiceTapeForTesting({1});
  declareRocket(hit);
  check(hit.state().chance && hit.state().chance->purpose == "air_rocket_aa",
        "Radar rocket AAA did not precede damage");
  hit.resolveChance();
  check(!hit.state().units.contains("rocket") &&
            hit.state().facilities.at("factory").damage == 0 &&
            hit.state().battles.empty(),
        "Intercepted rocket dealt damage or survived");
  Engine miss(s, rules());
  miss.setDiceTapeForTesting({12, 6});
  const auto initial = miss.serialize();
  declareRocket(miss);
  miss.resolveChance();
  check(miss.state().chance &&
            miss.state().chance->purpose == "air_bomb_damage",
        "Surviving rocket did not proceed to damage");
  miss.resolveChance();
  check(miss.state().facilities.at("factory").damage == 6 &&
            !miss.state().units.contains("rocket") &&
            miss.state().battles.empty(),
        "Rocket damage/one-use consumption incorrect");
  const auto replay =
      Engine::replay(s.definition, rules(), initial, miss.state().history);
  check(replay.exactReplayIdentity() == miss.exactReplayIdentity(),
        "Radar rocket replay diverged");
}
void rocketWithoutRadar() {
  auto s = fixture();
  add(s, "rocket", "strategic_rocket", "japan", beiping);
  s.facilities.insert_or_assign("factory", {"factory", facilityTypeNumber(s, "major_factory"), zoneNumber(s, hopeh), 0, {}});
  Engine e(s, rules());
  e.setDiceTapeForTesting({4});
  declareRocket(e);
  check(e.state().chance && e.state().chance->purpose == "air_bomb_damage",
        "Rocket faced AAA without Radar");
  e.resolveChance();
  check(e.state().facilities.at("factory").damage == 4 &&
            !e.state().units.contains("rocket") && e.state().battles.empty(),
        "Unopposed rocket did not finish as a consumed unit");
}
void selectedSurpriseBombingUsesFirstStrikeWithoutRemovingFacilityAA() {
  auto s=fixture();s.nations.at(nationNumber(s, "kmt")).powerStatus="major";
  s.nations.at(nationNumber(s, "japan")).turnFlags[mark::surprise_attack_available]=1;
  s.nations.at(nationNumber(s, "japan")).turnFlags[MarkKey(mark::surprise_attack_target, "kmt")]=1;
  add(s,"bomber","medium_bomber","japan",beiping);add(s,"escort","fighter","japan",beiping);
  add(s,"local","fighter","kmt",hopeh);add(s,"adjacent","fighter","kmt",shensi);
  s.territories.at(zoneNumber(s, shensi)).possessor=nationNumber(s, "kmt");s.facilities.insert_or_assign("base", {"base",facilityTypeNumber(s, "airbase"),zoneNumber(s, shensi),0,{}});
  s.facilities.insert_or_assign("factory", {"factory",facilityTypeNumber(s, "major_factory"),zoneNumber(s, hopeh),0,{}});s.captureTurnStart();
  Engine e(s,rules(),32);e.setDiceTapeForTesting({1,12,4,12,12});const auto checkpoint=e.serialize();
  choose(e,"land_select_surprise_zone",[](const auto& a){return a.parameters.require("zone").asString()==hopeh;});
  choose(e,"air_bomb",[](const auto& a){return a.parameters.require("target").asString()=="factory";});
  choose(e,"air_escort");choose(e,"end_phase");choose(e,"air_begin_bombing");
  check(e.state().decisions.back().kind=="air_interception"&&
        e.state().decisions.back().options.front().parameters.require("unit").asString()=="local",
        "Surprise bombing allowed an adjacent scrambling interceptor");
  choose(e,"air_intercept");
  check(e.state().chance&&e.state().chance->dice.size()==2,"Surprise bombing did not fire Japanese interception first strike separately");
  e.resolveChance();choose(e,"air_choose_casualty");
  check(!e.state().units.contains("local")&&e.state().units.contains("adjacent")&&
        e.state().chance&&e.state().chance->purpose=="air_bomb_damage",
        "Eliminated interceptor returned fire or adjacent aircraft joined Surprise bombing");
  e.resolveChance();check(e.state().chance&&e.state().chance->purpose=="air_facility_aa",
        "Strategic Surprise bombing incorrectly inherited the port-only inherent-AAA exemption");
  e.resolveChance();choose(e,"air_land");choose(e,"air_land");
  check(e.state().facilities.at("factory").damage==4&&e.state().battles.empty(),"Selected Surprise bombing did not complete");
  auto replay=Engine::replay(s.definition,rules(),checkpoint,e.state().history);
  check(replay.exactReplayIdentity()==e.exactReplayIdentity(),"Surprise interception first strike replay diverged");
}
void rocketRangeIgnoresAircraftInterceptionAndRequiresNoTransport() {
  auto s=fixture();add(s,"rocket","strategic_rocket","japan",beiping);
  add(s,"blocker","fighter","kmt",hopeh);s.facilities.insert_or_assign("factory", {"factory",facilityTypeNumber(s, "major_factory"),zoneNumber(s, shensi),0,{}});
  s.territories.at(zoneNumber(s, shensi)).possessor=nationNumber(s, "kmt");
  const auto actions=AirRules{}.actions(s);
  check(std::any_of(actions.begin(),actions.end(),[](const auto& a){return a.kind=="air_rocket_attack"&&
      a.parameters.require("zone").asString()==shensi;}),"Enemy fighter transit incorrectly screened a rocket's range");
  s.territories.at(zoneNumber(s, hopeh)).possessor=nationNumber(s, "ccp");
  const auto neutral=AirRules{}.actions(s);
  check(std::none_of(neutral.begin(),neutral.end(),[](const auto& a){return a.kind=="air_rocket_attack"&&
      a.parameters.require("zone").asString()==shensi;}),"A rocket fired over a nation neither at war nor Aligned");
  add(s,"ship","naval_transport","japan",beiping);attachCargo(s,"ship","rocket");
  const auto carried=AirRules{}.actions(s);
  check(std::none_of(carried.begin(),carried.end(),[](const auto& a){return a.kind=="air_rocket_attack";}),
        "A transported rocket fired directly from its transport");
}
void artilleryCityBombingStaysAdjacentAndBypassesAirDefence() {
  for(const auto& type:{Id("advanced_artillery"),Id("advanced_self_propelled_artillery")}) {
    auto s=fixture();add(s,"gun",type,"japan",shantung);add(s,"lift","heavy_air_transport","japan",shantung);
    add(s,"interceptor","fighter","kmt",nanking);
    add(s,"aaa","anti_aircraft_artillery","kmt",nanking);
    s.facilities.insert_or_assign("fort", {"fort",facilityTypeNumber(s, "fortification"),zoneNumber(s, nanking),0,{}});
    s.nations.at(nationNumber(s, "kmt")).technologyStages[technologyNumber(s, "radar")]=4;s.captureTurnStart();
    Engine e(s,rules(),77);e.setDiceTapeForTesting({6});const auto checkpoint=e.serialize();
    choose(e,"air_artillery_city_bomb");
    check(e.state().units.at("gun").zone == zoneNumber(e.state(), shantung)&&e.state().units.at("gun").movementRemaining==0&&
          e.state().units.at("gun").commitments.contains(mark::attrition),"City bombardment moved its artillery or retained movement");
    for(const auto& a:e.legalActions())check(a.kind!="air_artillery_city_bomb"&&
        !(a.kind=="land_declare_attrition"&&a.parameters.require("unit").asString()=="gun"),
        "City-bombarding artillery declared another mission");
    choose(e,"end_phase");choose(e,"air_begin_bombing");
    check(e.state().decisions.empty()&&e.state().chance&&e.state().chance->purpose=="air_bomb_damage"&&
          e.state().chance->dice.size()==1&&e.state().chance->dice.front().sides==6,
          "Artillery faced interception or rolled attrition hits instead of1D6 city damage");
    e.resolveChance();
    check(e.state().territories.at(zoneNumber(e.state(), nanking)).flags.at(mark::city_damage)==6&&e.state().battles.empty()&&
          !e.state().chance&&e.state().decisions.empty()&&e.state().units.at("gun").zone == zoneNumber(e.state(), shantung)&&
          e.state().units.contains("interceptor")&&e.state().units.contains("aaa"),
          "Artillery bombardment used aircraft AAA, fort attrition reduction, or a landing phase");
    choose(e,"end_phase");for(const auto& a:e.legalActions())check(
        !(a.kind=="movement_route"&&a.parameters.require("unit").asString()=="gun")&&
        !(a.kind=="air_load"&&a.parameters.require("cargo").asString()=="gun"),
        "City-bombarding artillery moved during Noncombat Movement");
    auto replay=Engine::replay(s.definition,rules(),checkpoint,e.state().history);
    check(replay.exactReplayIdentity()==e.exactReplayIdentity(),"Artillery city-bombing replay diverged");
  }
}
void artilleryCityBombingRequiresAnUnmovedStartingNeighbor() {
  for(int invalid=0;invalid<5;++invalid) {
    auto s=fixture();add(s,"gun",invalid==4?"artillery":"advanced_artillery","japan",shantung);s.captureTurnStart();
    if(invalid==0)s.units.at("gun").route=zoneNumbers(s, {shantung});
    if(invalid==1)s.units.at("gun").turnFlags[mark::placed_this_turn]=1;
    if(invalid==2)s.turnStart.units.erase("gun");
    if(invalid==3)s.units.at("gun").commitments.insert(mark::attrition);
    const auto options=AirRules{}.actions(s);
    check(std::none_of(options.begin(),options.end(),[](const auto& a){return a.kind=="air_artillery_city_bomb";}),
          "City bombardment ignored its unit, starting-adjacency, movement or once-per-turn condition");
  }
  auto distant=fixture();add(distant,"gun","advanced_artillery","japan",beiping);distant.captureTurnStart();
  for(const auto& a:AirRules{}.actions(distant))if(a.kind=="air_artillery_city_bomb")
    check(a.parameters.require("zone").asString()!=nanking,"Artillery bombarded a nonadjacent city");
}
void artilleryCityDestructionUsesTheExistingTechnologyChoice() {
  auto s=fixture();add(s,"gun","advanced_artillery","japan",shantung);s.captureTurnStart();
  s.territories.at(zoneNumber(s, nanking)).flags[mark::city_damage]=44;s.nations.at(nationNumber(s, "kmt")).technologyStages[technologyNumber(s, "radar")]=1;
  Engine e(s,rules());e.setDiceTapeForTesting({1});choose(e,"air_artillery_city_bomb");
  choose(e,"end_phase");choose(e,"air_begin_bombing");e.resolveChance();
  check(e.state().territories.at(zoneNumber(e.state(), nanking)).flags.at(mark::city_destroyed)==1&&
        e.state().decisions.back().kind=="air_destroyed_city_technology","Artillery city destruction omitted technology loss");
  choose(e,"air_choose_technology_loss");
  check(e.state().nations.at(nationNumber(e.state(), "kmt")).technologyStages.at(technologyNumber(e.state(), "radar"))==0&&e.state().battles.empty()&&
        e.state().units.contains("gun"),"Artillery city destruction did not complete after its technology choice");
}
void destroyedCityTechnologyChoice() {
  auto s = fixture();
  s.territories.at(zoneNumber(s, nanking)).possessor = nationNumber(s, "kmt");
  s.territories.at(zoneNumber(s, nanking)).flags[mark::city_damage] = 44;
  s.nations.at(nationNumber(s, "kmt")).technologyStages[technologyNumber(s, "radar")] = 1;
  s.nations.at(nationNumber(s, "kmt")).technologyStages[technologyNumber(s, "improved_logistics")] = 2;
  add(s, "bomber", "medium_bomber", "japan", shantung);
  s.captureTurnStart();
  Engine e(s, rules());
  e.setDiceTapeForTesting({1, 12});
  choose(e, "air_bomb", [](const auto &a) {
    return a.parameters.require("kind").asString() == "city" &&
           a.parameters.require("target").asString() == nanking;
  });
  choose(e, "end_phase");
  choose(e, "air_begin_bombing");
  check(e.state().chance->purpose == "air_bomb_damage",
        "City damage did not begin");
  e.resolveChance();
  check(e.state().territories.at(zoneNumber(e.state(), nanking)).flags.at(mark::city_destroyed) == 1 &&
            !e.state().decisions.empty() &&
            e.state().decisionPlayer() == "axis",
        "City destruction did not give attacker technology-loss choice");
  const auto restored = Engine::restore(s.definition, rules(), e.serialize());
  check(restored.planningKey() == e.planningKey(),
        "City technology-loss continuation did not survive checkpoint");
  choose(e, "air_choose_technology_loss", [](const auto &a) {
    return a.parameters.require("technology").asString() == "radar";
  });
  check(e.state().nations.at(nationNumber(e.state(), "kmt")).technologyStages.at(technologyNumber(e.state(), "radar")) == 0 &&
            e.state().nations.at(nationNumber(e.state(), "kmt")).technologyStages.at(
                technologyNumber(e.state(), "improved_logistics")) == 2,
        "City destruction changed unchosen technology");
}
State scrambledFixture() {
  auto s = fixture(Phase::Combat);
  s.territories.at(zoneNumber(s, shensi)).possessor = nationNumber(s, "kmt");
  s.captureTurnStart();
  add(s, "attacker", "infantry", "japan", hopeh);
  add(s, "defender", "infantry", "kmt", hopeh);
  add(s, "scrambler", "fighter", "kmt", shensi);
  s.facilities.insert_or_assign("base", {"base", facilityTypeNumber(s, "airbase"), zoneNumber(s, shensi), 0, {}});
  const auto id = registerLandBattle(s, zoneNumber(s, hopeh), nationNumber(s, "japan"), {"attacker"},
                                     {{"attacker", zoneNumber(s, beiping)}});
  beginAirDefence(s, id);
  check(!s.decisions.empty(), "Scramble choice missing");
  const auto choice = select(s.decisions.back().options, "air_scramble");
  AirRules{}.apply(s, choice);
  check(s.units.at("scrambler").zone == zoneNumber(s, hopeh),
        "Scrambled fighter did not reach defended battle");
  finishAirCombat(s, id);
  s.battles.clear();
  s.battleOrder.clear();
  return s;
}
void scrambleReturnAtPhaseEnd() {
  auto s = scrambledFixture();
  const int remaining = *s.units.at("scrambler").movementRemaining;
  check(s.units.at("scrambler").zone == zoneNumber(s, hopeh) &&
            s.units.at("scrambler").turnFlags.at(mark::scrambled) == 1,
        "Scrambler returned before all Combat Phase battles ended");
  AirRules{}.finishPhase(s);
  check(s.units.at("scrambler").zone == zoneNumber(s, shensi) &&
            s.units.at("scrambler").movementRemaining == remaining &&
            !s.units.at("scrambler").turnFlags.contains(mark::scrambled),
        "Surviving scrambler did not return without spending movement");
  auto bombed = scrambledFixture();
  applyFacilityBombDamage(bombed, "base", 1);
  AirRules{}.finishPhase(bombed);
  check(bombed.units.contains("scrambler") &&
            bombed.units.at("scrambler").zone == zoneNumber(bombed, shensi),
        "Scrambler could not return to friendly originating land after its "
        "base was damaged");
  auto captured = scrambledFixture();
  changePossession(captured, zoneNumber(captured, shensi), nationNumber(s, "japan"), PossessionCause::Capture,
                   nationNumber(s, "japan"));
  check(captured.units.contains("scrambler") &&
            captured.units.at("scrambler").zone == zoneNumber(captured, hopeh),
        "Scrambler was resolved before Combat Phase ended");
  AirRules{}.finishPhase(captured);
  check(!captured.units.contains("scrambler"),
        "Scrambler survived loss of its original base in a later battle");
}
void immediatePatrolLandingLoss() {
  auto s = fixture(Phase::Combat);
  s.territories.at(zoneNumber(s, beiping)).possessor = nationNumber(s, "kmt");
  s.territories.at(zoneNumber(s, nanking)).possessor = nationNumber(s, "japan");
  s.territories.at(zoneNumber(s, shantung)).possessor = nationNumber(s, "japan");
  s.territories.at(zoneNumber(s, hopeh)).possessor = nationNumber(s, "japan");
  s.captureTurnStart();
  add(s, "patrol", "fighter", "kmt", "sea_p14");
  auto &patrol = s.units.at("patrol");
  patrol.gameFlags[mark::on_map] = 1;
  patrol.gameFlags[mark::map_range] = 1;
  patrol.commitments.insert(mark::maritime_air_patrol);
  enforcePatrolLandingAvailability(s);
  check(s.units.contains("patrol"),
        "Patrol with held landing spot was eliminated");
  changePossession(s, zoneNumber(s, beiping), nationNumber(s, "japan"), PossessionCause::Capture, nationNumber(s, "japan"));
  check(!s.units.contains("patrol"),
        "Patrol survived immediate loss of its last landing spot");
}
void pairedAircraftBlitz() {
  auto s = fixture(Phase::Combat);
  add(s, "armor", "light_armor", "japan", beiping);
  add(s, "fighter", "fighter", "japan", beiping);
  auto &fighter = s.units.at("fighter");
  fighter.turnFlags[mark::blitz_eligible] = 1;
  fighter.commitments.insert(MarkKey(mark::blitz_with, "armor"));
  auto before = AirRules{}.actions(s);
  check(std::none_of(before.begin(), before.end(),
                     [](const auto &a) { return a.kind == "air_blitz"; }),
        "Aircraft blitzed before paired armor moved");
  auto &armor = s.units.at("armor");
  armor.zone = zoneNumber(s, hopeh);
  armor.commitments.insert(MarkKey(mark::blitz_from, beiping));
  armor.commitments.insert(MarkKey(mark::blitz_to, hopeh));
  const auto battle =
      registerLandBattle(s, zoneNumber(s, hopeh), nationNumber(s, "japan"), {"armor"}, {{"armor", zoneNumber(s, beiping)}});
  const auto remaining = *fighter.movementRemaining;
  const auto action = select(AirRules{}.actions(s), "air_blitz");
  AirRules{}.apply(s, action);
  check(s.units.at("fighter").zone == zoneNumber(s, hopeh) &&
            s.units.at("fighter").movementRemaining == remaining - 1 &&
            !s.units.at("fighter").turnFlags.contains(mark::blitz_eligible),
        "Paired aircraft blitz did not consume its route and eligibility");
  const auto &attackers = s.battles.at(battle).attackers;
  check(std::find(attackers.begin(), attackers.end(), "fighter") !=
            attackers.end(),
        "Aircraft blitz failed to join armor's pending battle");
}
// RB 10.5.1 (p64) forbids blitzing into a friendly-possessed land zone. When
// the paired armour's battle in an empty zone has been fought before its
// fighter follows, the zone is already the attacker's: the fighter stays, as a
// land companion does, instead of failing in recordLandAttack.
void noAircraftBlitzIntoCapturedZone() {
  auto s = fixture(Phase::Combat);
  add(s, "armor", "light_armor", "japan", beiping);
  add(s, "fighter", "fighter", "japan", beiping);
  auto &fighter = s.units.at("fighter");
  fighter.turnFlags[mark::blitz_eligible] = 1;
  fighter.commitments.insert(MarkKey(mark::blitz_with, "armor"));
  auto &armor = s.units.at("armor");
  armor.zone = zoneNumber(s, hopeh);
  armor.commitments.insert(MarkKey(mark::blitz_from, beiping));
  armor.commitments.insert(MarkKey(mark::blitz_to, hopeh));
  const auto action = select(AirRules{}.actions(s), "air_blitz");
  changePossession(s, zoneNumber(s, hopeh), nationNumber(s, "japan"), PossessionCause::Capture, nationNumber(s, "japan"));
  const auto after = AirRules{}.actions(s);
  check(std::none_of(after.begin(), after.end(),
                     [](const auto &a) { return a.kind == "air_blitz"; }),
        "Aircraft offered a blitz into the zone its armour already captured");
  bool refused = false;
  try {
    AirRules{}.apply(s, action);
  } catch (const std::runtime_error &e) {
    refused = std::string(e.what()) == "Cannot blitz into friendly land";
  }
  check(refused && s.units.at("fighter").zone == zoneNumber(s, beiping),
        "A stale blitz into the captured zone was not refused");
}
// An army and aircraft that attack a zone after their nation's bomber was sent
// to raid it fight the zone's defenders in a battle of their own (RB 9.1, 10.1).
void anAttackOnARaidedZoneIsABattleOfItsOwn() {
  for (const bool raidFirst : {true, false}) {
    auto s = fixture();
    add(s, "bomber", "medium_bomber", "japan", shantung);
    add(s, "army", "infantry", "japan", beiping);
    add(s, "support", "fighter", "japan", beiping);
    add(s, "defender", "infantry", "kmt", hopeh);
    s.facilities.insert_or_assign("factory", {"factory", facilityTypeNumber(s, "major_factory"), zoneNumber(s, hopeh), 0, {}});
    s.captureTurnStart();
    Engine e(s, rules());
    const auto raid = [&] {
      choose(e, "air_bomb", [](const auto &a) { return a.parameters.require("target").asString() == "factory"; });
    };
    if (raidFirst) raid();
    choose(e, "air_ground_attack", [](const auto &a) {
      return a.parameters.require("unit").asString() == "support" && a.parameters.require("path").asArray().back().asString() == hopeh;
    });
    choose(e, "movement_route", [](const auto &a) {
      return a.parameters.require("unit").asString() == "army" && a.parameters.require("path").asArray().back().asString() == hopeh;
    });
    if (!raidFirst) raid();
    check(e.state().battles.size() == 2, "The raid and the attack are not two combats");
    for (const auto &[id, b] : e.state().battles) {
      const bool mission = b.flags.contains(mark::air_mission);
      check(b.attackers == (mission ? std::vector<Id>{"bomber"} : std::vector<Id>{"support", "army"}) &&
                b.defenders == (mission ? std::vector<Id>{} : std::vector<Id>{"defender"}),
            "A unit of the attack is in the raid, or the attack meets no defender");
    }
    choose(e, "end_phase");
    const auto actions = e.legalActions();
    check(std::any_of(actions.begin(), actions.end(), [](const auto &a) { return a.kind == "air_begin_bombing"; }) &&
              std::any_of(actions.begin(), actions.end(), [](const auto &a) { return a.kind == "land_begin_battle"; }),
          "The attacker cannot choose which of the two combats comes first");
  }
}
// Only Advanced Artillery makes an attrition attack, a combat apart from any
// other in the zone (RB 10.5.3): aircraft neither join it nor are kept from an
// attack of their own.
void aircraftTakeNoPartInAnAttritionAttack() {
  auto s = fixture();
  add(s, "guns", "advanced_artillery", "japan", beiping);
  add(s, "plane", "fighter", "japan", beiping);
  add(s, "defender", "infantry", "kmt", hopeh);
  add(s, "enemy_plane", "fighter", "kmt", hopeh);
  s.captureTurnStart();
  Engine e(s, rules());
  choose(e, "land_declare_attrition", [](const auto &a) { return a.parameters.require("zone").asString() == hopeh; });
  const auto actions = e.legalActions();
  check(std::none_of(actions.begin(), actions.end(),
                     [](const auto &a) { return a.kind == "air_support" || a.kind == "air_screen_continue"; }),
        "An aircraft may join an attrition attack");
  choose(e, "air_ground_attack", [](const auto &a) { return a.parameters.require("path").asArray().back().asString() == hopeh; });
  check(e.state().battles.size() == 2, "An aircraft's attack beside an attrition attack is no battle of its own");
}
} // namespace
int main() {
  try {
    rocketRadarBeforeDamage();
    rocketWithoutRadar();
    selectedSurpriseBombingUsesFirstStrikeWithoutRemovingFacilityAA();
    rocketRangeIgnoresAircraftInterceptionAndRequiresNoTransport();
    artilleryCityBombingStaysAdjacentAndBypassesAirDefence();
    artilleryCityBombingRequiresAnUnmovedStartingNeighbor();
    artilleryCityDestructionUsesTheExistingTechnologyChoice();
    destroyedCityTechnologyChoice();
    scrambleReturnAtPhaseEnd();
    immediatePatrolLandingLoss();
    pairedAircraftBlitz();
    noAircraftBlitzIntoCapturedZone();
    anAttackOnARaidedZoneIsABattleOfItsOwn();
    aircraftTakeNoPartInAnAttritionAttack();
    std::cout << "14 air mission fixture groups passed\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
