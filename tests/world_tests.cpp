#include "world_helpers.hpp"

#include "game/catalog.hpp"
#include "game/economy.hpp"
#include "game/movement.hpp"
#include "game/naval.hpp"
#include "game/land_combat.hpp"
#include "game/air.hpp"
#include "game/politics.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using namespace world_test;

void setupAndRestore(const State& s) {
    check(s.definition->geography.require("nodes").asObject().size()==539 && s.territories.size()==381,
          "World scenario must use the full map");
    check(nationFaction(s,nationNumber(s,"vichy")).homeZones.size()==2 &&
          nationFaction(s,nationNumber(s,"free_france")).homeZones.empty(),"Successor Home Countries");
    check(s.nations.size()==70 && s.units.size()==551 && s.facilities.size()==302 && s.rails.size()==274,
          "Starting inventories disagree");
    check(s.construction.size()==17 && s.construction.at("queue_1_germany_battleship").remainingPayments==std::vector<int>{6,6},
          "Ship stage counted twice");
    int berthed=0, carried=0;
    for(const auto& [id,unit]:s.units) {
        if (unit.carriedBy) ++carried;
        if (auto dock=unit.gameFlags.argumentAfter(mark::in_port,"")) {
            ++berthed;
            check(s.facilities.at(*dock).zone==unit.zone,"Ship left outside its setup port");
        }
    }
    check(berthed==24 && carried==4,"Printed berths or carrier loads lost");
    check(s.nations.at(nationNumber(s,"japan")).treasury==16,"Regional cash leaked to world");
    check(originalNation(s,zoneNumber(s,"land_fiji"))==nationNumber(s,"fec"),"Default Pacific table ruling");
    check(railRegion(s,zoneNumber(s,"land_aus_queensland"))=="asia","Australian rail selection missing");
    const auto germany=nationNumber(s,"germany");
    auto c=catalogContext(s,germany);
    const auto& cat=*s.definition->catalog;
    check(!cat.purchaseEligibility("germany_major_medium_armor",c).allowed,"German armor appeared early");
    c.year=1938; c.month=7;
    check(cat.purchaseEligibility("germany_major_medium_armor",c).allowed,"July 1938 German armor absent");
    check(!cat.purchaseEligibility("germany_major_tiger_i",c).allowed,"Tiger needs technology");
    c.technologies.insert(technologyNumber(s,"heavy_armor"));
    check(cat.purchaseEligibility("germany_major_tiger_i",c).allowed,"German heavy armor unlock missing");
    auto game=Engine::start(s,worldRules(),7);
    check(game.state().currentNationName()=="germany","Incorrect first turn");
    auto restored=Engine::restore(s.definition,worldRules(),game.serialize());
    check(restored.serialize()==game.serialize(),"World save changed at reload");
    check(game.state().serialize()==canonicalJson(game.state().toJson()),"World state representations disagree");
    const auto start=game.state().planningKey();
    auto altered=game.state().clone();
    altered.world["income:usa"]=num(14);
    check(altered.planningKey()!=start,"World income not included in decision key");
}

void riverChoice(State s, bool continuous) {
    const auto who=nationNumber(s,"kmt");
    const auto path=zoneNumbers(s,{"land_tibet","land_china_sikang","land_china_yunnan","land_china_kweichow"});
    for (const auto zone:path) s.territories.at(zone).possessor=who;
    s.clock.nationIndex=7;
    s.clock.phase=Phase::NonCombatMovement;
    auto& unit=s.units.at("setup_kmt_land_china_nanking_infantry_1");
    unit.zone=unit.turnOrigin=path.front();
    s.captureTurnStart();
    auto result=validateRoute(s,{unit.id,path,MovementMode::StrategicRiver});
    check(result.allowed!=continuous,"Changing channel in a zone: "+result.reason);
    check(validateRoute(s,{unit.id,{path[0],path[1],path[2]},MovementMode::StrategicRiver}).allowed,
          "Continuous western route rejected");
    check(validateRoute(s,{unit.id,{path[0],path[1]},MovementMode::StrategicRiver}).allowed,
          "Single river link rejected");
}

void danishTransports(State s,bool allow) {
    const auto baltic=zoneNumber(s,"sea_a12"),north=zoneNumber(s,"sea_a10");
    const Id escort="setup_germany_sea_a12_torpedo_boat_destroyer_1";
    const Id ship="setup_germany_sea_a12_naval_transport_1";
    moveClock(s,0,0,Phase::NonCombatMovement);
    check(!unitClass(s,s.units.at(ship),knownUnitClasses(s).surface_warship),"Transport became a warship");
    check(validateNavalRoute(s,{{escort},{baltic,north}}).allowed,"German warship blocked");
    const auto together=validateNavalRoute(s,{{escort,ship},{baltic,north}});
    check(together.allowed==allow,"Mixed fleet ignored the Danish ruling: "+together.reason);
    Engine sailing(s,worldRules(),15);
    play(sailing,"naval_start_move","germany",{{"unit",ship}});
    const V direct=A{"sea_a12","sea_a10"};
    bool available=false;
    for(const auto& a:sailing.legalActions()) if(a.kind=="naval_route" &&
        canonicalJson(a.parameters.require("request").require("path"))==canonicalJson(direct)) {
        available=true;
        sailing.step(a);
        break;
    }
    check(available==allow && sailing.state().units.at(ship).zone==(allow?north:baltic),"Danish movement order");
    for(const Id nationId:{"germany","ussr","great_britain"}) {
        const auto n=nationNumber(s,nationId);
        const auto id=addUnit(s,nationId,"naval_transport","sea_a10","danish_"+nationId);
        const auto& u=s.units.at(id);
        const bool permitted=allow && nationId!="great_britain";
        check(mayPass(s,n,north,baltic,&u,false)==permitted && mayPass(s,n,baltic,north,&u,true)==permitted,
              "Transport rule changed with direction or movement type for "+nationId);
    }
}

void passages(State s) {
    auto z=[&](const Id& id){return zoneNumber(s,"sea_"+id);};
    const auto uk=nationNumber(s,"great_britain"),ger=nationNumber(s,"germany"),su=nationNumber(s,"ussr");
    const Id ship=addUnit(s,"germany","destroyer","sea_a44","forced");
    const Id sub=addUnit(s,"germany","submarine","sea_a44","silent");
    const Id cap=addUnit(s,"germany","battleship","sea_a44","capital");
    const auto& u=s.units.at(ship);
    const auto& submarine=s.units.at(sub);
    const auto& battleship=s.units.at(cap);
    moveClock(s,2,0,Phase::CombatMovement);
    check(mayPass(s,ger,z("a44"),z("m2"),&u,false),"Gibraltar closed at peace");
    check(!mayPass(s,uk,z("a10"),z("a12"),&u,false) && mayPass(s,uk,z("a10"),z("a12"),&submarine,false),
          "Danish neutrality ignored");
    check(!mayPass(s,ger,z("m7"),z("m10"),&battleship,false) && mayPass(s,ger,z("m7"),z("m10"),&u,false),
          "Neutral Turkey did not distinguish battleships");
    check(!mayPass(s,ger,z("a18"),z("a24"),&u,false),"Neutral access to St. Lawrence without consent");
    auto negotiation=s;
    moveClock(negotiation,2,0);
    Engine asks(negotiation,worldRules(),5);
    play(asks,"world_request_passage","germany",{{"passage","canal_st_lawrence"}});
    play(asks,"world_grant_passage","great_britain");
    check(mayPass(asks.state(),ger,z("a18"),z("a24"),&u,false),"Canal access not recorded");
    interrupt(asks,"world_revoke_passage","great_britain");
    check(!mayPass(asks.state(),ger,z("a18"),z("a24"),&u,false),"Access survived revocation");
    conflict(s,"germany","great_britain");
    check(!mayPass(s,ger,z("m8"),z("i5"),&submarine,false),"Submarine used a closed canal");
    check(!mayPass(s,ger,z("m7"),z("m10"),&u,false),"Belligerent passed neutral Turkey");
    check(!mayPass(s,ger,z("a44"),z("m2"),nullptr,false) &&
          !mayPass(s,ger,z("a44"),z("m2"),&u,true),"Supply or strategic crossing forced Gibraltar");
    check(mayPass(s,ger,z("a44"),z("m2"),&u,false),"Could not force closed strait");
    for (const auto& [id,unit]:s.units) if(unit.zone==z("m2") || unit.zone==z("a44")) {
        if (unit.owner!=ger) s.units.at(id).zone=s.units.at(id).turnOrigin=z("a35");
    }
    Engine gate(s,worldRules(),42);
    gate.setDiceTapeForTesting({8,3});
    sail(gate,ship,{"sea_a44","sea_m2"});
    check(gate.state().chance && gate.state().chance->purpose=="world_force_strait","No strait defense");
    gate.resolveChance();
    check(gate.state().decisions.back().nation=="great_britain","Coastal battery decision routed incorrectly");
    auto saved=Engine::restore(s.definition,worldRules(),gate.serialize());
    play(saved,"world_coastal_fire","great_britain");
    saved.resolveChance();
    check(!saved.state().units.contains(ship) && saved.state().battles.empty(),"Sunk ship continued route");
    sail(saved,sub,{"sea_a44","sea_m2"});
    check(saved.state().units.at(sub).zone==z("m2") && !saved.state().chance &&
          saved.state().decisions.empty(),"Guns shot at a submarine");
    auto captured=s;
    captured.territories.at(zoneNumber(s,"land_lower_egypt")).possessor=ger;
    check(!mayPass(captured,ger,z("i5"),z("m8"),&u,false) &&
          mayPass(captured,ger,z("i5"),z("m8"),nullptr,false),"Same-turn canal restriction on supply");
    check(!mayLand(s,z("p72"),zoneNumber(s,"land_aus_queensland")),"Assault crossed Great Barrier Reef");
    conflict(s,"ussr","germany");
    check(!mayPass(s,su,z("m10"),z("m7"),nullptr,false) &&
          mayPass(s,su,z("m10"),z("m7"),nullptr,false,nationNumber(s,"spanish_republicans")),
          "Soviet aid exception leaked to ordinary supply");
    const auto polar=addUnit(s,"ussr","submarine","sea_a9","north");
    const auto polar2=addUnit(s,"ussr","submarine","sea_a9","north2");
    moveClock(s,2,2,Phase::NonCombatMovement);
    Engine e(s,worldRules(),7);
    play(e,"world_special_sailing","ussr",{{"unit",polar},{"destination","sea_p1"}});
    check(e.state().units.at(polar).zone==z("p1") && !offered(e,"naval_start_move",polar) &&
          !specialSailing(e.state(),e.state().units.at(polar2),z("p1")),"Northern route capacity or cost");
    const auto baltic=addUnit(s,"ussr","submarine","sea_a14","baltic");
    Engine submarineCanal(s,worldRules(),8);
    play(submarineCanal,"world_special_sailing","ussr",{{"unit",baltic},{"destination","sea_a9"}});
    check(submarineCanal.state().units.at(baltic).movementRemaining==0,"Baltic shortcut left movement");
}

void drain(Engine& game,int limit=120) {
    for (int i=0;i<limit;++i) {
        if (game.state().chance) {game.resolveChance(); continue;}
        if (game.state().decisions.empty() && game.state().battles.empty()) return;
        const auto menu=game.legalActions();
        check(!menu.empty(),"Battle stalled");
        if (!game.state().decisions.empty()) game.step(menu.front());
        else {
            bool moved=false;
            for (const auto& a:menu) if (a.parameters.find("battle") &&
                (a.kind.ends_with("battle") || a.kind.starts_with("land_progress"))) {
                game.step(a);moved=true;break;
            }
            check(moved,"Missing battle progress");
        }
    }
    throw std::runtime_error("Battle did not settle before limit");
}

void nationalOperations(State s) {
    const auto germany=nationNumber(s,"germany"),france=nationNumber(s,"france"),su=nationNumber(s,"ussr");
    const auto origin=zoneNumber(s,"land_ger_bavaria"),target=zoneNumber(s,"land_fra_alsace_lorraine");
    moveClock(s,4,0,Phase::CombatMovement);
    s.world["poland_attacked"]=num(1);
    s.world["signed:molotov"]=num(1);
    Engine clashGame(s,worldRules(),1);
    const Id one=matching(*clashGame.legalActionMenu(),"world_border_clash","germany",
        {{"zone","land_fra_alsace_lorraine"}}).parameters.require("unit").asString();
    play(clashGame,"world_border_clash","germany",{{"unit",one}});
    const auto two=matching(*clashGame.legalActionMenu(),"world_border_clash","germany",
        {{"zone","land_fra_alsace_lorraine"}}).parameters.require("unit").asString();
    play(clashGame,"world_border_clash","germany",{{"unit",two}});
    const auto& b=clashGame.state().battles.begin()->second;
    check(clashGame.state().units.at(one).zone==origin && clash(clashGame.state(),b),"Clash moved troops");
    const auto infantry=*std::find_if(b.defenders.begin(),b.defenders.end(),[&](const auto& id) {
        return s.units.at(id).type==knownUnitTypes(s).infantry;
    });
    check(landCombatStats(clashGame.state(),b,infantry,false,1).threshold==7 &&
          landCombatStats(clashGame.state(),b,infantry,false,2).threshold==4,"Maginot infantry modifier");
    play(clashGame,"end_phase");
    auto miss=clashGame.clone();
    miss.setDiceTapeForTesting(std::vector<int>(24,12));
    drain(miss);
    play(miss,"end_phase");
    check(miss.state().units.at(one).zone==origin && !offered(miss,"movement_route",one) &&
        miss.state().territories.at(target).possessor==france,"Clash led to movement or capture");
    play(clashGame,"land_begin_battle");
    const auto& pending=clashGame.state();
    check(pending.chance && pending.chance->dice.size()==2,"Maginot first strike");
    clashGame.setDiceTapeForTesting({6,7});
    clashGame.resolveChance();
    play(clashGame,"land_take_casualty");
    play(clashGame,"land_take_casualty");
    drain(clashGame);
    check(!clashGame.state().units.contains(one) && !clashGame.state().units.contains(two) &&
        !clashGame.state().nations.at(germany).atWarWith.contains(france),"Clash casualties or declaration");

    auto east=s;
    moveClock(east,4,3,Phase::CombatMovement);
    Engine khalkhin(east,worldRules(),4);
    play(khalkhin,"world_border_clash","japan",{{"zone","land_usr_chita"}});
    play(khalkhin,"end_phase");
    khalkhin.setDiceTapeForTesting(std::vector<int>(24,12));
    drain(khalkhin);
    check(!khalkhin.state().nations.at(su).atWarWith.contains(nationNumber(s,"japan")),"Clash began general war");
    east.world["pact:nonaggression"]=num(1);
    check(!offered(Engine(east,worldRules(),1),"world_border_clash"),"Pact allowed border clash");

    Engine blitz(s,worldRules(),2);
    interrupt(blitz,"politics_declare_war","germany",{{"target","ussr"}});
    drain(blitz);
    play(blitz,"world_barbarossa");
    play(blitz,"world_blitzkrieg");
    const auto first=blitz.state();
    auto fighting=first;
    const auto moscow=zoneNumber(s,"land_usr_moscow");
    const auto armor=addUnit(fighting,"germany","medium_armor","land_usr_moscow","testArmor");
    const auto russian=addUnit(fighting,"ussr","infantry","land_usr_moscow","testInfantry");
    BattleState battle;
    battle.zone=moscow;battle.attacker=germany;battle.defender=su;
    battle.attackers={armor};battle.defenders={russian};
    battle.data=O{{"origins",O{{armor,"land_usr_kaluga_oblast"}}}};
    const int attack=catalogStats(fighting,fighting.units.at(armor).type,0,germany,moscow).attack.value();
    check(landCombatStats(fighting,battle,armor,true,1).threshold==attack-1 &&
          landCombatStats(fighting,battle,russian,false,2).threshold==4,
          "First sequence should have Barbarossa and city penalty");
    fighting.world["sequence_two"]=num(5);
    check(landCombatStats(fighting,battle,armor,true,1).threshold==attack-1 &&
          landCombatStats(fighting,battle,armor,true,2).threshold==attack &&
          landCombatStats(fighting,battle,russian,false,2).threshold==5,
          "Second sequence must retain the river penalty but waive the city penalty");
    play(blitz,"end_phase");
    play(blitz,"end_phase");
    for (const auto& a:blitz.legalActions()) if (a.kind=="movement_route")
        check(a.parameters.require("mode").asString()=="ordinary","Strategic move during first sequence");
    play(blitz,"end_phase");
    check(blitz.state().clock.phase==Phase::CombatMovement && secondSequence(blitz.state()) &&
        blitz.state().clock.playerTurnSerial==s.clock.playerTurnSerial && !offered(blitz,"naval_start_move") &&
        !offered(blitz,"world_blitzkrieg"),"Incorrect Blitzkrieg replay");
    auto saved=Engine::restore(s.definition,worldRules(),blitz.serialize());
    play(saved,"end_phase");play(saved,"end_phase");play(saved,"end_phase");
    check(saved.state().clock.phase==Phase::PlaceUnits &&
          saved.state().nations.at(germany).treasury==first.nations.at(germany).treasury,
          "Second sequence duplicated income or created a third");
    moveClock(s,10,0,Phase::CombatMovement);
    check(!offered(Engine(s,worldRules(),1),"world_blitzkrieg"),"Blitzkrieg after June 1941");
}

