#include "game/world_battle.hpp"
#include "game/air.hpp"
#include "game/catalog.hpp"
#include "game/naval.hpp"
#include "game/world.hpp"
#include "game/politics.hpp"
#include "game/position_facts.hpp"

#include <algorithm>
#include <deque>
#include <functional>
#include <stdexcept>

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
V number(int n) { return V(static_cast<double>(n)); }
bool marked(const Marks &flags, const MarkKey &key) { return flags.value(key) != 0; }
int value(const Marks &flags, const MarkKey &key) { return flags.value(key); }
bool has(const State &s, const UnitState &u, UnitClassId cls) {
  return unitClass(s, u, cls);
}
bool hostile(const State &s, NationId n, NationId other) {
  return n != other && s.nations.at(n).atWarWith.contains(other);
}
bool sea(const State &s, ZoneId zone) {
  return zone.valid() && mapNode(s, zone).require("type").asString() == "sea";
}
bool adjacent(const State &s, ZoneId a, ZoneId b) {
  const auto *e = mapEdge(s, a, b);
  return e && (!e->find("passable") || e->require("passable").asBool());
}
A ids(const std::vector<Id> &units) {
  A a;
  for (const auto &id : units)
    a.emplace_back(id);
  return a;
}
std::vector<Id> readIds(const V &v) {
  std::vector<Id> out;
  for (const auto &x : v.asArray())
    out.push_back(x.asString());
  return out;
}
O object(const BattleState &b) { return b.data.asObject(); }
void put(BattleState &b, const Id &key, V v) {
  auto o = object(b);
  o[key] = std::move(v);
  b.data = V(std::move(o));
}
Id text(const BattleState &b, const Id &key, const Id &fallback = {}) {
  const auto *v = b.data.find(key);
  return v ? v->asString() : fallback;
}
Id port(const UnitState &u) {
  for (const auto &[key, v] : u.gameFlags)
    if (v && key.base() == mark::in_port)
      return std::string(key.argument());
  return {};
}
bool patrol(const UnitState &u) {
  return marked(u.gameFlags, mark::on_map) || marked(u.turnFlags, mark::on_map) ||
         u.commitments.contains(mark::maritime_air_patrol);
}
bool carrierPatrol(const State &s, const UnitState &u) {
  return isAircraft(s, u) && u.carriedBy && s.units.contains(*u.carriedBy) &&
         has(s, s.units.at(*u.carriedBy), knownUnitClasses(s).carrier);
}
bool submerged(const State &s, const UnitState &u) {
  return has(s, u, knownUnitClasses(s).submarine) &&
         (marked(u.turnFlags, mark::submerged) || marked(u.gameFlags, mark::submerged));
}
bool raider(const UnitState &u) {
  return marked(u.gameFlags, mark::raider) || marked(u.gameFlags, mark::naval_raider);
}
bool escort(const UnitState &u) {
  return marked(u.gameFlags, mark::escort) || marked(u.gameFlags, mark::naval_escort);
}
std::vector<Id> live(const State &s, const std::vector<Id> &units) {
  std::vector<Id> out;
  for (const auto &id : units)
    if (s.units.contains(id))
      out.push_back(id);
  return out;
}
Action action(const State &s, NationId n, const Id &kind, O parameters = {}) {
  Action a;
  a.kind = kind;
  a.nation = nationName(s, n);
  a.player = politicalPlayer(s, n);
  a.parameters = V(std::move(parameters));
  a.id = kind + "_" + contentDigest(canonicalJson(a.parameters)).substr(0, 20);
  return a;
}
void decision(State &s, BattleState &b, NationId n, const Id &kind,
              std::vector<Action> options) {
  require(!options.empty(), "Empty naval movement decision");
  Decision d;
  d.id =
      b.id + "_decision_" + std::to_string(++s.flags[mark::naval_move_decisions]);
  d.nation = nationName(s, n);
  d.kind = kind;
  d.continuation = b.id;
  d.reaction = n != s.currentNation();
  for (auto &a : options)
    a.decision = d.id;
  d.options = std::move(options);
  s.decisions.push_back(std::move(d));
}
void release(State &s, const Action &a) {
  require(a.decision && !s.decisions.empty() &&
              s.decisions.back().id == a.decision,
          "Missing naval movement decision");
  s.decisions.pop_back();
}
void refreshImmediate(State &s) {
  bool pending = false;
  for (const auto &[id, b] : s.battles)
    if (marked(b.flags, mark::naval_movement_immediate) &&
        !marked(b.flags, mark::finished))
      pending = true;
  if (pending)
    s.flags[mark::immediate_naval_battles] = 1;
  else
    s.flags.erase(mark::immediate_naval_battles);
}
void erasePlan(State &s, const Id &id) {
  const auto removed = id;
  s.battles.erase(removed);
  std::erase(s.battleOrder, removed);
  refreshImmediate(s);
}
NavalRouteRequest readRequest(const State &s, const V &v) {
  NavalRouteRequest r;
  r.units = readIds(v.require("units"));
  r.path = zoneNumbers(s, readIds(v.require("path")));
  r.combat = v.require("combat").asBool();
  r.strategic = v.require("strategic").asBool();
  if (auto f = v.find("origin_facility"); f && !f->isNull())
    r.originFacility = f->asString();
  if (auto f = v.find("destination_facility"); f && !f->isNull())
    r.destinationFacility = f->asString();
  return r;
}
V requestJson(const State &s, const NavalRouteRequest &r) {
  return V(O{
      {"units", V(ids(r.units))},
      {"path", V(ids(zoneNames(s, r.path)))},
      {"combat", V(r.combat)},
      {"strategic", V(r.strategic)},
      {"origin_facility", r.originFacility ? V(*r.originFacility) : V(nullptr)},
      {"destination_facility",
       r.destinationFacility ? V(*r.destinationFacility) : V(nullptr)}});
}
std::vector<ZoneId> seasAt(const State &s, const Id &id) {
  if (!port(s.units.at(id)).empty())
    return navalFacilitySeaZones(s, port(s.units.at(id)));
  return {s.units.at(id).zone};
}
bool atSeaStart(const State &s, const UnitState &u, ZoneId z) {
  if (port(u).empty())
    return u.zone == z;
  const auto access = navalFacilitySeaZones(s, port(u));
  return std::find(access.begin(), access.end(), z) != access.end();
}
bool sameFleet(const State& s,NationId a,NationId b) {
  return a==b || (s.isWorld() && world::sharesTurn(s,a,b));
}
NationId fleetLeader(const State& s,NationId n) {
  return s.isWorld() && world::commonwealth(s,n) && isNation(s,s.currentNation(),"great_britain") ?
      s.currentNation():n;
}
bool available(const State &s, const UnitState &u, bool combat) {
  if (s.clock.phase == Phase::Combat &&
      (!marked(u.turnFlags, mark::naval_screening_continuing) ||
       u.commitments.contains(mark::naval_combat)))
    return false;
  if (s.isWorld() && (world::escorting(u) || world::raidCommitted(s,u) ||
                      s.world.contains("escort_move:" + u.id) ||
                      world::get(s,"sailed:"+u.id)==static_cast<int>(s.clock.playerTurnSerial+1)))
    return false;
  if (waitingOnScreening(s, u.id))
    return false;
  for (const auto &[id, b] : s.battles)
    if (marked(b.flags, mark::naval_battle) && !marked(b.flags, mark::finished) &&
        (std::find(b.attackers.begin(), b.attackers.end(), u.id) !=
             b.attackers.end() ||
         std::find(b.defenders.begin(), b.defenders.end(), u.id) !=
             b.defenders.end()))
      return false;
  if (!has(s, u, knownUnitClasses(s).naval) ||
      (!movementController(s,u.owner) && !(s.isWorld() && combat && world::alliedParticipant(s,u))) || u.carriedBy ||
      marked(u.turnFlags, mark::placed_this_turn) ||
      marked(u.turnFlags, mark::repairing) || u.commitments.contains(mark::repair) ||
      (marked(u.gameFlags, mark::skeleton_crew) ||
       u.gameFlags.contains(mark::skeleton_crew_until_own_turn)) ||
      marked(u.turnFlags, mark::naval_unloaded) ||
      marked(u.turnFlags, mark::naval_strategic_moved))
    return false;
  if (!combat && u.commitments.contains(mark::combat_move))
    return false;
  const auto p = port(u);
  return p.empty() ||
         (s.facilities.contains(p) && s.facilities.at(p).damage == 0);
}
// A ship's movement before the bonus a Japanese surprise attack gives for its
// own target zone, which alone depends on where the move goes; it may be negative.
int allowanceBeforeSurprise(const State &s, const UnitState &u, ZoneId routeStart) {
  int total =
      catalogStats(s, u.type, u.damage, u.owner, u.zone).movement.value_or(0);
  ZoneId start = u.turnOrigin;
  if (!sea(s, start)) {
    for (const auto &[key, v] : u.turnFlags)
      if (v && key.base() == mark::naval_start_sea)
        start = findZone(s, key.argument()).value_or(ZoneId {});
    if (!sea(s, start)) {
      const auto access = seasAt(s, u.id);
      start = routeStart.valid() ? routeStart
              : access.empty()   ? ZoneId {}
                                 : access.front();
    }
  }
  const bool interdicted = s.isWorld() && start.valid() && world::navalSupplyCut(s,u.owner,start);
  bool facilityBonus = false;
  for (const auto &[id, f] : s.facilities) {
    const bool type = has(s, u, knownUnitClasses(s).submarine) ? f.type == knownFacilityTypes(s).submarine_base
                                             : f.type == knownFacilityTypes(s).major_port ||
                                                   f.type == knownFacilityTypes(s).major_dockyard ||
                                                   f.type == knownFacilityTypes(s).major_shipyard;
    if (!type || f.damage || marked(f.flags, mark::placed_this_turn))
      continue;
    const auto owner = s.territories.at(f.zone).possessor;
    if (!owner || (!politicallyFriendly(s, u.owner, *owner) &&
                   !(s.isWorld() && world::spanishPort(s,u.owner,*owner)))) continue;
    const auto access = navalFacilitySeaZones(s, id);
    if (std::find(access.begin(), access.end(), start) != access.end() &&
        inSupply(s, u.owner, f.zone) && (!interdicted ||
        supplyRoute(s,u.owner,f.zone).facilities.empty()))
      facilityBonus = true;
  }
  if (facilityBonus)
    ++total;
  if (has(s, u, knownUnitClasses(s).surface_ship) &&
      s.nations.at(u.owner).powerStatus == "major" && !raider(u) &&
      start.valid() && (interdicted || !inSupply(s, u.owner, start)))
    --total;
  if (u.owner == knownNations(s).japan && u.type == knownUnitTypes(s).destroyer && !u.cargo.empty())
    --total;
  return total;
}
std::optional<ZoneId> surpriseBeach(const State& s,const UnitState& u,ZoneId seaZone) {
  if (!s.isWorld() || u.owner!=knownNations(s).japan || !seaZone.valid() ||
      (u.type!=knownUnitTypes(s).destroyer && !has(s,u,knownUnitClasses(s).naval_transport))) return {};
  const auto selected=s.nations.at(u.owner).turnFlags.argumentAfter(mark::surprise_attack_zone);
  if (!selected) return {};
  const auto beach=zoneNumber(s,*selected);
  if (!s.territories.contains(beach) || !world::mayLand(s,seaZone,beach) ||
      !s.territories.at(beach).possessor || !hostile(s,u.owner,*s.territories.at(beach).possessor) ||
      landAttackedByPartner(s,u.owner,beach)) return {};
  for (const auto& id:u.cargo) {
    const auto& cargo=s.units.at(id);
    if (cargo.owner==u.owner && has(s,cargo,knownUnitClasses(s).land) &&
        cargo.type!=knownUnitTypes(s).militia && !has(s,cargo,knownUnitClasses(s).rocket)) return beach;
  }
  return {};
}

