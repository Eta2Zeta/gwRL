#include "game/movement.hpp"
#include "game/world.hpp"
#include "game/catalog.hpp"
#include "game/land_combat.hpp"
#include "game/naval.hpp"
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
template <class Message> void require(bool c, const Message &m) {
  if (!c)
    throw std::runtime_error(m);
}
bool flag(const Marks &f, const MarkKey &k) { return f.value(k) != 0; }
bool truth(const V &v, const Id &k) {
  const auto *p = v.find(k);
  return p && p->isBool() && p->asBool();
}
const V *profile(const State &s) {
  return s.definition->rules.find("movement_profile");
}
const V &node(const State &s, ZoneId zone) {
  return mapNode(s, zone);
}
const V *edge(const State &s, ZoneId a, ZoneId b) {
  return mapEdge(s, a, b);
}
std::set<Id> terrains(const V *v) {
  std::set<Id> out;
  if (!v || v->isNull())
    return out;
  if (v->isString()) {
    if (v->asString() != "normal")
      out.insert(v->asString());
  } else if (v->isArray())
    for (const auto &x : v->asArray())
      if (x.asString() != "normal")
        out.insert(x.asString());
  return out;
}
bool hostile(const State &s, NationId nation, NationId other) {
  return nation != other && s.nations.at(nation).atWarWith.contains(other);
}
bool logisticsFriendly(const State &s, NationId nation, NationId owner) {
  return nation == owner || politicallyFriendly(s, nation, owner) ||
         (s.isWorld() && world::diplomacyAccess(s,nation,owner)) ||
         controlledBy(s, owner, nation);
}
bool hostileFighterAt(const State &s, NationId nation, ZoneId zone) {
  if (auto *facts = positionFacts(s))
    return facts
        ->nationZones(PositionFacts::Fact::HostileFighterClassZones, nation,
                [&] {
                  NumberSet<ZoneId> zones;
                  for (const auto &[id, u] : s.units)
                    if (hostile(s, nation, u.owner) &&
                        unitClass(s, u, knownUnitClasses(s).fighter))
                      zones.insert(u.zone);
                  return zones;
                })
        .contains(zone);
  for (const auto &[id, u] : s.units)
    if (u.zone == zone && hostile(s, nation, u.owner) &&
        unitClass(s, u, knownUnitClasses(s).fighter))
      return true;
  return false;
}
bool restrictedTerrain(const std::set<Id> &t) {
  for (const auto &x :
       {"mountain", "desert", "jungle", "marsh", "tundra", "ice", "tundra_ice"})
    if (t.contains(x))
      return true;
  return false;
}
bool inHome(const State &s, NationId nation, ZoneId zone) {
  return nationFaction(s, nation).homeZones.contains(zone) ||
      (s.isWorld() && !nationFaction(s,nation).homeZones.empty() &&
       s.politics.capitals.contains(nation) && s.politics.capitals.at(nation)==zone);
}
bool damagedThisTurn(const State &s, const Id &id) {
  auto i = s.flags.find(MarkKey(mark::logistics_damaged_turn, id));
  return i != s.flags.end() &&
         i->second == static_cast<int>(s.clock.playerTurnSerial + 1);
}
const RailState *railLink(const State &s, ZoneId a, ZoneId b) {
  if (s.isWorld()) {
    const auto it = s.rails.find(railroadId(s, a, b));
    return it == s.rails.end() ? nullptr : &it->second;
  }
  for (const auto &[id, r] : s.rails)
    if ((r.endpointA == a && r.endpointB == b) ||
        (r.endpointB == a && r.endpointA == b))
      return &r;
  return nullptr;
}
bool hasRiver(const State &s, ZoneId a, ZoneId b) {
  const auto *e = edge(s, a, b);
  return e && truth(*e, "has_river");
}
bool narrow(const V *e) { return e && truth(*e, "narrow_crossing"); }
bool continuousInfrastructure(const State &s, const Id &id) {
  auto i = s.flags.find(MarkKey(mark::logistics_start_damaged, id));
  return (i == s.flags.end() || i->second == 0) && !damagedThisTurn(s, id);
}
bool strategicPermission(const State &s, NationId nation, ZoneId zone) {
  const auto owner = s.territories.at(zone).possessor;
  if (!owner)
    return false;
  if (*owner == nation)
    return true;
  if (!politicallyFriendly(s, nation, *owner))
    return false;
  if (s.isWorld()) return world::railAccess(s,nation,*owner);
  if (s.nations.at(nation).player == s.nations.at(*owner).player)
    return true;
  return flag(s.nations.at(*owner).turnFlags, MarkKey(mark::rail_permission, nationName(s, nation)));
}
bool opposingFortification(const State &s, NationId nation, ZoneId from,
                           ZoneId to) {
  if (!s.territories.at(to).possessor ||
      !hostile(s, nation, *s.territories.at(to).possessor))
    return false;
  for (const auto &[id, f] : s.facilities)
    if (f.zone == to && f.type == knownFacilityTypes(s).fortification) {
      if (truth(node(s, to), "is_city") || (s.isWorld() && world::protectedZone(s,to)) ||
          flag(f.flags, MarkKey(mark::border, zoneName(s, from))))
        return true;
      const auto *metadata = s.definition->geography.find("facilities");
      const auto *spec = metadata ? metadata->find(id) : nullptr;
      if (spec)
        if (const auto *protectedBorders = spec->find("land_accesses"))
          for (const auto &x : protectedBorders->asArray())
            if (x.asString() == zoneName(s, from))
              return true;
    }
  return false;
}
// The argument of the rail_used mark that counts the active player's rail
// moves in a region: <player>:<region>.
std::string railCounter(const State &s, const Id &region) {
  return politicalPlayer(s, s.currentNation()) + ":" + region;
}
int navalRange(const State &s, const FacilityState &f) {
  return knownFacilityTypes(s).major(f.type) ? 4 : 2;
}
bool narrowBlocked(const State &s, NationId nation, const V &e, bool combat,
                   ZoneId target) {
  if (combat)
    for (const auto &[id, f] : s.facilities)
      if (f.zone == target && f.type == knownFacilityTypes(s).coastal_artillery)
        return true;
  const auto *seas = e.find("narrow_crossing_sea_zones");
  if (!seas)
    return true;
  for (const auto &seaName : seas->asArray()) {
    const auto sea = findZone(s, seaName.asString());
    for (const auto &[id, u] : s.units)
      if (sea && u.zone == *sea && hostile(s, nation, u.owner)) {
        if (unitClass(s, u, knownUnitClasses(s).surface_warship) ||
            (unitClass(s, u, knownUnitClasses(s).submarine) && !flag(u.turnFlags, mark::submerged)) ||
            u.commitments.contains(mark::maritime_air_patrol) ||
            flag(u.turnFlags, mark::on_map))
          return true;
      }
  }
  return false;
}
// The argument of the crossing_used mark that counts the units crossing a
// narrow crossing: its id, or its two zones.
Id crossingCounter(const State &s, const V &e, ZoneId a, ZoneId b) {
  const auto *id = e.find("narrow_crossing_id");
  return id ? id->asString() : zoneName(s, std::min(a, b)) + "__" + zoneName(s, std::max(a, b));
}
Action movementAction(const State &s, const RouteRequest &r) {
  A path;
  for (const auto z : r.path)
    path.emplace_back(zoneName(s, z));
  O parameters{{"unit", V(r.unit)},
               {"path", V(path)},
               {"mode", V(toString(r.mode))},
               {"combat", V(r.combat)}};
  if (r.towed)
    parameters["towed"] = V(*r.towed);
  V params(std::move(parameters));
  const auto &u = s.units.at(r.unit);
  return {"move_" + contentDigest(canonicalJson(params)),
          "movement_route",
          politicalPlayer(s, u.owner),
          nationName(s, u.owner),
          std::nullopt,
          std::move(params)};
}
RouteRequest requestFrom(const State &s, const Action &a) {
  RouteRequest r;
  r.unit = a.parameters.require("unit").asString();
  for (const auto &x : a.parameters.require("path").asArray())
    r.path.push_back(zoneNumber(s, x.asString()));
  r.mode = parseMovementMode(a.parameters.require("mode").asString());
  r.combat = a.parameters.require("combat").asBool();
  if (const auto *towed = a.parameters.find("towed"))
    r.towed = towed->asString();
  return r;
}
// A combat land move attacks, registering a battle, when its target has no
// possessor or one that is neither the mover nor politically friendly to it.
bool landRouteAttacks(const State &s, NationId owner, const RouteRequest &r) {
  const auto possessor = s.territories.at(r.path.back()).possessor;
  return r.combat && (!possessor || (*possessor != owner &&
                                     !politicallyFriendly(s, owner, *possessor)));
}
} // namespace