void sovietArtillery(State s) {
    const Id origin="land_usr_western_ukraine",city="land_usr_kiev",front="land_pol_east_poland";
    const auto ussr=nationNumber(s,"ussr"),germany=nationNumber(s,"germany");
    const auto target=zoneNumber(s,city),captured=zoneNumber(s,front);
    conflict(s,"ussr","germany");
    const auto gun=addUnit(s,"ussr","katyusha_rocket_artillery",origin,"katyusha");
    const auto tank=addUnit(s,"ussr","t_34",origin,"support");
    s.nations.at(ussr).technologyStages[technologyNumber(s,"advanced_artillery")]=4;
    s.nations.at(ussr).technologyStages[knownTechnologies(s).improved_factories]=4;
    s.territories.at(target).possessor=germany;
    s.territories.at(captured).possessor=germany;
    s.territories.at(zoneNumber(s,"land_pol_lubelskie")).possessor=germany;
    std::set<Id> clear;
    for (const auto& [id,u]:s.units)
        if (u.zone==target || u.zone==captured || u.zone==zoneNumber(s,"land_pol_lubelskie")) clear.insert(id);
    removePoliticalUnits(s,clear);
    moveClock(s,10,2,Phase::CombatMovement);
    auto moved=s;
    moved.units.at(gun).zone=zoneNumber(s,"land_usr_eastern_ukraine");
    Engine displaced(moved,worldRules(),34);
    check(!offered(displaced,"land_declare_attrition",gun) && !offered(displaced,"air_artillery_city_bomb",gun),
          "Relocated Katyusha fired from a different border");
    Engine fire(s,worldRules(),54);
    check(offered(fire,"land_declare_attrition",gun),"Missing Katyusha attrition attack");
    play(fire,"air_artillery_city_bomb","ussr",{{"unit",gun},{"zone",city}});
    check(!offered(fire,"movement_route",gun) && !offered(fire,"land_declare_attrition",gun),
          "Katyusha moved or attacked after firing");
    play(fire,"end_phase");
    play(fire,"air_begin_bombing");
    check(fire.state().chance && fire.state().chance->purpose=="air_bomb_damage" &&
          fire.state().chance->dice.size()==1 && fire.state().chance->dice[0].sides==6,
          "Katyusha must cause one die of city damage without return fire");
    fire.setDiceTapeForTesting({4});
    fire.resolveChance();
    check(fire.state().territories.at(target).flags.value(mark::city_damage)==4 &&
          fire.state().units.at(gun).zone==zoneNumber(s,origin) && fire.state().battles.empty(),
          "Katyusha city bombardment changed its position or lost damage");

    Engine attack(s,worldRules(),27);
    for(const auto& id:{tank,gun})
        play(attack,"movement_route","ussr",{{"unit",id},{"path",A{origin,front}}});
    check(!offered(attack,"air_artillery_city_bomb",gun),"A moving Katyusha bombarded a city");
    play(attack,"end_phase");
    play(attack,"land_begin_battle");
    for(int i=0;i<10 && !offered(attack,"land_pair_blitz",gun);++i){
        if(attack.state().chance)attack.resolveChance();
        else if(offered(attack,"land_pair_artillery"))play(attack,"land_pair_artillery");
        else if(offered(attack,"land_progress_battle"))play(attack,"land_progress_battle");
        else break;
    }
    play(attack,"land_pair_blitz","ussr",{{"unit",gun},{"armor",tank}});
    check(attack.state().units.at(gun).turnFlags.value(mark::blitz_eligible) &&
          attack.state().units.at(gun).commitments.contains(MarkKey(mark::blitz_with,tank)),
          "A surviving Katyusha could not follow blitzing armor");
    drain(attack);
    auto follow=Engine::restore(s.definition,worldRules(),attack.serialize(false));
    const Id next="land_pol_lubelskie";
    check(!offered(follow,"movement_route",gun),"Blitz companion moved ahead of the tank");
    for(const auto& id:{tank,gun})
        play(follow,"movement_route","ussr",{{"unit",id},{"mode","blitz"},{"path",A{front,next}}});
    check(follow.state().units.at(gun).zone==zoneNumber(s,next),"Blitz did not move the gun");
}

void panzergrenadiers(State s) {
    const Id origin="land_ger_eastern_germany",front="land_pol_west_poland";
    const auto z=zoneNumber(s,front);
    auto n=nationNumber(s,"germany");
    s.nations.at(n).technologyStages[technologyNumber(s,"advanced_mechanized_infantry")]=4;
    const auto leader=addUnit(s,"germany","panzergrenadier",origin,"foot");
    const auto companion=addUnit(s,"germany","mechanized_infantry",origin,"rider");
    std::set<Id> clear;
    for(const auto& [id,u]:s.units)if(u.zone==z)clear.insert(id);
    removePoliticalUnits(s,clear);
    conflict(s,"germany","poland");
    moveClock(s,10,0,Phase::CombatMovement);
    Engine e(s,worldRules(),41);
    for(const auto& id:{leader,companion})
        play(e,"movement_route","germany",{{"unit",id},{"path",A{origin,front}}});
    play(e,"end_phase");
    play(e,"land_begin_battle");
    check(!offered(e,"land_pair_blitz",companion),"Panzergrenadier gave mechanized infantry an armor pairing");
    drain(e);
    check(e.state().units.at(leader).turnFlags.value(mark::blitz_eligible) &&
          !e.state().units.at(companion).turnFlags.value(mark::blitz_eligible),"Independent blitz lost");
}

void sovietDefense(State s) {
    const auto su=nationNumber(s,"ussr"),germany=nationNumber(s,"germany");
    conflict(s,"ussr","germany");
    s.world["income:ussr"]=num(46);
    const auto a=zoneNumber(s,"land_usr_western_ukraine"),b=zoneNumber(s,"land_usr_eastern_ukraine");
    const auto c=zoneNumber(s,"land_usr_southern_ukraine");
    s.territories.at(b).possessor=s.territories.at(c).possessor=germany;
    const auto soldier=addUnit(s,"ussr","infantry","land_usr_western_ukraine","rifleman");
    const auto militia=addUnit(s,"ussr","militia","land_usr_western_ukraine","volunteer");
    const auto other=addUnit(s,"ussr","militia","land_usr_western_ukraine","secondvolunteer");
    moveClock(s,8,2,Phase::CombatMovement);
    s.world["soviet_limit"]=num(9);
    Engine game(s,worldRules(),41);
    check(!validateRoute(s,{militia,{a,b},MovementMode::Ordinary,true}).allowed,"Lone militia attacked");
    play(game,"movement_route","ussr",{{"unit",soldier},{"path",A{"land_usr_western_ukraine","land_usr_eastern_ukraine"}}});
    check(!germanTargetAllowed(game.state(),c),"Two counterattack zones");
    play(game,"movement_route","ussr",{{"unit",militia},{"path",A{"land_usr_western_ukraine","land_usr_eastern_ukraine"}}});
    check(!validateRoute(game.state(),{other,{a,b},MovementMode::Ordinary,true}).allowed,"Militia shared a partner");
    const auto& battle=game.state().battles.begin()->second;
    check(landCombatStats(game.state(),battle,militia,true,2).threshold==1,"Soviet militia attack value");
    moveClock(s,9,2,Phase::Combat);
    Engine earth(s,worldRules(),3);
    const auto action=matching(*earth.legalActionMenu(),"world_scorch_rail");
    earth.step(action);
    check(!earth.state().rails.contains(action.parameters.require("rail").asString()),"Scorched rail remained");
    const auto factory=matching(*earth.legalActionMenu(),"world_scorch_facility","ussr",{{"zone","land_usr_kiev"}});
    earth.step(factory);
    check(!earth.state().facilities.contains(factory.parameters.require("facility").asString()),"Scorched facility remained");
}

void expeditionTests(State s) {
    const auto ger=nationNumber(s,"germany"),it=nationNumber(s,"italy");
    auto start=Engine::start(s,worldRules(),123);
    const auto order=matching(start.legalActions(),"world_form_condor");
    const auto pilot=order.parameters.require("unit").asString();
    const auto initial=s.units.size();
    start.step(order);
    check(!start.state().units.contains(pilot) && start.state().nations.at(ger).treasury==15 &&
        !offered(start,"world_form_condor"),"Condor Legion duplicated the fighter or payment");
    play(start,"economy_finish_research");
    for(int i=0;i<4;++i) play(start,"end_phase");
    play(start,"world_send_expedition","germany",{{"zone","land_esp_galicia_and_leon"}});
    check(start.state().units.size()==initial &&
        start.state().units.at(pilot).owner==nationNumber(s,"spanish_nationalists"),"Legion did not change sides");
    auto following=start.state();
    moveClock(following,0,2,Phase::PlaceUnits);
    Engine recruit(following,worldRules(),2);
    recruit.setDiceTapeForTesting({12,12});
    for(int i=0;i<2;++i){
        play(recruit,"recruitment_roll","ussr",{{"beneficiary","spanish_republicans"}});
        recruit.resolveChance();
    }
    for (const auto& a:recruit.legalActions()) if (a.kind=="recruitment_roll")
        check(a.parameters.require("beneficiary").asString()!="spanish_republicans","Unlimited Condor bonus");
    following.world["spain"]="spanish_nationalists";
    following.units.at(pilot).turnFlags.clear();
    moveClock(following,1,0,Phase::NonCombatMovement);
    Engine recall(following,worldRules(),2);
    play(recall,"world_recall_expedition","germany",{{"unit",pilot},{"zone","land_ger_berlin"}});
    check(recall.state().units.at(pilot).owner==ger && recall.state().nations.at(ger).treasury==15,
        "Recalled Condor Legion did not reach Germany for free");

    auto africa=s;
    conflict(africa,"germany","great_britain");
    conflict(africa,"italy","great_britain");
    const auto austria=zoneNumber(s,"land_aut_austria");
    africa.territories.at(austria).possessor=ger;
    addUnit(africa,"germany","light_armor","land_ger_berlin","extraTank");
    moveClock(africa,2,0);
    Engine dak(africa,worldRules(),4);
    int count=0;
    while(offered(dak,"world_form_dak") && count++<9) play(dak,"world_form_dak");
    check(get(dak.state(),"dak_total")==7 && dak.state().nations.at(ger).treasury==15,"DAK force mix or maximum price");
    auto delivery=dak.state();
    moveClock(delivery,2,0,Phase::PlaceUnits);
    Engine route(delivery,worldRules(),3);
    const auto first=matching(route.legalActions(),"world_send_expedition","germany",{{"corps","dak"}});
    const auto id=first.parameters.require("unit").asString();
    route.step(first);
    if (offered(route,"world_supply_route")) play(route,"world_supply_route");
    while (offered(route,"world_allow_delivery")) play(route,"world_allow_delivery");
    if (route.state().chance) {
        route.setDiceTapeForTesting(std::vector<int>(40,12));
        while(route.state().chance) route.resolveChance();
    }
    check(route.state().units.contains(id) && africaCorps(route.state(),id) &&
          originalNation(s,route.state().units.at(id).zone)==it,"DAK transfer failed");
    auto killed=route.state();
    const auto type=killed.units.at(id).type;
    removePoliticalUnits(killed,{id});
    worldRules()->settle(killed);
    const auto replace=addUnit(killed,"germany",unitTypeName(s,type),"land_ger_berlin","replacement");
    moveClock(killed,3,0);
    Engine replacement(killed,worldRules(),3);
    play(replacement,"world_replace_dak","germany",{{"unit",replace}});
    check(replacement.state().nations.at(ger).treasury==14,"DAK replacement not debited");
}

void limitedWars(State s) {
    const auto ussr=nationNumber(s,"ussr"),gb=nationNumber(s,"great_britain"),fr=nationNumber(s,"france");
    const auto z=zoneNumber(s,"land_pol_east_poland");
    incorporateNation(s,nationNumber(s,"poland"),gb);
    s.world["income:ussr"]=num(19);
    moveClock(s,6,2,Phase::CombatMovement);
    check(sphere(s,z) && !sphere(s,zoneNumber(s,"land_china_sinkiang")) &&
          !sphere(s,zoneNumber(s,"land_mongolia_kobdo")),"Soviet sphere includes Chinese or Mongolian zones");
    Engine game(s,worldRules(),9);
    play(game,"movement_route","ussr",{{"path",A{"land_usr_western_ukraine","land_pol_east_poland"}}});
    check(!game.state().nations.at(ussr).atWarWith.contains(gb) && !game.state().battles.begin()->second.defenders.empty(),
          "Soviet exception started a global war or suppressed defense");
    const auto east=zoneNumber(s,"land_abyssinia");
    s.territories.at(east).possessor=nationNumber(s,"italy");
    s.world["abyssinia_victor"]="italy";
    addUnit(s,"france","infantry","land_french_somaliland","african");
    moveClock(s,6,5,Phase::CombatMovement);
    Engine local(s,worldRules(),12);
    play(local,"movement_route","france",{{"path",A{"land_french_somaliland","land_abyssinia"}}});
    check(!local.state().nations.at(fr).atWarWith.contains(nationNumber(s,"italy")),"Local conflict escalated");
}

void airRulings(State s,bool alternate) {
    const auto nanking=zoneNumber(s,"land_china_nanking");
    applyCityBombDamage(s,nanking,46);
    check(s.territories.at(nanking).flags.value(mark::city_destroyed)==int(alternate),"Nanking damage limit");
    const auto hopeh=zoneNumber(s,"land_china_hopeh"),shensi=zoneNumber(s,"land_china_shensi");
    applyRailBombDamage(s,hopeh,shensi,6);
    applyRailBombDamage(s,shensi,hopeh,6);
    const auto& rail=s.rails.at(railroadId(s,hopeh,shensi));
    check(rail.damageByEndpoint.at(hopeh)==1 && rail.damageByEndpoint.at(shensi)==2,"Reversed rail damage");
    const auto ccp=nationNumber(s,"ccp"),kmt=nationNumber(s,"kmt");
    const auto zone=zoneNumber(s,"land_china_hunan");
    std::set<Id> clear;
    for (const auto& [id,u]:s.units) if (u.zone==zone) clear.insert(id);
    removePoliticalUnits(s,clear);
    s.territories.at(zone).possessor=kmt;
    addUnit(s,"ccp","infantry","land_china_hunan","truceGuard");
    addUnit(s,"kmt","infantry","land_china_hunan","truceAttacker");
    auto abandoned=zoneNumber(s,"land_china_shantung");
    std::set<Id> withdrawn;
    for (const auto& [id,u]:s.units) if (u.zone==abandoned) withdrawn.insert(id);
    removePoliticalUnits(s,withdrawn);
    s.territories.at(abandoned).possessor=kmt;
    addUnit(s,"ccp","infantry","land_china_shantung","alone");
    moveClock(s,3,7,Phase::Combat);
    s.politics.chineseTruce=true;
    terminateChineseTruce(s,kmt);
    check(s.territories.at(abandoned).possessor==(alternate?kmt:ccp),"Withdrawn army retained the shared zone");
    Engine truce(s,worldRules(),17);
    truce.setDiceTapeForTesting({12,1,12,1});
    drain(truce);
    check(truce.state().territories.at(zone).possessor==(alternate?kmt:ccp),"Truce defender conquest");
}

void surpriseMovement(State s) {
    const auto japan=nationNumber(s,"japan");
    const Id start="sea_p15",ocean="sea_p14",city="land_china_nanking",other="land_china_shantung";
    moveClock(s,3,3,Phase::CombatMovement);
    conflict(s,"japan","kmt");
    conflict(s,"japan","ccp");
    const auto sea=zoneNumber(s,start);
    const auto ship=addUnit(s,"japan","naval_transport",start,"invasion");
    const auto first=addUnit(s,"japan","marine",start,"firstWave"),second=addUnit(s,"japan","marine",start,"secondWave");
    attachCargo(s,ship,first);attachCargo(s,ship,second);
    const auto route=zoneNumbers(s,{start,ocean});
    int normal=0;
    while (normal<6) {
        s.units.at(ship).turnFlags[mark::naval_movement_spent]=normal;
        if (!validateNavalRoute(s,{{ship},route,true}).allowed) break;
        ++normal;
    }
    check(normal>=1 && normal<6,"Standard transport movement");
    const auto plane=addUnit(s,"japan","fighter",start,"fighter");
    const auto deck=addUnit(s,"japan","fleet_carrier",start,"deck");
    attachCargo(s,deck,plane);
    const auto flight=zoneNumbers(s,{start,ocean,city});
    s.units.at(plane).movementRemaining=1;
    check(!validateFlight(s,plane,flight,true,true).allowed,"Ordinary carrier aircraft gained surprise reach");
    s.nations.at(japan).turnFlags[MarkKey(mark::surprise_attack_zone,city)]=1;
    check(validateFlight(s,plane,flight,true,true).allowed && !validateFlight(s,plane,flight,true,false).allowed &&
          !validateFlight(s,plane,zoneNumbers(s,{start,ocean,other}),true,true).allowed,
          "Wrong carrier bonus target");
    s.units.at(plane).movementRemaining=3;
    Engine strike(s,worldRules(),4);
    play(strike,"air_ground_attack","japan",{{"unit",plane},{"path",A{start,ocean,city}}});
    check(strike.state().units.at(plane).movementRemaining==2,"Aircraft bonus lost after launch");
    check(validateNavalRoute(s,{{ship},route,true}).allowed,"Assault transport denied its last sea");
    s.territories.at(zoneNumber(s,other)).possessor=nationNumber(s,"kmt");
    Engine invasion(s,worldRules(),5);
    sail(invasion,ship,{start,ocean});
    check(!offered(invasion,"end_phase") && invasion.state().world.contains("landing_due:"+ship),
          "Surprise transport did not owe a landing");
    for (const auto& a:*invasion.legalActionMenu())
        if (a.kind=="naval_declare_assault" && a.parameters.require("transport").asString()==ship)
            check(a.parameters.require("zone").asString()==city,"Wrong first beach offered");
    play(invasion,"naval_declare_assault","japan",{{"transport",ship},{"cargo",first},{"zone",city}});
    play(invasion,"naval_declare_assault","japan",{{"transport",ship},{"cargo",second},{"zone",other}});
    check(!invasion.state().world.contains("landing_due:"+ship),"Landing obligation persisted");
    auto dd=s;
    const auto destroyer=addUnit(dd,"japan","destroyer",start,"destroyer");
    const auto marine=addUnit(dd,"japan","marine","land_jap_kyushu","company");
    dd.nations.at(japan).turnFlags.erase(MarkKey(mark::surprise_attack_zone,city));
    dd.units.at(destroyer).turnFlags[mark::naval_movement_spent]=normal+1;
    check(!navalLoadAllowed(dd,destroyer,marine),"Marine boarded after full destroyer movement");
    dd.units.at(destroyer).turnFlags[mark::naval_movement_spent]=normal;
    dd.clock.phase=Phase::NonCombatMovement;
    check(navalLoadAllowed(dd,destroyer,marine),"Legal noncombat pickup rejected");
    Engine load(dd,worldRules(),6);
    play(load,"naval_load","japan",{{"unit",marine},{"transport",destroyer}});
    check(load.state().units.at(destroyer).movementRemaining==0 &&
          load.state().units.at(marine).zone==sea,"Loaded destroyer retained full speed");
}