int surpriseBonus(const State& s,const UnitState& u,bool combat,ZoneId target) {
  if (!combat || u.owner!=knownNations(s).japan || !target.valid()) return 0;
  if (!s.isWorld()) return marked(s.nations.at(u.owner).turnFlags,MarkKey(mark::surprise_attack_zone,zoneName(s,target)));
  if (surpriseBeach(s,u,target)) return 1;
  if (!marked(s.nations.at(u.owner).turnFlags,MarkKey(mark::surprise_attack_zone,zoneName(s,target)))) return 0;
  if (!has(s,u,knownUnitClasses(s).naval_transport) && !(u.type==knownUnitTypes(s).destroyer && !u.cargo.empty())) return 1;
  if (std::none_of(u.cargo.begin(),u.cargo.end(),[&](const auto& child) {
      const auto& land=s.units.at(child);
      return land.owner==u.owner && has(s,land,knownUnitClasses(s).land) &&
          !has(s,land,knownUnitClasses(s).rocket) && land.type!=knownUnitTypes(s).militia;
  })) return 0;
  for (auto z:mapNeighbors(s,target)) {
    if (!s.territories.contains(z) || !world::mayLand(s,target,z)) continue;
    const auto holder=s.territories.at(z).possessor;
    if (holder && hostile(s,u.owner,*holder) && !landAttackedByPartner(s,u.owner,z) &&
        marked(s.nations.at(u.owner).turnFlags,MarkKey(mark::surprise_attack_target,nationName(s,*holder)))) return 1;
  }
  return 0;
}
int allowanceNow(const State &s, const UnitState &u, bool combat,
                 ZoneId target, ZoneId routeStart) {
  return std::max(0, allowanceBeforeSurprise(s, u, routeStart) + surpriseBonus(s, u, combat, target));
}
int allowance(const State &s, const UnitState &u, bool combat, ZoneId target,
              ZoneId routeStart = {}) {
  // Route validation asks again for every route with the same unit and origin,
  // whatever its destination. Reuse the answer only for this position's own unit.
  const auto found = s.units.find(u.id);
  auto *facts = found != s.units.end() && &found->second == &u
                    ? positionFacts(s)
                    : nullptr;
  if (!facts)
    return allowanceNow(s, u, combat, target, routeStart);
  const int before = facts->numberAt(PositionFacts::Fact::NavalAllowance, u.id, routeStart,
                                     [&] { return allowanceBeforeSurprise(s, u, routeStart); });
  return std::max(0, before + surpriseBonus(s, u, combat, target));
}
int spent(const State &s, const UnitState &u) {
  return value(u.turnFlags, mark::naval_movement_spent);
}
// The ships may not sail again this phase: their movement counts as spent, one
// point above their allowance, since a Japanese surprise attack adds one for
// its own target zone.
void endVoyage(State &s, const std::vector<Id> &ships) {
  for (const auto &ship : ships) {
    auto &u = s.units.at(ship);
    const int most = allowance(s, u, true, ZoneId {}, u.zone) + 1;
    u.turnFlags[mark::naval_movement_spent] = std::max(spent(s, u), most);
    u.movementRemaining = 0;
  }
}
std::vector<Id> blockers(const State &s, NationId n, ZoneId z,
                         bool includeOptional = false) {
  std::vector<Id> out;
  for (const auto &[id, u] : s.units)
    if (u.zone == z && !u.carriedBy && hostile(s, n, u.owner) &&
        port(u).empty())
      if ((has(s, u, knownUnitClasses(s).surface_warship) &&
           ((!raider(u) && !escort(u)) || includeOptional)) ||
          (isAircraft(s, u) && patrol(u)))
        out.push_back(id);
  return out;
}
bool anyEnemy(const State &s, NationId n, ZoneId z) {
  for (const auto &[id, u] : s.units)
    if (u.zone == z && !u.carriedBy && hostile(s, n, u.owner) &&
        port(u).empty() && (!s.isWorld() || !submerged(s,u)))
      return true;
  return false;
}
// Whether these ships, having sailed into Enemy units, stay in their zone for
// a battle: any Enemy unit at sea there holds them but a patrol plane that let
// them pass, which they may leave as well as attack anew (RB 0.3).
bool battleHolds(const State &s, NationId n, ZoneId z,
                 const std::vector<Id> &ships) {
  for (const auto &[id, u] : s.units)
    if (u.zone == z && !u.carriedBy && hostile(s, n, u.owner) &&
        port(u).empty() && !patrolLetPass(s, u, ships))
      return true;
  return false;
}
// The units a battle with these ships fights in this zone: the blockers,
// without a patrol plane that let them pass, which takes no part until a new
// combat move is made against it (RB 0.3) and does not count against their
// screening (RB 9.4.2). One that fought them for a single round as they
// entered is among them and chooses again whether to fight (RCL-020).
std::vector<Id> fightingBlockers(const State &s, NationId n, ZoneId z,
                                 const std::vector<Id> &ships) {
  auto out = blockers(s, n, z);
  std::erase_if(out, [&](const Id &unit) {
    return patrolLetPass(s, s.units.at(unit), ships);
  });
  // Warships stop a fleet, but once it fights it also faces transports,
  // raiders and surfaced submarines (RB §§9.4, 10.7).
  if (s.isWorld()) for (const auto& [id,u]:s.units) {
    if (u.zone!=z || u.carriedBy || !hostile(s,n,u.owner) || !port(u).empty() ||
        !has(s,u,knownUnitClasses(s).naval) || submerged(s,u) || escort(u)) continue;
    if (std::find(out.begin(),out.end(),id)==out.end()) out.push_back(id);
  }
  return out;
}
// RB 9.3.1: a Fighter on patrol that fought these entering ships for its single
// round still bars their way on: to sail on they need a screening force (RB
// 9.4.2). Its battle stamps the fighter, and engaging the ships takes away
// their mark of having been let pass.
bool fighterBarsWayOn(const State &s, const UnitState &u,
                      const std::vector<Id> &ships) {
  const auto fought = u.turnFlags.find(mark::naval_combat_turn);
  return has(s, u, knownUnitClasses(s).fighter) && patrol(u) && fought != u.turnFlags.end() &&
         fought->second == static_cast<int>(s.clock.playerTurnSerial + 1) &&
         !std::all_of(ships.begin(), ships.end(), [&](const Id &id) {
           return s.units.contains(id) &&
                  marked(s.units.at(id).turnFlags, mark::map_declined_combat);
         });
}
// The units that stop these ships in this zone: the blockers, without the
// patrol planes that have already reacted to them here by letting them pass or
// fighting a single round. On a route that goes on, a Fighter that fought them
// still stops them (fighterBarsWayOn). Submarines alone pass them all.
std::vector<Id> barring(const State &s, NationId n, ZoneId z,
                        const std::vector<Id> &ships,
                        const std::vector<Id> &reacted, bool onward) {
  const bool surface = std::any_of(ships.begin(), ships.end(), [&](const Id &id) {
    return s.units.contains(id) && has(s, s.units.at(id), knownUnitClasses(s).surface_ship);
  });
  if (!surface)
    return {};
  auto out = blockers(s, n, z);
  std::erase_if(out, [&](const Id &unit) {
    const auto &u = s.units.at(unit);
    return patrol(u) &&
           std::find(reacted.begin(), reacted.end(), unit) != reacted.end() &&
           !(onward && fighterBarsWayOn(s, u, ships));
  });
  return out;
}
bool passage(const State &s, const UnitState &u, ZoneId from, ZoneId to,
             bool strategic) {
  const auto *e = mapEdge(s, from, to);
  if (!e)
    return false;
  if (s.isWorld() && !world::mayPass(s,u.owner,from,to,&u,strategic)) return false;
  if (auto p = e->find("closed"); p && p->isBool() && p->asBool()) {
    auto kind = e->find("canal_or_strait");
    return !strategic && has(s, u, knownUnitClasses(s).submarine) && kind && kind->isString() &&
           kind->asString() == "strait";
  }
  return !e->find("passable") || e->require("passable").asBool();
}
void detachAircraft(State &s, const std::vector<Id> &fleet, ZoneId seaZone) {
  for (const auto &ship : fleet) {
    const auto cargo = s.units.at(ship).cargo;
    for (const auto &id : cargo)
      if (isAircraft(s, s.units.at(id)) &&
          sameFleet(s,s.units.at(id).owner,s.units.at(ship).owner)) {
        detachCargo(s, ship, id, seaZone);
        if (s.isWorld()) s.units.at(id).turnFlags[mark::launched_from_carrier]=1;
        s.units.at(id).turnFlags[mark::air_in_flight] = 1;
      }
  }
}
void moveTo(State &s, const std::vector<Id> &fleet, ZoneId zone, int cost,
            bool combat) {
  for (const auto &id : fleet)
    if (s.units.contains(id)) {
      auto &u = s.units.at(id);
      if (!port(u).empty())
        u.turnFlags[MarkKey(mark::naval_start_sea, zoneName(s, zone))] = 1;
      if (sea(s, u.zone) && u.zone != zone)
        u.turnFlags[MarkKey(mark::naval_last_origin, zoneName(s, u.zone))] =
            static_cast<int>(s.clock.playerTurnSerial + 1);
      if (u.zone != zone)
        u.turnFlags.erase(mark::map_declined_combat);
      for (auto i = u.gameFlags.begin(); i != u.gameFlags.end();)
        if (i->first.base() == mark::in_port)
          i = u.gameFlags.erase(i);
        else
          ++i;
      u.zone = zone;
      u.route.push_back(zone);
      u.turnFlags[mark::naval_movement_spent] += cost;
      const int cap = allowance(s, u, combat, zone);
      if (combat && cost && s.isWorld() && u.owner==knownNations(s).japan && spent(s,u)==cap) {
        if (const auto beach=surpriseBeach(s,u,zone)) s.world["landing_due:"+id]=zoneName(s,*beach);
        else if (surpriseBonus(s,u,combat,zone) && !u.cargo.empty()) s.world["landing_due:"+id]=zoneName(s,zone);
      }
      u.movementAllowance = std::max(cap, spent(s, u));
      u.movementRemaining = std::max(0, cap - spent(s, u));
      if (combat)
        u.commitments.insert(mark::combat_move);
      for (const auto &child : u.cargo)
        s.units.at(child).zone = zone;
    }
}
void routeChoices(State &, BattleState &);
bool canLoad(const State &, const Id &, const Id &);
void continueRoute(State &, const Id &);
void encounter(State &, const Id &);
NationId entryNation(const State& s,NationId holder) {
  if (s.isWorld() && world::commonwealth(s,holder)) {
    const auto uk=nationNumber(s,"great_britain");
    if (!s.politics.surrendered.contains(uk)) return uk;
  }
  return holder;
}

// A defended crossing can open a declaration even with no opposing fleet
// in the destination sea (RB §9.1). A sortie can cross a battery as well.
NumberSet<NationId> coastalEntry(const State& s,const NavalRouteRequest& r,std::size_t index) {
  NumberSet<NationId> result;
  if (!s.isWorld() || r.strategic) return result;
  const auto water=r.path.at(index);
  for (const auto& ship:r.units) {
    if (!s.units.contains(ship)) continue;
    const auto& u=s.units.at(ship);
    if (!has(s,u,knownUnitClasses(s).surface_ship)) continue;
    const auto dock=port(u);
    if (!index && dock.empty()) continue;
    const auto from=index?r.path[index-1]:u.zone;
    for (auto n:world::coastalDefenders(s,from,water,index?Id{}:dock)) result.insert(entryNation(s,n));
    if (index) break;
  }
  return result;
}
bool entryMayStartWar(const State& s,NationId actor,NationId other) {
  return actor!=other && (!s.isWorld() || s.nations.at(other).player) && !hostile(s,actor,other) &&
      s.nations.at(actor).alliance!=s.nations.at(other).alliance &&
      (mayDeclareWar(s,actor,other).allowed || mayDeclareWar(s,other,actor).allowed);
}
constexpr const char* noCombatPurpose="Quiet sailing belongs in Noncombat Movement";
bool combatRoute(const State& s,const NavalRouteRequest& r,NationId actor) {
  const auto end=r.path.back();
  for (const auto& id:r.units)
    if (world::supportsCombat(s,s.units.at(id),end)) return true;
  for (std::size_t i=0;i<r.path.size();++i) {
    if (!i && std::none_of(r.units.begin(),r.units.end(),[&](const Id& id){return !port(s.units.at(id)).empty();})) continue;
    if (i && world::closedStrait(s,actor,r.path[i-1],r.path[i])) return true;
    for (auto n:coastalEntry(s,r,i))
      if (hostile(s,actor,n) || entryMayStartWar(s,actor,n)) return true;
    for (const auto& [id,u]:s.units) {
      if (u.zone!=r.path[i] || u.carriedBy || submerged(s,u)) continue;
      if (hostile(s,actor,u.owner) || entryMayStartWar(s,actor,entryNation(s,u.owner))) return true;
    }
  }
  return false;
}
bool peaceEntryWindow(State &s, BattleState &b, ZoneId zone) {
  const auto r = readRequest(s, b.data.require("request"));
  if (!r.combat || r.strategic)
    return false;
  if (s.isWorld() && world::usMonroeTarget(s,b.attacker,zone) && zone==r.path.back() &&
      !s.nations.at(b.attacker).atWarWith.contains(nationNumber(s,"ussr"))) return false;
  const auto processed = b.data.find("entry_processed")
                             ? readIds(b.data.require("entry_processed"))
                             : std::vector<Id>{};
  NumberSet<NationId> nations;
  const auto consider=[&](NationId holder) {
    const auto n=entryNation(s,holder);
    if (s.nations.at(n).player && std::find(processed.begin(),processed.end(),nationName(s,n))==processed.end() &&
        entryMayStartWar(s,b.attacker,n)) nations.insert(n);
  };
  for (const auto& [id,u]:s.units) if (u.zone==zone) consider(u.owner);
  const std::size_t next=b.data.find("waiting_ports")?0:b.data.require("cursor").asInt()+1;
  for (const auto n:coastalEntry(s,r,next)) consider(n);
  if (nations.empty())
    return false;
  const auto target = *nations.begin();
  put(b, "entry_nation", V(nationName(s, target)));
  put(b, "entry_zone", V(zoneName(s, zone)));
  std::vector<Action> options;
  if (mayDeclareWar(s, b.attacker, target).allowed)
    options.push_back(
        action(s, b.attacker, "naval_entry_declare", {{"plan", V(b.id)}}));
  options.push_back(
      action(s, b.attacker, "naval_entry_peaceful", {{"plan", V(b.id)}}));
  decision(s, b, b.attacker, "naval_entry_intent", std::move(options));
  return true;
}
void markEntryProcessed(BattleState &b) {
  auto processed = b.data.find("entry_processed")
                       ? readIds(b.data.require("entry_processed"))
                       : std::vector<Id>{};
  processed.push_back(text(b, "entry_nation"));
  put(b, "entry_processed", V(ids(processed)));
}
void resumeEntry(State &s, const Id &plan) {
  auto &b = s.battles.at(plan);
  if (b.data.find("waiting_ports"))
    encounter(s, plan);
  else
    continueRoute(s, plan);
}

