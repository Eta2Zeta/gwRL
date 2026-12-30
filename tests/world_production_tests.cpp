#include "world_helpers.hpp"
#include "game/movement.hpp"
#include "game/economy.hpp"
#include "game/politics.hpp"

#include <algorithm>
#include <iostream>
#include <set>

namespace {
using namespace world_test;

bool hasOrder(const Engine& e,const Id& kind,const Id& field,const Id& value) {
    for (const auto& a:*e.legalActionMenu()) {
        if (a.kind!=kind)continue;
        const auto* param=a.parameters.find(field);
        if (param && param->asString()==value)return true;
    }
    return false;
}

void scorchedTrack(State s) {
    const Id from="land_usr_western_ukraine",to="land_pol_east_poland";
    const auto a=zoneNumber(s,from),b=zoneNumber(s,to);
    const auto ussr=nationNumber(s,"ussr");
    const auto track=railroadId(s,a,b);
    s.territories.at(b).possessor=ussr;
    s.nations.at(ussr).technologyStages[knownTechnologies(s).improved_logistics]=4;
    const auto unit=addUnit(s,"ussr","infantry",from,"scorch");
    moveClock(s,6,2,Phase::Combat);
    check(inSupply(s,ussr,b),"Missing printed link to East Poland");
    Engine game(s,worldRules(),23);
    play(game,"world_scorch_rail","ussr",{{"rail",track}});
    const auto marsh=zoneNumber(s,"land_usr_southern_belorussia");
    check(railUndamaged(game.state(),a,marsh),"Destroying the westward link also removed the marsh line");
    play(game,"world_scorch_rail","ussr",{{"rail",railroadId(s,a,marsh)}});
    auto after=Engine::restore(s.definition,worldRules(),game.serialize(false)).state();
    check(!railUndamaged(after,a,marsh),"Scorched impassable crossing survived");
    check(!railUndamaged(after,a,b) && !railUndamaged(after,b,a,true) && !inSupply(after,ussr,b),
          "A printed line still carried supply after Scorched Earth");
    moveClock(after,6,2,Phase::NonCombatMovement);
    const RouteRequest route{unit,{a,b},MovementMode::StrategicRail,false};
    check(!validateRoute(after,route).allowed,"A train used destroyed track");

    moveClock(after,7,2);
    after.nations.at(ussr).treasury=8;
    beginEconomyTurn(after);
    Engine rebuild(after,worldRules(),23);
    for (const auto& a:*rebuild.legalActionMenu()) if (a.kind=="economy_purchase" && a.parameters.find("border") &&
        a.parameters.require("row").asString().find("railroad")!=Id::npos)
        check(a.parameters.require("zone").asString()!=from || a.parameters.require("border").asString()!=zoneName(s,marsh),
              "Rebuilding track across the impassable marsh");
    play(rebuild,"economy_purchase","ussr",{{"row","ussr_major_railroad"},{"zone",from},{"border",to}});
    auto ready=rebuild.state();
    ready.clock.phase=Phase::PlaceUnits;
    Engine place(ready,worldRules(),23);
    play(place,"economy_place","ussr",{{"zone",from}});
    auto next=place.state();
    check(railUndamaged(next,a,b) && !railUndamaged(next,a,b,true),"New track used for same-turn supply");
    moveClock(next,8,2,Phase::NonCombatMovement);
    check(validateRoute(next,route).allowed && inSupply(next,ussr,b),"Rebuilt track unavailable next turn");
}

void strategicRoutes(State s) {
    const auto germany=nationNumber(s,"germany");
    // The shorter route to Yunnan arrives on the Yangtze. Reaching Tibet
    // without switching channels requires a train via Annam-Tonkin.
    const Id from="land_china_hunan",coast="land_kwangtung",south="land_annam_tonkin";
    const Id yunnan="land_china_yunnan",sikang="land_china_sikang",tibet="land_tibet";
    const Id inland="land_china_kweichow";
    for (const auto& z:{from,coast,south,yunnan,sikang,tibet,inland})
        s.territories.at(zoneNumber(s,z)).possessor=germany;
    const auto train=addUnit(s,"germany","infantry",from,"long");
    moveClock(s,7,0,Phase::NonCombatMovement);
    check(!validateRoute(s,{train,zoneNumbers(s,{from,inland,yunnan,sikang,tibet}),MovementMode::StrategicRail}).allowed,
          "The waterway ruling allowed a mid-river transfer");
    check(validateRoute(s,{train,zoneNumbers(s,{from,coast,south,yunnan,sikang,tibet}),MovementMode::StrategicRail}).allowed,
          "Connecting train to the Mekong rejected");
    Engine game(s,worldRules(),42);
    play(game,"movement_route","germany",{{"unit",train},{"path",A{from,coast,south,yunnan,sikang,tibet}}});
    check(strategicRailUsed(game.state(),"asia")==1,"A combined river and rail route used two moves");
}

void commonwealthFactories(State s) {
    const auto tech=knownTechnologies(s).improved_logistics;
    for(const auto& who:{"great_britain","fec","anzac"})
        s.nations.at(nationNumber(s,who)).technologyStages[tech]=4;
    moveClock(s,9,4,Phase::NonCombatMovement);
    const Id calcutta="land_india_calcutta",benares="land_india_benares";
    const Id sydney="land_aus_sydney",nsw="land_aus_new_south_wales";
    const Id factory="setup_fec_land_india_calcutta_minor_factory_1";
    check(!validateFactoryRailRoute(s,factory,zoneNumbers(s,{calcutta,benares,"land_india_bengal"})).allowed,
        "Calcutta factory left FEC Home Country");
    Engine game(s,worldRules(),71);
    play(game,"movement_factory_rail","fec",{{"path",A{calcutta,benares}}});
    check(strategicRailUsed(game.state(),"asia")==1 && game.state().facilities.at(factory).zone==zoneNumber(s,benares),
        "Calcutta factory moved without using Commonwealth capacity");
    play(game,"movement_factory_rail","anzac",{{"path",A{sydney,nsw}}});
    check(strategicRailUsed(game.state(),"asia")==2 && strategicRailCapacity(s,"asia")==2,
        "Sydney factory failed to share the Commonwealth strategic rail limit");
}

void regionalAllowance(State s) {
    const auto germany=nationNumber(s,"germany");
    const Id a="land_azerbaijan",east="land_tur_eastern_anatolia",shortcut="land_usr_transcaucasia",b="land_tur_ankara";
    const Id north="land_iran_northern_iran",south="land_iran_southern_iran",iraq="land_southern_iraq",syria="land_syria";
    for (const auto& z:{a,b,east,shortcut,north,south,iraq,syria})
        s.territories.at(zoneNumber(s,z)).possessor=germany;
    s.nations.at(germany).technologyStages[knownTechnologies(s).improved_logistics]=4;
    const auto train=addUnit(s,"germany","infantry",a,"regional");
    moveClock(s,8,0,Phase::NonCombatMovement);
    Engine game(s,worldRules(),73);
    const auto local=validateRoute(s,{train,zoneNumbers(s,{a,north,south,iraq,syria,east,b}),MovementMode::StrategicRail});
    check(local.allowed,"Local route rejected: "+local.reason);
    const auto through=validateRoute(s,{train,zoneNumbers(s,{a,shortcut,east,b}),MovementMode::StrategicRail});
    check(through.allowed && through.regions.size()==2,"Expected the shortcut to cross two regions");
    matching(*game.legalActionMenu(),"movement_route","germany",{{"unit",train},{"path",A{a,shortcut,east,b}}});
    play(game,"movement_route","germany",{{"unit",train},{"path",A{a,north,south,iraq,syria,east,b}}});
    check(strategicRailUsed(game.state(),"middle_east")==1 && !strategicRailUsed(game.state(),"soviet_union"),
        "A regional detour spent the Soviet allowance");
}

void railwayAndRoad(State s,bool communist) {
    const Id who=communist?"ccp":"kmt",place=communist?"land_china_shensi":"land_china_yunnan";
    const Id row=who+"_minor_artillery",aa=who+"_minor_anti_aircraft_artillery";
    const auto actor=nationNumber(s,who),soviet=nationNumber(s,"ussr");
    const auto recipient=zoneNumber(s,place);
    const int turn=communist?1:7;
    auto prepare=[&](State& p){
        moveClock(p,4,turn);
        p.nations.at(actor).treasury=8;
        beginEconomyTurn(p);
    };
    conflict(s,who,"japan");
    prepare(s);
    Engine closed(s,worldRules(),17);
    check(!hasOrder(closed,"economy_purchase","row",row) && !hasOrder(closed,"economy_purchase","row",aa),
          "Purchase without the required route for "+who);
    if (communist) {
        const auto border=zoneNumber(s,"land_china_hopeh");
        s.territories.at(border).possessor=soviet;
        s.territories.at(zoneNumber(s,"land_china_tsinghai")).possessor=actor;
        prepare(s);
        check(ccpSovietRailConnected(s,recipient) && !incomeRate(s,actor).components.contains("soviet_rail"),
              "Rail to Soviet possession confused with rail to Home Country");
        auto damaged=s;
        for(auto& [id,r]:damaged.rails)if (r.endpointA==recipient || r.endpointB==recipient)
            r.damageByEndpoint[recipient]=1;
        check(!hasOrder(Engine(damaged,worldRules(),18),"economy_purchase","row",row),
              "A broken railroad unlocked Comintern Brothers");
        auto home=s;
        for(const auto z:{"land_china_beiping","land_manchuria_rehe","land_manchuria_eastern"})
            home.territories.at(zoneNumber(s,z)).possessor=soviet;
        check(!incomeRate(home,actor).components.contains("soviet_rail"),"CCP collected via a new route");
        prepare(home);
        check(incomeRate(home,actor).components.at("soviet_rail")==2,"Missing CCP rail bonus to Soviet Home Country");
    } else {
        moveClock(s,2,turn,Phase::PlaceUnits);
        incorporateNation(s,nationNumber(s,"warlord_yunnan"),actor);
        prepare(s);
        check(burmaRoadOpen(s),"Burma Road did not open");
        auto early=s;
        moveClock(early,3,turn);
        check(!hasOrder(Engine(early,worldRules(),21),"economy_purchase","row",row),
              "A January 1938 Burma Road opened early");
    }
    Engine e(s,worldRules(),17);
    play(e,"economy_purchase",who,{{"row",row}});
    play(e,"economy_purchase",who,{{"row",aa}});
    check(e.state().nations.at(actor).treasury==0,"Special artillery price");
    auto placement=e.state();
    placement.clock.phase=Phase::PlaceUnits;
    Engine placeUnits(placement,worldRules(),19);
    for (int i=0;i<2;i++) {
        for (const auto& a:*placeUnits.legalActionMenu()) if (a.kind=="economy_place" && a.nation==who)
            check(a.parameters.require("zone").asString()==place,"Artillery offered outside connected territory");
        play(placeUnits,"economy_place",who,{{"zone",place}});
    }
    check(!hasOrder(placeUnits,"economy_place","zone",place),"Placed too many artillery units");
}

void threshold(State s,const Id& who,int turn,int limit,int factories) {
    const auto n=nationNumber(s,who);
    auto r=worldRules();
    moveClock(s,6,turn);
    s.world["income:"+who]=num(limit-1);
    r->beginTurn(s);r->settle(s);
    check(s.chance && s.chance->purpose=="world_income","No opening income roll for "+who);
    Engine game(s,r,32);
    game.setDiceTapeForTesting({1,12});
    game.resolveChance();
    check(income(game.state(),who)==limit,"Missed threshold");
    std::set<Id> places;
    for (const auto& a:game.legalActions()) if (a.kind=="economy_research")
        places.insert(a.parameters.require("facility").asString());
    check(int(places.size())==factories,"Opening income did not unlock every factory for "+who);
    play(game,"economy_purchase",who,{{"row",who+"_major_infantry"}});
    check(offered(game,"economy_research"),"Purchase ended research");
    play(game,"economy_research",who,{{"technology","improved_construction"}});
    game.resolveChance();
    check(game.state().nations.at(n).technologyStages.at(technologyNumber(s,"improved_construction"))==1,
        "Research did not survive a purchase");
    for (const auto& a:game.legalActions()) if (a.kind=="economy_research" || a.kind=="world_research")
        check(a.parameters.require("technology").asString()!="improved_construction","Duplicated technology in one round");
    play(game,"economy_finish_research",who);
    check(!offered(game,"economy_research") && offered(game,"end_phase"),"Finishing research blocked production");
}

void antiDiplomacy(State s,bool restricted) {
    const auto ger=nationNumber(s,"germany"),gb=nationNumber(s,"great_britain"),ireland=nationNumber(s,"ireland");
    moveClock(s,8,0);
    const auto normal=incomeRate(s,gb).total;
    s.world["diplomacy:great_britain:ireland"]=num(2);
    s.world["diplomacy:germany:sweden"]=num(1);
    auto rules=worldRules();
    check(!offered(Engine(s,rules,1),"world_anti_diplomacy"),"Anti-diplomacy without Improved Logistics");
    s.nations.at(ger).technologyStages[technologyNumber(s,"improved_logistics")]=4;
    check(incomeRate(s,gb).total==normal+1,"Diplomatic income not updated on reaching stage two");
    check(offered(Engine(s,rules,2),"world_anti_diplomacy")!=restricted,"Anti-diplomacy at peace");
    conflict(s,"germany","ussr");
    for (int die:{2,3}) {
        Engine game(s,rules,2);
        const auto option=matching(game.legalActions(),"world_anti_diplomacy","germany",
            {{"rival","great_britain"},{"target","ireland"},{"stage",num(2)}});
        game.step(option);
        check(game.state().chance && game.state().chance->purpose=="world_anti_diplomacy",
              "Missing anti-diplomacy roll");
        auto restored=Engine::restore(s.definition,rules,game.serialize(false));
        restored.setDiceTapeForTesting({die});
        restored.resolveChance();
        const auto& after=restored.state();
        check(diplomacyAccess(after,gb,ireland)==(die>2) && incomeRate(after,gb).total==normal+int(die>2),
            "Diplomacy status, access or income did not follow the die");
        check(!offered(restored,"world_anti_diplomacy") && get(after,"diplomacy_rolls:germany")==0 &&
            get(after,"diplomacy:germany:sweden")==1,"Diplomacy pool consumed or anti-diplomacy repeated");
        if(die>2) {
            auto later=after;
            moveClock(later,9,0);
            check(offered(Engine(later,rules,4),"world_anti_diplomacy"),"Roll unavailable next turn");
        }
    }
}

void recapture(State s,bool regained) {
    const auto ussr=nationNumber(s,"ussr"),germany=nationNumber(s,"germany");
    const auto kiev=zoneNumber(s,"land_usr_kiev");
    s.world["income:ussr"]=num(30);
    conflict(s,"ussr","germany");
    moveClock(s,5,0,Phase::Combat);
    const auto original=incomeRate(s,ussr).total;
    changePossession(s,kiev,germany,PossessionCause::Capture,germany);
    check(income(s,"ussr")==27 && incomeRate(s,ussr).total==original-3,"Kiev loss reduced income twice");
    changePossession(s,kiev,ussr,PossessionCause::Liberation,ussr);
    check(income(s,"ussr")==27+3*int(regained) &&
        incomeRate(s,ussr).total==original-(regained?0:3),"Kiev recapture ignored the table ruling");
    s.world["income:ussr"]=num(1);
    changePossession(s,kiev,germany,PossessionCause::Capture,germany);
    changePossession(s,kiev,ussr,PossessionCause::Liberation,ussr);
    check(income(s,"ussr")==int(regained),"Recapture created extra income");
}

void fleetPrices(State s,bool dynamic) {
    const auto usa=nationNumber(s,"usa");
    auto rules=worldRules();
    moveClock(s,7,8);
    s.world["income:usa"]=num(63);
    s.nations.at(usa).treasury=50;
    std::set<Id> capitals;
    for (const auto& [id,u]:s.units) if (s.definition->catalog->unit(u.type).classes.contains(knownUnitClasses(s).capital_ship))
        capitals.insert(id);
    removePoliticalUnits(s,capitals);
    addUnit(s,"usa","heavy_battleship","sea_p30","flag");
    addUnit(s,"japan","fleet_carrier","sea_p15","enemy");
    rules->beginTurn(s);
    rules->settle(s);
    const Id hull="queue_1_usa_fleet_carrier";
    const auto first=s.construction.at(hull).paidIpp;
    check(first==5 && s.construction.at(hull).remainingPayments.front()==(dynamic?4:5),
        "Big Blue Fleet missed a ship already on the queue");
    s.nations.at(usa).technologyStages[technologyNumber(s,"improved_construction")]=4;
    rules->settle(s);
    check(s.construction.at(hull).remainingPayments.front()==(dynamic?3:5),
        "Improved Construction did not stack with fleet discount");
    Engine e(s,rules,73);
    play(e,"economy_advance","usa",{{"project",hull}});
    const auto paid=dynamic?3:5;
    check(e.state().construction.at(hull).paidIpp==first+paid && e.state().nations.at(usa).treasury==50-paid,
        "Wrong amount charged for later construction");
    play(e,"economy_purchase","usa",{{"row","usa_major_battleship"},{"price","improved_construction_combine"}});
    auto next=e.state();
    addUnit(next,"japan","battleship","sea_p15","lostDiscount");
    rules->settle(next);
    bool combined=false;
    for (const auto& [id,p]:next.construction) if(p.owner==usa && p.type==unitTypeNumber(next,"battleship")) {
        check(p.paidIpp==10 && p.remainingPayments==std::vector<int>{dynamic?6:5},
            "Combining stages also discounted the final stage");
        combined=true;
    }
    check(combined && next.construction.at(hull).remainingPayments==std::vector<int>{dynamic?4:5} &&
        next.construction.at(hull).paidIpp==first+paid,"Lost objective changed paid stages or kept its discount");
}

void wartimeProduction(State s,bool byPhase) {
    const auto ussr=nationNumber(s,"ussr");
    s.world["income:ussr"]=num(46);
    s.nations.at(ussr).treasury=80;
    moveClock(s,9,2);
    queueShip(s,"ussr","battleship",2,"start");
    auto rules=worldRules();
    rules->beginTurn(s);
    rules->settle(s);
    Engine e(s,rules,5);
    interrupt(e,"politics_declare_war","ussr",{{"target","germany"}});
    while(e.state().chance)e.resolveChance();
    check(get(e.state(),"motherland")==10,"Missed war declared during Production");
    const Id old="start_ussr_battleship";
    check(e.state().construction.at(old).remainingPayments.front()==(byPhase?5:6),"Prior Soviet order price");
    play(e,"economy_purchase","ussr",{{"row","ussr_major_battleship"}});
    for (const auto& [id,p]:e.state().construction)
        if (p.owner==ussr && id!=old && p.type==unitTypeNumber(s,"battleship")) {
            check(p.paidIpp==5 && p.remainingPayments==std::vector<int>(2,byPhase?6:5),
                "Soviet first wartime discount lasted the wrong number of turns");
            return;
        }
    throw std::runtime_error("Soviet ship purchase not recorded");
}
}
int main() {
    try {
        using namespace world_test;
        const auto s=loadWorld(directory);
        threshold(s,"usa",8,10,4);
        threshold(s,"ussr",2,15,3);
        antiDiplomacy(s,false);
        antiDiplomacy(loadWorld(directory,{{"anti_diplomacy","supply"}}),true);
        scorchedTrack(s);
        strategicRoutes(loadWorld(directory,{{"rivers","continuous"}}));
        regionalAllowance(s);
        commonwealthFactories(s);
        railwayAndRoad(s,true);
        railwayAndRoad(s,false);
        recapture(s,true);
        fleetPrices(s,true);
        wartimeProduction(s,true);
        auto other=loadWorld(directory,{{"stage_discounts","fixed"},{"soviet_war_price","project"},{"soviet_recapture","reroll"}});
        recapture(other,false);
        fleetPrices(other,false);
        wartimeProduction(other,false);
        std::cout<<"World production tests passed\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