void landingScreen(State s) {
    const Id from="sea_p15",water="sea_p14",beach="land_china_nanking";
    const auto cargo=addUnit(s,"japan","marine",from,"marine");
    const auto transport=addUnit(s,"japan","naval_transport",from,"invasion");
    const auto escort=addUnit(s,"japan","battleship",from,"escort");
    const auto guard=addUnit(s,"kmt","destroyer",water,"guard");
    attachCargo(s,transport,cargo);
    conflict(s,"japan","kmt");
    conflict(s,"japan","ccp");
    moveClock(s,3,3,Phase::CombatMovement);
    auto& flags=s.nations.at(nationNumber(s,"japan")).turnFlags;
    flags[MarkKey(mark::surprise_attack_zone,water)]=1;
    flags[MarkKey(mark::surprise_attack_target,"kmt")]=1;
    s.units.at(transport).turnFlags[mark::naval_movement_spent]=3;
    Engine e(s,worldRules(),5);
    play(e,"naval_start_move","japan",{{"unit",transport}});
    play(e,"naval_force_add","japan",{{"unit",escort}});
    for (const auto& a:e.legalActions()) if (a.kind=="naval_route" &&
        canonicalJson(a.parameters.require("request").require("path"))==canonicalJson(V(A{from,water}))) {
        e.step(a);
        break;
    }
    check(!offered(e,"naval_fight_together") && offered(e,"naval_screen_add",escort) &&
          !offered(e,"naval_screen_add",transport),"Bonus transport joined the screening force");
    play(e,"naval_screen_add","japan",{{"unit",escort}});
    play(e,"naval_screen_confirm","japan");
    check(waitingOnScreening(e.state(),transport),"Transport fought before screening");
    play(e,"end_phase");
    e.setDiceTapeForTesting({1,12,12});
    play(e,"naval_begin_battle");
    for (int i=0;i<16 && !e.state().battles.empty();++i) {
        if (e.state().chance) e.resolveChance();
        else if (offered(e,"naval_take_casualty",guard)) play(e,"naval_take_casualty","",{{"unit",guard}});
        else if (offered(e,"naval_progress_battle")) play(e,"naval_progress_battle");
        else throw std::runtime_error("Unfinished screening");
    }
    check(e.state().world.contains("landing_due:"+transport) && !offered(e,"end_phase"),
          "Bonus transport skipped the landing after screening");
    check(!e.state().units.contains(guard) && !waitingOnScreening(e.state(),transport) &&
          !e.state().units.at(transport).commitments.contains(mark::naval_combat),"Screening convoy failed");
    play(e,"naval_declare_assault","japan",{{"transport",transport},{"cargo",cargo},{"zone",beach}});
    play(e,"naval_begin_assault");
    play(e,"naval_finish_shore_selection");
    check(e.state().battles.size()==1 && e.state().battles.begin()->second.flags.value(mark::japanese_surprise_attack),
          "Surprise attack missed the linked land front");
}

void surpriseDeclaration(State s) {
    moveClock(s,4,0,Phase::CombatMovement);
    const Id start="sea_a42",at="sea_a43",end="sea_a39";
    const auto one=addUnit(s,"germany","destroyer",start,"firstHull");
    const auto two=addUnit(s,"germany","destroyer",start,"secondHull");
    const auto intruder=addUnit(s,"ussr","destroyer",at,"enemy");
    const auto actor=nationNumber(s,"germany");
    s.world["income:ussr"]=num(26);
    Engine e(s,worldRules(),7);
    play(e,"naval_start_move","germany",{{"unit",one}});
    play(e,"naval_force_add","germany",{{"unit",two}});
    for (const auto& a:e.legalActions()) if (a.kind=="naval_route" &&
        canonicalJson(a.parameters.require("request").require("path"))==canonicalJson(V(A{start,at,end}))) {
        e.step(a);
        break;
    }
    play(e,"naval_entry_peaceful","germany");
    play(e,"naval_entry_defender_declare","ussr");
    const auto& state=e.state();
    check(state.battles.size()==1 && state.battles.begin()->second.attacker==actor &&
          state.battles.begin()->second.stage=="naval_declared" && state.battles.begin()->second.attackers.size()==2 &&
          state.units.at(one).movementRemaining==0 && !offered(e,"naval_screen_add") &&
          state.units.at(two).zone==zoneNumber(s,at),"New war let part of entering fleet sail on");
    s.units.at(intruder).type=unitTypeNumber(s,"submarine");
    Engine submerged(s,worldRules(),8);
    sail(submerged,one,A{start,at,end});
    play(submerged,"naval_entry_peaceful","germany");
    play(submerged,"naval_entry_defender_declare","ussr");
    check(offered(submerged,"naval_reaction_engage") && !offered(submerged,"naval_reaction_decline"),
          "Declaring submarine could avoid combat");
    submerged.setDiceTapeForTesting({12,12});
    play(submerged,"naval_reaction_engage","ussr");
    while (submerged.state().chance) submerged.resolveChance();
    check(submerged.state().units.at(one).zone==zoneNumber(s,end),"Lone submarine pinned an entire fleet");

}

void portScenarios(State s,bool alternate) {
    const Id beach="land_fra_normandy",from="land_fra_picardy",water="sea_a22";
    const Id port="facility_normandy_major_shipyard_north";
    const auto ger=nationNumber(s,"germany");
    const auto berth=addUnit(s,"france","battleship",beach,"berthed");
    s.units.at(berth).gameFlags[MarkKey(mark::in_port,port)]=1;
    conflict(s,"germany","france");
    s.territories.at(zoneNumber(s,from)).possessor=ger;
    const auto plane=addUnit(s,"germany","tactical_bomber",from,"harbor");
    const auto blocker=addUnit(s,"germany","battleship",water,"blocker");
    moveClock(s,5,0,Phase::CombatMovement);
    Engine e(s,worldRules(),7);
    bool fromShore=false;
    for (const auto& a:*e.legalActionMenu()) if (a.kind=="naval_port_attack" && a.parameters.find("zone") &&
        a.parameters.require("unit").asString()==plane && a.parameters.require("zone").asString()==beach)
        fromShore=true;
    check(fromShore!=alternate,"Port approach setting");
    if (fromShore) {
        auto overland=e.clone();
        play(overland,"naval_port_attack","germany",{{"unit",plane},{"zone",beach},{"facility",port}});
        auto land=overland.state();
        land.clock.phase=Phase::Combat;
        Engine strike(land,worldRules(),29);
        play(strike,"naval_begin_battle");
        check(strike.state().chance && strike.state().chance->purpose=="naval_combat_roll",
              "Port strike from land stalled");
    }
    play(e,"naval_port_attack","germany",{{"unit",plane},{"sea",water},{"facility",port}});
    auto evacuation=e.state();
    evacuation.clock.phase=Phase::Combat;
    applyFacilityBombDamage(evacuation,port,1);
    for (const bool spent:{false,true}) {
        auto position=evacuation;
        if (spent) position.units.at(blocker).turnFlags[mark::naval_combat_turn]=int(position.clock.playerTurnSerial+1);
        Engine leave(position,worldRules(),71);
        play(leave,"naval_evacuate_port","france",{{"unit",berth}});
        check(offered(leave,"naval_intercept_evacuation")==(!spent || alternate),"Spent ship forced repeat battle");
        if (spent && !alternate) {
            play(leave,"naval_begin_battle");
            check(!leave.state().chance && offered(leave,"air_land",plane),"Empty port still fought evacuated ships");
            continue;
        }
        auto keep=Engine::restore(s.definition,worldRules(),leave.serialize(false));
        play(keep,"naval_keep_port_attack","germany");
        check(keep.state().battles.size()==2 && keep.state().chance &&
              keep.state().chance->dice.size()==1,"Aircraft fought in both battles");
        play(leave,"naval_intercept_evacuation","germany");
        check(leave.state().battles.size()==1 && leave.state().battles.begin()->second.attackers.size()==2 &&
              leave.state().chance && leave.state().chance->dice.size()==2,"Aircraft not diverted");
    }
    auto coast=s;
    const auto troop=addUnit(coast,"germany","infantry",beach,"invading");
    coast.clock.phase=Phase::Combat;
    const auto bid=registerLandBattle(coast,zoneNumber(s,beach),ger,{troop},{{troop,zoneNumber(s,from)}});
    Engine shore(coast,worldRules(),31);
    play(shore,"land_begin_battle");
    if (!alternate) {
        auto declined=shore.clone();
        play(declined,"land_keep_crew","france",{{"unit",berth}});
        check(declined.state().battles.at(bid).defenders.size()==1,"Declined port crew entered the fight");
        play(shore,"land_muster_crew","france",{{"unit",berth}});
    }
    while (offered(shore,"air_decline_scramble")) play(shore,"air_decline_scramble");
    if (offered(shore,"land_progress_battle")) play(shore,"land_progress_battle");
    check(shore.state().battles.at(bid).defenders.size()==2 && shore.state().chance,
          "Crew count "+std::to_string(shore.state().battles.at(bid).defenders.size())+" "+
              (shore.state().decisions.empty()?shore.state().battles.at(bid).stage:shore.state().decisions.back().kind));
    auto capture=s;
    moveClock(capture,4,4,Phase::PlaceUnits);
    const auto fec=nationNumber(s,"fec"),gb=nationNumber(s,"great_britain");
    conflict(capture,"fec","france");
    resolveCapturedPorts(capture,zoneNumber(s,beach),fec);
    capture.territories.at(zoneNumber(s,beach)).possessor=gb;
    Engine occupied(capture,worldRules(),10);
    occupied.setDiceTapeForTesting({11});
    play(occupied,"naval_roll_capture","great_britain",{{"unit",berth}});
    occupied.resolveChance();
    check(occupied.state().units.at(berth).owner==gb &&
          !occupied.state().units.at(berth).gameFlags.argumentAfter(mark::captured_port_pending),
          "Captured ship ignored the final land holder");
}

void coveringFire(State s) {
    const Id water="sea_a22",other="sea_a21",beach="land_fra_normandy";
    const auto ship=addUnit(s,"germany","naval_transport",water,"ship");
    const auto cargo=addUnit(s,"germany","infantry",water,"party");
    const auto support=addUnit(s,"germany","battleship",other,"fireSupport");
    s.units.at(ship).cargo={cargo};s.units.at(cargo).carriedBy=ship;
    FacilityState f;
    f.type=knownFacilityTypes(s).coastal_artillery;
    f.zone=zoneNumber(s,beach);
    for (const auto& where:{water,other}) {
        f.id="battery_"+where;
        f.flags.clear();f.flags[MarkKey(mark::border,where)]=1;
        s.facilities.emplace(f.id,f);
    }
    conflict(s,"germany","france");
    moveClock(s,5,0,Phase::CombatMovement);
    Engine e(s,worldRules(),7);
    play(e,"naval_declare_assault","germany",{{"zone",beach},{"cargo",cargo}});
    play(e,"end_phase");
    play(e,"naval_begin_assault");
    play(e,"naval_select_bombardment","germany",{{"unit",support}});
    play(e,"naval_finish_shore_selection");
    check(e.state().chance && e.state().chance->purpose=="naval_shore_roll","No coastal defense");
    const auto& shots=e.state().battles.begin()->second.data.require("shore_shots").asArray();
    std::set<Id> attacked;
    for (const auto& shot:shots) if (shot.require("owner").asString()=="germany") {
        check(shot.require("eligible").asArray().size()==1,"Coastal battery fired at both coasts");
        attacked.insert(shot.require("eligible").asArray().front().asString());
    }
    check(attacked==std::set<Id>{ship,support},"Wrong coastal defense targets");
}

void targetedLanding(State s) {
    const Id z="land_pol_west_poland";
    const auto marine=addUnit(s,"germany","marine",z,"beach");
    const auto armor=addUnit(s,"germany","medium_armor",z,"inland");
    const auto defending=addUnit(s,"poland","tank_destroyer",z,"defense");
    s.units.at(marine).commitments.insert(mark::amphibious_assault);
    moveClock(s,4,0,Phase::Combat);
    conflict(s,"germany","poland");
    s.nations.at(nationNumber(s,"poland")).player="allies";
    const auto b=registerLandBattle(s,zoneNumber(s,z),nationNumber(s,"germany"),{marine,armor},
        {{marine,zoneNumber(s,"sea_a12")},{armor,zoneNumber(s,"land_ger_eastern_germany")}});
    for (int die:{1,3}) {
        State hit=s;
        auto data=hit.battles.at(b).data.asObject();
        data["shots"]=A{O{{"unit",defending},{"nation","poland"},{"victim_attacker",true},
            {"target",num(2)},{"threshold",num(4)},{"target_classes",A{"vehicle_class"}}}};
        data["after_roll"]="retreat";data["rolling_phase"]="defender_fire";
        hit.battles.at(b).data=V(std::move(data));
        ChanceRequest request;
        request.purpose="land_combat_roll";request.continuation=b;request.dice={DieSpec{}};
        ChanceOutcome outcome;outcome.faces={{die}};
        LandCombatRules{}.applyChance(hit,request,outcome);
        check(!hit.decisions.empty(),"No landing casualty");
        const auto& d=hit.decisions.back();
        check(d.nation==(die==1?"poland":"germany") && d.options.size()==1 &&
              d.options.front().parameters.require("unit").asString()==(die==1?armor:marine),
              "Aimed and ordinary hits followed the same landing priority");
    }
}

void worldAirMissions(State s) {
    const Id base="land_ger_eastern_germany",front="land_pol_west_poland",warsaw="land_pol_warsaw";
    const auto ger=nationNumber(s,"germany"),pol=nationNumber(s,"poland");
    const auto aircraft=addUnit(s,"germany","air_transport",base,"plane");
    const auto para=addUnit(s,"germany","elite_airborne_infantry",base,"elite");
    moveClock(s,2,0,Phase::CombatMovement);
    Engine air(s,worldRules(),30);
    play(air,"air_load","germany",{{"unit",aircraft},{"cargo",para}});
    check(!validateFlight(air.state(),aircraft,zoneNumbers(s,{base,front,warsaw}),true,true).allowed,
          "Neutral airspace used as a shortcut");
    play(air,"air_assault","germany",{{"unit",aircraft},{"path",A{base,front}}});
    check(air.state().nations.at(ger).atWarWith.contains(pol),"Airborne assault missed the declaration");
    auto battle=air.state().battles.begin()->second;
    auto deployed=air.state();
    deployed.units.at(para).carriedBy.reset();
    check(landCombatStats(deployed,battle,para,true,1).threshold==3,"Elite airborne bonus counted twice");
    auto naval=s;
    const auto ship=addUnit(naval,"germany","naval_transport","sea_a12","transport");
    const auto army=addUnit(naval,"germany","infantry","sea_a12","cargo");
    naval.units.at(ship).cargo={army};naval.units.at(army).carriedBy=ship;
    Engine sea(naval,worldRules(),35);
    play(sea,"naval_declare_assault","germany",{{"transport",ship},{"cargo",army},{"zone",front}});
    check(sea.state().nations.at(ger).atWarWith.contains(pol),"Amphibious landing missed declaration");

    const auto r=addUnit(s,"germany","strategic_rocket",base,"testRocket");
    const auto infantry=addUnit(s,"germany","infantry",base,"testForce");
    conflict(s,"germany","poland");
    const auto path=zoneNumbers(s,{base,front});
    check(!validateRoute(s,{r,path,MovementMode::Ordinary,true}).allowed,"Rocket claimed empty land");
    Engine force(s,worldRules(),36);
    play(force,"movement_route","germany",{{"unit",infantry},{"path",A{base,front}}});
    check(validateRoute(force.state(),{r,path,MovementMode::Ordinary,true}).allowed,"Rocket could not follow troops");
    Engine launch(s,worldRules(),38);
    play(launch,"air_rocket_attack","germany",{{"unit",r},{"zone",warsaw},{"kind","city"}});
    auto after=launch.state();
    after.territories.at(zoneNumber(s,warsaw)).possessor=ger;
    after.clock.phase=Phase::Combat;
    Engine stop(after,worldRules(),39);
    play(stop,"air_recall_mission");
    check(!stop.state().chance && stop.state().battles.empty() && stop.state().units.contains(r) &&
          !stop.state().units.at(r).turnFlags.value(mark::rocket_launched),"Rocket fired after capture");

    auto heavy=addUnit(s,"germany","heavy_strategic_bomber",base,"superBomber");
    s.nations.at(ger).technologyStages[knownTechnologies(s).heavy_strategic_bombers]=4;
    std::set<Id> removed;
    for (const auto& [id,u]:s.units) if (u.owner==pol && isAircraft(s,u)) removed.insert(id);
    removePoliticalUnits(s,removed);
    Engine bombing(s,worldRules(),42);
    play(bombing,"air_bomb","germany",{{"unit",heavy},{"kind","city"},{"target",warsaw}});
    auto raid=bombing.state();
    raid.clock.phase=Phase::Combat;
    Engine fire(raid,worldRules(),43);
    play(fire,"air_begin_bombing");
    check(fire.state().chance && fire.state().chance->purpose=="air_bomb_damage","No city damage roll");
    fire.setDiceTapeForTesting(std::vector<int>(fire.state().chance->dice.size(),1));
    fire.resolveChance();
    check(fire.state().chance && fire.state().chance->purpose=="air_facility_aa","Missing city AA");
    fire.setDiceTapeForTesting({3});
    fire.resolveChance();
    drain(fire);
    check(!fire.state().units.contains(heavy),"City AA missed a heavy bomber on 3");
    raid.territories.at(zoneNumber(s,warsaw)).possessor=ger;
    Engine recall(raid,worldRules(),44);
    play(recall,"air_recall_mission");
    check(offered(recall,"air_land",heavy),"Captured city did not recall the bomber");
    play(recall,"air_land","germany",{{"unit",heavy},{"destination",base}});
    check(recall.state().battles.empty() && !recall.state().chance,"Cancelled raid still active");

    auto japan=s;
    const auto missile=addUnit(japan,"japan","strategic_rocket","land_china_shantung","missile");
    conflict(japan,"japan","kmt");
    moveClock(japan,1,3,Phase::CombatMovement);
    Engine invasion(japan,worldRules(),46);
    play(invasion,"air_rocket_attack","japan",{{"unit",missile},{"kind","city"},{"zone","land_china_nanking"}});
    check(invasion.state().nations.at(nationNumber(s,"japan")).atWarWith.contains(nationNumber(s,"ccp")),
          "Strategic attack on Chinese land did not trigger the wider war");
    check(income(invasion.state(),"great_britain")==13 && !get(invasion.state(),"oil_lost"),
          "Rocket fire should trigger the wider war without moving into land");
}