void attachRoute(BattleState& b,O data) {
  if (!b.data.find("naval_movement")) {
    put(b,"naval_movement",V(std::move(data)));
    return;
  }
  auto more=b.data.find(world::battle::screeningRoutes)?b.data.require(world::battle::screeningRoutes).asArray():A{};
  more.emplace_back(std::move(data));
  put(b,world::battle::screeningRoutes,std::move(more));
}
void beginBattleFromPlan(State &s, const Id &planId,
                         const std::vector<Id> &attackers,
                         const std::vector<Id> &defenders, const Id &context,
                         const std::vector<Id> &continuing = {}) {
  const auto plan = s.battles.at(planId);
  const auto r = readRequest(s, plan.data.require("request"));
  for (const auto &ship : attackers)
    if (!port(s.units.at(ship)).empty())
      moveTo(s, {ship}, plan.zone, 0, r.combat);
  std::map<Id, ZoneId> origins;
  for (const auto &id : attackers) {
    auto &u = s.units.at(id);
    u.turnFlags.erase(mark::naval_screening_continuing);
    origins[id] =
        u.route.size() > 1 ? u.route[u.route.size() - 2] : u.turnOrigin;
    if (!sea(s, origins[id]))
      origins[id] = plan.zone;
  }
  O options{{"context", V(context)},
            {"defenders", V(ids(defenders))},
            {"no_scramble",
             V(context == "movement_submarines" || context == "movement_map")},
            {"submarines_initiated", V(context == "movement_submarines")}};
  const auto battle = registerNavalBattle(s, plan.zone, plan.attacker,
                                          attackers, origins, V(options));
  auto &b = s.battles.at(battle);
  if (context == "screening" || context == "movement_submarines" ||
      context == "movement_map") {
    auto data = plan.data.asObject();
    data["kind"] = V(context);
    if (context == "screening")
      data["continuing"] = V(ids(continuing));
    if (s.isWorld() && context=="screening") attachRoute(b,std::move(data));
    else put(b,"naval_movement",V(std::move(data)));
    if (context != "screening")
      b.flags[mark::naval_movement_immediate] = 1;
  }
  erasePlan(s, planId);
  if (context == "movement_submarines" || context == "movement_map") {
    s.flags[mark::immediate_naval_battles] = 1;
    beginNavalBattle(s, battle);
  }
}
void reaction(State &s, BattleState &b, const std::vector<Id> &candidates,
              const Id &context) {
  if (candidates.empty()) {
    encounter(s, b.id);
    return;
  }
  const auto n = s.units.at(candidates.front()).owner;
  std::vector<Id> own;
  for (const auto &id : candidates)
    if (s.units.at(id).owner == n && (!s.isWorld() || context!="movement_map" ||
        carrierPatrol(s,s.units.at(id))==carrierPatrol(s,s.units.at(candidates.front()))))
      own.push_back(id);
  put(b, "reaction_units", V(ids(own)));
  put(b, "reaction_context", V(context));
  std::vector<Action> options{
      action(s, n, "naval_reaction_engage", {{"plan", V(b.id)}})};
  // RB 9.3.1 and 9.4: patrol planes may not let surface ships pass while the
  // Attacker has aircraft with an attack value present. Aircraft on a carrier
  // only act as if on patrol, by choice, and keep theirs.
  const auto r = readRequest(s, b.data.require("request"));
  const bool surface = std::any_of(r.units.begin(), r.units.end(), [&](const Id &id) {
    return s.units.contains(id) && has(s, s.units.at(id), knownUnitClasses(s).surface_ship);
  });
  const bool held =
      context == "movement_map" && surface &&
      std::all_of(own.begin(), own.end(), [&](const Id &id) {
        return onMaritimeAirPatrol(s, s.units.at(id));
      }) &&
      attackAircraftPresent(s, b.attacker, b.zone);
  if ((text(b, "entry_compelled") != nationName(s, n) || text(b, "entry_zone") != zoneName(s, b.zone)) && !held)
    options.push_back(
        action(s, n, "naval_reaction_decline", {{"plan", V(b.id)}}));
  decision(s, b, n, "naval_movement_reaction", std::move(options));
}
void screenChoice(State &s, BattleState &b) {
  const auto r = readRequest(s, b.data.require("request"));
  auto selected = b.data.find("screening")
                      ? readIds(b.data.require("screening"))
                      : std::vector<Id>{};
  std::vector<Action> options;
  const bool spare=s.isWorld() && b.data.find(world::battle::landingScreen) &&
      std::any_of(r.units.begin(),r.units.end(),[&](const Id& id){return s.units.contains(id) &&
        !s.world.contains("landing_due:"+id);});
  for (const auto &id : r.units)
    if (s.units.contains(id) && !(spare && s.world.contains("landing_due:"+id)))
      options.push_back(action(
          s, b.attacker,
          std::find(selected.begin(), selected.end(), id) == selected.end()
              ? "naval_screen_add"
              : "naval_screen_remove",
          {{"plan", V(b.id)}, {"unit", V(id)}}));
  if (s.isWorld() && b.data.find(world::battle::landingScreen) && (!spare ||
      std::none_of(r.units.begin(),r.units.end(),[&](const Id& id){return s.world.contains("landing_due:"+id);})))
    options.push_back(action(s,b.attacker,"naval_fight_together",{{"plan",b.id},{"sea",zoneName(s,b.zone)}}));
  if (!selected.empty())
    options.push_back(
        action(s, b.attacker, "naval_screen_confirm", {{"plan", V(b.id)}}));
  // When only a Fighter on patrol bars the way on, the ships may instead end
  // their move here: they owe no further combat, but may not sail on later
  // this phase (RB 9.3.1).
  const auto reacted = b.data.find("declined") ? readIds(b.data.require("declined"))
                                               : std::vector<Id>{};
  if (barring(s, b.attacker, b.zone, live(s, r.units), reacted, false).empty())
    options.push_back(
        action(s, b.attacker, "naval_screen_stop_route", {{"plan", V(b.id)}}));
  decision(s, b, b.attacker, "naval_screening_force", std::move(options));
}
// Q-071. The landing force waits on a declared battle, without contributing
// combat units. The usual passage, entry and interception checks still apply.
bool landingBehindPartner(const State& s,const NavalRouteRequest& r,NationId actor,const BattleState& cover) {
  if (world::option(s,"landing_screen").asString()!="separate" || cover.zone!=r.path.back() ||
      r.path.size()<2 || s.clock.phase!=Phase::CombatMovement) return false;
  const auto& c=knownUnitClasses(s);
  for (const auto& id:r.units) {
    const auto& u=s.units.at(id);
    if ((!has(s,u,c.naval_transport) && !(u.owner==knownNations(s).japan && u.type==knownUnitTypes(s).destroyer)) ||
        std::none_of(u.cargo.begin(),u.cargo.end(),[&](const Id& passenger) {
        const auto& troop=s.units.at(passenger);
        return troop.owner==u.owner && has(s,troop,c.land) && troop.type!=knownUnitTypes(s).militia &&
            troop.type!=knownUnitTypes(s).strategic_rocket;
    })) return false;
  }
  const auto guards=blockers(s,actor,cover.zone);
  if (guards.empty() || !std::all_of(guards.begin(),guards.end(),[&](const Id& id){
    return std::find(cover.defenders.begin(),cover.defenders.end(),id)!=cover.defenders.end();
  })) return false;
  for (auto land:mapNeighbors(s,cover.zone)) {
    if (!s.territories.contains(land)) continue;
    const auto owner=s.territories.at(land).possessor;
    if (owner && hostile(s,actor,*owner) && world::mayLand(s,cover.zone,land) &&
        world::canEnter(s,actor,land,true) && !landAttackedByPartner(s,actor,land)) return true;
  }
  return false;
}
void encounter(State &s, const Id &id) {
  auto &b = s.battles.at(id);
  auto r = readRequest(s, b.data.require("request"));
  r.units = live(s, r.units);
  if (r.units.empty()) {
    erasePlan(s, id);
    return;
  }
  const auto n = b.attacker;
  bool surface = false;
  for (const auto &unit : r.units)
    surface |= has(s, s.units.at(unit), knownUnitClasses(s).surface_ship);
  if (b.data.find("waiting_ports")) {
    if (peaceEntryWindow(s, b, b.zone))
      return;
    if (s.isWorld()) {
      auto checked=b.data.find(world::battle::coastalPorts) ? b.data.require(world::battle::coastalPorts).asObject() : O{};
      const auto waiting=b.data.require("waiting_ports").asObject();
      for (const auto& [facilityId,v]:waiting) {
        const auto facility=v.asString();
        if (checked.contains(facility)) continue;
        std::vector<Id> leaving;
        for (const auto& id:r.units)
          if (port(s.units.at(id))==facility) leaving.push_back(id);
        checked[facility]=true;
        const auto plan=b.id;
        const auto water=b.zone;
        put(b,world::battle::coastalPorts,V(checked));
        if (world::shoreGuns(s,leaving,s.facilities.at(facility).zone,water,facility,{{"task","sortie"},{"plan",plan}}))
          return;
      }
    }
    // Enemy surface warships off the port stop surface ships, which must
    // screen to leave; submarines pass them, as everywhere on a route.
    auto opposing = blockers(s, n, b.zone);
    std::erase_if(opposing, [&](const Id &unit) {
      return !has(s, s.units.at(unit), knownUnitClasses(s).surface_warship);
    });
    if (surface && !opposing.empty() && !(s.isWorld() && text(b,world::battle::warStop)==zoneName(s,b.zone))) {
      b.stage = "naval_screen_selection";
      put(b, "screening", V(A{}));
      screenChoice(s, b);
      return;
    }
    for (const auto &ship : r.units)
      if (!port(s.units.at(ship)).empty())
        moveTo(s, {ship}, b.zone, 0, r.combat);
    auto data = b.data.asObject();
    data.erase("waiting_ports");
    b.data = V(std::move(data));
  }
  if (s.isWorld() && text(b,world::battle::warStop)==zoneName(s,b.zone)) {
    std::vector<Id> enemies;
    for (const auto& [id,u]:s.units)
      if (u.zone==b.zone && !u.carriedBy && hostile(s,n,u.owner) &&
          (has(s,u,knownUnitClasses(s).naval) || patrol(u)) && !submerged(s,u)) enemies.push_back(id);
    if (!enemies.empty()) {
      for (const auto& id:r.units) s.world.erase("landing_due:"+id);
      endVoyage(s,r.units);
      beginBattleFromPlan(s,id,r.units,enemies,"standard");
      return;
    }
  }
  const auto declined = b.data.find("declined")
                            ? readIds(b.data.require("declined"))
                            : std::vector<Id>{};
  std::vector<Id> maps, subs;
  for (const auto &[other, u] : s.units)
    if (u.zone == b.zone && (!u.carriedBy || carrierPatrol(s, u)) &&
        hostile(s, n, u.owner) &&
        std::find(declined.begin(), declined.end(), other) == declined.end()) {
      if (patrol(u) || carrierPatrol(s, u))
        maps.push_back(other);
      else if (surface && has(s, u, knownUnitClasses(s).submarine) && !submerged(s, u))
        subs.push_back(other);
    }
  if (!maps.empty()) {
    reaction(s, b, maps, "movement_map");
    return;
  }
  if (!subs.empty()) {
    reaction(s, b, subs, "movement_submarines");
    return;
  }
  const auto cursor = b.data.require("cursor").asInt();
  const bool onward = cursor + 1 < static_cast<int>(r.path.size());
  if (s.isWorld() && !onward && r.combat && world::usMonroeTarget(s,n,b.zone) &&
      !s.nations.at(n).atWarWith.contains(nationNumber(s,"ussr"))) {
    std::vector<Id> opponents;
    for (const auto& [target,u]:s.units)
      if (u.zone==b.zone && !u.carriedBy && (s.nations.at(u.owner).alliance=="comintern" || hostile(s,n,u.owner)) && !submerged(s,u))
        opponents.push_back(target);
    if (!opponents.empty()) {
      beginBattleFromPlan(s,id,r.units,opponents,"monroe");
      return;
    }
  }
  const auto opposing = barring(s, n, b.zone, r.units, declined, onward);
  // Ships whose route ends beside a Fighter on patrol that fought them may not
  // sail on later this phase, since they did not screen: their move ends here
  // (RB 9.3.1).
  if (!onward && barring(s, n, b.zone, r.units, declined, true).size() > opposing.size())
    endVoyage(s, r.units);
  if (!opposing.empty()) {
    if (const auto* cover=world::partnerSeaAttack(s,n,b.zone); cover && !onward &&
        landingBehindPartner(s,r,n,*cover)) {
      auto data=b.data.asObject();
      data["kind"]="screening";
      data["continuing"]=ids(r.units);
      data[world::battle::landingScreen]=true;
      auto& battle=s.battles.at(cover->id);
      put(battle,"context","screening");
      attachRoute(battle,std::move(data));
      endVoyage(s,r.units);
      for (const auto& ship:r.units) s.world["sailed:"+ship]=number(static_cast<int>(s.clock.playerTurnSerial+1));
      erasePlan(s,id);
      return;
    }
    const bool loneRaider =
        r.units.size() == 1 &&
        s.units.at(r.units.front()).type == knownUnitTypes(s).battlecruiser &&
        raider(s.units.at(r.units.front()));
    if (loneRaider && !marked(b.flags, mark::slip_attempted)) {
      ChanceRequest c;
      c.id = id + "_slip";
      c.purpose = "naval_movement_slip";
      c.nation = nationName(s, n);
      c.continuation = id;
      c.dice = {DieSpec{12, 0, {}, 0}, DieSpec{12, 0, {}, 0}};
      s.chance = c;
      return;
    }
    const bool landAfter=s.isWorld() && !onward && r.units.size()>1 &&
        std::any_of(r.units.begin(),r.units.end(),[&](const auto& id){
          const auto& carrier=s.units.at(id);
          return !carrier.cargo.empty() && (has(s,carrier,knownUnitClasses(s).naval_transport) ||
              (carrier.owner==knownNations(s).japan && carrier.type==knownUnitTypes(s).destroyer));
        });
    if (onward || landAfter) {
      if (landAfter) put(b,world::battle::landingScreen,true);
      b.stage = "naval_screen_selection";
      put(b, "screening", V(A{}));
      screenChoice(s, b);
      return;
    }
    beginBattleFromPlan(s, id, r.units, fightingBlockers(s, n, b.zone, r.units),
                        "standard");
    return;
  }
  continueRoute(s, id);
}
// Militia may end their move in this land zone from a ship: in their Home
// Country, friendly and enterable this turn (RB).
bool militiaLandsAt(const State &s, const UnitState &militia, ZoneId zone) {
  const auto t = s.territories.find(zone);
  return t != s.territories.end() && t->second.possessor &&
         politicallyFriendly(s, militia.owner, *t->second.possessor) &&
         enterableThisTurn(s, militia.owner, zone) &&
         militiaAllowedIn(s, militia, zone);
}
bool strategicPickup(State &s, BattleState &b) {
  const auto r = readRequest(s, b.data.require("request"));
  std::vector<Action> options;
  if (value(s.nations.at(b.attacker).turnFlags, mark::strategic_naval_used) <
      strategicNavalCapacity(s, b.attacker))
    for (const auto &ship : r.units)
      for (const auto &[cargo, c] : s.units)
        // Cargo lands only at the destination port, so militia need it home.
        if (sameFleet(s,c.owner,b.attacker) && canLoad(s, ship, cargo) &&
            (c.type != knownUnitTypes(s).militia ||
             (r.destinationFacility &&
              militiaLandsAt(s, c, s.facilities.at(*r.destinationFacility).zone)))) {
          bool facility = false;
          for (const auto &[id, f] : s.facilities)
            if (f.zone == c.zone && navalFacilityUsable(s, b.attacker, id) &&
                (s.isWorld() || inSupply(s, b.attacker, f.zone))) {
              const auto access = navalFacilitySeaZones(s, id);
              if (std::find(access.begin(), access.end(), b.zone) !=
                  access.end())
                facility = true;
            }
          if (facility)
            options.push_back(action(s, b.attacker, "naval_strategic_pickup",
                                     {{"plan", V(b.id)},
                                      {"transport", V(ship)},
                                      {"unit", V(cargo)}}));
        }
  if (options.empty())
    return false;
  options.push_back(
      action(s, b.attacker, "naval_strategic_continue", {{"plan", V(b.id)}}));
  decision(s, b, b.attacker, "naval_strategic_pickup", std::move(options));
  return true;
}
void continueRoute(State &s, const Id &id) {
  auto &b = s.battles.at(id);
  auto r = readRequest(s, b.data.require("request"));
  r.units = live(s, r.units);
  if (r.units.empty()) {
    erasePlan(s, id);
    return;
  }
  const int cursor = b.data.require("cursor").asInt();
  if (cursor + 1 >= static_cast<int>(r.path.size())) {
    if (s.isWorld() && isNation(s,b.attacker,"usa") && world::income(s,"usa")<63) {
      bool coast=false;
      for (const auto next:mapNeighbors(s,b.zone))
        if (s.territories.contains(next) && s.territories.at(next).possessor==b.attacker) coast=true;
      if (!coast) for (const auto& ship:r.units) {
        world::assignEscort(s,ship);
      }
    }
    if (r.strategic && r.destinationFacility)
      for (const auto &ship : r.units) {
        auto &u = s.units.at(ship);
        u.turnFlags[mark::naval_strategic_moved] = 1;
        u.turnFlags[MarkKey(mark::naval_strategic_destination, *r.destinationFacility)] =
            1;
        u.movementRemaining = 0;
      }
    erasePlan(s, id);
    return;
  }
  const auto next = r.path[static_cast<std::size_t>(cursor + 1)];
  if (peaceEntryWindow(s, b, next))
    return;
  if (s.isWorld() && !r.strategic && !b.data.find(world::battle::specialSailing)) {
    // A hit on a Capital Ship immediately reduces its remaining reach.
    std::erase_if(r.units,[&](const Id& unit) {
      auto& u=s.units.at(unit);
      return spent(s,u)>=allowance(s,u,r.combat,r.path.back());
    });
    if (r.units.empty()) { erasePlan(s,id); return; }
    if (r.units.size()!=b.data.require("request").require("units").asArray().size())
      put(b,"request",requestJson(s,r));
  }
  moveTo(s, r.units, next, r.strategic ? 0 : 1, r.combat);
  b.zone = next;
  put(b, "cursor", number(cursor + 1));
  put(b, "declined", V(A{}));
  put(b, "entry_processed", V(A{}));
  b.flags.erase(mark::slip_attempted);
  if (b.data.find(world::battle::specialSailing)) endVoyage(s,r.units);
  if (s.isWorld() && world::shoreGuns(s,r.units,r.path.at(cursor),next,"",{{"task","route"},{"plan",id}}))
    return;
  if (r.strategic) {
    if (!strategicPickup(s, b))
      continueRoute(s, id);
  } else
    encounter(s, id);
}
void execute(State &s, const NavalRouteRequest &r,bool special=false) {
  const auto valid = [&] {
    const PositionScope scope(s);  // The check only reads the position.
    return special ? RouteResult{true} : validateNavalRoute(s, r);
  }();
  require(valid.allowed, valid.reason);
  const auto n=fleetLeader(s,s.units.at(r.units.front()).owner);
  detachAircraft(s, r.units, r.path.front());
  if (r.strategic) {
    int count = 0;
    for (const auto &id : r.units)
      count += 1 + static_cast<int>(s.units.at(id).cargo.size());
    s.nations.at(n).turnFlags[mark::strategic_naval_used] += count;
  }
  O waitingPorts;
  for (const auto &id : r.units)
    if (!port(s.units.at(id)).empty())
      waitingPorts[id] = V(port(s.units.at(id)));
  const bool blockedSortie = !r.strategic && !waitingPorts.empty();
  if (!blockedSortie)
    for (const auto &id : r.units)
      if (!port(s.units.at(id)).empty())
        moveTo(s, {id}, r.path.front(), 0, r.combat);
  BattleState b;
  b.id = "naval_move_" + std::to_string(++s.flags[mark::naval_move_sequence]);
  b.zone = r.path.front();
  b.attacker = b.defender = n;
  b.stage = "naval_moving";
  b.attackers = r.units;
  b.flags[mark::naval_movement_plan] = 1;
  b.flags[mark::naval_movement_immediate] = 1;
  b.data = V(O{{"request", requestJson(s, r)},
               {"cursor", number(0)},
               {"declined", V(A{})}});
  if (special) put(b,world::battle::specialSailing,V(true));
  if (blockedSortie)
    put(b, "waiting_ports", V(std::move(waitingPorts)));
  const auto id = b.id;
  s.battles.emplace(id, std::move(b));
  s.battleOrder.push_back(id);
  s.flags[mark::immediate_naval_battles] = 1;
  if (blockedSortie || r.path.size() == 1)
    encounter(s, id);
  else
    continueRoute(s, id);
}
bool canLoad(const State &s, const Id &ship, const Id &cargo) {
  if (!s.units.contains(ship) || !s.units.contains(cargo) ||
      waitingOnScreening(s, ship))
    return false;
  const auto &t = s.units.at(ship);
  const auto &c = s.units.at(cargo);
  if (s.isWorld() && world::get(s,"sailed:"+ship)==int(s.clock.playerTurnSerial+1) &&
      marked(t.turnFlags,mark::naval_screening_continuing)) return false;
  const bool giftWithdrawal =
      s.clock.phase == Phase::NonCombatMovement &&
      marked(c.turnFlags, mark::must_withdraw_from_chinese_gift);
  const bool joint=s.isWorld() && s.clock.phase==Phase::CombatMovement && world::alliedLoad(s,t,c);
  if ((!movementController(s,c.owner) && !joint) || c.carriedBy || !c.cargo.empty() ||
      (!giftWithdrawal &&
       (!c.route.empty() || c.commitments.contains(mark::combat_move) ||
        c.commitments.contains(mark::combat))) ||
      c.commitments.contains(mark::attrition) ||
      c.commitments.contains(mark::transport_unloaded) ||
      c.commitments.contains(mark::amphibious_assault) ||
      marked(c.turnFlags, mark::air_transport_unloaded) ||
      marked(c.turnFlags, mark::placed_this_turn) ||
      marked(c.turnFlags, mark::naval_unloaded) ||
      marked(t.turnFlags, mark::naval_unloaded) ||
      marked(t.turnFlags, mark::naval_combat_unloaded) ||
      marked(t.turnFlags, mark::repairing) || t.commitments.contains(mark::repair) ||
      (marked(t.gameFlags, mark::skeleton_crew) ||
       t.gameFlags.contains(mark::skeleton_crew_until_own_turn)))
    return false;
  if (c.owner != t.owner &&
      (!politicallyFriendly(s, c.owner, t.owner) ||
       s.nations.at(c.owner).alliance != s.nations.at(t.owner).alliance))
    return false;
  if (!s.territories.contains(c.zone) || !s.territories.at(c.zone).possessor ||
      (!giftWithdrawal &&
       !politicallyFriendly(s, c.owner, *s.territories.at(c.zone).possessor)))
    return false;
  if (s.clock.phase != Phase::CombatMovement &&
      s.clock.phase != Phase::NonCombatMovement &&
      !(s.clock.phase == Phase::Combat &&
        marked(t.turnFlags, mark::naval_screening_continuing) &&
        !t.commitments.contains(mark::naval_combat)))
    return false;
  if (s.clock.phase != Phase::NonCombatMovement && c.owner != t.owner && !joint)
    return false;
  // Militia start and end each movement phase in their Home Country (RB), and
  // only Noncombat Movement unloads, from their own nation's ships the same turn.
  // A ship that ended a strategic move unloads only at its destination port.
  if (c.type == knownUnitTypes(s).militia) {
    if (s.clock.phase != Phase::NonCombatMovement || !sameFleet(s,c.owner,t.owner) ||
        !militiaAllowedIn(s, c, c.zone))
      return false;
    for (const auto &[key, v] : t.turnFlags)
      if (v && key.base() == mark::naval_strategic_destination &&
          !militiaLandsAt(s, c,
                          s.facilities
                              .at(std::string(key.argument()))
                              .zone))
        return false;
  }
  if (port(t).empty()) {
    if (!adjacent(s, c.zone, t.zone))
      return false;
  } else if (s.facilities.at(port(t)).zone != c.zone)
    return false;
  auto load = t.cargo;
  load.push_back(cargo);
  if (!navalCargoFits(s,ship,load)) return false;
  if (s.isWorld() && t.owner==knownNations(s).japan && t.type==knownUnitTypes(s).destroyer && spent(s,t)) {
    auto loaded=t;
    loaded.cargo=load;
    if (spent(s,t)>allowance(s,loaded,s.clock.phase!=Phase::NonCombatMovement,t.zone)) return false;
  }
  return true;
}
const char *const militiaStranded = "Militia aboard could not land in their Home Country";
bool canUnload(const State &s, const Id &ship, const Id &cargo,
               ZoneId destination) {
  if (!s.units.contains(ship) || !s.units.contains(cargo) ||
      !s.territories.contains(destination) ||
      s.clock.phase != Phase::NonCombatMovement)
    return false;
  const auto &t = s.units.at(ship);
  const auto &c = s.units.at(cargo);
  // Aircraft never unload from a carrier: they take off from it by flying, and
  // land on it where it ends its move. Air transports unload where they stand.
  if (c.carriedBy != ship || !has(s, t, knownUnitClasses(s).naval) || !movementController(s, c.owner) ||
      isAircraft(s, c) || marked(t.turnFlags, mark::naval_combat_unloaded))
    return false;
  const auto owner = s.territories.at(destination).possessor;
  if (!owner || !politicallyFriendly(s, c.owner, *owner) ||
      !enterableThisTurn(s, c.owner, destination))
    return false;
  if (!militiaAllowedIn(s, c, destination) || !chineseMovementAllowed(s, c.owner, destination))
    return false;
  if (!sameFleet(s,c.owner,t.owner) &&
      value(c.gameFlags, mark::naval_loaded_completed_turns) >=
          navalCompletedTurns(s, c.owner))
    return false;
  if (!port(t).empty()) {
    if (s.facilities.at(port(t)).zone != destination)
      return false;
  } else if (!adjacent(s, t.zone, destination))
    return false;
  for (const auto &[key, v] : t.turnFlags)
    if (v && key.base() == mark::naval_strategic_destination &&
        s.facilities.at(std::string(key.argument()))
                .zone != destination)
      return false;
  return true;
}
// The visitor returns true to stop after finding a completion witness. It does
// not execute the route, draw dice, or enter any opponent decision window.
bool visitNavalRoutes(const State &s, const std::vector<Id> &selected,
                      const std::function<bool(const NavalRouteRequest &)> &emit,
                      bool *landingBlocked = nullptr) {
  if (selected.empty())
    return false;
  const auto &nation = s.units.at(selected.front()).owner;
  const bool strategicEligible =
      s.clock.phase == Phase::NonCombatMovement &&
      std::all_of(selected.begin(), selected.end(), [&](const Id &id) {
        const auto &unit = s.units.at(id);
        return has(s, unit, knownUnitClasses(s).naval_transport) && unit.route.empty() &&
               !unit.commitments.contains(mark::combat_move);
      });
  for (const auto start : seasAt(s, selected.front())) {
      std::function<bool(std::vector<ZoneId>)> visit = [&](std::vector<ZoneId> path) {
        NavalRouteRequest r{
            selected, path,         s.clock.phase != Phase::NonCombatMovement,
            false,    std::nullopt, std::nullopt};
        if (path.size() > 1 || !port(s.units.at(selected.front())).empty()) {
          const auto valid = validateNavalRoute(s, r);
          if (valid.allowed) {
            if (emit(r))
              return true;
          } else if (valid.reason ==
                     "Carrier movement leaves aircraft without a joint landing plan") {
            // A later destination may restore aircraft landing capacity. This
            // final-position constraint cannot prune the route's extensions.
            if (landingBlocked)
              *landingBlocked = true;
          } else if (valid.reason=="US income or destination" || valid.reason=="Overlord requires the selected coast") {
            if (static_cast<int>(path.size())>allowance(s,s.units.at(selected.front()),r.combat,path.back(),start))
              return false;
          } else if (valid.reason != militiaStranded && valid.reason!=noCombatPurpose) {
            // Militia may likewise reach their Home Country's coast further on.
            return false;
          }
        }
        if (path.size() > 8)
          return false;
        for (const auto next : mapNeighbors(s, path.back())) {
          if (!sea(s, next) ||
              std::find(path.begin(), path.end(), next) != path.end())
            continue;
          auto p = path;
          p.push_back(next);
          if (visit(std::move(p)))
            return true;
        }
        return false;
      };
      if (visit({start}))
        return true;
      if (strategicEligible)
        for (const auto &[origin, f] : s.facilities)
          if (knownFacilityTypes(s).major(f.type)) {
            const auto access = navalFacilitySeaZones(s, origin);
            if (std::find(access.begin(), access.end(), start) == access.end())
              continue;
            std::function<bool(std::vector<ZoneId>)> strategic =
                [&](std::vector<ZoneId> path) {
                  for (const auto &[dest, end] : s.facilities) {
                    if (s.isWorld() && (!knownFacilityTypes(s).naval(end.type) ||
                        !adjacent(s,end.zone,path.back()))) continue;
                    NavalRouteRequest r{selected, path,   false,
                                        true,     origin, dest};
                    const auto valid = validateNavalRoute(s, r);
                    if (valid.allowed && emit(r))
                      return true;
                    if (!valid.allowed && landingBlocked && valid.reason ==
                        "Carrier movement leaves aircraft without a joint landing plan")
                      *landingBlocked = true;
                  }
                  if (path.size() >
                      static_cast<std::size_t>(
                          4 +
                          (hasTechnology(s, nation, knownTechnologies(s).improved_logistics) ? 1 : 0)))
                    return false;
                  for (const auto next : mapNeighbors(s, path.back())) {
                    if (!sea(s, next) ||
                        std::find(path.begin(), path.end(), next) != path.end())
                      continue;
                    auto p = path;
                    p.push_back(next);
                    if (strategic(std::move(p)))
                      return true;
                  }
                  return false;
                };
            if (strategic({start}))
              return true;
          }
  }
  return false;
}

