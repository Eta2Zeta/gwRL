#include "internal.hpp"
#include "game/air.hpp"
#include "game/naval.hpp"
#include "game/world_battle.hpp"

namespace game::campaign::world {
namespace {
bool americanOrBritish(const State& s,NationId n) {
    return commonwealth(s,n) || isNation(s,n,"usa");
}

bool invited(const State& s) {
    return s.isWorld() && slot(s)=="usa" && get(s,"overlord_round")==round(s);
}

bool resting(const State& s,const UnitState& u) {
    return commonwealth(s,u.owner) && u.route.empty() && u.zone==u.turnOrigin &&
        !u.turnFlags.value(mark::placed_this_turn) && !u.turnFlags.value(mark::repairing) &&
        !u.turnFlags.value(mark::naval_unloaded) &&
        !u.turnFlags.value(mark::air_transport_unloaded) && !u.turnFlags.value(mark::air_in_flight) &&
        !u.gameFlags.value(mark::on_map) && !u.gameFlags.value(mark::skeleton_crew) &&
        !escorting(u) && !u.gameFlags.value(mark::raider) && !u.commitments.contains(mark::combat_move) &&
        !u.commitments.contains(mark::combat) && !u.commitments.contains(mark::repair) &&
        !u.commitments.contains(mark::air_combat) && !s.world.contains("overlord_spent:"+u.id) &&
        !boundToBattle(s,u.id);
}

bool nearBeach(const State& s,const UnitState& u,ZoneId target) {
    const auto& distance=s.definition->indexedGeography->hopDistances;
    const auto& c=knownUnitClasses(s);
    const int hops=distance.at(u.zone.index()).at(target.index());
    if (hops<0) return false;
    if (unitClass(s,u,c.naval))
        return (unitClass(s,u,c.naval_transport) || catalogStats(s,u.type,u.damage,u.owner,u.zone).bombardment) &&
               hops<=u.movementRemaining.value_or(0)+2;
    if (unitClass(s,u,c.aircraft)) return hops<=u.movementRemaining.value_or(0);
    return unitClass(s,u,c.land) && u.type!=knownUnitTypes(s).militia && hops<=7;
}

void contributions(State& s,const Id& target,A roster) {
    std::vector<Action> choices;
    const auto dest=zone(s,target);
    std::set<Id> selected;
    for (const auto& id:roster) selected.insert(id.asString());
    for (const auto& [id,u]:s.units) {
        if (!resting(s,u) || !nearBeach(s,u,dest) || !war(s,nationName(s,u.owner),"germany")) continue;
        if (unitClass(s,u,knownUnitClasses(s).naval) && !u.gameFlags.argumentAfter(mark::in_port) &&
            !zoneName(s,u.zone).starts_with("sea_a")) continue;
        const bool included=selected.contains(id);
        choices.push_back(choice(s,"great_britain",included?"keep_reserve":"join_overlord",
            {{"unit",id},{"zone",target},{"committed",num(static_cast<int>(roster.size()))}}));
    }
    if (!roster.empty()) choices.push_back(choice(s,"great_britain","approve_overlord",
        {{"zone",target},{"count",num(static_cast<int>(roster.size()))}}));
    choices.push_back(choice(s,"great_britain","decline_overlord",{{"zone",target}}));
    offer(s,"great_britain","overlord_contribution",std::move(choices),{{"zone",target},{"units",roster}});
}

bool beach(const State& s,ZoneId target) {
    if (!s.territories.contains(target) || !isNation(s,s.territories.at(target).possessor,"germany")) return false;
    for (const auto water:mapNeighbors(s,target))
        if (zoneName(s,water).starts_with("sea_a") && mayLand(s,water,target)) return true;
    return false;
}

bool landingPlanned(const State& s,ZoneId z) {
    return std::any_of(s.battles.begin(),s.battles.end(),[&](const auto& e){
        const auto& b=e.second;
        return b.zone==z && b.stage=="amphibious_declared" && isNation(s,b.attacker,"usa");
    });
}
bool donated(const State& s,const V& v) {
    return v.isString() && s.units.contains(v.asString()) && commonwealth(s,s.units.at(v.asString()).owner);
}

bool orderUsesContribution(const State& s,const Action& a) {
    for (const auto& key:{"unit","cargo","transport"})
        if (const auto* v=a.parameters.find(key);v && donated(s,*v)) return true;
    return false;
}
} // namespace

bool overlord(const State& s,ZoneId z) {
    return invited(s) && text(s,"overlord_target")==zoneName(s,z);
}
bool alliedParticipant(const State& s,const UnitState& u) {
    if (!invited(s) || !commonwealth(s,u.owner) || !s.world.contains("overlord_unit:"+u.id)) return false;
    for (const auto& id:u.cargo)
        if (!isNation(s,s.units.at(id).owner,"usa") && !s.world.contains("overlord_unit:"+id)) return false;
    return true;
}

bool jointSea(const State& s,ZoneId z) {
    if (!invited(s) || !zoneName(s,z).starts_with("sea_a")) return false;
    const auto dest=zone(s,text(s,"overlord_target"));
    return mapEdge(s,z,dest) && mayLand(s,z,dest);
}
bool jointFront(const State& s,NationId n,NationId other,ZoneId z) {
    if (!s.isWorld()) return false;
    if (sharesTurn(s,n,other)) return true;
    return overlord(s,z) && americanOrBritish(s,n) && americanOrBritish(s,other);
}

bool alliedLoad(const State& s,const UnitState& t,const UnitState& cargo) {
    if (!s.isWorld()) return false;
    if (slot(s)=="great_britain") return sharesTurn(s,t.owner,cargo.owner);
    if (!invited(s) || cargo.type==knownUnitTypes(s).militia) return false;
    const auto available=[&](const UnitState& u) {return isNation(s,u.owner,"usa") || alliedParticipant(s,u);};
    return available(t) && available(cargo);
}

NationId attackLeader(const State& s,NationId n,ZoneId target) {
    return overlord(s,target) && americanOrBritish(s,n) ? nation(s,"usa"):n;
}

// A lone constituent retains the gain. A second constituent in the same
// attack makes Great Britain the possessor even if that contingent is lost.
void recordCoalition(State& s,BattleState& b,const std::vector<Id>& members) {
    if (overlord(s,b.zone) && americanOrBritish(s,b.attacker)) {
        b.attacker=nation(s,"usa");
        return;
    }
    if (slot(s)!="great_britain" || !commonwealth(s,b.attacker)) return;
    const auto key="operation:"+zoneName(s,b.zone);
    if (!s.world.contains(key)) s.world[key]=nationName(s,b.attacker);
    for (const auto& id:members) if (s.units.contains(id)) {
        const auto& u=s.units.at(id);
        if (commonwealth(s,u.owner) && text(s,key)!=nationName(s,u.owner))
            s.world[key]="joint";
    }
    if (text(s,key)=="joint") b.attacker=nation(s,"great_britain");
}

bool jointConquest(const State& s,NationId n,ZoneId z) {
    return (overlord(s,z) && americanOrBritish(s,n)) ||
        (slot(s)=="great_britain" && commonwealth(s,n) && text(s,"operation:"+zoneName(s,z))=="joint");
}

// RCL-024. A controlled minor and its controller never fight two attacks
// in the same sea. A port strike targets the ships in the port instead.
const BattleState* partnerSeaAttack(const State& s,NationId mover,ZoneId water) {
    if (!s.isWorld()) return nullptr;
    for (const auto& [id,b]:s.battles) {
        if (b.zone!=water || b.stage!="naval_declared" || b.data.find(battle::standDown) ||
            b.data.find("port_evacuation") || !b.data.find("context") ||
            !in(b.data.require("context").asString(),{"standard","screening"})) continue;
        if (!sharesTurn(s,mover,b.attacker) &&
            (controlledBy(s,mover,b.attacker) || controlledBy(s,b.attacker,mover))) return &b;
    }
    return nullptr;
}

void alliedActions(const State& s,std::vector<Action>& out) {
    if (slot(s)!="usa" || s.clock.phase!=Phase::CombatMovement) return;
    if (invited(s)) {
        const auto target=zone(s,text(s,"overlord_target"));
        const bool landed=landingPlanned(s,target);
        std::erase_if(out,[&](const Action& a) {
            if (!orderUsesContribution(s,a)) return false;
            for (const auto& key:{"unit","transport","cargo"})
                if (const auto* v=a.parameters.find(key);v && donated(s,*v) &&
                    !alliedParticipant(s,s.units.at(v->asString()))) return true;
            if (a.kind=="naval_start_move" || a.kind=="naval_load" || a.kind=="air_load") return false;
            if (a.kind=="naval_declare_assault")
                return field(a,"zone")!=text(s,"overlord_target") ||
                       !jointSea(s,s.units.at(field(a,"transport")).zone);
            if (landed && in(a.kind,{"air_assault","air_support","air_ground_attack"}))
                return a.parameters.require("path").asArray().back().asString()!=text(s,"overlord_target");
            return true;
        });
        // The Commonwealth player delegates only the pieces they selected.
        // Orders outside a reaction are issued by the American seat.
        for (auto& a:out) if (commonwealth(a.nation)) a.nation="usa";
        return;
    }
    if (s.world.contains("overlord_round") || date(s)<194301 || !active(s,"usa") ||
        !active(s,"great_britain") || !war(s,"usa","germany") || !war(s,"great_britain","germany") ||
        s.flags.value(mark::immediate_naval_battles) || s.flags.value(mark::immediate_land_battles)) return;
    for (const auto& [z,t]:s.territories) {
        if (!beach(s,z) || done(s,"overlord_proposal:"+zoneName(s,z))) continue;
        bool potential=landingPlanned(s,z);
        for (const auto& [id,u]:s.units)
            if (unitClass(s,u,knownUnitClasses(s).naval_transport) && nearBeach(s,u,z) &&
                (isNation(s,u.owner,"usa") || resting(s,u))) potential=true;
        if (potential) out.push_back(choice(s,"usa","propose_overlord",{{"zone",zoneName(s,z)}}));
    }
}

bool alliedAction(State& s,const Action& a) {
    if (a.kind=="world_propose_overlord") {
        const auto& z=field(a,"zone");
        used(s,"overlord_proposal:"+z);
        contributions(s,z,{});
    } else if (a.kind=="world_join_overlord" || a.kind=="world_keep_reserve") {
        const auto data=release(s,a);
        auto members=data.require("units").asArray();
        const auto& unit=field(a,"unit");
        if (a.kind=="world_join_overlord") members.emplace_back(unit);
        else std::erase_if(members,[&](const V& v){return v.asString()==unit;});
        contributions(s,field(a,"zone"),std::move(members));
    } else if (a.kind=="world_approve_overlord" || a.kind=="world_decline_overlord") {
        const auto data=release(s,a);
        if (a.kind=="world_decline_overlord") return true;
        const auto& target=field(a,"zone");
        s.world["overlord_target"]=target;
        s.world["overlord_round"]=num(round(s));
        for (const auto& id:data.require("units").asArray())
            s.world["overlord_unit:"+id.asString()]=num(1);
        for (auto& [id,b]:s.battles)
            if (zoneName(s,b.zone)==target && b.flags.value(mark::amphibious_preparation))
                b.attacker=nation(s,"usa");
    } else return false;
    return true;
}

void finishAlliedOrder(State& s,const Action& a) {
    if (slot(s)=="great_britain" && a.kind!="naval_start_move" && a.kind!="naval_force_add" &&
        a.kind!="naval_force_remove" && a.kind!="naval_cancel_move") {
        for (const auto key:{"cargo","unit","transport"})
            if (const auto* v=a.parameters.find(key);v && donated(s,*v))
                s.world["overlord_spent:"+v->asString()]=num(1);
    }
    if (slot(s)=="great_britain" && a.kind=="naval_route")
        for (const auto& id:a.parameters.require("request").require("units").asArray())
            if (s.units.contains(id.asString()))
                for (const auto& cargo:s.units.at(id.asString()).cargo)
                    s.world["overlord_spent:"+cargo]=num(1);
}

void closeAlliedTurn(State& s) {
    std::erase_if(s.world,[&](const auto& e) {
        return e.first.starts_with("operation:") || (slot(s)=="usa" &&
            (e.first.starts_with("overlord_unit:") || e.first.starts_with("overlord_spent:")));
    });
}
} // namespace game::campaign::world
