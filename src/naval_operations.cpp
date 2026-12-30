#include "game/world_battle.hpp"
#include "game/air.hpp"
#include "game/catalog.hpp"
#include "game/land_combat.hpp"
#include "game/naval.hpp"
#include "game/world.hpp"
#include "game/politics.hpp"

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
template <class Message> void require(bool value, const Message &message) {
  if (!value)
    throw std::runtime_error(message);
}
int flag(const Marks &values, const MarkKey &key) { return values.value(key); }
bool hostile(const State &s, NationId a, NationId b) {
  return a != b && s.nations.at(a).atWarWith.contains(b);
}
bool friendly(const State &s, NationId a, NationId b) {
  return a == b || politicallyFriendly(s, a, b);
}
bool sea(const State &s, ZoneId zone) {
  return !s.territories.contains(zone);
}
bool adjacent(const State &s, ZoneId a, ZoneId b) {
  return mapEdge(s, a, b) != nullptr;
}
V ids(const std::vector<Id> &values) {
  A a;
  for (const auto &v : values)
    a.emplace_back(v);
  return V(std::move(a));
}
std::vector<Id> readIds(const V &value) {
  std::vector<Id> out;
  for (const auto &v : value.asArray())
    out.push_back(v.asString());
  return out;
}
void put(BattleState &b, const Id &key, V value) {
  auto o = b.data.asObject();
  o[key] = std::move(value);
  b.data = V(std::move(o));
}
Action action(const State &s, NationId nation, const Id &kind, O params) {
  const auto p = V(std::move(params));
  return {kind + "_" + contentDigest(canonicalJson(p)),
          kind,
          politicalPlayer(s, nation),
          nationName(s, nation),
          std::nullopt,
          p};
}
void decision(State &s, NationId nation, const Id &kind,
              const Id &continuation, std::vector<Action> options) {
  require(!options.empty(), "Empty naval operation decision");
  const auto id =
      kind + "_" +
      std::to_string(++s.flags[mark::naval_operation_decision_sequence]);
  for (auto &a : options)
    a.decision = id;
  s.decisions.push_back({id, kind, nationName(s, nation), nation != s.currentNation(),
                         continuation, std::move(options)});
}
void release(State &s, const Action &a) {
  require(!s.decisions.empty() && a.decision == s.decisions.back().id,
          "Naval operation does not match pending choice");
  s.decisions.pop_back();
}
Id berth(const UnitState &u) {
  for (const auto &[k, v] : u.gameFlags)
    if (v && k.base() == mark::in_port)
      return std::string(k.argument());
  return {};
}
bool ship(const State &s, const UnitState &u) {
  return unitClass(s, u, knownUnitClasses(s).naval);
}
// Enemy Surface Ships and aircraft in the sea zone must be eliminated before an
// amphibious assault from it, except an aircraft on MAP that declined combat
// (RB 10.8.1): a patrol plane that let these transports pass and has not
// accepted a battle since (patrolLetPass).
bool occupiedForAssault(const State &s, NationId owner, ZoneId zone,
                        const std::vector<Id> &transports) {
  for (const auto &[id, u] : s.units)
    if (u.zone == zone && !u.carriedBy && hostile(s, owner, u.owner) &&
        (unitClass(s, u, knownUnitClasses(s).surface_ship) || isAircraft(s, u)) &&
        !patrolLetPass(s, u, transports))
      return true;
  return false;
}
bool landingPermitted(const State& s,const UnitState& hull,ZoneId land) {
  if (!s.isWorld()) return true;
  const auto it=s.world.find("landing_due:"+hull.id);
  if (it==s.world.end()) return true;
  const auto target=zoneNumber(s,it->second.asString());
  if (s.territories.contains(target)) return land==target;
  if (s.world.contains("surprise_beach")) return s.world.at("surprise_beach").asString()==zoneName(s,land);
  const auto holder=s.territories.at(land).possessor;
  return holder && hostile(s,hull.owner,*holder) &&
         flag(s.nations.at(hull.owner).turnFlags,MarkKey(mark::surprise_attack_target,nationName(s,*holder)));
}
bool unavailable(const UnitState &u) {
  return flag(u.gameFlags, mark::skeleton_crew_until_own_turn) ||
         u.commitments.contains(mark::repair) ||
         u.commitments.contains(mark::newly_placed) ||
         flag(u.turnFlags, mark::placed_this_turn) ||
         flag(u.turnFlags, mark::repairing);
}
// Each target's first valid shortest combat flight, in breadth-first order
// from the aircraft's zone. Enemy Fighters may occupy only a path's final zone,
// its target, so paths into them are kept but never extended. One search finds
// what a separate search per target would.
std::map<ZoneId, std::vector<ZoneId>> combatPaths(const State &s, const Id &unit) {
  const auto &u = s.units.at(unit);
  std::map<ZoneId, std::vector<ZoneId>> paths;
  std::deque<std::vector<ZoneId>> q{{u.zone}};
  NumberSet<ZoneId> visited;
  while (!q.empty()) {
    auto path = std::move(q.front());
    q.pop_front();
    const auto current = path.back();
    if (!visited.insert(current).second)
      continue;
    if (validateFlight(s, unit, path, true, true).allowed)
      paths.emplace(current, path);
    if (static_cast<int>(path.size())>u.movementRemaining.value_or(0)+int(s.isWorld() && u.owner==knownNations(s).japan))
      continue;
    for (const auto &next : mapNeighbors(s, current)) {
      auto candidate = path;
      candidate.push_back(next);
      if (validateFlight(s, unit, candidate, true, true).allowed)
        q.push_back(std::move(candidate));
    }
  }
  return paths;
}
void moveAircraft(State &s, const Id &id, const std::vector<ZoneId> &path) {
  auto &u = s.units.at(id);
  const auto result = validateFlight(s, id, path, true, true);
  require(result.allowed, result.reason);
  if (u.carriedBy) {
    auto &cargo = s.units.at(*u.carriedBy).cargo;
    cargo.erase(std::remove(cargo.begin(), cargo.end(), id), cargo.end());
    u.carriedBy.reset();
  }
  for (std::size_t i = 1; i < path.size(); ++i)
    u.route.push_back(path[i]);
  u.zone = path.back();
  u.movementRemaining = u.movementRemaining.value_or(0) - result.cost;
  u.turnFlags[mark::air_in_flight] = 1;
  u.commitments.insert(mark::combat_move);
}
bool landingAfter(const State &s, const Id &id, const std::vector<ZoneId> &path) {
  return airFlightKeepsLandings(s, id, path);
}
std::vector<Id> portDefenders(const State &s, const Id &facility,
                              NationId owner,ZoneId water) {
  std::vector<Id> out;
  const auto &f = s.facilities.at(facility);
  const auto site=s.territories.at(f.zone).possessor;
  if (s.isWorld() && site) {
    const auto& host=nationName(s,*site);
    if (!s.world.contains("spain") && host.starts_with("spanish_") &&
        !nationName(s,owner).starts_with("spanish_")) return {};
    const bool catapult=isNation(s,owner,"great_britain") && isNation(s,site,"vichy");
    const bool civilConflict=isNation(s,owner,"vichy") && world::option(s,"vichy_ports").asString()!="forbid";
    if (!catapult && !civilConflict && !hostile(s,owner,*site) &&
        world::option(s,"neutral_ports").asString()=="protected") return {};
  }
  if (s.isWorld() && isNation(s,owner,"vichy") && !isNation(s,site,"free_france") &&
      world::option(s,"vichy_ports").asString()=="forbid") return {};
  if (s.isWorld() && world::option(s,"port_patrol").asString()!="ignore")
    for (const auto& [id,u]:s.units)
      if (u.zone==water && hostile(s,owner,u.owner) && unitClass(s,u,knownUnitClasses(s).fighter) &&
          onMaritimeAirPatrol(s,u)) {
        if (world::option(s,"port_patrol").asString()=="screen") return {};
        out.push_back(id);
      }
  for (const auto &[id, u] : s.units)
    if ((hostile(s, owner, u.owner) || (s.isWorld() && isNation(s,owner,"great_britain") &&
        isNation(s,u.owner,"vichy"))) &&
        (berth(u) == facility ||
         (u.zone == f.zone && !u.carriedBy &&
          (u.type == knownUnitTypes(s).fighter || u.type == knownUnitTypes(s).jet_fighter))))
      out.push_back(id);
  return out;
}
void eraseBattle(State &s, const Id &id) {
  const auto removed = id;
  s.battles.erase(removed);
  s.battleOrder.erase(
      std::remove(s.battleOrder.begin(), s.battleOrder.end(), removed),
      s.battleOrder.end());
}
bool activeBattle(const State &s) {
  for (const auto &[id, b] : s.battles)
    if (b.stage != "awaiting_combat_rules" && b.stage != "air_declared" &&
        b.stage != "naval_declared" && b.stage != "amphibious_declared")
      return true;
  return false;
}
// Declared assault cargo still aboard a transport in the assault's sea zone. A
// transport that retreats takes its cargo out of the assault (RCL-018).
std::vector<Id> assaultCargo(const State &s, const BattleState &b) {
  const auto water = zoneNumber(s, b.data.require("sea").asString());
  std::vector<Id> out;
  for (const auto &c : readIds(b.data.require("cargo"))) {
    const auto unit = s.units.find(c);
    if (unit != s.units.end() && unit->second.carriedBy &&
        s.units.contains(*unit->second.carriedBy) &&
        s.units.at(*unit->second.carriedBy).zone == water)
      out.push_back(c);
  }
  return out;
}
std::vector<Id> assaultTransports(const State &s, const BattleState &b) {
  std::set<Id> out;
  for (const auto &c : assaultCargo(s, b))
    out.insert(*s.units.at(c).carriedBy);
  return {out.begin(), out.end()};
}
std::vector<Id> shoreCandidates(const State &s, const BattleState &b) {
  const auto water = zoneNumber(s, b.data.require("sea").asString());
  std::vector<Id> out;
  const auto selected = readIds(b.data.require("bombarding"));
  const auto count = assaultCargo(s, b).size();
  if (selected.size() >= count)
    return out;
  for (const auto &[id, u] : s.units) {
    const auto stats = s.definition->catalog->stats(
        u.type, u.damage, catalogContext(s, u.owner, u.zone));
    if ((u.owner == b.attacker || (s.isWorld() && world::jointFront(s,b.attacker,u.owner,b.zone) &&
         (movementController(s,u.owner) || world::alliedParticipant(s,u)))) && stats.bombardment &&
        (u.zone==water || (s.isWorld() && sea(s,u.zone) && adjacent(s,u.zone,b.zone) &&
            !occupiedForAssault(s,u.owner,u.zone,{id}))) &&
        !unavailable(u) && !u.commitments.contains(mark::naval_combat) &&
        (!s.isWorld() || ((!world::overlord(s,b.zone) || movementController(s,u.owner) || world::jointSea(s,u.zone)) &&
         !world::escorting(u) && !world::raidCommitted(s,u))) &&
        !u.commitments.contains(mark::shore_bombardment) &&
        std::find(selected.begin(), selected.end(), id) == selected.end())
      out.push_back(id);
  }
  return out;
}
void shoreChoice(State &s, BattleState &b) {
  auto options = std::vector<Action>{action(
      s, b.attacker, "naval_finish_shore_selection", {{"battle", V(b.id)}})};
  for (const auto &id : shoreCandidates(s, b))
    options.push_back(action(s, b.attacker, "naval_select_bombardment",
                             {{"battle", V(b.id)}, {"unit", V(id)}}));
  decision(s, b.attacker, "naval_shore_selection", b.id, std::move(options));
}
void beginAssaultLand(State &s, const Id &id) {
  const auto prep = s.battles.at(id);
  const auto cargo = assaultCargo(s, prep);
  const auto &waterName = prep.data.require("sea").asString();
  const auto water = zoneNumber(s, waterName);
  std::vector<Id> attackers;
  std::vector<Id> waiting;
  std::map<Id, ZoneId> origins;
  bool defended = false;
  for (const auto &[unit, u] : s.units)
    if (u.zone == prep.zone && !u.carriedBy &&
        hostile(s, prep.attacker, u.owner) &&
        (unitClass(s, u, knownUnitClasses(s).land) || isAircraft(s, u)))
      defended = true;
  for (const auto &c : cargo) {
    if (!s.units.contains(c) || !s.units.at(c).carriedBy)
      continue;
    auto &u = s.units.at(c);
    const auto transport = *u.carriedBy;
    if (!s.units.contains(transport))
      continue;
    const auto attackTransport =
        s.units.at(transport).type == knownUnitTypes(s).attack_naval_transport;
    if (defended && !attackTransport && !unitClass(s, u, knownUnitClasses(s).infantry_class)) {
      waiting.push_back(c);
      continue;
    }
    detachCargo(s, transport, c, prep.zone);
    u.commitments.insert(mark::amphibious_assault);
    u.commitments.insert(mark::combat_move);
    u.movementRemaining = 0;
    u.turnFlags[mark::from_attack_naval_transport] = attackTransport;
    attackers.push_back(c);
    origins[c] = water;
  }
  eraseBattle(s, id);
  const auto saveReserves=[&](BattleState& b){
    if (const auto* prior=b.data.find("amphibious_waiting");s.isWorld() && prior)
      for (const auto& pending:prior->asArray()) waiting.push_back(pending.asString());
    put(b,"amphibious_waiting",ids(waiting));
    put(b,"amphibious_sea",V(waterName));
  };
  if (!attackers.empty()) {
    const auto battle =
        registerLandBattle(s, prep.zone, prep.attacker, attackers, origins);
    s.battles.at(battle).flags[mark::amphibious_assault] = 1;
    s.battles.at(battle).flags[mark::shore_resolved] = 1;
    if (prep.attacker == knownNations(s).japan) {
      auto &flags = s.nations.at(nationNumber(s, "japan")).turnFlags;
      const bool selected = flag(flags, MarkKey(mark::surprise_attack_zone, waterName));
      const bool seaUsed = flag(flags, MarkKey(mark::surprise_attack_naval_sea, waterName));
      const bool alreadyLinked =
          std::any_of(flags.begin(), flags.end(), [](const auto &entry) {
            return entry.second &&
                   entry.first.base() == mark::surprise_attack_linked_land;
          });
      if (!alreadyLinked && (!s.isWorld() || !s.world.contains("surprise_beach") ||
          s.world.at("surprise_beach").asString()==zoneName(s,prep.zone)) &&
          (seaUsed || (selected && !flag(flags, mark::surprise_attack_used)))) {
        flags[mark::surprise_attack_used] = 1;
        flags[MarkKey(mark::surprise_attack_linked_land, zoneName(s, prep.zone))] = 1;
        s.battles.at(battle).flags[mark::japanese_surprise_attack] = 1;
      }
    }
    saveReserves(s.battles.at(battle));
  } else if (!waiting.empty()) {
    for (auto &[battle, b] : s.battles)
      if (b.zone == prep.zone && b.attacker == prep.attacker &&
          b.stage == "awaiting_combat_rules" && !flag(b.flags, mark::attrition)) {
        saveReserves(b);
        b.flags[mark::amphibious_assault] = 1;
        break;
      }
  }
}
void chooseShoreCasualty(State &s, BattleState &b) {
  auto hits = b.data.require("shore_hits").asArray();
  int index = b.data.require("shore_hit_index").asInt();
  while (index < static_cast<int>(hits.size())) {
    const auto &h = hits[index];
    std::vector<Id> eligible;
    for (const auto &v : h.require("eligible").asArray())
      if (s.units.contains(v.asString()))
        eligible.push_back(v.asString());
    if (eligible.empty()) {
      put(b, "shore_hit_index", V(static_cast<double>(++index)));
      continue;
    }
    const auto owner = nationNumber(s, h.require("owner").asString());
    if (const auto *proposal = b.data.find("shore_proposal");
        proposal && !proposal->asString().empty()) {
      auto consents = b.data.require("shore_consents").asObject();
      for (const auto &unit : eligible) {
        const auto nation = s.units.at(unit).owner;
        const auto player = world::commander(s, nation);
        if (player != world::commander(s, owner) && !consents.contains(player)) {
          O params{{"battle",V(b.id)}};
          if (s.isWorld()) params["proposed"]=proposal->asString();
          decision(
              s, nation, "naval_shore_consent", b.id,
              {action(s, nation, "naval_shore_accept", params),
               action(s, nation, "naval_shore_dispute", params)});
          return;
        }
      }
      const auto unit = proposal->asString();
      put(b, "shore_proposal", V(Id{}));
      if (s.units.contains(unit)) {
        auto &u = s.units.at(unit);
        if (ship(s, u) &&
            u.damage + 1 < s.definition->catalog->unit(u.type).maxHits)
          ++u.damage;
        else
          removePoliticalUnits(s, {unit});
      }
      put(b, "shore_hit_index", V(static_cast<double>(++index)));
      continue;
    }
    std::vector<Action> options;
    for (const auto &unit : eligible)
      options.push_back(action(s, owner, "naval_shore_casualty",
                               {{"battle", V(b.id)}, {"unit", V(unit)}}));
    decision(s, owner, "naval_shore_casualty", b.id, std::move(options));
    return;
  }
  beginAssaultLand(s, b.id);
}
void rollShore(State &s, BattleState &b) {
  A shots;
  std::vector<Id> defenders;
  for (const auto &[id, u] : s.units)
    if (u.zone == b.zone && !u.carriedBy && hostile(s, b.attacker, u.owner) &&
        (unitClass(s, u, knownUnitClasses(s).land) || isAircraft(s, u)))
      defenders.push_back(id);
  const auto water = b.data.require("sea").asString();
  auto faces=[&](const Id& facility,const FacilityState& f,const Id& shipId) {
    const auto& coast=s.isWorld()?zoneName(s,s.units.at(shipId).zone):water;
    if ((s.isWorld() && world::protectedZone(s,f.zone)) || flag(f.flags,MarkKey(mark::border,coast))) return true;
    if (const auto* metadata=s.definition->geography.find("facilities"))
      if (const auto* entry=metadata->find(facility))
        if (const auto* access=entry->find("sea_accesses"))
          for (const auto& v:access->asArray()) if (v.asString()==coast) return true;
    return false;
  };
  std::set<Id> attackingShips;
  for (const auto &v : b.data.require("bombarding").asArray()) {
    const auto id = v.asString();
    if (!s.units.contains(id))
      continue;
    auto &u = s.units.at(id);
    const auto stats = s.definition->catalog->stats(
        u.type, u.damage, catalogContext(s, u.owner, u.zone));
    if (!stats.bombardment)
      continue;
    u.commitments.insert(mark::shore_bombardment);
    u.turnFlags[MarkKey(mark::assault_zone, zoneName(s, b.zone))] = 1;
    attackingShips.insert(id);
    const bool fort=std::any_of(s.facilities.begin(),s.facilities.end(),[&](const auto& entry){
      const auto& f=entry.second;
      return f.zone==b.zone && f.type==knownFacilityTypes(s).fortification && !f.damage &&
          (s.isWorld()?faces(entry.first,f,id):flag(f.flags,MarkKey(mark::border,water)));
    });
    for (int n = 0; n < std::max(1, stats.bombardmentDice); ++n)
      shots.emplace_back(
          O{{"threshold", V(static_cast<double>(std::max(
                              1, *stats.bombardment - (fort ? 1 : 0))))},
            {"owner", V(nationName(s, b.defender))},
            {"eligible", ids(defenders)}});
  }
  for (const auto &c : assaultCargo(s, b))
    attackingShips.insert(*s.units.at(c).carriedBy);
  std::vector<Id> targets(attackingShips.begin(), attackingShips.end());
  if (const auto* count=b.data.find(world::battle::kamikaze);count && count->asInt()>0 && !targets.empty()) {
    const auto& profile=s.definition->rules.require("geography").require("rules").require("japan_kamikaze");
    for (int i=0;i<count->asInt();++i)
      shots.emplace_back(O{{"threshold",profile.require("attack")},{"owner",nationName(s,b.attacker)},
          {"eligible",ids(targets)},{"target",profile.require("target_selection").asArray().at(1)}});
  }
  for (auto &[id, f] : s.facilities)
    if (f.zone == b.zone && f.type == knownFacilityTypes(s).coastal_artillery && !f.damage) {
      auto exposed=targets;
      std::erase_if(exposed,[&](const Id& ship){return !faces(id,f,ship);});
      if (exposed.empty()) continue;
      const auto turn = static_cast<int>(s.clock.playerTurnSerial + 1);
      if (flag(f.flags, mark::coastal_fire_turn) != turn) {
        f.flags[mark::coastal_fire_turn] = turn;
        f.flags[mark::coastal_shots_used] = 0;
      }
      const int shotsAvailable =
          std::max(0, 3 - flag(f.flags, mark::coastal_shots_used));
      const int count =
          std::min(shotsAvailable, static_cast<int>(exposed.size()));
      f.flags[mark::coastal_shots_used] += count;
      for (int n = 0; n < count; ++n)
        shots.emplace_back(O{{"threshold", V(3.0)},
                             {"owner", V(nationName(s, b.attacker))},
                             {"eligible", ids(exposed)}});
    }
  put(b, "shore_shots", V(shots));
  b.stage = "amphibious_shore_roll";
  if (shots.empty()) {
    beginAssaultLand(s, b.id);
    return;
  }
  ChanceRequest request;
  request.id = b.id + "_shore";
  request.purpose = "naval_shore_roll";
  request.nation = nationName(s, b.attacker);
  request.continuation = b.id;
  request.dice.assign(shots.size(), DieSpec{});
  s.chance = std::move(request);
}
bool canBerth(const State &s, const UnitState &u, const Id &facility) {
  if (s.isWorld() && (world::escorting(u) || world::get(s,"sailed:"+u.id)==int(s.clock.playerTurnSerial+1) ||
       (isNation(s,u.owner,"usa") && world::income(s,"usa")<35))) return false;
  if (!ship(s, u) || u.carriedBy || !berth(u).empty() || unavailable(u))
    return false;
  for (const auto &[id, other] : s.units)
    if (movementController(s, other.owner) &&
        (flag(other.turnFlags, mark::air_in_flight) ||
         flag(other.turnFlags, mark::must_withdraw_from_chinese_gift)))
      return false;
  const auto &f = s.facilities.at(facility);
  if (f.damage || !s.territories.at(f.zone).possessor) return false;
  const auto possessor=*s.territories.at(f.zone).possessor;
  if (s.isWorld() && world::spanishPort(s,u.owner,possessor)) {
    if (!u.cargo.empty() && unitClass(s,u,knownUnitClasses(s).naval_transport)) return false;
  } else if (!friendly(s,u.owner,possessor)) {
    if (!s.isWorld() || !world::diplomacyAccess(s,u.owner,possessor) || !inSupply(s,u.owner,f.zone) ||
        (!u.cargo.empty() && world::option(s,"diplomatic_cargo").asString()=="empty")) return false;
    for (const auto& [id,other]:s.units)
      if (other.zone==f.zone && hostile(s,u.owner,other.owner)) return false;
  }
  if (facilityBlockaded(s, u.owner, facility))
    return false;
  const auto seas = navalFacilitySeaZones(s, facility);
  if (std::find(seas.begin(), seas.end(), u.zone) == seas.end())
    return false;
  if (unitClass(s, u, knownUnitClasses(s).submarine)) {
    if (f.type != knownFacilityTypes(s).submarine_base)
      return false;
  } else if (f.type != knownFacilityTypes(s).major_port && f.type != knownFacilityTypes(s).major_dockyard &&
             f.type != knownFacilityTypes(s).major_shipyard)
    return false;
  if (unitClass(s, u, knownUnitClasses(s).carrier) && !u.cargo.empty())
    return false;
  std::set<Id> assaults;
  for (const auto &[k, v] : u.turnFlags)
    if (v && k.base() == mark::assault_zone)
      assaults.insert(std::string(k.argument()));
  if (!assaults.empty() &&
      (assaults.size() != 1 || !assaults.contains(zoneName(s, f.zone)) ||
       *s.territories.at(f.zone).possessor != u.owner))
    return false;
  for (const auto &[key, value] : u.turnFlags)
    if (value && key.base() == mark::naval_strategic_destination &&
        std::string(key.argument()) != facility)
      return false;
  return true;
}
bool evacuationAttacker(const State& s,const UnitState& u) {
  if (!s.isWorld()) return true;
  if (u.carriedBy || flag(u.turnFlags,mark::naval_retreated) || flag(u.turnFlags,mark::submerged)) return false;
  if (world::option(s,"port_repeat").asString()=="all") return true;
  const int turn=static_cast<int>(s.clock.playerTurnSerial+1);
  return flag(u.turnFlags,mark::naval_combat_turn)!=turn && flag(u.turnFlags,mark::air_battle_turn)!=turn;
}