// Whether moving these ships can change a landing: they carry aircraft, or
// the moving side has aircraft airborne that a carrier among them may seat.
// Otherwise no landing is at stake and no position need be copied.
bool landingsAtStake(const State &s, const std::vector<Id> &ships) {
  const auto carries = [&](const Id &id) {
    const auto &u = s.units.at(id);
    return isAircraft(s, u) || std::any_of(u.cargo.begin(), u.cargo.end(), [&](const Id &c) {
             return isAircraft(s, s.units.at(c));
           });
  };
  const auto carrier = [&](const Id &id) { return has(s, s.units.at(id), knownUnitClasses(s).carrier); };
  return std::any_of(ships.begin(), ships.end(), carries) ||
         (std::any_of(ships.begin(), ships.end(), carrier) && movingSideAirborne(s));
}
// Unloading ends the ship's move as well as the cargo's.
void unloadCargo(State &s, const Id &ship, const Id &cargo, ZoneId zone) {
  detachCargo(s, ship, cargo, zone);
  s.units.at(cargo).turnFlags[mark::naval_unloaded] = 1;
  s.units.at(cargo).route.push_back(zone);
  s.units.at(cargo).movementRemaining = 0;
  s.units.at(ship).turnFlags[mark::naval_unloaded] = 1;
  s.units.at(ship).movementRemaining = 0;
}
// Engaging holds the selected ships in battle where they are and launches
// their own aircraft there, so it must keep the aircraft's landing plan.
bool engagementKeepsLanding(const State &s, const std::vector<Id> &selected, ZoneId zone) {
  if (!landingsAtStake(s, selected))
    return true;
  State probe = s.clone();
  detachAircraft(probe, selected, zone);
  for (const auto &id : selected) {
    auto &u = probe.units.at(id);
    u.commitments.insert(mark::combat_move);
    u.turnFlags[mark::naval_movement_spent] = 1000;
  }
  return airLandingsKept(s, probe);
}
class NavalOrderCompletion {
public:
  explicit NavalOrderCompletion(const State &state) : state_(state) {}

