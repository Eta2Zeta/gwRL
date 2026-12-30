#include "game/air.hpp"
#include "game/world.hpp"
#include "game/world_battle.hpp"
#include "game/catalog.hpp"
#include "game/economy.hpp"
#include "game/land_combat.hpp"
#include "game/naval.hpp"
#include "game/movement.hpp"
#include "game/politics.hpp"
#include "game/position_facts.hpp"
#include <algorithm>
#include <deque>
#include <iterator>
#include <functional>
#include <numeric>
#include <stdexcept>
#include <tuple>
namespace game::campaign {
namespace {
using V = json::Value;
using O = V::Object;
using A = V::Array;
// Builds the message only on failure; most messages are literals.
template <class Message> void require(bool ok, const Message &why) {
    if (!ok)
        throw std::runtime_error(why);
}
V num(int x) {
    return V(static_cast<double>(x));
}
bool marked(const Marks &f, const MarkKey &k) { return f.value(k) != 0; }
int flag(const Marks &f, const MarkKey &k) { return f.value(k); }
const V &node(const State &s, ZoneId z) {
    return mapNode(s, z);
}
bool land(const State &s, ZoneId z) {
    return node(s, z).require("type").asString() == "land";
}
bool city(const State &s, ZoneId z) {
    auto p = node(s, z).find("is_city");
    return p && p->asBool();
}
bool has(const State &s, const UnitState &u, UnitClassId cls) {
    return s.definition->catalog->unit(u.type).classes.contains(cls);
}
bool fighter(const State &s, const UnitState &u) {
    return has(s, u, knownUnitClasses(s).fighter) || u.type == knownUnitTypes(s).fighter || u.type == knownUnitTypes(s).jet_fighter;
}
bool transport(const State &s, const UnitState &u) {
    return u.type == knownUnitTypes(s).air_transport || u.type == knownUnitTypes(s).heavy_air_transport;
}
bool bomber(const State &s, const UnitState &u) {
    return u.type == knownUnitTypes(s).medium_bomber || has(s, u, knownUnitClasses(s).strategic_bomber);
}
bool friendly(const State &s, NationId n, NationId owner) {
    return n == owner || politicallyFriendly(s, n, owner);
}
bool hostile(const State &s, NationId n, NationId owner) {
    return n != owner && s.nations.at(n).atWarWith.contains(owner);
}
int carrierSlots(const State &s, const UnitState &u) { return u.type == knownUnitTypes(s).medium_bomber ? 2 : 1; }
Id scrambleSource(const UnitState &u) {
    return u.commitments.argumentAfter(mark::air_scramble_source).value_or(Id {});
}
// RB §11.5 requires an empty carrier on entry. At the default table
// a berthed deck stays closed, but it can still sail out to recover aircraft.
bool openDeck(const State &s, const UnitState &c) {
    return !s.isWorld() || !c.gameFlags.argumentAfter(mark::in_port) ||
           world::option(s,"carrier_port").asString()=="land";
}
bool carrierEligible(const State &s, const UnitState &u, const UnitState &c) {
    const bool eligible=s.isWorld() ? u.owner==c.owner || world::sharesTurn(s,u.owner,c.owner):friendly(s,u.owner,c.owner);
    return eligible && has(s,c,knownUnitClasses(s).carrier) &&
        (fighter(s, u) || u.type == knownUnitTypes(s).tactical_bomber ||
         (u.type == knownUnitTypes(s).medium_bomber && c.type == knownUnitTypes(s).heavy_fleet_carrier));
}
int occupiedCarrierSlots(const State &s, const Id &carrier, const std::set<Id> &except = {}) {
    int occupied = 0;
    for (const auto &[id, u] : s.units)
        if (!except.contains(id) && (u.carriedBy == carrier || (!u.carriedBy &&
            ((marked(u.turnFlags, mark::scrambled) && scrambleSource(u) == carrier) ||
             u.commitments.contains(MarkKey(mark::air_defending_carrier, carrier))))))
            occupied += carrierSlots(s, u);
    return occupied;
}
int patrolRange(const State &s, const UnitState &u) {
    auto ctx = catalogContext(s, u.owner, u.zone);
    for (const auto &[id, f] : s.facilities)
        if (f.zone == u.turnOrigin && f.type == knownFacilityTypes(s).seaplane_base && f.damage == 0 &&
            !marked(f.flags, mark::placed_this_turn) && s.territories.at(f.zone).possessor &&
            friendly(s, u.owner, *s.territories.at(f.zone).possessor) &&
            (*s.territories.at(f.zone).possessor != u.owner ||
             heldSinceNationTurnStart(s, u.owner, f.zone, false)) &&
            inSupply(s, u.owner, f.zone))
            ctx.flags["starts_at_seaplane_base"] = true;
    for (const auto &m : s.definition->catalog->modes(u.type, ctx, u.damage))
        if (m.id == "maritime_air_patrol")
            return m.parameters.require("range").asInt();
    return 0;
}
bool used(const State &s, const UnitState &u) {
    return flag(u.turnFlags, mark::air_battle_turn) == static_cast<int>(s.clock.playerTurnSerial + 1);
}
// RB 11.1: Noncombat Movement is for units that did not move in Combat Movement.
bool noncombatBarred(const State &s, const UnitState &u) {
    return s.clock.phase == Phase::NonCombatMovement && u.commitments.contains(mark::combat_move);
}
void stamp(State &s, UnitState &u) {
    u.turnFlags[mark::air_battle_turn] = static_cast<int>(s.clock.playerTurnSerial + 1);
}
// The moving side's aircraft in flight or on Maritime Air Patrol, whose
// landings its moves must keep: the moving nation's, and those of a minor it
// controls and moves, such as Dadao. Other nations' patrols land on their own
// turns and are lost by RB 9.3.1 when no landing remains
// (enforcePatrolLandingAvailability).
bool ownAirborne(const State &s, const UnitState &u) {
    return isAircraft(s, u) && (movementController(s, u.owner) || (s.isWorld() && world::alliedParticipant(s,u))) &&
           !marked(u.turnFlags, mark::scrambled) &&
           (marked(u.turnFlags, mark::air_in_flight) || marked(u.gameFlags, mark::on_map));
}
// Whether landing in this zone changes anything: an aircraft already at rest
// there on land stays put.
bool landingChangesState(const State &s, const UnitState &u, ZoneId zone) {
    if (marked(u.turnFlags, mark::air_in_flight) || marked(u.turnFlags, mark::air_screening_ready))
        return true;
    return zone != u.zone || !land(s, u.zone) || u.carriedBy.has_value();
}
// The same for a destination named as actions name it: a carrier or a zone.
bool landingChangesState(const State &s, const UnitState &u, const Id &destination) {
    if (marked(u.turnFlags, mark::air_in_flight) || marked(u.turnFlags, mark::air_screening_ready))
        return true;
    if (u.carriedBy == destination)
        return false;
    const auto zone = findZone(s, destination);
    return !zone || landingChangesState(s, u, *zone);
}
O object(const BattleState &b, const Id &key) {
    auto p = b.data.find(key);
    return p ? p->asObject() : O{};
}
A array(const BattleState &b, const Id &key) {
    auto p = b.data.find(key);
    return p ? p->asArray() : A{};
}
Id str(const BattleState &b, const Id &key, const Id &fallback = "") {
    auto p = b.data.find(key);
    return p ? p->asString() : fallback;
}
void put(BattleState &b, const Id &key, V v) {
    auto o = b.data.asObject();
    o[key] = std::move(v);
    b.data = V(std::move(o));
}
// A flight path as actions name it: its zones' names.
A zoneIds(const State &s, const std::vector<ZoneId> &path) {
    A a;
    for (const auto zone : path)
        a.emplace_back(zoneName(s, zone));
    return a;
}
std::vector<Id> readIds(const V &v) {
    std::vector<Id> r;
    for (const auto &x : v.asArray())
        r.push_back(x.asString());
    return r;
}
Neighbors neighbors(const State &s, ZoneId z) {
    return mapNeighbors(s, z);
}
bool adjacent(const State &s, ZoneId a, ZoneId b) {
    return mapEdge(s, a, b) != nullptr;
}
bool enemyFighter(const State &s, NationId nation, ZoneId z) {
    if (auto *facts = positionFacts(s))
        return facts->nationZones(PositionFacts::Fact::HostileFighterZones, nation, [&] {
            NumberSet<ZoneId> zones;
            for (const auto &[id, u] : s.units)
                if (hostile(s, nation, u.owner) && fighter(s, u))
                    zones.insert(u.zone);
            return zones;
        }).contains(z);
    for (const auto &[id, u] : s.units)
        if (u.zone == z && hostile(s, nation, u.owner) && fighter(s, u))
            return true;
    return false;
}
bool airborneEntry(const State& s,const UnitState& u,ZoneId z) {
    if (!s.isWorld() || s.clock.phase!=Phase::CombatMovement || u.cargo.empty() ||
        !s.territories.contains(z) || !chineseMovementAllowed(s,u.owner,z) ||
        u.commitments.contains(mark::air_screening_continued) ||
        !(transport(s,u) || has(s,u,knownUnitClasses(s).strategic_bomber))) return false;
    const auto owner=s.territories.at(z).possessor;
    return owner && !friendly(s,u.owner,*owner) && !hostile(s,u.owner,*owner) &&
        s.nations.at(*owner).powerStatus!="major" && landAccess(s,u.owner,z,true) &&
        !landAttackedByPartner(s,u.owner,z) &&
        std::all_of(u.cargo.begin(),u.cargo.end(),[&](const auto& id) {
            const auto& c=s.units.at(id);
            return (c.owner==u.owner || world::sharesTurn(s,u.owner,c.owner)) && (c.type==knownUnitTypes(s).airborne_infantry ||
                                       c.type==knownUnitTypes(s).elite_airborne_infantry);
        });
}

std::map<ZoneId, std::vector<ZoneId>> flightPaths(const State &s, const Id &id, bool combat, int limit = -1,
                                      bool rocketRange = false) {
    const auto &u = s.units.at(id);
    int range = limit < 0 ? u.movementRemaining.value_or(0) : limit;
    const bool extended=s.isWorld() && combat && !rocketRange && limit<0 &&
        u.owner==knownNations(s).japan && (u.carriedBy || marked(u.turnFlags,mark::launched_from_carrier));
    std::map<ZoneId, std::vector<ZoneId>> paths{{u.zone, {u.zone}}};
    std::deque<ZoneId> q{u.zone};
    while (!q.empty()) {
        auto z = q.front();
        q.pop_front();
        const auto p = paths.at(z);
        if (static_cast<int>(p.size())-1>=range+int(extended)) continue;
        if (!rocketRange && z != u.zone && enemyFighter(s, u.owner, z))
            continue;
        for (const auto &to : neighbors(s, z)) {
            if (extended && static_cast<int>(p.size())>range && !world::surpriseFlight(s,u,to)) continue;
            bool access = aircraftFlightAccess(s, u.owner, to, combat);
            if (rocketRange && land(s, to)) {
                const auto owner = s.territories.at(to).possessor;
                access = owner && (friendly(s, u.owner, *owner) || hostile(s, u.owner, *owner));
            }
            if (paths.contains(to) || (!access && !(combat && !rocketRange && airborneEntry(s,u,to))) ||
                (s.isWorld() && !rocketRange && !world::mayFlyOver(s,u.owner,z,to)))
                continue;
            auto path = p;
            path.push_back(to);
            paths[to] = path;
            if (access) q.push_back(to); // War starts on the drop, never on overflight.
        }
    }
    return paths;
}
Action action(const State &s, NationId nation, const Id &kind, O p = {}) {
    Action a;
    a.kind = kind;
    a.nation = nationName(s, nation);
    a.player = politicalPlayer(s, nation);
    a.parameters = V(std::move(p));
    a.id = kind + ":" + contentDigest(canonicalJson(a.parameters));
    return a;
}
void decision(State &s, BattleState &b, NationId nation, const Id &kind, std::vector<Action> choices) {
    require(!choices.empty(), "Empty air decision");
    Decision d;
    d.id = "air_decision_" + std::to_string(++s.flags[mark::air_decision_sequence]);
    d.kind = kind;
    d.nation = nationName(s, nation);
    d.reaction = nation != s.currentNation();
    d.continuation = b.id;
    for (auto &a : choices) {
        a.decision = d.id;
        a.id = d.id + ":" + a.id;
    }
    d.options = std::move(choices);
    s.decisions.push_back(std::move(d));
}
void release(State &s, const Action &a) {
    require(!s.decisions.empty() && s.decisions.back().id == a.decision, "Wrong air decision");
    s.decisions.pop_back();
}
void roll(State &s, BattleState &b, const Id &purpose, NationId nation, const std::vector<DieSpec> &dice) {
    require(!s.chance && !dice.empty(), "Invalid air roll");
    s.chance = ChanceRequest{"air_roll_" + std::to_string(++s.flags[mark::air_roll_sequence]), purpose, nationName(s, nation),
                             b.id, dice};
}
void moveFlight(State &s,const Id& id,const std::vector<ZoneId>& path,bool attacking=false) {
    auto& u=s.units.at(id);
    const int discount=attacking && path.size()>1 ? world::surpriseFlight(s,u,path.back()):0;
    if (u.carriedBy) {
        const auto parent = *u.carriedBy;
        require(has(s, s.units.at(parent), knownUnitClasses(s).carrier), "Aircraft is transport cargo");
        detachCargo(s, parent, id, u.zone);
        u.turnFlags[mark::launched_from_carrier] = 1;
    }
    for (std::size_t n = 1; n < path.size(); ++n)
        u.route.push_back(path[n]);
    u.zone = path.back();
    *u.movementRemaining-=static_cast<int>(path.size())-1-discount;
    u.turnFlags[mark::air_in_flight] = 1;
    // A flight in Combat Movement is that phase's move, as for land units and
    // ships: RB 11.1 leaves Noncombat Movement to units that did not move then.
    if (s.clock.phase == Phase::CombatMovement)
        u.commitments.insert(mark::combat_move);
    for (const auto &cargo : u.cargo)
        s.units.at(cargo).zone = u.zone;
}
void eraseAirUnit(State &s, const Id &id) {
    if (!s.units.contains(id))
        return;
    std::set<Id> dead{id};
    const auto cargo = s.units.at(id).cargo;
    dead.insert(cargo.begin(), cargo.end());
    removePoliticalUnits(s, dead);
    for (auto &[bid, b] : s.battles) {
        for (auto *side : {&b.attackers, &b.defenders})
            side->erase(
                std::remove_if(side->begin(), side->end(), [&](const Id &x) { return dead.contains(x); }),
                side->end());
    }
}
void eraseBattle(State &s, const Id &id) {
    s.battleOrder.erase(std::remove(s.battleOrder.begin(), s.battleOrder.end(), id), s.battleOrder.end());
    s.battles.erase(id);
}
void queueLandings(State &s, BattleState &b);
void continueDefence(State &s, BattleState &b);
void continueBombing(State &s, BattleState &b);
void queueAirCasualty(State &s, BattleState &b);
bool landingKeepsReachablePlan(const State &s, const Id &id, const Id &destination);
bool mayBeGivenUp(const State &s, const UnitState &u);
bool preservesLandingPlan(const State &s, const Id &id, const Id &destination) {
    return landingKeepsReachablePlan(s, id, destination);
}
std::vector<Id> liveAircraft(const State &s, const std::vector<Id> &units) {
    std::vector<Id> out;
    for (const auto &id : units)
        if (s.units.contains(id) && isAircraft(s, s.units.at(id)))
            out.push_back(id);
    return out;
}
std::vector<Id> scrambleSources(const State &s, const Id &unit, ZoneId target, bool intercept) {
    const auto &u = s.units.at(unit);
    std::vector<Id> r;
    const bool seaplane = u.type == knownUnitTypes(s).seaplane && !intercept && !land(s, target);
    if ((!fighter(s, u) && !seaplane) || used(s, u) || !adjacent(s, u.zone, target))
        return r;
    for (const auto &[id, f] : s.facilities)
        if (f.zone == u.zone && f.type == (seaplane ? knownFacilityTypes(s).seaplane_base : knownFacilityTypes(s).airbase) && f.damage == 0 &&
            !marked(f.flags, mark::placed_this_turn) && s.territories.at(f.zone).possessor &&
            friendly(s, u.owner, *s.territories.at(f.zone).possessor) &&
            (*s.territories.at(f.zone).possessor != u.owner ||
             heldSinceNationTurnStart(s, u.owner, f.zone, false))) {
            const auto owner = *s.territories.at(f.zone).possessor;
            int spent = flag(f.flags, mark::air_scramble_turn) == static_cast<int>(s.clock.playerTurnSerial + 1)
                            ? flag(f.flags, mark::air_scramble_used)
                            : 0;
            if (hasTechnology(s, owner, knownTechnologies(s).radar) || spent < 3)
                r.push_back(id);
        }
    for (const auto &[id, carrier] : s.units)
        if (!seaplane && carrier.zone == u.zone && carrier.type == knownUnitTypes(s).heavy_fleet_carrier &&
            hasTechnology(s,carrier.owner,knownTechnologies(s).radar) &&
            (s.isWorld()?carrierEligible(s,u,carrier):friendly(s,u.owner,carrier.owner)) &&
            std::find(carrier.cargo.begin(), carrier.cargo.end(), unit) != carrier.cargo.end())
            r.push_back(id);
    return r;
}
void useScramble(State &s, BattleState &b, const Id &id, const Id &source) {
    auto &u = s.units.at(id);
    auto origins = object(b, "scramble_origins");
    origins[id] = V(zoneName(s, u.zone));
    put(b, "scramble_origins", V(origins));
    auto sources = object(b, "scramble_sources");
    sources[id] = V(source);
    put(b, "scramble_sources", V(sources));
    if (s.facilities.contains(source)) {
        auto &f = s.facilities.at(source);
        if (flag(f.flags, mark::air_scramble_turn) != static_cast<int>(s.clock.playerTurnSerial + 1)) {
            f.flags[mark::air_scramble_turn] = static_cast<int>(s.clock.playerTurnSerial + 1);
            f.flags[mark::air_scramble_used] = 0;
        }
        ++f.flags[mark::air_scramble_used];
    }
    if (u.carriedBy) {
        auto &c = s.units.at(*u.carriedBy).cargo;
        c.erase(std::remove(c.begin(), c.end(), id), c.end());
        u.carriedBy.reset();
    }
    u.commitments.insert(MarkKey(mark::air_scramble_origin, zoneName(s, u.zone)));
    u.commitments.insert(MarkKey(mark::air_scramble_source, source));
    u.zone = b.zone;
    u.turnFlags[mark::scrambled] = 1;
    if (s.isWorld() && !marked(b.flags,mark::air_mission) && world::option(s,"scramble_return").asString()=="battle")
        s.world["scramble:"+id]=b.id;
    stamp(s, u);
    u.commitments.insert(MarkKey(mark::air_battle, b.id));
    if (std::find(b.defenders.begin(), b.defenders.end(), id) == b.defenders.end())
        b.defenders.push_back(id);
}
void continueDefence(State &s, BattleState &b) {
    auto done = object(b, "air_defence_choices");
    const bool surprise = marked(b.flags, mark::japanese_surprise_attack);
    const bool port=s.isWorld() && str(b,"context")=="port_attack";
    NumberSet<ZoneId> approaches;
    if (port) {
        for (const auto& id:b.attackers)
            if (s.units.contains(id) && !land(s,s.units.at(id).zone)) approaches.insert(s.units.at(id).zone);
        if (approaches.empty() && world::option(s,"port_scramble").asString()=="sea")
            for (auto z:navalFacilitySeaZones(s,str(b,"facility"))) approaches.insert(z);
    }
    if (!surprise)
        for (const auto &[id, u] : s.units)
            if (hostile(s, b.attacker, u.owner) && friendly(s, u.owner, b.defender) &&
                (fighter(s, u) || (u.type == knownUnitTypes(s).seaplane && !land(s, b.zone))) &&
                !done.contains("scramble:" + id)) {
                std::vector<Id> sources;
                if (port) {
                    if (!fighter(s,u) || std::find(b.defenders.begin(),b.defenders.end(),id)!=b.defenders.end()) continue;
                    for (auto approach:approaches) {
                        sources=scrambleSources(s,id,approach,false);
                        if (!sources.empty()) break;
                    }
                } else sources=scrambleSources(s,id,b.zone,false);
                if (sources.empty())
                    continue;
                std::vector<Action> options{
                    action(s, u.owner, "air_decline_scramble", {{"battle", V(b.id)}, {"unit", V(id)}})};
                for (const auto &source : sources)
                    options.push_back(action(s, u.owner, "air_scramble",
                                             {{"battle", V(b.id)}, {"unit", V(id)}, {"source", V(source)}}));
                decision(s, b, u.owner, "air_scramble", std::move(options));
                return;
            }
    for (const auto &id : b.defenders)
        if (s.units.contains(id) && isAircraft(s, s.units.at(id)) && !done.contains("ground:" + id)) {
            const auto &u = s.units.at(id);
            // A patrol plane is neither on a deck nor on the ground: it chose
            // whether to fight before any scramble (preparePatrols, RCL-020).
            if (marked(u.turnFlags, mark::scrambled) || onMaritimeAirPatrol(s, u))
                continue;
            if (used(s, u) && !u.commitments.contains(MarkKey(mark::air_battle, b.id))) {
                if (u.zone == b.zone) {
                    auto grounded = object(b, "grounded");
                    grounded[id] = V(true);
                    put(b, "grounded", V(grounded));
                }
                continue;
            }
            std::vector<Action> options{
                action(s, u.owner, "air_ground", {{"battle", V(b.id)}, {"unit", V(id)}})};
            if (u.type != knownUnitTypes(s).seaplane || !land(s, b.zone))
                options.push_back(action(s, u.owner, "air_defend", {{"battle", V(b.id)}, {"unit", V(id)}}));
            decision(s, b, u.owner, "air_ground_or_defend", std::move(options));
            return;
        }
    put(b, "air_defence_ready", V(true));
}
void queueLandings(State &s, BattleState &b) {
    auto pending = array(b, "air_landing_queue");
    while (!pending.empty()) {
        const Id id = pending.front().asString();
        pending.erase(pending.begin());
        put(b, "air_landing_queue", V(pending));
        if (!s.units.contains(id) || !marked(s.units.at(id).turnFlags, mark::air_in_flight))
            continue;
        const auto owner = s.units.at(id).owner;
        auto spots = airLandingSpots(s, id);
        if (spots.empty()) {
            eraseAirUnit(s, id);  // No spot in reach (RB 10.10).
            continue;
        }
        // Spots that keep the other aircraft's landings. Where a carrier sunk in
        // combat leaves too few seats, the owner decides who is lost: this aircraft
        // may be given up when its loss keeps the losses fewest, and where no spot
        // keeps them it may land anywhere in reach, at the cost of aircraft still
        // fighting should they survive.
        std::vector<Id> keeping;
        std::copy_if(spots.begin(), spots.end(), std::back_inserter(keeping),
                     [&](const Id &destination) { return preservesLandingPlan(s, id, destination); });
        if (!keeping.empty())
            spots = std::move(keeping);
        std::vector<Action> opts;
        for (const auto &z : spots)
            opts.push_back(
                action(s, owner, "air_land", {{"battle", V(b.id)}, {"unit", V(id)}, {"destination", V(z)}}));
        if (mayBeGivenUp(s, s.units.at(id)))
            opts.push_back(action(s, owner, "air_failed_landing", {{"battle", V(b.id)}, {"unit", V(id)}}));
        decision(s, b, owner, "air_landing", std::move(opts));
        return;
    }
    if (str(b, "air_after_landing") == "carpet_round_end")
        put(b, "carpet_return_done", V(true));
    else if (str(b, "air_after_landing") == "drop")
        put(b, "airborne_drop_ready", V(true));
    else
        put(b, "air_landing_done", V(true));
    if (marked(b.flags, mark::air_mission) && str(b, "air_stage") == "landing") {
        const auto id = b.id;
        eraseBattle(s, id);
    }
}
void queueAirCasualty(State &s, BattleState &b) {
    auto hits = array(b, "air_hit_queue");
    while (!hits.empty()) {
        const auto hit = hits.front();
        const auto target = hit.require("target").asString();
        const bool defender = target == "defender";
        auto candidates = liveAircraft(s, defender ? b.defenders : b.attackers);
        if (candidates.empty()) {
            hits.erase(hits.begin());
            put(b, "air_hit_queue", V(hits));
            continue;
        }
        std::vector<Action> options;
        NationId chooser = defender ? b.defender : b.attacker;
        for (const auto &id : candidates) {
            if (world::commander(s, s.units.at(id).owner) != world::commander(s, chooser))
                continue;
            options.push_back(
                action(s, chooser, "air_choose_casualty", {{"battle", V(b.id)}, {"unit", V(id)}}));
        }
        if (options.empty()) {
            chooser = s.units.at(candidates.front()).owner;
            for (const auto &id : candidates)
                if (s.units.at(id).owner == chooser)
                    options.push_back(
                        action(s, chooser, "air_choose_casualty", {{"battle", V(b.id)}, {"unit", V(id)}}));
        }
        decision(s, b, chooser, "air_casualty", std::move(options));
        return;
    }
    auto dead = array(b, "air_pending_dead");
    for (const auto &x : dead)
        eraseAirUnit(s, x.asString());
    put(b, "air_pending_dead", V(A{}));
    continueBombing(s, b);
}
int interceptionValue(const State &s, const UnitState &u) {
    for (const auto &mode :
         s.definition->catalog->modes(u.type, catalogContext(s, u.owner, u.zone), u.damage))
        if (mode.id == "interception")
            return mode.threshold.value_or(0);
    return 0;
}
int damageDice(const State &s, const UnitState &u) {
    for (const auto &mode :
         s.definition->catalog->modes(u.type, catalogContext(s, u.owner, u.zone), u.damage))
        if (mode.id == "strategic_bombing")
            return mode.dice;
    return 0;
}
int aaThreshold(const State &s, const BattleState &b) {
    if (s.isWorld() && (str(b,"target_kind")=="city" || marked(b.flags,mark::rocket_mission))) return 3;
    return hasTechnology(s, b.attacker, knownTechnologies(s).heavy_strategic_bombers) ? 2 : 3;
}
void continueBombing(State &s, BattleState &b) {
    auto stage = str(b, "air_stage");
    if (stage == "interception_choices") {
        auto done = object(b, "air_interception_choices");
        for (const auto &[id, u] : s.units)
            if (hostile(s, b.attacker, u.owner) && friendly(s, u.owner, b.defender) && fighter(s, u) &&
                !used(s, u) && !done.contains(id)) {
                bool local = u.zone == b.zone;
                auto sources = marked(b.flags, mark::japanese_surprise_attack) ? std::vector<Id>{} :
                    scrambleSources(s, id, b.zone, true);
                if (!local && sources.empty())
                    continue;
                std::vector<Action> opts{
                    action(s, u.owner, "air_decline_intercept", {{"battle", V(b.id)}, {"unit", V(id)}})};
                if (local)
                    opts.push_back(
                        action(s, u.owner, "air_intercept",
                               {{"battle", V(b.id)}, {"unit", V(id)}, {"source", V(std::string("local"))}}));
                for (const auto &f : sources)
                    opts.push_back(action(s, u.owner, "air_intercept",
                                          {{"battle", V(b.id)}, {"unit", V(id)}, {"source", V(f)}}));
                decision(s, b, u.owner, "air_interception", std::move(opts));
                return;
            }
        put(b, "air_stage", V(std::string("interception_roll")));
        continueBombing(s, b);
        return;
    }
    if (stage == "interception_roll" || stage == "interception_return") {
        std::vector<DieSpec> dice;
        A shots;
        const bool surprise = marked(b.flags, mark::japanese_surprise_attack);
        if (!b.defenders.empty()) {
            for (bool defending : {false, true})
                if (!surprise || (stage == "interception_return" ? defending : !defending))
                for (const auto &id : defending ? b.defenders : b.attackers)
                    if (s.units.contains(id)) {
                        int value = interceptionValue(s, s.units.at(id));
                        if (defending && surprise && value > 0) value = std::max(1, value - 1);
                        if (value > 0) {
                            dice.push_back(DieSpec{});
                            shots.emplace_back(
                                O{{"target", V(std::string(defending ? "attacker" : "defender"))},
                                  {"threshold", num(value)}});
                        }
                    }
        }
        put(b, "air_stage", V(std::string(surprise && stage == "interception_roll" ? "interception_return" : "damage")));
        put(b, "air_shots", V(shots));
        if (!dice.empty()) {
            roll(s, b, "air_interception_roll", b.attacker, dice);
            return;
        }
        continueBombing(s, b);
        return;
    }
    if (stage == "rocket_aa") {
        put(b, "air_stage", V(std::string("damage")));
        if (hasTechnology(s, b.defender, knownTechnologies(s).radar) && str(b, "target_kind") != "rail" &&
            str(b, "target_kind") != "construction") {
            roll(s, b, "air_rocket_aa", b.defender, {DieSpec{}});
            return;
        }
        continueBombing(s, b);
        return;
    }
    if (stage == "damage") {
        if (marked(b.flags, mark::artillery_city_bombing)) {
            put(b, "air_stage", V(std::string("artillery_done")));
            roll(s, b, "air_bomb_damage", b.attacker, {DieSpec{6, 0, {}, 0}});
            return;
        }
        if (marked(b.flags, mark::rocket_mission)) {
            put(b, "air_stage", V(std::string("rocket_consumed")));
            if (!b.attackers.empty()) {
                roll(s, b, "air_bomb_damage", b.attacker, {DieSpec{6, 0, {}, 0}});
                return;
            }
            continueBombing(s, b);
            return;
        }
        std::vector<DieSpec> dice;
        for (const auto &id : b.attackers)
            if (s.units.contains(id) && bomber(s, s.units.at(id)))
                for (int n = 0; n < damageDice(s, s.units.at(id)); ++n)
                    dice.push_back(DieSpec{6, 0, {}, 0});
        put(b, "air_stage", V(std::string("facility_aa")));
        if (!dice.empty()) {
            roll(s, b, "air_bomb_damage", b.attacker, dice);
            return;
        }
        continueBombing(s, b);
        return;
    }
    if (stage == "rocket_consumed") {
        auto units = b.attackers;
        for (const auto &id : units)
            eraseAirUnit(s, id);
        auto id = b.id;
        eraseBattle(s, id);
        return;
    }
    if (stage == "artillery_done") {
        const auto id = b.id;
        eraseBattle(s, id);
        return;
    }
    if (stage == "facility_aa") {
        put(b, "air_stage", V(std::string("landing")));
        bool fire = str(b, "target_kind") != "rail" && str(b, "target_kind") != "construction";
        if (str(b, "target_kind") == "facility") {
            auto i = s.facilities.find(str(b, "target"));
            if (i == s.facilities.end())
                fire = false;
            else {
                const auto max = s.definition->catalog->facility(i->second.type).maxDamage;
                const auto captured = flag(i->second.flags, mark::captured_max_damage);
                fire = fire && (captured ? i->second.damage < captured : (!max || i->second.damage < *max));
            }
        }
        std::vector<DieSpec> dice;
        for (const auto &id : b.attackers)
            if (s.units.contains(id) && bomber(s, s.units.at(id)) && fire)
                dice.push_back(DieSpec{});
        if (!dice.empty()) {
            roll(s, b, "air_facility_aa", b.defender, dice);
            return;
        }
        continueBombing(s, b);
        return;
    }
    if (stage == "landing") {
        finishAirCombat(s, b.id);
    }
}
std::vector<Id> targets(const State &s, ZoneId zone, const Id &kind) {
    std::vector<Id> r;
    if (kind == "city") {
        if (city(s, zone) && !marked(s.territories.at(zone).flags, mark::city_destroyed))
            r.push_back(zoneName(s, zone));
    } else if (kind == "facility") {
        for (const auto &[id, f] : s.facilities)
            if (f.zone == zone && f.type != knownFacilityTypes(s).fortification && f.type != knownFacilityTypes(s).coastal_artillery)
                r.push_back(id);
    } else if (kind == "construction") {
        for (const auto &[id, p] : s.construction)
            if (p.site && *p.site == zoneName(s, zone) && p.type.isFacility() &&
                p.type != knownFacilityTypes(s).fortification)
                r.push_back(id);
    } else if (kind == "rail") {
        for (const auto &[id, r1] : s.rails)
            if (r1.endpointA == zone || r1.endpointB == zone) {
                r.push_back(zoneName(s, zone));
                break;
            }
    }
    return r;
}

bool recallMission(const State& s,const BattleState& b) {
    if (!s.isWorld()) return false;
    const auto owner=s.territories.at(b.zone).possessor;
    if (!owner || !hostile(s,b.attacker,*owner)) return true;
    const auto available=targets(s,b.zone,str(b,"target_kind"));
    return std::find(available.begin(),available.end(),str(b,"target"))==available.end();
}
} // namespace

bool isAircraft(const State &s, const UnitState &u) {
    return has(s, u, knownUnitClasses(s).aircraft);
}
bool airCargoTypeFits(const State &s, const UnitState &aircraft, UnitTypeId type) {
    const auto &types = knownUnitTypes(s);
    const auto &classes = knownUnitClasses(s);
    if (has(s, aircraft, classes.strategic_bomber))
        return type == types.airborne_infantry || type == types.elite_airborne_infantry;
    const auto &cargo = s.definition->catalog->unit(type).classes;
    return transport(s, aircraft) && cargo.contains(classes.land) &&
           (cargo.contains(classes.infantry_class) ||
            (aircraft.type == types.heavy_air_transport &&
             (cargo.contains(classes.artillery_class) || type == types.anti_aircraft_artillery)));
}
bool onMaritimeAirPatrol(const State &s, const UnitState &u) {
    return isAircraft(s, u) && !u.carriedBy &&
           (marked(u.gameFlags, mark::on_map) || marked(u.turnFlags, mark::on_map) ||
            u.commitments.contains(mark::maritime_air_patrol));
}
bool attackAircraftPresent(const State &s, NationId nation, ZoneId zone) {
    return std::any_of(s.units.begin(), s.units.end(), [&](const auto &entry) {
        const auto &u = entry.second;
        return (u.owner==nation || (s.isWorld() && world::sharesTurn(s,u.owner,nation))) &&
               u.zone==zone && isAircraft(s,u) &&
               catalogStats(s, u.type, u.damage, u.owner, u.zone).attack.has_value();
    });
}
FlightResult validateFlight(const State &s, const Id &id, const std::vector<ZoneId> &path, bool combat,
                            bool attackDestination) {
    if (!s.units.contains(id))
        return {false, "Unknown aircraft", 0};
    const auto &u = s.units.at(id);
    if (!isAircraft(s, u) || (u.carriedBy && !has(s, s.units.at(*u.carriedBy), knownUnitClasses(s).carrier)) || path.empty() ||
        path.front() != u.zone)
        return {false, "Invalid flight origin or aircraft", 0};
    int cost = static_cast<int>(path.size()) - 1;
    if (cost>0 && combat && attackDestination) cost-=world::surpriseFlight(s,u,path.back());
    if (!combat && transport(s, u) && u.cargo.size() > 1)
        return {false, "Noncombat air transport capacity is one land unit", cost};
    if (cost > u.movementRemaining.value_or(0))
        return {false, "Insufficient aircraft movement", cost};
    for (std::size_t i = 1; i < path.size(); ++i) {
        if (!adjacent(s, path[i - 1], path[i]))
            return {false, "Nonadjacent flight", cost};
        const bool drop=combat && attackDestination && i+1==path.size() && airborneEntry(s,u,path[i]);
        if ((!drop && !aircraftFlightAccess(s, u.owner, path[i], combat)) ||
            (s.isWorld() && !world::mayFlyOver(s,u.owner,path[i-1],path[i])))
            return {false, "Overflight permission denied", cost};
        if (enemyFighter(s, u.owner, path[i]) && !(attackDestination && i + 1 == path.size()))
            return {false, "Enemy fighters block overflight", cost};
    }
    return {true, "", cost};
}
bool airLandingAvailable(const State &s, const Id &id, const Id &destination) {
    if (!s.units.contains(id))
        return false;
    const auto &u = s.units.at(id);
    if (s.units.contains(destination)) {
        const auto &c = s.units.at(destination);
        if (!carrierEligible(s, u, c) || !openDeck(s, c))
            return false;
        const auto cap = catalogStats(s, c.type, c.damage, c.owner, c.zone)
                             .carrierCapacity.value_or(0);
        return occupiedCarrierSlots(s, destination, {id}) + carrierSlots(s, u) <= cap;
    }
    const auto zone = findZone(s, destination);
    return zone && airLandingAvailable(s, id, *zone);
}
bool airLandingAvailable(const State &s, const Id &id, ZoneId destination) {
    if (!s.units.contains(id))
        return false;
    const auto &u = s.units.at(id);
    if (!s.territories.contains(destination) || !land(s, destination))
        return false;
    const auto &t = s.territories.at(destination);
    if (!t.possessor || !friendly(s, u.owner, *t.possessor))
        return false;
    // RB 10.10 and 11.3 bar only land captured or liberated this turn; land a
    // minor's alignment handed over may take aircraft at once (RB 4.6).
    return enterableThisTurn(s, u.owner, destination, true);
}
namespace {
// Whether the aircraft can all land as the carriers stand, but for at most
// `spare` of them.
bool landingPlan(const State &s, const std::vector<Id> &aircraft, int spare = 0) {
    std::set<Id> requested(aircraft.begin(), aircraft.end());
    if (aircraft.empty())
        for (const auto &[id, u] : s.units)
            if (ownAirborne(s, u))
                requested.insert(id);
    // Free deck slots matter only to aircraft without a land spot in reach.
    std::map<Id, int> capacity;
    bool capacityKnown = false;
    const auto decks = [&]() -> std::map<Id, int> & {
        if (!capacityKnown)
            for (const auto &[id, u] : s.units)
                if (has(s, u, knownUnitClasses(s).carrier) && openDeck(s, u))
                    capacity[id] = catalogStats(s, u.type, u.damage, u.owner, u.zone).carrierCapacity.value_or(0) -
                        occupiedCarrierSlots(s, id, requested);
        capacityKnown = true;
        return capacity;
    };
    struct Return { int slots; std::vector<Id> carriers; };
    std::vector<Return> returns;
    for (const auto &id : requested) {
        if (!s.units.contains(id) || !isAircraft(s, s.units.at(id))) return false;
        const auto &u = s.units.at(id);
        auto paths = flightPaths(s, id, false, marked(u.gameFlags, mark::on_map) ? flag(u.gameFlags, mark::map_range) : -1);
        if (std::any_of(paths.begin(), paths.end(), [&](const auto &entry) {
                return s.territories.contains(entry.first) && airLandingAvailable(s, id, entry.first);
            }))
            continue;
        Return options{carrierSlots(s, u), {}};
        for (const auto &[carrier, remaining] : decks())
            if (remaining >= options.slots && paths.contains(s.units.at(carrier).zone) &&
                carrierEligible(s, u, s.units.at(carrier))) options.carriers.push_back(carrier);
        if (options.carriers.empty()) {
            if (spare == 0) return false;
            --spare;
            continue;
        }
        returns.push_back(std::move(options));
    }
    std::sort(returns.begin(), returns.end(), [](const Return &a, const Return &b) {
        return a.carriers.size() != b.carriers.size() ? a.carriers.size() < b.carriers.size() : a.slots > b.slots;
    });
    std::function<bool(std::size_t, int)> assign = [&](std::size_t index, int left) {
        if (index == returns.size()) return true;
        const auto &r = returns[index];
        for (const auto &carrier : r.carriers) if (capacity[carrier] >= r.slots) {
            capacity[carrier] -= r.slots;
            if (assign(index + 1, left)) return true;
            capacity[carrier] += r.slots;
        }
        return left > 0 && assign(index + 1, left - 1);
    };
    return assign(0, spare);
}
// Airborne aircraft of the moving side that cannot land as the carriers stand.
int standingShortfall(const State &s) {
    const PositionScope scope(s);
    return positionFacts(s)->number(PositionFacts::Fact::AirLandingStandingShortfall, {}, [&] {
        int lost = 0;
        while (!landingPlan(s, {}, lost))
            ++lost;
        return lost;
    });
}
} // namespace
bool airLandingPlanAvailable(const State &s, const std::vector<Id> &aircraft) {
    const PositionScope scope(s);
    if (aircraft.empty())
        if (auto *facts = positionFacts(s))
            return facts->remember(PositionFacts::Fact::AirLandingPlan, {}, {},
                                   [&] { return landingPlan(s, aircraft); });
    return landingPlan(s, aircraft);
}
namespace {
// RB 9.3 asks for a landing spot for every attacking aircraft only when Combat
// Movement ends, so aircraft may fly before the carriers that will take them.
// Every move must still leave each airborne aircraft a landing: ashore within
// its reach, or a carrier seat in a zone the carrier is in or can still sail
// to. One carrier ends in one zone; a carrier that sails launches its own
// aircraft first; an aircraft it carries that can still fly ashore frees its
// seat. Planes only check this joint plan, so no position needs copying.
// Dice, or another nation's turn, can leave aircraft that no plan lands; a
// move then must not leave more of them, so they cannot block other moves.
struct LandingPreview {
    Id unit;
    ZoneId zone;
    int movement{0};
    bool inFlight{false};
    std::optional<Id> carrier;  // Landed as this carrier's cargo.
};
struct LandingNeed {
    Id unit;
    int slots{1};
    NumberSet<ZoneId> zones;
    int options{0};  // Seats it could take at all; the search places scarce needs first.
};
struct LandingDeck {
    Id id;
    ZoneId zone;
    int stayFree{0};   // Seats while it stays: cargo able to fly ashore leaves.
    int movedFree{0};  // Seats if it sails: its own aircraft take off first.
    std::vector<LandingNeed> released;
    std::optional<ZoneId> end;
    int used{0};
};
// Zones an aircraft at `start` can still reach to land, as flightPaths finds
// noncombat flights.
NumberSet<ZoneId> returnZones(const State &s, NationId owner, ZoneId start, int range) {
    NumberSet<ZoneId> seen{start};
    std::deque<std::pair<ZoneId, int>> queue{{start, 0}};
    while (!queue.empty()) {
        const auto [zone, distance] = queue.front();
        queue.pop_front();
        if (distance >= range || (zone != start && enemyFighter(s, owner, zone)))
            continue;
        for (const auto next : neighbors(s, zone))
            if (!seen.contains(next) && aircraftFlightAccess(s, owner, next, false)) {
                seen.insert(next);
                queue.emplace_back(next, distance + 1);
            }
    }
    return seen;
}
bool landsAshore(const State &s, const Id &unit, const NumberSet<ZoneId> &zones) {
    return std::any_of(zones.begin(), zones.end(), [&](ZoneId zone) {
        return s.territories.contains(zone) && airLandingAvailable(s, unit, zone);
    });
}
int returnRange(const UnitState &u) {
    return marked(u.gameFlags, mark::on_map) ? flag(u.gameFlags, mark::map_range) : u.movementRemaining.value_or(0);
}
// The unit's own reach and land landing, shared by every candidate in a menu.
const NumberSet<ZoneId> &ownReturnZones(const State &s, const UnitState &u) {
    return positionFacts(s)->zones(PositionFacts::Fact::AircraftReturnZones, u.id,
                                   [&] { return returnZones(s, u.owner, u.zone, returnRange(u)); });
}
bool ownLandingAshore(const State &s, const UnitState &u) {
    return positionFacts(s)->remember(PositionFacts::Fact::AircraftAshore, u.id, {},
                                      [&] { return landsAshore(s, u.id, ownReturnZones(s, u)); });
}
// Whether cargo can still take off this phase and land ashore, freeing its seat.
// Only Noncombat Movement lands cargo in its own port without a flight; in
// Combat Movement, landing back there takes a flight out and back.
bool mayFlyAshore(const State &s, const UnitState &u) {
    // An aircraft that flew in Combat Movement cannot take off again in
    // Noncombat Movement, so no plan counts on it freeing a carrier seat.
    if ((s.clock.phase != Phase::CombatMovement && s.clock.phase != Phase::NonCombatMovement) ||
        !movementController(s, u.owner) || marked(u.gameFlags, mark::on_map) || used(s, u) ||
        u.commitments.contains(mark::air_combat) || u.commitments.contains(mark::combat_move))
        return false;
    const int fuel = u.movementRemaining.value_or(0);
    if (s.clock.phase == Phase::NonCombatMovement)
        return (fuel > 0 || land(s, u.zone)) && ownLandingAshore(s, u);
    if (fuel <= 0)
        return false;
    const auto &zones = ownReturnZones(s, u);
    return std::any_of(zones.begin(), zones.end(), [&](ZoneId zone) {
        return s.territories.contains(zone) && (zone != u.zone || fuel >= 2) && airLandingAvailable(s, u.id, zone);
    });
}
// Where a sailing carrier's own aircraft are left in the air: its sea zone, or
// for a carrier in port each sea zone the route may begin in.
std::vector<ZoneId> launchZones(const State &s, const UnitState &c) {
    for (const auto &[key, value] : c.gameFlags)
        if (value && key.base() == mark::in_port)
            return navalFacilitySeaZones(s, std::string(key.argument()));
    return {c.zone};
}
// An aircraft left in the air when its carrier sails: it needs a carrier seat
// unless it can land ashore from every zone it may be left in.
std::optional<LandingNeed> releasedNeed(const State &s, const UnitState &u, const UnitState &carrier, int fuel,
                                        bool previewed) {
    const auto starts = launchZones(s, carrier);
    std::optional<NumberSet<ZoneId>> common;
    bool ashore = true;
    for (const auto start : starts) {
        auto zones = !previewed && start == u.zone ? ownReturnZones(s, u) : returnZones(s, u.owner, start, fuel);
        ashore = ashore && landsAshore(s, u.id, zones);
        if (!common)
            common = zones;
        else
            *common &= zones;
    }
    if (ashore && !starts.empty())
        return std::nullopt;
    return LandingNeed{u.id, carrierSlots(s, u), common.value_or(NumberSet<ZoneId>{})};
}
// Whether a joint plan lands every airborne aircraft but at most `spare` of
// them. A previewed flight's own aircraft must land.
bool solveReachablePlan(const State &s, const LandingPreview *preview, int spare) {
    const auto previewed = [&](const Id &id) { return preview && preview->unit == id; };
    const auto mustLand = [&](const Id &id) { return previewed(id) && preview->inFlight; };
    // A deque keeps references to earlier needs valid while sailing carriers
    // append the aircraft they launch.
    std::deque<LandingNeed> needs;
    std::set<Id> airborne;
    for (const auto &[id, u] : s.units) {
        if (!isAircraft(s,u) || marked(u.turnFlags,mark::scrambled) ||
            (!movementController(s,u.owner) && !(s.isWorld() && world::alliedParticipant(s,u))))
            continue;
        const bool onMap = marked(u.gameFlags, mark::on_map) && !previewed(id);
        const bool flying = previewed(id) ? preview->inFlight : marked(u.turnFlags, mark::air_in_flight);
        if (!flying && !onMap)
            continue;
        airborne.insert(id);
        if (previewed(id)) {
            auto zones = returnZones(s, u.owner, preview->zone, preview->movement);
            if (!landsAshore(s, id, zones))
                needs.push_back({id, carrierSlots(s, u), std::move(zones)});
        } else if (!ownLandingAshore(s, u))
            needs.push_back({id, carrierSlots(s, u), ownReturnZones(s, u)});
    }
    if (needs.empty())
        return true;
    // Units holding each carrier's seats: cargo, or scramblers and defenders
    // whose return seat stays reserved.
    std::map<Id, std::vector<const UnitState *>> seated;
    for (const auto &[id, u] : s.units) {
        if (airborne.contains(id))
            continue;
        if (const auto parent = previewed(id) ? preview->carrier : u.carriedBy)
            seated[*parent].push_back(&u);
        else if (marked(u.turnFlags, mark::scrambled) && !scrambleSource(u).empty())
            seated[scrambleSource(u)].push_back(&u);
        else
            for (const auto commitment : u.commitments)
                if (commitment.base() == mark::air_defending_carrier)
                    seated[std::string(commitment.argument())].push_back(&u);
    }
    // Every carrier: one no airborne aircraft can use may still seat an aircraft
    // that a sailing carrier launches.
    std::vector<LandingDeck> decks;
    for (const auto &[cid, c] : s.units) {
        if (!has(s, c, knownUnitClasses(s).carrier))
            continue;
        LandingDeck deck{cid, c.zone};
        int fixed = 0, staying = 0;
        if (const auto found = seated.find(cid); found != seated.end())
            for (const auto *u : found->second) {
                if (u->carriedBy.value_or(Id{}) != cid && !previewed(u->id)) {
                    fixed += carrierSlots(s, *u);  // A reserved return seat.
                    continue;
                }
                if (!isAircraft(s,*u) || (u->owner!=c.owner && !(s.isWorld() && world::sharesTurn(s,u->owner,c.owner)))) {
                    fixed += carrierSlots(s, *u);  // Allied cargo stays aboard.
                    continue;
                }
                // A landing candidate stays where it lands.
                if (previewed(u->id) || !mayFlyAshore(s, *u))
                    staying += carrierSlots(s, *u);
                const int fuel = previewed(u->id) ? preview->movement : u->movementRemaining.value_or(0);
                if (!movementController(s, c.owner))
                    continue;  // It cannot sail, so its aircraft are never released.
                if (auto need = releasedNeed(s, *u, c, fuel, previewed(u->id)))
                    deck.released.push_back(std::move(*need));
            }
        const int capacity = catalogStats(s, c.type, c.damage, c.owner, c.zone).carrierCapacity.value_or(0);
        deck.stayFree = openDeck(s,c) ? capacity - fixed - staying : 0;
        deck.movedFree = capacity - fixed;
        decks.push_back(std::move(deck));
    }
    // Where each carrier could end this phase, computed once per deck.
    std::vector<std::optional<NumberSet<ZoneId>>> reach(decks.size());
    const auto endsFor = [&](std::size_t index) -> const NumberSet<ZoneId> & {
        if (!reach[index]) {
            const auto &carrier = s.units.at(decks[index].id);
            reach[index] = movementController(s, carrier.owner) ? navalEndZones(s, decks[index].id)
                                                                 : NumberSet<ZoneId>{decks[index].zone};
        }
        return *reach[index];
    };
    // The seats a need could take at all, counting every carrier move.
    const auto options = [&](const LandingNeed &need) {
        int count = 0;
        const auto &plane = s.units.at(need.unit);
        for (std::size_t index = 0; index < decks.size(); ++index)
            if (decks[index].movedFree >= need.slots && carrierEligible(s, plane, s.units.at(decks[index].id)))
                for (const auto zone : endsFor(index))
                    count += need.zones.contains(zone) && (zone!=decks[index].zone || decks[index].stayFree>=need.slots);
        return count;
    };
    // An aircraft with no possible seat, or more seats needed than all carriers
    // hold, spends the spare at once rather than after trying every other
    // assignment.
    for (auto &need : needs) {
        if ((need.options = options(need)) > 0)
            continue;
        if (mustLand(need.unit) || spare == 0)
            return false;
        --spare;
    }
    std::erase_if(needs, [](const LandingNeed &need) { return need.options == 0; });
    int needed = 0, seats = 0;
    std::vector<int> sizes;  // Seats each aircraft that may be left out needs.
    for (const auto &need : needs) {
        needed += need.slots;
        if (!mustLand(need.unit))
            sizes.push_back(need.slots);
    }
    for (const auto &deck : decks)
        if (std::any_of(needs.begin(), needs.end(), [&](const LandingNeed &need) {
                return carrierEligible(s, s.units.at(need.unit), s.units.at(deck.id));
            }))
            seats += std::max(0, deck.movedFree);
    std::sort(sizes.rbegin(), sizes.rend());
    std::size_t dropped = 0;
    while (needed > seats) {
        if (dropped == sizes.size() || static_cast<int>(dropped) == spare)
            return false;
        needed -= sizes[dropped++];
    }
    std::sort(needs.begin(), needs.end(), [](const LandingNeed &a, const LandingNeed &b) {
        return std::tie(a.options, b.slots, a.unit) < std::tie(b.options, a.slots, b.unit);
    });
    // Seats where the carriers are first: the usual case moves no ship.
    std::function<bool(std::size_t, bool, int)> place = [&](std::size_t index, bool sailing, int left) -> bool {
        if (index == needs.size())
            return true;
        const auto &need = needs[index];  // Stable: later needs are appended behind it.
        const auto &plane = s.units.at(need.unit);
        for (std::size_t deckIndex = 0; deckIndex < decks.size(); ++deckIndex) {
            auto &deck = decks[deckIndex];
            const auto &carrier = s.units.at(deck.id);
            if (!carrierEligible(s, plane, carrier))
                continue;
            std::vector<ZoneId> ends;
            if (deck.end) {
                if (need.zones.contains(*deck.end))
                    ends.push_back(*deck.end);
            } else {
                if (need.zones.contains(deck.zone))
                    ends.push_back(deck.zone);
                if (sailing)
                    for (const auto zone : endsFor(deckIndex))
                        if (zone != deck.zone && need.zones.contains(zone))
                            ends.push_back(zone);
            }
            for (const auto end : ends) {
                const bool sails = end != deck.zone;
                if (deck.used + need.slots > (sails ? deck.movedFree : deck.stayFree))
                    continue;
                const bool fresh = !deck.end;
                const auto count = needs.size();
                deck.end = end;
                deck.used += need.slots;
                if (fresh && sails)
                    needs.insert(needs.end(), deck.released.begin(), deck.released.end());
                if (place(index + 1, sailing, left))
                    return true;
                needs.resize(count);
                deck.used -= need.slots;
                if (fresh)
                    deck.end.reset();
            }
        }
        // Failing every seat, the plan may still leave this aircraft out.
        return left > 0 && !mustLand(need.unit) && place(index + 1, sailing, left - 1);
    };
    return place(0, false, spare) || place(0, true, spare);
}
bool reachablePlan(const State &s, int spare = 0, const LandingPreview *preview = nullptr) {
    const PositionScope scope(s);
    if (preview || spare > 0)
        return solveReachablePlan(s, preview, spare);
    return positionFacts(s)->remember(PositionFacts::Fact::AirLandingReachable, {}, {},
                                      [&] { return solveReachablePlan(s, nullptr, 0); });
}
// Airborne aircraft of the moving side that no plan lands: none unless dice or
// another nation's turn left some without a landing.
int reachableShortfall(const State &s) {
    const PositionScope scope(s);
    return positionFacts(s)->number(PositionFacts::Fact::AirLandingShortfall, {}, [&] {
        int lost = 0;
        while (!reachablePlan(s, lost))
            ++lost;
        return lost;
    });
}
LandingPreview flightPreview(const State &s, const Id &id, const std::vector<ZoneId> &path) {
    const auto &u = s.units.at(id);
    const int left=u.movementRemaining.value_or(0)-static_cast<int>(path.size())+1;
    return {id,path.back(),left+(path.size()>1?world::surpriseFlight(s,u,path.back()):0),true,std::nullopt};
}
// A landing must leave no more aircraft without one than before.
bool landingKeepsReachablePlan(const State &s, const Id &id, const Id &destination) {
    const PositionScope scope(s);
    const auto &u = s.units.at(id);
    const bool carrier = s.units.contains(destination);
    const ZoneId zone = carrier ? s.units.at(destination).zone : zoneNumber(s, destination);
    // The fuel left after the landing flight, should its carrier later sail and
    // leave it in the air. Ending a patrol spends all of it.
    int fuel = 0;
    if (!marked(u.gameFlags, mark::on_map)) {
        const auto paths = flightPaths(s, id, false);
        const auto found = paths.find(zone);
        fuel = u.movementRemaining.value_or(0) - (found == paths.end() ? 0 : static_cast<int>(found->second.size()) - 1);
    }
    const LandingPreview preview{id, zone, fuel, false, carrier ? std::optional<Id>(destination) : std::nullopt};
    return reachablePlan(s, reachableShortfall(s), &preview);
}
// A flight must leave its own aircraft a landing, and no more aircraft without
// one than before.
bool flightKeepsLanding(const State& s,const Id& id,const std::vector<ZoneId>& path,bool attack=true) {
    if (path.empty())
        return false;
    const PositionScope scope(s);
    auto preview=flightPreview(s,id,path);
    if (!attack && path.size()>1) preview.movement-=world::surpriseFlight(s,s.units.at(id),path.back());
    return reachablePlan(s, reachableShortfall(s), &preview);
}
// Whether the owner may give up an airborne aircraft. Where some aircraft must
// be lost, their owner chooses which: any whose loss leaves the rest a plan
// that loses no more. One with no spot in reach as things stand may also be
// given up, except an attacker in Combat Movement, whose carriers may still come.
bool mayBeGivenUp(const State &s, const UnitState &u) {
    if ((s.clock.phase != Phase::CombatMovement || !u.commitments.contains(mark::air_combat)) &&
        airLandingSpots(s, u.id).empty())
        return true;
    const PositionScope scope(s);
    const int shortfall = reachableShortfall(s);
    if (shortfall == 0)
        return false;
    // It holds no seat when it can land ashore, so losing it lands no other aircraft.
    if (ownLandingAshore(s, u))
        return false;
    const LandingPreview gone{u.id, u.zone, 0, false, std::nullopt};  // Neither airborne nor seated.
    return reachablePlan(s, shortfall - 1, &gone);
}
} // namespace
bool airLandingPlanReachable(const State &s) {
    return reachablePlan(s);
}
bool canRecoverAttacker(const State &s,const UnitState &carrier,ZoneId destination) {
    const PositionScope scope(s);
    const int capacity=catalogStats(s,carrier.type,carrier.damage,carrier.owner,destination).carrierCapacity.value_or(0);
    if (!capacity) return false;
    for (const auto &[id,u]:s.units) {
        if (!marked(u.turnFlags,mark::air_in_flight) || !u.commitments.contains(mark::air_combat) ||
            !carrierEligible(s,u,carrier) || carrierSlots(s,u)>capacity) continue;
        if (ownReturnZones(s,u).contains(destination)) return true;
    }
    return false;
}
int airLandingShortfall(const State &s) {
    return reachableShortfall(s);
}
bool airLandingPlanReachableWithin(const State &s, int shortfall) {
    return reachablePlan(s, shortfall);
}
bool airLandingsKept(const State &before, const State &after) {
    if (reachablePlan(after))
        return true;  // The usual case, at the cost of the complete-plan check alone.
    const int shortfall = reachableShortfall(before);
    return shortfall > 0 && reachablePlan(after, shortfall);
}
bool airFlightKeepsLandings(const State &s, const Id &unit, const std::vector<ZoneId> &path) {
    return flightKeepsLanding(s, unit, path);
}
bool movingSideAirborne(const State &s) {
    return std::any_of(s.units.begin(), s.units.end(), [&](const auto &entry) { return ownAirborne(s, entry.second); });
}
std::vector<Id> airLandingSpots(const State &s, const Id &id) {
    const PositionScope scope(s);
    std::vector<Id> out;
    if (!s.units.contains(id))
        return out;
    auto paths = flightPaths(
        s, id, false,
        marked(s.units.at(id).gameFlags, mark::on_map) ? flag(s.units.at(id).gameFlags, mark::map_range) : -1);
    for (const auto &[zone, path] : paths)
        if (airLandingAvailable(s, id, zone))
            out.push_back(zoneName(s, zone));
    for (const auto &[carrier, c] : s.units)
        if (paths.contains(c.zone) && airLandingAvailable(s, id, carrier))
            out.push_back(carrier);
    return out;
}
std::vector<Id> strandedAircraft(const State &s) {
    std::vector<Id> remaining, stranded;
    for (const auto &[id, u] : s.units)
        if (ownAirborne(s, u))
            remaining.push_back(id);
    // Leaving out the latest aircraft whose loss still lets the rest land, but
    // for the losses yet to choose, loses exactly the standing shortfall.
    int spare = standingShortfall(s);
    for (auto i = remaining.size(); spare > 0 && i-- > 0;) {
        auto rest = remaining;
        rest.erase(rest.begin() + static_cast<std::ptrdiff_t>(i));
        // landingPlan reads an empty list as every airborne aircraft.
        if (rest.empty() || landingPlan(s, rest, spare - 1)) {
            stranded.push_back(remaining[i]);
            remaining = std::move(rest);
            --spare;
        }
    }
    std::reverse(stranded.begin(), stranded.end());
    return stranded;
}
void eliminateStrandedAircraft(State &s) {
    for (const auto &id : strandedAircraft(s)) {
        eraseAirUnit(s, id);
        ++s.flags[mark::stranded_aircraft_lost];
    }
}
void enforcePatrolLandingAvailability(State &s) {
    std::vector<Id> stranded;
    for (const auto &[id, u] : s.units)
        if (isAircraft(s, u) && marked(u.gameFlags, mark::on_map) && airLandingSpots(s, id).empty())
            stranded.push_back(id);
    for (const auto &id : stranded)
        eraseAirUnit(s, id);
}

void beginAirDefence(State &s, const Id &id) {
    auto &b = s.battles.at(id);
    for (const auto &unit : b.attackers)
        if (s.units.contains(unit) && isAircraft(s, s.units.at(unit))) {
            stamp(s, s.units.at(unit));
            s.units.at(unit).commitments.insert(MarkKey(mark::air_battle, b.id));
        }
    if (marked(b.flags, mark::attrition)) {
        put(b, "air_defence_ready", V(true));
        return;
    }
    continueDefence(s, b);
}
void prepareLandAirborneDrop(State &s, const Id &id) {
    auto &b = s.battles.at(id);
    A queue;
    auto participants = b.attackers;
    for (const auto &x : participants)
        if (s.units.contains(x) && isAircraft(s, s.units.at(x)) && !s.units.at(x).cargo.empty()) {
            auto cargo = s.units.at(x).cargo;
            for (const auto &c : cargo)
                if (s.units.contains(c))
                    detachCargo(s, x, c, b.zone);
            b.attackers.erase(std::remove(b.attackers.begin(), b.attackers.end(), x), b.attackers.end());
            queue.emplace_back(x);
        }
    put(b, "air_landing_queue", V(queue));
    put(b, "air_after_landing", V(std::string("drop")));
    queueLandings(s, b);
}
void finishAirCombat(State &s, const Id &id) {
    auto &b = s.battles.at(id);
    A queue;
    const bool turnBack=s.isWorld() && b.data.find("air_screening_continuing") &&
        world::option(s,"mixed_screen").asString()=="together" && failedNavalScreen(s,b);
    for (const auto &entry : array(b, "air_screening_continuing")) {
        const auto unit = entry.asString();
        if (!s.units.contains(unit)) continue;
        auto &u = s.units.at(unit);
        u.turnFlags.erase(mark::air_screening_wait);
        if (turnBack || enemyFighter(s, u.owner, b.zone)) {
            stamp(s, u);
            queue.emplace_back(unit);
        } else {
            u.turnFlags[mark::air_screening_ready] = 1;
        }
    }
    put(b, "air_screening_continuing", V(A{}));
    for (const auto &unit : b.attackers)
        if (s.units.contains(unit) && isAircraft(s, s.units.at(unit)) &&
            !marked(s.units.at(unit).turnFlags, mark::blitz_eligible))
            queue.emplace_back(unit);
    for (const auto &[unit, x] : object(b, "exited_aircraft"))
        if (s.units.contains(unit))
            queue.emplace_back(unit);
    put(b, "air_landing_queue", V(queue));
    put(b, "air_after_landing", V(std::string("finish")));
    queueLandings(s, b);
}
void returnCarpetBombers(State &s, const Id &id, const std::vector<Id> &bombers) {
    require(!s.chance && s.decisions.empty(), "Carpet return cannot replace pending decisions");
    auto &battle = s.battles.at(id);
    A queue;
    for (const auto &unit : bombers)
        if (s.units.contains(unit)) {
            require(has(s,s.units.at(unit),knownUnitClasses(s).strategic_bomber), "Carpet return requires a strategic bomber");
            queue.emplace_back(unit);
        }
    put(battle, "air_landing_queue", V(std::move(queue)));
    put(battle, "air_after_landing", V(std::string("carpet_round_end")));
    queueLandings(s, battle);
}
void applyFacilityBombDamage(State &s, const Id &id, int damage) {
    require(damage >= 0, "Negative bombing damage");
    auto &f = s.facilities.at(id);
    const int previousDamage=f.damage;
    const auto &type = s.definition->catalog->facility(f.type);
    require(f.type != knownFacilityTypes(s).fortification && f.type != knownFacilityTypes(s).coastal_artillery, "Unbombable facility");
    auto owner = s.territories.at(f.zone).possessor;
    if (owner && hasTechnology(s, *owner, knownTechnologies(s).improved_construction)) {
        int allowance = f.type == knownFacilityTypes(s).minor_factory    ? 1
                        : f.type == knownFacilityTypes(s).medium_factory ? 3
                        : f.type == knownFacilityTypes(s).major_factory  ? 5
                                                     : 0;
        const auto key = MarkKey(mark::bombing_reduction, id);
        auto &ledger = s.nations.at(*owner).turnFlags;
        const auto turnKey = MarkKey(mark::bombing_reduction_turn, id);
        int used =
            flag(ledger, turnKey) == static_cast<int>(s.clock.playerTurnSerial + 1) ? flag(ledger, key) : 0;
        ledger[turnKey] = static_cast<int>(s.clock.playerTurnSerial + 1);
        int reduction = std::min(damage, std::max(0, allowance - used));
        damage -= reduction;
        s.nations.at(*owner).turnFlags[key] = used + reduction;
    }
    int max = flag(f.flags, mark::captured_max_damage);
    if (!max)
        max = type.maxDamage.value_or(f.damage + damage);
    f.damage = std::min(max, f.damage + damage);
    if (damage)
        s.flags[MarkKey(mark::logistics_damaged_turn, id)] = static_cast<int>(s.clock.playerTurnSerial + 1);
    if (previousDamage==0 && f.damage>0) queueDamagedPortEvacuation(s,id);
}
void applyCityBombDamage(State &s, ZoneId zone, int damage) {
    require(city(s, zone) && damage >= 0, "Invalid city bombing");
    auto &t = s.territories.at(zone);
    if (marked(t.flags, mark::city_destroyed))
        return;
    if (t.possessor && hasTechnology(s, *t.possessor, knownTechnologies(s).improved_construction)) {
        auto &ledger = s.nations.at(*t.possessor).turnFlags;
        const auto key = MarkKey(mark::city_bombing_reduction, zoneName(s, zone)), turnKey = MarkKey(mark::city_bombing_reduction_turn, zoneName(s, zone));
        int used =
            flag(ledger, turnKey) == static_cast<int>(s.clock.playerTurnSerial + 1) ? flag(ledger, key) : 0;
        int reduction = std::min(damage, std::max(0, 5 - used));
        damage -= reduction;
        ledger[key] = used + reduction;
        ledger[turnKey] = static_cast<int>(s.clock.playerTurnSerial + 1);
    }
    int max = 45;
    if (s.isWorld() && world::option(s,"city_limit").asString()=="victory") {
        if (node(s,zone).require("is_victory_city").asBool()) max=60;
    } else {
        for (const auto &[nation,capital]:s.politics.capitals)
            if (capital==zone && s.nations.at(nation).powerStatus=="major") max=60;
    }
    t.flags[mark::city_damage] = std::min(max, flag(t.flags, mark::city_damage) + damage);
    t.flags[mark::city_ipp_lost] = std::max(flag(t.flags, mark::city_ipp_lost), t.flags[mark::city_damage] / 20);
    if (t.flags[mark::city_damage] == max)
        t.flags[mark::city_destroyed] = 1;
    refreshPoliticalState(s);
}
void applyRailBombDamage(State &s, ZoneId zone, ZoneId other, int damage) {
    require(damage >= 0, "Negative railroad damage");
    bool found = false;
    int cap = 1;
    // Border terrain describes entry into the adjacent zone. Read the bombed side.
    const auto from=s.isWorld()?other:zone, to=s.isWorld()?zone:other;
    for (const auto &edge : node(s, from).require("neighbors").asArray())
        if (edge.require("neighbor_id").asString() == zoneName(s, to)) {
            if (const auto *t = edge.find("border_terrain")) {
                auto harsh = [&](const V &v) {
                    return v.isString() && v.asString() != "normal" && v.asString() != "river";
                };
                if (harsh(*t) ||
                    (t->isArray() && std::any_of(t->asArray().begin(), t->asArray().end(), harsh)))
                    cap = 2;
            }
        }
    for (auto &[id, r] : s.rails)
        if ((r.endpointA == zone && r.endpointB == other) || (r.endpointB == zone && r.endpointA == other)) {
            r.damageByEndpoint[zone] = std::min(cap, r.damageByEndpoint[zone] + damage);
            s.flags[MarkKey(mark::logistics_damaged_turn, id)] = static_cast<int>(s.clock.playerTurnSerial + 1);
            found = true;
        }
    require(found, "No railroad on selected border");
}

namespace {
// Whether aircraft `u` may load land unit `c` standing in `zone`: airborne
// infantry for an airborne assault in Combat Movement (RB 9.3.2), other cargo
// in Noncombat Movement (RB 11.3.1).
bool loadsAt(const State &s, const UnitState &u, ZoneId zone, bool combat, const UnitState &c) {
    if (c.zone != zone || c.carriedBy || !has(s, c, knownUnitClasses(s).land) ||
        (u.owner!=c.owner && !(s.isWorld() && world::alliedLoad(s,u,c))) || !c.route.empty() ||
        marked(c.turnFlags, mark::placed_this_turn) || marked(c.turnFlags, mark::air_transport_unloaded) ||
        marked(c.turnFlags, mark::naval_unloaded) || c.commitments.contains(mark::transport_unloaded) ||
        c.commitments.contains(mark::attrition) || c.commitments.contains(mark::combat) ||
        c.commitments.contains(mark::combat_move) || !militiaAllowedIn(s, c, zone))
        return false;
    const int cap = u.type == knownUnitTypes(s).heavy_air_transport && combat ? 2 : 1;
    if (static_cast<int>(u.cargo.size()) >= cap)
        return false;
    return combat ? (c.type == knownUnitTypes(s).airborne_infantry || c.type == knownUnitTypes(s).elite_airborne_infantry)
                  : transport(s, u) && airCargoTypeFits(s, u, c.type);
}
// Militia start and end every move in their Home Country (RB): militia aboard
// may be carried only to a land zone there where they could step off.
bool militiaCanAlight(const State &s, const UnitState &u, ZoneId zone) {
    return std::all_of(u.cargo.begin(), u.cargo.end(), [&](const Id &cargo) {
        const auto &c = s.units.at(cargo);
        return c.type != knownUnitTypes(s).militia ||
               (land(s, zone) && militiaAllowedIn(s, c, zone) && enterableThisTurn(s, c.owner, zone, true) &&
                s.territories.at(zone).possessor && friendly(s, c.owner, *s.territories.at(zone).possessor));
    });
}
// RB 9.1 leaves Combat Movement to moves that start a combat. A flight that
// stops short of one is allowed only for an air transport or strategic bomber
// picking up airborne infantry on its way to an airborne assault (RB 9.3.2).
bool collectsAirborne(const State &s, const UnitState &u, ZoneId zone) {
    if (!(transport(s, u) || has(s, u, knownUnitClasses(s).strategic_bomber)) || !land(s, zone))
        return false;
    return std::any_of(s.units.begin(), s.units.end(),
                       [&](const auto &entry) { return loadsAt(s, u, zone, true, entry.second); });
}
} // namespace

AirRules::AirRules(std::shared_ptr<const Rules> gameplay) : gameplay_(std::move(gameplay)) {}
Id AirRules::id() const {
    return "gw36_v43_air" + (gameplay_ ? "+" + gameplay_->id() : "");
}
std::vector<Action> AirRules::interrupts(const State &s) const {
    return gameplay_ ? gameplay_->interrupts(s) : std::vector<Action>{};
}
namespace {
// An aircraft's orders to attack a land zone, or to support its nation's attack
// there, along a flight that keeps it a landing.
void landZoneOrders(const State &s, const Id &id, ZoneId zone, const std::vector<ZoneId> &path, bool partnerAttacked,
                    std::vector<Action> &out) {
    const auto &u = s.units.at(id);
    if (u.type == knownUnitTypes(s).seaplane || transport(s, u) ||
        (has(s, u, knownUnitClasses(s).strategic_bomber) &&
         !hasTechnology(s, u.owner, knownTechnologies(s).heavy_strategic_bombers)))
        return;
    // A declared landing is not yet a land battle: aircraft may still start
    // one, which the landing joins as it comes ashore (beginAssaultLand), so
    // they attack with an amphibious assault whichever is declared first
    // (RB 10.8.3, pages 70-71; Q-029).
    // An attrition attack is Advanced Artillery's alone, apart from any other
    // combat in the zone (RB 10.5.3, page 65).
    const auto own = [&](const BattleState &b) {
        return b.zone == zone && (b.attacker == u.owner ||
               (s.isWorld() && world::jointFront(s,b.attacker,u.owner,zone))) && !marked(b.flags, mark::air_mission) &&
               !marked(b.flags, mark::attrition) && !marked(b.flags, mark::finished);
    };
    if (!partnerAttacked && std::none_of(s.battles.begin(), s.battles.end(), [&](const auto &entry) {
            return own(entry.second) && !marked(entry.second.flags, mark::amphibious_preparation);
        }))
        out.push_back(action(s, s.currentNation(), "air_ground_attack", {{"unit", V(id)}, {"path", V(zoneIds(s, path))}}));
    // An aircraft supports only its own nation's battle: a controlled Minor
    // Power and its controller never attack together (RCL-024).
    for (const auto &[bid, b] : s.battles)
        if (own(b) && b.stage == "awaiting_combat_rules")
            out.push_back(action(s, s.currentNation(), "air_support",
                                 {{"unit", V(id)}, {"path", V(zoneIds(s, path))}, {"battle", V(bid)}}));
}
} // namespace
bool flightLandsAshore(const State &s, const Id &unit, const std::vector<ZoneId> &path) {
    const auto after = flightPreview(s, unit, path);
    return landsAshore(s, unit, returnZones(s, s.units.at(unit).owner, after.zone, after.movement));
}
std::vector<Action> airAttackOrders(const State &s, NationId nation, ZoneId zone) {
    std::vector<Action> out;
    if (s.clock.phase != Phase::CombatMovement || !movementController(s, nation) || !s.territories.contains(zone))
        return out;
    const auto owner = s.territories.at(zone).possessor;
    if (!owner || !hostile(s, nation, *owner))
        return out;
    const PositionScope scope(s);
    const bool partnerAttacked = landAttackedByPartner(s, nation, zone);
    std::map<std::pair<ZoneId, int>, std::optional<std::vector<ZoneId>>> flights;  // By start and reach.
    for (const auto &[id, u] : s.units) {
        // The aircraft whose flights AirRules::actions lists in Combat Movement.
        if (u.owner != nation || !isAircraft(s, u) ||
            (u.carriedBy && !has(s, s.units.at(*u.carriedBy), knownUnitClasses(s).carrier)) ||
            marked(u.turnFlags, mark::air_screening_wait) || marked(u.gameFlags, mark::on_map) ||
            ((used(s, u) || u.commitments.contains(mark::air_combat)) && !marked(u.turnFlags, mark::air_screening_ready)))
            continue;
        auto [flight,fresh]=flights.try_emplace({u.zone,u.movementRemaining.value_or(0)+world::surpriseFlight(s,u,zone)});
        if (fresh) {
            const auto paths = flightPaths(s, id, true);
            if (const auto found = paths.find(zone); found != paths.end())
                flight->second = found->second;
        }
        if (flight->second && flightKeepsLanding(s, id, *flight->second))
            landZoneOrders(s, id, zone, *flight->second, partnerAttacked, out);
    }
    return out;
}
std::vector<Action> AirRules::actions(const State &s) const {
    auto out = gameplay_ ? gameplay_->actions(s) : std::vector<Action>{};
    if (s.chance || !s.decisions.empty())
        return out;
    if (s.clock.phase == Phase::Combat) {
        for (const auto &[id,b]:s.battles)
            if (marked(b.flags,mark::air_waiting_port_evacuation)) {
                out.push_back(action(s,s.currentNation(),"air_resume_bombing",{{"battle",V(id)}}));
                return out;
            }
        bool busy = false;
        for (const auto &[id, b] : s.battles)
            if (b.stage != "awaiting_combat_rules" && b.stage != "air_declared" && b.stage != "naval_declared" &&
                b.stage != "amphibious_declared" &&
                !marked(b.flags, mark::finished))
                busy = true;
        if (busy)
            return out;
        for (const auto &[id, b] : s.battles)
            if (marked(b.flags, mark::air_mission) && b.stage == "air_declared")
                out.push_back(action(s,s.currentNation(),recallMission(s,b)?"air_recall_mission":"air_begin_bombing",
                                     {{"battle",V(id)}}));
        for (const auto &[id, u] : s.units)
            if (isAircraft(s, u) && movementController(s, u.owner) && marked(u.turnFlags, mark::blitz_eligible) &&
                (fighter(s, u) || u.type == knownUnitTypes(s).tactical_bomber) && u.movementRemaining.value_or(0) > 0) {
                for (const auto &zone : neighbors(s, u.zone))
                    if (s.territories.contains(zone) && blitzPairValid(s, u, u.zone, zone) &&
                        !friendlyLand(s, u.owner, zone) && !landAttackedByPartner(s, u.owner, zone)) {
                        std::vector<ZoneId> path{u.zone, zone};
                        if (!validateFlight(s, id, path, true, true).allowed)
                            continue;
                        if (flightKeepsLanding(s, id, path))
                            out.push_back(action(s, s.currentNation(), "air_blitz",
                                                 {{"unit", V(id)}, {"path", V(zoneIds(s, path))}}));
                    }
            }
        if (std::none_of(s.units.begin(), s.units.end(), [&](const auto &entry) {
            return movementController(s, entry.second.owner) && marked(entry.second.turnFlags, mark::air_screening_ready);
        })) return out;
    }
    if (s.clock.phase != Phase::CombatMovement && s.clock.phase != Phase::NonCombatMovement &&
        s.clock.phase != Phase::Combat)
        return out;
    const bool combat = s.clock.phase != Phase::NonCombatMovement;
    if (s.clock.phase == Phase::CombatMovement)
        for (const auto &[id, u] : s.units)
            if ((s.isWorld() ? s.definition->catalog->unit(u.type).abilities.contains("advanced_artillery_bombing") :
                 u.type == knownUnitTypes(s).advanced_artillery || u.type == knownUnitTypes(s).advanced_self_propelled_artillery) &&
                movementController(s, u.owner) && !u.carriedBy && u.route.empty() &&
                !marked(u.turnFlags, mark::placed_this_turn) && !u.commitments.contains(mark::attrition) &&
                !u.commitments.contains(mark::combat_move) && !u.commitments.contains(mark::combat) &&
                s.turnStart.units.contains(id) && s.turnStart.units.at(id).second == u.zone)
                for (const auto &zone : neighbors(s, u.zone))
                    if (s.territories.contains(zone) && passableLandBorder(s, u.zone, zone) &&
                        s.territories.at(zone).possessor && hostile(s, u.owner, *s.territories.at(zone).possessor) &&
                        (!s.isWorld() || world::canEnter(s,u.owner,zone,true)) && !targets(s, zone, "city").empty())
                        out.push_back(action(s, s.currentNation(), "air_artillery_city_bomb",
                                             {{"unit", V(id)}, {"zone", V(zoneName(s, zone))}}));
    if (!combat)
        for (const auto &[tid, t] : s.units)
            if (transport(s,t) && t.owner!=s.currentNation() &&
                !(s.isWorld() && world::sharesTurn(s,t.owner,s.currentNation())) &&
                politicallyFriendly(s, s.currentNation(), t.owner))
                for (const auto &[cid, c] : s.units)
                    if (c.owner == s.currentNation() && has(s, c, knownUnitClasses(s).land)) {
                        if (c.carriedBy == tid && enterableThisTurn(s, c.owner, t.zone, true) &&
                            flag(c.gameFlags, mark::air_allied_loaded_turn) !=
                                static_cast<int>(s.clock.playerTurnSerial + 1) &&
                            land(s, t.zone) && s.territories.at(t.zone).possessor &&
                            friendly(s, c.owner, *s.territories.at(t.zone).possessor))
                            out.push_back(action(s, s.currentNation(), "air_allied_unload",
                                                 {{"unit", V(tid)}, {"cargo", V(cid)}}));
                        if (!c.carriedBy && c.zone == t.zone && c.route.empty() &&
                            !marked(c.turnFlags, mark::placed_this_turn) && !marked(c.turnFlags, mark::air_transport_unloaded) &&
                            !marked(c.turnFlags,mark::naval_unloaded) && !c.commitments.contains(mark::transport_unloaded) &&
                            !c.commitments.contains(mark::attrition) && !c.commitments.contains(mark::combat) &&
                            !c.commitments.contains(mark::combat_move) && t.cargo.empty() &&
                            // Militia must land again this turn, which an allied load forbids.
                            c.type != knownUnitTypes(s).militia && airCargoTypeFits(s, t, c.type))
                            out.push_back(action(s, s.currentNation(), "air_allied_load",
                                                 {{"unit", V(tid)}, {"cargo", V(cid)}}));
                    }
    if (s.clock.phase == Phase::CombatMovement)
        for (const auto &[id, u] : s.units)
            if (u.type == knownUnitTypes(s).strategic_rocket && movementController(s, u.owner) && !u.carriedBy && u.route.empty() &&
                u.commitments.empty() && !marked(u.turnFlags, mark::placed_this_turn))
                for (const auto &[zone, path] : flightPaths(s, id, true, 3, true)) {
                    auto owner =
                        s.territories.contains(zone) ? s.territories.at(zone).possessor : std::nullopt;
                    if (!owner || !hostile(s, u.owner, *owner))
                        continue;
                    for (const auto &kind : {"city", "facility", "construction", "rail"})
                        for (const auto &target : targets(s, zone, kind))
                            out.push_back(action(s, s.currentNation(), "air_rocket_attack",
                                                 {{"unit", V(id)},
                                                  {"zone", V(zoneName(s, zone))},
                                                  {"kind", V(std::string(kind))},
                                                  {"target", V(target)}}));
                }

    for (const auto &[id, u] : s.units)
        if (isAircraft(s,u) && (movementController(s,u.owner) || (s.isWorld() && s.clock.phase==Phase::CombatMovement &&
            world::alliedParticipant(s,u))) &&
            (!u.carriedBy || has(s,s.units.at(*u.carriedBy),knownUnitClasses(s).carrier))) {
            if (s.clock.phase == Phase::Combat && !marked(u.turnFlags, mark::air_screening_ready)) continue;
            // An aircraft still flying that some loss must include may be given up:
            // attackers and continuing (screening) aircraft too, and in Combat a
            // screened aircraft left without a landing. In Combat Movement this also
            // ends a flight that relied on a Carrier that never came.
            if (marked(u.turnFlags, mark::air_in_flight) && mayBeGivenUp(s, u))
                out.push_back(action(s, s.currentNation(), "air_failed_landing", {{"unit", V(id)}}));
            if (marked(u.turnFlags, mark::air_screening_wait)) continue;
            if (marked(u.gameFlags, mark::on_map)) {
                int range = flag(u.gameFlags, mark::map_range);
                auto paths = flightPaths(s, id, false, range);
                for (const auto &destination : airLandingSpots(s, id)) {
                    auto zone = s.units.contains(destination) ? s.units.at(destination).zone : zoneNumber(s, destination);
                    if (!combat && paths.contains(zone) && preservesLandingPlan(s, id, destination))
                        out.push_back(action(s, s.currentNation(), "air_end_patrol",
                                             {{"unit", V(id)},
                                              {"path", V(zoneIds(s, paths.at(zone)))},
                                              {"destination", V(destination)}}));
                }
                if (mayBeGivenUp(s, u))
                    out.push_back(action(s, s.currentNation(), "air_failed_landing", {{"unit", V(id)}}));
                continue;
            }
            if (combat && (used(s, u) || u.commitments.contains(mark::air_combat)) &&
                !marked(u.turnFlags, mark::air_screening_ready))
                continue;
            if (!combat && used(s, u) && !marked(u.turnFlags, mark::air_in_flight))
                continue;
            if (!combat && transport(s, u) && u.cargo.size() > 1) {
                if (land(s, u.zone) && enterableThisTurn(s, u.owner, u.zone, true))
                    for (const auto &cargo : u.cargo)
                        if ((s.units.at(cargo).owner==u.owner || (s.isWorld() && world::sharesTurn(s,s.units.at(cargo).owner,u.owner))) &&
                            militiaAllowedIn(s,s.units.at(cargo),u.zone))
                            out.push_back(action(s, s.currentNation(), "air_unload",
                                                 {{"unit", V(id)}, {"cargo", V(cargo)}}));
                continue;
            }
            // RB 11.1: Noncombat Movement is for units that did not move in Combat
            // Movement. An aircraft that flew then only lands, once its carrier has
            // sailed and left it in the air, and may still unload where it stands.
            const bool landingOnly = noncombatBarred(s, u);
            const bool grounded = landingOnly && !marked(u.turnFlags, mark::air_in_flight);
            // A patrol is the aircraft's whole combat move, into a sea zone within MAP
            // range of the land zone or Carrier it takes off from (RB 9.3.1).
            const bool takesOff = s.clock.phase == Phase::CombatMovement && u.route.empty() &&
                                  !marked(u.turnFlags, mark::air_in_flight);
            std::optional<int> patrolLimit;  // Fixed for this aircraft; read only when needed.
            const auto patrolReach = [&] {
                if (!patrolLimit) patrolLimit = patrolRange(s, u);
                return *patrolLimit;
            };
            auto paths = grounded ? std::map<ZoneId, std::vector<ZoneId>>{} : flightPaths(s, id, combat);
            for (const auto &[zone, path] : paths) {
                const bool stopover = s.clock.phase != Phase::CombatMovement || collectsAirborne(s, u, zone);
                if (!landingOnly && stopover && path.size() > 1 &&
                    validateFlight(s, id, path, combat, false).allowed &&
                    flightKeepsLanding(s,id,path,false) && militiaCanAlight(s, u, zone) &&
                    (!combat || !enemyFighter(s, u.owner, zone)))
                    out.push_back(
                        action(s, s.currentNation(), "air_fly", {{"unit", V(id)}, {"path", V(zoneIds(s, path))}}));
                if (!combat || marked(u.turnFlags, mark::air_in_flight)) {
                    if (landingChangesState(s, u, zone) && airLandingAvailable(s, id, zone) &&
                        militiaCanAlight(s, u, zone) && preservesLandingPlan(s, id, zoneName(s, zone)))
                        out.push_back(action(s, s.currentNation(), "air_land_noncombat",
                                             {{"unit", V(id)}, {"destination", V(zoneName(s, zone))}}));
                    if (!combat)
                        continue;
                }
                if (takesOff && !land(s, zone) && static_cast<int>(path.size()) - 1 <= patrolReach() &&
                    patrolReach() > 0) {
                    State patrol = s.clone();
                    moveFlight(patrol, id, path);
                    patrol.units.at(id).movementRemaining = patrolReach();
                    if (!airLandingSpots(patrol, id).empty() && airLandingsKept(s, patrol))
                        out.push_back(action(
                            s, s.currentNation(), "air_start_patrol",
                            {{"unit", V(id)}, {"path", V(zoneIds(s, path))}, {"range", num(patrolReach())}}));
                }
                if (combat && enemyFighter(s, u.owner, zone) &&
                    validateFlight(s, id, path, true, true).allowed)
                    for (const auto &[bid, b] : s.battles)
                        if (b.zone == zone && b.attacker == u.owner && !marked(b.flags, mark::air_mission) &&
                            !marked(b.flags, mark::attrition) && !marked(b.flags, mark::finished) &&
                            (b.stage == "awaiting_combat_rules" || b.stage == "naval_declared")) {
                            if (flightKeepsLanding(s, id, path))
                                out.push_back(action(s, s.currentNation(), "air_screen_continue",
                                    {{"unit", V(id)}, {"path", V(zoneIds(s, path))}, {"battle", V(bid)}}));
                        }
                const auto owner =
                    s.territories.contains(zone) ? s.territories.at(zone).possessor : std::nullopt;
                if (airborneEntry(s,u,zone) && flightKeepsLanding(s,id,path)) {
                    out.push_back(action(s,s.currentNation(),"air_assault",{{"unit",id},{"path",zoneIds(s,path)}}));
                    continue;
                }
                if (!owner || !hostile(s, u.owner, *owner) || !flightKeepsLanding(s, id, path))
                    continue;
                if (bomber(s, u)) {
                    for (const auto &kind : {"facility", "construction", "city", "rail"})
                        for (const auto &target : targets(s, zone, kind))
                            out.push_back(action(s, s.currentNation(), "air_bomb",
                                                 {{"unit", V(id)},
                                                  {"path", V(zoneIds(s, path))},
                                                  {"kind", V(std::string(kind))},
                                                  {"target", V(target)}}));
                }
                if (fighter(s, u))
                    for (const auto &[bid, b] : s.battles)
                        if (b.zone == zone && b.attacker == u.owner && marked(b.flags, mark::air_mission) &&
                            !marked(b.flags, mark::rocket_mission) && !marked(b.flags, mark::artillery_city_bombing) &&
                            b.stage == "air_declared")
                            out.push_back(
                                action(s, s.currentNation(), "air_escort",
                                       {{"unit", V(id)}, {"path", V(zoneIds(s, path))}, {"battle", V(bid)}}));
                // RCL-024: no air attack on, or air drop into, a land zone that
                // another nation of this Player Turn has attacked.
                const bool partnerAttacked = landAttackedByPartner(s, u.owner, zone);
                landZoneOrders(s, id, zone, path, partnerAttacked, out);
                if (!u.commitments.contains(mark::air_screening_continued) && !u.cargo.empty() && !partnerAttacked &&
                    (!s.isWorld() || world::canEnter(s,u.owner,zone,true)) &&
                    (transport(s, u) || has(s, u, knownUnitClasses(s).strategic_bomber)) &&
                    std::all_of(u.cargo.begin(), u.cargo.end(), [&](const Id &c) {
                        const auto &cargo = s.units.at(c);
                        return (cargo.owner==u.owner || (s.isWorld() && world::alliedLoad(s,u,cargo))) &&
                               (cargo.type == knownUnitTypes(s).airborne_infantry || cargo.type == knownUnitTypes(s).elite_airborne_infantry);
                    }))
                    out.push_back(action(s, s.currentNation(), "air_assault",
                                         {{"unit", V(id)}, {"path", V(zoneIds(s, path))}}));
            }
            if (!landingOnly && (transport(s, u) || has(s, u, knownUnitClasses(s).strategic_bomber)) && land(s, u.zone))
                for (const auto &[cargo, c] : s.units)
                    if (loadsAt(s, u, u.zone, combat, c))
                        out.push_back(action(s, s.currentNation(), "air_load",
                                             {{"unit", V(id)}, {"cargo", V(cargo)}}));
            if ((!combat || marked(u.turnFlags, mark::air_in_flight)) && !grounded)
                for (const auto &destination : airLandingSpots(s, id))
                    if (s.units.contains(destination) && landingChangesState(s, u, destination) &&
                        militiaCanAlight(s, u, s.units.at(destination).zone) &&
                        preservesLandingPlan(s, id, destination))
                        out.push_back(action(s, s.currentNation(), "air_land_noncombat",
                                             {{"unit", V(id)}, {"destination", V(destination)}}));
            if (!combat && !u.cargo.empty() && land(s, u.zone) &&
                enterableThisTurn(s, u.owner, u.zone, true) && s.territories.at(u.zone).possessor &&
                friendly(s, u.owner, *s.territories.at(u.zone).possessor))
                for (const auto &cargo : u.cargo)
                    if((s.units.at(cargo).owner==u.owner || (s.isWorld() && world::sharesTurn(s,s.units.at(cargo).owner,u.owner))) &&
                       militiaAllowedIn(s,s.units.at(cargo),u.zone))
                        out.push_back(action(s, s.currentNation(), "air_unload", {{"unit", V(id)}, {"cargo", V(cargo)}}));
        }
    return out;
}
bool AirRules::phaseComplete(const State &s) const {
    // Combat Movement ends once every airborne aircraft can land as the
    // carriers stand; the owner gives up any that no plan can land.
    if (s.clock.phase == Phase::CombatMovement && !airLandingPlanAvailable(s)) return false;
    // Moves may rely on a carrier sailing to a patrol later, so Noncombat
    // Movement ends only once the mover's own patrols can land as things stand.
    if (s.clock.phase == Phase::NonCombatMovement) {
        std::vector<Id> patrols;
        for (const auto &[id, u] : s.units)
            if (ownAirborne(s, u) && marked(u.gameFlags, mark::on_map))
                patrols.push_back(id);
        if (!patrols.empty() && !airLandingPlanAvailable(s, patrols)) return false;
    }
    if (s.clock.phase == Phase::Combat)
        for (const auto &[id, u] : s.units)
            if (movementController(s, u.owner) && (marked(u.turnFlags, mark::air_screening_wait) ||
                marked(u.turnFlags, mark::air_screening_ready))) return false;
    if (s.clock.phase == Phase::CombatMovement || s.clock.phase == Phase::NonCombatMovement)
        for (const auto &[id, u] : s.units)
            if (isAircraft(s, u) && movementController(s, u.owner) && marked(u.turnFlags, mark::air_in_flight) &&
                (s.clock.phase == Phase::NonCombatMovement || !u.commitments.contains(mark::air_combat)))
                return false;
    return !gameplay_ || gameplay_->phaseComplete(s);
}
void AirRules::apply(State &s, const Action &a) const {
    if (a.kind.rfind("air_", 0) != 0) {
        require(bool(gameplay_), "Unknown air action");
        gameplay_->apply(s, a);
        return;
    }
    const auto &p = a.parameters;
    if (a.kind=="air_resume_bombing") {
        auto &b=s.battles.at(p.require("battle").asString());
        b.flags.erase(mark::air_waiting_port_evacuation);
        continueBombing(s,b);return;
    }
    if (a.kind == "air_screen_continue") {
        const auto id = p.require("unit").asString();
        const auto path = zoneNumbers(s, readIds(p.require("path")));
        require(validateFlight(s, id, path, true, true).allowed, "Invalid continuing-force flight");
        require(flightKeepsLanding(s, id, path), "Continuing aircraft have no joint return plan");
        moveFlight(s,id,path,true);
        auto &u = s.units.at(id);u.turnFlags.erase(mark::air_screening_ready);
        u.turnFlags[mark::air_screening_wait] = 1;
        u.commitments.insert(mark::air_screening_continued);u.commitments.insert(mark::air_combat);
        auto &b = s.battles.at(p.require("battle").asString());
        auto waiting = array(b, "air_screening_continuing");waiting.emplace_back(id);
        put(b, "air_screening_continuing", V(std::move(waiting)));
        return;
    }
    if (a.kind == "air_artillery_city_bomb") {
        const auto id = p.require("unit").asString();
        const auto zone = zoneNumber(s, p.require("zone").asString());
        auto &u = s.units.at(id);
        recordBombing(s,u.owner,zone,Bombardment::RemoteFire);
        u.commitments.insert(mark::attrition);u.movementRemaining = 0;
        BattleState b;
        b.id = "air_mission_" + std::to_string(++s.flags[mark::air_mission_sequence]);
        b.zone = zone;b.attacker = u.owner;b.defender = *s.territories.at(zone).possessor;
        b.attackers = {id};b.stage = "air_declared";
        b.flags[mark::air_mission] = 1;b.flags[mark::artillery_city_bombing] = 1;
        put(b, "target_kind", V(std::string("city")));put(b, "target", V(zoneName(s, zone)));
        s.battleOrder.push_back(b.id);s.battles.emplace(b.id, std::move(b));
        return;
    }
    if (a.kind == "air_failed_landing") {
        // Also an option of the landing decision after combat.
        const bool landing = a.decision.has_value();
        if (landing)
            release(s, a);
        auto id = p.require("unit").asString();
        const auto &u = s.units.at(id);
        require(ownAirborne(s, u) &&
                    (landing || s.clock.phase != Phase::Combat || marked(u.turnFlags, mark::air_screening_ready)) &&
                    mayBeGivenUp(s, u),
                "Aircraft can still land");
        eraseAirUnit(s, id);
        // A bombing mission whose last bomber is given up before combat has nothing
        // to escort: it ends, and its escorts fly on uncommitted.
        std::vector<Id> emptied;
        for (const auto &[bid, b] : s.battles)
            if (marked(b.flags, mark::air_mission) && !marked(b.flags, mark::rocket_mission) &&
                !marked(b.flags, mark::artillery_city_bombing) && b.stage == "air_declared" &&
                std::none_of(b.attackers.begin(), b.attackers.end(), [&](const Id &x) {
                    return s.units.contains(x) && bomber(s, s.units.at(x));
                }))
                emptied.push_back(bid);
        for (const auto &bid : emptied) {
            for (const auto &x : s.battles.at(bid).attackers)
                if (s.units.contains(x))
                    s.units.at(x).commitments.erase(mark::air_combat);
            eraseBattle(s, bid);
        }
        if (landing)
            queueLandings(s, s.battles.at(p.require("battle").asString()));
        return;
    }
    if (a.kind == "air_start_patrol") {
        auto id = p.require("unit").asString();
        moveFlight(s, id, zoneNumbers(s, readIds(p.require("path"))));
        auto &u = s.units.at(id);
        u.gameFlags[mark::on_map] = 1;
        u.gameFlags[mark::map_range] = p.require("range").asInt();
        u.commitments.insert(mark::maritime_air_patrol);
        u.turnFlags.erase(mark::air_in_flight);
        u.turnFlags[mark::on_map] = 1;
        return;
    }
    if (a.kind == "air_end_patrol") {
        auto id = p.require("unit").asString();
        auto &u = s.units.at(id);
        auto range = flag(u.gameFlags, mark::map_range);
        auto path = zoneNumbers(s, readIds(p.require("path")));
        require(static_cast<int>(path.size()) - 1 <= range, "Patrol return exceeds range");
        u.movementRemaining = std::max(u.movementRemaining.value_or(0), range);
        u.movementAllowance = std::max(u.movementAllowance.value_or(0), range);
        moveFlight(s, id, path);
        u.gameFlags.erase(mark::on_map);
        u.gameFlags.erase(mark::map_range);
        u.turnFlags.erase(mark::on_map);
        u.turnFlags.erase(mark::air_in_flight);
        u.commitments.erase(mark::maritime_air_patrol);
        u.movementRemaining = 0;
        auto dest = p.require("destination").asString();
        if (s.units.contains(dest))
            attachCargo(s, dest, id);
        return;
    }
    if (a.kind == "air_fly") {
        auto id = p.require("unit").asString();
        auto path = zoneNumbers(s, readIds(p.require("path")));
        require(!noncombatBarred(s, s.units.at(id)), "Aircraft flew in Combat Movement");
        require(s.clock.phase != Phase::CombatMovement || (path.size() > 1 && collectsAirborne(s, s.units.at(id), path.back())),
                "A Combat Movement flight must attack, patrol or collect airborne infantry");
        require(validateFlight(s, id, path, s.clock.phase != Phase::NonCombatMovement, false).allowed,
                "Invalid flight");
        require(flightKeepsLanding(s,id,path,false),"Flight leaves aircraft without any possible landing continuation");
        require(militiaCanAlight(s, s.units.at(id), path.back()),
                "Militia aboard could not land in their Home Country");
        moveFlight(s, id, path);
        return;
    }
    if (a.kind == "air_load" || a.kind == "air_allied_load") {
        // An allied transport keeps its owner's marks from that nation's turn;
        // only the mover's own transport is bound by its Combat Movement flight.
        require(a.kind == "air_allied_load" || !noncombatBarred(s, s.units.at(p.require("unit").asString())),
                "Aircraft flew in Combat Movement");
        attachCargo(s, p.require("unit").asString(), p.require("cargo").asString());
        if (a.kind == "air_allied_load")
            s.units.at(p.require("cargo").asString()).gameFlags[mark::air_allied_loaded_turn] =
                static_cast<int>(s.clock.playerTurnSerial + 1);
        return;
    }
    if (a.kind == "air_unload" || a.kind == "air_allied_unload") {
        auto id = p.require("unit").asString(), cargo = p.require("cargo").asString();
        detachCargo(s, id, cargo, s.units.at(id).zone);
        s.units.at(cargo).movementRemaining = 0;
        s.units.at(cargo).turnFlags[mark::air_transport_unloaded] = 1;
        return;
    }
    if (a.kind == "air_land_noncombat") {
        auto id = p.require("unit").asString(), z = p.require("destination").asString();
        require(!noncombatBarred(s, s.units.at(id)) || marked(s.units.at(id).turnFlags, mark::air_in_flight),
                "Aircraft flew in Combat Movement");
        require(landingChangesState(s, s.units.at(id), z), "Aircraft is already grounded at this landing destination");
        auto paths = flightPaths(s, id, false);
        auto dest = s.units.contains(z) ? s.units.at(z).zone : zoneNumber(s, z);
        require(paths.contains(dest) && airLandingAvailable(s, id, z), "Invalid landing");
        require(militiaCanAlight(s, s.units.at(id), dest), "Militia aboard could not land in their Home Country");
        moveFlight(s, id, paths.at(dest));
        s.units.at(id).turnFlags.erase(mark::air_in_flight);
        // Militia aboard step off as their transport lands, ending their move.
        const auto cargo = s.units.at(id).cargo;
        for (const auto &c : cargo)
            if (s.units.at(c).type == knownUnitTypes(s).militia) {
                detachCargo(s, id, c, dest);
                s.units.at(c).movementRemaining = 0;
                s.units.at(c).turnFlags[mark::air_transport_unloaded] = 1;
            }
        if (marked(s.units.at(id).turnFlags, mark::air_screening_ready)) {
            s.units.at(id).turnFlags.erase(mark::air_screening_ready);stamp(s, s.units.at(id));
        }
        if (s.units.contains(z))
            attachCargo(s, z, id);
        return;
    }
    if (a.kind == "air_bomb" || a.kind == "air_support" || a.kind == "air_assault" ||
        a.kind == "air_escort" || a.kind == "air_ground_attack" || a.kind == "air_blitz") {
        auto id = p.require("unit").asString();
        auto path = zoneNumbers(s, readIds(p.require("path")));
        require(validateFlight(s, id, path, true, true).allowed, "Invalid attack flight");
        require(a.kind=="air_assault" || !airborneEntry(s,s.units.at(id),path.back()),
                "Only an airborne assault may enter a neutral target");
        if (a.kind == "air_blitz") {
            require(marked(s.units.at(id).turnFlags, mark::blitz_eligible) &&
                        blitzPairValid(s, s.units.at(id), path.front(), path.back()),
                    "Aircraft has no paired blitz path");
            require(!friendlyLand(s, s.units.at(id).owner, path.back()), "Cannot blitz into friendly land");
        }
        if (a.kind == "air_support")
            require(s.battles.at(p.require("battle").asString()).attacker == s.units.at(id).owner ||
                (s.isWorld() && world::jointFront(s,s.battles.at(p.require("battle").asString()).attacker,
                  s.units.at(id).owner,path.back())), partnerAttackedLand);
        if (a.kind == "air_ground_attack" || a.kind == "air_blitz" || a.kind == "air_assault")
            require(!landAttackedByPartner(s, s.units.at(id).owner, path.back()), partnerAttackedLand);
        require(flightKeepsLanding(s, id, path), "No joint legal return landing plan");
        moveFlight(s,id,path,true);
        auto &u = s.units.at(id);
        u.turnFlags.erase(mark::air_screening_ready);
        if (a.kind == "air_blitz")
            u.turnFlags.erase(mark::blitz_eligible);
        if (a.kind=="air_bomb") recordBombing(s,u.owner,u.zone);
        u.commitments.insert(mark::air_combat);
        if (a.kind == "air_support" || a.kind == "air_escort") {
            auto &b = s.battles.at(p.require("battle").asString());
            b.attackers.push_back(id);
            if (s.isWorld() && a.kind=="air_support") {
                auto origins=object(b,"origins");
                origins[id]=zoneName(s,path.size()>1?path[path.size()-2]:u.turnOrigin);
                put(b,"origins",V(origins));
                world::recordCoalition(s,b,{id});
            }
            return;
        }
        if (a.kind == "air_ground_attack" || a.kind == "air_blitz") {
            auto origin = path.size() > 1 ? path[path.size() - 2] : u.turnOrigin;
            recordLandAttack(s,u.owner,u.zone);
            registerLandBattle(s, u.zone, u.owner, {id}, {{id, origin}});
            return;
        }
        if (a.kind == "air_assault") {
            require(!u.commitments.contains(mark::air_screening_continued), "A continuing force cannot conduct an airborne assault");
            auto cargo = u.cargo;
            require(!cargo.empty() &&
                        cargo.size() <= static_cast<std::size_t>(u.type == knownUnitTypes(s).heavy_air_transport ? 2 : 1),
                    "Invalid airborne capacity");
            for (const auto &c : cargo)
                require((s.units.at(c).owner==u.owner || (s.isWorld() && world::alliedLoad(s,u,s.units.at(c)))) &&
                        (s.units.at(c).type == knownUnitTypes(s).airborne_infantry ||
                                                           s.units.at(c).type == knownUnitTypes(s).elite_airborne_infantry),
                        "Only own airborne infantry can assault");
            u.commitments.insert(mark::airborne_assault);
            for (const auto &c : cargo) {
                s.units.at(c).commitments.insert(mark::airborne_assault);
                s.units.at(c).turnFlags[mark::airborne_assault] = 1;
            }
            auto units = cargo;
            units.push_back(id);
            std::map<Id, ZoneId> origins;
            for (const auto &x : units)
                origins[x] = path.size() > 1 ? path[path.size() - 2] : u.turnOrigin;
            recordLandAttack(s, u.owner, u.zone);
            auto bid = registerLandBattle(s, u.zone, u.owner, units, origins);
            s.battles.at(bid).flags[mark::airborne_assault] = 1;
            return;
        }
        for (auto &[bid, existing] : s.battles)
            if (marked(existing.flags, mark::air_mission) && !marked(existing.flags, mark::rocket_mission) &&
                !marked(existing.flags, mark::artillery_city_bombing) &&
                existing.stage == "air_declared" && existing.attacker == u.owner && existing.zone == u.zone &&
                str(existing, "target_kind") == p.require("kind").asString() &&
                str(existing, "target") == p.require("target").asString()) {
                existing.attackers.push_back(id);
                return;
            }
        BattleState b;
        b.id = "air_mission_" + std::to_string(++s.flags[mark::air_mission_sequence]);
        b.zone = u.zone;
        b.attacker = u.owner;
        b.defender = *s.territories.at(u.zone).possessor;
        b.attackers = {id};
        b.stage = "air_declared";
        b.flags[mark::air_mission] = 1;
        put(b, "target_kind", p.require("kind"));
        put(b, "target", p.require("target"));
        s.battleOrder.push_back(b.id);
        s.battles.emplace(b.id, std::move(b));
        return;
    }
    if (a.kind == "air_rocket_attack") {
        auto id = p.require("unit").asString();
        auto &u = s.units.at(id);
        u.turnFlags[mark::rocket_launched] = 1;
        u.commitments.insert(mark::combat_move);
        u.movementRemaining = 0;
        BattleState b;
        b.id = "air_mission_" + std::to_string(++s.flags[mark::air_mission_sequence]);
        b.zone = zoneNumber(s, p.require("zone").asString());
        b.attacker = u.owner;
        b.defender = *s.territories.at(b.zone).possessor;
        b.attackers = {id};
        b.stage = "air_declared";
        b.flags[mark::air_mission] = 1;
        recordBombing(s,u.owner,b.zone,Bombardment::RemoteFire);
        b.flags[mark::rocket_mission] = 1;
        put(b, "target_kind", p.require("kind"));
        put(b, "target", p.require("target"));
        s.battleOrder.push_back(b.id);
        s.battles.emplace(b.id, std::move(b));
        return;
    }
    const auto bid = p.require("battle").asString();
    auto &b = s.battles.at(bid);
    if (a.kind=="air_begin_bombing" || a.kind=="air_recall_mission") {
        b.stage="air_resolving";
        if (recallMission(s,b)) {
            for (const auto& name:b.attackers) if (s.units.contains(name)) {
                auto& u=s.units.at(name);
                if (isAircraft(s,u)) stamp(s,u);
                else {
                    u.turnFlags.erase(mark::rocket_launched);
                    u.commitments.erase(mark::combat_move);
                    u.commitments.erase(mark::attrition);
                    u.movementRemaining=u.movementAllowance;
                }
            }
            put(b,"air_stage","landing");
            finishAirCombat(s,bid);
            return;
        }
        if (s.isWorld()) b.defender=*s.territories.at(b.zone).possessor;
        if (b.attacker == knownNations(s).japan &&
            marked(s.nations.at(nationNumber(s, "japan")).turnFlags, MarkKey(mark::surprise_attack_zone, zoneName(s, b.zone))) &&
            !marked(s.nations.at(nationNumber(s, "japan")).turnFlags, mark::surprise_attack_used)) {
            b.flags[mark::japanese_surprise_attack] = 1;
            s.nations.at(nationNumber(s, "japan")).turnFlags[mark::surprise_attack_used] = 1;
        }
        put(b, "air_stage",
            V(std::string(marked(b.flags, mark::artillery_city_bombing) ? "damage" :
                          marked(b.flags, mark::rocket_mission) ? "rocket_aa" : "interception_choices")));
        for (const auto &id : b.attackers)
            stamp(s, s.units.at(id));
        continueBombing(s, b);
        return;
    }
    if (a.kind == "air_scramble" || a.kind == "air_decline_scramble" || a.kind == "air_ground" ||
        a.kind == "air_defend") {
        release(s, a);
        auto id = p.require("unit").asString();
        auto done = object(b, "air_defence_choices");
        if (a.kind == "air_scramble" || a.kind == "air_decline_scramble")
            done["scramble:" + id] = V(true);
        else
            done["ground:" + id] = V(true);
        put(b, "air_defence_choices", V(done));
        if (a.kind == "air_scramble")
            useScramble(s, b, id, p.require("source").asString());
        if (a.kind == "air_ground") {
            auto grounded = object(b, "grounded");
            grounded[id] = V(true);
            put(b, "grounded", V(grounded));
        }
        if (a.kind == "air_defend") {
            auto &u = s.units.at(id);
            if (u.carriedBy && has(s, s.units.at(*u.carriedBy), knownUnitClasses(s).carrier) && !land(s, b.zone)) {
                const auto carrier = *u.carriedBy;
                detachCargo(s, carrier, id, u.zone);
                u.commitments.insert(MarkKey(mark::air_defending_carrier, carrier));
            }
            stamp(s, s.units.at(id));
            s.units.at(id).commitments.insert(MarkKey(mark::air_battle, b.id));
        }
        continueDefence(s, b);
        return;
    }
    if (a.kind == "air_intercept" || a.kind == "air_decline_intercept") {
        release(s, a);
        auto id = p.require("unit").asString();
        auto done = object(b, "air_interception_choices");
        done[id] = V(true);
        put(b, "air_interception_choices", V(done));
        if (a.kind == "air_intercept") {
            auto source = p.require("source").asString();
            if (source == "local") {
                b.defenders.push_back(id);
                stamp(s, s.units.at(id));
                s.units.at(id).commitments.insert(MarkKey(mark::air_battle, b.id));
            } else
                useScramble(s, b, id, source);
        }
        continueBombing(s, b);
        return;
    }
    if (a.kind == "air_choose_casualty") {
        release(s, a);
        auto id = p.require("unit").asString();
        auto pending = array(b, "air_pending_dead");
        pending.emplace_back(id);
        put(b, "air_pending_dead", V(pending));
        auto hits = array(b, "air_hit_queue");
        hits.erase(hits.begin());
        put(b, "air_hit_queue", V(hits));
        auto &side = std::find(b.attackers.begin(), b.attackers.end(), id) != b.attackers.end() ? b.attackers
                                                                                                : b.defenders;
        side.erase(std::remove(side.begin(), side.end(), id), side.end());
        queueAirCasualty(s, b);
        return;
    }
    if (a.kind == "air_choose_rail_border") {
        release(s, a);
        applyRailBombDamage(s, b.zone, zoneNumber(s, p.require("neighbor").asString()), b.flags.at(mark::bomb_damage));
        continueBombing(s, b);
        return;
    }
    if (a.kind == "air_choose_technology_loss") {
        release(s, a);
        auto owner = *s.territories.at(b.zone).possessor;
        --s.nations.at(owner).technologyStages.at(technologyNumber(s, p.require("technology").asString()));
        continueBombing(s, b);
        return;
    }
    if (a.kind == "air_land") {
        release(s, a);
        auto id = p.require("unit").asString(), z = p.require("destination").asString();
        require(airLandingAvailable(s, id, z), "Landing spot lost");
        auto dest = s.units.contains(z) ? s.units.at(z).zone : zoneNumber(s, z);
        auto paths = flightPaths(s, id, false);
        require(paths.contains(dest), "Landing beyond range");
        moveFlight(s, id, paths.at(dest));
        s.units.at(id).turnFlags.erase(mark::air_in_flight);
        s.units.at(id).turnFlags[mark::air_landed_after_combat] = 1;
        if (s.units.contains(z))
            attachCargo(s, z, id);
        queueLandings(s, b);
        return;
    }
    throw std::runtime_error("Unknown air action: " + a.kind);
}
void AirRules::applyChance(State &s, const ChanceRequest &r, const ChanceOutcome &o) const {
    if (r.purpose.rfind("air_", 0) != 0) {
        require(bool(gameplay_), "Unknown air chance");
        gameplay_->applyChance(s, r, o);
        return;
    }
    auto &b = s.battles.at(r.continuation);
    auto values = effectiveResults(r, o);
    if (r.purpose == "air_bomb_damage") {
        int damage = std::accumulate(values.begin(), values.end(), 0);
        b.flags[mark::bomb_damage] = damage;
        auto kind = str(b, "target_kind");
        if (kind == "facility")
            applyFacilityBombDamage(s, str(b, "target"), damage);
        else if (kind == "construction") {
            // Capturing the zone or an earlier raid this combat phase may have
            // removed the project; the raid then has nothing left to damage.
            if (s.construction.contains(str(b, "target")))
                damageConstruction(s, str(b, "target"), damage);
        }
        else if (kind == "city") {
            bool before = marked(s.territories.at(b.zone).flags, mark::city_destroyed);
            applyCityBombDamage(s, b.zone, damage);
            if (!before && marked(s.territories.at(b.zone).flags, mark::city_destroyed)) {
                auto owner = *s.territories.at(b.zone).possessor;
                std::vector<Action> opts;
                for (const auto &[technology, stage] : s.nations.at(owner).technologyStages)
                    if (stage >= 1 && stage <= 3)
                        opts.push_back(action(s, b.attacker, "air_choose_technology_loss",
                                              {{"battle", V(b.id)}, {"technology", V(technologyName(s, technology))}}));
                if (!opts.empty()) {
                    decision(s, b, b.attacker, "air_destroyed_city_technology", std::move(opts));
                    return;
                }
            }
        } else if (kind == "rail") {
            NumberSet<ZoneId> other;
            for (const auto &[id, x] : s.rails)
                if (x.endpointA == b.zone)
                    other.insert(x.endpointB);
                else if (x.endpointB == b.zone)
                    other.insert(x.endpointA);
            std::vector<Action> opts;
            for (const auto z : other)
                opts.push_back(action(s, b.attacker, "air_choose_rail_border",
                                      {{"battle", V(b.id)}, {"neighbor", V(zoneName(s, z))}}));
            decision(s, b, b.attacker, "air_rail_border", std::move(opts));
            return;
        }
        if (!s.decisions.empty()) { b.flags[mark::air_waiting_port_evacuation]=1; return; }
        continueBombing(s, b);
        return;
    }
    if (r.purpose == "air_rocket_aa") {
        if (values.front() <= aaThreshold(s, b)) {
            auto units = b.attackers;
            for (const auto &id : units)
                eraseAirUnit(s, id);
        }
        continueBombing(s, b);
        return;
    }
    A hits;
    if (r.purpose == "air_interception_roll") {
        auto shots = array(b, "air_shots");
        for (std::size_t i = 0; i < values.size(); ++i)
            if (values[i] <= shots[i].require("threshold").asInt())
                hits.emplace_back(O{{"target", shots[i].require("target")}});
    } else if (r.purpose == "air_facility_aa") {
        for (int x : values)
            if (x <= aaThreshold(s, b))
                hits.emplace_back(O{{"target", V(std::string("attacker"))}});
    } else
        throw std::runtime_error("Unknown air roll");
    put(b, "air_hit_queue", V(hits));
    queueAirCasualty(s, b);
}
void AirRules::beginTurn(State &s) const {
    if (gameplay_)
        gameplay_->beginTurn(s);
    for (auto &[id, u] : s.units) {
        if (!movementController(s, u.owner))
            continue;
        u.gameFlags.erase(mark::air_allied_loaded_turn);  // It binds a unit only in the turn it was loaded.
        if (isAircraft(s, u)) {
            if (marked(u.gameFlags, mark::on_map)) {
                u.turnFlags[mark::on_map] = 1;
                u.commitments.insert(mark::maritime_air_patrol);
                continue;
            }
            for (const auto &[fid, f] : s.facilities)
                if (f.zone == u.zone && f.damage == 0 && !marked(f.flags, mark::placed_this_turn) &&
                    ((f.type == knownFacilityTypes(s).airbase && u.type != knownUnitTypes(s).seaplane) ||
                     (f.type == knownFacilityTypes(s).seaplane_base && u.type == knownUnitTypes(s).seaplane)) &&
                    s.territories.at(f.zone).possessor &&
                    friendly(s, u.owner, *s.territories.at(f.zone).possessor) &&
                    (*s.territories.at(f.zone).possessor != u.owner ||
                     heldSinceNationTurnStart(s, u.owner, f.zone, false)) &&
                    inSupply(s, u.owner, f.zone)) {
                    ++*u.movementAllowance;
                    ++*u.movementRemaining;
                    break;
                }
        }
    }
}
void returnScrambledAircraft(State &s, bool finishedBattlesOnly) {
    std::vector<Id> returners;
    if (s.isWorld()) {
        // Use the actual scramble battle. A plane may have older battle
        // commitments, and strategic interception follows RB §10.6.3.
        for (auto it=s.world.lower_bound("scramble:");it!=s.world.end() && it->first.starts_with("scramble:");) {
            if (finishedBattlesOnly && s.battles.contains(it->second.asString())) { ++it; continue; }
            const auto id=it->first.substr(9);
            if (finishedBattlesOnly && s.units.contains(id) && marked(s.units.at(id).turnFlags,mark::scrambled))
                returners.push_back(id);
            it=s.world.erase(it);
        }
    }
    if (!finishedBattlesOnly)
        for (const auto &[id,u]:s.units)
            if (marked(u.turnFlags,mark::scrambled)) returners.push_back(id);
    // A failed landing stays cancelled even when the surviving defender goes home.
    if (finishedBattlesOnly) for (const auto& id:returners) {
        const auto z=s.units.at(id).zone;
        if (s.territories.contains(z)) continue;
        for (auto& [key,b]:s.battles) {
            if (!b.flags.value(mark::amphibious_preparation) || b.stage!="amphibious_declared" ||
                str(b,"sea")!=zoneName(s,z) || !hostile(s,b.attacker,s.units.at(id).owner)) continue;
            if (assaultCalledOff(s,b)) put(b,world::battle::standDown,true);
        }
    }
    for (const auto &id : returners) {
        if (!s.units.contains(id))
            continue;
        auto &u = s.units.at(id);
        Id originName, source;
        for (const auto c : u.commitments) {
            if (c.base() == mark::air_scramble_origin)
                originName = std::string(c.argument());
            if (c.base() == mark::air_scramble_source)
                source = std::string(c.argument());
        }
        const auto origin = findZone(s, originName);
        bool available = false;
        if (origin && s.territories.contains(*origin)) {
            // The return location is the land zone. Damage to its airbase
            // does not destroy that location or prevent ordinary landing.
            const auto owner = s.territories.at(*origin).possessor;
            available = owner && friendly(s, u.owner, *owner);
        } else
            available = origin && s.units.contains(source) && s.units.at(source).zone == *origin &&
                        airLandingAvailable(s, id, source);
        if (!available || originName.empty())
            eraseAirUnit(s, id);
        else {
            u.zone = *origin;
            u.turnFlags.erase(mark::scrambled);
            u.commitments.erase(MarkKey(mark::air_scramble_origin, originName));
            u.commitments.erase(MarkKey(mark::air_scramble_source, source));
            if (s.units.contains(source))
                attachCargo(s, source, id);
        }
    }
}
void AirRules::finishPhase(State &s) const {
    enforcePatrolLandingAvailability(s);
    if (s.clock.phase == Phase::Combat) returnScrambledAircraft(s,false);
    if (gameplay_)
        gameplay_->finishPhase(s);
}
void AirRules::finishTurn(State &s) const {
    require(bool(gameplay_), "Air module requires income accounting");
    gameplay_->finishTurn(s);
}
void AirRules::settle(State &s) const {
    if (gameplay_)
        gameplay_->settle(s);
}
} // namespace game::campaign