bool divertPortAircraft(State& s,BattleState& seaBattle) {
  if (!s.isWorld()) return false;
  const auto* answers=seaBattle.data.find(world::battle::diversions);
  for (const auto& [bid,b]:s.battles) {
    if (b.stage!="naval_declared" || !b.data.find("context") ||
        b.data.require("context").asString()!="port_attack") continue;
    for (const auto& id:b.attackers) {
      if (!s.units.contains(id) || (answers && answers->find(id))) continue;
      const auto& u=s.units.at(id);
      if (u.zone!=seaBattle.zone || !hostile(s,u.owner,seaBattle.defender) || !evacuationAttacker(s,u)) continue;
      const O params{{"battle",seaBattle.id},{"unit",id},{"port_order",bid},
                     {"facility",b.data.require("facility")},{"sea",zoneName(s,u.zone)}};
      decision(s,u.owner,"naval_evacuation_flight",seaBattle.id,{
          action(s,u.owner,"naval_intercept_evacuation",params),action(s,u.owner,"naval_keep_port_attack",params)});
      return true;
    }
  }
  return false;
}

void beginEvacuationCombat(State &s, const Id &facility) {
  for (const auto &id : s.battleOrder) {
    auto &b = s.battles.at(id);
    const auto *port = b.data.find("port_evacuation");
    if (port && port->asString() == facility && b.stage == "naval_declared") {
      if (divertPortAircraft(s,b)) return;
      s.flags[mark::immediate_naval_battles] = 1;
      beginNavalBattle(s, id);
      return;
    }
  }
}
void commitEvacuation(State &s, const Id &facility, int moved,
                      const A &selected) {
  std::map<std::pair<ZoneId, NationId>, std::vector<Id>> fleets;
  for (const auto &entry : selected) {
    const auto id = entry.require("unit").asString();
    const auto water = zoneNumber(s, entry.require("sea").asString());
    auto &u = s.units.at(id);
    require(berth(u) == facility && !unavailable(u),
            "Selected evacuation ship is no longer available");
    u.gameFlags.erase(MarkKey(mark::in_port, facility));
    u.zone = water;
    for (const auto &cargo : u.cargo)
      s.units.at(cargo).zone = water;
    fleets[{water, u.owner}].push_back(id);
  }
  for (const auto &[destination, defenders] : fleets) {
    const auto &[water, owner] = destination;
    const bool fight =
        std::any_of(s.units.begin(), s.units.end(), [&](const auto &entry) {
          const auto &u = entry.second;
          return u.zone == water && !u.carriedBy &&
                 hostile(s, owner, u.owner) && evacuationAttacker(s,u) &&
                 unitClass(s, u, knownUnitClasses(s).surface_warship);
        });
    if (!fight)
      continue;
    std::vector<Id> attackers;
    std::map<Id, ZoneId> origins;
    for (const auto &[id, u] : s.units)
      if (u.zone == water && hostile(s, owner, u.owner) && evacuationAttacker(s,u) &&
          (ship(s, u) || isAircraft(s, u))) {
        if (s.isWorld() && isAircraft(s,u) && std::any_of(s.battles.begin(),s.battles.end(),[&](const auto& entry){
          const auto& raid=entry.second;
          return raid.stage=="naval_declared" && raid.data.find("context") &&
                 raid.data.require("context").asString()=="port_attack" &&
                 std::find(raid.attackers.begin(),raid.attackers.end(),id)!=raid.attackers.end();
        })) continue;
        attackers.push_back(id);
        if (ship(s, u) && movementController(s, u.owner) &&
            u.commitments.contains(mark::combat_move) && !u.route.empty() &&
            u.route.back() == water) {
          const auto origin =
              u.route.size() > 1 ? u.route[u.route.size() - 2] : u.turnOrigin;
          if (sea(s, origin) && adjacent(s, origin, water) &&
              flag(u.turnFlags, MarkKey(mark::naval_last_origin, zoneName(s, origin))) ==
                  static_cast<int>(s.clock.playerTurnSerial + 1))
            origins[id] = origin;
        }
      }
    // RCL-014: ships slipping out defend against the enemy force at sea,
    // including when neither fleet owns the current calendar turn. Only a
    // real entry sea from this turn's Combat Movement permits naval retreat;
    // the damaged port does not create one for either fleet.
    const auto battle = registerNavalBattle(
        s, water, s.units.at(attackers.front()).owner, attackers, origins,
        V(O{{"context", V(Id("standard"))},
            {"defenders", V(ids(defenders))},
            {"port_evacuation", V(facility)},
            {"evacuated", V(static_cast<double>(moved + selected.size()))},
            {"evacuation_selection_complete", V(true)}}));
    s.battles.at(battle).flags[mark::immediate] = 1;
    s.flags[mark::immediate_naval_battles] = 1;
  }
  beginEvacuationCombat(s, facility);
}
void evacuationChoice(State &s, const Id &facility, int moved,
                      const A &selected = {}, const A &declined = {}) {
  if (!s.facilities.contains(facility))
    return;
  if (moved + selected.size() >= 3) {
    commitEvacuation(s, facility, moved, selected);
    return;
  }
  std::set<Id> chosen;
  NumberSet<NationId> finished;
  for (const auto &entry : selected)
    chosen.insert(entry.require("unit").asString());
  for (const auto &owner : declined)
    finished.insert(nationNumber(s, owner.asString()));
  std::vector<Action> options;
  NationId owner;
  for (const auto &[id, u] : s.units)
    if (berth(u) == facility && !unavailable(u) && !chosen.contains(id) &&
        !finished.contains(u.owner)) {
      if (!owner.valid())
        owner = u.owner;
      if (u.owner != owner)
        continue;
      for (const auto &water : navalFacilitySeaZones(s, facility))
        options.push_back(action(s, owner, "naval_evacuate_port",
                                 {{"facility", V(facility)},
                                  {"unit", V(id)},
                                  {"sea", V(zoneName(s, water))},
                                  {"moved", V(static_cast<double>(moved))},
                                  {"selected", V(selected)},
                                  {"declined", V(declined)}}));
    }
  if (options.empty()) {
    commitEvacuation(s, facility, moved, selected);
    return;
  }
  options.push_back(action(s, owner,
                           selected.empty() ? "naval_decline_evacuation"
                                            : "naval_finish_evacuation",
                           {{"facility", V(facility)},
                            {"moved", V(static_cast<double>(moved))},
                            {"selected", V(selected)},
                            {"declined", V(declined)}}));
  decision(s, owner, "naval_port_evacuation", facility, std::move(options));
}
// Puts a ship in port, unloading its own cargo there if asked.
void berthShip(State &s, const Id &id, const Id &facility, bool unload) {
  auto &u = s.units.at(id);
  s.flags[mark::naval_berthing] = 1;
  u.zone = s.facilities.at(facility).zone;
  u.gameFlags[MarkKey(mark::in_port, facility)] = 1;
  u.gameFlags.erase(mark::raider);
  u.commitments.erase(mark::raider);
  for (const auto &c : u.cargo)
    s.units.at(c).zone = u.zone;
  // Militia end their move ashore in their Home Country (RB), as port entry
  // requires of this port, so they land even when the rest of the cargo stays.
  auto cargo = u.cargo;
  for (const auto &c : cargo) {
    auto &v = s.units.at(c);
    if ((v.owner!=u.owner && !(s.isWorld() && world::sharesTurn(s,v.owner,u.owner))) ||
        (!unload && v.type != knownUnitTypes(s).militia))
      continue;
    detachCargo(s, id, c, u.zone);
    v.movementRemaining = 0;
    v.gameFlags[mark::port_unloaded_round] = s.clock.roundIndex + 1;
    v.commitments.insert(mark::transport_unloaded);
  }
}
// Entering port ends every other naval move and patrol return for the rest of
// the phase (NavalRules::actions), and Noncombat Movement then ends only once
// the patrols can land as the carriers stand. canBerth waits for aircraft in
// flight, so the moving side's airborne aircraft here are patrols, which every
// berth must leave landable as things stand. canBerth admits only empty carriers.
bool berthKeepsLandings(const State &s, const Id &id, const Id &facility) {
  if (!movingSideAirborne(s))
    return true;
  if (!unitClass(s, s.units.at(id), knownUnitClasses(s).carrier))
    return airLandingPlanAvailable(s);
  State probe = s.clone();
  berthShip(probe, id, facility, false);
  return airLandingPlanAvailable(probe);
}
} // namespace