  void rememberComplete(const std::vector<Id> &selected) {
    complete_[selected] = true;
  }

  bool possible(const std::vector<Id> &selected) {
    if (selected.empty())
      return false;
    if (const auto known = complete_.find(selected); known != complete_.end())
      return known->second;
    const auto &first = state_.units.at(selected.front());
    if (state_.clock.phase != Phase::NonCombatMovement &&
        sea(state_, first.zone) && anyEnemy(state_, first.owner, first.zone) &&
        !raiderWouldCombine(state_, first.zone, first.owner, selected, "standard") &&
        engagementKeepsLanding(state_, selected, first.zone))
      return complete_[selected] = true;
    bool landingBlocked = false;
    if (visitNavalRoutes(state_, selected,
                         [](const NavalRouteRequest &) { return true; },
                         &landingBlocked))
      return complete_[selected] = true;
    // An added ship cannot repair a range, origin, passage, ownership,
    // transport-capacity or raider-combination failure. Only moving additional
    // aircraft capacity (or aircraft cargo in an externally supplied state)
    // can repair the global joint-landing constraint. Search those helpers
    // lazily, retaining all combinations rather than capping a fleet menu.
    if (landingBlocked) {
      for (const auto &[id, unit] : state_.units) {
        if (id <= selected.back() || unit.zone != first.zone ||
            unit.owner != first.owner ||
            !available(state_, unit,
                       state_.clock.phase != Phase::NonCombatMovement))
          continue;
        const bool aircraftCargo =
            std::any_of(unit.cargo.begin(), unit.cargo.end(), [&](const Id &cargo) {
              return isAircraft(state_, state_.units.at(cargo));
            });
        if (!has(state_, unit, knownUnitClasses(state_).carrier) && !aircraftCargo)
          continue;
        auto withHelper = selected;
        withHelper.push_back(id);
        if (possible(withHelper))
          return complete_[selected] = true;
      }
    }
    return complete_[selected] = false;
  }

private:
  const State &state_;
  std::map<std::vector<Id>, bool> complete_;
};

void routeChoices(State &s, BattleState &b) {
  const auto selected = readIds(b.data.require("selected"));
  std::vector<Action> options;
  {
    // Listing the choices only reads the position, so its facts stay open
    // until the decision is recorded: each route's movement allowance and
    // each supply question are worked out once.
    const PositionScope scope(s);
    for (const auto &[id, u] : s.units)
      if (u.zone==b.zone && sameFleet(s,u.owner,b.attacker) &&
          available(s, u, s.clock.phase != Phase::NonCombatMovement))
        options.push_back(action(
            s, b.attacker,
            std::find(selected.begin(), selected.end(), id) == selected.end()
                ? "naval_force_add"
                : "naval_force_remove",
            {{"plan", V(b.id)}, {"unit", V(id)}}));
    options.push_back(
        action(s, b.attacker, "naval_cancel_move", {{"plan", V(b.id)}}));
    if (!selected.empty() && s.clock.phase != Phase::NonCombatMovement && movementController(s,b.attacker) &&
        sea(s, b.zone) && anyEnemy(s, b.attacker, b.zone) && !world::partnerSeaAttack(s,b.attacker,b.zone) &&
        !raiderWouldCombine(s, b.zone, b.attacker, selected, "standard") &&
        engagementKeepsLanding(s, selected, b.zone))
      options.push_back(
          action(s, b.attacker, "naval_engage_force", {{"plan", V(b.id)}}));
    visitNavalRoutes(s, selected, [&](const NavalRouteRequest &request) {
      O order{{"plan",b.id},{"request",requestJson(s,request)}};
      if (const auto* cover=world::partnerSeaAttack(s,b.attacker,request.path.back());
          cover && request.combat && landingBehindPartner(s,request,b.attacker,*cover))
        order["screened_by"]=nationName(s,cover->attacker);
      options.push_back(action(s,b.attacker,"naval_route",std::move(order)));
      return false;
    });
  }
  if (s.isWorld() && !selected.empty() && world::alliedParticipant(s,s.units.at(selected.front()))) {
    for (auto& o:options) o.nation=s.currentNationName();
    decision(s,b,s.currentNation(),"naval_force_selection",std::move(options));
  } else decision(s, b, b.attacker, "naval_force_selection", std::move(options));
}
} // namespace

void world::refreshSailingOrders(State& s,const Id& plan) {
  if (s.decisions.empty() || s.decisions.back().continuation!=plan)
    throw std::runtime_error("Missing fleet order");
  s.decisions.pop_back();
  routeChoices(s,s.battles.at(plan));
}

void world::startSpecialSailing(State& s,const Id& ship,ZoneId destination) {
  const auto& u=s.units.at(ship);
  require(world::specialSailing(s,u,destination),"Special transit is unavailable");
  const NavalRouteRequest route{{ship},{u.zone,destination},s.clock.phase==Phase::CombatMovement,false};
  execute(s,route,true);
  s.world["sailed:"+ship]=world::num(static_cast<int>(s.clock.playerTurnSerial+1));
}

void world::resumeTransit(State& s,const Id& plan,bool sortie) {
  if (!s.battles.contains(plan)) return;
  auto& b=s.battles.at(plan);
  if (sortie) {encounter(s,plan);return;}
  auto r=readRequest(s,b.data.require("request"));
  r.units=live(s,r.units);
  if (r.units.empty()) {erasePlan(s,plan);return;}
  put(b,"request",requestJson(s,r));
  if (r.strategic) {
    if (!strategicPickup(s,b)) continueRoute(s,plan);
  } else encounter(s,plan);
}

bool militiaAllowedIn(const State &s, const UnitState &unit, ZoneId zone) {
  if (unit.type != knownUnitTypes(s).militia)
    return true;
  return nationFaction(s, unit.owner).homeZones.contains(zone);
}
bool militiaCanLandFrom(const State &s, const std::vector<Id> &ships,
                        const std::vector<ZoneId> &zones) {
  for (const auto &ship : ships)
    for (const auto &cargo : s.units.at(ship).cargo) {
      const auto &c = s.units.at(cargo);
      if (c.type == knownUnitTypes(s).militia &&
          (s.clock.phase != Phase::NonCombatMovement ||
           std::none_of(zones.begin(), zones.end(), [&](ZoneId zone) {
             return militiaLandsAt(s, c, zone);
           })))
        return false;
    }
  return true;
}
// The ships carry the mark while they stay in the zone where the patrol let
// them pass; entering another zone clears it. A plane that has fought a battle
// this turn, as when it accepts their attack in the Combat Phase, is no longer
// an aircraft on MAP which declined combat (RB 9.4.2 and 10.8.1).
bool patrolLetPass(const State &s, const UnitState &plane, const std::vector<Id> &ships) {
  const auto fought = plane.turnFlags.find(mark::air_battle_turn);
  if (fought != plane.turnFlags.end() &&
      fought->second == static_cast<int>(s.clock.playerTurnSerial + 1))
    return false;
  return isAircraft(s, plane) && patrol(plane) && !ships.empty() &&
         std::all_of(ships.begin(), ships.end(), [&](const Id &id) {
           const auto ship = s.units.find(id);
           return ship != s.units.end() && ship->second.zone == plane.zone &&
                  marked(ship->second.turnFlags, mark::map_declined_combat);
         });
}

std::vector<Action> forwardNavalOrderActions(const State &s,
                                            std::vector<Action> actions) {
  NavalOrderCompletion completion(s);
  std::erase_if(actions, [&](const Action &candidate) {
    return candidate.kind == "naval_start_move" &&
           !completion.possible({candidate.parameters.require("unit").asString()});
  });
  return actions;
}

void forwardNavalOrderDecision(State &s) {
  if (s.decisions.empty())
    return;
  auto &pending = s.decisions.back();
  if (pending.kind == "naval_screening_force") {
    const auto &plan = s.battles.at(pending.continuation);
    const auto selected = plan.data.find("screening")
                              ? readIds(plan.data.require("screening"))
                              : std::vector<Id>{};
    std::erase_if(pending.options, [&](const Action &candidate) {
      return candidate.kind == "naval_screen_remove" ||
             (candidate.kind == "naval_screen_add" && !selected.empty() &&
              candidate.parameters.require("unit").asString() <= selected.back());
    });
    require(!pending.options.empty(), "Forward naval screen has no completion");
    return;
  }
  if (pending.kind != "naval_force_selection")
    return;
  const auto &plan = s.battles.at(pending.continuation);
  const auto selected = readIds(plan.data.require("selected"));
  require(!selected.empty() && std::is_sorted(selected.begin(), selected.end()),
          "Forward naval order requires an ascending nonempty fleet");
  // Which options lead nowhere is read off the unchanged position, with its
  // facts open, before any option is removed.
  std::vector<bool> leadsNowhere;
  {
    const PositionScope scope(s);
    NavalOrderCompletion completion(s);
    if (std::any_of(pending.options.begin(), pending.options.end(),
                    [](const Action &candidate) {
                      return candidate.kind == "naval_route" ||
                             candidate.kind == "naval_engage_force";
                    }))
      completion.rememberComplete(selected);
    for (const auto &candidate : pending.options)
      leadsNowhere.push_back([&] {
        if (candidate.kind == "naval_cancel_move" ||
            candidate.kind == "naval_force_remove")
          return true;
        if (candidate.kind != "naval_force_add")
          return false;
        const auto &unit = candidate.parameters.require("unit").asString();
        if (unit <= selected.back())
          return true;
        auto next = selected;
        next.push_back(unit);
        return !completion.possible(next);
      }());
  }
  std::vector<Action> kept;
  for (std::size_t i = 0; i < pending.options.size(); ++i)
    if (!leadsNowhere[i])
      kept.push_back(std::move(pending.options[i]));
  pending.options = std::move(kept);
  require(!pending.options.empty(), "Forward naval order has no completion");
}