std::string toString(MovementMode m) {
  switch (m) {
  case MovementMode::Ordinary:
    return "ordinary";
  case MovementMode::Blitz:
    return "blitz";
  case MovementMode::StrategicRail:
    return "strategic_rail";
  case MovementMode::StrategicRiver:
    return "strategic_river";
  case MovementMode::NarrowCrossing:
    return "narrow_crossing";
  }
  throw std::runtime_error("Unknown movement mode");
}
MovementMode parseMovementMode(const std::string &s) {
  for (auto m : {MovementMode::Ordinary, MovementMode::Blitz,
                 MovementMode::StrategicRail, MovementMode::StrategicRiver,
                 MovementMode::NarrowCrossing})
    if (toString(m) == s)
      return m;
  throw std::runtime_error("Unknown movement mode: " + s);
}
bool unitClass(const State &s, const UnitState &u, UnitClassId c) {
  return s.definition->catalog->unit(u.type).classes.contains(c);
}
bool movementController(const State &s, NationId nation) {
  return nation == s.currentNation() ||
         controlledBy(s, nation, s.currentNation()) ||
         (nation == knownNations(s).dadao && s.currentNation() == knownNations(s).japan &&
          flag(s.nations.at(nation).gameFlags,
               mark::direct_axis_control_after_japan_surrender));
}
bool landAccess(const State &s, NationId nation, ZoneId zone, bool combat) {
  if (!s.territories.contains(zone) || (s.isWorld() && !world::canEnter(s,nation,zone,combat)))
    return false;
  const auto owner = s.territories.at(zone).possessor;
  if (owner && (*owner == nation || politicallyFriendly(s, nation, *owner)))
    return true;
  if (!combat)
    return false;
  // The holder must be an enemy already, or one this attack may declare war
  // on; a controlled minor power may declare war on nobody (RB 4.5).
  if (s.isWorld() && world::limitedAttack(s,nation,zone)) return true;
  if (owner && !hostile(s, nation, *owner) &&
      ((controlledBy(s, nation, s.currentNation()) &&
          !(s.isWorld() && (world::commonwealth(s,nation) || isNation(s,nation,"free_france")))) ||
       !mayDeclareWar(s, nation, *owner, DeclarationMode::LandAttack).allowed))
    return false;
  // An attack on land that was Chinese at the start also declares war on all
  // of China outside the attacker's alliance, whoever holds the land or if
  // nobody does (RB 4.9, RCL-022); every attacker may make it.
  return true;
}
bool aircraftFlightAccess(const State &s, NationId nation, ZoneId zone,
                          bool combat) {
  if (s.isWorld() && !world::canEnter(s,nation,zone,combat,true)) return false;
  if (!chineseMovementAllowed(s, nation, zone))
    return false;
  if (!s.territories.contains(zone)) {
    if (node(s, zone).require("type").asString() != "sea")
      return false;
    return combat || !hostileFighterAt(s, nation, zone);
  }
  const auto owner = s.territories.at(zone).possessor;
  if (!owner)
    return true;
  if (*owner == nation || politicallyFriendly(s, nation, *owner) ||
      controlledBy(s, *owner, nation))
    return true;
  if (!hostile(s, nation, *owner))
    return false;
  return combat || !hostileFighterAt(s, nation, zone);
}
bool heldSinceTurnStart(const State &s, NationId nation, ZoneId zone,
                        bool allowFriendly) {
  const auto t = s.territories.find(zone);
  const auto start = s.turnStart.possessions.find(zone);
  if (t == s.territories.end() || start == s.turnStart.possessions.end() ||
      !t->second.possessor || t->second.possessor != start->second)
    return false;
  const auto changed = t->second.flags.find(mark::last_possession_change_turn);
  if (changed != t->second.flags.end() &&
      changed->second == static_cast<int>(s.clock.playerTurnSerial))
    return false;
  return *t->second.possessor == nation ||
         (allowFriendly && logisticsFriendly(s, nation, *t->second.possessor));
}
bool enterableThisTurn(const State &s, NationId nation, ZoneId zone,
                       bool allowFriendly) {
  if (heldSinceTurnStart(s, nation, zone, allowFriendly))
    return true;
  const auto t = s.territories.find(zone);
  if (t == s.territories.end() || !t->second.possessor)
    return false;
  const auto aligned = t->second.flags.find(mark::aligned_turn);
  if (aligned == t->second.flags.end() ||
      aligned->second != static_cast<int>(s.clock.playerTurnSerial))
    return false;
  return *t->second.possessor == nation ||
         (allowFriendly && logisticsFriendly(s, nation, *t->second.possessor));
}
bool heldSinceNationTurnStart(const State &s, NationId nation, ZoneId zone,
                              bool allowFriendly) {
  const auto t = s.territories.find(zone);
  if (t == s.territories.end() || !t->second.possessor ||
      !s.nations.contains(nation))
    return false;
  if (*t->second.possessor != nation &&
      (!allowFriendly || !logisticsFriendly(s, nation, *t->second.possessor)))
    return false;
  const auto changed = t->second.flags.find(mark::last_possession_change_turn);
  if (changed == t->second.flags.end())
    return true;
  const auto ownStart =
      s.nations.at(nation).gameFlags.find(mark::logistics_last_turn_start);
  return ownStart != s.nations.at(nation).gameFlags.end() &&
         changed->second + 1 < ownStart->second;
}
BorderApproach borderApproach(const State &s, ZoneId from, ZoneId to) {
  BorderApproach out;
  out.from = from;
  out.to = to;
  out.nodeTerrain = terrains(node(s, to).find("terrain"));
  const auto *e = edge(s, from, to);
  require(e, "Nonadjacent approach edge");
  out.borderTerrain = terrains(e->find("border_terrain"));
  const auto *r = e->find("river_crossing");
  out.riverKnown = r && r->isBool();
  out.river = out.riverKnown && r->asBool();
  if (!out.riverKnown)
    if (const auto *p = profile(s))
      for (const auto &review : p->require("river_crossings").asArray())
        if (review.require("from").asString() == zoneName(s, from) &&
            review.require("to").asString() == zoneName(s, to)) {
          out.river = review.require("river_crossing").asBool();
          out.riverKnown = true;
          break;
        }
  return out;
}
bool railGaugeChange(const State &s, ZoneId a, ZoneId b) {
  const auto *e = edge(s, a, b);
  const auto *raw = e ? e->find("gauge_change") : nullptr;
  if ((!e || !truth(*e, "railway_connection")) && railLink(s, a, b)) {
    static const std::set<Id> broad{"brazil", "spain", "spanish_nationalists", "spanish_republicans", "finland",
                             "mongolia", "tannu_tuva", "ussr"};
    return broad.contains(nationName(s, originalNation(s, a))) !=
           broad.contains(nationName(s, originalNation(s, b)));
  }
  if (raw && raw->isBool())
    return raw->asBool();
  if (const auto *p = profile(s))
    for (const auto &r : p->require("rail_gauges").asArray()) {
      const auto &ends = r.require("endpoints").asArray();
      const auto &first = zoneName(s, a), &second = zoneName(s, b);
      if ((ends[0].asString() == first && ends[1].asString() == second) ||
          (ends[0].asString() == second && ends[1].asString() == first))
        return r.require("gauge_change").asBool();
    }
  throw std::runtime_error("Unreviewed railroad gauge at " + zoneName(s, a) + " -> " + zoneName(s, b));
}
bool railUndamaged(const State &s, ZoneId from, ZoneId to, bool since) {
  const auto *r = railLink(s, from, to);
  if (!r) {
    // World setup creates all printed track. A missing link has been
    // destroyed by Scorched Earth (RB pp98, 104, RCL-039).
    if (s.isWorld()) return false;
    const auto *e = edge(s, from, to);
    return e && truth(*e, "railway_connection") && !truth(*e, "rail_through_impassable");
  }
  for (const auto &[endpoint, d] : r->damageByEndpoint)
    if (d > 0)
      return false;
  if (since) {
    if (!continuousInfrastructure(s, r->id))
      return false;
    const auto i = s.flags.find(MarkKey(mark::logistics_rail_created_turn, r->id));
    if (i != s.flags.end() && i->second == static_cast<int>(s.clock.playerTurnSerial + 1))
      return false;
  }
  return true;
}
bool riverRouteAvailable(const State &s, NationId nation, ZoneId from,
                         ZoneId to) {
  if (!hasRiver(s, from, to))
    return false;
  const auto *e = edge(s, from, to);
  if (const auto *banks = e->find("river_banks"))
    for (const auto &z : banks->asArray()) {
      const auto bank = findZone(s, z.asString());
      const auto i = bank ? s.territories.find(*bank) : s.territories.end();
      if (i == s.territories.end())
        return false;
      if (i->second.possessor && hostile(s, nation, *i->second.possessor))
        return false;
    }
  // A river forming this edge cannot be used along an enemy-held bank.
  for (const auto &z : {from, to})
    if (s.territories.at(z).possessor &&
        hostile(s, nation, *s.territories.at(z).possessor))
      return false;
  return true;
}
Id railRegion(const State &s, ZoneId zoneNumber) {
  const auto &zone = zoneName(s, zoneNumber);
  const auto *rg = s.definition->geography.find("rail_geography");
  const auto *memberships = rg ? rg->find("memberships") : nullptr;
  const auto *entry = memberships ? memberships->find(zone) : nullptr;
  if (entry && entry->isString())
    return entry->asString();
  if (const auto *p = profile(s))
    if (const auto *region = p->require("rail_regions").find(zone))
      return region->asString();
  if (s.isWorld() && rg) {
    const auto* record = rg->require("unassigned").find(zone);
    if (record && record->require("status").asString() == "awaiting_ruling")
      return world::option(s, "australia").asString();
    if (record && record->require("status").asString() == "construction_only") {
      if (zone == "land_panama") return world::option(s, "panama").asString();
      if (zone == "land_haiti" || zone == "land_dominican_republic") return "north_america";
      return world::option(s, "island_rail").asString();
    }
  }
  throw std::runtime_error("Unreviewed rail region for " + zone);
}
int regionalRailCapacity(const Id &r) {
  static const std::map<Id, int> capacities{
      {"north_america", 4}, {"south_america", 1}, {"europe", 4},
      {"soviet_union", 2},  {"africa", 1},        {"middle_east", 1},
      {"asia", 1}, {"separate", 1}, {"none", 0}};
  return capacities.at(r);
}
int strategicRailCapacity(const State& s,const Id& region) {
  if (region=="none") return 0;
  int limit=regionalRailCapacity(region);
  if (hasTechnology(s,s.currentNation(),knownTechnologies(s).improved_logistics)) ++limit;
  if (s.isWorld()) {
    limit+=world::get(s,"movement_bonus:"+s.currentNationName());
    if (region=="africa" && world::commonwealth(s.currentNationName()))
      limit+=world::get(s,"african_rail");
  }
  return limit;
}
int strategicRailUsed(const State& s,const Id& region) {
  const auto& active=s.nations.at(s.currentNation());
  const auto counter=railCounter(s,region);
  return active.turnFlags.value(MarkKey(mark::rail_used,counter));
}
bool blitzPairValid(const State &s, const UnitState &u, ZoneId from,
                    ZoneId to) {
  if (u.type == knownUnitTypes(s).light_armor || u.type == knownUnitTypes(s).medium_armor || u.type == knownUnitTypes(s).t_34 ||
      u.type == knownUnitTypes(s).heavy_armor || u.type == knownUnitTypes(s).tiger_i ||
      u.type == knownUnitTypes(s).panzergrenadier)
    return true;
  for (const auto &link : u.commitments)
    if (link.base() == mark::blitz_with) {
      const auto armor = s.units.find(std::string(link.argument()));
      return armor != s.units.end() && armor->second.zone == to &&
             armor->second.commitments.contains(MarkKey(mark::blitz_from, zoneName(s, from))) &&
             armor->second.commitments.contains(MarkKey(mark::blitz_to, zoneName(s, to)));
    }
  return false;
}
bool friendlyLand(const State &s, NationId nation, ZoneId zone) {
  const auto owner = s.territories.at(zone).possessor;
  return owner && (*owner == nation || politicallyFriendly(s, nation, *owner));
}

// Empty channel name means that a rail leg or the start allows any river.
// Parallel channels can lead to different destinations at the next border.
static std::set<Id> waterLinks(const State& s, ZoneId a, ZoneId b) {
  const auto* link = edge(s,a,b);
  std::set<Id> out;
  if (link) {
    if (const auto* id = link->find("river_channel_id")) out.insert(id->asString());
    if (const auto* ids = link->find("river_channel_ids"))
      for (const auto& id : ids->asArray()) out.insert(id.asString());
  }
  return out;
}