void chinaDeclarations(State s) {
    const auto japan=nationNumber(s,"japan"),ccp=nationNumber(s,"ccp"),kmt=nationNumber(s,"kmt");
    const auto city=zoneNumber(s,"land_china_nanking"),hopeh=zoneNumber(s,"land_china_hopeh");
    moveClock(s,1,3,Phase::CombatMovement);
    const auto single=[&](const State& state) {
        for (const auto& [who,n]:state.nations)
            if (who==kmt || who==ccp || isWarlord(nationName(state,who)))
                check(n.atWarWith.contains(japan),"Missing Chinese belligerent");
        check(income(state,"great_britain")==13 && income(state,"fec")==7 && income(state,"anzac")==5 &&
              income(state,"france")==7 && income(state,"usa")==11,"One Japanese declaration on China");
        check(get(state,"aggression:japan") && get(state,"declared:japan:ccp"),"Automatic declaration missing");
    };
    for (auto target:{city,hopeh}) {
        auto first=s;
        recordLandAttack(first,japan,target);
        single(first);
        recordLandAttack(first,japan,zoneNumber(s,"land_china_shensi"));
        single(first);
        check(get(first,"oil_lost")==1,"Oil trade lost twice in one turn");
    }
    auto declared=s;
    declareWar(declared,kmt,japan,DeclarationMode::MajorPowerDeclaration);
    check(!get(declared,"aggression:japan") && income(declared,"usa")==6,"KMT declaration raised US income");
    auto air=declared;
    recordBombing(air,japan,city);
    single(air);
    check(get(air,"oil_lost")==1,"A bomber moved into Chinese land without affecting oil");
    const Id piece=addUnit(declared,"japan","advanced_artillery","land_china_shantung","gun");
    moveClock(declared,2,3,Phase::CombatMovement);
    Engine gun(declared,worldRules(),4);
    play(gun,"land_declare_attrition","japan",{{"unit",piece},{"zone","land_china_nanking"}});
    single(gun.state());
    check(!get(gun.state(),"oil_lost"),"Stationary artillery charged a land move");
    auto indirect=s;
    indirect.territories.at(city).possessor=nationNumber(s,"siam");
    conflict(indirect,"japan","siam");
    indirect.nations.at(kmt).powerStatus="major";
    recordLandAttack(indirect,japan,city);
    single(indirect);
    check(indirect.nations.at(japan).turnFlags.value(MarkKey(mark::surprise_attack_target,"kmt")),
          "Automatic war with a major missed the first Allied target");
    auto british=s;
    moveClock(british,1,4,Phase::CombatMovement);
    british.territories.at(city).possessor=japan;
    conflict(british,"great_britain","japan");
    recordLandAttack(british,nationNumber(s,"great_britain"),city);
    for(const auto who:{"great_britain","anzac","fec"}) {
        const auto& other=british.nations.at(nationNumber(s,who)).atWarWith;
        check(other.contains(ccp) && !other.contains(kmt) && other.contains(originalNation(s,hopeh)),
              "Incorrect Commonwealth or Allied scope of the wider war");
    }
}

void japaneseAttacks(State s) {
    const auto japan=nationNumber(s,"japan"),usa=nationNumber(s,"usa");
    const auto near=zoneNumber(s,"sea_p15"),far=zoneNumber(s,"sea_p46");
    std::set<int> symbols{1,2,3,4,7,8,9,10,11,14,15,16,17,18,19,20,21,22,26,27,28,32,33,34,35,36,37,41,42,43,44,45,46,47,50,51};
    const auto& reach=s.definition->rules.require("kamikaze_range").asObject();
    check(reach.size()==symbols.size(),"Unexpected kamikaze marker count");
    for (int i:symbols) check(reach.contains("sea_p"+std::to_string(i)),"Missing kamikaze symbol P"+std::to_string(i));
    check(kamikazeRange(s,near)==1 && kamikazeRange(s,far)==4 && kamikazeAvailable(s)==0,"Premature Japanese attacks");
    conflict(s,"japan","usa");
    s.world["income:usa"]=num(63);
    moveClock(s,10,3,Phase::CombatMovement);
    const auto target=addUnit(s,"usa","destroyer","sea_p46","target");
    const auto capital=addUnit(s,"usa","battleship","sea_p46","warship");
    const auto outside=addUnit(s,"usa","destroyer","sea_p55","distant");
    const auto sub=addUnit(s,"usa","submarine","sea_p46","safe");
    Engine e(s,worldRules(),1);
    for (const auto& a:e.legalActions()) if (a.kind=="world_kamikaze")
        check(a.parameters.require("sea").asString()!="sea_p55","Outside kamikaze range");
    for (int i=0;i<2;++i) play(e,"world_kamikaze","japan",{{"sea","sea_p46"}});
    check(!offered(e,"world_kamikaze"),"Third Japanese attack in one calendar turn");
    play(e,"end_phase");play(e,"naval_begin_battle");
    check(e.state().chance && e.state().chance->dice.size()==2,"No first strike without aircraft");
    e.setDiceTapeForTesting({3,7});
    e.resolveChance();
    for(const auto& choice:e.legalActions())
        check(choice.parameters.require("unit").asString()!=sub,"Submarine targeted");
    play(e,"naval_take_casualty","japan",{{"unit",target},{"targeted",true}});
    play(e,"naval_take_casualty","usa",{{"unit",capital},{"targeted",false}});
    drain(e);
    check(e.state().units.at(capital).damage==1 && !e.state().units.contains(target) &&
        e.state().units.contains(sub) && e.state().units.contains(outside) &&
        e.state().units.size()==s.units.size()-1,"Japanese first strike consumed a piece or damaged a bystander");

    auto defense=s;
    const auto attacker=addUnit(defense,"usa","destroyer","sea_p15","attack");
    const auto defender=addUnit(defense,"japan","destroyer","sea_p15","defend");
    moveClock(defense,11,8,Phase::Combat);
    registerNavalBattle(defense,near,usa,{attacker},{},V(O{{"defenders",A{defender}},{"no_scramble",true}}));
    Engine guard(defense,worldRules(),5);
    play(guard,"naval_begin_battle");
    play(guard,"naval_kamikaze_defense","japan",{{"count",num(1)}});
    guard.setDiceTapeForTesting({1});
    guard.resolveChance();
    play(guard,"naval_take_casualty","japan",{{"unit",attacker}});
    drain(guard);
    check(guard.state().units.contains(defender) && kamikazeAvailable(guard.state())==1,"Defensive attack missed or spent twice");

    auto invasion=s;
    std::set<Id> clear;
    for(const auto& [id,u]:invasion.units) if(u.zone==near) clear.insert(id);
    removePoliticalUnits(invasion,clear);
    const auto ship=addUnit(invasion,"usa","naval_transport","sea_p15","invasion");
    const auto cargo=addUnit(invasion,"usa","infantry","land_usa_washington_dc","cargo");
    attachCargo(invasion,ship,cargo);
    moveClock(invasion,12,8,Phase::CombatMovement);
    Engine assault(invasion,worldRules(),19);
    play(assault,"naval_declare_assault","usa",{{"zone","land_jap_kyushu"},{"cargo",cargo}});
    play(assault,"end_phase");play(assault,"naval_begin_assault");
    play(assault,"naval_finish_shore_selection");
    play(assault,"naval_kamikaze_shore","japan",{{"count",num(1)}});
    assault.setDiceTapeForTesting({1,12,12,12});
    assault.resolveChance();
    play(assault,"naval_shore_casualty","japan",{{"unit",ship}});
    check(!assault.state().units.contains(cargo) && assault.state().battles.empty(),"Destroyed transport landed troops");
    s.world["kamikaze_total"]=num(5);
    check(kamikazeAvailable(s)==1,"Game total ignored");
    commitKamikaze(s,1);
    moveClock(s,13,3,Phase::CombatMovement);
    check(kamikazeAvailable(s)==0,"Reset game limit in new round");
}

void combinedOperations(State s) {
    auto n=[&](const Id& id){return nationNumber(s,id);};
    auto z=[&](const Id& id){return zoneNumber(s,id);};
    const auto uk=n("great_britain"),us=n("usa"),germany=n("germany");
    const Id normandy="land_fra_normandy",london="land_gbr_london",atlantic="sea_a22";
    conflict(s,"usa","germany");conflict(s,"great_britain","germany");
    s.world["income:usa"]=num(63);
    const auto usShip=addUnit(s,"usa","naval_transport",atlantic,"usShip");
    const auto ukShip=addUnit(s,"great_britain","naval_transport",atlantic,"ukShip");
    const auto ukHeavy=addUnit(s,"great_britain","heavy_cruiser",atlantic,"ukGuns");
    const auto british=addUnit(s,"great_britain","infantry",london,"ukInfantry");
    const auto american=addUnit(s,"usa","marine",london,"usInfantry");
    const auto air=addUnit(s,"usa","air_transport",london,"usPlane");
    const auto para=addUnit(s,"great_britain","airborne_infantry",london,"ukPara");
    const auto leftBehind=addUnit(s,"great_britain","marine",london,"ukPlaced");
    s.units.at(leftBehind).turnFlags[mark::placed_this_turn]=1;
    s.territories.at(z(normandy)).possessor=germany;
    std::set<Id> old;
    for(const auto& [id,u]:s.units) if(u.zone==z(normandy))old.insert(id);
    removePoliticalUnits(s,old);
    assignSeats(s,setup(s).require("seats").require("6").asObject());
    moveClock(s,12,8,Phase::CombatMovement);
    check(!offered(Engine(s,worldRules(),1),"world_propose_overlord"),"Overlord in 1942");
    moveClock(s,13,8,Phase::CombatMovement);
    Engine e(s,worldRules(),2);
    play(e,"world_propose_overlord","usa",{{"zone",normandy}});
    check(e.state().decisions.back().nation=="great_britain" && !offered(e,"world_join_overlord",leftBehind),
          "Commonwealth consent or placement restriction missing");
    auto veto=e.clone();
    play(veto,"world_decline_overlord","great_britain");
    check(!veto.state().world.contains("overlord_round"),"Declined plan spent the operation");
    for (const auto& id:{british,ukShip,ukHeavy,para}) play(e,"world_join_overlord","great_britain",{{"unit",id}});
    play(e,"world_approve_overlord","great_britain");
    check(!offered(e,"naval_load",leftBehind),"USA could take an uncommitted British soldier");
    play(e,"naval_start_move","usa",{{"unit",ukShip}});
    check(e.state().decisions.back().nation=="usa","Delegated British transport returned the picker to Britain");
    play(e,"naval_cancel_move","usa");
    play(e,"naval_load","usa",{{"transport",usShip},{"unit",british}});
    play(e,"naval_load","usa",{{"transport",ukShip},{"unit",american}});
    play(e,"naval_declare_assault","usa",{{"transport",usShip},{"cargo",british},{"zone",normandy}});
    play(e,"naval_declare_assault","usa",{{"transport",ukShip},{"cargo",american},{"zone",normandy}});
    play(e,"air_load","usa",{{"unit",air},{"cargo",para}});
    play(e,"air_assault","usa",{{"unit",air}});
    check(e.state().battles.size()==2,"Joint assault or air task split");
    auto resumed=Engine::restore(s.definition,worldRules(),e.serialize(false));
    play(resumed,"end_phase");
    play(resumed,"naval_begin_assault");
    play(resumed,"naval_select_bombardment","usa",{{"unit",ukHeavy}});
    play(resumed,"naval_finish_shore_selection");
    resumed.setDiceTapeForTesting(std::vector<int>(18,12));
    drain(resumed);
    check(resumed.state().territories.at(z(normandy)).possessor==us &&
          resumed.state().units.at(british).owner==uk && resumed.state().units.at(american).owner==us &&
          resumed.state().units.at(para).owner==uk,"Overlord ownership or command lost");
    play(resumed,"end_phase");
    check(!offered(resumed,"naval_start_move",ukShip),"British transport moved again");
    auto next=resumed.state();
    moveClock(next,14,8,Phase::CombatMovement);
    check(!offered(Engine(next,worldRules(),4),"world_propose_overlord"),"Second Overlord");
}

void commonwealthFleet(State s) {
    const Id water="sea_a54",dest="sea_a52";
    const auto gb=nationNumber(s,"great_britain"),east=nationNumber(s,"fec"),south=nationNumber(s,"anzac");
    for (const Id who:{"great_britain","fec","anzac"}) conflict(s,who,"germany");
    moveClock(s,5,4,Phase::CombatMovement);
    const auto first=addUnit(s,"great_britain","destroyer",water,"group1");
    const auto second=addUnit(s,"fec","destroyer",water,"group2");
    const auto third=addUnit(s,"anzac","battleship",water,"group3");
    const auto german=addUnit(s,"germany","destroyer",dest,"guard");
    const auto submarine=addUnit(s,"germany","submarine",water,"interceptor");
    const auto before=zoneNumber(s,water),after=zoneNumber(s,dest);
    check(inSupply(s,gb,before) && inSupply(s,east,before),"Fleet has no separate supply paths");
    check(validateNavalRoute(s,{{first,second},{before,after},true}).allowed,"Mixed fleet rejected");
    Engine game(s,worldRules(),7);
    play(game,"naval_start_move","fec",{{"unit",second}});
    play(game,"naval_force_add","great_britain",{{"unit",first}});
    check(!offered(game,"naval_force_add",submarine),"Foreign escort entered the fleet");
    for (const auto& a:game.legalActions()) if (a.kind=="naval_route" &&
        canonicalJson(a.parameters.require("request").require("path"))==canonicalJson(V(A{water,dest}))) {
        game.step(a);break;
    }
    check(game.state().chance && game.state().chance->purpose=="world_interdiction","Missing first homeland supply");
    game.setDiceTapeForTesting({1,12});
    game.resolveChance();
    check(game.state().chance && game.state().chance->purpose=="world_interdiction" &&
          game.state().units.at(second).zone==before,"Mixed fleet sailed after one supply check");
    game.resolveChance();
    check(navalSupplyCut(game.state(),east,before) && !navalSupplyCut(game.state(),gb,before) &&
          game.state().units.at(first).zone==after && game.state().units.at(second).zone==after &&
          game.state().units.at(first).movementRemaining>game.state().units.at(second).movementRemaining,
          "One supply roll changed the other constituent");
    auto reinforced=game.state();
    reinforced.units.at(third).zone=after;
    const auto id=registerNavalBattle(reinforced,after,south,{third},{{third,before}},V(O{{"defenders",A{german}}}));
    const auto& battle=reinforced.battles.at(id);
    check(reinforced.battles.size()==1 && battle.attackers.size()==3 && battle.defenders.size()==1,
          "Reinforcing ANZAC split one combat");
    auto deck=s;
    conflict(deck,"usa","germany");
    const auto fighter=addUnit(deck,"anzac","fighter",water,"deckPlane");
    const auto own=addUnit(deck,"fec","light_carrier",water,"carrier1");
    const auto allied=addUnit(deck,"usa","light_carrier",water,"carrier2");
    check(airLandingAvailable(deck,fighter,own) && !airLandingAvailable(deck,fighter,allied),
          "Aircraft landed on a foreign major power’s carrier");
    const auto transport=addUnit(deck,"fec","naval_transport",water,"carrier3");
    const auto troop=addUnit(deck,"great_britain","infantry","land_cape_town","rider");
    deck.clock.phase=Phase::NonCombatMovement;
    Engine load(deck,worldRules(),4);
    play(load,"naval_load","great_britain",{{"transport",transport},{"unit",troop}});
    check(offered(load,"naval_unload",troop),"British unit stuck aboard Commonwealth transport");
}

void jointCommonwealth(State s) {
    const auto london=zoneNumber(s,"land_gbr_london"),target=zoneNumber(s,"land_ger_western_germany");
    const auto a=addUnit(s,"fec","infantry",zoneName(s,target),"indian");
    const auto b=addUnit(s,"anzac","infantry",zoneName(s,target),"australian");
    conflict(s,"fec","germany");conflict(s,"anzac","germany");conflict(s,"great_britain","germany");
    std::set<Id> old;
    for (const auto& [id,u]:s.units) if (u.zone==target && id!=a && id!=b) old.insert(id);
    removePoliticalUnits(s,old);
    moveClock(s,12,4,Phase::Combat);
    auto battle=registerLandBattle(s,target,nationNumber(s,"fec"),{a},{{a,london}});
    check(s.battles.at(battle).attacker==nationNumber(s,"fec"),"FEC alone lost command");
    auto second=registerLandBattle(s,target,nationNumber(s,"anzac"),{b},{{b,london}});
    check(battle==second && s.battles.at(battle).attackers.size()==2 &&
          s.battles.at(battle).attacker==nationNumber(s,"great_britain"),"Commonwealth attacks split");
    Engine capture(s,worldRules(),3);
    drain(capture);
    check(capture.state().territories.at(target).possessor==nationNumber(s,"great_britain"),
          "Joint Commonwealth attack failed to give Britain the land");
}

void americanWaters(State s) {
    auto z=[&](const Id& id){return zoneNumber(s,"sea_"+id);};
    const auto usa=nationNumber(s,"usa");
    moveClock(s,2,8,Phase::CombatMovement);
    const auto ship=addUnit(s,"usa","destroyer","sea_a40","duty");
    NavalRouteRequest panama{{ship},{z("a40"),z("p76")},true};
    check(!validateNavalRoute(s,panama).allowed,"US navy moved below 35");
    auto coastal=s;
    const auto soviet=addUnit(coastal,"ussr","destroyer","sea_p76","monroe");
    Engine doctrine(coastal,worldRules(),37);
    sail(doctrine,ship,{"sea_a40","sea_p76"});
    const auto& skirmish=doctrine.state();
    check(skirmish.battles.size()==1 &&
          skirmish.battles.begin()->second.defenders==std::vector<Id>{soviet} &&
          !skirmish.nations.at(usa).atWarWith.contains(nationNumber(s,"ussr")) &&
          income(skirmish,"usa")==6,"Monroe defense was treated as a declaration");
    play(doctrine,"end_phase");
    play(doctrine,"naval_begin_battle");
    s.world["income:usa"]=num(35);
    check(!validateNavalRoute(s,panama).allowed,"Peacetime Panama access");
    auto duty=s;
    const auto guard=addUnit(duty,"usa","destroyer","sea_a25","guard");
    Engine protecting(duty,worldRules(),27);
    sail(protecting,guard,{"sea_a25","sea_a18","sea_a19"});
    check(escorting(protecting.state().units.at(guard)),"Peacetime convoy duty was not enforced");
    s.world["income:usa"]=num(63);
    check(validateNavalRoute(s,panama).allowed,"USA at wartime income cannot use Panama");
    s.world["income:usa"]=num(6);
    moveClock(s,2,0,Phase::CombatMovement);
    const auto ship2=addUnit(s,"germany","destroyer","sea_a43","outside");
    Engine e(s,worldRules(),42);
    sail(e,ship2,{"sea_a43","sea_a42"});
    play(e,"end_phase");
    check(income(e.state(),"usa")==63 && e.state().nations.at(usa).atWarWith.contains(nationNumber(s,"germany")),
          "Monroe marker did not trigger war");
}

