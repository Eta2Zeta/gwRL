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
        std::cout<<"World relations tests passed\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
