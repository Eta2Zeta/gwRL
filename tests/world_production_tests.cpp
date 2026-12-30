#include "world_helpers.hpp"

#include <algorithm>
#include <iostream>
#include <set>

namespace {
using namespace world_test;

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