void world::enterPort(State& s,const Id& ship,const Id& port,bool unload) {
  berthShip(s,ship,port,unload);
}
std::vector<Action> navalOperationActions(const State &s) {
  std::vector<Action> out;
  if (s.chance || !s.decisions.empty())
    return out;
  const bool active = activeBattle(s);
  if ((s.clock.phase == Phase::CombatMovement ||
       s.clock.phase == Phase::Combat) &&
      !active) {
    if (s.clock.phase == Phase::CombatMovement &&
        s.currentNation() == knownNations(s).japan &&
        flag(s.nations.at(nationNumber(s, "japan")).turnFlags, mark::surprise_attack_available)) {
      const auto &flags = s.nations.at(nationNumber(s, "japan")).turnFlags;
      const bool selected =
          std::any_of(flags.begin(), flags.end(), [](const auto &entry) {
            return entry.second &&
                   entry.first.base() == mark::surprise_attack_zone;
          });
      if (!selected)
        for (const auto zone : names(s).zones.numbers()) {
          if (!sea(s, zone))
            continue;
          bool target = false;
          for (const auto &[unit, u] : s.units)
            if (u.zone == zone &&
                flag(flags, MarkKey(mark::surprise_attack_target, nationName(s, u.owner))))
              target = true;
          for (const auto land : mapNeighbors(s, zone)) {
            if (s.territories.contains(land) &&
                s.territories.at(land).possessor &&
                flag(flags, MarkKey(mark::surprise_attack_target, nationName(s, *s.territories.at(land).possessor))))
              target = true;
          }
          if (target)
            out.push_back(action(s, nationNumber(s, "japan"), "naval_select_surprise_zone",
                                 {{"zone", V(zoneName(s, zone))}}));
        }
    }
    for (const auto &[id, u] : s.units) {
      if ((!movementController(s,u.owner) && !(s.isWorld() && s.clock.phase==Phase::CombatMovement &&
          world::alliedParticipant(s,u))) || unavailable(u))
        continue;
      if (s.clock.phase == Phase::Combat &&
          (!flag(u.turnFlags, mark::naval_screening_continuing) ||
           u.commitments.contains(mark::naval_combat)))
        continue;
      if (waitingOnScreening(s, id))
        continue;
      // Aircraft on Maritime Air Patrol attack only Enemy ships in their own
      // sea zone, in the Combat Phase (RB 9.3.1): see naval_patrol_attack.
      if (isAircraft(s, u) && !flag(u.gameFlags, mark::on_map) &&
          !u.commitments.contains(mark::combat) &&
          !u.commitments.contains(mark::air_battle) &&
          !flag(u.turnFlags, mark::air_in_flight)) {
        std::optional<std::map<ZoneId, std::vector<ZoneId>>> paths;
        const bool portPlane=u.type==knownUnitTypes(s).fighter || u.type==knownUnitTypes(s).jet_fighter ||
            u.type==knownUnitTypes(s).seaplane || u.type==knownUnitTypes(s).tactical_bomber ||
            u.type==knownUnitTypes(s).medium_bomber;
        if (s.isWorld() && portPlane && u.cargo.empty() && world::option(s,"port_approach").asString()=="either") {
          paths=combatPaths(s,id);
          for (const auto& [fid,f]:s.facilities) {
            if (!paths->contains(f.zone) || !knownFacilityTypes(s).naval(f.type)) continue;
            const auto defenders=portDefenders(s,fid,u.owner,f.zone);
            if (std::none_of(defenders.begin(),defenders.end(),[&](const auto& d){return ship(s,s.units.at(d));})) continue;
            const auto& path=paths->at(f.zone);
            if (landingAfter(s,id,path))
              out.push_back(action(s,s.currentNation(),"naval_port_attack",{{"unit",id},{"facility",fid},
                  {"zone",zoneName(s,f.zone)},{"path",ids(zoneNames(s,path))}}));
          }
        }
        for (const auto zone : names(s).zones.numbers()) {
          if (!sea(s, zone))
            continue;
          bool enemy = false;
          for (const auto &[other, v] : s.units)
            if (v.zone == zone && hostile(s, u.owner, v.owner) &&
                !v.carriedBy &&
                ((ship(s, v) && !unitClass(s, v, knownUnitClasses(s).submarine)) ||
                 isAircraft(s, v)))
              enemy = true;
          if (!paths)
            paths = combatPaths(s, id);
          const auto found = paths->find(zone);
          if (found == paths->end() || !landingAfter(s, id, found->second))
            continue;
          const auto &path = found->second;
          if (enemy && !world::partnerSeaAttack(s,u.owner,zone) && catalogStats(s, u.type, u.damage, u.owner).attack)
            out.push_back(action(
                s, s.currentNation(), "naval_air_attack",
                {{"unit", V(id)}, {"path", ids(zoneNames(s, path))}, {"sea", V(zoneName(s, zone))}}));
          if (!portPlane)
            continue;
          for (const auto &[fid, f] : s.facilities) {
            const auto accesses = navalFacilitySeaZones(s, fid);
            if (std::find(accesses.begin(), accesses.end(), zone) ==
                accesses.end())
              continue;
            const auto defenders = portDefenders(s, fid, u.owner, zone);
            if (std::none_of(
                    defenders.begin(), defenders.end(),
                    [&](const Id &d) { return ship(s, s.units.at(d)); }))
              continue;
            out.push_back(action(s, s.currentNation(), "naval_port_attack",
                                 {{"unit", V(id)},
                                  {"path", ids(zoneNames(s, path))},
                                  {"sea", V(zoneName(s, zone))},
                                  {"facility", V(fid)}}));
          }
        }
      }
      if ((!unitClass(s, u, knownUnitClasses(s).naval_transport) &&
           !(u.owner == knownNations(s).japan && u.type == knownUnitTypes(s).destroyer)) ||
          !sea(s, u.zone) || occupiedForAssault(s, u.owner, u.zone, {id}))
        continue;
      for (const auto &c : u.cargo) {
        // Militia may not be used by the Attacker (RB), from the sea either.
        if (!s.units.contains(c) || (s.units.at(c).owner != u.owner &&
            !(s.isWorld() && world::alliedLoad(s,u,s.units.at(c)))) ||
            !unitClass(s, s.units.at(c), knownUnitClasses(s).land) || s.units.at(c).type == knownUnitTypes(s).militia ||
            (s.isWorld() && s.units.at(c).type==knownUnitTypes(s).strategic_rocket) ||
            s.units.at(c).commitments.contains(mark::assault_declared) ||
            u.commitments.contains(mark::unloaded_noncombat))
          continue;
        for (const auto land : mapNeighbors(s, u.zone)) {
          if (!s.territories.contains(land) ||
              !landingPermitted(s,u,land) ||
              (!movementController(s,u.owner) && !world::overlord(s,land)) ||
              (!movementController(s,s.units.at(c).owner) && !world::overlord(s,land)) ||
              !s.territories.at(land).possessor ||
              (!hostile(s,u.owner,*s.territories.at(land).possessor) &&
               !(s.isWorld() && !politicallyFriendly(s,u.owner,*s.territories.at(land).possessor) &&
                 u.owner!=*s.territories.at(land).possessor && landAccess(s,u.owner,land,true))) ||
              (s.isWorld() && (!world::mayLand(s,u.zone,land) || !world::canEnter(s,u.owner,land,true))) ||
              !chineseMovementAllowed(s, u.owner, land) ||
              landAttackedByPartner(s, u.owner, land))
            continue;
          out.push_back(action(
              s, s.currentNation(), "naval_declare_assault",
              {{"transport", V(id)}, {"cargo", V(c)}, {"zone", V(zoneName(s, land))}}));
        }
      }
    }
  }
  if (s.clock.phase == Phase::Combat && !active) {
    for (const auto &[id, b] : s.battles)
      if (b.stage == "amphibious_declared" && !assaultCalledOff(s, b))
        out.push_back(action(s, s.currentNation(), "naval_begin_assault",
                             {{"battle", V(id)}}));
    for (const auto &[id, u] : s.units)
      if (movementController(s, u.owner) && flag(u.gameFlags, mark::on_map) &&
          !u.commitments.contains(mark::naval_combat)) {
        // A declared patrol attack waits for its battle to begin. Declaring it
        // again would join the same battle and change nothing, so it is not
        // offered twice.
        if (std::any_of(s.battles.begin(), s.battles.end(),
                        [&](const auto &entry) {
                          const auto &attackers = entry.second.attackers;
                          return std::find(attackers.begin(), attackers.end(),
                                           id) != attackers.end();
                        }))
          continue;
        bool enemy = false;
        for (const auto &[other, v] : s.units)
          if (v.zone == u.zone && ship(s, v) && hostile(s, u.owner, v.owner) &&
              (!s.isWorld() || (!flag(v.turnFlags,mark::submerged) && !flag(v.gameFlags,mark::submerged))))
            enemy = true;
        if (enemy && !world::partnerSeaAttack(s,u.owner,u.zone))
          out.push_back(action(s, s.currentNation(), "naval_patrol_attack",
                               {{"unit", V(id)}}));
      }
  }
  if (s.clock.phase == Phase::NonCombatMovement && !active)
    for (const auto &[id, u] : s.units)
      if (movementController(s, u.owner))
        for (const auto &[fid, f] : s.facilities)
          if (canBerth(s, u, fid) && berthKeepsLandings(s, id, fid) &&
              militiaCanLandFrom(s, {id}, {f.zone})) {
            out.push_back(action(
                s, s.currentNation(), "naval_enter_port",
                {{"unit", V(id)}, {"facility", V(fid)}, {"unload", V(false)}}));
            if (std::any_of(u.cargo.begin(), u.cargo.end(), [&](const Id& cargo) {
                  return s.units.at(cargo).owner==u.owner ||
                         (s.isWorld() && world::sharesTurn(s,s.units.at(cargo).owner,u.owner));
                }))
              out.push_back(action(s, s.currentNation(), "naval_enter_port",
                                   {{"unit", V(id)},
                                    {"facility", V(fid)},
                                    {"unload", V(true)}}));
          }
  if (s.clock.phase == Phase::PlaceUnits)
    for (const auto &[id, u] : s.units)
      if (flag(u.gameFlags, MarkKey(mark::captured_port_pending, nationName(s, s.currentNation()))))
        out.push_back(action(s, s.currentNation(), "naval_roll_capture",
                             {{"unit", V(id)}}));
  return out;
}