int strategicNavalCapacity(const State &s, NationId n) {
  if (s.isWorld()) {
    const auto& id=nationName(s,n);
    int base=world::commonwealth(id) ? 3 :
        (id=="germany" || id=="ussr") ? 2 : id=="usa" ? 4 :
        (id=="italy" || id=="france" || id=="japan") ? 3 :
        ((id=="ccp" || id=="kmt") && s.nations.at(n).powerStatus=="major") ? 1 : 0;
    if (!base) return 0;
    if (hasTechnology(s,n,knownTechnologies(s).improved_logistics)) base+=2;
    if (world::commonwealth(id)) {
      base+=world::get(s,"naval_bonus:great_britain");
      for (const auto other:{"great_britain","fec","anzac"})
        if (other!=id) base-=s.nations.at(nationNumber(s,other)).turnFlags.value(mark::strategic_naval_used);
    } else base+=world::get(s,"naval_bonus:"+id)+world::get(s,"movement_bonus:"+id);
    return std::max(0,base);
  }
  // The printed capacity by nation; most of these nations are not in the campaign.
  const auto &name = nationName(s, n);
  int base = name == "japan"                                                  ? 3
             : name == "ussr" || name == "germany"                            ? 2
             : name == "usa"                                                  ? 4
             : name == "italy" || name == "france" || name == "great_britain" ? 3
                                                                              : 0;
  if (hasTechnology(s, n, knownTechnologies(s).improved_logistics))
    base += 2;
  if (marked(s.nations.at(n).gameFlags, mark::access_to_resources_completed))
    ++base;
  return base;
}
bool navalCargoTypesFit(const State &s, const UnitState &t,
                        const std::vector<UnitTypeId> &types) {
  const auto &known = knownUnitTypes(s);
  const auto &classes = knownUnitClasses(s);
  const auto is = [&](UnitTypeId type, UnitClassId cls) {
    return s.definition->catalog->unit(type).classes.contains(cls);
  };
  if (t.type == known.destroyer && t.owner == knownNations(s).japan)
    return types.size() <= 1 &&
           std::all_of(types.begin(), types.end(),
                       [&](UnitTypeId type) { return type == known.marine; });
  if (!has(s, t, classes.naval_transport) || types.size() > 2)
    return false;
  int other = 0;
  for (const auto type : types) {
    if (!is(type, classes.land) && !is(type, classes.rocket))
      return false;
    if (!is(type, classes.infantry_class))
      ++other;
  }
  return other <= 1;
}
bool navalCargoFits(const State &s, const Id &ship,
                    const std::vector<Id> &cargo) {
  if (!s.units.contains(ship))
    return false;
  if (std::set<Id>(cargo.begin(), cargo.end()).size() != cargo.size())
    return false;
  std::vector<UnitTypeId> types;
  for (const auto &id : cargo) {
    if (!s.units.contains(id))
      return false;
    types.push_back(s.units.at(id).type);
  }
  return navalCargoTypesFit(s, s.units.at(ship), types);
}
RouteResult validateNavalRoute(const State &s, const NavalRouteRequest &r) {
  auto fail = [](const std::string &why) {
    RouteResult x;
    x.reason = why;
    return x;
  };
  if (r.units.empty() || r.path.empty() ||
      std::set<Id>(r.units.begin(), r.units.end()).size() != r.units.size())
    return fail("Empty or duplicate naval force");
  if (!s.units.contains(r.units.front()))
    return fail("Unknown naval unit");
  const auto n = s.units.at(r.units.front()).owner;
  if ((r.combat && s.clock.phase != Phase::CombatMovement &&
       s.clock.phase != Phase::Combat) ||
      (!r.combat && s.clock.phase != Phase::NonCombatMovement))
    return fail("Wrong naval movement phase");
  if (r.strategic && r.combat)
    return fail("Strategic naval movement is noncombat");
  if (s.isWorld() && !movementController(s,n) &&
      (!isZone(s,r.path.back()) || !world::jointSea(s,r.path.back()))) return fail("Overlord requires the selected coast");
  if (s.isWorld() && isNation(s,n,"usa") && world::income(s,"usa")<63) {
    bool panama=false;
    for (std::size_t i=1;i<r.path.size();++i)
      if ((isZone(s,r.path[i]) && isZone(s,r.path[i-1])) &&
          ((zoneName(s,r.path[i])=="sea_a40" && zoneName(s,r.path[i-1])=="sea_p76") ||
           (zoneName(s,r.path[i])=="sea_p76" && zoneName(s,r.path[i-1])=="sea_a40"))) panama=true;
    for (const auto& id:r.units)
      if (!s.units.contains(id) || !isZone(s,r.path.back()) || !world::usShipMove(s,s.units.at(id),r.path.back(),panama))
        return fail("US income or destination");
  }
  for (const auto &z : r.path)
    if (!sea(s, z))
      return fail("Naval path must remain in retained sea zones");
  for (const auto &z : r.path)
    if (!chineseMovementAllowed(s, n, z) || (s.isWorld() && !world::canEnter(s,n,z,r.combat)))
      return fail("Unevolved CCP and KMT stay next to Chinese Home Country");
  for (std::size_t i = 1; i < r.path.size(); ++i)
    if (!adjacent(s, r.path[i - 1], r.path[i]))
      return fail("Nonadjacent naval path");
  int totalCost = static_cast<int>(r.path.size()) - 1;
  int strategicCost = 0;
  for (const auto &id : r.units) {
    if (!s.units.contains(id))
      return fail("Unknown naval unit");
    const auto &u = s.units.at(id);
    if (!sameFleet(s,u.owner,n) || !available(s, u, r.combat) ||
        !atSeaStart(s, u, r.path.front()))
      return fail("Naval force is unavailable or has different origins/owners");
    if ((has(s, u, knownUnitClasses(s).naval_transport) ||
         (u.owner == knownNations(s).japan && u.type == knownUnitTypes(s).destroyer)) &&
        !navalCargoFits(s, id, u.cargo))
      return fail("Naval cargo exceeds transport capacity");
    if (r.path.size() == 1 && port(u).empty())
      return fail("Naval route has no movement");
    for (std::size_t i = 1; i < r.path.size(); ++i)
      if (!passage(s, u, r.path[i - 1], r.path[i], r.strategic))
        return fail("Closed naval passage");
    if (r.strategic) {
      if (!has(s, u, knownUnitClasses(s).naval_transport) || !u.route.empty() ||
          u.commitments.contains(mark::combat_move))
        return fail("Only unmoved naval transports use strategic movement");
      for (const auto &child : u.cargo)
        if (!sameFleet(s,s.units.at(child).owner,n))
          return fail("Strategic naval movement cannot carry aligned cargo");
      strategicCost += 1 + static_cast<int>(u.cargo.size());
    } else if (totalCost > std::max(0, allowance(s, u, r.combat, r.path.back(),
                                                 r.path.front()) -
                                           spent(s, u)))
      return fail("Insufficient naval movement");
  }
  if (s.isWorld() && r.combat && s.clock.phase==Phase::CombatMovement &&
      world::option(s,"naval_purpose").asString()!="printed" && !combatRoute(s,r,fleetLeader(s,n)))
    return fail(noCombatPurpose);
  if (s.isWorld() && r.combat && !s.battles.empty()) {
    const auto actor=fleetLeader(s,n);
    const auto entersFromPort=std::any_of(r.units.begin(),r.units.end(),[&](const Id& id){
      return !port(s.units.at(id)).empty();
    });
    for (std::size_t i=entersFromPort?0:1;i<r.path.size();++i) {
      const auto* cover=world::partnerSeaAttack(s,actor,r.path[i]);
      if (!cover || blockers(s,actor,r.path[i]).empty()) continue;
      if (i+1<r.path.size() && std::all_of(r.units.begin(),r.units.end(),[&](const Id& id){
        return has(s,s.units.at(id),knownUnitClasses(s).submarine);
      })) continue;
      if (i+1!=r.path.size() || !landingBehindPartner(s,r,actor,*cover))
        return fail("A different nation has already attacked this sea zone");
    }
  }
  if (r.strategic) {
    const bool shortened=s.isWorld() && std::any_of(r.units.begin(),r.units.end(),[&](const auto& id){
      const auto country=s.units.at(id).owner;
      return world::navalSupplyCut(s,country,r.path.front()) || !inSupply(s,country,r.path.front());
    });
    if (!r.originFacility || !r.destinationFacility ||
        !s.facilities.contains(*r.originFacility) ||
        !s.facilities.contains(*r.destinationFacility))
      return fail("Strategic movement requires origin and destination naval "
                  "facilities");
    const auto &f = s.facilities.at(*r.originFacility);
    if (!knownFacilityTypes(s).major(f.type) ||
        !navalFacilityUsable(s, n, *r.originFacility) ||
        !navalFacilityUsable(s, n, *r.destinationFacility) ||
        (!s.isWorld() && (!inSupply(s,n,f.zone) || !inSupply(s,n,s.facilities.at(*r.destinationFacility).zone))) ||
        (s.isWorld() && std::any_of(r.units.begin(),r.units.end(),[&](const Id& id){
          const auto member=s.units.at(id).owner;
          return member!=n && (!navalFacilityUsable(s,member,*r.originFacility) ||
                               !navalFacilityUsable(s,member,*r.destinationFacility));
        })))
      return fail("Strategic facilities require supply and undamaged friendly "
                  "possession");
    const auto origin = navalFacilitySeaZones(s, *r.originFacility),
               destination = navalFacilitySeaZones(s, *r.destinationFacility);
    if (std::find(origin.begin(), origin.end(), r.path.front()) ==
            origin.end() ||
        std::find(destination.begin(), destination.end(), r.path.back()) ==
            destination.end())
      return fail("Strategic endpoints do not match facility accesses");
    if (totalCost > 4 - int(shortened) + (hasTechnology(s, n, knownTechnologies(s).improved_logistics) ? 1 : 0) ||
        value(s.nations.at(n).turnFlags, mark::strategic_naval_used) +
                strategicCost >
            strategicNavalCapacity(s, n))
      return fail("Strategic naval range or capacity exceeded");
    if (anyEnemy(s, n, r.path.front()))
      return fail("Strategic movement cannot depart enemy-occupied sea");
    for (const auto &z : r.path) {
      if ((!s.isWorld() && !inSupply(s, n, z)) || (s.isWorld() && seaBlockaded(s,n,z)))
        return fail("Strategic route is outside a Supply Path");
      for (const auto &[id, u] : s.units)
        if (u.zone == z && hostile(s, n, u.owner) &&
            ((has(s, u, knownUnitClasses(s).surface_warship)) ||
             (has(s, u, knownUnitClasses(s).submarine) && !submerged(s, u)) || patrol(u)))
          return fail("Enemy unit blocks strategic route");
    }
  } else if (r.combat && r.units.size() > 1 &&
             std::any_of(
                 r.units.begin(), r.units.end(),
                 [&](const Id &id) { return raider(s.units.at(id)); }) &&
             std::any_of(r.path.begin(), r.path.end(), [&](ZoneId z) {
               return !blockers(s, n, z).empty();
             }))
    return fail(
        "A raiding battlecruiser cannot combine attacks with other units");
  else if (r.combat && !blockers(s, n, r.path.back()).empty() &&
           raiderWouldCombine(s, r.path.back(), n, r.units, "standard"))
    return fail("A raiding battlecruiser cannot combine attacks with other units");
  else if (!r.combat) {
    // Ships in port begin in an adjacent sea zone but still enter it: exiting
    // past Enemy Surface Warships needs a screening force, which is combat
    // movement (RB 9.4.2, 11.4, 11.5).
    const std::size_t entered =
        std::any_of(r.units.begin(), r.units.end(),
                    [&](const Id &id) { return !port(s.units.at(id)).empty(); })
            ? 0
            : 1;
    for (std::size_t i=entered;i<r.path.size();++i) {
      const auto actor=fleetLeader(s,n);
      for (const auto& [id,u]:s.units)
        if (u.zone==r.path[i] && entryMayStartWar(s,actor,entryNation(s,u.owner)))
          return fail("Potential declaration of war requires Combat Movement entry");
      for (auto target:coastalEntry(s,r,i))
        if (entryMayStartWar(s,actor,target))
          return fail("A coastal battery can declare war during Combat Movement");
    }
    bool surface = false;
    for (const auto &id : r.units)
      surface |= has(s, s.units.at(id), knownUnitClasses(s).surface_ship);
    if (surface)
      for (std::size_t i = entered; i < r.path.size(); ++i)
        if (!blockers(s, n, r.path[i]).empty())
          return fail("Enemy surface warship or MAP blocks noncombat movement");
  }
  // The joint landing plan reads only aircraft and carriers. A force with no
  // carrier, aircraft or aircraft cargo leaves all of them, and every carrier's
  // remaining reach, where they are.
  const bool movesAircraft =
      std::any_of(r.units.begin(), r.units.end(), [&](const Id &id) {
        const auto &u = s.units.at(id);
        return has(s, u, knownUnitClasses(s).carrier) || isAircraft(s, u) ||
               std::any_of(u.cargo.begin(), u.cargo.end(), [&](const Id &c) {
                 return isAircraft(s, s.units.at(c));
               });
      });
  if (movesAircraft && landingsAtStake(s, r.units)) {
    // Aircraft must keep a reachable landing plan wherever the move can end:
    // in its last zone; short of it where Enemy surface warships force a
    // screen (a lone carrier must screen and stays) or where neutral units
    // raise a peace entry (a declaration can make them blockers); and, when a
    // larger force leaves port past either, with the ships that do not screen
    // still in port and their own aircraft already launched. Patrol and
    // submarine reactions, and passing transports, submerged submarines or
    // raiders, do not stop the force. Where dice or another nation's turn
    // already left aircraft that no plan lands, the move must not add to them.
    const PositionScope scope(s);
    const bool fromPort =
        std::any_of(r.units.begin(), r.units.end(),
                    [&](const Id &id) { return !port(s.units.at(id)).empty(); });
    const bool surface =
        std::any_of(r.units.begin(), r.units.end(),
                    [&](const Id &id) { return has(s, s.units.at(id), knownUnitClasses(s).surface_ship); });
    const auto canStop = [&](ZoneId zone) {
      const auto opposing = blockers(s, n, zone);
      if (surface && std::any_of(opposing.begin(), opposing.end(), [&](const Id &id) {
            return has(s, s.units.at(id), knownUnitClasses(s).surface_warship);
          }))
        return true;
      for (const auto &[id, other] : s.units)
        if (other.zone == zone && other.owner != n && !hostile(s, n, other.owner) &&
            s.nations.at(other.owner).alliance != s.nations.at(n).alliance &&
            s.nations.at(other.owner).player &&
            (mayDeclareWar(s, n, other.owner).allowed || mayDeclareWar(s, other.owner, n).allowed))
          return true;
      return false;
    };
    // (zone index, or -1 for still in port; whether the force stops there for good)
    std::vector<std::pair<int, bool>> stops;
    if (r.combat && !r.strategic) {
      if (fromPort && r.units.size() > 1 && canStop(r.path.front()))
        stops.emplace_back(-1, true);
      for (std::size_t i = fromPort ? 0 : 1; i + 1 < r.path.size(); ++i)
        if (canStop(r.path[i]))
          stops.emplace_back(static_cast<int>(i), true);
    }
    stops.emplace_back(static_cast<int>(r.path.size()) - 1, false);
    for (const auto &[stop, held] : stops) {
      // The force as the move leaves it there, with the movement it spends,
      // so the plan sees how far these carriers can still sail.
      State probe = s.clone();
      detachAircraft(probe, r.units, r.path.front());
      if (stop >= 0)
        for (const auto &id : r.units) {
          auto &u = probe.units.at(id);
          if (!port(u).empty())
            u.turnFlags[MarkKey(mark::naval_start_sea, zoneName(s, r.path.front()))] = 1;
          for (auto i = u.gameFlags.begin(); i != u.gameFlags.end();)
            i = i->first.base() == mark::in_port ? u.gameFlags.erase(i) : std::next(i);
          u.zone = r.path[static_cast<std::size_t>(stop)];
          if (r.strategic)
            u.turnFlags[mark::naval_strategic_moved] = 1;
          else
            u.turnFlags[mark::naval_movement_spent] += stop;
          if (r.combat)
            u.commitments.insert(mark::combat_move);
          for (const auto &child : u.cargo)
            probe.units.at(child).zone = u.zone;
        }
      if (held)
        for (const auto &id : r.units)
          probe.units.at(id).turnFlags[mark::naval_movement_spent] = 1000;  // Held there.
      if (!airLandingsKept(s, probe))
        return fail(
            "Carrier movement leaves aircraft without a joint landing plan");
    }
  }
  // Militia aboard must still be able to land in their Home Country from where
  // the move ends: the port's land zone, or the land beside the final sea.
  std::vector<ZoneId> shore;
  if (r.destinationFacility)
    shore.push_back(s.facilities.at(*r.destinationFacility).zone);
  else
    for (const auto zone : mapNeighbors(s, r.path.back()))
      if (s.territories.contains(zone))
        shore.push_back(zone);
  if (!militiaCanLandFrom(s, r.units, shore))
    return fail(militiaStranded);
  RouteResult result;
  result.allowed = true;
  result.cost = totalCost;
  return result;
}
NumberSet<ZoneId> navalEndZones(const State &s, const Id &ship) {
  auto compute = [&] {
    NumberSet<ZoneId> out;
    if (!s.units.contains(ship))
      return out;
    const auto &u = s.units.at(ship);
    out.insert(u.zone);
    const bool combat = s.clock.phase != Phase::NonCombatMovement;
    // A ship that sailed into Enemy units this phase stays for their battle.
    if ((s.clock.phase != Phase::CombatMovement &&
         s.clock.phase != Phase::NonCombatMovement) ||
        !available(s, u, combat) ||
        (u.commitments.contains(mark::combat_move) && battleHolds(s, u.owner, u.zone, {ship})))
      return out;
    // A route ends early wherever an encounter can stop it. Enemy units may
    // wait only in a Combat Movement route's last zone, where its battle is
    // fought; neutral units, which raise a peace entry, nowhere. Units of the
    // ship's own alliance do neither, as with Dadao's under Japanese control.
    const auto &alliance = s.nations.at(u.owner).alliance;
    const auto unfriendly = [&](ZoneId zone, bool enemiesAllowed) {
      for (const auto &[id, other] : s.units)
        if (other.zone == zone && !other.carriedBy && other.owner != u.owner &&
            !politicallyFriendly(s, u.owner, other.owner) &&
            (hostile(s, u.owner, other.owner) || !alliance ||
             s.nations.at(other.owner).alliance != alliance) &&
            (!enemiesAllowed || !hostile(s, u.owner, other.owner)))
          return true;
      return false;
    };
    const bool inPort = !port(u).empty();
    for (const auto start : seasAt(s, ship)) {
      // Leaving port enters the first sea zone, where blockers force a screen.
      if (inPort && unfriendly(start, false))
        continue;
      // A Japanese surprise attack adds one point for its own target zone.
      const int reach =
          std::max(0, allowance(s, u, combat, ZoneId {}, start) + 1 - spent(s, u));
      std::map<ZoneId, int> distance{{start, 0}};
      std::deque<ZoneId> queue{start};
      while (!queue.empty()) {
        const auto zone = queue.front();
        queue.pop_front();
        const int steps = distance.at(zone);
        const bool entered = steps > 0 || inPort;
        if (entered &&
            steps <= allowance(s, u, combat, zone, start) - spent(s, u) &&
            !unfriendly(zone, combat) &&
            (!s.isWorld() || world::usShipMove(s,u,zone,false)))
          out.insert(zone);
        if (steps >= reach || (entered && unfriendly(zone, false)))
          continue;
        for (const auto next : mapNeighbors(s, zone))
          if (sea(s, next) && !distance.contains(next) &&
              passage(s, u, zone, next, false)) {
            distance.emplace(next, steps + 1);
            queue.push_back(next);
          }
      }
    }
    return out;
  };
  if (auto *facts = positionFacts(s))
    return facts->zones(PositionFacts::Fact::NavalEndZones, ship, compute);
  return compute();
}
bool navalLoadAllowed(const State &s, const Id &transport, const Id &cargo) {
  return canLoad(s, transport, cargo);
}
bool waitingOnScreening(const State &s, const Id &ship) {
  for (const auto &[id, b] : s.battles) {
    if (!marked(b.flags, mark::naval_battle) || marked(b.flags, mark::finished))
      continue;
    const auto *movement = b.data.find("naval_movement");
    if (!movement || !movement->isObject())
      continue;
    const auto *kind = movement->find("kind");
    const auto *continuing = movement->find("continuing");
    if (!kind || !kind->isString() || kind->asString() != "screening" ||
        !continuing || !continuing->isArray())
      continue;
    for (const auto &entry : continuing->asArray())
      if (entry.isString() && entry.asString() == ship)
        return true;
    if (const auto* more=b.data.find(world::battle::screeningRoutes))
      for (const auto& route:more->asArray())
        for (const auto& entry:route.require("continuing").asArray())
          if (entry.asString()==ship) return true;
  }
  return false;
}
std::vector<Action> navalMovementActions(const State &s) {
  std::vector<Action> out;
  if (s.terminal || s.chance || !s.decisions.empty() ||
      (s.clock.phase != Phase::CombatMovement &&
       s.clock.phase != Phase::NonCombatMovement &&
       s.clock.phase != Phase::Combat))
    return out;
  const bool combat = s.clock.phase != Phase::NonCombatMovement;
  for (const auto &[id, u] : s.units) {
    const bool ready=available(s, u, combat) && (!s.isWorld() || !isNation(s,u.owner,"usa") ||
        world::income(s,"usa")>=35 ||
        (combat && std::any_of(s.units.begin(),s.units.end(),[&](const auto& other) {
           return s.nations.at(other.second.owner).alliance=="comintern" &&
                  !s.territories.contains(other.second.zone) && world::americanCoast(s,other.second.zone);
        })));
    if (ready)
      out.push_back(action(s, u.owner, "naval_start_move", {{"unit", V(id)}}));
    if (u.type == knownUnitTypes(s).battlecruiser && ready &&
        s.clock.phase == Phase::CombatMovement &&
        !(marked(u.gameFlags, mark::skeleton_crew) ||
          u.gameFlags.contains(mark::skeleton_crew_until_own_turn))) {
      if (!raider(u) && !escort(u) && (!s.isWorld() || !isNation(s,u.owner,"usa") || world::income(s,"usa")>=63))
        out.push_back(
            action(s, u.owner, "naval_designate_raider", {{"unit", V(id)}}));
      if (raider(u) && u.route.empty())
        out.push_back(
            action(s, u.owner, "naval_remove_raider", {{"unit", V(id)}}));
    }
    // canLoad ends with navalCargoFits, which only transports and Japanese
    // destroyers pass, so other ships need no per-unit loading test.
    const bool carriesCargo =
        (u.type == knownUnitTypes(s).destroyer && u.owner == knownNations(s).japan) ||
        has(s, u, knownUnitClasses(s).naval_transport);
    for (const auto &[cargo, c] : s.units) {
      if (carriesCargo && canLoad(s, id, cargo))
        out.push_back(action(s, c.owner, "naval_load",
                             {{"transport", V(id)}, {"unit", V(cargo)}}));
      if (c.carriedBy == id)
        for (const auto &[zone, t] : s.territories)
          if (canUnload(s, id, cargo, zone))
            out.push_back(action(
                s, c.owner, "naval_unload",
                {{"transport", V(id)}, {"unit", V(cargo)}, {"zone", V(zoneName(s, zone))}}));
    }
  }
  return out;
}
bool applyNavalMovementAction(State &s, const Action &a) {
  const auto &p = a.parameters;
  if (a.kind == "naval_screen_continue_route" ||
      a.kind == "naval_screen_stop_route") {
    const auto plan = p.require("plan").asString();
    release(s, a);
    if (a.kind == "naval_screen_stop_route") {
      // Ships that stop beside a Fighter on patrol instead of screening end
      // their move there (RB 9.3.1).
      const auto &b = s.battles.at(plan);
      if (b.stage == "naval_screen_selection")
        endVoyage(s, live(s, readRequest(s, b.data.require("request")).units));
      erasePlan(s, plan);
    } else
      encounter(s, plan);
    return true;
  }
  if (a.kind == "naval_start_move") {
    const auto unit = p.require("unit").asString();
    const auto &u = s.units.at(unit);
    BattleState b;
    b.id = "naval_plan_" + std::to_string(++s.flags[mark::naval_move_sequence]);
    b.attacker=b.defender=fleetLeader(s,u.owner);
    b.zone = u.zone;
    b.stage = "naval_force_selection";
    b.flags[mark::naval_movement_plan] = 1;
    b.data = V(O{{"selected", V(A{V(unit)})}});
    const auto id = b.id;
    s.battles.emplace(id, std::move(b));
    s.battleOrder.push_back(id);
    routeChoices(s, s.battles.at(id));
    return true;
  }
  if (a.kind == "naval_designate_raider" || a.kind == "naval_remove_raider") {
    auto &u = s.units.at(p.require("unit").asString());
    if (a.kind == "naval_designate_raider")
      u.gameFlags[mark::raider] = 1;
    else {
      u.gameFlags.erase(mark::raider);
      u.gameFlags.erase(mark::naval_raider);
    }
    return true;
  }
  if (a.kind == "naval_load") {
    const auto ship = p.require("transport").asString(),
               cargo = p.require("unit").asString();
    require(canLoad(s, ship, cargo), "Illegal naval loading");
    attachCargo(s, ship, cargo);
    auto& hull=s.units.at(ship);
    if (s.isWorld() && hull.owner==knownNations(s).japan && hull.type==knownUnitTypes(s).destroyer) {
      const int cap=allowanceNow(s,hull,s.clock.phase!=Phase::NonCombatMovement,hull.zone,{});
      hull.movementAllowance=cap;
      hull.movementRemaining=std::max(0,cap-spent(s,hull));
      if (s.clock.phase!=Phase::NonCombatMovement && spent(s,hull)==cap && spent(s,hull) &&
          surpriseBonus(s,hull,true,hull.zone))
        s.world["landing_due:"+ship]=zoneName(s,surpriseBeach(s,hull,hull.zone).value_or(hull.zone));
    }
    auto &c = s.units.at(cargo);
    c.turnFlags.erase(mark::must_withdraw_from_chinese_gift);
    c.movementRemaining = 0;
    c.gameFlags[mark::naval_loaded_completed_turns] =
        navalCompletedTurns(s, c.owner);
    return true;
  }
  if (a.kind == "naval_unload") {
    const auto ship = p.require("transport").asString(),
               cargo = p.require("unit").asString();
    const auto zone = zoneNumber(s, p.require("zone").asString());
    require(canUnload(s, ship, cargo, zone), "Illegal naval unloading");
    unloadCargo(s, ship, cargo, zone);
    return true;
  }
  if (a.kind == "naval_entry_declare" || a.kind == "naval_entry_peaceful" ||
      a.kind == "naval_entry_defender_declare" ||
      a.kind == "naval_entry_neutral") {
    const auto plan = p.require("plan").asString();
    release(s, a);
    auto &b = s.battles.at(plan);
    const auto target = nationNumber(s, text(b, "entry_nation"));
    if (a.kind == "naval_entry_peaceful" &&
        mayDeclareWar(s, target, b.attacker).allowed) {
      decision(s, b, target, "naval_entry_response",
               {action(s, target, "naval_entry_defender_declare",
                       {{"plan", V(plan)}}),
                action(s, target, "naval_entry_neutral", {{"plan", V(plan)}})});
      return true;
    }
    if (a.kind == "naval_entry_declare")
      declareWar(s, b.attacker, target, DeclarationMode::MajorPowerDeclaration);
    if (a.kind == "naval_entry_defender_declare") {
      declareWar(s, target, b.attacker, DeclarationMode::MajorPowerDeclaration);
      put(b, "entry_compelled", V(nationName(s, target)));
      if (s.isWorld()) {
        const auto where=zoneNumber(s,text(b,"entry_zone"));
        for (const auto& [id,u]:s.units)
          if (u.zone==where && entryNation(s,u.owner)==target && has(s,u,knownUnitClasses(s).surface_ship)) {
            put(b,world::battle::warStop,V(zoneName(s,where)));
            break;
          }
      }
    }
    markEntryProcessed(b);
    resumeEntry(s, plan);
    return true;
  }
  if (a.kind == "naval_engage_force") {
    const auto plan = p.require("plan").asString();
    release(s, a);
    const auto b = s.battles.at(plan);
    const auto selected = readIds(b.data.require("selected"));
    require(engagementKeepsLanding(s, selected, b.zone),
            "Engaging leaves aircraft without a joint landing plan");
    require(anyEnemy(s, b.attacker, b.zone), "No enemy here for these ships to attack");
    detachAircraft(s, selected, b.zone);
    std::map<Id, ZoneId> origins;
    std::vector<Id> enemies;
    for (const auto &ship : selected) {
      const auto &u = s.units.at(ship);
      if (!u.route.empty())
        origins[ship] =
            u.route.size() > 1 ? u.route[u.route.size() - 2] : u.turnOrigin;
    }
    // A new combat move against the units sharing the zone, a patrol plane
    // that let these ships pass among them; it chooses again in the Combat
    // Phase whether to fight (RB 0.3 and 9.4; user rulings RCL-017 and RCL-020).
    for (const auto &[id, u] : s.units)
      if (u.zone == b.zone && !u.carriedBy && hostile(s, b.attacker, u.owner) &&
          (!s.isWorld() || !submerged(s,u)) &&
          (has(s, u, knownUnitClasses(s).naval) || isAircraft(s, u)))
        enemies.push_back(id);
    erasePlan(s, plan);
    registerNavalBattle(s, b.zone, b.attacker, selected, origins,
                        V(O{{"context", V(std::string("standard"))},
                            {"defenders", V(ids(enemies))}}));
    // Ordinary CM declarations wait for Combat and allow further
    // reinforcements.
    refreshImmediate(s);
    return true;
  }
  if (a.kind == "naval_force_add" || a.kind == "naval_force_remove" ||
      a.kind == "naval_cancel_move" || a.kind == "naval_route") {
    const auto plan = p.require("plan").asString();
    release(s, a);
    if (a.kind == "naval_cancel_move") {
      erasePlan(s, plan);
      return true;
    }
    if (a.kind == "naval_route") {
      const auto r = readRequest(s, p.require("request"));
      erasePlan(s, plan);
      execute(s, r);
      return true;
    }
    auto &b = s.battles.at(plan);
    auto selected = readIds(b.data.require("selected"));
    const auto unit = p.require("unit").asString();
    if (a.kind == "naval_force_add")
      selected.push_back(unit);
    else
      std::erase(selected, unit);
    put(b, "selected", V(ids(selected)));
    routeChoices(s, b);
    return true;
  }
  if (a.kind=="naval_fight_together") {
    const auto plan=p.require("plan").asString();
    release(s,a);
    const auto& b=s.battles.at(plan);
    const auto fleet=live(s,readRequest(s,b.data.require("request")).units);
    beginBattleFromPlan(s,plan,fleet,fightingBlockers(s,b.attacker,b.zone,fleet),"standard");
    return true;
  }
  if (a.kind == "naval_screen_add" || a.kind == "naval_screen_remove" ||
      a.kind == "naval_screen_confirm") {
    const auto plan = p.require("plan").asString();
    release(s, a);
    auto &b = s.battles.at(plan);
    auto selected = b.data.find("screening")
                        ? readIds(b.data.require("screening"))
                        : std::vector<Id>{};
    if (a.kind == "naval_screen_confirm") {
      const auto r = readRequest(s, b.data.require("request"));
      auto continuing = r.units;
      for (const auto &unit : selected)
        std::erase(continuing, unit);
      beginBattleFromPlan(s, plan, selected,
                          fightingBlockers(s, b.attacker, b.zone, selected),
                          "screening", continuing);
    } else {
      const auto unit = p.require("unit").asString();
      if (a.kind == "naval_screen_add")
        selected.push_back(unit);
      else
        std::erase(selected, unit);
      put(b, "screening", V(ids(selected)));
      screenChoice(s, b);
    }
    return true;
  }
  if (a.kind == "naval_strategic_pickup" ||
      a.kind == "naval_strategic_continue") {
    const auto plan = p.require("plan").asString();
    release(s, a);
    auto &b = s.battles.at(plan);
    if (a.kind == "naval_strategic_continue") {
      continueRoute(s, plan);
      return true;
    }
    const auto ship = p.require("transport").asString(),
               cargo = p.require("unit").asString();
    require(canLoad(s, ship, cargo), "Invalid strategic pickup");
    attachCargo(s, ship, cargo);
    s.units.at(cargo).movementRemaining = 0;
    s.units.at(cargo).gameFlags[mark::naval_loaded_completed_turns] =
        navalCompletedTurns(s, b.attacker);
    ++s.nations.at(b.attacker).turnFlags[mark::strategic_naval_used];
    if (!strategicPickup(s, b))
      continueRoute(s, plan);
    return true;
  }
  if (a.kind == "naval_reaction_engage" || a.kind == "naval_reaction_decline") {
    const auto plan = p.require("plan").asString();
    release(s, a);
    auto &b = s.battles.at(plan);
    const auto defenders = readIds(b.data.require("reaction_units"));
    const auto r = readRequest(s, b.data.require("request"));
    // The ships a patrol plane lets pass carry the mark while they stay in its
    // zone (patrolLetPass); the ships it fights for a single round do not.
    if (text(b, "reaction_context") == "movement_map" &&
        (!s.isWorld() || !carrierPatrol(s,s.units.at(defenders.front()))))
      for (const auto &ship : live(s, r.units)) {
        if (a.kind == "naval_reaction_engage")
          s.units.at(ship).turnFlags.erase(mark::map_declined_combat);
        else
          s.units.at(ship).turnFlags[mark::map_declined_combat] = 1;
      }
    if (a.kind == "naval_reaction_engage") {
      beginBattleFromPlan(s, plan, r.units, defenders,
                          text(b, "reaction_context"));
    } else {
      auto declined = b.data.find("declined")
                          ? readIds(b.data.require("declined"))
                          : std::vector<Id>{};
      declined.insert(declined.end(), defenders.begin(), defenders.end());
      put(b, "declined", V(ids(declined)));
      encounter(s, plan);
    }
    return true;
  }
  return false;
}
RaiderSearch raiderSlipModifiers(const State &s, const BattleState &b) {
  int opponent = 0;
  bool radar = false;
  for (const auto &id : blockers(s, b.attacker, b.zone)) {
    const auto &u = s.units.at(id);
    opponent += isAircraft(s, u) ? 4 : has(s, u, knownUnitClasses(s).surface_warship) ? 1 : 0;
    radar |= hasTechnology(s, u.owner, knownTechnologies(s).radar);
  }
  return {6 + hasTechnology(s, b.attacker, knownTechnologies(s).radar), opponent + radar};
}
bool applyNavalMovementChance(State &s, const ChanceRequest &request,
                              const ChanceOutcome &outcome) {
  if (request.purpose != "naval_movement_slip")
    return false;
  const auto rolls = effectiveResults(request, outcome);
  auto &b = s.battles.at(request.continuation);
  const auto r = readRequest(s, b.data.require("request"));
  const auto bonus = raiderSlipModifiers(s, b);
  const int own = rolls[0] + bonus.raider, enemy = rolls[1] + bonus.pursuers;
  if (own == enemy) {
    s.chance = request;
    return true;
  }
  b.flags[mark::slip_attempted] = 1;
  if (own > enemy)
    continueRoute(s, b.id);
  else
    beginBattleFromPlan(s, b.id, r.units,
        s.isWorld()?fightingBlockers(s,b.attacker,b.zone,r.units):blockers(s,b.attacker,b.zone),"raider");
  return true;
}
bool navalMovementPhaseComplete(const State &s) {
  for (const auto &[id, b] : s.battles)
    if (b.stage == "naval_force_selection" ||
        b.stage == "naval_screen_selection" || b.stage == "naval_moving" ||
        (b.data.find("naval_movement") && b.stage != "naval_declared"))
      return false;
  // Militia end Noncombat Movement ashore in their Home Country (RB).
  if (s.clock.phase == Phase::NonCombatMovement)
    for (const auto &[id, u] : s.units)
      if (u.type == knownUnitTypes(s).militia && u.carriedBy && movementController(s, u.owner))
        return false;
  return true;
}
void beginNavalMovementTurn(State &s) {
  s.nations.at(s.currentNation()).turnFlags.erase(mark::strategic_naval_used);
}
void finishNavalMovementPhase(State &s) { refreshImmediate(s); }
namespace {
bool screenBlocked(const State& s,const BattleState& b,const std::vector<Id>& continuing) {
  if (continuing.empty()) return false;
  // RB 9.4.2: screening wins when every Enemy surface warship and aircraft is
  // gone, except aircraft on MAP that declined combat: those that stayed out
  // of this battle, and those outside it that let these ships pass.
  const auto owner=s.isWorld()?fleetLeader(s,s.units.at(continuing.front()).owner):b.attacker;
  auto remaining = blockers(s,owner,b.zone);
  const auto *stayedOut = b.data.find("naval_patrol_declined");
  std::erase_if(remaining, [&](const Id &unit) {
    if (stayedOut && stayedOut->find(unit))
      return true;
    return std::find(b.defenders.begin(), b.defenders.end(), unit) == b.defenders.end() &&
           patrolLetPass(s, s.units.at(unit), continuing);
  });
  if (!remaining.empty()) return true;
  // Scrambling is distinct from patrol. Test the result before anyone returns.
  return s.isWorld() && std::any_of(b.defenders.begin(),b.defenders.end(),[&](const Id& id) {
    if (!s.units.contains(id)) return false;
    const auto& u=s.units.at(id);
    return u.zone==b.zone && hostile(s,owner,u.owner) && marked(u.turnFlags,mark::scrambled);
  });
}
void resumeRoute(State& s,const BattleState& b,O data) {
  auto r = readRequest(s, data.at("request"));
  const auto kind = data.at("kind").asString();
  auto continuing = kind == "screening" && data.contains("continuing")
                        ? readIds(data.at("continuing"))
                        : r.units;
  continuing = live(s, continuing);
  if (continuing.empty())
    return;
  if (kind == "screening" && screenBlocked(s,b,continuing)) {
    if (data.contains("waiting_ports"))
      return;
    for (const auto &unit : continuing) {
      auto &u = s.units.at(unit);
      const ZoneId from = u.route.size() > 1 ? u.route[u.route.size() - 2] : u.turnOrigin;
      require(sea(s, from) && adjacent(s, from, b.zone),
              "Failed screening requires its actual adjacent entry sea");
      u.zone = from;
      u.movementRemaining = 0;
      u.turnFlags[mark::naval_retreated] = 1;
      for (const auto &cargo : u.cargo)
        s.units.at(cargo).zone = from;
    }
    return;
  }
  r.units = continuing;
  if (data.contains("waiting_ports")) {
    for (const auto &ship : continuing)
      if (!port(s.units.at(ship)).empty())
        moveTo(s, {ship}, b.zone, 0, r.combat);
    data.erase("waiting_ports");
  }
  const bool landing=s.isWorld() && data.contains(world::battle::landingScreen);
  if (kind == "screening" || landing)
    for (const auto &unit : continuing)
      s.units.at(unit).turnFlags[mark::naval_screening_continuing] = 1;
  data["request"] = requestJson(s, r);
  if (!data.contains("declined"))
    data["declined"] = V(A{});
  auto declined = readIds(data.at("declined"));
  // A submarine which stayed out of the screening battle may intercept
  // the continuing force. Its earlier refusal covered only the first fleet.
  const auto canIntercept=[&](const Id& ship) {
    return s.isWorld() && kind=="screening" && s.units.contains(ship) &&
        has(s,s.units.at(ship),knownUnitClasses(s).submarine) && !submerged(s,s.units.at(ship));
  };
  std::erase_if(declined,canIntercept);
  for (const auto& ship:b.defenders) if (!canIntercept(ship)) declined.push_back(ship);
  data["declined"] = V(ids(declined));
  BattleState plan;
  plan.id = "naval_move_" + std::to_string(++s.flags[mark::naval_move_sequence]);
  plan.zone = b.zone;
  plan.attacker = plan.defender = landing?fleetLeader(s,s.units.at(continuing.front()).owner):b.attacker;
  plan.attackers = continuing;
  plan.stage = "naval_moving";
  plan.flags[mark::naval_movement_plan] = 1;
  plan.flags[mark::naval_movement_immediate] = 1;
  plan.data = V(std::move(data));
  const auto next = plan.id;
  s.battles.emplace(next, std::move(plan));
  s.battleOrder.push_back(next);
  s.flags[mark::immediate_naval_battles] = 1;
  if (kind!="screening") encounter(s,next);
  else if (s.isWorld()) put(s.battles.at(next),world::battle::resumeScreen,true);
  else decision(s,s.battles.at(next),b.attacker,"naval_screening_continuation",
        {action(s,b.attacker,"naval_screen_continue_route",{{"plan",next}}),
         action(s,b.attacker,"naval_screen_stop_route",{{"plan",next}})});
}
} // namespace

