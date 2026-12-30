#include "world_helpers.hpp"

#include <iostream>
#include <map>
#include <set>

namespace {
using namespace world_test;

void cards(const State& s) {
    const auto data=game::json::parseFile(directory/"objectives.json");
    const auto table=score(s);
    std::set<Id> titles;
    std::map<Id,int> possible;
    int checked=0;
    for (const auto& item:table.require("objectives").asArray()) {
        const auto& title=item.require("title").asString();
        titles.insert(title);
        const auto n=nationNumber(s,item.require("nation").asString());
        possible[s.nations.at(n).alliance.value()]+=item.require("possible").asInt();
        const auto& card=data.require(title);
        check(!card.require("requirement").asString().empty() && !card.require("reward").asString().empty(),title);
        if (const auto* alt=card.find("alternate"))
            check(option(s,alt->require("ruling").asString()).isString(),"Unknown ruling in "+title);
        if (const auto* sites=item.find("sites"))
            for (const auto& z:sites->asArray()) check(s.territories.contains(zoneNumber(s,z.require("zone").asString())),title);
        if (const auto* techs=item.find("technologies"))
            for (const auto& k:techs->asArray()) (void)technologyNumber(s,k.asString());
        if (title=="The Sun Never Sets") {
            check(item.require("qualified").asInt()==2 && !item.require("eligible").asBool() &&
                  item.require("points").asInt()==0,"Peacetime objective score");
            check(item.require("sites").asArray().size()==5,"Missing Commonwealth bases");
        }
        if (title=="Festung Europa") check(item.require("sites").asArray().size()==7,"Missing Atlantic garrisons");
        if (title=="Chinese Civil War") check(item.require("landValue").asInt()>0,"Missing territorial income");
        ++checked;
    }
    check(titles.size()==data.asObject().size() && checked==26,"Objective descriptions drifted");
    check(possible==std::map<Id,int>{{"axis",10},{"allies",10},{"comintern",10}},
          "Each alliance must have ten objective points available");
    check(table.require("fleets").require("japan").asInt()>0,"Missing Pacific fleet comparison");
}

// All three alliances must be able to win an ordinary game or break
// a tie. Victory cities count only for a nation at war with a major.
void finishWithLeader(State s,const Id& side,bool sudden) {
    const auto rules=worldRules();
    const Id winner=side=="axis"?"germany":side=="allies"?"usa":"ussr";
    const auto power=nationNumber(s,winner);
    conflict(s,winner,side=="axis"?"ussr":"germany");
    const auto city=zoneNumber(s,side=="axis"?"land_usr_moscow":"land_ger_berlin");
    s.territories.at(city).possessor=power;
    if (side=="axis"){
        s.territories.at(zoneNumber(s,"land_usr_stalingrad")).possessor=power;
        s.politics.capitals[nationNumber(s,"ussr")]=zoneNumber(s,"land_usr_leningrad");
    }
    if (side=="allies") s.world["income:usa"]=num(63);
    s.construction.clear();
    moveClock(s,16,sudden?7:8,Phase::PlaceUnits);
    if(sudden)s.world["sudden_death"]=num(1);
    rules->settle(s);
    check(!s.chance && s.decisions.empty(),"Pending pre-scoring work in "+side);
    const auto tally=score(s);
    check(tally.require("leader").asString()==side,"Unexpected leader in the "+side+" fixture");
    check(tally.require("cities").asArray().size()==10 &&
          tally.require("totals").require(side).asInt()>=1,"Missing victory city");
    const auto lost=tally.require("lost_capitals").asInt();
    check(lost==1,"Wrong number of enemy-held starting capitals");
    auto ruined=s;
    ruined.territories.at(city).flags[mark::city_destroyed]=1;
    check(score(ruined).require("totals").require(side).asInt()==tally.require("totals").require(side).asInt()-1,
          "Destroyed capital retained its city point");
    Engine game(s,rules,120);
    play(game,"end_phase");
    if(sudden) {
        check(game.state().decisionPlayer()==side,"Wrong sudden-death player");
        play(game,"world_try_game_end",winner);
    }
    check(game.state().chance && game.state().chance->purpose=="world_game_end","No end roll");
    auto missed=game.clone();
    missed.setDiceTapeForTesting({2+lost});
    missed.resolveChance();
    check(!missed.state().terminal && !missed.state().world.contains("winner"),
          "A roll above the threshold ended the game");
    game.setDiceTapeForTesting({1+lost});
    game.resolveChance();
    const auto& ended=game.state();
    check(ended.terminal && text(ended,"winner")==side && ended.world.at("end_roll").require("modified").asInt()==1,
          "Modified game-end roll failed for "+side);
    auto resume=Engine::restore(s.definition,rules,game.serialize(false));
    check(score(resume.state()).require("winner").asString()==side && resume.legalActions().empty() &&
          resume.legalInterrupts().empty(),"Finished game did not reopen as read-only");
}

void eastAfrica(State s,bool immediate,bool split) {
    const auto n=nationNumber(s,"italy");
    const Id eritrea="land_eritrea",ethiopia="land_abyssinia";
    for (const Id z:{eritrea,ethiopia,Id("land_italian_somaliland")})
        s.territories.at(zoneNumber(s,z)).possessor=n;
    moveClock(s,4,0,Phase::NonCombatMovement);
    const auto rules=worldRules();
    rules->settle(s);
    if (!immediate) {
        check(s.decisions.empty(),"Deferred award interrupted Germany");
        moveClock(s,4,6,Phase::PlaceUnits);
        rules->settle(s);
        check(s.decisions.empty(),"Placement house rule forced an immediate decision");
    } else {
        check(!s.decisions.empty() && s.decisions.back().nation=="italy","Award went to the national turn owner");
        check(s.decisions.back().kind=="world_objective_award","Expected territorial bonus");
    }
    Engine e(s,rules,98);
    play(e,"world_place_award","italy",{{"type","militia"},{"zone",eritrea},{"count",num(split?1:2)}});
    auto restored=Engine::restore(s.definition,rules,e.serialize(false));
    check(restored.state().planningKey()==e.state().planningKey(),"Interrupted award changed on restore");
    if (split) play(restored,"world_place_award","italy",{{"type","militia"},{"zone",ethiopia}});
    play(restored,"world_place_award","italy",{{"type","airbase"}});
    play(restored,"world_place_award","italy",{{"type","minor_factory"}});
    const auto& after=restored.state();
    check(after.decisions.empty() && !offered(restored,"world_place_award"),"One-time bonuses repeated");
    check(after.currentNationName()==(immediate?"germany":"italy"),"Award changed the turn owner");
    std::map<Id,int> militia;
    for (const auto& [id,u]:after.units) if (id.starts_with("award_")) {
        check(u.owner==n && unitTypeName(after,u.type)=="militia" && u.movementRemaining==0,"Unexpected reward");
        ++militia[zoneName(after,u.zone)];
    }
    check(militia[eritrea]==(split?1:2) && militia[ethiopia]==(split?1:0),"East Africa militia distribution");
    auto next=after;
    moveClock(next,6,6,Phase::PlaceUnits);
    rules->settle(next);
    check(!offered(Engine(next,rules,98),"world_place_award"),"Prior year's award reappeared");
}

void blockedAdvances(State s,bool wait,bool winter) {
    const auto rules=worldRules();
    const Id who=winter?"ussr":"great_britain",key=winter?"winter_tech":"calls_tech";
    const int slot=winter?2:4;
    const Id first=winter?"heavy_armor":"long_range_aircraft";
    const Id second=winter?"advanced_artillery":"anti_submarine_warfare";
    const Id third=winter?"advanced_mechanized_infantry":"heavy_strategic_bombers";
    const auto owner=nationNumber(s,who);
    const auto one=technologyNumber(s,first),two=technologyNumber(s,second),three=technologyNumber(s,third);
    s.nations.at(owner).technologyStages[two]=s.nations.at(owner).technologyStages[three]=2;
    s.world["income:"+who]=num(winter?46:25);
    conflict(s,who,"germany");
    if (winter) s.territories.at(zoneNumber(s,"land_fin_helsinki")).possessor=owner;
    moveClock(s,5,slot);
    check(date(s)==193901,"Expected January 1939");
    rules->beginTurn(s);
    rules->settle(s);
    Engine game(s,rules,8);
    while (game.state().chance) game.resolveChance();
    check(!game.state().decisions.empty() && game.state().decisions.back().nation==who,
          "Wrong seat for a technology award");
    if (!winter) {
        auto decline=game.clone();
        play(decline,"world_decline_technology",who);
        check(!get(decline.state(),key) && !get(decline.state(),"waiting:"+key),"Voluntary decline was deferred");
    }
    for(const auto& a:game.legalActions())if(a.kind=="world_advance_technology")
        check(a.parameters.require("technology").asString()==first,"Offered Stage III in January 1939");
    play(game,"world_advance_technology",who,{{"technology",first}});
    const auto& after=game.state();
    check(after.decisions.empty() && after.nations.at(owner).technologyStages.at(one)==1 &&
          get(after,key)==int(wait),"The date blocked the first eligible advance or granted Stage III early");
    auto restored=Engine::restore(s.definition,rules,game.serialize(false));
    auto july=restored.state();
    moveClock(july,6,0);
    rules->settle(july);
    check(july.decisions.empty(),"A delayed advance interrupted another player");
    moveClock(july,6,slot);
    rules->beginTurn(july);
    rules->settle(july);
    Engine next(july,rules,9);
    while(next.state().chance)next.resolveChance();
    check(offered(next,"world_advance_technology")==wait,"July advance did not match the saved choice");
    if (!wait)return;
    for(const auto& a:next.legalActions()) if(a.kind=="world_advance_technology")
        check(a.parameters.require("technology").asString()!=first,"Award repeated the same technology");
    play(next,"world_advance_technology",who,{{"technology",second}});
    const auto& end=next.state();
    check(get(end,key)==0 && end.nations.at(owner).technologyStages.at(two)==3 &&
          !offered(next,"world_advance_technology"),"Delayed advance repeated or lost");
    if (!winter) check(end.nations.at(nationNumber(s,"fec")).technologyStages.at(two)==3,
                       "Call to Arms failed to share the delayed advance");
}

void bufferZone(State s) {
    const auto soviet=nationNumber(s,"ussr");
    conflict(s,"ussr","germany");
    moveClock(s,8,2,Phase::NonCombatMovement);
    for (const Id z:{"land_pol_warsaw","land_rom_central_romania"})
        s.territories.at(zoneNumber(s,z)).possessor=soviet;
    auto rules=worldRules();
    rules->settle(s);
    Engine e(s,rules,18);
    play(e,"world_place_award","ussr",{{"zone","land_rom_central_romania"},{"count",num(2)}});
    play(e,"world_place_award","ussr",{{"zone","land_pol_warsaw"},{"type","fortification"}});
    check(e.state().decisions.empty() && e.state().clock.phase==Phase::NonCombatMovement,"Award consumed a phase");
    auto lost=e.state();
    lost.territories.at(zoneNumber(lost,"land_pol_warsaw")).possessor=nationNumber(s,"germany");
    rules->settle(lost);
    check(get(lost,"permanent:europe")==1,"Buffer zone lost its permanent point");
}
} // namespace

int main() {
    try {
        using namespace world_test;
        auto standard=loadWorld(directory);
        cards(standard);
        for(const Id side:{"axis","allies","comintern"})
            for(bool sudden:{false,true})finishWithLeader(standard,side,sudden);
        eastAfrica(standard,true,true);
        eastAfrica(loadWorld(directory,{{"award_timing","placement"},{"east_africa_militia","together"}}),false,false);
        bufferZone(standard);
        auto hold=loadWorld(directory,{{"blocked_advance","wait"}});
        for (bool winter:{false,true}) {
            blockedAdvances(standard,false,winter);
            blockedAdvances(hold,true,winter);
        }
        std::cout<<"World objectives passed\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