void shipment(State& s,const Id& who,const Id& id,const Id& to="") {
    BuildProject p;
    p.owner=nationNumber(s,who);
    p.id=id;
    p.type=knownUnitTypes(s).infantry;
    p.paidIpp=3;
    p.flags[mark::completed]=1;
    if (!to.empty()) {
        p.flags[MarkKey(mark::lend_to,to)]=1;
        p.flags[mark::lease_militia_upgrade]=1;
    }
    s.construction.emplace(id,p);
}

void deliveredUpgrade(State s,bool expire) {
    const auto recipient=nationNumber(s,"spanish_nationalists"),germany=nationNumber(s,"germany");
    moveClock(s,1,6,Phase::PlaceUnits);
    shipment(s,"italy","received","spanish_nationalists");
    Engine donor(s,worldRules(),7);
    play(donor,"economy_lease_deliver","italy",{{"project","received"}});
    check(donor.state().construction.at("received").owner==recipient,"No delivery to Spain");
    s=donor.state();
    const Id pending="in_transit";
    shipment(s,"germany",pending,"spanish_nationalists");
    const auto loss=s;
    queueShip(s,"spanish_nationalists","destroyer",1,"ordinary");
    incorporateNation(s,recipient,germany);
    check(s.construction.contains("received")!=expire &&
          s.construction.at(pending).flags.argumentAfter(mark::lend_to)=="spanish_nationalists" &&
          s.construction.at("ordinary_spanish_nationalists_destroyer").owner==germany,
          "Alignment mixed delivered upgrades with undelivered aid or ordinary projects");
    const auto militia=addUnit(s,"germany","militia","land_ger_berlin","recruit");
    moveClock(s,3,0,Phase::PlaceUnits);
    auto rules=worldRules();
    auto game=Engine::restore(s.definition,rules,Engine(s,rules,8).serialize(false));
    if(!expire){
        play(game,"economy_lease_place","germany",{{"project","received"},{"target",militia}});
        check(!game.state().construction.contains("received") &&
              game.state().units.at(militia).type==knownUnitTypes(s).infantry,"Transferred upgrade unusable");
    }
    auto defeated=loss;
    for(auto& [z,t]:defeated.territories)if(t.possessor==recipient)
        t.possessor=nationNumber(s,"spanish_republicans");
    moveClock(defeated,2,2,Phase::Combat);
    worldRules()->finishPhase(defeated);
    check(defeated.politics.surrendered.contains(recipient) &&
          !defeated.construction.contains("received") && defeated.construction.contains(pending),
          "The losing Spanish faction retained a delivered order or discarded an incoming shipment");
}

void dispatchFactory(State s) {
    const auto sender=nationNumber(s,"germany"),to=nationNumber(s,"spanish_nationalists");
    const auto inland=zoneNumber(s,"land_ger_berlin"),target=zoneNumber(s,"land_esp_galicia_and_leon");
    const Id factory="setup_germany_land_ger_berlin_major_factory_1";
    moveClock(s,2,0,Phase::PlaceUnits);
    beginEconomyTurn(s);
    shipment(s,"germany","supply_case","spanish_nationalists");
    s.construction.at("supply_case").flags.erase(mark::lease_militia_upgrade);
    auto route=lendLeaseSupplyRoute(s,sender,to,target,false,factory);
    check(route.connected && route.zones.front()==inland,"Lend-lease bypassed its factory");
    check(!lendLeaseSupplyRoute(s,sender,to,target,false,"absent").connected,"Unknown factory accepted");
    for (auto z:mapNeighbors(s,inland)) if (s.territories.contains(z))
        s.territories.at(z).possessor=nationNumber(s,"poland");
    s.captureTurnStart();
    check(!lendLeaseSupplyRoute(s,sender,to,target,false,factory).connected,"Stranded factory delivered by sea");
    for (const auto& a:lendLeaseActions(s))
        check(!a.parameters.find("factory") || a.parameters.require("factory").asString()!=factory,"Invalid aid order");
}

void aidRulings(State s,bool alternate) {
    const auto ger=nationNumber(s,"germany"),to=nationNumber(s,"spanish_nationalists");
    const auto city=zoneNumber(s,"land_ger_berlin");
    const int base=effectiveTerritorialIpp(s,city);
    s.territories.at(city).flags[mark::city_damage]=22;
    RepairJob job;
    job.id="repair_berlin";job.target=zoneName(s,city);job.owner=ger;job.remainingDamage=4;
    s.repairs.emplace(job.id,job);
    moveClock(s,1,0,Phase::PlaceUnits);
    finishEconomyPlacement(s);
    check(effectiveTerritorialIpp(s,city)==base-int(alternate),"City repair income ruling");
    moveClock(s,2,0);
    auto& cash=s.nations.at(ger).treasury;
    cash=20;
    s.territories.at(zoneNumber(s,"land_esp_madrid")).possessor=to;
    s.territories.at(zoneNumber(s,"land_esp_madrid")).flags[mark::city_damage]=2;
    s.nations.at(ger).turnFlags[mark::economy_research_finished]=1;
    auto actions=lendLeaseActions(s);
    const auto order=std::find_if(actions.begin(),actions.end(),[](const Action& a){
        return a.kind=="economy_lease_repair" && a.parameters.require("target").asString()=="land_esp_madrid";
    });
    check((order!=actions.end())==alternate,"City repair aid ruling");
    if (alternate) {
        applyLendLeaseAction(s,*order);
        check(*cash==18,"Wrong price for city repair aid");
        s.clock.phase=Phase::PlaceUnits;
        applyLendLeaseAction(s,matching(lendLeaseActions(s),"economy_lease_deliver","germany",
                            {{"recipient","spanish_nationalists"}}));
        check(s.repairs.size()==1 && s.repairs.begin()->second.target=="land_esp_madrid","Missing repair");
        s.clock.phase=Phase::Production;
    }
    shipment(s,"germany","reserve","spanish_nationalists");
    s.construction.at("reserve").flags.erase(mark::lease_militia_upgrade);
    shipment(s,"germany","refund","spanish_nationalists");
    s.construction.at("refund").paidIpp=2;
    s.politics.surrendered.insert(to);
    const int was=*cash;
    worldRules()->beginTurn(s);
    check(s.construction.contains("refund")==alternate && *cash==was+2*int(!alternate) &&
          bool(s.construction.at("reserve").flags.argumentAfter(mark::lend_to))==alternate,
          "Unclaimed lend-lease stuck or refunded twice");
}

void logisticalExceptions(State s) {
    const auto it=nationNumber(s,"italy"),gb=nationNumber(s,"great_britain"),usa=nationNumber(s,"usa");
    auto z=[&](const Id& name){return zoneNumber(s,name);};
    auto ital=s;
    const auto tripoli=z("land_tripoli");
    putPieces(ital,it,tripoli,V(O{{"airbase",num(1)}}),"airbridge");
    for (auto& [id,f]:ital.facilities) {
        f.flags.clear();
        if (knownFacilityTypes(s).naval(f.type) && ital.territories.at(f.zone).possessor==it)
            f.damage=1;
    }
    moveClock(ital,3,6);
    check(!inSupply(ital,it,tripoli),"Italian fixture has an ordinary route");
    ital.world["italian_air_supply"]=num(1);
    auto bridge=supplyRoute(ital,it,tripoli);
    check(bridge.connected && bridge.facilities.empty(),"Impero Italiano supply not used");
    conflict(ital,"italy","great_britain");
    addUnit(ital,"great_britain","fighter","land_tripoli","denied");
    check(!inSupply(ital,it,tripoli),"Air link ignored an enemy fighter");
    auto us=s;
    moveClock(us,3,8,Phase::PlaceUnits);
    check(lendLeaseSupplyRoute(us,usa,gb,z("land_can_nova_scotia")).connected,
          "USA unable to deliver in Canada");
    check(!lendLeaseSupplyRoute(us,it,gb,z("land_can_nova_scotia")).connected,
          "Canadian exception extended to Italy");

    const auto su=nationNumber(s,"ussr");
    const auto abroad=z("land_pol_east_poland"),ukraine=z("land_usr_western_ukraine");
    conflict(s,"ussr","germany");
    s.territories.at(abroad).possessor=su;
    putPieces(s,su,ukraine,V(O{{"minor_factory",num(2)}}),"movable");
    std::vector<Id> factories;
    for (auto& [id,f]:s.facilities) if (id.starts_with("movable_")) {
        f.flags.clear();
        factories.push_back(id);
    }
    moveClock(s,3,2,Phase::NonCombatMovement);
    check(!validateFactoryRailRoute(s,factories.at(0),{ukraine,abroad}).allowed,"No Mediterranean access");
    s.territories.at(z("land_tur_istanbul")).possessor=su;
    worldRules()->settle(s);
    check(get(s,"med_rail") && validateFactoryRailRoute(s,factories.at(0),{ukraine,abroad}).allowed,
          "Mediterranean access did not waive Soviet gauge and homeland limits");
    Engine moved(s,worldRules(),1);
    play(moved,"movement_factory_rail","ussr",{{"facility",factories[0]},
        {"path",A{"land_usr_western_ukraine","land_pol_east_poland"}}});
    check(!validateFactoryRailRoute(moved.state(),factories[1],{ukraine,abroad}).allowed,"Moved second factory abroad");
}

void jointDefense(State s) {
    conflict(s,"germany","great_britain");
    conflict(s,"germany","usa");
    const auto us=nationNumber(s,"usa"),uk=nationNumber(s,"great_britain"),de=nationNumber(s,"germany");
    moveClock(s,4,0,Phase::Combat);
    const auto ship=addUnit(s,"germany","destroyer","sea_a43","fire");
    const auto british=addUnit(s,"great_britain","destroyer","sea_a43","escortA");
    const auto american=addUnit(s,"usa","destroyer","sea_a43","escortB");
    registerNavalBattle(s,zoneNumber(s,"sea_a43"),de,{ship},{},V(O{{"defenders",A{british,american}}}));
    auto defend=[&](const Id& count){
        auto start=s;
        assignSeats(start,setup(s).require("seats").require(count).asObject());
        Engine e(start,worldRules(),7);
        e.setDiceTapeForTesting({3,12,11,12,12});
        play(e,"naval_begin_battle");
        check(e.state().chance.has_value(),"Missing joint battle dice");
        e.resolveChance();
        play(e,"naval_take_casualty","great_britain",{{"unit",american}});
        return e;
    };
    auto joined=defend("3");
    check(commander(joined.state(),us)==commander(joined.state(),uk) &&
          joined.state().decisions.empty(),"A single human had to agree with themselves");
    auto split=defend("6");
    check(commander(split.state(),us)!=commander(split.state(),uk),"Allies improperly shared casualty rights");
    auto consent=Engine::restore(s.definition,worldRules(),split.serialize());
    play(consent,"naval_casualty_accept","usa",{{"proposed",american}});
    check(consent.state().decisions.empty(),"Consent did not stick");
    play(split,"naval_casualty_dispute","usa");
    check(split.state().chance && split.state().chance->dice.size()==2,"Dispute did not give both people a die");
    split.resolveChance();
    check(split.state().decisions.back().nation=="great_britain","Wrong winner in casualty dispute");
    play(split,"naval_take_casualty","great_britain",{{"unit",british}});
    check(split.state().decisions.empty(),"Dispute looped");
}

void strategicFleet(State s) {
    const auto uk=nationNumber(s,"great_britain");
    auto sea=[&](const Id& n){return zoneNumber(s,"sea_"+n);};
    auto port=[&](const Id& land,const Id& id,const Id& to) {
        const auto z=zoneNumber(s,land);
        s.territories.at(z).possessor=uk;
        FacilityState f;
        f.id=id;f.zone=z;f.type=knownFacilityTypes(s).major_port;
        const auto edge="sea_"+to;
        f.flags[MarkKey(mark::border,edge)]=1;
        s.facilities.emplace(id,std::move(f));
    };
    port("land_ita_northern_italy","origin","m5");
    port("land_lower_egypt","destination","m8");
    port("land_upper_egypt","far","i5");
    const auto ship=addUnit(s,"great_britain","naval_transport","sea_m5","emergency");
    moveClock(s,4,4,Phase::NonCombatMovement);
    s.world["supply:sea:non_combat_movement:great_britain:sea_m5"]=num(-1);
    NavalRouteRequest route{{ship},{sea("m5"),sea("m6"),sea("m4"),sea("m8")},false,true,"origin","destination"};
    check(validateNavalRoute(s,route).allowed,"Unsupplied transport lost strategic movement");
    route.destinationFacility="far";route.path.push_back(sea("i5"));
    check(!validateNavalRoute(s,route).allowed,"Unsupplied transport still has full range");
}

void supplyTests(State s) {
    const auto gb=nationNumber(s,"great_britain"),germany=nationNumber(s,"germany");
    conflict(s,"germany","great_britain");
    const auto cape=zoneNumber(s,"land_cape_town");
    const auto sea=zoneNumber(s,"sea_a54");
    const auto submarine=addUnit(s,"germany","submarine","sea_a54","sub1");
    const auto escort=addUnit(s,"great_britain","destroyer","sea_a54","guard");
    s.nations.at(gb).technologyStages[knownTechnologies(s).improved_factories]=4;
    s.nations.at(germany).technologyStages[technologyNumber(s,"advanced_submarines")]=4;
    moveClock(s,2,4);
    beginEconomyTurn(s);
    const auto supply=supplyRoute(s,gb,cape);
    check(supply.connected && std::find(supply.zones.begin(),supply.zones.end(),sea)!=supply.zones.end(),
          "Cape Town missing its port supply");
    auto base=s;
    moveClock(base,2,4,Phase::CombatMovement);
    const auto second=addUnit(base,"great_britain","destroyer","sea_a54","second");
    Engine patrol(base,worldRules(),54);
    patrol.setDiceTapeForTesting({6});
    play(patrol,"world_escort","great_britain",{{"unit",escort}});
    check(!escorting(patrol.state().units.at(escort)) && patrol.state().chance &&
          patrol.state().chance->purpose=="world_interdiction","New escort protected its own supply");
    patrol.resolveChance();
    check(!patrol.state().chance && navalSupplyCut(patrol.state(),gb,sea) &&
          escorting(patrol.state().units.at(escort)),"Submarine attack did not double");
    play(patrol,"world_escort","great_britain",{{"unit",second}});
    check(!patrol.state().chance && !patrol.state().decisions.size(),"Retried supply in one phase");
    auto blocked=base;
    blocked.world["supply:attacked:"+submarine]=num(1);
    Engine underFire(blocked,worldRules(),31);
    play(underFire,"world_escort","great_britain",{{"unit",escort}});
    check(!underFire.state().chance,"Attacked submarine interdicted a later fleet");

    shipment(s,"great_britain","one");shipment(s,"great_britain","two");
    s.units.at(escort).gameFlags[mark::escort]=1;
    moveClock(s,2,4,Phase::PlaceUnits);
    Engine e(s,worldRules(),1);
    play(e,"economy_place","great_britain",{{"zone","land_cape_town"},{"project","one"}});
    if (offered(e,"world_supply_route")) play(e,"world_supply_route","great_britain",{{"risk",A{V("sea_a54")}}});
    play(e,"world_include_in_shipment","great_britain",{{"project","two"}});
    check(e.state().chance && e.state().chance->purpose=="world_interdiction","No production interdiction");
    auto run=[&](int face) {
        auto game=Engine::restore(s.definition,worldRules(),e.serialize());
        game.setDiceTapeForTesting({face,3});
        game.resolveChance();
        check(game.state().chance && game.state().chance->purpose=="world_interdict_escort","No escort roll");
        game.resolveChance();
        int placed=0;
        for (const auto& [id,u]:game.state().units) if (u.zone==cape && u.owner==gb &&
            u.type==knownUnitTypes(s).infantry && u.turnFlags.value(mark::placed_this_turn)) ++placed;
        check(!game.state().construction.contains("one") && !game.state().construction.contains("two") &&
              !game.state().units.contains(submarine),"Unspent project or escort missed");
        check(placed==(face==6?0:2),"Factory shipment did not move together");
    };
    run(6);run(7);

    State neutral=base;
    neutral.nations.at(gb).atWarWith.erase(germany);
    neutral.nations.at(germany).atWarWith.erase(gb);
    Engine optional(neutral,worldRules(),2);
    play(optional,"world_escort","great_britain",{{"unit",escort}});
    check(optional.state().decisions.back().nation=="germany","Peacetime attack needs consent");
    auto allowed=optional.clone();
    play(allowed,"world_allow_delivery");
    check(!allowed.state().chance && !get(allowed.state(),"interdict:germany:great_britain"),"Decline counted as attack");
    play(optional,"world_interdict","germany",{{"unit",submarine}});
    optional.setDiceTapeForTesting({1,4});
    optional.resolveChance();
    check(optional.state().chance && optional.state().chance->purpose=="world_income","Missing neutral compensation");
    optional.resolveChance();
    check(income(optional.state(),"great_britain")==15 && get(optional.state(),"interdict:germany:great_britain"),
          "Wrong compensation or attempted-interdiction record");

    auto diplomacy=s;
    addUnit(diplomacy,"germany","submarine","sea_a17","ireland");
    moveClock(diplomacy,2,4,Phase::Production);
    Engine talk(diplomacy,worldRules(),1);
    play(talk,"world_diplomacy","great_britain",{{"target","ireland"}});
    check(talk.state().chance && talk.state().chance->purpose=="world_diplomacy","Safe rail route ignored");
    for (auto& [id,r]:diplomacy.rails)
        if (r.endpointA==zoneNumber(s,"land_ireland") || r.endpointB==zoneNumber(s,"land_ireland"))
            r.damageByEndpoint[zoneNumber(s,"land_ireland")]=1;
    diplomacy.captureTurnStart();
    talk=Engine(diplomacy,worldRules(),2);
    play(talk,"world_diplomacy","great_britain",{{"target","ireland"}});
    talk.setDiceTapeForTesting({1});
    check(talk.state().chance && talk.state().chance->purpose=="world_interdiction","Diplomacy bypassed interdiction");
    talk.resolveChance();
    check(!talk.state().chance && !get(talk.state(),"diplomacy:great_britain:ireland") &&
        get(talk.state(),"diplomacy_rolls:great_britain")==1,"Diplomacy roll survived a hit");
}

