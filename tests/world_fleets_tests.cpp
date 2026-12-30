#include "world_helpers.hpp"
#include "game/air.hpp"
#include "game/land_combat.hpp"
#include "game/politics.hpp"

#include <algorithm>
#include <iostream>
#include <set>

namespace {
using namespace world_test;
const Id origin="sea_a42",water="sea_a43",destination="sea_a39";

void startAtSea(State& s) {
    conflict(s,"germany","great_britain");
    moveClock(s,4,0,Phase::CombatMovement);
    s.world["supply:sea:combat_movement:germany:"+origin]=num(1);
}

void carriers(State s,bool sailIn,bool fly) {
    const auto hull=addUnit(s,"great_britain","light_carrier",water,"hull");
    const auto plane=addUnit(s,"great_britain","fighter",water,"deck");
    const auto ship=addUnit(s,"germany","battleship",sailIn?origin:water,"bow");
    attachCargo(s,hull,plane);
    startAtSea(s);
    Engine e(s,worldRules(),9);
    if (sailIn) {
        sail(e,ship,{origin,water});
        play(e,"naval_reaction_decline","great_britain");
    } else {
        play(e,"naval_start_move","germany",{{"unit",ship}});
        play(e,"naval_engage_force","germany");
    }
    const auto& battle=e.state().battles.begin()->second;
    check(battle.defenders.size()==2 && std::count(battle.defenders.begin(),battle.defenders.end(),plane)==1,
        "Deck aircraft missing or counted twice");
    play(e,"end_phase");
    play(e,"naval_begin_battle");
    check(offered(e,"air_ground",plane) && offered(e,"air_defend",plane),"Missing carrier decision");
    auto replay=Engine::restore(s.definition,worldRules(),e.serialize(false));
    check(offered(replay,"air_defend",plane),"Carrier choice lost on restart");
    if (fly) {
        play(replay,"air_defend","great_britain",{{"unit",plane}});
        check(!replay.state().units.at(plane).carriedBy && replay.state().units.at(plane).commitments.contains(
            MarkKey(mark::air_defending_carrier,hull)),"Defending plane stayed aboard");
        if(offered(replay,"naval_progress_battle"))play(replay,"naval_progress_battle");
        check(replay.state().chance && replay.state().chance->purpose=="naval_combat_roll","No fighter roll");
    } else {
        replay.setDiceTapeForTesting({1,12,12,12});
        play(replay,"air_ground","great_britain",{{"unit",plane}});
        for (int i=0;i<10 && replay.state().units.contains(hull);++i) {
            if (replay.state().chance) replay.resolveChance();
            else if (offered(replay,"naval_take_casualty",hull))play(replay,"naval_take_casualty","",{{"unit",hull}});
            else if (offered(replay,"naval_progress_battle"))play(replay,"naval_progress_battle");
            else throw std::runtime_error("Could not sink light carrier");
        }
        check(!replay.state().units.contains(hull) && !replay.state().units.contains(plane),
            "A grounded plane survived its side's defeat");
    }
}

void portDeck(State s,bool land) {
    const Id hull="setup_usa_sea_a30_fleet_carrier_1";
    const auto port=s.units.at(hull).gameFlags.argumentAfter(mark::in_port);
    check(port.has_value(),"Expected an American carrier in port");
    const auto at=s.units.at(hull).zone;
    const auto ashore=zoneName(s,at);
    const auto plane=addUnit(s,"usa","tactical_bomber",ashore,"berthed");
    s.units.at(plane).movementRemaining=0;
    moveClock(s,3,8,Phase::NonCombatMovement);
    check(airLandingAvailable(s,plane,hull)==land,"Deck ruling ignored");
    Engine e(s,worldRules(),19);
    bool offered=false;
    for(const auto& a:*e.legalActionMenu()) if(a.kind=="air_land_noncombat" &&
        a.parameters.require("unit").asString()==plane && a.parameters.require("destination").asString()==hull)
        offered=true;
    check(offered==land,"Berthed carrier menu and legality disagree");
    if(land){
        play(e,"air_land_noncombat","",{{"unit",plane},{"destination",hull}});
        check(e.state().units.at(plane).carriedBy==hull,"Alternative landing did not occupy a seat");
    }
    // A fleet carrier may sail out to a stranded aircraft even with a
    // closed deck in port. Its current land zone cannot rescue that plane.
    const auto sea=navalFacilitySeaZones(s,*port).front();
    s.world["income:usa"]=num(63);
    auto& u=s.units.at(plane);
    u.zone=sea;
    u.turnFlags[mark::air_in_flight]=1;
    check(!airLandingPlanAvailable(s) && airLandingPlanReachable(s),"Carrier sortie lost or counted as already at sea");
    s.units.at(hull).gameFlags.erase(MarkKey(mark::in_port,*port));
    s.units.at(hull).zone=sea;
    check(airLandingAvailable(s,plane,hull) && airLandingPlanAvailable(s),"Sailing did not open the deck");
}

void groundedRecovery(State s) {
    const auto deck=addUnit(s,"great_britain","light_carrier",water,"lost");
    const auto plane=addUnit(s,"great_britain","fighter",water,"ground");
    const auto relief=addUnit(s,"great_britain","light_carrier",water,"relief");
    const auto ship=addUnit(s,"germany","destroyer",water,"bow");
    attachCargo(s,deck,plane);
    startAtSea(s);
    s.clock.phase=Phase::Combat;
    registerNavalBattle(s,zoneNumber(s,water),nationNumber(s,"germany"),{ship},{},
                        V(O{{"defenders",A{deck,relief}}}));
    Engine e(s,worldRules(),8);
    e.setDiceTapeForTesting({1,1,1,1});
    play(e,"naval_begin_battle");
    play(e,"air_ground","great_britain");
    for (int i=0;i<16 && !offered(e,"naval_carrier_land");++i) {
        if(e.state().chance)e.resolveChance();
        else if(offered(e,"naval_take_casualty")) {
            const auto victim=e.state().units.contains(deck) && offered(e,"naval_take_casualty",deck)?deck:ship;
            play(e,"naval_take_casualty","",{{"unit",victim}});
        } else play(e,"naval_progress_battle");
    }
    check(!e.state().units.contains(deck) && !e.state().units.contains(ship) && offered(e,"naval_carrier_land",plane),
          "A grounded fighter did not get a landing after winning");
    auto restored=Engine::restore(s.definition,worldRules(),e.serialize(false));
    play(restored,"naval_carrier_land","great_britain",{{"unit",plane},{"destination",relief}});
    check(restored.state().units.at(plane).carriedBy==relief && !offered(restored,"naval_carrier_land"),
        "Grounded aircraft did not return to the relief carrier exactly once");
}

void submarineAmbush(State s) {
    const auto surface=addUnit(s,"germany","destroyer",origin,"column");
    const auto hunter=addUnit(s,"great_britain","advanced_submarine",water,"hunter");
    startAtSea(s);
    Engine e(s,worldRules(),13);
    sail(e,surface,{origin,water});
    play(e,"naval_reaction_engage","great_britain");
    check(e.state().chance && e.state().chance->dice.size()==1,"Moving ship cannot defend against a submarine");
    const auto& shots=e.state().battles.at(e.state().chance->continuation).data.require("naval_shots").asArray();
    check(shots.front().require("unit").asString()==surface &&
          shots.front().require("eligible").asArray().front().asString()==hunter,
          "Ship unable to return fire against submarine ambush");
}

void advancedSubmarines(State s,bool moving) {
    const Id a=moving?"great_britain":"germany", d=moving?"germany":"great_britain";
    const auto ordinary=addUnit(s,d,"submarine",water,"ordinary");
    const auto advanced=addUnit(s,d,"advanced_submarine",water,"advanced");
    const auto hunter=addUnit(s,a,"destroyer",water,"hunter");
    const auto plane=addUnit(s,a,"seaplane",water,"patrol");
    s.units.at(plane).gameFlags[mark::on_map]=1;
    s.units.at(plane).gameFlags[mark::map_range]=1;
    startAtSea(s);
    const auto zone=zoneNumber(s,water);
    const auto germany=nationNumber(s,"germany");
    if (!moving) {
        s.clock.phase=Phase::Combat;
        auto noPlane=s;
        removePoliticalUnits(noPlane,{plane});
        registerNavalBattle(noPlane,zone,germany,{hunter},{},V(O{{"defenders",A{advanced}},{"no_scramble",true}}));
        Engine alone(noPlane,worldRules(),42);
        play(alone,"naval_begin_battle");
        check(offered(alone,"naval_sub_protected") && offered(alone,"naval_sub_decline") &&
              !offered(alone,"naval_sub_unprotected"),"Advanced submarine offered ordinary hits");
    }
    const auto battle=moving?
        registerNavalBattle(s,zone,germany,{ordinary,advanced},{},V(O{{"defenders",A{plane}},
            {"no_scramble",true},{"context","movement_map"}})):
        registerNavalBattle(s,zone,germany,{hunter,plane},{},V(O{{"defenders",A{advanced,ordinary}},{"no_scramble",true}}));
    if (moving)beginNavalBattle(s,battle);
    Engine e(s,worldRules(),12);
    if (!moving)play(e,"naval_begin_battle");
    play(e,"naval_pair_destroyer",a);
    if(!moving)play(e,"naval_sub_protected",d,{{"unit",ordinary}});
    if(moving) {
        check(e.state().chance.has_value(),"Moving submarines unable to defend");
        e.setDiceTapeForTesting(std::vector<int>(e.state().chance->dice.size(),12));
        e.resolveChance();
    }
    check(e.state().chance && e.state().chance->dice.size()==2,"Expected one patrol and one destroyer roll");
    bool patrol=false,paired=false;
    for(const auto& shot:e.state().battles.at(battle).data.require("naval_shots").asArray()) {
        const auto& list=shot.require("eligible").asArray();
        const auto has=[&](const Id& key){return std::any_of(list.begin(),list.end(),
            [&](const V& entry){return entry.asString()==key;});};
        if(shot.require("unit").asString()==plane)patrol=has(ordinary) && has(advanced);
        if(shot.require("unit").asString()==hunter)paired=has(ordinary) && !has(advanced);
    }
    check(patrol && paired,"Paired destroyer and aircraft had the same submarine targets");
}

void coastalEntry(State s,bool declare) {
    const Id from="sea_i12",to="sea_p50";
    const auto japan=nationNumber(s,"japan"),uk=nationNumber(s,"great_britain"),fec=nationNumber(s,"fec");
    std::set<Id> present;
    for (const auto& [id,u]:s.units) if (u.zone==zoneNumber(s,to)) present.insert(id);
    removePoliticalUnits(s,present);
    const auto hull=addUnit(s,"japan","destroyer",from,"crossing");
    const auto submarine=addUnit(s,"japan","submarine",from,"silent");
    s.world["income:great_britain"]=num(25);
    s.world["aggression:japan"]=num(1);
    moveClock(s,5,3,Phase::NonCombatMovement);
    const auto path=zoneNumbers(s,{from,to});
    check(!validateNavalRoute(s,{{hull},path,false}).allowed,"Forgot the battery without a fleet");
    check(validateNavalRoute(s,{{submarine},path,false}).allowed,"Battery blocked a submarine");
    s.clock.phase=Phase::CombatMovement;
    Engine before(s,worldRules(),9);
    sail(before,hull,{from,to});
    check(before.state().units.at(hull).zone==path[0],"Crossed before asking the moving side");
    play(before,"naval_entry_peaceful","japan");
    auto e=Engine::restore(s.definition,worldRules(),before.serialize(false));
    check(e.state().decisions.back().nation=="great_britain","Commonwealth declaration sent to FEC");
    if (!declare) {
        play(e,"naval_entry_neutral","great_britain");
        check(e.state().units.at(hull).zone==path[1] && e.state().battles.empty() && !e.state().chance &&
            e.state().decisions.empty(),"Neutral battery fired anyway");
        return;
    }
    play(e,"naval_entry_defender_declare","great_britain");
    while (e.state().chance) e.resolveChance();
    check(e.state().nations.at(japan).atWarWith.contains(uk) && e.state().nations.at(japan).atWarWith.contains(fec),
        "War did not reach the battery owner");
    play(e,"world_coastal_fire","fec",{{"unit",hull}});
    e.setDiceTapeForTesting({3});
    e.resolveChance();
    check(!e.state().units.contains(hull) && e.state().battles.empty(),"A sunk destroyer kept moving");
}

void optionalSailing(State s,bool restricted) {
    const auto ship=addUnit(s,"germany","destroyer",origin,"bow");
    const auto carrier=addUnit(s,"germany","light_carrier",origin,"deck");
    moveClock(s,3,0,Phase::CombatMovement);
    auto path=zoneNumbers(s,{origin,water});
    check(validateNavalRoute(s,{{ship},path,true}).allowed!=restricted,"Wrong treatment of a quiet sea");
    check(validateNavalRoute(s,{{carrier},path,true}).allowed,"Removed carrier recovery route");
    addUnit(s,"great_britain","destroyer","sea_a35","target");
    path.push_back(zoneNumber(s,"sea_a35"));
    check(validateNavalRoute(s,{{ship},path,true}).allowed,"Quiet first step removed a later war window");
    Engine e(s,worldRules(),4);
    sail(e,ship,{origin,water,"sea_a35"});
    check(offered(e,"naval_entry_peaceful"),"War window missing after quiet first step");
}

void recoveryFlight(State s,bool commitment) {
    const Id target="sea_a33",pickup="sea_a35";
    const auto deck=addUnit(s,"germany","light_carrier",origin,"recovery");
    const auto plane=addUnit(s,"germany","fighter",origin,"strike");
    attachCargo(s,deck,plane);
    addUnit(s,"great_britain","destroyer",target,"defender");
    startAtSea(s);
    const auto route=zoneNumbers(s,{origin,water,pickup});
    check(validateNavalRoute(s,{{deck},route,true}).allowed!=commitment,"Wrong Q-076 order before takeoff");
    Engine e(s,worldRules(),6);
    play(e,"naval_air_attack","germany",{{"unit",plane},{"sea",target}});
    const auto& inFlight=e.state();
    check(inFlight.units.at(plane).movementRemaining==1 && !offered(e,"end_phase"),"A33 fighter could land too soon");
    check(validateNavalRoute(inFlight,{{deck},route,true}).allowed,"Attacking aircraft could not get a deck");
    if (commitment) {
        check(!validateNavalRoute(inFlight,{{deck},zoneNumbers(s,{origin,water}),true}).allowed,
              "A43 was out of range of the returning fighter");
        auto wrongOwner=inFlight;
        wrongOwner.units.at(plane).owner=nationNumber(s,"italy");
        check(!canRecoverAttacker(wrongOwner,wrongOwner.units.at(deck),zoneNumber(s,pickup)),"Foreign deck offered");
    }
    auto save=Engine::restore(s.definition,worldRules(),e.serialize(false));
    sail(save,deck,{origin,water,pickup});
    check(airLandingPlanAvailable(save.state()) && offered(save,"end_phase"),"A35 recovery did not enable combat");
    auto spots=airLandingSpots(save.state(),plane);
    check(spots==std::vector<Id>{deck},"Wrong recovery options at A33");
}

void emptyArea(State& s,const std::vector<Id>& locations) {
    const auto zones=zoneNumbers(s,locations);
    std::set<Id> present;
    for (const auto& [id,u]:s.units) if (std::find(zones.begin(),zones.end(),u.zone)!=zones.end()) present.insert(id);
    removePoliticalUnits(s,present);
}

void withdrawOrWin(Engine& e,const Id& casualty,const Id& scramble={}) {
    play(e,"naval_begin_battle");
    for (int i=0;i<36;++i) {
        if (e.state().chance) e.resolveChance();
        else if (offered(e,"naval_take_casualty",casualty)) play(e,"naval_take_casualty","",{{"unit",casualty}});
        else if (offered(e,"naval_progress_battle")) play(e,"naval_progress_battle");
        else if (offered(e,"naval_retreat_begin")) play(e,"naval_retreat_begin");
        else if (offered(e,"naval_retreat_unit")) play(e,"naval_retreat_unit");
        else if (offered(e,"naval_finish_battle")) play(e,"naval_finish_battle");
        else if (!scramble.empty() && offered(e,"air_scramble",scramble)) play(e,"air_scramble","",{{"unit",scramble}});
        else if (offered(e,"air_decline_scramble")) play(e,"air_decline_scramble");
        else if (offered(e,"naval_decline_scramble")) play(e,"naval_decline_scramble");
        else if (offered(e,"air_land")) play(e,"air_land");
        else if (std::none_of(e.state().battles.begin(),e.state().battles.end(),[](const auto& row){
            return row.second.flags.value(mark::naval_battle);
        })) return;
        else throw std::runtime_error("Unfinished sea combat at "+e.state().battles.begin()->second.stage+
            (e.legalActions().empty()?"":" "+e.legalActions().front().kind));
    }
    throw std::runtime_error("Sea combat did not finish");
}

void mixedScreen(State s,bool shipsWait,bool together) {
    const Id start="sea_a11",sea="sea_a23",airfield="land_ger_western_germany";
    emptyArea(s,{start,sea,"land_gbr_london","land_gbr_southern_england"});
    const auto guard=addUnit(s,"great_britain","destroyer",sea,"destroyer");
    const auto patrol=addUnit(s,"great_britain","fighter",sea,"patrol");
    s.units.at(patrol).gameFlags[mark::on_map]=1;
    s.units.at(patrol).gameFlags[mark::map_range]=1;
    const auto fighter=addUnit(s,"germany","fighter",airfield,"fighter");
    const auto bomber=addUnit(s,"germany","strategic_bomber",airfield,"bomber");
    const auto cruiser=addUnit(s,"germany","heavy_cruiser",start,"cruiser");
    const auto transport=addUnit(s,"germany","naval_transport",start,"invasion");
    const auto troops=addUnit(s,"germany","infantry",start,"land");
    attachCargo(s,transport,troops);
    startAtSea(s);
    s.world["supply:sea:combat_movement:germany:"+start]=num(1);
    Engine e(s,worldRules(),59);
    play(e,"naval_start_move","germany",{{"unit",cruiser}});
    if (shipsWait) play(e,"naval_force_add","germany",{{"unit",transport}});
    for (const auto& a:e.legalActions()) if (a.kind=="naval_route" &&
        canonicalJson(a.parameters.require("request").require("path"))==canonicalJson(V(A{start,sea}))) {
        e.step(a);
        break;
    }
    play(e,"naval_reaction_decline","great_britain");
    if (shipsWait) {
        play(e,"naval_screen_add","germany",{{"unit",cruiser}});
        play(e,"naval_screen_confirm","germany");
    }
    // A fresh air attack engages the fighter even though it let the ships pass.
    play(e,"naval_air_attack","germany",{{"unit",fighter},{"sea",sea}});
    const auto& defenders=e.state().battles.begin()->second.defenders;
    check(std::find(defenders.begin(),defenders.end(),patrol)!=defenders.end(),"A23 patrol missed the new air attack");
    play(e,"air_screen_continue","germany",{{"unit",bomber}});
    play(e,"end_phase");
    auto restored=Engine::restore(s.definition,worldRules(),e.serialize(false));
    restored.setDiceTapeForTesting({1,12,12,12,12,12});
    withdrawOrWin(restored,patrol);
    const auto& after=restored.state();
    check(!after.units.contains(patrol) && after.units.contains(guard),"A23 needed a surviving destroyer alone");
    check(!shipsWait || after.units.at(transport).zone==zoneNumber(s,start),"Transport stayed with the destroyer");
    const bool fly=!(shipsWait && together);
    check(after.units.at(bomber).turnFlags.value(mark::air_screening_ready)==int(fly) &&
          offered(restored,"air_bomb",bomber)==fly,"Wrong Q-074 release of waiting bomber");
    if (fly) play(restored,"air_bomb","germany",{{"unit",bomber},{"target","setup_great_britain_land_gbr_london_major_factory_1"}});
    else check(!after.units.at(bomber).turnFlags.value(mark::air_in_flight),"Blocked bomber stayed airborne");
}

void scrambleTiming(State s,bool immediate) {
    const Id start="sea_a11",sea="sea_a23",base="land_gbr_london";
    emptyArea(s,{start,sea,base,"land_gbr_southern_england"});
    const auto fighter=addUnit(s,"great_britain","fighter",base,"london");
    s.units.at(fighter).commitments.insert(MarkKey(mark::air_battle,"air_mission_1"));
    const auto ship=addUnit(s,"germany","heavy_cruiser",start,"attack");
    addUnit(s,"great_britain","destroyer",sea,"screen");
    startAtSea(s);
    s.world["supply:sea:combat_movement:germany:"+start]=num(1);
    const auto invader=addUnit(s,"germany","infantry",base,"invader");
    registerLandBattle(s,zoneNumber(s,base),nationNumber(s,"germany"),{invader},
                       {{invader,zoneNumber(s,"land_gbr_southern_england")}});
    Engine e(s,worldRules(),9);
    sail(e,ship,{start,sea});
    play(e,"end_phase");
    e.setDiceTapeForTesting(std::vector<int>(12,12));
    withdrawOrWin(e,"",fighter);
    auto restored=Engine::restore(s.definition,worldRules(),e.serialize(false));
    const auto& plane=restored.state().units.at(fighter);
    check(plane.turnFlags.value(mark::air_battle_turn)==int(s.clock.playerTurnSerial+1),"Fighter did not defend");
    check(!restored.state().world.contains("scramble:"+fighter) &&
          plane.zone==zoneNumber(s,immediate?base:sea) && bool(plane.turnFlags.value(mark::scrambled))!=immediate,
          "Wrong return timing after scramble");
    auto defended=restored.state();
    defended.facilities.at("facility_gbr_london_airfield").damage=1;
    AirRules{}.finishPhase(defended);
    check(defended.units.at(fighter).zone==zoneNumber(s,base),"Battle damage destroyed a returning fighter");
    play(restored,"land_begin_battle");
    for (int i=0;i<12 && !restored.state().battles.empty();++i) {
        check(!offered(restored,"air_defend",fighter) && !offered(restored,"air_scramble",fighter),
              "A returned aircraft got a second defense");
        if (offered(restored,"land_progress_battle")) play(restored,"land_progress_battle");
        else if (offered(restored,"world_capital")) play(restored,"world_capital","great_britain");
        else if (offered(restored,"land_keep_crew")) play(restored,"land_keep_crew");
        else if (restored.state().chance) restored.resolveChance();
        else throw std::runtime_error("London capture stalled "+restored.state().battles.begin()->second.stage+
            (restored.legalActions().empty()?"":" "+restored.legalActions().front().kind));
    }
    check(restored.state().territories.at(zoneNumber(s,base)).possessor==nationNumber(s,"germany") &&
          restored.state().units.contains(fighter)!=immediate,"Wrong fate of grounded aircraft in captured London");
    auto fallen=restored.state();
    AirRules{}.finishPhase(fallen);
    check(!fallen.units.contains(fighter),"Scrambled fighter returned to captured London");
}

void controlledLanding(State s,bool separate,bool intercept=false) {
    const Id start="sea_m1",approach="sea_m2",beach="land_tunisia";
    const auto germany=nationNumber(s,"germany"),france=nationNumber(s,"france");
    const auto vichy=nationNumber(s,"vichy"),free=nationNumber(s,"free_france");
    moveClock(s,0,0,Phase::Combat);
    declareWar(s,germany,france,DeclarationMode::MajorPowerDeclaration);
    changePossession(s,zoneNumber(s,"land_fra_paris"),germany,PossessionCause::Capture);
    worldRules()->settle(s);
    Engine succession(s,worldRules(),45);
    while (succession.state().chance && succession.state().chance->purpose=="world_income") succession.resolveChance();
    check(succession.state().chance && succession.state().chance->purpose=="world_french_surrender","Expected succession");
    succession.setDiceTapeForTesting(std::vector<int>(succession.state().chance->dice.size(),9));
    succession.resolveChance();
    play(succession,"world_capital","free_france");
    while (offered(succession,"world_french_stay")) play(succession,"world_french_stay");
    s=succession.state();
    emptyArea(s,{start,approach,beach});
    s.territories.at(zoneNumber(s,beach)).possessor=free;
    const auto guard=addUnit(s,"free_france","destroyer",approach,"watch");
    if (intercept) addUnit(s,"free_france","submarine",approach,"hidden");
    const auto cruiser=addUnit(s,"germany","heavy_cruiser",start,"cover");
    const auto minorShip=addUnit(s,"vichy","destroyer",start,"armed");
    const auto lift=addUnit(s,"vichy","naval_transport",start,"lift");
    const auto troops=addUnit(s,"vichy","infantry",start,"troops");
    attachCargo(s,lift,troops);
    moveClock(s,5,0,Phase::CombatMovement);
    s.world["supply:sea:combat_movement:germany:"+start]=num(1);
    Engine e(s,worldRules(),12);
    sail(e,cruiser,{start,approach});
    if (intercept) play(e,"naval_reaction_decline","free_france");
    const auto route=zoneNumbers(s,{start,approach});
    check(!validateNavalRoute(e.state(),{{minorShip},route,true}).allowed,"Vichy attacked Germany’s sea target too");
    check(validateNavalRoute(e.state(),{{lift},route,true}).allowed==separate,"Wrong Q-071 landing ruling");
    if (!separate) return;
    play(e,"naval_start_move","vichy",{{"unit",lift}});
    play(e,"naval_route","vichy",{{"screened_by","germany"}});
    if (intercept) play(e,"naval_reaction_decline","free_france");
    check(waitingOnScreening(e.state(),lift) && !offered(e,"naval_start_move",lift) &&
          e.state().battles.size()==1 && e.state().battles.begin()->second.attackers==std::vector<Id>{cruiser},
          "Vichy joined the sea battle or did not wait");
    play(e,"end_phase");
    if (intercept) {
        e.setDiceTapeForTesting({1,12,1,12});
        play(e,"naval_begin_battle");
        play(e,"naval_sub_decline","free_france");
        for (int i=0;i<16 && !offered(e,"naval_reaction_engage");++i) {
            if (e.state().chance) e.resolveChance();
            else if (offered(e,"naval_take_casualty",guard)) play(e,"naval_take_casualty","",{{"unit",guard}});
            else if (offered(e,"naval_progress_battle")) play(e,"naval_progress_battle");
            else throw std::runtime_error("No submarine reaction after winning the naval screen");
        }
        auto saved=Engine::restore(s.definition,worldRules(),e.serialize());
        play(saved,"naval_reaction_decline","free_france");
        play(saved,"naval_declare_assault","",{{"transport",lift},{"zone",beach}});
        play(e,"naval_reaction_engage","free_france");
        check(e.state().battles.begin()->second.attacker==vichy,"Wrong fleet intercepted");
        for (int i=0;i<18 && !e.state().battles.empty();++i) {
            if (e.state().chance) e.resolveChance();
            else if (offered(e,"naval_take_casualty",lift)) play(e,"naval_take_casualty","",{{"unit",lift}});
            else if (offered(e,"naval_progress_battle")) play(e,"naval_progress_battle");
            else throw std::runtime_error("Submarine failed to finish its reaction");
        }
        check(!e.state().units.contains(lift) && !e.state().units.contains(troops) && e.state().units.contains(cruiser),
              "Interception hit the screening force or spared the transport");
        return;
    }
    auto failed=e.clone();
    failed.setDiceTapeForTesting({12,12});
    withdrawOrWin(failed,guard);
    for (const auto& id:{lift,troops})
        check(failed.state().units.at(id).zone==route.front(),"Vichy stayed after Germany failed");
    auto won=Engine::restore(s.definition,worldRules(),e.serialize(false));
    won.setDiceTapeForTesting({1,12});
    withdrawOrWin(won,guard);
    check(!won.state().units.contains(guard) && !waitingOnScreening(won.state(),lift) &&
          !offered(won,"naval_start_move",lift),"Vichy gained movement from a German battle");
    play(won,"naval_declare_assault","",{{"zone",beach},{"transport",lift},{"cargo",troops}});
    check(won.state().battles.begin()->second.attacker==vichy,"Landing lost Vichy ownership");
}

void lateDeclaration(State s,bool inCombat,bool responds) {
    const auto german=nationNumber(s,"germany"),russia=nationNumber(s,"ussr"),france=nationNumber(s,"france");
    const auto ship=addUnit(s,"germany","heavy_cruiser",water,"german");
    const auto guard=addUnit(s,"great_britain","destroyer",water,"british");
    const auto newShip=addUnit(s,"ussr","submarine",water,"soviet");
    const auto hidden=addUnit(s,"ussr","submarine",water,"submerged");
    const auto hull=addUnit(s,"france","light_carrier",water,"deck");
    const auto plane=addUnit(s,"france","fighter",water,"fighter");
    const auto transport=addUnit(s,"france","naval_transport",water,"transport");
    const auto convoy=addUnit(s,"france","destroyer",water,"escort");
    const auto soldier=addUnit(s,"france","infantry",water,"cargo");
    s.units.at(convoy).gameFlags[mark::escort]=1;
    s.units.at(hidden).turnFlags[mark::submerged]=1;
    attachCargo(s,hull,plane);
    attachCargo(s,transport,soldier);
    startAtSea(s);
    const auto z=zoneNumber(s,water);
    const auto battle=registerNavalBattle(s,z,german,{ship},{},V(O{{"defenders",A{guard}}}));
    s.world["income:ussr"]=num(19);
    if (inCombat)s.clock.phase=Phase::Combat;
    if (responds)declareWar(s,russia,german,DeclarationMode::MajorPowerDeclaration);
    else declareWar(s,german,russia,DeclarationMode::MajorPowerDeclaration);
    declareWar(s,german,france,DeclarationMode::MajorPowerDeclaration);
    const auto& units=s.battles.at(battle).defenders;
    std::set<Id> expected{guard,hull,plane,transport};
    if(!inCombat)expected.insert(newShip);
    check(units.size()==expected.size() && std::set<Id>(units.begin(),units.end())==expected,
        "A late declaration brought the wrong powers or ships into a pending battle");
    check(bool(get(s,"supply:attacked:"+newShip))==!inCombat,"Wrong patrol interdiction restriction");
    check(s.battles.size()==1,"Late declaration created a separate battle");
}

void surfaceDefense(State s) {
    const auto attacker=addUnit(s,"germany","battleship",origin,"bow");
    const auto guard=addUnit(s,"great_britain","light_cruiser",water,"guard");
    const auto escort=addUnit(s,"great_britain","destroyer",water,"escort");
    const auto sub=addUnit(s,"great_britain","submarine",water,"sub");
    const auto hidden=addUnit(s,"great_britain","submarine",water,"hidden");
    const auto convoy=addUnit(s,"turkey","naval_transport",water,"troopship");
    const auto troops=addUnit(s,"turkey","infantry",water,"passenger");
    const auto raider=addUnit(s,"great_britain","battlecruiser",water,"raider");
    const auto neutral=addUnit(s,"france","destroyer",water,"neutral");
    s.units.at(escort).gameFlags[mark::escort]=1;
    s.units.at(raider).gameFlags[mark::raider]=1;
    s.units.at(hidden).turnFlags[mark::submerged]=1;
    attachCargo(s,convoy,troops);
    conflict(s,"turkey","germany");
    s.nations.at(nationNumber(s,"turkey")).controllerNation=nationNumber(s,"great_britain");
    s.nations.at(nationNumber(s,"turkey")).player="allies";
    startAtSea(s);
    Engine e(s,worldRules(),19);
    sail(e,attacker,{origin,water});
    if (offered(e,"naval_entry_peaceful")) {
        play(e,"naval_entry_peaceful");
        if (offered(e,"naval_entry_neutral")) play(e,"naval_entry_neutral");
    }
    play(e,"naval_reaction_decline","great_britain");
    const auto defenders=[&]{
        const auto& b=e.state().battles.begin()->second;
        return std::set<Id>(b.defenders.begin(),b.defenders.end());
    };
    check(defenders()==std::set<Id>{guard,sub,convoy,raider},"Wrong defenders in shared sea zone");
    play(e,"world_engage_escorts");
    check(defenders().contains(escort),"Attacker could not include escorts");
    play(e,"world_ignore_escorts");
    check(!defenders().contains(escort) && !defenders().contains(neutral) && !defenders().contains(troops),
        "Excluded escort, bystander or transport cargo participated");
    play(e,"end_phase");
    play(e,"naval_begin_battle");
    play(e,"naval_ignore_raider");
    check(offered(e,"naval_sub_decline",sub) && !offered(e,"naval_sub_decline",hidden),
        "Surface battle omitted submarine or involved submerged submarine");
}

void routePair(Engine& e,const Id& attacker,const Id& other,const Id& end) {
    play(e,"naval_start_move","germany",{{"unit",attacker}});
    play(e,"naval_force_add","germany",{{"unit",other}});
    const A path{origin,water,end};
    const auto valid=validateNavalRoute(e.state(),{{attacker,other},zoneNumbers(e.state(),{origin,water,end}),true});
    check(valid.allowed,"No screening route "+valid.reason);
    for (const auto& a:e.legalActions()) if (a.kind=="naval_route" &&
        canonicalJson(a.parameters.require("request").require("path"))==canonicalJson(V(path))) {
        e.step(a);break;
    }
    check(e.state().decisions.empty() || e.state().decisions.back().kind!="naval_force_selection","No naval route offered");
}

void multipleScreens(State s,bool success) {
    const Id secondDest="sea_a35";
    std::vector<Id> screens,continuing;
    for(int i=0;i<2;i++) {
        screens.push_back(addUnit(s,"germany","heavy_cruiser",origin,"screen"+std::to_string(i)));
        continuing.push_back(addUnit(s,"germany","destroyer",origin,"other"+std::to_string(i)));
    }
    const auto guard=addUnit(s,"great_britain","destroyer",water,"guard");
    startAtSea(s);
    Engine e(s,worldRules(),3);
    for(int i=0;i<2;i++) {
        routePair(e,screens[i],continuing[i],i?secondDest:destination);
        play(e,"naval_screen_add","germany",{{"unit",screens[i]}});
        play(e,"naval_screen_confirm","germany");
    }
    check(e.state().battles.size()==1,"Simultaneous screens split a battle");
    for (const auto& ship:continuing)
        check(waitingOnScreening(e.state(),ship) && !offered(e,"naval_start_move",ship),"Lost a pending route");
    play(e,"end_phase");
    e.setDiceTapeForTesting({success?1:12,12,12});
    play(e,"naval_begin_battle");
    for (int i=0;i<18 && !offered(e,"naval_screen_continue_route") && !e.state().battles.empty();++i) {
        if (e.state().chance)e.resolveChance();
        else if (offered(e,"naval_take_casualty",guard))play(e,"naval_take_casualty","",{{"unit",guard}});
        else if (offered(e,"naval_progress_battle"))play(e,"naval_progress_battle");
        else if (offered(e,"naval_retreat_begin"))play(e,"naval_retreat_begin");
        else if (offered(e,"naval_retreat_unit"))play(e,"naval_retreat_unit");
        else throw std::runtime_error("Merged screening stalled");
    }
    if (success) for(int i=0;i<2;i++) {
        auto restored=Engine::restore(s.definition,worldRules(),e.serialize(false));
        check(restored.state().planningKey()==e.state().planningKey(),"Pending routes changed at reload");
        play(restored,"naval_screen_continue_route","germany");
        e=std::move(restored);
    }
    check(e.state().battles.empty() && e.state().decisions.empty(),"Stale screening order");
    for(int i=0;i<2;i++)
        check(e.state().units.at(continuing[i]).zone==zoneNumber(s,success?(i?secondDest:destination):origin),
              "Continuing force followed another group's route or failed to retreat");
}

void screen(State s) {
    const auto attacker=addUnit(s,"germany","heavy_cruiser",origin,"bow");
    const auto other=addUnit(s,"germany","destroyer",origin,"other");
    const auto guard=addUnit(s,"great_britain","destroyer",water,"guard");
    const auto sub=addUnit(s,"great_britain","submarine",water,"sub");
    startAtSea(s);
    Engine e(s,worldRules(),9);
    routePair(e,attacker,other,destination);
    play(e,"naval_reaction_decline","great_britain");
    play(e,"naval_screen_add","germany",{{"unit",attacker}});
    play(e,"naval_screen_confirm","germany");
    play(e,"end_phase");
    e.setDiceTapeForTesting({1,12,12,12});
    play(e,"naval_begin_battle");
    play(e,"naval_sub_decline","great_britain",{{"unit",sub}});
    for (int i=0;i<12 && !offered(e,"naval_screen_continue_route");++i) {
        if (e.state().chance)e.resolveChance();
        else if (offered(e,"naval_take_casualty",guard))play(e,"naval_take_casualty","",{{"unit",guard}});
        else if (offered(e,"naval_progress_battle"))play(e,"naval_progress_battle");
        else throw std::runtime_error("Screening stalled");
    }
    play(e,"naval_screen_continue_route","germany");
    check(offered(e,"naval_reaction_engage"),"A surfaced sub could not challenge the continuing force");
    play(e,"naval_reaction_decline","great_britain");
    check(e.state().units.at(other).zone==zoneNumber(s,destination),"Continuing ship did not reach destination");
}
}
int main() {
    try {
        using namespace world_test;
        auto s=loadWorld(directory);
        carriers(s,true,true);
        carriers(s,false,false);
        portDeck(s,false);
        portDeck(loadWorld(directory,{{"carrier_port","land"}}),true);
        groundedRecovery(s);
        submarineAmbush(s);
        advancedSubmarines(s,false);
        advancedSubmarines(loadWorld(directory,{{"subs","exposed"}}),false);
        advancedSubmarines(s,true);
        surfaceDefense(s);
        lateDeclaration(s,false,true);
        lateDeclaration(s,false,false);
        lateDeclaration(s,true,true);
        coastalEntry(s,false);
        coastalEntry(s,true);
        optionalSailing(s,false);
        optionalSailing(loadWorld(directory,{{"naval_purpose","restricted"}}),true);
        recoveryFlight(loadWorld(directory,{{"naval_purpose","restricted"}}),false);
        recoveryFlight(loadWorld(directory,{{"naval_purpose","committed"}}),true);
        controlledLanding(s,false);
        auto partner=loadWorld(directory,{{"landing_screen","separate"}});
        controlledLanding(partner,true);
        controlledLanding(partner,true,true);
        scrambleTiming(s,false);
        scrambleTiming(loadWorld(directory,{{"scramble_return","battle"}}),true);
        mixedScreen(s,true,false);
        auto together=loadWorld(directory,{{"mixed_screen","together"}});
        mixedScreen(together,true,true);
        mixedScreen(together,false,true);
        screen(s);
        multipleScreens(s,true);
        multipleScreens(s,false);
        std::cout<<"World fleet tests passed\n";
    } catch (const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