bool failedNavalScreen(const State& s,const BattleState& b) {
  const auto failed=[&](const V& plan) {
    const auto* ships=plan.find("continuing");
    return ships && screenBlocked(s,b,live(s,readIds(*ships)));
  };
  if (const auto* plan=b.data.find("naval_movement"); plan && failed(*plan)) return true;
  if (const auto* more=b.data.find(world::battle::screeningRoutes))
    return std::any_of(more->asArray().begin(),more->asArray().end(),failed);
  return false;
}

void offerScreeningContinuation(State& s) {
  if (s.chance || !s.decisions.empty() || !marked(s.flags,mark::immediate_naval_battles)) return;
  for (const auto& [key,b]:s.battles)
    if (marked(b.flags,mark::naval_movement_immediate) && !b.data.find(world::battle::resumeScreen) && !marked(b.flags,mark::finished))
      return;
  for (const auto& id:s.battleOrder) {
    auto& plan=s.battles.at(id);
    if (!plan.data.find(world::battle::resumeScreen)) continue;
    auto data=plan.data.asObject();
    data.erase(world::battle::resumeScreen);
    plan.data=std::move(data);
    // Landing in this sea is also a continuation. Give surfaced submarines
    // their chance first, without offering the transports a second voyage.
    if (plan.data.find(world::battle::landingScreen)) {
      const auto key=plan.id;
      encounter(s,key);
      if (!s.chance && s.decisions.empty()) offerScreeningContinuation(s);
      return;
    }
    decision(s,plan,plan.attacker,"naval_screening_continuation",
             {action(s,plan.attacker,"naval_screen_continue_route",{{"plan",id}}),
              action(s,plan.attacker,"naval_screen_stop_route",{{"plan",id}})});
    return;
  }
}

// The attackers fight together. Each continuing force keeps its own path
// and actual retreat origin, even after a save in the middle of a battle.
void continueNavalMovement(State& s,const Id& id) {
  const auto battle=s.battles.at(id);
  const auto* continuation=battle.data.find("naval_movement");
  if (!continuation) return;
  erasePlan(s,id);
  resumeRoute(s,battle,continuation->asObject());
  if (const auto* more=battle.data.find(world::battle::screeningRoutes))
    for (const auto& route:more->asArray()) resumeRoute(s,battle,route.asObject());
  if (s.isWorld()) offerScreeningContinuation(s);
}
} // namespace game::campaign