void lendLeaseTests(State s) {
    const auto ger=nationNumber(s,"germany"), spain=nationNumber(s,"spanish_nationalists");
    moveClock(s,1,0,Phase::PlaceUnits);
    shipment(s,"germany","aid","spanish_nationalists");
    const auto galicia=zoneNumber(s,"land_esp_galicia_and_leon");
    check(lendLeaseSupplyRoute(s,ger,spain,galicia).connected,"Condor Legion supply bonus");
    for (const Id sea:{"sea_a28","sea_a35"}) addUnit(s,"spanish_republicans","coastal_submarine",sea,sea);
    Engine loan(s,worldRules(),2);
    play(loan,"economy_lease_deliver","germany",{{"zone","land_esp_galicia_and_leon"},{"project","aid"}});
    if (offered(loan,"world_supply_route"))play(loan,"world_supply_route","germany",{{"risk",A{V("sea_a28")}}});
    check(offered(loan,"world_interdict") && loan.state().decisions.back().nation=="spanish_republicans",
          "No discretionary Spanish Republican interdiction");
    loan.setDiceTapeForTesting({2});
    play(loan,"world_interdict");
    loan.resolveChance();
    check(!loan.state().construction.contains("aid") && !loan.state().chance,"Lost aid was delivered");

    const auto transport=addUnit(s,"ussr","air_transport","land_usr_eastern_kazakhstan","aidPlane");
    shipment(s,"ussr","red","ccp");
    moveClock(s,3,2,Phase::PlaceUnits);
    Engine air(s,worldRules(),42);
    play(air,"world_red_aid","ussr",{{"unit",transport},{"zone","land_china_shensi"}});
    const auto& aircraft=air.state().units.at(transport);
    check(air.state().territories.at(aircraft.zone).possessor==nationNumber(s,"ussr") &&
          aircraft.movementRemaining==0 && air.state().construction.at("red").owner==nationNumber(s,"ccp") &&
          !get(air.state(),"turn:contain_communism"),"Soviet transport failed to return or triggered USA");
    conflict(s,"japan","kmt");
    moveClock(s,4,4,Phase::PlaceUnits);
    const auto kmt=nationNumber(s,"kmt"),fec=nationNumber(s,"fec");
    const auto yunnan=zoneNumber(s,"land_china_yunnan");
    check(!burmaRoadOpen(s),"Burma Road opened with a warlord in Yunnan");
    incorporateNation(s,nationNumber(s,"warlord_yunnan"),kmt);
    moveClock(s,5,4,Phase::PlaceUnits);
    const auto road=lendLeaseSupplyRoute(s,fec,kmt,yunnan);
    check(road.connected && std::find(road.zones.begin(),road.zones.end(),zoneNumber(s,"land_burma"))!=road.zones.end(),
          "Burma/Ledo Road failed to reach Yunnan");
}

void arcticLine(State s,bool uncapped) {
    const auto soviet=nationNumber(s,"ussr");
    conflict(s,"germany","ussr");
    moveClock(s,2,0,Phase::CombatMovement);
    s.nations.at(soviet).treasury=5;
    check(incomeRate(s,soviet).components.at("arctic")==2,"Missing Arctic bonus on a clear line");
    const auto sub=addUnit(s,"germany","submarine","sea_a8","raider");
    check(!incomeRate(s,soviet).components.contains("arctic"),"Arctic bonus survived an enemy submarine");
    const Id line="convoy_soviet_arctic_line";
    Engine game(s,worldRules(),8);
    check(offered(game,"world_convoy_raid",sub)==uncapped,"Soviet Arctic raid setting ignored");
    if(!uncapped)return;
    play(game,"world_convoy_raid","germany",{{"unit",sub},{"lines",A{line}}});
    play(game,"end_phase");
    game.setDiceTapeForTesting({6,1});
    play(game,"world_resolve_convoy");
    game.resolveChance();
    check(game.state().nations.at(soviet).treasury==0 && get(game.state(),"convoy_loss:"+line)==5,
          "An uncapped raid must stop at the cash in hand");
}

void convoyRaids(State s) {
    conflict(s,"germany","great_britain");
    const auto gb=nationNumber(s,"great_britain"),ger=nationNumber(s,"germany");
    const Id atlantic="convoy_atlantic_line",africa="convoy_west_african_line";
    const Id a=addUnit(s,"germany","advanced_submarine","sea_a44","alpha");
    const Id b=addUnit(s,"germany","submarine","sea_a44","bravo");
    const Id c=addUnit(s,"great_britain","destroyer","sea_a44","charlie");
    s.nations.at(ger).technologyStages[technologyNumber(s,"advanced_submarines")]=4;
    s.nations.at(gb).treasury=19;
    moveClock(s,1,4,Phase::CombatMovement);
    Engine own(s,worldRules(),41);
    play(own,"world_escort","great_britain",{{"unit",c}});
    own.setDiceTapeForTesting({12,12,12,12,12,12});
    while (own.state().chance) own.resolveChance();
    check(escorting(own.state().units.at(c)) && !offered(own,"naval_start_move",c),"Escort moved again");
    auto s2=own.state();
    play(own,"world_end_escort","great_britain",{{"unit",c}});
    check(!offered(own,"naval_start_move",c),"Cancelling escort reset movement");
    moveClock(s2,2,0,Phase::CombatMovement);
    Engine e(s2,worldRules(),5);
    play(e,"world_convoy_raid","germany",{{"unit",a},{"lines",A{atlantic,africa}}});
    check(!offered(e,"naval_start_move",a),"Committed raider could sail");
    play(e,"world_cancel_convoy_raid","germany",{{"unit",a}});
    play(e,"world_convoy_raid","germany",{{"unit",a},{"lines",A{atlantic,africa}}});
    play(e,"world_convoy_raid","germany",{{"unit",b},{"lines",A{atlantic}}});
    play(e,"end_phase");
    check(!offered(e,"end_phase"),"Skipped unresolved raid");
    e.setDiceTapeForTesting({6,1,6,1,4});
    play(e,"world_resolve_convoy");
    check(e.state().chance && e.state().chance->dice.size()==4,"Expected two D6 rolls per raider");
    e.resolveChance();
    auto next=Engine::restore(s.definition,worldRules(),e.serialize());
    check(matching(*next.legalActionMenu(),"world_allocate_convoy_loss").parameters.require("remaining").asInt()==9,
          "Wolfpack or escort modifier lost");
    play(next,"world_allocate_convoy_loss","germany",{{"line",africa},{"loss",num(3)}});
    check(next.state().nations.at(gb).treasury==10 && get(next.state(),"convoy_loss:"+atlantic)==6,
          "Shared convoy cap or bank loss wrong");
    check(next.state().chance && next.state().chance->dice.size()==1 && next.state().units.contains(b),
          "Escort fired too soon or per raider");
    next.resolveChance();
    play(next,"world_raid_casualty","germany",{{"unit",b}});
    check(next.state().units.contains(a) && !next.state().units.contains(b),"Wrong raider removed");
    play(next,"end_phase");
    play(next,"end_phase");
    play(next,"end_phase");
    check(!get(next.state(),"convoy_loss:"+atlantic),"Loss tracker not cleared");
    s2.territories.at(zoneNumber(s,"land_gbr_southern_england")).possessor=ger;
    Engine closed(s2,worldRules(),5);
    for (const auto& action:closed.legalActions())
        if (action.kind=="world_convoy_raid") for (const auto& line:action.parameters.require("lines").asArray())
            check(line.asString()!=atlantic,"An enemy held endpoint left a convoy open");
    s2.nations.at(gb).technologyStages[knownTechnologies(s2).anti_submarine_warfare]=4;
    Engine asw(s2,worldRules(),2);
    play(asw,"world_convoy_raid","germany",{{"unit",b},{"lines",A{africa}}});
    play(asw,"end_phase");
    play(asw,"world_resolve_convoy");
    asw.setDiceTapeForTesting({1,6,2,12});
    asw.resolveChance();
    check(asw.state().chance && asw.state().chance->dice.size()==2,"Missing ASW shot");
    asw.resolveChance();
    check(!asw.state().units.contains(b) && asw.state().nations.at(gb).treasury==19,
          "Failed raid escaped the ASW roll");
}

void accountsAndResearch(State s) {
    check(evaluateIncome(s,nationNumber(s,"ussr")).total==4,"Soviet peacetime income");
    check(evaluateIncome(s,nationNumber(s,"japan")).total==19,"Japan starts with oil trade");
    check(!mayDeclareWar(s,nationNumber(s,"usa"),nationNumber(s,"germany")).allowed,"Unmobilized USA declared war");
    moveClock(s,0,4);
    worldRules()->beginTurn(s);
    Engine e(s,worldRules(),14);
    const auto tech="improved_logistics";
    e.setDiceTapeForTesting({12});
    play(e,"economy_research","great_britain",{{"technology",tech}});
    e.resolveChance();
    for (auto name:{"great_britain","fec","anzac"}) {
        auto key=nationNumber(s,name);
        check(e.state().nations.at(key).technologyStages.at(technologyNumber(s,tech))==1,"Shared technology missing");
    }
    play(e,"economy_finish_research","great_britain");
    play(e,"economy_purchase","fec",{{"row","fec_major_gurkha"}});
    play(e,"economy_purchase","anzac",{{"row","anzac_major_infantry"}});
    check(e.state().nations.at(nationNumber(s,"fec")).treasury==1,"Indian purchase charged to wrong account");
    check(e.state().nations.at(nationNumber(s,"anzac")).treasury==0,"Australian purchase charged to wrong account");
    check(e.state().nations.at(nationNumber(s,"great_britain")).treasury==11,"Treasuries were combined");
    for(int i=0;i<4;++i) play(e,"end_phase");
    play(e,"economy_place","fec",{{"zone","land_india_bengal"}});
    play(e,"economy_place","anzac",{{"zone","land_aus_sydney"}});
    for (int i=0;i<2;++i) play(e,"economy_place","great_britain");
    play(e,"end_phase");
    check(e.state().currentNationName()=="france","Shared turn did not advance to France");
    check(e.state().nations.at(nationNumber(s,"fec")).treasury==6 &&
          e.state().nations.at(nationNumber(s,"anzac")).treasury==3 &&
          e.state().nations.at(nationNumber(s,"great_britain")).treasury==22,"Commonwealth income collection");
}

void internationalPolicy(State s,bool alternate) {
    const auto gb=nationNumber(s,"great_britain"),france=nationNumber(s,"france");
    const auto germany=nationNumber(s,"germany"),usa=nationNumber(s,"usa"),japan=nationNumber(s,"japan");
    const auto ireland=nationNumber(s,"ireland");
    auto pacific=s;
    moveClock(pacific,1,3,Phase::CombatMovement);
    for (auto z:{"land_borneo","land_java"}) pacific.territories.at(zoneNumber(s,z)).possessor=gb;
    declareWar(pacific,japan,gb,DeclarationMode::MajorPowerDeclaration);
    recordLandAttack(pacific,japan,zoneNumber(s,"land_borneo"));
    recordLandAttack(pacific,japan,zoneNumber(s,"land_java"));
    worldRules()->settle(pacific);
    Engine game(pacific,worldRules(),12);
    game.setDiceTapeForTesting(std::vector<int>(7,1));
    check(game.state().chance && game.state().chance->dice.size()==5,"Commonwealth declaration bonus");
    game.resolveChance();
    check(game.state().chance && game.state().chance->dice.size()==2,"Originally neutral nation bonus");
    game.resolveChance();
    check(!game.state().chance && income(game.state(),"usa")==13 && income(game.state(),"france")==8,
          "East Indies double counted or French income missed");
    auto again=game.state();
    moveClock(again,2,3,Phase::CombatMovement);
    recordLandAttack(again,japan,zoneNumber(s,"land_java"));
    worldRules()->settle(again);
    check(bool(again.chance)==alternate,"Attacking the same original neutral twice");
    const auto& flags=pacific.nations.at(japan).turnFlags;
    check(flags.value(MarkKey(mark::surprise_attack_target,"fec")) &&
          flags.value(MarkKey(mark::surprise_attack_target,"anzac")),"Japan could not surprise a Commonwealth constituent");
    auto winter=s;
    moveClock(winter,6,2);
    const auto soviet=nationNumber(s,"ussr"),finland=nationNumber(s,"finland");
    winter.world["pact:moscow"]=num(1);
    winter.world["signed:moscow"]=num(1);
    winter.nations.at(soviet).treasury=6;
    Engine resumed(winter,worldRules(),3);
    interrupt(resumed,"world_break_pact","ussr",{{"treaty","moscow"}});
    check(resumed.state().nations.at(soviet).atWarWith.contains(finland)!=alternate &&
          resumed.state().nations.at(soviet).treasury==1,"Breaking the Finnish truce");
    auto direct=s;
    moveClock(direct,1,3,Phase::CombatMovement);
    recordLandAttack(direct,japan,zoneNumber(s,"land_borneo"));
    check(income(direct,"france")==7 && income(direct,"great_britain")==13 &&
          direct.world.at("increases").asArray().size()==1,"One Dutch declaration produced duplicate bonuses");

    auto allied=s;
    conflict(allied,"great_britain","germany");
    conflict(allied,"france","germany");
    refreshAlliances(allied);
    allied.nations.at(france).atWarWith.erase(germany);
    allied.nations.at(germany).atWarWith.erase(france);
    refreshAlliances(allied);
    check(politicallyFriendly(allied,france,gb)!=alternate,"Common-war alignment expiration");
    allied.world["income:usa"]=num(63);
    conflict(allied,"japan","ussr");
    check(!lendLeasePermitted(allied,usa,japan),"Alliance-wide wartime aid embargo ignored");
    auto duty=s;
    duty.world["diplomacy:great_britain:ireland"]=num(2);
    duty.nations.at(ireland).controllerNation=germany;
    duty.nations.at(ireland).player="axis";
    check(diplomacyAccess(duty,gb,ireland)!=alternate,"Diplomacy with enemy-controlled neutral");
    duty.nations.at(ireland).controllerNation.reset();
    duty.nations.at(ireland).player.reset();
    const auto ferry=addUnit(duty,"great_britain","naval_transport","sea_a17","ferry");
    const auto unit=addUnit(duty,"great_britain","infantry","sea_a17","rider");
    attachCargo(duty,ferry,unit);
    moveClock(duty,5,4,Phase::NonCombatMovement);
    auto berthing=navalOperationActions(duty);
    check(std::any_of(berthing.begin(),berthing.end(),[&](const auto& a){
        return a.kind=="naval_enter_port" && a.parameters.require("unit").asString()==ferry &&
               a.parameters.require("facility").asString()=="facility_ireland_major_dockyard";
    })==alternate,"Diplomatic port cargo setting");
    moveClock(duty,6,4);
    for (auto& [id,f]:duty.facilities) if (f.type==knownFacilityTypes(s).major_factory) f.damage=1;
    worldRules()->settle(duty);
    check(duty.decisions.empty() && diplomacyAccess(duty,gb,ireland),"Damage broke diplomatic relations");
    for (auto& [id,f]:duty.facilities) if (f.type==knownFacilityTypes(s).major_factory &&
        duty.territories.at(f.zone).possessor && commonwealth(s,*duty.territories.at(f.zone).possessor))
        f.type=knownFacilityTypes(s).minor_factory;
    worldRules()->settle(duty);
    Engine recall(duty,worldRules(),10);
    check(!offered(recall,"end_phase"),"Mandatory recall skipped");
    play(recall,"world_recall_diplomat","great_britain",{{"target","ireland"}});
    check(!diplomacyAccess(recall.state(),gb,ireland),"Diplomat retained the previous stages");
}

void politicsAndControl(const State& s) {
    auto game=Engine::start(s,worldRules(),9);
    interrupt(game,"world_offer_pact","ussr",{{"to","japan"}});
    play(game,"world_accept_pact","japan");
    const auto ussr=nationNumber(s,"ussr"),japan=nationNumber(s,"japan");
    check(!mayDeclareWar(game.state(),japan,ussr).allowed,"Pact did not prevent war");
    interrupt(game,"world_break_pact","japan");
    check(game.state().nations.at(japan).treasury==11 && mayDeclareWar(game.state(),japan,ussr).allowed,
          "Breaking Japanese-Soviet pact");
    play(game,"economy_finish_research");
    play(game,"end_phase");
    play(game,"world_annex","germany",{{"zone","land_aut_austria"}});
    auto austria=zoneNumber(s,"land_aut_austria");
    check(game.state().territories.at(austria).possessor==nationNumber(s,"germany"),"Austrian annexation failed");
    check(income(game.state(),"great_britain")==12 && income(game.state(),"france")==7,"Annexation raises incomes");
    for (const auto& a:game.legalActions()) check(a.kind!="world_annex","Two German annexations on one turn");
    auto mid=game.state();
    declareWar(mid,nationNumber(s,"germany"),nationNumber(s,"poland"),DeclarationMode::LandAttack);
    auto poland=nationNumber(s,"poland");
    check(politicalPlayer(mid,poland)=="allies" && !mid.nations.at(poland).controllerNation,"Early neutral control");
    worldRules()->settle(mid);
    Engine during(mid,worldRules(),1);
    during.setDiceTapeForTesting({1,1,2,2});
    during.resolveChance();
    during.resolveChance();
    check(income(during.state(),"great_britain")==14 && income(during.state(),"france")==11,"Immediate income rolls");
    play(during,"end_phase");
    play(during,"end_phase");
    check(controlledBy(during.state(),poland,nationNumber(s,"great_britain")),"Control not assigned after combat");
    interrupt(during,"politics_declare_war","germany",{{"target","great_britain"}});
    check(income(during.state(),"great_britain")==25 && income(during.state(),"france")==18 &&
          income(during.state(),"anzac")==7 && income(during.state(),"usa")==11,"War did not mobilize the West");
    check(during.state().territories.at(zoneNumber(s,"land_pol_warsaw")).possessor==nationNumber(s,"great_britain"),
          "Poland did not align after a common war");
    auto japanTurn=s;
    moveClock(japanTurn,0,3);
    declareWar(japanTurn,japan,nationNumber(s,"usa"),DeclarationMode::MajorPowerDeclaration);
    check(income(japanTurn,"usa")==63 && japanTurn.construction.size()==20,
          "Japan-USA war did not trigger mobilization or conditional carriers");
}