// A route may pass through a zone where this piece cannot stop.
struct RailArrival {
  std::set<Id> channels;
  bool mayStop{true};
  bool specialFactory{};
};

static RouteResult validateSingleRoute(const State &s, const RouteRequest &r,
                                       RailArrival *arrival = nullptr, const UnitState *factory = nullptr,
                                       bool ignoreGauge = false) {
  RouteResult out;
  auto fail = [&](const std::string &why) {
    out.reason = why;
    return out;
  };
  const auto it = s.units.find(r.unit);
  if (!factory && it == s.units.end())
    return fail("Unknown unit");
  const auto &u = factory ? *factory : it->second;
  if (!movementController(s, u.owner))
    return fail("Not this nation's movement turn");
  for (const auto &[id, battle] : s.battles)
    if (!flag(battle.flags, mark::finished) && !flag(battle.flags, mark::capture_done) &&
        std::find(battle.attackers.begin(), battle.attackers.end(), u.id) != battle.attackers.end())
      return fail("Unit is committed to an unresolved battle");
  if (u.carriedBy)
    return fail("Cargo must be moved by its transport");
  if (flag(u.turnFlags, mark::naval_unloaded) ||
      flag(u.turnFlags, mark::air_transport_unloaded) ||
      u.commitments.contains(mark::transport_unloaded) ||
      (u.gameFlags.contains(mark::port_unloaded_round) &&
       u.gameFlags.at(mark::port_unloaded_round) == s.clock.roundIndex + 1))
    return fail("Transported units cannot move further after unloading");
  if (flag(u.turnFlags, mark::repairing) || u.commitments.contains(mark::repair))
    return fail("Unit is committed to repair");
  if (u.commitments.contains(mark::attrition))
    return fail("Artillery used an attrition attack this turn");
  if (flag(u.turnFlags, mark::placed_this_turn))
    return fail("Newly placed units cannot move this turn");
  if (r.path.size() < 2 || r.path.front() != u.zone)
    return fail("Route must start at the unit's current zone");
  const bool strategic = r.mode == MovementMode::StrategicRail ||
                         r.mode == MovementMode::StrategicRiver;
  if (strategic) {
    if (s.clock.phase != Phase::NonCombatMovement || r.combat)
      return fail("Strategic rail is noncombat movement");
    if (!u.route.empty() || u.commitments.contains(mark::combat_move) ||
        flag(u.turnFlags, mark::strategic_moved))
      return fail("Unit already moved this turn");
  } else {
    if (!unitClass(s, u, knownUnitClasses(s).land))
      return fail("Ordinary land movement requires a land unit");
    if (r.combat && s.clock.phase != Phase::CombatMovement &&
        !(r.mode == MovementMode::Blitz && s.clock.phase == Phase::Combat))
      return fail("Combat movement phase required");
    if (!r.combat && s.clock.phase != Phase::NonCombatMovement)
      return fail("Noncombat movement phase required");
    if (!r.combat && u.commitments.contains(mark::combat_move) &&
        !flag(u.turnFlags, mark::must_withdraw_from_chinese_gift))
      return fail("Unit combat moved this turn");
  }
  if (!strategic && (!u.movementRemaining || *u.movementRemaining <= 0))
    return fail("No movement remaining");
  if (unitClass(s, u, knownUnitClasses(s).naval) ||
      (strategic && !unitClass(s, u, knownUnitClasses(s).land) && !unitClass(s, u, knownUnitClasses(s).aircraft) &&
       !unitClass(s, u, knownUnitClasses(s).rocket)))
    return fail("Unit cannot use strategic rail");
  if (u.type == knownUnitTypes(s).militia) {
    if (!inHome(s, u.owner, r.path.front()))
      return fail("Militia must start in its Home Country");
    if (!inHome(s, u.owner, r.path.back())) {
      if (strategic && arrival) arrival->mayStop=false;
      else return fail("Militia must end in its Home Country");
    }
  }
  if (r.mode == MovementMode::Blitz &&
      (!flag(u.turnFlags, mark::blitz_eligible) ||
       flag(u.turnFlags, mark::crossed_enemy_fortification) ||
       u.commitments.contains(mark::amphibious_assault)))
    return fail("Unit is not eligible to blitz");
  if (r.mode == MovementMode::Blitz &&
      !blitzPairValid(s, u, r.path.front(), r.path.back()))
    return fail(
        "Blitz companion must follow its paired armor to the same target");
  NumberSet<ZoneId> seen{r.path.front()};
  const bool continuous = strategic && s.isWorld() && world::option(s,"rivers").asString()=="continuous";
  std::set<Id> channels;
  for (std::size_t i = 1; i < r.path.size(); ++i) {
    const auto a = r.path[i - 1];
    const auto b = r.path[i];
    if (!s.territories.contains(a) || !s.territories.contains(b))
      return fail("Land route left the selected map");
    if (!chineseMovementAllowed(s, u.owner, b))
      return fail("Unevolved CCP and KMT stay within Chinese Home Country");
    if (!seen.insert(b).second)
      return fail("Land routes cannot contain loops");
    const auto *e = edge(s, a, b);
    if (!e && !railLink(s, a, b))
      return fail("Nonadjacent land route");
    const bool barrierRail = e && truth(*e, "rail_through_impassable");
    if ((e && !passableLandBorder(s, a, b) &&
         !(barrierRail && r.mode == MovementMode::StrategicRail)) ||
        terrains(node(s, b).find("terrain")).contains("impassable"))
      return fail("Impassable land boundary");
    if (narrow(e) && r.mode != MovementMode::NarrowCrossing)
      return fail("Narrow crossing requires its own movement mode");
    if (strategic) {
      if (!heldSinceTurnStart(s, u.owner, b) ||
          !strategicPermission(s, u.owner, b))
        return fail("Strategic destination must be continuously possessed with "
                    "permission");
      const bool river = !barrierRail && riverRouteAvailable(s, u.owner, a, b);
      if (!river && !railUndamaged(s, a, b))
        return fail("No undamaged railroad or usable river");
      if (r.mode == MovementMode::StrategicRiver && !river)
        return fail("This route is not a river route");
      if (!river && railGaugeChange(s, a, b) && !ignoreGauge &&
          !hasTechnology(s, u.owner, knownTechnologies(s).improved_logistics))
        return fail("Gauge change requires Improved Logistics");
      if (continuous) {
        const bool rail = r.mode != MovementMode::StrategicRiver && railUndamaged(s,a,b) &&
            (!railGaugeChange(s,a,b) || ignoreGauge ||
             hasTechnology(s,u.owner,knownTechnologies(s).improved_logistics));
        auto next = river ? waterLinks(s,a,b) : std::set<Id>{};
        if (!channels.empty())
          std::erase_if(next,[&](const Id& id){return !channels.contains(id);});
        if (rail) next.clear();
        else if (next.empty()) return fail("No continuous waterway between rail legs");
        channels = std::move(next);
      }
      out.regions.insert(railRegion(s, a));
      out.regions.insert(railRegion(s, b));
    } else {
      if (!landAccess(s, u.owner, b, r.combat))
        return fail("Land access is prohibited");
      const bool friendly = friendlyLand(s, u.owner, b);
      if (!friendly && i + 1 < r.path.size())
        return fail("Enemy land ends ordinary movement; resolve combat before "
                    "blitzing");
      if (s.isWorld() && !friendly && u.type==knownUnitTypes(s).strategic_rocket) {
        bool supported=false;
        for (const auto& [id,battle]:s.battles)
          if (battle.zone==b && battle.attacker==u.owner && battle.stage=="awaiting_combat_rules" &&
              !battle.flags.value(mark::attrition))
            for (const auto& name:battle.attackers)
              if (s.units.contains(name) && unitClass(s,s.units.at(name),knownUnitClasses(s).land) &&
                  !unitClass(s,s.units.at(name),knownUnitClasses(s).rocket)) supported=true;
        if (!supported) return fail("Commit a land unit before sending rockets into enemy territory");
      }
      if (!friendly && u.type == knownUnitTypes(s).militia &&
          (!s.isWorld() || !world::militiaAttack(s,u.owner,b)))
        return fail("Militia need a land partner in Soviet Home Country");
      if (s.isWorld() && r.combat && isNation(s,u.owner,"ussr") && !world::germanTargetAllowed(s,b))
        return fail("Soviet counterattack already committed");
      if (s.isWorld() && i+1<r.path.size() && world::secondSequence(s) &&
          !enterableThisTurn(s,u.owner,b)) return fail("Blitzkrieg cannot transit a fresh conquest");
      if (!friendly && r.combat && landAttackedByPartner(s, u.owner, b))
        return fail(partnerAttackedLand);
      if (!r.combat && !enterableThisTurn(s, u.owner, b))
        return fail("Cannot enter land captured this turn");
      const auto approach = borderApproach(s, a, b);
      auto all = approach.nodeTerrain;
      all.insert(approach.borderTerrain.begin(), approach.borderTerrain.end());
      const bool dak=s.isWorld() && world::africaCorps(s,r.unit);
      if (dak) all.erase("desert");
      if (r.mode == MovementMode::Blitz) {
        auto originTerrain = terrains(node(s, a).find("terrain"));
        if (dak) originTerrain.erase("desert");
        if (restrictedTerrain(all) || restrictedTerrain(originTerrain) ||
            truth(node(s, a), "is_city") ||
            opposingFortification(s, u.owner, a, b))
          return fail("Terrain, city or fortification prohibits blitzing");
        if (friendly)
          return fail("Cannot blitz into friendly land");
      }
      bool stops = restrictedTerrain(all);
      if (u.type == knownUnitTypes(s).cavalry && all.size() == 1 && all.contains("mountain"))
        stops = false;
      if (stops) {
        out.exhaustsMovement = true;
        if (i + 1 < r.path.size())
          return fail("Terrain ends movement immediately");
      }
      if (r.mode == MovementMode::NarrowCrossing) {
        if (!narrow(e) || r.path.size() != 2 || !u.route.empty())
          return fail("Crossing must begin and end the unit's movement");
        if (r.combat ? u.type != knownUnitTypes(s).marine : !unitClass(s, u, knownUnitClasses(s).infantry_class))
          return fail(
              "Only Marines attack; infantry-class units may noncombat cross");
        if (narrowBlocked(s, u.owner, *e, r.combat, b))
          return fail("Enemy units prevent the narrow crossing");
        const int cap = e->require("unit_capacity").asInt();
        const auto crossing = crossingCounter(s, *e, a, b);
        auto used = s.flags.find(MarkKey(mark::crossing_used, crossing));
        if (used != s.flags.end() && used->second >= cap)
          return fail("Narrow crossing capacity exhausted");
        out.exhaustsMovement = true;
      }
      ++out.cost;
      if (out.cost > *u.movementRemaining)
        return fail("Insufficient movement points");
      out.approach = approach;
    }
  }
  if (strategic) {
    for (const auto &region : out.regions) {
      if (region == "none") return fail("Table setting disallows strategic movement here");
      if (strategicRailUsed(s,region)>=strategicRailCapacity(s,region))
        return fail("Regional rail capacity exhausted");
    }
    if (arrival) arrival->channels = std::move(channels);
    out.exhaustsMovement = true;
    out.cost = 0;
  }
  out.allowed = true;
  return out;
}
RouteResult validateRoute(const State &s, const RouteRequest &r) {
  auto fail = [](const std::string &why) {
    RouteResult result;
    result.reason = why;
    return result;
  };
  if (!s.units.contains(r.unit))
    return fail("Unknown moving unit");
  const auto &motor = s.units.at(r.unit);
  if (!r.towed) {
    for (const auto &commitment : motor.commitments)
      if (commitment.base() == mark::towed_by)
        return fail("Towed artillery must continue with its motorized partner");
    return validateSingleRoute(s, r);
  }
  if (r.mode != MovementMode::Ordinary || motor.type != knownUnitTypes(s).motorized_infantry ||
      !s.units.contains(*r.towed) || *r.towed == r.unit)
    return fail("Only ordinary Motorized Infantry movement can tow one unit");
  const auto &artillery = s.units.at(*r.towed);
  if (artillery.type != knownUnitTypes(s).artillery && artillery.type != knownUnitTypes(s).advanced_artillery &&
      artillery.type != knownUnitTypes(s).anti_aircraft_artillery)
    return fail("This unit cannot be towed");
  if (artillery.owner != motor.owner || artillery.zone != motor.zone ||
      artillery.carriedBy)
    return fail("Tow pair must be the same nation's units in the same zone");
  const bool continuing = motor.commitments.contains(MarkKey(mark::towing, *r.towed)) &&
                          artillery.commitments.contains(MarkKey(mark::towed_by, r.unit));
  if (!continuing && (!motor.route.empty() || !artillery.route.empty() ||
                      motor.turnOrigin != artillery.turnOrigin))
    return fail("Tow pair must start together before either moves");
  for (const auto &commitment : motor.commitments)
    if (commitment.base() == mark::towing &&
        commitment != MarkKey(mark::towing, *r.towed))
      return fail(
          "Motorized Infantry is already paired with another towed unit");
  for (const auto &commitment : artillery.commitments)
    if (commitment.base() == mark::towed_by &&
        commitment != MarkKey(mark::towed_by, r.unit))
      return fail("Artillery is already paired with another towing unit");
  if (!artillery.movementRemaining || *artillery.movementRemaining <= 0)
    return fail("Towed unit has no movement remaining");
  RouteRequest solo = r;
  solo.towed.reset();
  auto motorResult = validateSingleRoute(s, solo);
  if (!motorResult.allowed)
    return motorResult;
  State probe = s.clone();
  auto &copy = probe.units.at(*r.towed);
  copy.movementAllowance = 2;
  copy.movementRemaining = std::min(2, motor.movementRemaining.value_or(0));
  solo.unit = *r.towed;
  const auto artilleryResult = validateSingleRoute(probe, solo);
  if (!artilleryResult.allowed)
    return artilleryResult;
  motorResult.exhaustsMovement =
      motorResult.exhaustsMovement || artilleryResult.exhaustsMovement;
  return motorResult;
}
static RouteResult factoryRoute(const State &s, const Id &facility,
                                const std::vector<ZoneId> &path, RailArrival &arrival) {
  RouteResult out;
  const auto i = s.facilities.find(facility);
  if (i == s.facilities.end()) {
    out.reason = "Unknown factory";
    return out;
  }
  const auto &f = i->second;
  const auto holder = s.territories.at(f.zone).possessor;
  const auto nation = s.isWorld() && holder && world::sharesTurn(s, *holder, s.currentNation())
      ? *holder : s.currentNation();
  if (f.type != knownFacilityTypes(s).minor_factory && f.type != knownFacilityTypes(s).medium_factory &&
      f.type != knownFacilityTypes(s).major_factory) {
    out.reason = "Only factories may relocate";
    return out;
  }
  const bool soviet=s.isWorld() && nation==knownNations(s).ussr && atWarWithMajor(s,nation);
  const bool logistics=hasTechnology(s, nation, knownTechnologies(s).improved_logistics);
  if (!logistics && !soviet) {
    out.reason = "Factory relocation requires Improved Logistics";
    return out;
  }
  const bool extra=soviet && f.type==knownFacilityTypes(s).minor_factory && world::get(s,"med_rail") &&
      world::get(s,"med_factory")!=s.clock.roundIndex+1;
  const bool abroad=std::any_of(path.begin(),path.end(),[&](ZoneId z){return !inHome(s,nation,z);});
  if (path.size() < 2 || path.front() != f.zone || (!extra && abroad) || holder!=nation) {
    out.reason =
        "Factory relocation must remain inside its possessed Home Country";
    return out;
  }
  if (flag(f.flags, mark::placed_this_turn) || flag(f.flags, mark::moved_this_turn) ||
      (s.isWorld() ? world::neededForResearch(s,nation,f) : flag(f.flags, mark::researched_this_turn)) ||
      flag(f.flags, mark::under_construction)) {
    out.reason = "Factory was placed, moved or used for technology this turn";
    return out;
  }
  for (const auto &[id, repair] : s.repairs)
    if (repair.target == facility) {
      out.reason = "Factory is committed to repair";
      return out;
    }
  for (const auto &[id, project] : s.construction)
    if (flag(project.flags, MarkKey(mark::target, facility))) {
      out.reason = "Factory is committed to an upgrade";
      return out;
    }
  // Check the same track, river and transit rules without changing the
  // position or inserting an artificial piece into a copy of the world.
  UnitState u;
  u.id = facility;
  u.type = knownUnitTypes(s).infantry;
  u.owner = nation;
  u.zone = u.turnOrigin = f.zone;
  u.movementAllowance = u.movementRemaining = 0;
  arrival.mayStop=!s.isWorld() || (s.territories.contains(path.back()) &&
      s.territories.at(path.back()).possessor==nation);
  const RouteRequest route{facility,path,MovementMode::StrategicRail,false};
  out = validateSingleRoute(s,route,&arrival,&u);
  if (!out.allowed && extra && !logistics) {
    out = validateSingleRoute(s,route,&arrival,&u,true);
    arrival.specialFactory = out.allowed;
  }
  arrival.specialFactory |= abroad;
  if (!out.allowed)
    return out;
  const int cost = f.type == knownFacilityTypes(s).major_factory ? 2 : 1;
  for (const auto &region : out.regions) {
    if (strategicRailUsed(s,region)+cost>strategicRailCapacity(s,region)) {
      out.allowed = false;
      out.reason = "Factory exceeds remaining regional rail capacity";
      return out;
    }
  }
  out.cost = cost;
  return out;
}

