#pragma once
#include "game/world.hpp"
#include "game/catalog.hpp"
#include "game/economy.hpp"
#include "game/movement.hpp"
#include "game/politics.hpp"

#include <algorithm>
#include <stdexcept>

namespace game::campaign::world {
inline auto nation(const State& s, const Id& who) { return nationNumber(s,who); }
inline auto zone(const State& s, const Id& z) { return zoneNumber(s,z); }
inline auto owner(const State& s, const Id& z) { return s.territories.at(zone(s,z)).possessor; }
inline bool owns(const State& s, const Id& who, const Id& z) { return owner(s,z)==nation(s,who); }
inline bool in(const Id& id, std::initializer_list<std::string_view> names) {
    return std::find(names.begin(),names.end(),id)!=names.end();
}
inline bool active(const State& s, NationId n) {
    return s.nations.contains(n) && !s.politics.surrendered.contains(n) &&
           !s.nations.at(n).gameFlags.value(mark::incorporated) &&
           (s.nations.at(n).powerStatus!="minor" || !s.world.contains("eliminated:"+nationName(s,n)));
}
inline bool active(const State& s,const Id& id) { return active(s,nation(s,id)); }
inline bool war(const State& s,const Id& a,const Id& b) {
    return s.nations.contains(nation(s,a)) && s.nations.at(nation(s,a)).atWarWith.contains(nation(s,b));
}
inline bool major(const State& s,NationId n) { return s.nations.at(n).powerStatus=="major"; }
inline bool atWar(const State& s,const Id& who) { return atWarWithMajor(s,nation(s,who)); }
inline bool side(const State& s,std::optional<NationId> n,const Id& alliance) {
    return n && s.nations.at(*n).alliance==alliance;
}
inline bool sideHolds(const State& s,const Id& alliance,const Id& z) {
    return side(s,owner(s,z),alliance);
}
inline void increment(State& s,const Id& key,int amount=1) { s.world[key]=num(get(s,key)+amount); }
inline bool once(State& s,const Id& key) {
    return s.world.emplace(key,num(1)).second;
}
inline int round(const State& s) { return s.clock.roundIndex+1; }
inline Id serial(const State& s) { return std::to_string(s.clock.playerTurnSerial); }
inline bool done(const State& s,const Id& key) { return get(s,"turn:"+key)==round(s); }
inline void used(State& s,const Id& key) { s.world["turn:"+key]=num(round(s)); }
inline Id unique(State& s,const Id& prefix) {
    increment(s,"sequence");
    return prefix+"_"+std::to_string(get(s,"sequence"));
}
inline Action choice(const State& s,const Id& who,const Id& kind,O parameters={}) {
    return politicalAction(s,nation(s,who),"world_"+kind,V(std::move(parameters)));
}
inline void offer(State& s,const Id& who,const Id& kind,std::vector<Action> options,O context={}) {
    queuePoliticalDecision(s,nation(s,who),"world_"+kind,std::move(options),V(std::move(context)));
}
inline void roll(State& s,const Id& who,const Id& purpose,int dice=1,int sides=12,O parameters={}) {
    requestPoliticalRoll(s,nation(s,who),"world_"+purpose,sides,V(std::move(parameters)),dice);
}
inline V release(State& s,const Action& a) {
    if (!a.decision || s.decisions.empty() || *a.decision!=s.decisions.back().id)
        throw std::runtime_error("No matching world decision");
    const Id key=s.decisions.back().continuation;
    auto v=s.politics.pending.at(key);
    s.politics.pending.erase(key);
    s.decisions.pop_back();
    return v;
}
inline const Id& field(const Action& a,const Id& k) { return a.parameters.require(k).asString(); }
inline bool spanish(const Id& id) { return id=="spanish_republicans" || id=="spanish_nationalists"; }
inline bool spanishWar(const State& s) { return !s.world.contains("spain"); }
inline bool treaty(const State& s,const Id& name) { return get(s,"pact:"+name)==1; }
inline bool naturalMinor(const State& s,NationId n) {
    const auto& row=setup(s).require("participants").require(nationName(s,n));
    return !row.find("alliance") && !row.find("power");
}
inline bool isNeutral(const State& s,NationId n) {
    const auto& m=s.nations.at(n);
    return active(s,n) && m.powerStatus=="minor" && !m.alliance && !m.controllerNation && m.atWarWith.empty();
}
inline bool home(const State& s,NationId n,ZoneId z) {
    return nationFaction(s,n).homeZones.contains(z) ||
           (s.politics.capitals.contains(n) && s.politics.capitals.at(n)==z && !nationFaction(s,n).homeZones.empty());
}
inline bool visibleCoast(const State& s,ZoneId sea,NationId n) {
    for(auto z:mapNeighbors(s,sea))
        if(s.territories.contains(z) && s.territories.at(z).possessor==n) return true;
    return false;
}

void raise(State&,const Id&,int);
void raiseFull(State&,const Id&);
void schedule(State&,const Id&,int,int=12);
bool nextIncrease(State&);
void rearm(State&);
void declarationBonuses(State&,const Id&,const Id&);
void economicEvent(State&,const Action&,bool starting,bool finishing);
void afterEconomy(State&,const Action&);
void refreshPayments(State&);
std::vector<Id> accounts(const State&);
void align(State&,const Id&,const Id&);
void mobilize(State&);
void afterCombat(State&);
void relationActions(const State&,std::vector<Action>&,bool interrupts);
bool relationAction(State&,const Action&);
bool relationRoll(State&,const Id&,const V&,const std::vector<int>&);
void reconcileAlignments(State&);
int diplomacyIncome(const State&,NationId);
bool recallExcessDiplomats(State&);
void prepareFrenchMoves(State&,const A&,const A&);
bool nextFrenchMove(State&);
bool frenchMove(State&,const Action&);
bool successionAction(State&,const Action&);
bool successionRoll(State&,const Id&,const V&,const std::vector<int>&);
void settleEvents(State&);
void endEvents(State&);
void collect(State&);
void endCalendar(State&);
void scoreAtTurnStart(State&);
void updateGoals(State&);
void checkVictory(State&);
void reviewWall(State&);
bool victoryAction(State&,const Action&);
bool victoryRoll(State&,const Id&,int);
void awardActions(const State&,std::vector<Action>&);
bool awardChoice(State&,const Action&);
void grantAwards(State&);
bool technology(const State&,NationId,const Id&);
bool onPatrol(const State&,const UnitState&,bool carrier=false);
bool submerged(const UnitState&);
bool boundToBattle(const State&,const Id&);
bool mayEscort(const State&,const UnitState&);
void commerceActions(const State&,std::vector<Action>&);
bool commerceAction(State&,const Action&);
bool commerceRoll(State&,const Id&,const V&,const std::vector<int>&);
bool rangingRaids(const State&);
void clearRaids(State&);
void updateRaiders(State&);
void passageActions(const State&,std::vector<Action>&,bool interrupts);
bool passageAction(State&,const Action&);
bool passageRoll(State&,const Id&,const V&,const std::vector<int>&);
void closePassages(State&,ZoneId);
bool guardsCrossing(const State&,const FacilityState&,const V&);
bool beforeShipment(State&,const Action&);
bool shipmentAction(State&,const Action&);
bool shipmentRoll(State&,const Id&,const V&,const std::vector<int>&);
void resetSupply(State&);
bool supplyIncome(State&);
bool supplySurvived(const State&,const Id& key);
SupplyRoute diplomacyRoute(const State&,NationId,NationId);
bool airAidAction(State&,const Action&);
void operationMenu(const State&,std::vector<Action>&);
bool operationAction(State&,const Action&);
void operationPlayed(State&,const Action&);
void operationsBegin(State&);
void operationsEnd(State&);
void afterSequence(State&);
void alliedActions(const State&,std::vector<Action>&);
bool alliedAction(State&,const Action&);
void finishAlliedOrder(State&,const Action&);
void closeAlliedTurn(State&);
void japaneseActions(const State&,std::vector<Action>&);
bool japaneseAction(State&,const Action&);
void expeditionActions(const State&,std::vector<Action>&);
bool expeditionAction(State&,const Action&,bool lost=false);
void reviewExpeditions(State&);
bool mandatoryExpedition(const State&);
bool expeditionRoute(const State&,const Action&,SupplyRoute&,Id& recipient);
} // namespace game::campaign::world