void italianVictory(State s,bool alternate) {
    const auto italy=nationNumber(s,"italy"),france=nationNumber(s,"france"),free=nationNumber(s,"free_france");
    const auto garrison=addUnit(s,"france","infantry","land_fra_aquitaine","home");
    const auto ship=addUnit(s,"france","naval_transport","sea_m2","ship");
    const auto unit=addUnit(s,"france","infantry","sea_m2","company");
    attachCargo(s,ship,unit);
    moveClock(s,4,6,Phase::Combat);
    conflict(s,"italy","france");
    const auto cash=*s.nations.at(italy).treasury+*s.nations.at(france).treasury;
    changePossession(s,zoneNumber(s,"land_fra_paris"),italy,PossessionCause::Capture);
    worldRules()->settle(s);
    check(s.chance && s.chance->dice.size()==3,"Vichy rolls outside a German turn");
    Engine e(s,worldRules(),5);
    e.setDiceTapeForTesting({4,8,11});
    e.resolveChance();
    play(e,"world_capital","free_france",{{"zone","land_fra_aquitaine"}});
    if (alternate) play(e,"world_french_control","france",{{"minor","abyssinia"},{"recipient","usa"}});
    const auto& after=e.state();
    check(!after.nations.contains(nationNumber(s,"vichy")) && after.nations.at(italy).treasury==cash &&
          after.units.contains(garrison)!=alternate && after.units.at(ship).owner==free &&
          after.units.at(unit).owner==free && after.units.at(unit).carriedBy==ship &&
          after.nations.at(free).atWarWith.contains(italy) &&
          after.nations.at(nationNumber(s,"abyssinia")).controllerNation==nationNumber(s,alternate?"usa":"great_britain"),
          "French surrender abroad");
    State turn=after;
    moveClock(turn,5,5);
    turn.nations.at(free).treasury=10;
    worldRules()->beginTurn(turn);
    Engine game(turn,worldRules(),3);
    play(game,"economy_purchase","free_france",{{"row","free_france_minor_foreign_legion"}});
    check(game.state().nations.at(free).treasury==6 && *game.state().nations.at(france).treasury==0,
          "Free French purchase used France's treasury");
    play(game,"end_phase");
    play(game,"end_phase");
    play(game,"end_phase");
    play(game,"end_phase");
    check(!offered(game,"end_phase"),"Free France skipped mandatory placement");
    play(game,"economy_place","free_france",{{"zone","land_fra_aquitaine"}});
    play(game,"end_phase");
    check(game.state().currentNationName()=="italy" && *game.state().nations.at(free).treasury>6,
          "Free French economy lost turn or income");
}

void alliedEvacuation(State s) {
    const Id normandy="land_fra_normandy",south="land_fra_southern_france",paris="land_fra_paris";
    const auto germany=nationNumber(s,"germany"),france=nationNumber(s,"france"),british=nationNumber(s,"great_britain");
    const auto free=nationNumber(s,"free_france"),vichy=nationNumber(s,"vichy");
    const auto brit=addUnit(s,"great_britain","infantry",normandy,"allied");
    const auto ship=addUnit(s,"great_britain","naval_transport","sea_a22","rescue");
    const auto italian=addUnit(s,"italy","infantry",south,"expel");
    const auto britishShip=addUnit(s,"great_britain","destroyer",normandy,"confiscate");
    s.units.at(britishShip).gameFlags[MarkKey(mark::in_port,"facility_normandy_major_shipyard_north")]=1;
    const auto enclosed=addUnit(s,"great_britain","infantry",paris,"enclosed");
    const auto german=addUnit(s,"germany","infantry","land_fra_picardy","besieger");
    const auto east=addUnit(s,"france","naval_transport","sea_p50","inherited");
    const auto child=addUnit(s,"france","infantry","sea_p50","passenger");
    attachCargo(s,east,child);
    const auto cruiser=addUnit(s,"france","heavy_cruiser","sea_a29","transferred");
    conflict(s,"germany","france");conflict(s,"germany","great_britain");
    moveClock(s,3,0,Phase::Combat);
    for (const auto z:mapNeighbors(s,zoneNumber(s,paris))) if (s.territories.contains(z))
        s.territories.at(z).possessor=germany;
    s.units.at(german).commitments.insert(mark::combat_move);s.units.at(german).movementRemaining=0;
    worldRules()->settle(s);
    check(s.chance && s.chance->purpose=="world_french_surrender","Encirclement was ignored");
    auto game=Engine(s,worldRules(),52);
    game.setDiceTapeForTesting(std::vector<int>(s.chance->dice.size(),12));
    game.resolveChance();
    check(!game.state().units.contains(enclosed) && game.state().units.at(child).owner==nationNumber(s,"japan") &&
          game.state().units.at(east).owner==nationNumber(s,"japan"),"Encirclement or eastern cargo result");
    play(game,"world_capital","free_france");
    bool rescued=false,moved=false,axis=false;
    for (int i=0;!game.state().decisions.empty() && i<50;++i) {
        if (offered(game,"world_french_board",brit)) {
            play(game,"world_french_board","great_britain",{{"unit",brit},{"transport",ship}});
            rescued=true;
        } else if (offered(game,"world_french_withdraw",italian)) {
            play(game,"world_french_withdraw","italy",{{"unit",italian}});
            axis=true;
        } else if (offered(game,"world_french_sail",cruiser)) {
            auto resumed=Engine::restore(s.definition,worldRules(),game.serialize(false));
            play(game,"world_french_sail","germany",{{"unit",cruiser},{"zone","sea_a11"}});
            play(resumed,"world_french_sail","germany",{{"unit",cruiser},{"zone","sea_a11"}});
            check(resumed.state().planningKey()==game.state().planningKey(),"Lost ship choice after reload");
            moved=true;
        } else if (offered(game,"world_french_stay")) play(game,"world_french_stay");
        else game.step(game.legalActions().front());
    }
    const auto& done=game.state();
    check(rescued && moved && axis && done.units.at(brit).carriedBy==ship &&
          done.units.at(italian).zone!=zoneNumber(s,south) && done.units.at(cruiser).zone==zoneNumber(s,"sea_a11"),
          "Unresolved French withdrawal");
    check(done.units.at(britishShip).gameFlags.value(MarkKey(mark::captured_port_pending,"germany")) &&
          done.nations.at(nationNumber(s,"abyssinia")).controllerNation==british,
          "Allied port ship or French minor lost");
    auto move=done;
    move.clock.phase=Phase::NonCombatMovement;
    Engine g(move,worldRules(),7);
    check(!offered(g,"naval_start_move",cruiser),"Relocated French ship sailed twice");
    play(g,"world_enter_paris","germany",{{"unit",german}});
    check(g.state().units.at(german).zone==zoneNumber(s,paris),"German army could not occupy encircled Paris");
    auto relief=g.state();
    moveClock(relief,6,4,Phase::Combat);
    relief.nations.at(free).treasury=5;
    relief.territories.at(zoneNumber(s,paris)).possessor=british;
    worldRules()->settle(relief);
    Engine liberated(relief,worldRules(),7);
    for (int i=0;i<4;++i) play(liberated,"world_resistance","france",{{"zone",paris}});
    const auto& restored=liberated.state();
    check(!restored.politics.surrendered.contains(france) && restored.politics.surrendered.contains(free) &&
          restored.politics.surrendered.contains(vichy) && restored.nations.at(france).treasury==5 &&
          restored.nations.at(free).treasury==0 && restored.territories.at(zoneNumber(s,south)).possessor==france &&
          restored.facilities.at("setup_france_land_fra_paris_major_factory_1").type==knownFacilityTypes(s).major_factory,
          "Liberated France lost resources");
    auto second=restored;
    moveClock(second,7,0,Phase::Combat);
    second.territories.at(zoneNumber(s,normandy)).possessor=france;
    changePossession(second,zoneNumber(s,paris),germany,PossessionCause::Capture);
    worldRules()->settle(second);
    Engine again(second,worldRules(),7);
    play(again,"world_capital","france",{{"zone",normandy}});
    check(again.state().nations.at(france).treasury==0 && !again.state().politics.surrendered.contains(france),
          "France surrendered twice");
    auto saved=again.state();
    saved.territories.at(zoneNumber(s,paris)).possessor=france;
    moveClock(saved,7,5);
    Engine capital(saved,worldRules(),5);
    play(capital,"world_return_capital","france");
    check(capital.state().politics.capitals.at(france)==zoneNumber(s,paris),"No return to Paris");
}

void liberationDuringCombat(State s) {
    const auto french=nationNumber(s,"france"),free=nationNumber(s,"free_france");
    const auto vichy=nationNumber(s,"vichy"),germany=nationNumber(s,"germany");
    const auto home=zoneNumber(s,"land_fra_paris"),coast=zoneNumber(s,"land_dahomey");
    const auto enemy=zoneNumber(s,"land_fra_aquitaine"),sea=zoneNumber(s,"sea_a43");
    const auto source=zoneNumber(s,"land_niger");
    const auto troops=addUnit(s,"free_france","foreign_legion","land_dahomey","legion");
    const auto local=addUnit(s,"vichy","infantry","land_dahomey","guard");
    const auto advance=addUnit(s,"free_france","infantry","land_fra_aquitaine","advance");
    const auto attacker=addUnit(s,"free_france","destroyer","sea_a43","destroyer");
    const auto other=addUnit(s,"vichy","submarine","sea_a43","submarine");
    moveClock(s,6,5,Phase::Combat);
    s.territories.at(coast).possessor=vichy;
    s.territories.at(enemy).possessor=germany;
    check(s.nations.at(free).atWarWith.contains(vichy),"Missing internal French war");
    const auto cancelled=registerLandBattle(s,coast,free,{troops},{{troops,source}});
    const auto ongoing=registerLandBattle(s,enemy,free,{advance},{{advance,home}});
    const auto fleet=registerNavalBattle(s,sea,free,{attacker},{},V(O{{"defenders",A{other}}}));
    s.territories.at(home).possessor=free;
    auto rules=worldRules();
    rules->settle(s);
    Engine e(s,rules,13);
    for (int i=0;i<4;++i)play(e,"world_resistance","france",{{"zone","land_fra_paris"}});
    e=Engine::restore(s.definition,rules,e.serialize(false));
    const auto& land=e.state().battles.at(cancelled);
    check(land.attacker==french && land.defenders.empty() && e.state().units.at(local).owner==french,
          "Vichy garrison still an enemy after liberation");
    check(e.state().battles.at(ongoing).attacker==french && e.state().battles.at(ongoing).defender==germany,
          "Lost the remaining French attack");
    play(e,"land_begin_battle","france",{{"battle",cancelled}});
    check(!e.state().chance && e.state().territories.at(coast).possessor==french &&
        e.state().units.contains(troops) && e.state().units.contains(local),"French fought each other after liberation");
    if (offered(e,"land_progress_battle"))play(e,"land_progress_battle","",{{"battle",cancelled}});
    play(e,"naval_begin_battle","",{{"battle",fleet}});
    check(!e.state().chance && e.state().units.at(other).owner==french,"Vichy fleet attacked after liberation");
    if(offered(e,"naval_finish_battle"))play(e,"naval_finish_battle");
    play(e,"land_begin_battle","",{{"battle",ongoing}});
    for (int i=0;i<8 && e.state().chance;++i)e.resolveChance();
    check(e.state().territories.at(enemy).possessor==french,"France did not complete its remaining land capture");
}

void frenchSurrender(State s) {
    auto germany=nationNumber(s,"germany"),france=nationNumber(s,"france");
    moveClock(s,0,0,Phase::Combat);
    declareWar(s,germany,france,DeclarationMode::MajorPowerDeclaration);
    changePossession(s,zoneNumber(s,"land_fra_paris"),germany,PossessionCause::Capture);
    auto rules=worldRules();
    rules->settle(s);
    while (s.chance && s.chance->purpose=="world_income") {
        Engine temp(s,rules,1);
        temp.resolveChance();
        s=temp.state();
    }
    check(s.chance && s.chance->purpose=="world_french_surrender","Missing French succession roll");
    Engine game(s,rules,45);
    game.setDiceTapeForTesting(std::vector<int>(s.chance->dice.size(),9));
    auto resumed=Engine::restore(s.definition,rules,game.serialize());
    game.resolveChance();resumed.resolveChance();
    check(game.serialize()==resumed.serialize(),"France surrender replay diverged");
    auto vichy=nationNumber(s,"vichy"),free=nationNumber(s,"free_france");
    check(game.state().nations.at(germany).treasury==26,"French cash was lost");
    check(game.state().territories.at(zoneNumber(s,"land_cochinchina")).possessor==nationNumber(s,"japan"),
          "Indochina grouping missed");
    check(game.state().territories.at(zoneNumber(s,"land_fra_southern_france")).possessor==vichy &&
          game.state().territories.at(zoneNumber(s,"land_french_guiana")).possessor==free,"French territorial split");
    play(game,"world_capital","free_france");
    check(game.state().politics.capitals.contains(free),"Free French capital missing");
    int portChoices=0;
    while (offered(game,"world_french_stay")) {
        if (portChoices++==0)
            play(game,"world_french_berth","vichy",{{"facility","facility_southern_france_major_shipyard"}});
        else play(game,"world_french_stay");
    }
    check(portChoices>0 && game.state().decisions.empty(),"Missing French dispositions");
    liberationDuringCombat(game.state());
    auto successor=game.state();
    moveClock(successor,2,5);
    check(!vacantTurn(successor),"Surrender of France skipped Free France");
    auto formation=game.state();
    formation.clock.phase=Phase::NonCombatMovement;
    Engine firstMove(formation,worldRules(),4);
    const auto fighter="vichy_vichy_land_fra_southern_france_fighter_1";
    check(firstMove.state().units.at(fighter).movementRemaining.value_or(0)>0 &&
          !firstMove.state().units.at(fighter).turnFlags.value(mark::placed_this_turn) &&
          offered(firstMove,"air_land_noncombat",fighter),"Vichy formation deployed immobile forces");
    formation.clock.phase=Phase::PlaceUnits;
    Engine roll(formation,worldRules(),5);
    roll.setDiceTapeForTesting({1});
    play(roll,"recruitment_roll","germany",{{"beneficiary","vichy"}});
    roll.resolveChance();
    play(roll,"recruitment_place_infantry","vichy",{{"zone","land_fra_southern_france"}});
    auto loan=game.state();
    loan.territories.at(zoneNumber(loan,"land_fra_alsace_lorraine")).possessor=germany;
    moveClock(loan,5,0);
    beginEconomyTurn(loan);
    loan.world["account"]="vichy";
    beginEconomyTurn(loan);
    loan.world.erase("account");
    loan.nations.at(germany).turnFlags[mark::economy_research_finished]=1;
    const auto fund=matching(lendLeaseActions(loan),"economy_lease_ship_payment","germany",{{"recipient","vichy"}});
    const Id ship=fund.parameters.require("project").asString();
    const int step=loan.construction.at(ship).queuePosition;
    applyLendLeaseAction(loan,fund);
    check(*loan.nations.at(germany).treasury==26-fund.parameters.require("spend").asInt() &&
          loan.construction.at(ship).queuePosition==step,"German payment priority");
    loan.clock.phase=Phase::PlaceUnits;
    applyLendLeaseAction(loan,matching(lendLeaseActions(loan),"economy_lease_deliver","germany",
        {{"zone","land_fra_southern_france"}}));
    check(loan.construction.at(ship).queuePosition==step-1 && loan.construction.at(ship).owner==vichy &&
          !canAdvanceProject(loan,loan.construction.at(ship)),"Vichy ship advanced twice or changed hands");
    auto supply=game.state();
    const auto depot=zoneNumber(s,"land_fra_normandy"),adjacent=zoneNumber(s,"land_fra_picardy");
    supply.politics.capitals[free]=depot;
    supply.territories.at(depot).possessor=free;
    supply.territories.at(adjacent).possessor=free;
    const auto british=nationNumber(s,"great_britain");
    moveClock(supply,5,4);
    check(lendLeaseSupplyRoute(supply,british,free,depot).connected &&
          !lendLeaseSupplyRoute(supply,british,free,adjacent).connected,"Free French capital delivery");
    auto catapult=game.state();
    const auto vessel=addUnit(catapult,"vichy","destroyer","land_fra_southern_france","catapult");
    const auto plane=addUnit(catapult,"great_britain","tactical_bomber","land_gibraltar","gbRaid");
    const Id yard="facility_southern_france_major_shipyard";
    catapult.units.at(vessel).gameFlags[MarkKey(mark::in_port,yard)]=1;
    moveClock(catapult,3,4,Phase::CombatMovement);
    Engine raid(catapult,worldRules(),5);
    play(raid,"naval_port_attack","great_britain",{{"unit",plane},{"facility",yard}});
    check(!raid.state().nations.at(vichy).atWarWith.contains(nationNumber(s,"great_britain")) &&
        !get(raid.state(),"vichy_attacked") && !raid.state().battles.empty(),"Operation Catapult triggered war");
}


int objective(const State& s,const Id& who,const Id& goal,const Id& key="qualified") {
    const auto table=score(s);
    for (const auto& item:table.require("objectives").asArray())
        if (item.require("title").asString()==goal && item.require("nation").asString()==who)
            return item.require(key).asInt();
    throw std::runtime_error("Missing objective "+goal);
}

