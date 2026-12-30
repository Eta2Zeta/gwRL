#include "world_helpers.hpp"

#include <iostream>
#include <map>

namespace {
using namespace world_test;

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
        eastAfrica(standard,true,true);
        eastAfrica(loadWorld(directory,{{"award_timing","placement"},{"east_africa_militia","together"}}),false,false);
        bufferZone(standard);
        std::cout<<"World objectives passed\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
