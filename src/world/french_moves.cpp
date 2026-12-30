#include "internal.hpp"
#include "game/air.hpp"
#include "game/naval.hpp"

#include <deque>

namespace game::campaign::world {
namespace {
// RB 4.11.2, pp32–34. Resolve the ship rolls before offering placement.
// Keep the remaining moves in the position across each player's decision.
bool naval(const State& s,const UnitState& u) {
    return unitClass(s,u,knownUnitClasses(s).naval);
}

bool canDock(const State& s,const UnitState& ship,const FacilityState& f) {
    if (f.damage || f.flags.value(mark::under_construction)) return false;
    const auto& type=knownFacilityTypes(s);
    if (unitClass(s,ship,knownUnitClasses(s).submarine)) return f.type==type.submarine_base;
    if (unitClass(s,ship,knownUnitClasses(s).carrier) && !ship.cargo.empty()) return false;
    return f.type==type.major_port || f.type==type.major_shipyard || f.type==type.major_dockyard;
}

void relocateShip(State& s,UnitState& u,ZoneId z,const Id& berth={}) {
    if (const auto old=u.gameFlags.argumentAfter(mark::in_port))
        u.gameFlags.erase(MarkKey(mark::in_port,*old));
    if (!berth.empty()) u.gameFlags[MarkKey(mark::in_port,berth)]=1;
    u.zone=u.turnOrigin=z;
    u.route.clear();
    u.movementRemaining=0;
    s.world["sailed:"+u.id]=num(static_cast<int>(s.clock.playerTurnSerial+1));
    for (const auto& id:u.cargo) {
        auto& cargo=s.units.at(id);
        cargo.zone=cargo.turnOrigin=z;
        cargo.movementRemaining=0;
    }
}

void displacedShip(State& s,UnitState& ship,A& orders) {
    const auto port=ship.gameFlags.argumentAfter(mark::in_port);
    if (!port || !s.facilities.contains(*port)) return;
    const auto seas=navalFacilitySeaZones(s,*port);
    if (seas.size()==1) relocateShip(s,ship,seas.front());
    else if (!seas.empty()) orders.emplace_back(O{{"task","leave_port"},{"unit",ship.id}});
}

std::vector<Action> navalOptions(const State& s,const UnitState& u,const Id& task) {
    const auto& who=nationName(s,u.owner);
    std::vector<Action> options;
    if (task=="leave_port") {
        const auto port=u.gameFlags.argumentAfter(mark::in_port);
        if (port) for (auto sea:navalFacilitySeaZones(s,*port))
            options.push_back(choice(s,who,"french_sail",{{"unit",u.id},{"zone",zoneName(s,sea)}}));
        return options;
    }
    options.push_back(choice(s,who,"french_stay",{{"unit",u.id},{"zone",zoneName(s,u.zone)}}));
    if (task=="home_fleet") {
        NumberSet<ZoneId> waters;
        for (auto z:nationFaction(s,u.owner).homeZones)
            for (auto water:mapNeighbors(s,z)) if (!s.territories.contains(water) && water!=u.zone)
                waters.insert(water);
        for (auto water:waters)
            options.push_back(choice(s,who,"french_sail",{{"unit",u.id},{"zone",zoneName(s,water)}}));
    }
    for (const auto& [id,f]:s.facilities) {
        if (!home(s,u.owner,f.zone) || s.territories.at(f.zone).possessor!=u.owner ||
            !canDock(s,u,f) || (task=="vichy_fleet" && (zoneName(s,f.zone)!="land_fra_southern_france" ||
            !unitClass(s,u,knownUnitClasses(s).surface_ship)))) continue;
        if (u.gameFlags.value(MarkKey(mark::in_port,id))) continue;
        options.push_back(choice(s,who,"french_berth",{{"unit",u.id},{"facility",id},{"zone",zoneName(s,f.zone)}}));
    }
    return options;
}

std::vector<Action> axisExit(const State& s,const UnitState& u) {
    std::vector<Action> options;
    const auto& distance=s.definition->indexedGeography->hopDistances.at(u.zone.index());
    int shortest=10000;
    for (const auto& [z,t]:s.territories) {
        if (!side(s,t.possessor,"axis") || isNation(s,t.possessor,"vichy") || z==u.zone) continue;
        const int d=distance.at(z.index());
        if (d>shortest || d<=0) continue;
        if (d<shortest) {shortest=d;options.clear();}
        options.push_back(choice(s,nationName(s,u.owner),"french_withdraw",{{"unit",u.id},{"zone",zoneName(s,z)}}));
    }
    return options;
}

bool formerFrench(const State& s,ZoneId z) {
    return home(s,nation(s,"france"),z) || zoneName(s,z)=="land_fra_corsica";
}

std::vector<Action> alliedExit(const State& s,const UnitState& u) {
    const auto& who=nationName(s,u.owner);
    std::vector<Action> options;
    const bool air=isAircraft(s,u);
    const int range=catalogStats(s,u.type,u.damage,u.owner,u.zone).movement.value_or(0);
    std::deque<std::pair<ZoneId,int>> q{{u.zone,0}};
    NumberSet<ZoneId> reached{u.zone};
    std::set<Id> ships;
    const bool fromHome=formerFrench(s,u.zone);
    while (!q.empty()) {
        const auto [z,d]=q.front();
        q.pop_front();
        const bool land=s.territories.contains(z);
        if (z!=u.zone && land && (!fromHome || !formerFrench(s,z)) && friendlyLand(s,u.owner,z))
            options.push_back(choice(s,who,"french_withdraw",{{"unit",u.id},{"zone",zoneName(s,z)}}));
        for (const auto& [id,t]:s.units) {
            if (!naval(s,t) || !politicallyFriendly(s,u.owner,t.owner) || t.gameFlags.argumentAfter(mark::in_port) ||
                ships.contains(id)) continue;
            if (air) {
                if (t.zone!=z || !airLandingAvailable(s,u.id,id)) continue;
            } else {
                if (!land || !unitClass(s,t,knownUnitClasses(s).naval_transport) || !mapEdge(s,z,t.zone) ||
                    (u.type==knownUnitTypes(s).militia && !home(s,u.owner,z))) continue;
                auto load=t.cargo;
                load.push_back(u.id);
                if (!navalCargoFits(s,id,load)) continue;
            }
            ships.insert(id);
            options.push_back(choice(s,who,"french_board",{{"unit",u.id},{"transport",id}}));
        }
        if (d>=range) continue;
        for (auto next:mapNeighbors(s,z)) {
            if (reached.contains(next)) continue;
            const bool ashore=s.territories.contains(next);
            const bool transit=ashore && fromHome && formerFrench(s,next);
            if (air) {
                if (!transit && !aircraftFlightAccess(s,u.owner,next,false)) continue;
                if (!mayFlyOver(s,u.owner,z,next)) continue;
            } else {
                if (!ashore || !passableLandBorder(s,z,next) || (!transit && !friendlyLand(s,u.owner,next))) continue;
                const auto* edge=mapEdge(s,z,next);
                if (edge && edge->find("narrow_crossing") && edge->require("narrow_crossing").asBool() &&
                    (d || !unitClass(s,u,knownUnitClasses(s).infantry_class))) continue;
            }
            reached.insert(next);
            q.emplace_back(next,d+1);
        }
    }
    return options;
}

void moveFrenchPiece(State& s,const Action& a) {
    auto& u=s.units.at(field(a,"unit"));
    if (a.kind=="world_french_stay") return;
    if (a.kind=="world_french_sail" || a.kind=="world_french_berth") {
        relocateShip(s,u,zone(s,field(a,"zone")),a.parameters.find("facility")?field(a,"facility"):Id{});
    } else {
        if (a.kind=="world_french_board") attachCargo(s,field(a,"transport"),u.id);
        else u.zone=zone(s,field(a,"zone"));
        u.movementRemaining=0;
        u.route.push_back(u.zone);
        for (const auto& id:u.cargo) s.units.at(id).zone=u.zone;
    }
}
} // namespace

void prepareFrenchMoves(State& s,const A& captured,const A& vichyShips) {
    A orders;
    const bool formed=active(s,"vichy");
    const auto vichy=nation(s,"vichy");
    for (auto& [id,u]:s.units) {
        if (u.carriedBy || !s.territories.contains(u.zone)) continue;
        const auto holder=s.territories.at(u.zone).possessor;
        const bool homeZone=formerFrench(s,u.zone);
        if (naval(s,u)) {
            if (!u.gameFlags.argumentAfter(mark::in_port)) continue;
            if (formed && homeZone && side(s,u.owner,"allies") && !isNation(s,u.owner,"free_france") &&
                option(s,"successor_ports").asString()=="capture") {
                if (side(s,holder,"axis"))
                    u.gameFlags[MarkKey(mark::captured_port_pending,s.currentNationName())]=1;
            } else if (originalNation(s,u.zone)==nation(s,"france") && !u.gameFlags.argumentAfter(mark::captured_port_pending) &&
                       (holder!=u.owner || (!homeZone && formed))) displacedShip(s,u,orders);
            continue;
        }
        if (!formed) continue;
        if (holder==vichy && side(s,u.owner,"axis") && u.owner!=vichy)
            orders.emplace_back(O{{"task","axis_exit"},{"unit",id}});
        else if (side(s,u.owner,"allies") && !isNation(s,u.owner,"free_france") &&
                 (holder==vichy || (homeZone && side(s,holder,"axis")) ||
                    (isNation(s,holder,"japan") && isNation(s,originalNation(s,u.zone),"france"))))
            orders.emplace_back(O{{"task","allied_exit"},{"unit",id}});
    }
    for (const auto& unit:vichyShips) {
        auto& ship=s.units.at(unit.asString());
        relocateShip(s,ship,zone(s,"sea_m1"));
        orders.emplace_back(O{{"task","vichy_fleet"},{"unit",unit}});
    }
    for (const auto& unit:captured) orders.emplace_back(O{{"task","home_fleet"},{"unit",unit}});
    for (const auto& [minor,m]:s.nations) if (active(s,minor) && m.controllerNation==nation(s,"france") &&
        minor!=nation(s,"free_france") && minor!=nation(s,"france"))
        orders.emplace_back(O{{"task","controller"},{"nation",nationName(s,minor)}});
    if (!orders.empty()) s.world["french_orders"]=std::move(orders);
}

bool nextFrenchMove(State& s) {
    auto it=s.world.find("french_orders");
    if (it==s.world.end()) return false;
    auto q=it->second.asArray();
    while (!q.empty()) {
        const auto order=q.front();
        q.erase(q.begin());
        const auto& task=order.require("task").asString();
        if (task=="controller") {
            const auto& name=order.require("nation").asString();
            std::vector<Action> choices;
            for (const Id who:{"great_britain","usa","kmt"})
                if (active(s,who) && major(s,nation(s,who)))
                    choices.push_back(choice(s,"france","french_control",{{"minor",name},{"recipient",who}}));
            if (choices.empty()) continue;
            if (choices.size()==1 || option(s,"france_control").asString()=="britain")
                s.nations.at(nation(s,name)).controllerNation=nation(s,field(choices.front(),"recipient"));
            else {
                it->second=std::move(q);
                offer(s,"france",task,std::move(choices));
                return true;
            }
            continue;
        }
        const auto& id=order.require("unit").asString();
        if (!s.units.contains(id)) continue;
        const auto& u=s.units.at(id);
        auto options=task=="axis_exit"?axisExit(s,u):task=="allied_exit"?alliedExit(s,u):navalOptions(s,u,task);
        if (options.empty()) {removePoliticalUnits(s,{id});continue;}
        if (options.size()==1) {moveFrenchPiece(s,options.front());continue;}
        it->second=std::move(q);
        offer(s,nationName(s,u.owner),task,std::move(options));
        return true;
    }
    s.world.erase(it);
    return false;
}

bool frenchMove(State& s,const Action& a) {
    if (a.kind=="world_french_control") {
        release(s,a);
        s.nations.at(nation(s,field(a,"minor"))).controllerNation=nation(s,field(a,"recipient"));
    } else if (in(a.kind,{"world_french_stay","world_french_sail","world_french_berth",
                           "world_french_board","world_french_withdraw"})) {
        release(s,a);
        moveFrenchPiece(s,a);
    } else return false;
    return true;
}
} // namespace game::campaign::world