void victoryRules(State s,bool alternate) {
    auto place=[&](const Id& z,const Id& country){s.territories.at(zoneNumber(s,z)).possessor=nationNumber(s,country);};
    auto rules=worldRules();
    const auto germany=nationNumber(s,"germany");
    auto road=s;
    conflict(s,"germany","ussr");
    moveClock(s,4,0,Phase::PlaceUnits);
    for (const auto& z:{"land_usr_kiev","land_usr_smolensk","land_usr_stalingrad"}) place(z,"germany");
    const auto city=zoneNumber(s,"land_usr_stalingrad");
    s.territories.at(city).flags[mark::city_destroyed]=1;
    rules->settle(s);
    const auto points=score(s);
    for (const auto& c:points.require("cities").asArray()) if (c.require("zone").asString()=="land_usr_stalingrad")
        check(c.require("points").asInt()==0 && c.require("destroyed").asBool(),"Ruined victory city scored a point");
    check(objective(s,"germany","Lebensraum","points")==2,"Destroyed Soviet city lost strategic value");
    Engine factories(s,rules,4);
    check((!factories.state().decisions.empty())!=alternate,"Expected an immediate factory decision");
    check(offered(factories,"world_place_award")!=alternate,"Second factory in an occupied Soviet city");
    if (!alternate) {
        play(factories,"world_place_award","germany",{{"zone","land_usr_stalingrad"}});
        for (const auto& a:factories.legalActions()) if (a.kind=="world_place_award")
            check(a.parameters.require("zone").asString()!="land_usr_stalingrad","Two bonus factories in one city");
        play(factories,"world_place_award","germany");
        check(!offered(factories,"world_place_award"),"Extra factory award");
        s=factories.state();
    }
    place("land_usr_kiev","ussr");
    rules->settle(s);
    check(objective(s,"germany","Lebensraum","points")==1,"Lebensraum permanent point");
    for (const auto& z:{"land_usr_south_sakhalin","land_manchuria_eastern","land_manchuria_northern",
                       "land_manchuria_western","land_manchuria_rehe"}) place(z,"ussr");
    conflict(s,"ussr","japan");
    rules->settle(s);
    check(objective(s,"ussr","Pacific Expansion")==1 && get(s,"movement_bonus:ussr")==1,"Pacific Expansion");
    place("land_manchuria_rehe","japan");
    rules->settle(s);
    check(bool(objective(s,"ussr","Pacific Expansion"))!=alternate,"Pacific Expansion partial loss");
    for (const auto& z:{"land_manchuria_eastern","land_manchuria_northern","land_manchuria_western"})
        place(z,"japan");
    rules->settle(s);
    check(!objective(s,"ussr","Pacific Expansion") && !get(s,"movement_bonus:ussr"),
          "Manchukuo fell but the USSR kept its objective");

    s.world["france_fell"]=num(1);
    s.world["liberated_france"]=num(2);
    conflict(s,"france","germany");
    place("land_fra_paris","germany");
    check(objective(s,"france","A World Power","points")==1+int(alternate),"World Power after recapture");
    const auto kmt=nationNumber(s,"kmt"),ccp=nationNumber(s,"ccp");
    for (auto& [z,t]:s.territories) if (t.possessor==ccp || t.possessor==kmt) t.possessor=germany;
    s.nations.at(ccp).gameFlags[mark::objective_one_china]=1;
    s.politics.surrendered.insert(kmt);
    check(objective(s,"ccp","One China")==int(alternate),"Landless One China entitlement");

    conflict(road,"japan","kmt");
    road.territories.at(zoneNumber(road,"land_china_yunnan")).possessor=kmt;
    const auto burma=zoneNumber(road,"land_burma");
    road.territories.at(burma).possessor=nationNumber(road,"japan");
    moveClock(road,6,7);
    road.territories.at(burma).possessor=nationNumber(road,"fec");
    check(burmaRoadOpen(road)==alternate,"New Burma possession timing");
    moveClock(road,7,7);
    check(burmaRoadOpen(road,true),"Burma Road failed to reopen");
}

void victoryBonuses(State s) {
    const auto usa=nationNumber(s,"usa"),ussr=nationNumber(s,"ussr"),gb=nationNumber(s,"great_britain");
    auto rules=worldRules();
    auto tech=s;
    moveClock(tech,7,2);
    beginEconomyTurn(tech);
    const Id factory="setup_ussr_land_usr_moscow_major_factory_1";
    const int capacity=facilityCapacity(tech,ussr,factory);
    tech.nations.at(ussr).technologyStages[technologyNumber(s,"jet_fighters")]=4;
    tech.nations.at(ussr).technologyStages[technologyNumber(s,"strategic_rockets")]=4;
    rules->settle(tech);
    Engine awards(tech,rules,2);
    for (const Id kind:{"jet_fighter","strategic_rocket"})
        play(awards,"world_supremacy_unit","ussr",{{"type",kind},{"facility",factory}});
    check(!offered(awards,"world_supremacy_unit") && capacity>0 &&
          facilityCapacity(awards.state(),ussr,factory)==capacity,"Supremacy consumed factory capacity");
    auto calls=s;
    conflict(calls,"germany","great_britain");
    moveClock(calls,8,4);
    const auto plane=addUnit(calls,"fec","fighter","land_india_calcutta","carrier");
    const auto range=calls.units.at(plane).movementRemaining.value();
    calls.nations.at(gb).technologyStages[technologyNumber(s,"long_range_aircraft")]=3;
    rules->beginTurn(calls);
    rules->settle(calls);
    Engine call(calls,rules,4);
    while (call.state().chance) call.resolveChance();
    play(call,"world_advance_technology","great_britain",{{"technology","long_range_aircraft"}});
    check(call.state().units.at(plane).movementRemaining==range+1,"Free technology left the FEC fleet out of date");
    auto draft=s;
    moveClock(draft,9,8);
    conflict(draft,"usa","germany");
    rules->beginTurn(draft);
    const auto& cat=*s.definition->catalog;
    const auto ctx=catalogContext(draft,usa);
    check(cat.priceOptions("usa_major_infantry",ctx).front().payments.front()==2 &&
          cat.priceOptions("usa_major_militia_to_infantry",ctx).front().payments.front()==2,
          "I Want You discount was applied to an upgrade");
    auto navy=s;
    std::set<Id> all;
    for (const auto& [id,u]:navy.units) if (navy.definition->catalog->unit(u.type).classes.contains(knownUnitClasses(s).capital_ship))
        all.insert(id);
    removePoliticalUnits(navy,all);
    check(!objective(navy,"usa","Big Blue Fleet"),"Fleet objective counted zero ships");
    addUnit(navy,"usa","heavy_battleship","sea_p30","capital");
    addUnit(navy,"japan","fleet_carrier","sea_p15","fleet");
    check(objective(navy,"usa","Big Blue Fleet")==1,"Heavy capital ship did not count twice");
}

void treatyAndVictory(State s) {
    check(score(s).require("objectives").asArray().size()==26,"Incomplete objective list");
    const auto rules=worldRules();
    const auto germany=nationNumber(s,"germany"), britain=nationNumber(s,"great_britain");
    moveClock(s,16,8,Phase::PlaceUnits);
    rules->beginTurn(s);
    rules->settle(s);
    while (s.chance) {
        Engine temp(s,rules,1);
        temp.resolveChance();
        s=temp.state();
    }
    Engine tied(s,rules,52);
    tied.setDiceTapeForTesting({1,1});
    play(tied,"end_phase");
    check(tied.state().chance && tied.state().chance->purpose=="world_game_end","July 1944 game end roll missing");
    tied.resolveChance();
    check(!tied.state().terminal && get(tied.state(),"sudden_death"),"Top tie must enter sudden death");
    play(tied,"end_phase");
    check(tied.state().currentNationName()=="germany","January 1945 did not start");
    auto position=tied.state();
    declareWar(position,germany,britain,DeclarationMode::MajorPowerDeclaration);
    moveClock(position,17,0,Phase::PlaceUnits);
    position.construction.clear();
    auto lead=score(position).require("leader").asString();
    check(!lead.empty(),"War left no leader");
    Engine ending(position,rules,7);
    play(ending,"end_phase");
    check(!ending.state().decisions.empty(),"Sudden death should offer a roll");
    check(ending.state().decisionPlayer()==lead,"Wrong alliance decides whether to roll");
    ending.setDiceTapeForTesting({1});
    play(ending,"world_try_game_end");
    ending.resolveChance();
    check(ending.state().terminal && get(ending.state(),"sudden_death") && text(ending.state(),"winner")==lead,
          "Sudden death did not finish on the correct national turn");
    check(ending.legalActions().empty() && ending.legalInterrupts().empty(),"Terminal game accepted new actions");
    auto restored=Engine::restore(s.definition,rules,ending.serialize());
    check(restored.serialize()==ending.serialize(),"Terminal replay mismatch");
    auto direct=position;
    direct.world.erase("sudden_death");
    direct.world.erase("scored:"+std::to_string(16*9+8));
    moveClock(direct,16,8,Phase::PlaceUnits);
    Engine normal(direct,rules,9);
    normal.setDiceTapeForTesting({1});
    play(normal,"end_phase");
    normal.resolveChance();
    check(normal.state().terminal && text(normal.state(),"winner")==lead && normal.state().clock.completedRounds==17,
          "Ordinary game end did not score the last round");
}

void firstRound(const State& s) {
    auto game=Engine::start(s,worldRules(),11);
    int choices=0;
    std::set<Id> nations;
    while (!game.state().clock.completedRounds && choices++<130) {
        const auto& state=game.state();
        nations.insert(state.currentNationName());
        if (state.chance) { game.resolveChance(); continue; }
        auto menu=game.legalActionMenu();
        check(!menu->empty(),"No move in "+state.currentNationName()+" "+toString(state.clock.phase));
        auto chosen=menu->front();
        for (const auto& kind:{"end_phase","economy_finish_research","economy_place"}) {
            auto it=std::find_if(menu->begin(),menu->end(),[&](const Action& a){return a.kind==kind;});
            if (it!=menu->end()) {chosen=*it;break;}
        }
        game.step(chosen);
    }
    check(nations.size()==9 && game.state().clock.completedRounds==1,"Opening round did not complete");
    check(game.state().nations.at(nationNumber(s,"japan")).treasury==35,"Japan collected regional income");
    check(game.state().nations.at(nationNumber(s,"usa")).treasury==12,"USA collected full production at peace");
    check(game.state().nations.at(nationNumber(s,"ussr")).treasury==8,"Soviet peacetime collection");
}


void tableRulings(State s,bool alternate) {
    deliveredUpgrade(s,alternate);
    danishTransports(s,alternate);
    arcticLine(s,alternate);
    auto region=[&](const Id& name){return railRegion(s,zoneNumber(s,name));};
    check(region("land_panama")==Id(alternate?"south_america":"north_america"),"Panama rail region");
    for(const Id z:{"land_borneo","land_sarawak","land_new_guinea","land_dutch_new_guinea",
                    "land_lesser_sunda_islands","land_timor"})
        check(region(z)==Id(alternate?"none":"asia"),"Island allowance ignored in "+z);
    check(region("land_haiti")=="north_america" && region("land_dominican_republic")=="north_america",
          "East Indies ruling changed Hispaniola");
    auto border=s;
    moveClock(border,4,0,Phase::CombatMovement);
    check(!offered(Engine(border,worldRules(),1),"world_border_clash"),"Clash before attacking Poland");
    border.world["poland_attacked"]=num(1);
    check(offered(Engine(border,worldRules(),1),"world_border_clash")==alternate,"Missing pact was ignored");
    auto aid=s;
    conflict(aid,"ussr","germany");
    const auto britain=nationNumber(s,"great_britain"),france=nationNumber(s,"france"),ussr=nationNumber(s,"ussr");
    check(lendLease(aid,britain,ussr) && lendLease(aid,france,ussr),"Allied aid to USSR unavailable");
    aid.world["interdict:ussr:great_britain"]=num(1);
    aid.world["interdict_alliance:ussr:allies"]=num(1);
    check(!lendLease(aid,britain,ussr) && lendLease(aid,france,ussr)!=alternate,"Interdiction changed the wrong sender");
    italianVictory(s,alternate);
    internationalPolicy(s,alternate);
    aidRulings(s,alternate);
    airRulings(s,alternate);
    portScenarios(s,alternate);
    victoryRules(s,alternate);
    const auto hk=zoneNumber(s,"land_hong_kong");
    const auto japan=nationNumber(s,"japan"),kmt=nationNumber(s,"kmt");
    const auto germany=nationNumber(s,"germany");
    check(s.facilities.contains("facility_istanbul_major_port_black_sea")!=alternate,"Istanbul facility count");
    check(navalFacilitySeaZones(s,"facility_istanbul_major_port_aegean").size()==(alternate?2:1),"Istanbul coasts");
    conflict(s,"japan","kmt");
    conflict(s,"japan","ccp");
    auto pacific=s;
    moveClock(pacific,2,3,Phase::CombatMovement);
    recordLandAttack(pacific,japan,zoneNumber(s,"land_china_nanking"));
    check(income(pacific,"usa")==6+(alternate?5:0),"China declaration bonus");
    check(income(pacific,"france")==6 && income(pacific,"great_britain")==11,
          "Japan counted a second declaration against a country already at war");
    const auto& rules=*s.definition->catalog;
    for (const Id id:{"radar","improved_logistics","strategic_rockets"}) {
        const auto tech=technologyNumber(s,id);
        const auto goal=rules.technology(tech).thresholds[0];
        for (int die=1;die<=12;++die) {
            auto attempt=s;
            ChanceRequest r;
            r.purpose="economy_research:"+id;r.nation="germany";r.dice={DieSpec{}};
            ChanceOutcome o;o.faces={{die}};
            applyEconomyChance(attempt,r,o);
            check(attempt.nations.at(germany).technologyStages.at(tech)==int(alternate?die<=goal:die>=goal),
                  "Wrong research threshold "+id);
        }
    }
    auto policy=s;
    addUnit(policy,"germany","advanced_artillery","land_ger_western_germany","declaration");
    moveClock(policy,2,0,Phase::CombatMovement);
    Engine gun(policy,worldRules(),45);
    if (alternate) {
        play(gun,"land_declare_attrition","germany",{{"zone","land_neu_belgium"}});
        check(gun.state().nations.at(germany).atWarWith.contains(nationNumber(s,"belgium")),
              "Attrition did not declare war");
    } else check(!offered(gun,"land_declare_attrition"),"Unexpected attrition declaration");

    auto liberation=s;
    const auto id=addUnit(liberation,"kmt","airborne_infantry","land_hong_kong","glider");
    liberation.units.at(id).movementRemaining=0;
    liberation.territories.at(hk).possessor=japan;
    moveClock(liberation,2,7,Phase::Combat);
    captureLand(liberation,kmt,hk,{});
    check(liberation.territories.at(hk).possessor==nationNumber(liberation,"fec"),"No compulsory liberation");
    liberation.clock.phase=Phase::NonCombatMovement;
    Engine exit(liberation,worldRules(),17);
    check(!offered(exit,"end_phase"),"Stranded troops bypassed withdrawal");
    play(exit,alternate?"world_leave_liberated":"world_stranded_loss");
    check(exit.state().units.contains(id)==alternate && offered(exit,"end_phase"),"Wrong stranded resolution");

    auto red=s;
    const auto city=zoneNumber(s,"land_china_nanking");
    red.territories.at(city).possessor=nationNumber(s,"ccp");
    shipment(red,"ccp","militiaA");shipment(red,"ccp","militiaB");
    for (const Id project:{"militiaA","militiaB"})red.construction.at(project).type=knownUnitTypes(s).militia;
    moveClock(red,2,1,Phase::PlaceUnits);
    Engine levies(red,worldRules(),26);
    play(levies,"economy_place","ccp",{{"project","militiaA"},{"zone","land_china_nanking"}});
    bool second=false;
    for(const auto& a:levies.legalActions()) if(a.kind=="economy_place" && a.parameters.find("zone") &&
        a.parameters.require("zone").asString()=="land_china_nanking") second=true;
    check(second==alternate,"Chinese militia limit");
    auto contact=s;
    const auto ship=addUnit(contact,"germany","destroyer","sea_a43","fleet");
    const auto sub=addUnit(contact,"great_britain","submarine","sea_a43","patrol");
    conflict(contact,"germany","great_britain");
    moveClock(contact,2,0,Phase::Combat);
    auto patrol=contact;
    const auto air=addUnit(patrol,"germany","seaplane","sea_a43","airpatrol");
    patrol.units.at(air).gameFlags[mark::on_map]=1;
    patrol.units.at(air).gameFlags[mark::map_range]=1;
    registerNavalBattle(patrol,zoneNumber(s,"sea_a43"),germany,{air},{},V(O{{"defenders",A{sub}},{"no_scramble",true}}));
    Engine exposed(patrol,worldRules(),1);
    exposed.setDiceTapeForTesting({1});
    play(exposed,"naval_begin_battle");
    play(exposed,"naval_sub_protected");
    check(exposed.state().chance && exposed.state().chance->dice.size()==1,"Submarine withheld fire");
    exposed.resolveChance();
    check(offered(exposed,"naval_take_casualty",ship),"Submarine could not hit an uncommitted ship");
    registerNavalBattle(contact,zoneNumber(s,"sea_a43"),germany,{ship},{},V(O{{"defenders",A{sub}},{"no_scramble",true}}));
    Engine submarine(contact,worldRules(),82);
    play(submarine,"naval_begin_battle");
    check(offered(submarine,"naval_sub_protected")!=alternate,"Defending submarine protection");

    auto east=s;
    ensureDadao(east);
    addUnit(east,"dadao","infantry","land_manchuria_northern","occupation");
    conflict(east,"japan","usa");
    moveClock(east,3,3,Phase::CombatMovement);
    worldRules()->settle(east);
    check(controlledBy(east,nationNumber(s,"dadao"),japan)==alternate,"Dadao timing");
}

void variedRulings(const State& s) {
    tableRulings(s,false);
    auto table=game::json::parseFile(directory/"rulings.json");
    O changed;
    for (const auto& [id,spec]:table.asObject()) {
        check(option(s,id).asString()==spec.require("default").asString(),"Default drift: "+id);
        for (const auto& [value,label]:spec.require("options").asObject())
            if(value!=option(s,id).asString()) changed[id]=value;
    }
    auto alternative=loadWorld(directory,changed);
    for (const auto& [id,v]:changed) check(option(alternative,id).asString()==v.asString(),"Choice lost: "+id);
    tableRulings(alternative,true);
}

void choices(const State& s) {
    auto changed=loadWorld(directory,{{"land_fiji","great_britain"},{"australia","separate"},{"rivers","continuous"}});
    check(originalNation(changed,zoneNumber(changed,"land_fiji"))==nationNumber(changed,"great_britain"),
          "Island setting not applied");
    check(originalNation(changed,zoneNumber(changed,"land_gilbert_islands"))==nationNumber(changed,"fec"),
          "One island override changed another island");
    check(railRegion(changed,zoneNumber(changed,"land_aus_queensland"))=="separate","Rail override ignored");
    riverChoice(s,false);
    riverChoice(changed,true);
    bool failed=false;
    try { State::fromJson(changed.definition,s.toJson()); } catch(const std::exception&) { failed=true; }
    check(failed,"Restored a save under different table rules");
}
}
int main() {
    try {
        auto s=loadWorld(directory);
        setupAndRestore(s);
        choices(s);
        variedRulings(s);
        accountsAndResearch(s);
        convoyRaids(s);
        supplyTests(s);
        dispatchFactory(s);
        logisticalExceptions(s);
        strategicFleet(s);
        combinedOperations(s);
        commonwealthFleet(s);
        jointCommonwealth(s);
        expeditionTests(s);
        limitedWars(s);
        jointDefense(s);
        lendLeaseTests(s);
        passages(s);
        americanWaters(s);
        landingScreen(s);
        surpriseDeclaration(s);
        surpriseMovement(s);
        coveringFire(s);
        targetedLanding(s);
        worldAirMissions(s);
        chinaDeclarations(s);
        japaneseAttacks(s);
        nationalOperations(s);
        sovietArtillery(s);
        panzergrenadiers(s);
        sovietDefense(s);
        politicsAndControl(s);
        frenchSurrender(s);
        alliedEvacuation(s);
        victoryBonuses(s);
        treatyAndVictory(s);
        firstRound(s);
        std::cout<<"World tests passed\n";
    } catch (const std::exception& ex) {
        std::cerr<<ex.what()<<'\n';
        return 1;
    }
}