RouteResult validateFactoryRailRoute(const State &s, const Id &facility,
                                     const std::vector<ZoneId> &path) {
  RailArrival arrival;
  auto result=factoryRoute(s,facility,path,arrival);
  if (result.allowed && !arrival.mayStop) {
    result.allowed=false;
    result.reason="A factory must stop in its own nation's territory";
  }
  return result;
}

std::vector<ZoneId> navalFacilitySeaZones(const State &s, const Id &id) {
  const auto &f = s.facilities.at(id);
  NumberSet<ZoneId> out;
  const auto *metadata = s.definition->geography.find("facilities");
  const auto *spec = metadata ? metadata->find(id) : nullptr;
  if (spec)
    if (const auto *accesses = spec->find("sea_accesses"))
      for (const auto &x : accesses->asArray())
        if (const auto zone = findZone(s, x.asString()))
          out.insert(*zone);
  for (const auto &[k, v] : f.flags)
    if (v && k.base() == mark::border) {
      const auto zone = findZone(s, k.argument());
      if (zone && node(s, *zone).require("type").asString() == "sea")
        out.insert(*zone);
    }
  if (out.empty())
    for (const auto &e : node(s, f.zone).require("neighbors").asArray())
      if (const auto *ids = e.find("naval_facility_ids"))
        for (const auto &x : ids->asArray())
          if (x.asString() == id)
            out.insert(zoneNumber(s, e.require("neighbor_id").asString()));
  return {out.begin(), out.end()};
}
namespace {
bool blockadedNow(const State &s, NationId nation, ZoneId sea) {
  std::map<Id, int> count;
  auto counts = [&](const UnitState& u) {
    return !s.isWorld() || !world::escorting(u) || world::option(s,"escort_blockade").asString()=="include";
  };
  for (const auto &[id, u] : s.units)
    if (u.zone == sea && counts(u) && unitClass(s, u, knownUnitClasses(s).surface_warship) &&
        s.nations.at(u.owner).alliance)
      ++count[*s.nations.at(u.owner).alliance];
  for (const auto &[alliance, n] : count)
    if (n >= 3) {
      bool enemy = false, opposed = false;
      for (const auto &[id, u] : s.units)
        if (u.zone == sea && unitClass(s, u, knownUnitClasses(s).surface_warship) &&
            counts(u) && s.nations.at(u.owner).alliance == alliance)
          enemy |= hostile(s, nation, u.owner);
      if (!enemy)
        continue;
      for (const auto &[id, u] : s.units)
        if (u.zone == sea && unitClass(s, u, knownUnitClasses(s).surface_warship) &&
            s.nations.at(u.owner).alliance != alliance) {
          for (const auto &[oid, other] : s.units)
            if (other.zone == sea && unitClass(s, other, knownUnitClasses(s).surface_warship) &&
                counts(other) && s.nations.at(other.owner).alliance == alliance &&
                hostile(s, other.owner, u.owner))
              opposed = true;
        }
      if (!opposed)
        return true;
    }
  return false;
}
} // namespace
bool seaBlockaded(const State &s, NationId nation, ZoneId sea) {
  if (auto *facts = positionFacts(s))
    return facts->rememberAt(PositionFacts::Fact::SeaBlockaded, nation, sea,
                           [&] { return blockadedNow(s, nation, sea); });
  return blockadedNow(s, nation, sea);
}
bool facilityBlockaded(const State &s, NationId nation, const Id &facility) {
  const auto seas = navalFacilitySeaZones(s, facility);
  return !seas.empty() &&
         std::all_of(seas.begin(), seas.end(),
                     [&](const auto &z) { return seaBlockaded(s, nation, z); });
}
bool navalFacilityUsable(const State &s, NationId nation, const Id &id,
                         bool held) {
  const auto i = s.facilities.find(id);
  if (i == s.facilities.end() || !knownFacilityTypes(s).naval(i->second.type) ||
      i->second.damage > 0)
    return false;
  const auto &f = i->second;
  const auto owner = s.territories.at(f.zone).possessor;
  if (!owner || !logisticsFriendly(s, nation, *owner))
    return false;
  if (held &&
      (!heldSinceTurnStart(s, nation, f.zone) ||
       flag(f.flags, mark::placed_this_turn) || !continuousInfrastructure(s, id)))
    return false;
  return !navalFacilitySeaZones(s, id).empty() &&
         !facilityBlockaded(s, nation, id);
}