bool applyNavalOperationAction(State &s, const Action &a) {
  if (a.kind == "naval_select_surprise_zone") {
    s.nations.at(nationNumber(s, "japan")).turnFlags[MarkKey(mark::surprise_attack_zone, a.parameters.require("zone").asString())] =
        1;
    return true;
  }
  if (a.kind == "naval_air_attack" || a.kind == "naval_port_attack") {
    const auto id = a.parameters.require("unit").asString();
    const auto owner = s.units.at(id).owner;
    const auto origin = s.units.at(id).zone;
    const bool fromLand=a.parameters.find("zone")!=nullptr;
    const auto &waterName=a.parameters.require(fromLand?"zone":"sea").asString();
    const auto water=zoneNumber(s,waterName);
    const auto path = zoneNumbers(s, readIds(a.parameters.require("path")));
    require(airFlightKeepsLandings(s, id, path),
            "Naval air attack has no joint landing plan");
    moveAircraft(s, id, path);
    // This is a declared Combat attack, as with shared land/strategic air
    // missions. Keep its aircraft committed until the naval battle resolves.
    s.units.at(id).commitments.insert(mark::air_combat);
    O options{{"context", V(Id(a.kind == "naval_port_attack" ? "port_attack"
                                                             : "standard"))}};
    if (a.kind == "naval_port_attack") {
      const auto facility = a.parameters.require("facility").asString();
      options["facility"] = V(facility);
      options[fromLand?"zone":"sea"]=V(waterName);
      options["defenders"]=ids(portDefenders(s,facility,owner,water));
      if (s.isWorld() && world::option(s,"port_china").asString()=="war") {
        const auto target=s.facilities.at(facility).zone;
        const auto held=s.territories.at(target).possessor;
        if (held && hostile(s,owner,*held)) recordBombing(s,owner,target);
      }
    }
    registerNavalBattle(s, water, owner, {id}, {{id, origin}}, V(options));
    return true;
  }
  if (a.kind == "naval_patrol_attack") {
    const auto id = a.parameters.require("unit").asString();
    const auto &u = s.units.at(id);
    registerNavalBattle(
        s, u.zone, u.owner, {id}, {{id, u.zone}},
        V(O{{"context", V(Id("standard"))}, {"map_attack", V(true)}}));
    return true;
  }
  if (a.kind == "naval_declare_assault") {
    const auto t = a.parameters.require("transport").asString(),
               c = a.parameters.require("cargo").asString();
    const auto zone = zoneNumber(s, a.parameters.require("zone").asString());
    auto &transport = s.units.at(t);
    const auto lead=s.isWorld()?world::attackLeader(s,transport.owner,zone):transport.owner;
    require(!waitingOnScreening(s, t),
            "Continuing transport must wait for its screening battle to resolve");
    require(!occupiedForAssault(s, transport.owner, transport.zone, {t}),
            "Clear the launching sea before declaring the amphibious assault");
    require(s.units.at(c).carriedBy == t,
            "Assault cargo is not aboard transport");
    require(s.units.at(c).type != knownUnitTypes(s).militia, "Militia cannot attack");
    require(chineseMovementAllowed(s, transport.owner, zone),
            "Unevolved CCP and KMT attack only within Chinese Home Country");
    require(!landAttackedByPartner(s, transport.owner, zone), partnerAttackedLand);
    if (s.isWorld() && s.world.contains("landing_due:"+t)) {
      require(landingPermitted(s,transport,zone),"Surprise landing required first");
      s.world["surprise_beach"]=zoneName(s,zone);
      s.world.erase("landing_due:"+t);
    }
    transport.movementRemaining = 0;
    transport.commitments.insert(mark::unloaded_combat);
    transport.turnFlags[mark::naval_combat_unloaded] = 1;
    transport.turnFlags[mark::naval_unloaded] = 1;
    transport.turnFlags[MarkKey(mark::assault_zone, zoneName(s, zone))] = 1;
    s.units.at(c).commitments.insert(mark::assault_declared);
    BattleState *existing = nullptr;
    for (auto &[id, b] : s.battles)
      if (b.stage == "amphibious_declared" && b.zone == zone &&
          (b.attacker == lead || (s.isWorld() && world::jointFront(s,b.attacker,lead,zone))) &&
          b.data.require("sea").asString() == zoneName(s, transport.zone))
        existing = &b;
    if (!existing) {
      BattleState b;
      b.id = "amphibious_" + std::to_string(++s.flags[mark::amphibious_sequence]);
      b.zone = zone;
      b.attacker = lead;
      b.defender = *s.territories.at(zone).possessor;
      b.stage = "amphibious_declared";
      b.flags[mark::amphibious_preparation] = 1;
      b.data = V(O{{"sea", V(zoneName(s, transport.zone))},
                   {"cargo", V(A{})},
                   {"bombarding", V(A{})}});
      const auto id = b.id;
      s.battles.emplace(id, std::move(b));
      s.battleOrder.push_back(id);
      existing = &s.battles.at(id);
    }
    auto cargo = existing->data.require("cargo").asArray();
    require(std::none_of(cargo.begin(), cargo.end(),
                         [&](const V &v) { return v.asString() == c; }),
            "Cargo already declared");
    cargo.emplace_back(c);
    put(*existing, "cargo", V(cargo));
    if (s.isWorld()) world::recordCoalition(s,*existing,{c,t});
    recordLandAttack(s,lead,zone);
    return true;
  }
  if (a.kind == "naval_begin_assault") {
    auto &b = s.battles.at(a.parameters.require("battle").asString());
    require(
        !occupiedForAssault(s, b.attacker, zoneNumber(s, b.data.require("sea").asString()),
                            assaultTransports(s, b)),
        "Sea must be cleared before assault");
    b.stage = "amphibious_shore_selection";
    shoreChoice(s, b);
    return true;
  }
  if (a.kind == "naval_select_bombardment" ||
      a.kind == "naval_finish_shore_selection") {
    release(s, a);
    auto &b = s.battles.at(a.parameters.require("battle").asString());
    if (a.kind == "naval_finish_shore_selection") {
      if (!s.isWorld() || !world::offerKamikaze(s,b,true)) rollShore(s,b);
    } else {
      auto selected = b.data.require("bombarding").asArray();
      selected.push_back(a.parameters.require("unit"));
      put(b, "bombarding", V(selected));
      shoreChoice(s, b);
    }
    return true;
  }
  if (a.kind=="naval_kamikaze_shore") {
    release(s,a);
    auto& b=s.battles.at(a.parameters.require("battle").asString());
    world::commitKamikaze(s,a.parameters.require("count").asInt());
    put(b,world::battle::kamikaze,a.parameters.require("count"));
    rollShore(s,b);
    return true;
  }
  if (a.kind == "naval_shore_casualty") {
    release(s, a);
    const auto id = a.parameters.require("battle").asString();
    const auto unit = a.parameters.require("unit").asString();
    auto &b = s.battles.at(id);
    const auto &hit = b.data.require("shore_hits")
                          .asArray()
                          .at(b.data.require("shore_hit_index").asInt());
    std::set<Id> players;
    for (const auto &candidate : hit.require("eligible").asArray())
      if (s.units.contains(candidate.asString()))
        players.insert(
            world::commander(s, s.units.at(candidate.asString()).owner));
    if (!hit.find("targeted") && players.size() > 1 && !flag(b.flags, mark::shore_dispute_decided)) {
      put(b, "shore_proposal", V(unit));
      put(b, "shore_consents", V(O{}));
      chooseShoreCasualty(s, b);
      return true;
    }
    auto &u = s.units.at(unit);
    if (ship(s, u) &&
        u.damage + 1 < s.definition->catalog->unit(u.type).maxHits)
      ++u.damage;
    else
      removePoliticalUnits(s, {unit});
    b.flags.erase(mark::shore_dispute_decided);
    put(b, "shore_hit_index",
        V(static_cast<double>(b.data.require("shore_hit_index").asInt() + 1)));
    chooseShoreCasualty(s, b);
    return true;
  }
  if (a.kind == "naval_shore_accept" || a.kind == "naval_shore_dispute") {
    release(s, a);
    auto &b = s.battles.at(a.parameters.require("battle").asString());
    if (a.kind == "naval_shore_accept") {
      auto consents = b.data.require("shore_consents").asObject();
      consents[world::commander(s,nationNumber(s,a.nation))] = V(true);
      put(b, "shore_consents", V(consents));
      chooseShoreCasualty(s, b);
    } else {
      put(b, "shore_proposal", V(Id{}));
      const auto &hit = b.data.require("shore_hits")
                            .asArray()
                            .at(b.data.require("shore_hit_index").asInt());
      std::map<Id, Id> representatives;
      for (const auto &v : hit.require("eligible").asArray())
        if (s.units.contains(v.asString())) {
          const auto owner = s.units.at(v.asString()).owner;
          representatives[world::commander(s, owner)] = nationName(s, owner);
        }
      A nations;
      for (const auto &[player, nation] : representatives)
        nations.emplace_back(nation);
      put(b, "shore_disputing_nations", V(nations));
      ChanceRequest request{
          b.id + "_shore_dispute", "naval_shore_dispute", nationName(s, b.attacker), b.id, {}};
      request.dice.assign(nations.size(), DieSpec{});
      s.chance = std::move(request);
    }
    return true;
  }
  if (a.kind == "naval_enter_port") {
    const auto id = a.parameters.require("unit").asString(),
               f = a.parameters.require("facility").asString();
    require(canBerth(s, s.units.at(id), f), "Ship cannot enter this port");
    require(berthKeepsLandings(s, id, f), "Entering port leaves aircraft without a landing");
    require(militiaCanLandFrom(s, {id}, {s.facilities.at(f).zone}),
            "Entering port leaves militia unable to land in their Home Country");
    if (s.isWorld() && world::shoreGuns(s,{id},s.units.at(id).zone,s.facilities.at(f).zone,f,
        {{"task","port"},{"unit",id},{"facility",f},{"unload",a.parameters.require("unload")}})) return true;
    berthShip(s, id, f, a.parameters.require("unload").asBool());
    return true;
  }
  if (a.kind == "naval_roll_capture") {
    const auto id = a.parameters.require("unit").asString();
    s.chance = ChanceRequest{"capture_" + id,
                             "naval_port_capture",
                             s.currentNationName(),
                             id,
                             {DieSpec{}}};
    return true;
  }
  if (a.kind=="naval_intercept_evacuation" || a.kind=="naval_keep_port_attack") {
    release(s,a);
    const auto& unit=a.parameters.require("unit").asString();
    auto& encounter=s.battles.at(a.parameters.require("battle").asString());
    auto answers=encounter.data.find(world::battle::diversions)?encounter.data.require(world::battle::diversions).asObject():O{};
    const bool intercept=a.kind=="naval_intercept_evacuation";
    answers[unit]=intercept;
    put(encounter,world::battle::diversions,V(std::move(answers)));
    if (intercept) {
      const auto& id=a.parameters.require("port_order").asString();
      auto& ordered=s.battles.at(id);
      std::erase(ordered.attackers,unit);
      encounter.attackers.push_back(unit);
      if (ordered.attackers.empty()) eraseBattle(s,id);
    }
    beginEvacuationCombat(s,encounter.data.require("port_evacuation").asString());
    return true;
  }
  if (a.kind == "naval_evacuate_port" || a.kind == "naval_decline_evacuation" ||
      a.kind == "naval_finish_evacuation") {
    release(s, a);
    const auto &p = a.parameters;
    const auto facility = p.require("facility").asString();
    auto selected = p.find("selected") ? p.require("selected").asArray() : A{};
    auto declined = p.find("declined") ? p.require("declined").asArray() : A{};
    const int moved = p.find("moved") ? p.require("moved").asInt() : 0;
    if (a.kind == "naval_evacuate_port")
      selected.emplace_back(
          O{{"unit", p.require("unit")}, {"sea", p.require("sea")}});
    else
      declined.emplace_back(a.nation);
    evacuationChoice(s, facility, moved, selected, declined);
    return true;
  }
  return false;
}

