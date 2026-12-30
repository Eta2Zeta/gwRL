#include "world_helpers.hpp"
#include "game/air.hpp"
#include "game/economy.hpp"
#include "game/land_combat.hpp"
#include "game/movement.hpp"
#include "game/politics.hpp"

#include <algorithm>
#include <iostream>

namespace {
using namespace world_test;

bool order(const Engine& e,const Id& kind,const Id& key,const Id& value) {
    for(const auto& a:*e.legalActionMenu())if(a.kind==kind && a.parameters.find(key) &&
        a.parameters.require(key).asString()==value)return true;
    return false;
}

void railConsent(State s,bool split) {
    const Id from="land_ger_bavaria",via="land_aut_austria",to="land_ita_northern_italy";
    const auto germany=nationNumber(s,"germany"),italy=nationNumber(s,"italy");
    assignSeats(s,setup(s).require("seats").require(split?"6":"3").asObject());
    conflict(s,"germany","great_britain");
    conflict(s,"italy","great_britain");
    refreshAlliances(s);
    s.territories.at(zoneNumber(s,via)).possessor=germany;
    const auto piece=addUnit(s,"germany","infantry",from,"border");
    moveClock(s,4,0,Phase::NonCombatMovement);
    const RouteRequest route{piece,zoneNumbers(s,{from,via,to}),MovementMode::StrategicRail,false};
    check(politicallyFriendly(s,germany,italy) && validateRoute(s,route).allowed!=split,
        "Rail movement used alliance instead of the controlling seats");
    Engine e(s,worldRules(),55);
    if (split) {
        play(e,"world_request_rail","germany",{{"holder","italy"}});
        check(e.state().decisions.back().nation=="italy","German player answered for Italy");
        auto accepted=Engine::restore(s.definition,worldRules(),e.serialize(false));
        play(accepted,"world_grant_rail","italy",{{"requester","germany"}});
        check(validateRoute(accepted.state(),route).allowed,"Accepted rail transit unavailable");
        play(e,"world_deny_rail","italy");
        check(!order(e,"world_request_rail","holder","italy") && !validateRoute(e.state(),route).allowed,
            "Denied request immediately repeated or gave access");
        interrupt(e,"world_grant_rail","italy",{{"requester","germany"}});
    } else check(!order(e,"world_request_rail","holder","italy"),"Single seat asked itself for rail access");
    check(strategicRailCapacity(e.state(),"europe")==4 && strategicRailUsed(e.state(),"europe")==0,
          "Wrong opening European allowance");
    play(e,"movement_route","germany",{{"path",A{from,via,to}},{"unit",piece},{"mode","strategic_rail"}});
    check(strategicRailUsed(e.state(),"europe")==1 && e.state().units.at(piece).zone==zoneNumber(s,to),
          "Foreign rail move did not use exactly one strategic move");
    if(split) {
        auto later=e.state();
        moveClock(later,5,0);
        worldRules()->beginTurn(later);
        check(!railAccess(later,germany,italy),"Rail access leaked to another turn");
    }
}

void joinDefense(State s,bool respond) {
    const auto germany=nationNumber(s,"germany"),uk=nationNumber(s,"great_britain");
    const auto france=nationNumber(s,"france");
    const Id where="land_fra_picardy";
    const auto site=zoneNumber(s,where);
    const auto soldier=addUnit(s,"germany","infantry",where,"column");
    const auto bystander=addUnit(s,"great_britain","infantry",where,"visitor");
    const auto quiet=addUnit(s,"great_britain","destroyer","sea_a43","quiet");
    addUnit(s,"germany","destroyer","sea_a43","subgroup");
    conflict(s,"germany","france");
    conflict(s,"france","italy");
    conflict(s,"great_britain","italy");
    refreshAlliances(s);
    s.world["income:great_britain"]=num(25);
    s.world["aggression:germany"]=num(1);
    moveClock(s,7,0,Phase::CombatMovement);
    const auto id=registerLandBattle(s,site,germany,{soldier},{{soldier,zoneNumber(s,"land_neu_belgium")}});
    const auto& b=s.battles.at(id);
    check(politicallyFriendly(s,uk,france) && !std::count(b.defenders.begin(),b.defenders.end(),bystander),
          "Allied bystander entered a battle while at peace");
    declareWar(s,respond?uk:germany,respond?germany:uk,DeclarationMode::MajorPowerDeclaration);
    check(std::count(b.defenders.begin(),b.defenders.end(),bystander)==1 && s.battles.size()==1 &&
        s.units.at(quiet).commitments.empty(),"New war missed the land defense or created an attack in a quiet sea");
}

void turkishCounterattack(State s) {
    const auto british=nationNumber(s,"great_britain"),turkey=nationNumber(s,"turkey"),soviet=nationNumber(s,"ussr");
    const Id start="land_tur_eastern_anatolia",enemy="land_usr_transcaucasia";
    s.world["income:ussr"]=num(19);
    moveClock(s,6,2,Phase::CombatMovement);
    recordLandAttack(s,soviet,zoneNumber(s,start));
    check(text(s,"control:turkey")=="great_britain" && !controlledBy(s,turkey,british),
        "Turkey changed hands before the combat phase");
    s.clock.phase=Phase::Combat;
    worldRules()->finishPhase(s);
    conflict(s,"great_britain","ussr");
    worldRules()->settle(s);
    check(controlledBy(s,turkey,british) && !s.nations.at(turkey).gameFlags.value(mark::incorporated),
          "Turkey aligned with its controller");
    const auto infantry=addUnit(s,"turkey","infantry",start,"counter");
    moveClock(s,6,4,Phase::CombatMovement);
    check(!landAccess(s,turkey,zoneNumber(s,"land_northern_iraq"),true),"Turkey could start a second war");
    Engine e(s,worldRules(),16);
    play(e,"movement_route","",{{"unit",infantry},{"path",A{start,enemy}}});
    const auto& battle=e.state().battles.begin()->second;
    check(battle.attacker==turkey && battle.defender==soviet,"Turkey cannot counterattack under British control");
}

void balkans(State s) {
    const auto ussr=nationNumber(s,"ussr"),germany=nationNumber(s,"germany");
    const auto hungary=nationNumber(s,"hungary");
    s.world["income:ussr"]=num(19);
    auto& defender=s.nations.at(hungary);
    defender.controllerNation=nationNumber(s,"italy");
    defender.player="axis";
    moveClock(s,6,2,Phase::CombatMovement);
    recordLandAttack(s,ussr,zoneNumber(s,"land_hun_hungary"));
    s.clock.phase=Phase::Combat;
    worldRules()->finishPhase(s);
    check(defender.gameFlags.value(mark::incorporated) &&
          s.territories.at(zoneNumber(s,"land_hun_hungary")).possessor==germany,
          "Soviet attack missed previously controlled Hungary");
    check(!s.nations.at(nationNumber(s,"romania")).gameFlags.value(mark::incorporated) &&
          !s.nations.at(nationNumber(s,"bulgaria")).gameFlags.value(mark::incorporated),
          "The other two Balkan countries aligned before France fell");
}

void winterWar(State s,bool sign) {
    const auto soviet=nationNumber(s,"ussr"),finland=nationNumber(s,"finland"),germany=nationNumber(s,"germany");
    moveClock(s,5,2,Phase::CombatMovement);
    s.nations.at(soviet).treasury=8;
    Engine pact(s,worldRules(),101);
    interrupt(pact,"world_offer_pact","germany",{{"treaty","molotov"}});
    play(pact,"world_accept_pact","ussr");
    auto attack=pact.state();
    const auto target=zoneNumber(s,"land_fin_viipuri_province");
    check(landAccess(attack,soviet,target,true) &&
          !landAccess(attack,soviet,zoneNumber(s,"land_fin_southern_finland"),true),"Winter War limits");
    recordLandAttack(attack,soviet,target);
    check(text(attack,"control:finland")=="germany","Wrong Winter War defender");
    attack.clock.phase=Phase::Combat;
    changePossession(attack,target,soviet,PossessionCause::Capture,soviet);
    auto rules=worldRules();
    rules->settle(attack);
    Engine choice(attack,rules,99);
    check(offered(choice,"world_moscow_treaty") && offered(choice,"world_continue_winter_war"),
        "No unilateral decision after taking Viipuri");
    auto after=Engine::restore(s.definition,rules,choice.serialize(false));
    play(after,sign?"world_moscow_treaty":"world_continue_winter_war","ussr");
    auto position=after.state();
    rules->finishPhase(position);
    check(controlledBy(position,finland,germany) && position.nations.at(finland).atWarWith.contains(soviet)!=sign,
          "Peace changed German control or left the wrong belligerents");
    moveClock(position,6,0,Phase::PlaceUnits);
    Engine game(position,rules,44);
    check(order(game,"recruitment_roll","beneficiary","finland")!=sign,"Finnish recruitment at peace");
    check(lendLeasePermitted(position,germany,finland)!=sign,"Finnish aid at peace");
    interrupt(game,"world_break_pact","germany",{{"treaty","molotov"}});
    interrupt(game,"politics_declare_war","germany",{{"target","ussr"}});
    while (game.state().chance) game.resolveChance();
    check(bool(game.state().nations.at(finland).gameFlags.value(mark::incorporated))!=sign,
          "Finland ignored the Moscow treaty during a German-Soviet war");
    if (sign) {
        interrupt(game,"world_break_pact","ussr",{{"treaty","moscow"}});
        check(game.state().nations.at(soviet).treasury==3 && game.state().nations.at(finland).gameFlags.value(mark::incorporated),
            "Breaking the treaty did not cost five and align Finland");
    }
}

void frenchMobilization(State s) {
    const auto france=nationNumber(s,"france");
    const Id from="land_fra_alsace_lorraine",to="land_ger_bavaria";
    const auto target=zoneNumber(s,to);
    conflict(s,"france","germany");
    moveClock(s,3,5,Phase::CombatMovement);
    const auto plane=addUnit(s,"france","medium_bomber",from,"bomber");
    const auto cargo=addUnit(s,"france","airborne_infantry",from,"drop");
    const auto transport=addUnit(s,"france","air_transport",from,"lift");
    attachCargo(s,transport,cargo);
    check(!landAccess(s,france,target,true) && aircraftFlightAccess(s,france,target,true),
        "French restriction must distinguish air missions from land attacks");
    Engine e(s,worldRules(),92);
    auto canReach=[&](const Engine& game,const Id& kind,const Id& unit){
        for(const auto& a:*game.legalActionMenu())if(a.kind==kind && a.parameters.require("unit").asString()==unit &&
            a.parameters.require("path").asArray().back().asString()==to)return true;
        return false;
    };
    check(canReach(e,"air_bomb",plane) && !canReach(e,"air_assault",transport),
        "French bombing blocked or airborne troops attacked early");
    s.world["france_war_turns"]=num(1);
    Engine next(s,worldRules(),92);
    check(landAccess(s,france,target,true) && canReach(next,"air_assault",transport),"France still mobilizing");
}

void chineseGift(State s,bool evolves) {
    const Id target="land_manchuria_northern",source="land_manchuria_western",ally="land_manchuria_eastern";
    const auto site=zoneNumber(s,target),start=zoneNumber(s,source),neighbor=zoneNumber(s,ally);
    const auto uk=nationNumber(s,"great_britain"),kmt=nationNumber(s,"kmt"),japan=nationNumber(s,"japan");
    conflict(s,"great_britain","japan");
    conflict(s,"kmt","japan");
    s.territories.at(start).possessor=uk;
    s.territories.at(neighbor).possessor=kmt;
    if(evolves)for(const Id z:{"land_china_beiping","land_china_hopeh","land_china_suiyuan","land_china_yunnan"})
        s.territories.at(zoneNumber(s,z)).possessor=kmt;
    std::set<Id> remove;
    for (const auto& [id,u]:s.units)if(u.zone==site || u.zone==start || u.zone==neighbor) remove.insert(id);
    removePoliticalUnits(s,remove);
    const auto army=addUnit(s,"great_britain","cavalry",source,"army");
    const auto plane=addUnit(s,"great_britain","fighter",source,"air");
    const auto later=addUnit(s,"great_britain","fighter",source,"next");
    moveClock(s,8,4,Phase::Combat);
    refreshPoliticalState(s);
    check(s.nations.at(kmt).gameFlags.value(mark::possessed_land_ipp)==(evolves?12:7),"KMT fixture value");
    check(s.decisions.empty() && !politicallyFriendly(s,kmt,uk),"KMT already aligned");
    for (auto& id:{army,plane}) {
        auto& u=s.units.at(id);
        u.zone=site;
        u.route={start,site};
        u.commitments.insert(mark::combat_move);
        u.movementRemaining=1;
    }
    s.units.at(plane).turnFlags[mark::air_in_flight]=1;
    const auto battle=registerLandBattle(s,site,uk,{army,plane},{{army,start},{plane,start}});
    Engine e(s,worldRules(),71);
    play(e,"land_begin_battle");
    for(int i=0;i<10 && !offered(e,"air_land",plane);++i) {
        if(e.state().chance)e.resolveChance();
        else play(e,"land_progress_battle");
    }
    check(offered(e,"air_land",plane) && e.state().territories.at(site).possessor==japan,
        "Possession changed before aircraft landed");
    for (const auto& a:e.legalActions()) if(a.kind=="air_land")
        check(a.parameters.require("destination").asString()!=ally,"Landed using a future alignment");
    auto resume=Engine::restore(s.definition,worldRules(),e.serialize(false));
    play(resume,"air_land","",{{"unit",plane},{"destination",source}});
    play(resume,"land_progress_battle","",{{"battle",battle}});
    play(resume,"politics_give_capture","great_britain",{{"recipient","kmt"},{"requires_withdrawal",true}});
    const auto& after=resume.state();
    check(after.territories.at(site).possessor==kmt && politicallyFriendly(after,uk,kmt)==evolves,
          "China gift changed the wrong alliance");
    check(bool(after.units.at(army).turnFlags.value(mark::must_withdraw_from_chinese_gift))!=evolves,
          "Obligation did not follow alignment after gift");
    check(airLandingAvailable(after,later,neighbor)==evolves && !airLandingAvailable(after,later,site),
          "Later landing allowed on wrong Chinese land");
    if(evolves)play(resume,"politics_choose_capital","kmt",{{"zone","land_china_nanking"},{"factory",true}});
    for(int i=0;i<3 && offered(resume,"land_progress_battle");++i)
        play(resume,"land_progress_battle");
    check(resume.state().battles.empty(),"Unresolved land gift");
}
}

int main() {
    try {
        auto s=world_test::loadWorld(world_test::directory);
        chineseGift(s,true);
        chineseGift(s,false);
        railConsent(s,true);
        railConsent(s,false);
        joinDefense(s,true);
        joinDefense(s,false);
        turkishCounterattack(s);
        balkans(s);
        winterWar(s,true);
        winterWar(s,false);
        frenchMobilization(s);
        std::cout<<"World relations tests passed\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
