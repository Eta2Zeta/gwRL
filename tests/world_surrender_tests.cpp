#include "world_helpers.hpp"
#include "game/politics.hpp"

#include <algorithm>
#include <iostream>

namespace {
using namespace world_test;
void lose(State& s,const Id& who,const std::vector<Id>& places, const Id& attacker="germany") {
    conflict(s,who,attacker);
    const auto enemy=nationNumber(s,attacker);
    for (const auto& z:places) s.territories.at(zoneNumber(s,z)).possessor=enemy;
}

void removeReadyProjects(State& s,const Id& who) {
    std::erase_if(s.construction,[&](const auto& pair){
        return pair.second.owner==nationNumber(s,who) && pair.second.remainingPayments.empty();
    });
}

void requireSurrender(const State& s,const Id& who) {
    const auto loser=nationNumber(s,who);
    check(s.politics.surrendered.contains(loser),who+" still active");
    check(possessedLand(s,loser).empty() && incomeRate(s,loser).total==0,who+" kept land or income");
    for (const auto& [id,u]:s.units) check(u.owner!=loser,who+" kept "+id);
    for (const auto& [id,p]:s.construction) check(p.owner!=loser,who+" kept "+id);
}

void resolveQueues(Engine& e,int count) {
    const auto rules=worldRules();
    int seen=0;
    while (e.state().chance) {
        const auto& event=*e.state().chance;
        check(event.purpose=="politics_surrender_queues" && ++seen<=count,"Unexpected roll "+event.purpose);
        const auto dice=event.dice.size();
        auto resumed=Engine::restore(e.state().definition,rules,e.serialize(false));
        check(resumed.state().planningKey()==e.state().planningKey(),"Interrupted surrender changed at reload");
        resumed.setDiceTapeForTesting(std::vector<int>(dice,12));
        resumed.resolveChance();
        e=std::move(resumed);
    }
    e.setDiceTapeForTesting({});
    check(seen==count && !e.state().world.contains("surrenders"),"Skipped a defeated power's ships");
    check(e.state().decisions.empty() || e.state().decisions.back().kind=="world_transfer_minor",
        "Unrelated pending decision at surrender");
}

void advanceTo(Engine& e,const Id& who) {
    for(int i=0;i<180;++i) {
        const auto& now=e.state();
        if (now.currentNationName()==who && now.clock.phase==Phase::Production) return;
        if (now.chance) { e.resolveChance();continue; }
        const auto options=e.legalActions();
        check(!options.empty(),"No orders in "+now.currentNationName()+" "+toString(now.clock.phase));
        auto act=options.front();
        for (const Id k:{"end_phase","economy_finish_research","economy_place"}) {
            auto found=std::find_if(options.begin(),options.end(),[&](const auto& a){return a.kind==k;});
            if(found!=options.end()){act=*found;break;}
        }
        e.step(act);
    }
    throw std::runtime_error("Turn never passed to "+who);
}

void commonwealth(State s,bool all) {
    const auto uk=nationNumber(s,"great_britain"),anzac=nationNumber(s,"anzac"),germany=nationNumber(s,"germany");
    assignSeats(s,setup(s).require("seats").require("6").asObject());
    moveClock(s,6,4,Phase::PlaceUnits);
    s.world["income:anzac"]=num(7);
    lose(s,"great_britain",{"land_gbr_london","land_cape_town","land_can_ottawa","land_aus_sydney","land_india_calcutta"});
    lose(s,"fec",{});
    lose(s,"anzac",{"land_aus_sydney"});
    if (all) lose(s,"anzac",{"land_nz_north_island","land_nz_south_island"});
    const auto original=commander(s,anzac);
    const auto fresh=addUnit(s,"anzac","infantry","land_aus_queensland","survivor");
    s.units.at(fresh).movementRemaining=0;
    removeReadyProjects(s,"great_britain");
    for(const Id country:{"fec","anzac"})queueShip(s,country,"heavy_cruiser",2,"captured");
    Engine e(s,worldRules(),14);
    play(e,"end_phase");
    resolveQueues(e,all?3:2);
    const auto& after=e.state();
    check(after.decisions.empty(),"A Commonwealth nation was mistaken for a controlled minor");
    requireSurrender(after,"great_britain");
    requireSurrender(after,"fec");
    check(after.construction.at("captured_fec_heavy_cruiser").owner==germany,"FEC ships awarded to wrong player");
    if (all) {
        requireSurrender(after,"anzac");
        check(after.construction.at("captured_anzac_heavy_cruiser").owner==germany,"ANZAC ship not captured");
    } else {
        check(!after.politics.surrendered.contains(anzac),"ANZAC surrendered while it held New Zealand");
        check(commander(after,anzac)==original && controlledBy(after,anzac,uk),"ANZAC assigned to another seat");
    }
    advanceTo(e,"great_britain");
    while (e.state().chance) e.resolveChance();
    check(vacantTurn(e.state())==all,"Skipped surviving ANZAC or retained an empty turn");
    if (!all) {
        check(e.state().units.at(fresh).movementRemaining>0,"Surviving ANZAC army never refreshed");
        check(movementController(e.state(),anzac),"British turn lost remaining ANZAC moves");
        const auto options=e.legalActions();
        check(!get(e.state(),"calls"),"Surrendered Great Britain received Call to Arms");
        check(std::any_of(options.begin(),options.end(),[](const auto& a){return a.nation=="anzac";}),
            "ANZAC cannot produce on its next turn");
    }
    advanceTo(e,"france");
}

void sharedConquest(State s,bool alternate) {
    moveClock(s,8,8,Phase::PlaceUnits);
    lose(s,"usa",{"land_usa_washington_dc","land_usa_chicago","land_usa_new_york"});
    conflict(s,"usa","japan");
    const auto japan=nationNumber(s,"japan");
    changePossession(s,zoneNumber(s,"land_usa_san_francisco"),japan,PossessionCause::Capture,japan);
    Engine game(s,worldRules(),9);
    play(game,"end_phase");
    resolveQueues(game,1);
    for (const auto& [key,b]:game.state().construction)
        if (key.starts_with("queue_1_usa")) check(nationName(s,b.owner)==(alternate?"japan":"germany"),
            "Ship awarded to wrong captor");
}

void transfer(State s,bool choice) {
    assignSeats(s,setup(s).require("seats").require("6").asObject());
    const auto siam=nationNumber(s,"siam"),japan=nationNumber(s,"japan");
    check(controlledBy(s,siam,japan),"Missing Siam");
    moveClock(s,1,3,Phase::PlaceUnits);
    lose(s,"japan",{"land_jap_tokyo"},"usa");
    Engine e(s,worldRules(),13);
    play(e,"end_phase");
    resolveQueues(e,1);
    if (choice) {
        const auto& next=e.state().decisions;
        check(!next.empty() && next.back().nation=="japan","Wrong player deciding Siam's transfer");
        auto restored=Engine::restore(s.definition,worldRules(),e.serialize(false));
        play(restored,"world_transfer_minor","japan",{{"minor","siam"},{"recipient","italy"}});
        e=std::move(restored);
    }
    const auto recipient=nationNumber(s,choice?"italy":"germany");
    check(e.state().decisions.empty() && controlledBy(e.state(),siam,recipient),"Lost controlled minor");
    check(commander(e.state(),siam)==commander(s,recipient),"No seat for transferred country");
    advanceTo(e,"great_britain");
}

void alliedRoll(State s) {
    const auto germany=nationNumber(s,"germany"),usa=nationNumber(s,"usa");
    for (const auto who:{"great_britain","france","fec","anzac"}) conflict(s,"germany",who);
    s.politics.surrendered.insert(usa);
    s.world["sudden_death"]=num(1);
    s.world["income:great_britain"]=num(25);
    s.world["income:france"]=num(18);
    for(auto& [z,t]:s.territories)
        if (t.possessor==germany && mapNode(s,z).require("is_victory_city").asBool())
            t.possessor=nationNumber(s,"great_britain");
    moveClock(s,17,0,Phase::PlaceUnits);
    s.clock.incomeCollected=true;
    check(score(s).require("leader").asString()=="allies","Allies need to lead this fixture");
    worldRules()->settle(s);
    Engine game(s,worldRules(),121);
    play(game,"world_defer_game_end","great_britain");
    check(!game.state().terminal && !game.state().chance && game.state().decisions.empty(),
        "Deferring the roll kept requesting a decision");
}

void denmark(State s) {
    const auto dk=nationNumber(s,"denmark"),germany=nationNumber(s,"germany"),britain=nationNumber(s,"great_britain");
    conflict(s,"germany","denmark");
    s.nations.at(dk).controllerNation=britain;
    s.nations.at(dk).player="allies";
    for(auto& [id,t]:s.territories) if(t.possessor==dk)t.possessor=germany;
    std::set<Id> troops,ships;
    for (const auto& [id,u]:s.units)if (u.owner==dk)(s.territories.contains(u.zone)?troops:ships).insert(id);
    check(!ships.empty(),"Missing Danish fleet");
    removePoliticalUnits(s,troops);
    moveClock(s,2,0,Phase::Combat);
    worldRules()->finishPhase(s);
    check(controlledBy(s,dk,britain) && !get(s,"eliminated:denmark"),"Danish ships were abandoned");
    removePoliticalUnits(s,ships);
    BuildProject upgrade;
    upgrade.id="unused_danish_upgrade";
    upgrade.owner=dk;
    upgrade.type=knownUnitTypes(s).infantry;
    upgrade.flags[mark::completed]=upgrade.flags[mark::lease_militia_upgrade]=upgrade.flags[mark::lease_received]=1;
    s.construction.emplace(upgrade.id,upgrade);
    moveClock(s,2,1,Phase::Combat);
    worldRules()->finishPhase(s);
    check(!s.construction.contains(upgrade.id),"A delivered upgrade kept an eliminated country alive");
    check(get(s,"eliminated:denmark") && !s.politics.surrendered.contains(dk) &&
        !s.nations.at(germany).atWarWith.contains(dk) && !controlledBy(s,dk,britain),
        "Elimination did not end control and war or counted as a surrender");
    check(!get(s,"eliminated:tannu_tuva"),"An unarmed country with land was removed");
}

void individual(State s,const Id& who,int turn,const std::vector<Id>& places) {
    const auto enemy=who=="usa"?"japan":"usa";
    moveClock(s,5,turn,Phase::PlaceUnits);
    lose(s,who,places,enemy);
    removeReadyProjects(s,who);
    Engine e(s,worldRules(),61);
    play(e,"end_phase");
    resolveQueues(e,1);
    requireSurrender(e.state(),who);
    advanceTo(e,who);
    check(vacantTurn(e.state()),"A surrendered seat still has a turn");
    for (int step=0;step<5;++step) {
        const auto actions=e.legalActions();
        check(actions.size()==1 && actions.front().kind=="end_phase","A surrendered nation issued an order");
        play(e,"end_phase");
    }
    check(e.state().currentNationName()==(turn==8?"germany":turn==6?"kmt":"great_britain"),
        "Vacant turn skipped a surviving power");
}
}

int main() {
    try {
        using namespace world_test;
        const auto s=loadWorld(directory);
        alliedRoll(s);
        denmark(s);
        transfer(s,true);
        sharedConquest(s,false);
        auto other=loadWorld(directory,{{"minor_transfer","automatic"},{"surrender_ships","last"}});
        transfer(other,false);
        sharedConquest(other,true);
        commonwealth(s,true);
        commonwealth(s,false);
        individual(s,"italy",6,{"land_ita_rome"});
        individual(other,"japan",3,{"land_jap_tokyo"});
        individual(s,"usa",8,{"land_usa_washington_dc","land_usa_chicago","land_usa_new_york","land_usa_san_francisco"});
        std::cout<<"World surrender tests passed\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