bool applyNavalOperationChance(State &s, const ChanceRequest &r,
                               const ChanceOutcome &o) {
  if (r.purpose == "naval_shore_dispute") {
    auto &b = s.battles.at(r.continuation);
    const auto results = effectiveResults(r, o);
    const auto nations = b.data.require("shore_disputing_nations").asArray();
    const int top = *std::max_element(results.begin(), results.end());
    A tied;
    for (std::size_t i = 0; i < results.size(); ++i)
      if (results[i] == top)
        tied.push_back(nations[i]);
    if (tied.size() > 1) {
      put(b, "shore_disputing_nations", V(tied));
      auto again = r;
      again.dice.resize(tied.size());
      s.chance = again;
      return true;
    }
    const auto owner = nationNumber(s, tied.front().asString());
    const auto &hit = b.data.require("shore_hits")
                          .asArray()
                          .at(b.data.require("shore_hit_index").asInt());
    std::vector<Action> options;
    for (const auto &v : hit.require("eligible").asArray())
      if (s.units.contains(v.asString()))
        options.push_back(action(s, owner, "naval_shore_casualty",
                                 {{"battle", V(b.id)}, {"unit", v}}));
    b.flags[mark::shore_dispute_decided] = 1;
    if (options.empty())
      chooseShoreCasualty(s, b);
    else
      decision(s, owner, "naval_shore_casualty", b.id, std::move(options));
    return true;
  }
  if (r.purpose == "naval_shore_roll") {
    auto &b = s.battles.at(r.continuation);
    const auto result = effectiveResults(r, o);
    const auto shots = b.data.require("shore_shots").asArray();
    A hits;
    for (std::size_t i = 0; i < shots.size(); ++i)
      if (result[i] <= shots[i].require("threshold").asInt()) {
        auto hit=shots[i].asObject();
        if (const auto* target=shots[i].find("target");target && result[i]<=target->asInt()) {
            hit["owner"]="japan";
            hit["targeted"]=true;
        }
        hits.emplace_back(std::move(hit));
      }
    put(b, "shore_hits", V(hits));
    put(b, "shore_hit_index", V(0.0));
    b.stage = "amphibious_shore_casualties";
    chooseShoreCasualty(s, b);
    return true;
  }
  if (r.purpose == "naval_port_capture") {
    if (!s.units.contains(r.continuation))
      return true;
    if (effectiveResults(r, o).front() <= 9)
      removePoliticalUnits(s, {r.continuation});
    else {
      auto &u = s.units.at(r.continuation);
      const auto claimant = s.isWorld() && s.territories.contains(u.zone) ?
          s.territories.at(u.zone).possessor : std::nullopt;
      u.owner = claimant.value_or(nationNumber(s,r.nation));
      u.gameFlags.erase(MarkKey(mark::captured_port_pending, r.nation));
      if (flag(u.gameFlags, mark::skeleton_crew_until_own_turn) ||
          flag(u.gameFlags, mark::skeleton_crew))
        u.gameFlags[mark::skeleton_crew_until_own_turn] =
            navalCompletedTurns(s, u.owner) + 2;
      for (const auto &id : u.cargo)
        s.units.at(id).owner = u.owner;
    }
    return true;
  }
  return false;
}
bool assaultCalledOff(const State &s, const BattleState &b) {
  return s.clock.phase == Phase::Combat && b.stage == "amphibious_declared" &&
         flag(b.flags, mark::amphibious_preparation) &&
         (b.data.find(world::battle::standDown) ||
          occupiedForAssault(s, b.attacker, zoneNumber(s, b.data.require("sea").asString()),
                             assaultTransports(s, b)) ||
          assaultCargo(s, b).empty());
}
// Runs as a land battle begins, and first as the phase ends, before scrambled
// ships and aircraft return and clear the sea zone they held. The transports
// keep their assault markers, so the cargo stays aboard this turn.
void callOffUnclearedAssaults(State &s) {
  std::vector<Id> calledOff;
  for (const auto &[id, b] : s.battles)
    if (assaultCalledOff(s, b))
      calledOff.push_back(id);
  for (const auto &id : calledOff) {
    s.battles.erase(id);
    s.battleOrder.erase(
        std::remove(s.battleOrder.begin(), s.battleOrder.end(), id),
        s.battleOrder.end());
  }
}
bool navalOperationPhaseComplete(const State &s) {
  if (s.isWorld() && (s.clock.phase==Phase::CombatMovement || s.clock.phase==Phase::Combat)) {
    for (const auto& [key,where]:s.world) if (key.starts_with("landing_due:")) {
      const auto ship=key.substr(12);
      if (!s.units.contains(ship)) continue;
      const auto& unit=s.units.at(ship);
      if (flag(unit.turnFlags,mark::naval_retreated) || waitingOnScreening(s,ship) ||
          occupiedForAssault(s,unit.owner,unit.zone,{ship}) || unavailable(unit)) continue;
      if (s.clock.phase==Phase::Combat && (!flag(unit.turnFlags,mark::naval_screening_continuing) ||
           unit.commitments.contains(mark::naval_combat))) continue;
      if (std::none_of(unit.cargo.begin(),unit.cargo.end(),[&](const auto& id){
          const auto& child=s.units.at(id);
          return child.owner==unit.owner && child.type!=knownUnitTypes(s).militia &&
                 child.type!=knownUnitTypes(s).strategic_rocket && unitClass(s,child,knownUnitClasses(s).land);
      })) continue;
      for (const auto shore:mapNeighbors(s,unit.zone)) {
        if (!s.territories.contains(shore) || !landingPermitted(s,unit,shore)) continue;
        const auto holder=s.territories.at(shore).possessor;
        if (holder && hostile(s,unit.owner,*holder) && world::mayLand(s,unit.zone,shore) &&
            world::canEnter(s,unit.owner,shore,true) && !landAttackedByPartner(s,unit.owner,shore)) return false;
      }
    }
  }
  for (const auto &[id, b] : s.battles)
    if (flag(b.flags, mark::amphibious_preparation)) {
      if ((s.clock.phase == Phase::CombatMovement &&
           b.stage == "amphibious_declared") ||
          assaultCalledOff(s, b))
        continue;
      return false;
    }
  if (s.clock.phase == Phase::PlaceUnits)
    for (const auto &[id, u] : s.units)
      if (flag(u.gameFlags, MarkKey(mark::captured_port_pending, nationName(s, s.currentNation()))))
        return false;
  return true;
}
void finishNavalOperationPhase(State &s) {
  s.flags.erase(mark::naval_berthing);
  if (s.clock.phase == Phase::Combat) {
    std::vector<Id> lost;
    for (auto &[id, u] : s.units) {
      if (!unitClass(s, u, knownUnitClasses(s).naval))
        continue;
      Id origin;
      for (const auto &c : u.commitments)
        if (c.base() == mark::naval_scramble_origin)
          origin = std::string(c.argument());
      if (origin.empty())
        continue;
      if (!s.facilities.contains(origin) ||
          !s.territories.at(s.facilities.at(origin).zone).possessor ||
          !friendly(
              s, u.owner,
              *s.territories.at(s.facilities.at(origin).zone).possessor)) {
        lost.push_back(id);
        continue;
      }
      u.zone = s.facilities.at(origin).zone;
      u.gameFlags[MarkKey(mark::in_port, origin)] = 1;
      for (const auto &cargo : u.cargo)
        s.units.at(cargo).zone = u.zone;
      u.commitments.erase(MarkKey(mark::naval_scramble_origin, origin));
      u.commitments.erase(mark::naval_scrambled);
    }
    removePoliticalUnits(s, std::set<Id>(lost.begin(), lost.end()));
  }
}
void preparePortLandDefence(State &s, const Id &id) {
  auto &b = s.battles.at(id);
  if (flag(b.flags, mark::port_crew_prepared))
    return;
  const auto choices=b.data.find(world::battle::portCrews);
  std::vector<UnitState> crews;
  for (const auto &[shipId, u] : s.units)
    if (u.zone == b.zone && !berth(u).empty() &&
        hostile(s, b.attacker, u.owner) &&
        !flag(u.gameFlags, mark::skeleton_crew_until_own_turn) &&
        (u.type == knownUnitTypes(s).heavy_cruiser || u.type == knownUnitTypes(s).battlecruiser ||
         unitClass(s, u, knownUnitClasses(s).carrier) || u.type == knownUnitTypes(s).battleship ||
         u.type == knownUnitTypes(s).heavy_battleship)) {
      if (s.isWorld()) {
        if (flag(u.gameFlags,mark::skeleton_crew) || u.commitments.contains(mark::naval_scrambled)) continue;
        if (world::option(s,"port_crew").asString()=="choice") {
          const auto* accept=choices?choices->find(shipId):nullptr;
          if (!accept) {
            const O params{{"unit",shipId},{"battle",id},{"zone",zoneName(s,b.zone)}};
            decision(s,u.owner,"land_port_crew",id,{action(s,u.owner,"land_muster_crew",params),
                                                     action(s,u.owner,"land_keep_crew",params)});
            return;
          }
          if (!accept->asBool()) continue;
        }
      }
      UnitState crew;
      crew.id = "ship_crew_" + b.id + "_" + shipId;
      crew.type = knownUnitTypes(s).militia;
      crew.owner = u.owner;
      crew.zone = crew.turnOrigin = b.zone;
      crew.movementAllowance = crew.movementRemaining = 0;
      crew.gameFlags[MarkKey(mark::ship_crew, shipId)] = 1;
      crews.push_back(std::move(crew));
    }
  b.flags[mark::port_crew_prepared]=1;
  for (auto &u : crews) {
    if (s.isWorld()) {
      const auto parent=*u.gameFlags.argumentAfter(mark::ship_crew);
      s.units.at(parent).turnFlags[mark::naval_combat_turn]=static_cast<int>(s.clock.playerTurnSerial+1);
    }
    b.defenders.push_back(u.id);
    s.units.emplace(u.id, std::move(u));
  }
}
void resolveCapturedPorts(State &s, ZoneId landZone, NationId captor) {
  for (auto &[id, u] : s.units)
    if (u.zone==landZone && !berth(u).empty() && hostile(s,captor,u.owner))
      u.gameFlags[MarkKey(mark::captured_port_pending,s.isWorld()?s.currentNationName():nationName(s,captor))]=1;
}
void queueDamagedPortEvacuation(State &s, const Id &facility) {
  evacuationChoice(s, facility, 0);
}
void resumeDamagedPortEvacuation(State &s, const Id &facility, int moved) {
  if (moved >= 3) {
    beginEvacuationCombat(s, facility);
    return;
  }
  evacuationChoice(s, facility, moved);
}
void releaseAmphibiousReserves(State &s, const Id &battle) {
  auto &b = s.battles.at(battle);
  const auto *waiting = b.data.find("amphibious_waiting");
  if (!waiting || waiting->asArray().empty())
    return;
  const bool foothold =
      std::any_of(b.attackers.begin(), b.attackers.end(), [&](const Id &id) {
        return s.units.contains(id) && s.units.at(id).zone == b.zone &&
               unitClass(s, s.units.at(id), knownUnitClasses(s).land);
      });
  if (!foothold)
    return;
  const auto water = b.data.require("amphibious_sea").asString();
  auto origins = b.data.require("origins").asObject();
  const auto cargo = readIds(*waiting);
  for (const auto &id : cargo)
    if (s.units.contains(id) && s.units.at(id).carriedBy) {
      const auto transport = *s.units.at(id).carriedBy;
      if (!s.units.contains(transport))
        continue;
      detachCargo(s, transport, id, b.zone);
      auto &u = s.units.at(id);
      u.commitments.insert(mark::amphibious_assault);
      u.commitments.insert(mark::combat_move);
      u.movementRemaining = 0;
      b.attackers.push_back(id);
      origins[id]=V(s.isWorld()?zoneName(s,s.units.at(transport).zone):water);
    }
  put(b, "origins", V(origins));
  put(b, "amphibious_waiting", V(A{}));
}

} // namespace game::campaign
