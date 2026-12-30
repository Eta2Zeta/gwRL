#pragma once

#include "game/world.hpp"
#include "game/naval.hpp"
#include <stdexcept>

namespace world_test {
using namespace game::campaign;
using namespace game::campaign::world;
inline const auto directory = std::filesystem::path(GWRL_SOURCE_DIR) / "game_content/scenarios/world_1936";

inline void check(bool valid, const std::string& explanation) {
    if (!valid) throw std::runtime_error(explanation);
}
inline Action matching(const std::vector<Action>& menu, const Id& kind, const Id& who="", const O& params={}) {
    for (const auto& a:menu) {
        if (a.kind!=kind || (!who.empty() && a.nation!=who)) continue;
        bool ok=true;
        for(const auto& [k,v]:params)
            if (!a.parameters.find(k) || canonicalJson(a.parameters.require(k))!=canonicalJson(v)) ok=false;
        if (ok) return a;
    }
    throw std::runtime_error("No "+who+" "+kind+" "+canonicalJson(V(params)));
}

inline void play(Engine& e,const Id& kind,const Id& who="",const O& params={}) {
    try {
        e.step(matching(*e.legalActionMenu(),kind,who,params));
    } catch(const std::exception& error) {
        const auto& s=e.state();
        throw std::runtime_error(s.currentNationName()+" "+toString(s.clock.phase)+" "+
            (s.chance ? s.chance->purpose : !s.decisions.empty() ? s.decisions.back().kind : "")+" "+error.what());
    }
}
inline void interrupt(Engine& e,const Id& kind,const Id& who,const O& params={}) {
    e.interrupt(matching(*e.legalInterruptMenu(),kind,who,params));
}
inline void moveClock(State& s,int r,int turn,Phase phase=Phase::Production) {
    s.clock.roundIndex=s.clock.completedRounds=r;
    s.clock.nationIndex=turn;
    s.clock.phase=phase;
    s.clock.playerTurnSerial=r*9+turn;
    for (int i=0;i<9;++i) s.completedTurns[s.definition->turnNations.at(i)]=r+(i<turn);
    s.captureTurnStart();
}

inline Id addUnit(State& s,const Id& who,const Id& type,const Id& where,const Id& prefix) {
    putPieces(s,nationNumber(s,who),zoneNumber(s,where),V(O{{type,num(1)}}),prefix);
    for(auto& [id,u]:s.units) if (id.starts_with(prefix+"_")) {
        u.turnFlags.clear();
        u.movementRemaining=u.movementAllowance;
        return id;
    }
    throw std::runtime_error("Missing test piece "+prefix);
}

inline void conflict(State& s,const Id& a,const Id& b) {
    const auto n=nationNumber(s,a),m=nationNumber(s,b);
    s.nations.at(n).atWarWith.insert(m);
    s.nations.at(m).atWarWith.insert(n);
}
inline bool offered(const Engine& e,const Id& kind,const Id& id="") {
    for (const auto& a:*e.legalActionMenu()) if (a.kind==kind &&
        (id.empty() || (a.parameters.find("unit") && a.parameters.require("unit").asString()==id))) return true;
    return false;
}

inline void sail(Engine& e,const Id& ship,const A& path) {
    play(e,"naval_start_move","",{{"unit",ship}});
    for (const auto& a:e.legalActions()) if (a.kind=="naval_route" &&
        canonicalJson(a.parameters.require("request").require("path"))==canonicalJson(V(path))) {
        e.step(a);
        return;
    }
    throw std::runtime_error("No sailing from "+ship+" via "+canonicalJson(V(path)));
}

} // namespace world_test