namespace {
// RCL-044. A flight that crosses water consumes the one sea leg, including
// when it connects to a railroad. Flights over land alone can be chained.
struct AirLinks {
  std::map<ZoneId,NumberSet<ZoneId>> land;
  std::map<ZoneId,NumberSet<ZoneId>> overseas;
};

AirLinks italianSupply(const State& s,NationId n) {
  AirLinks links;
  NumberSet<ZoneId> bases;
  for (const auto& [id,f]:s.facilities)
    if (f.type==knownFacilityTypes(s).airbase && !f.damage && !flag(f.flags,mark::placed_this_turn) &&
        heldSinceTurnStart(s,n,f.zone) && continuousInfrastructure(s,id)) bases.insert(f.zone);
  const int range=5+int(hasTechnology(s,n,knownTechnologies(s).improved_logistics));
  for (auto start:bases) {
    if (hostileFighterAt(s,n,start)) continue;
    enum Span { OverLand, OverSea, Returned };
    struct Flight { ZoneId zone; Span span; int distance; };
    std::deque<Flight> q{{start,OverLand,0}};
    std::set<std::pair<ZoneId,Span>> seen{{start,OverLand}};
    while (!q.empty()) {
      auto [here,span,d]=q.front();
      q.pop_front();
      if (here!=start && bases.contains(here))
        (span==OverLand ? links.land : links.overseas)[start].insert(here);
      if (d==range) continue;
      for (const auto next:mapNeighbors(s,here)) {
        const bool water=!s.territories.contains(next);
        if (water && span==Returned) continue;
        const auto mode=water?OverSea:(span==OverLand?OverLand:Returned);
        if (!world::mayFlyOver(s,n,here,next) || !seen.emplace(next,mode).second ||
            hostileFighterAt(s,n,next)) continue;
        if (!water) {
          const auto owner=s.territories.at(next).possessor;
          if (!owner || (!logisticsFriendly(s,n,*owner) && !hostile(s,n,*owner))) continue;
        }
        q.push_back({next,mode,d+1});
      }
    }
  }
  return links;
}

SupplyRoute traceSupply(const State &s, NationId nation, ZoneId destination,
                        std::optional<NationId> recipient, bool navalUnit,
                        const NumberSet<ZoneId>* excluded=nullptr,const Id& factory={}) {
  SupplyRoute none;
  if (!nation.valid() || !isZone(s, destination))
    return none;
  const bool burma=s.isWorld() && !navalUnit && isNation(s,recipient,"kmt") &&
      zoneName(s,destination)=="land_china_yunnan" && burmaRoadOpen(s);
  const bool ledo=burma && burmaRoadOpen(s,true);
  std::optional<AirLinks> air;
  if (s.isWorld() && !navalUnit && isNation(s,nation,"italy") && world::get(s,"italian_air_supply"))
    air=italianSupply(s,nation);
  auto permittedLand = [&](ZoneId zone) {
    if (heldSinceTurnStart(s, nation, zone))
      return true;
    if (s.isWorld() && recipient && s.territories.at(zone).possessor) {
      const auto holder=*s.territories.at(zone).possessor;
      if (world::extraAidPort(s,nation,recipient,holder) && heldSinceTurnStart(s,holder,zone,false) &&
          (zoneName(s,zone)=="land_burma" || (ledo && zoneName(s,zone)=="land_india_bengal"))) return true;
    }
    return recipient && zone == destination &&
           heldSinceTurnStart(s, *recipient, zone, false);
  };
  auto landPaths = [&](const std::vector<ZoneId> &starts) {
    std::map<ZoneId, std::vector<ZoneId>> paths;
    const bool continuous = s.isWorld() && world::option(s, "rivers").asString()=="continuous";
    using Visit = std::pair<ZoneId, Id>;
    std::map<Visit,std::vector<ZoneId>> arrivals;
    std::deque<Visit> todo;
    for (const auto z : starts)
      if (permittedLand(z)) {
        paths[z] = {z};
        if (continuous) arrivals[{z,{}}] = {z};
        todo.emplace_back(z,Id{});
      }
    while (!todo.empty()) {
      const auto [z,channel] = todo.front();
      todo.pop_front();
      if (navalUnit)
        continue;
      // A delivered lend-lease stops upon reaching recipient Home Country.
      if (recipient && s.territories.at(z).possessor == *recipient &&
          (inHome(s, *recipient, z) ||
           (*recipient == knownNations(s).dadao && nation == knownNations(s).japan &&
            chineseHomeCountry(s, z))))
        continue;
      if (burma && (zoneName(s,z)=="land_burma" || (ledo && zoneName(s,z)=="land_india_bengal")) &&
          permittedLand(destination)) {
        auto path=continuous ? arrivals.at({z,channel}) : paths.at(z);
        if (zoneName(s,z)=="land_india_bengal") path.push_back(zoneNumber(s,"land_burma"));
        path.push_back(destination);
        paths.try_emplace(destination,std::move(path));
      }
      if (air && air->land.contains(z)) for (auto next:air->land.at(z)) {
        if (paths.contains(next) && (!continuous || arrivals.contains({next,{}}))) continue;
        auto path=continuous?arrivals.at({z,channel}):paths.at(z);
        path.push_back(next);
        paths.try_emplace(next,path);
        if (continuous) arrivals.emplace(Visit{next,{}},std::move(path));
        todo.emplace_back(next,Id{});
      }
      NumberSet<ZoneId> adjacent;
      for (const auto next : mapNeighbors(s, z))
        if (s.territories.contains(next))
          adjacent.insert(next);
      for (const auto &[id, r] : s.rails)
        if (r.endpointA == z)
          adjacent.insert(r.endpointB);
        else if (r.endpointB == z)
          adjacent.insert(r.endpointA);
      for (const auto next : adjacent) {
        if (!continuous && paths.contains(next)) continue;
        if (!permittedLand(next)) continue;
        const bool rail = railUndamaged(s, z, next, true);
        if (!rail && !riverRouteAvailable(s, nation, z, next)) continue;
        if (!continuous) {
          paths[next] = paths.at(z);
          paths[next].push_back(next);
          todo.emplace_back(next,Id{});
          continue;
        }
        for (const Id& id : rail ? std::set<Id>{""} : waterLinks(s,z,next)) {
          if (!rail && !channel.empty() && id != channel) continue;
          Visit visit{next,id};
          if (arrivals.contains(visit)) continue;
          auto path = arrivals.at({z,channel});
          path.push_back(next);
          paths.try_emplace(next,path);
          arrivals.emplace(visit,std::move(path));
          todo.push_back(visit);
        }
      }
    }
    return paths;
  };
  auto usable = [&](const Id &id) {
    if (navalFacilityUsable(s, nation, id))
      return true;
    if (!recipient) return false;
    if (s.isWorld()) {
      const auto holder=s.territories.at(s.facilities.at(id).zone).possessor;
      if (holder && world::extraAidPort(s,nation,recipient,*holder) && navalFacilityUsable(s,*holder,id)) return true;
    }
    const auto &f = s.facilities.at(id);
    return f.zone == destination &&
           s.territories.at(f.zone).possessor == *recipient &&
           knownFacilityTypes(s).naval(f.type) && !f.damage &&
           heldSinceTurnStart(s, *recipient, f.zone, false) &&
           !flag(f.flags, mark::placed_this_turn) &&
           continuousInfrastructure(s, id) &&
           !navalFacilitySeaZones(s, id).empty() &&
           !facilityBlockaded(s, *recipient, id);
  };
  std::vector<ZoneId> homes;
  if (s.isWorld() && !factory.empty()) {
    const auto it=s.facilities.find(factory);
    if (!recipient || it==s.facilities.end() || !inHome(s,nation,it->second.zone) ||
        !heldSinceTurnStart(s,nation,it->second.zone,false)) return none;
    homes.push_back(it->second.zone);
  } else {
    for (const auto home : nationFaction(s, nation).homeZones)
      if (s.territories.contains(home) && heldSinceTurnStart(s, nation, home, false))
        homes.push_back(home);
    if (s.isWorld() && s.politics.capitals.contains(nation)) {
      const auto capital=s.politics.capitals.at(nation);
      if (inHome(s,nation,capital) && !nationFaction(s,nation).homeZones.contains(capital) &&
          heldSinceTurnStart(s,nation,capital,false)) homes.push_back(capital);
    }
  }
  const auto initial = landPaths(homes);
  if (initial.contains(destination))
    return {true, initial.at(destination), {}};
  if (air) for (const auto& [start,ends]:air->overseas) {
    if (!initial.contains(start)) continue;
    for (auto end:ends) {
      auto arrival=landPaths({end});
      if (arrival.contains(destination)) {
        auto path=initial.at(start);
        const auto& after=arrival.at(destination);
        path.insert(path.end(),after.begin(),after.end());
        return {true,std::move(path),{}};
      }
    }
  }
  struct PortVisit {
    Id facility;
    std::vector<ZoneId> zones;
    std::vector<Id> facilities;
  };
  std::deque<PortVisit> ports;
  std::set<Id> visitedPorts;
  for (const auto &[id, f] : s.facilities)
    if (initial.contains(f.zone) && (!navalUnit || factory.empty() || id==factory) && usable(id)) {
      ports.push_back({id, initial.at(f.zone), {id}});
      visitedPorts.insert(id);
    }
  // Whether a facility is usable, and the sea zones it opens onto, stay the
  // same while the search runs. They are worked out once, when a sea zone is
  // first reached, and kept by sea zone in the order of the facilities.
  std::optional<std::map<ZoneId, std::vector<Id>>> openOnto;
  const std::vector<Id> noFacilities;
  auto facilitiesOnto = [&](ZoneId sea) -> const std::vector<Id> & {
    if (!openOnto) {
      openOnto.emplace();
      for (const auto &[id, f] : s.facilities)
        if (usable(id))
          for (const auto access : navalFacilitySeaZones(s, id))
            (*openOnto)[access].push_back(id);
    }
    const auto found = openOnto->find(sea);
    return found == openOnto->end() ? noFacilities : found->second;
  };
  std::set<ZoneId> missedLandfalls;  // Landfall zones whose land search missed the destination.
  while (!ports.empty()) {
    auto port = std::move(ports.front());
    ports.pop_front();
    const auto &origin = s.facilities.at(port.facility);
    struct SeaVisit {
      ZoneId sea;
      int distance;
      std::vector<ZoneId> path;
    };
    std::deque<SeaVisit> seas;
    NumberSet<ZoneId> visitedSeas;
    auto starts = navalFacilitySeaZones(s, port.facility);
    if (!port.zones.empty() && !s.territories.contains(port.zones.back()))
      starts = {port.zones.back()};
    for (const auto sea : starts)
      if ((!excluded || !excluded->contains(sea)) && !seaBlockaded(s, nation, sea)) {
        auto path = port.zones;
        if (path.empty() || path.back() != sea)
          path.push_back(sea);
        seas.push_back({sea, 0, std::move(path)});
        visitedSeas.insert(sea);
      }
    while (!seas.empty()) {
      auto sea = std::move(seas.front());
      seas.pop_front();
      if (sea.sea == destination)
        return {true, sea.path, port.facilities};
      for (const auto &id : facilitiesOnto(sea.sea)) {
        if (s.isWorld() && recipient && s.facilities.at(id).zone==destination &&
            world::option(s,"approaches").asString()=="separate" && seaBlockaded(s,*recipient,sea.sea)) continue;
        if (id == port.facility)
          continue;
        const auto &f = s.facilities.at(id);
        if (!missedLandfalls.contains(f.zone)) {
          const auto afterLandfall = landPaths({f.zone});
          if (afterLandfall.contains(destination)) {
            auto path = sea.path;
            const auto &land = afterLandfall.at(destination);
            path.insert(path.end(), land.begin(), land.end());
            auto facilities = port.facilities;
            facilities.push_back(id);
            return {true, path, facilities};
          }
          missedLandfalls.insert(f.zone);
        }
        // Refresh while the path remains at sea; landfall is considered
        // only by the terminal land search above. A shortest path never
        // needs to revisit the same refreshing facility.
        if ((navalFacilityUsable(s, nation, id) || (s.isWorld() && recipient &&
             s.territories.at(f.zone).possessor && world::extraAidPort(s,nation,recipient,*s.territories.at(f.zone).possessor))) &&
            visitedPorts.insert(id).second) {
          auto facilities = port.facilities;
          facilities.push_back(id);
          ports.push_back({id, sea.path, std::move(facilities)});
        }
      }
      if (s.isWorld() && recipient && zoneName(s,destination)=="land_usr_leningrad" &&
          zoneName(s,sea.sea)=="sea_a9" && world::balticDelivery(s,nation)) {
        for (const auto& [fid,f]:s.facilities) {
          if (f.zone!=destination || !usable(fid)) continue;
          auto path=sea.path;
          auto facilities=port.facilities;
          path.push_back(destination);
          facilities.push_back(fid);
          return {true,path,facilities};
        }
      }
      const bool condor=s.isWorld() && isNation(s,recipient,"spanish_nationalists") && isNation(s,nation,"germany");
      if (sea.distance >=
          navalRange(s, origin) + int(condor) +
              (hasTechnology(s, nation, knownTechnologies(s).improved_logistics) ? 1 : 0))
        continue;
      for (const auto next : mapNeighbors(s, sea.sea)) {
        if (s.territories.contains(next) || visitedSeas.contains(next) ||
            (excluded && excluded->contains(next)) ||
            (s.isWorld() && !world::mayPass(s,nation,sea.sea,next,nullptr,false,recipient)) ||
            seaBlockaded(s, nation, next) || !visitedSeas.insert(next).second)
          continue;
        auto path = sea.path;
        path.push_back(next);
        seas.push_back({next, sea.distance + 1, std::move(path)});
      }
    }
  }
  return none;
}
} // namespace
SupplyRoute world::traceWorldSupply(const State& s,NationId n,ZoneId dest,std::optional<NationId> recipient,
                                    bool naval,const NumberSet<ZoneId>& excluded,const Id& factory) {
  return traceSupply(s,n,dest,recipient,naval,&excluded,factory);
}
SupplyRoute supplyRoute(const State &s, NationId nation,
                        ZoneId destination) {
  return traceSupply(s, nation, destination, std::nullopt, false);
}
SupplyRoute lendLeaseSupplyRoute(const State &s, NationId sender,
                                 NationId recipient, ZoneId destination,
                                 bool navalUnit, const Id& factory) {
  if (!s.nations.contains(recipient) || !s.territories.contains(destination) ||
      s.territories.at(destination).possessor != recipient)
    return {};
  const bool dadao = recipient == knownNations(s).dadao && sender == knownNations(s).japan &&
                     chineseHomeCountry(s, destination);
  const bool canada=s.isWorld() && isNation(s,sender,"usa") && isNation(s,recipient,"great_britain") &&
      zoneName(s,destination).starts_with("land_can_") && originalNation(s,destination)==recipient;
  const bool freeFrench=s.isWorld() && isNation(s,recipient,"free_france") &&
      s.politics.capitals.contains(recipient) && s.politics.capitals.at(recipient)==destination;
  if (!dadao && !canada && !freeFrench && !inHome(s, recipient, destination))
    return {};
  return traceSupply(s, sender, destination, recipient, navalUnit,nullptr,factory);
}
bool inSupply(const State &s, NationId nation, ZoneId zone) {
  if (auto *facts = positionFacts(s))
    return facts->rememberAt(PositionFacts::Fact::InSupply, nation, zone, [&] {
      return supplyRoute(s, nation, zone).connected;
    });
  return supplyRoute(s, nation, zone).connected;
}
bool burmaRoadOpen(const State &s, bool ledo) {
  const auto date = s.calendarDate();
  if (date.first * 100 + date.second < 193807 || !s.nations.contains(knownNations(s).japan) ||
      !s.nations.contains(knownNations(s).kmt) || !hostile(s, nationNumber(s, "kmt"), nationNumber(s, "japan")))
    return false;
  auto allied = [&](std::string_view name) {
    const auto z = findZone(s, name);
    const auto i = z ? s.territories.find(*z) : s.territories.end();
    return i != s.territories.end() && i->second.possessor &&
           s.nations.at(*i->second.possessor).alliance=="allies" &&
           (!s.isWorld() || world::option(s,"burma_timing").asString()=="now" ||
            heldSinceTurnStart(s,*i->second.possessor,*z,false));
  };
  const auto yunnan = findZone(s, "land_china_yunnan");
  const auto y = yunnan ? s.territories.find(*yunnan) : s.territories.end();
  return y != s.territories.end() && isNation(s, y->second.possessor, "kmt") &&
         allied("land_burma") && (!ledo || allied(s.isWorld() ? "land_india_bengal" : "land_bengal"));
}
bool ccpSovietRailConnected(const State &s, ZoneId zone) {
  if (!s.nations.contains(knownNations(s).ussr) || !s.territories.contains(zone) ||
      !isNation(s, s.territories.at(zone).possessor, "ccp"))
    return false;
  std::deque<ZoneId> todo{zone};
  NumberSet<ZoneId> seen;
  while (!todo.empty()) {
    const auto z = todo.front();
    todo.pop_front();
    if (!seen.insert(z).second)
      continue;
    if (isNation(s, s.territories.at(z).possessor, "ussr"))
      return true;
    for (const auto &[id, r] : s.rails) {
      ZoneId next;
      if (r.endpointA == z)
        next = r.endpointB;
      else if (r.endpointB == z)
        next = r.endpointA;
      else
        continue;
      if (!s.territories.at(next).possessor ||
          (*s.territories.at(next).possessor != knownNations(s).ccp &&
           *s.territories.at(next).possessor != knownNations(s).ussr))
        continue;
      if (railUndamaged(s, z, next))
        todo.push_back(next);
    }
  }
  return false;
}
NumberSet<NationId> withdrawalEligibleRecipients(const State &s, NationId attacker,
                                                 ZoneId zone) {
  NumberSet<NationId> recipients;
  if (!s.territories.contains(zone) || !movementController(s, attacker))
    return recipients;
  State probe = s.clone();
  probe.clock.phase = Phase::NonCombatMovement;
  std::vector<Id> needTransport;
  for (const auto &[id, u] : s.units)
    if (u.owner == attacker &&
        (u.zone == zone || flag(u.turnFlags, mark::must_withdraw_from_chinese_gift)) && !u.carriedBy &&
        unitClass(s, u, knownUnitClasses(probe).land)) {
      auto &p = probe.units.at(id);
      p.turnFlags[mark::must_withdraw_from_chinese_gift] = 1;
      bool canLeave = false;
      std::function<void(std::vector<ZoneId>)> search = [&](std::vector<ZoneId> path) {
        if (canLeave)
          return;
        if (path.size() > 1) {
          RouteRequest r{id, path, MovementMode::Ordinary, false};
          if (!validateRoute(probe, r).allowed)
            return;
          canLeave = true;
          return;
        }
        for (const auto next : mapNeighbors(s, path.back()))
          if (s.territories.contains(next)) {
            auto extended = path;
            extended.push_back(next);
            search(std::move(extended));
          }
      };
      search({u.zone});
      if (!canLeave)
        needTransport.push_back(id);
    }
  // Use the same loading permission as the eventual executable action. A
  // nearby ship's nominal capacity is insufficient if it already unloaded,
  // the conquering cargo cannot move again, or a national cargo rule forbids it.
  std::map<Id, std::vector<Id>> candidates;
  std::set<Id> ships;
  for (const auto &cargo : needTransport) {
    for (const auto &[ship, u] : probe.units)
      if (unitClass(probe, u, knownUnitClasses(probe).naval) && navalLoadAllowed(probe, ship, cargo)) {
        candidates[cargo].push_back(ship);
        ships.insert(ship);
      }
    if (candidates[cargo].empty()) return recipients;
  }
  std::stable_sort(needTransport.begin(), needTransport.end(), [&](const Id &a, const Id &b) {
    return candidates.at(a).size() < candidates.at(b).size();
  });
  std::set<std::string> failed;
  std::function<bool(std::size_t)> assign = [&](std::size_t index) {
    if (index == needTransport.size()) return true;
    O loads;
    for (const auto &ship : ships) {
      std::vector<Id> types;
      for (const auto &cargo : probe.units.at(ship).cargo) types.push_back(unitTypeName(probe, probe.units.at(cargo).type));
      std::sort(types.begin(), types.end());
      A entries;
      for (const auto &type : types) entries.emplace_back(type);
      loads.emplace(ship, V(std::move(entries)));
    }
    const auto key = std::to_string(index) + canonicalJson(V(std::move(loads)));
    if (failed.contains(key)) return false;
    const auto &cargo = needTransport[index];
    for (const auto &ship : candidates.at(cargo)) {
      if (!navalLoadAllowed(probe, ship, cargo)) continue;
      const auto origin = probe.units.at(cargo).zone;
      attachCargo(probe, ship, cargo);
      if (assign(index + 1)) return true;
      detachCargo(probe, ship, cargo, origin);
    }
    failed.insert(key);
    return false;
  };
  if (!assign(0)) return recipients;
  for (const auto &name : {"ccp", "kmt"})
    if (const auto china = findNation(s, name); china && s.nations.contains(*china) && !s.politics.surrendered.contains(*china))
      recipients.insert(*china);
  return recipients;
}
void attachCargo(State &s, const Id &transport, const Id &cargo) {
  auto &t = s.units.at(transport);
  auto &c = s.units.at(cargo);
  require(transport != cargo && !t.carriedBy && !c.carriedBy && c.cargo.empty(),
          "Cargo attachment would nest transports or duplicate cargo");
  require(std::find(t.cargo.begin(), t.cargo.end(), cargo) == t.cargo.end(),
          "Cargo is already attached");
  c.carriedBy = transport;
  c.zone = t.zone;
  t.cargo.push_back(cargo);
}
void detachCargo(State &s, const Id &transport, const Id &cargo,
                 ZoneId destination) {
  auto &t = s.units.at(transport);
  auto &c = s.units.at(cargo);
  require(c.carriedBy == transport, "Cargo is not on this transport");
  c.carriedBy.reset();
  c.zone = destination;
  t.cargo.erase(std::remove(t.cargo.begin(), t.cargo.end(), cargo),
                t.cargo.end());
}

MovementRules::MovementRules(std::shared_ptr<const Rules> gameplay)
    : gameplay_(std::move(gameplay)) {}
Id MovementRules::id() const {
  return "gw36_v43_movement" + (gameplay_ ? "+" + gameplay_->id() : "");
}
namespace {
// A land unit's moves by land, but for strategic ones, in the phase it is: with
// `only`, those that end in this zone. `ordinaryEnds` collects the zones it
// reaches by an ordinary noncombat move.
void landRoutes(const State &s, const Id &id, const UnitState &u,
                std::optional<ZoneId> only, NumberSet<ZoneId> &ordinaryEnds,
                std::vector<Action> &out) {
  const bool combat = s.clock.phase == Phase::CombatMovement;
  const bool blitz = s.clock.phase == Phase::Combat;
  const auto movement = static_cast<std::size_t>(u.movementRemaining.value_or(0));
  std::function<void(std::vector<ZoneId>)> visit = [&](std::vector<ZoneId> path) {
    if (path.size() > 1) {
      RouteRequest r{id, path,
                     blitz ? MovementMode::Blitz : MovementMode::Ordinary,
                     combat || blitz};
      if (!validateRoute(s, r).allowed)
        return;
      // RB 9.1: Combat Movement declares combats. A move into the mover's own
      // or friendly land waits for Noncombat Movement, but the search still
      // passes through it to farther targets.
      if ((!combat || landRouteAttacks(s, u.owner, r)) &&
          (!only || path.back() == *only)) {
        out.push_back(movementAction(s, r));
        if (!combat && !blitz)
          ordinaryEnds.insert(path.back());
        if (u.type == knownUnitTypes(s).motorized_infantry && !blitz)
          for (const auto &[partner, towed] : s.units)
            if (partner != id && towed.zone == u.zone &&
                towed.owner == u.owner) {
              auto tow = r;
              tow.towed = partner;
              if (validateRoute(s, tow).allowed)
                out.push_back(movementAction(s, tow));
            }
      }
    }
    if (path.size() > movement)
      return;
    for (const auto next : mapNeighbors(s, path.back())) {
      if (!s.territories.contains(next) ||
          std::find(path.begin(), path.end(), next) != path.end())
        continue;
      if (only && next != *only && path.size() == movement)
        continue; // The route would end here, not in the zone asked for.
      auto nextPath = path;
      nextPath.push_back(next);
      visit(std::move(nextPath));
    }
  };
  visit({u.zone});
  if (blitz)
    return;
  for (const auto &e : node(s, u.zone).require("neighbors").asArray())
    if (narrow(&e)) {
      const auto across = zoneNumber(s, e.require("neighbor_id").asString());
      RouteRequest r{id, {u.zone, across}, MovementMode::NarrowCrossing, combat};
      if ((!only || across == *only) && validateRoute(s, r).allowed &&
          (!combat || landRouteAttacks(s, u.owner, r)))
        out.push_back(movementAction(s, r));
    }
}

// A train arriving by rail can take any river. Arriving by river can
// restrict the next leg. Retain paths with different regional charges,
// even when a shorter path to the same zone was already found (RB §11.2).
void strategicOrders(const State &s, const Id &id, ZoneId start, bool factory,
                     const NumberSet<ZoneId> &ordinaryEnds, std::vector<Action> &out) {
  using Cost = std::pair<std::set<Id>,bool>;
  using Visit = std::pair<ZoneId,Cost>;
  std::map<Visit,std::set<Id>> arrivals;
  std::deque<std::vector<ZoneId>> todo{{start}};
  while (!todo.empty()) {
    auto path=std::move(todo.front());
    todo.pop_front();
    const auto last=path.back();
    for (const auto next:mapNeighbors(s,last)) {
      if (!s.territories.contains(next) || std::find(path.begin(),path.end(),next)!=path.end()) continue;
      if (!hasRiver(s,last,next) && !railLink(s,last,next)) continue;
      RouteRequest r{id,path,MovementMode::StrategicRail,false};
      r.path.push_back(next);
      RailArrival arrival;
      const auto result=factory ? factoryRoute(s,id,r.path,arrival) : validateSingleRoute(s,r,&arrival);
      if (!result.allowed) continue;
      auto [it,first]=arrivals.try_emplace(Visit{next,{result.regions,arrival.specialFactory}},arrival.channels);
      if (!first) {
        auto &previous=it->second;
        if (previous.empty()) continue;
        if (arrival.channels.empty()) previous.clear();
        else {
          auto count=previous.size();
          previous.insert(arrival.channels.begin(),arrival.channels.end());
          if (count==previous.size())continue;
        }
      }
      // A new channel can reach more destinations but stopping at this
      // border has the same effect. An ordinary move saves the rail slot.
      if (first && arrival.mayStop && !ordinaryEnds.contains(next)) {
        if (!factory) out.push_back(movementAction(s,r));
        else {
          const auto owner=*s.territories.at(start).possessor;
          A encoded;
          for (const auto z:r.path) encoded.emplace_back(zoneName(s,z));
          V params(O{{"facility",id},{"path",std::move(encoded)}});
          out.push_back({"factory_rail_"+contentDigest(canonicalJson(params)),
                         "movement_factory_rail",politicalPlayer(s,owner),nationName(s,owner),
                         std::nullopt,std::move(params)});
        }
      }
      todo.push_back(std::move(r.path));
    }
  }
}
} // namespace
std::vector<Action> landAttackOrders(const State &s, NationId nation, ZoneId zone) {
  std::vector<Action> out;
  if (s.clock.phase != Phase::CombatMovement || !movementController(s, nation))
    return out;
  NumberSet<ZoneId> none;
  for (const auto &[id, u] : s.units)
    if (u.owner == nation && !u.carriedBy && s.territories.contains(u.zone) &&
        unitClass(s, u, knownUnitClasses(s).land))
      landRoutes(s, id, u, zone, none, out);
  return out;
}
std::vector<Action> MovementRules::actions(const State &s) const {
  auto out = gameplay_ ? gameplay_->actions(s) : std::vector<Action>{};
  if (!s.decisions.empty() || s.chance)
    return out;
  const bool combat = s.clock.phase == Phase::CombatMovement;
  const bool blitz = s.clock.phase == Phase::Combat;
  if (!combat && !blitz && s.clock.phase != Phase::NonCombatMovement)
    return out;
  for (const auto &[id, u] : s.units)
    if (movementController(s, u.owner) && !u.carriedBy &&
        s.territories.contains(u.zone)) {
      // Zones this unit reaches by an ordinary noncombat move.
      NumberSet<ZoneId> ordinaryEnds;
      if (unitClass(s, u, knownUnitClasses(s).land))
        landRoutes(s, id, u, std::nullopt, ordinaryEnds, out);
      if (!combat && !blitz && s.isWorld()) {
        if (!unitClass(s,u,knownUnitClasses(s).naval))
          strategicOrders(s,id,u.zone,false,ordinaryEnds,out);
      } else if (!combat && !blitz) {
        std::deque<std::vector<ZoneId>> todo{{u.zone}};
        NumberSet<ZoneId> seen{u.zone};
        while (!todo.empty()) {
          auto path = std::move(todo.front());
          todo.pop_front();
          const auto last = path.back();
          NumberSet<ZoneId> adjacent;
          for (const auto next : mapNeighbors(s, last))
            if (s.territories.contains(next))
              adjacent.insert(next);
          for (const auto &[rid, r] : s.rails)
            if (r.endpointA == last)
              adjacent.insert(r.endpointB);
            else if (r.endpointB == last)
              adjacent.insert(r.endpointA);
          for (const auto next : adjacent)
            if (!seen.contains(next)) {
              auto p = path;
              p.push_back(next);
              RouteRequest r{id, p, MovementMode::StrategicRail, false};
              if (validateRoute(s, r).allowed) {
                seen.insert(next);
                // Where an ordinary move reaches the same zone, the rail move
                // would only spend rail capacity and end the unit's movement,
                // so it is not offered (user decision, 5 November 2026). The
                // search still passes through the zone to farther ones.
                if (!ordinaryEnds.contains(next))
                  out.push_back(movementAction(s, r));
                todo.push_back(std::move(p));
              }
            }
        }
      }
    }
  if (!combat && !blitz && (hasTechnology(s, s.currentNation(), knownTechnologies(s).improved_logistics) ||
      (s.isWorld() && s.currentNation()==knownNations(s).ussr && atWarWithMajor(s,s.currentNation()))))
    for (const auto &[id, f] : s.facilities)
      if (f.type == knownFacilityTypes(s).minor_factory || f.type == knownFacilityTypes(s).medium_factory ||
          f.type == knownFacilityTypes(s).major_factory) {
        if (s.isWorld()) {
          const auto holder=s.territories.at(f.zone).possessor;
          if (holder && (*holder==s.currentNation() || world::sharesTurn(s,*holder,s.currentNation())))
            strategicOrders(s,id,f.zone,true,{},out);
          continue;
        }
        std::deque<std::vector<ZoneId>> todo{{f.zone}};
        NumberSet<ZoneId> seen{f.zone};
        while (!todo.empty()) {
          auto path = std::move(todo.front());
          todo.pop_front();
          for (const auto next : mapNeighbors(s, path.back())) {
            if (!s.territories.contains(next) || seen.contains(next))
              continue;
            auto p = path;
            p.push_back(next);
            const auto result = validateFactoryRailRoute(s, id, p);
            if (!result.allowed)
              continue;
            seen.insert(next);
            todo.push_back(p);
            A encoded;
            for (const auto z : p)
              encoded.emplace_back(zoneName(s, z));
            V params(O{{"facility", V(id)}, {"path", V(std::move(encoded))}});
            out.push_back(
                {"factory_rail_" + contentDigest(canonicalJson(params)),
                 "movement_factory_rail", politicalPlayer(s, s.currentNation()),
                 s.currentNationName(), std::nullopt, std::move(params)});
          }
        }
      }
  if (s.clock.phase == Phase::NonCombatMovement) {
    const bool withdrawalPending = std::any_of(s.units.begin(), s.units.end(), [&](const auto &item) {
      return movementController(s, item.second.owner) &&
             flag(item.second.turnFlags, mark::must_withdraw_from_chinese_gift);
    });
    if (withdrawalPending) {
      out.erase(std::remove_if(out.begin(), out.end(), [&](const Action &a) {
        // Finish mandatory withdrawals before optional moves can consume their
        // proven transport capacity. Required aircraft returns remain available.
        if (a.kind == "air_land" || a.kind == "air_end_patrol") return false;
        if (a.kind != "movement_route" && a.kind != "naval_load") return true;
        const auto *unit = a.parameters.find("unit");
        return !unit || !s.units.contains(unit->asString()) ||
               !flag(s.units.at(unit->asString()).turnFlags, mark::must_withdraw_from_chinese_gift);
      }), out.end());
      // Nor may one withdrawal take what another needs, such as a unit that can
      // walk out boarding the last transport place of one that cannot: the gift
      // proved every unit can leave, and each withdrawal must keep that true.
      out.erase(std::remove_if(out.begin(), out.end(), [&](const Action &a) {
        if (a.kind != "movement_route" && a.kind != "naval_load") return false;
        const auto &moved = s.units.at(a.parameters.require("unit").asString());
        State after = s.clone();
        apply(after, a);
        const bool remaining = std::any_of(after.units.begin(), after.units.end(), [&](const auto &item) {
          return item.second.owner == moved.owner &&
                 flag(item.second.turnFlags, mark::must_withdraw_from_chinese_gift);
        });
        return remaining && withdrawalEligibleRecipients(after, moved.owner, moved.zone).empty();
      }), out.end());
    }
  }
  return out;
}
std::vector<Action> MovementRules::interrupts(const State &s) const {
  auto out = gameplay_ ? gameplay_->interrupts(s) : std::vector<Action>{};
  if (s.clock.phase != Phase::NonCombatMovement || !s.decisions.empty() ||
      s.chance)
    return out;
  const auto active = s.currentNation();
  for (const auto &[owner, n] : s.nations)
    if (owner != active && politicallyFriendly(s, owner, active) &&
        !flag(n.turnFlags, MarkKey(mark::rail_permission, nationName(s, active)))) {
      V p(O{{"requester", V(nationName(s, active))}});
      out.push_back({"rail_permission_" + nationName(s, owner) + "_" + nationName(s, active),
                     "movement_grant_rail", politicalPlayer(s, owner), nationName(s, owner),
                     std::nullopt, p});
    }
  return out;
}
bool MovementRules::phaseComplete(const State &s) const {
  if (s.clock.phase == Phase::NonCombatMovement)
    for (const auto &[id, u] : s.units)
      if (movementController(s, u.owner) &&
          flag(u.turnFlags, mark::must_withdraw_from_chinese_gift))
        return false;
  return !gameplay_ || gameplay_->phaseComplete(s);
}
void MovementRules::apply(State &s, const Action &a) const {
  if (a.kind == "movement_grant_rail") {
    s.nations.at(nationNumber(s, a.nation))
        .turnFlags[MarkKey(mark::rail_permission, a.parameters.require("requester").asString())] = 1;
    return;
  }
  if (a.kind == "movement_factory_rail") {
    const auto id = a.parameters.require("facility").asString();
    std::vector<ZoneId> path;
    for (const auto &z : a.parameters.require("path").asArray())
      path.push_back(zoneNumber(s, z.asString()));
    RailArrival arrival;
    const auto result = factoryRoute(s, id, path, arrival);
    require(result.allowed, result.reason);
    require(arrival.mayStop, "A factory must stop in its own nation's territory");
    for (const auto &region : result.regions) {
      const auto counter = railCounter(s, region);
      s.nations.at(s.currentNation()).turnFlags[MarkKey(mark::rail_used, counter)] +=
          result.cost;
    }
    auto &f = s.facilities.at(id);
    if (arrival.specialFactory) s.world["med_factory"]=world::num(s.clock.roundIndex+1);
    f.zone = path.back();
    f.flags[mark::moved_this_turn] = 1;
    return;
  }
  if (a.kind != "movement_route") {
    require(bool(gameplay_), "Unknown movement action");
    gameplay_->apply(s, a);
    return;
  }
  const auto r = requestFrom(s, a);
  const auto result = validateRoute(s, r);
  require(result.allowed, result.reason);
  auto &u = s.units.at(r.unit);
  require(nationName(s, u.owner) == a.nation, "Movement action owner mismatch");
  const auto owner = u.owner;
  const auto from = u.zone;
  const bool attack = landRouteAttacks(s, owner, r);
  require(s.clock.phase != Phase::CombatMovement || attack,
          "Combat Movement land moves must start a combat (RB 9.1)");
  if (r.towed) {
    auto &artillery = s.units.at(*r.towed);
    const int remaining = std::min(2, u.movementRemaining.value_or(0));
    artillery.movementAllowance = 2;
    artillery.movementRemaining =
        result.exhaustsMovement ? 0 : remaining - result.cost;
    for (std::size_t i = 1; i < r.path.size(); ++i)
      artillery.route.push_back(r.path[i]);
    artillery.zone = r.path.back();
    artillery.commitments.insert(MarkKey(mark::towed_by, r.unit));
    u.commitments.insert(MarkKey(mark::towing, *r.towed));
    if (r.combat)
      artillery.commitments.insert(mark::combat_move);
  }
  const auto target = r.path.back();
  if (r.mode == MovementMode::StrategicRail ||
      r.mode == MovementMode::StrategicRiver) {
    for (const auto &region : result.regions) {
      const auto counter = railCounter(s, region);
      ++s.nations.at(s.currentNation()).turnFlags[MarkKey(mark::rail_used, counter)];
    }
    u.turnFlags[mark::strategic_moved] = 1;
  }
  if (r.mode == MovementMode::NarrowCrossing) {
    const auto crossing = crossingCounter(s, *edge(s, from, target), from, target);
    ++s.flags[MarkKey(mark::crossing_used, crossing)];
    if (r.combat)
      u.commitments.insert(mark::amphibious_assault);
  }
  if (r.mode == MovementMode::Blitz) {
    u.turnFlags.erase(mark::blitz_eligible);
    u.commitments.insert(MarkKey(mark::blitz_from, zoneName(s, from)));
    u.commitments.insert(MarkKey(mark::blitz_to, zoneName(s, target)));
  }
  for (std::size_t i = 1; i < r.path.size(); ++i)
    u.route.push_back(r.path[i]);
  u.zone = target;
  for (const auto &id : u.cargo)
    s.units.at(id).zone = target;
  u.movementRemaining =
      result.exhaustsMovement ? 0 : *u.movementRemaining - result.cost;
  if (r.combat)
    u.commitments.insert(mark::combat_move);
  if (flag(u.turnFlags, mark::must_withdraw_from_chinese_gift))
    u.turnFlags.erase(mark::must_withdraw_from_chinese_gift);
  if (attack) {
    recordLandAttack(s, owner, target);
    std::vector<Id> attackers{r.unit};
    std::map<Id, ZoneId> origins{{r.unit, r.path[r.path.size() - 2]}};
    if (r.towed) {
      attackers.push_back(*r.towed);
      origins[*r.towed] = r.path[r.path.size() - 2];
    }
    registerLandBattle(s, target, owner, attackers, origins);
  }
}
void MovementRules::applyChance(State &s, const ChanceRequest &r,
                                const ChanceOutcome &o) const {
  require(bool(gameplay_), "Unknown movement chance request");
  gameplay_->applyChance(s, r, o);
}
void MovementRules::finishTurn(State &s) const {
  require(bool(gameplay_), "Movement module requires income accounting");
  gameplay_->finishTurn(s);
}
void MovementRules::beginTurn(State &s) const {
  for (auto &[id, n] : s.nations)
    if (movementController(s, id))
      n.gameFlags[mark::logistics_last_turn_start] =
          static_cast<int>(s.clock.playerTurnSerial + 1);
  for (auto it = s.flags.begin(); it != s.flags.end();)
    if (it->first.base() == mark::crossing_used ||
        it->first.base() == mark::logistics_start_damaged)
      it = s.flags.erase(it);
    else
      ++it;
  for (const auto &[id, f] : s.facilities)
    s.flags[MarkKey(mark::logistics_start_damaged, id)] = f.damage;
  for (const auto &[id, r] : s.rails) {
    int damage = 0;
    for (const auto &[zone, d] : r.damageByEndpoint)
      damage += d;
    s.flags[MarkKey(mark::logistics_start_damaged, id)] = damage;
  }
  for (auto &[id, n] : s.nations)
    for (auto it = n.turnFlags.begin(); it != n.turnFlags.end();)
      if (it->first.base() == mark::rail_permission)
        it = n.turnFlags.erase(it);
      else
        ++it;
  if (gameplay_)
    gameplay_->beginTurn(s);
}
void MovementRules::finishPhase(State &s) const {
  if (gameplay_)
    gameplay_->finishPhase(s);
}
void MovementRules::settle(State &s) const {
  if (gameplay_)
    gameplay_->settle(s);
}
} // namespace game::campaign
