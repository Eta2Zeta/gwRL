#include "game/naval.hpp"
#include "game/catalog.hpp"

#include <algorithm>
#include <stdexcept>

namespace game::campaign {
namespace {
bool activeNavalBattle(const State &s) {
  for (const auto &[id, b] : s.battles)
    if (b.flags.contains(mark::naval_battle) && b.flags.at(mark::naval_battle) &&
        !(b.flags.contains(mark::finished) && b.flags.at(mark::finished)) &&
        b.stage != "naval_declared")
      return true;
  return false;
}
} // namespace

int navalCompletedTurns(const State &s, NationId nation) {
  if (const auto found = s.completedTurns.find(nation);
      found != s.completedTurns.end())
    return found->second;
  const auto &n = s.nations.at(nation);
  if (n.controllerNation && s.completedTurns.contains(*n.controllerNation))
    return s.completedTurns.at(*n.controllerNation);
  if (nation == knownNations(s).dadao &&
      n.gameFlags.contains(mark::direct_axis_control_after_japan_surrender))
    return s.completedTurns.at(nationNumber(s, "japan"));
  throw std::runtime_error("Nation has no operational calendar turn: " +
                           nationName(s, nation));
}

NavalRules::NavalRules(std::shared_ptr<const Rules> gameplay)
    : gameplay_(std::move(gameplay)) {}
Id NavalRules::id() const {
  return "gw36_naval_v43:" + (gameplay_ ? gameplay_->id() : Id("none"));
}
std::vector<Action> NavalRules::actions(const State &s) const {
  if (s.chance || !s.decisions.empty())
    return {};
  if (s.flags.contains(mark::immediate_land_battles) &&
      s.flags.at(mark::immediate_land_battles))
    return gameplay_ ? gameplay_->actions(s) : std::vector<Action>{};
  auto combat = navalCombatActions(s);
  for (const auto &a : combat)
    if (a.kind == "naval_finish_battle")
      return {a};
  auto operations = navalOperationActions(s);
  combat.insert(combat.end(), operations.begin(), operations.end());
  if (activeNavalBattle(s) || (s.flags.contains(mark::immediate_naval_battles) &&
                               s.flags.at(mark::immediate_naval_battles)))
    return combat;
  auto out = gameplay_ ? gameplay_->actions(s) : std::vector<Action>{};
  out.insert(out.end(), combat.begin(), combat.end());
  auto movement = navalMovementActions(s);
  out.insert(out.end(), movement.begin(), movement.end());
  if (s.flags.contains(mark::naval_berthing) && s.flags.at(mark::naval_berthing))
    out.erase(
        std::remove_if(
            out.begin(), out.end(),
            [&](const Action &a) {
              if (a.kind == "naval_enter_port")
                return false;
              const auto *id = a.parameters.find("unit");
              if (!id || !s.units.contains(id->asString()))
                return true;
              const auto &u = s.units.at(id->asString());
              const bool landing = u.turnFlags.contains(mark::air_in_flight) &&
                                   u.turnFlags.at(mark::air_in_flight) &&
                                   (a.kind == "air_land_noncombat" ||
                                    a.kind == "air_failed_landing");
              const bool withdrawal =
                  u.turnFlags.contains(mark::must_withdraw_from_chinese_gift) &&
                  u.turnFlags.at(mark::must_withdraw_from_chinese_gift) &&
                  (a.kind == "movement_route" || a.kind == "naval_load");
              // Militia aboard must still land in their Home Country (RB).
              const auto *cargo = a.parameters.find("cargo");
              const bool militia =
                  (a.kind == "naval_unload" && u.type == knownUnitTypes(s).militia) ||
                  (a.kind == "air_unload" && cargo &&
                   s.units.at(cargo->asString()).type == knownUnitTypes(s).militia);
              return !landing && !withdrawal && !militia;
            }),
        out.end());
  return out;
}
std::vector<Action> NavalRules::interrupts(const State &s) const {
  if (activeNavalBattle(s))
    return {};
  return gameplay_ ? gameplay_->interrupts(s) : std::vector<Action>{};
}
bool NavalRules::phaseComplete(const State &s) const {
  return navalCombatPhaseComplete(s) && navalMovementPhaseComplete(s) &&
         navalOperationPhaseComplete(s) &&
         (!gameplay_ || gameplay_->phaseComplete(s));
}
void NavalRules::apply(State &s, const Action &a) const {
  if (a.kind == "naval_finish_battle") {
    const auto battle = a.parameters.require("battle").asString();
    const auto data = s.battles.at(battle).data;
    if (applyNavalCombatAction(s, a)) {
      if (const auto *facility = data.find("port_evacuation"))
        resumeDamagedPortEvacuation(
            s, facility->asString(),
            data.find("evacuation_selection_complete") &&
                    data.require("evacuation_selection_complete").asBool()
                ? 3
                : data.require("evacuated").asInt());
      return;
    }
  }
  if (applyNavalCombatAction(s, a) || applyNavalMovementAction(s, a) ||
      applyNavalOperationAction(s, a))
    return;
  if (!gameplay_)
    throw std::runtime_error("Unknown naval action: " + a.kind);
  gameplay_->apply(s, a);
}
void NavalRules::applyChance(State &s, const ChanceRequest &r,
                             const ChanceOutcome &o) const {
  if (applyNavalCombatChance(s, r, o) || applyNavalMovementChance(s, r, o) ||
      applyNavalOperationChance(s, r, o))
    return;
  if (!gameplay_)
    throw std::runtime_error("Unknown naval chance: " + r.purpose);
  gameplay_->applyChance(s, r, o);
}
void NavalRules::beginTurn(State &s) const {
  if (gameplay_)
    gameplay_->beginTurn(s);
  beginNavalMovementTurn(s);
  for (auto &[id, unit] : s.units) {
    if (!movementController(s, unit.owner))
      continue;
    // When a unit was last loaded or put ashore in a port binds it only until
    // its next turn. Kept longer, the marks would tell units apart that are
    // alike in every rule, and an attack asks about each kind (unitGroups).
    unit.gameFlags.erase(mark::naval_loaded_completed_turns);
    unit.gameFlags.erase(mark::port_unloaded_round);
    if (unit.gameFlags.contains(mark::skeleton_crew) &&
        unit.gameFlags.at(mark::skeleton_crew) &&
        !unit.gameFlags.contains(mark::skeleton_crew_until_own_turn))
      unit.gameFlags[mark::skeleton_crew_until_own_turn] =
          navalCompletedTurns(s, unit.owner) + 1;
  }
}
void NavalRules::finishPhase(State &s) const {
  callOffUnclearedAssaults(s);
  finishNavalMovementPhase(s);
  if (gameplay_)
    gameplay_->finishPhase(s);
  finishNavalOperationPhase(s);
}
void NavalRules::finishTurn(State &s) const {
  if (!gameplay_)
    throw std::runtime_error("Naval rules require income accounting");
  gameplay_->finishTurn(s);
  for (auto &[id, unit] : s.units) {
    unit.turnFlags.erase(mark::submerged);
    unit.gameFlags.erase(mark::submerged);
    if (!movementController(s, unit.owner))
      continue;
    const auto skeleton = unit.gameFlags.find(mark::skeleton_crew_until_own_turn);
    if (skeleton != unit.gameFlags.end() &&
        navalCompletedTurns(s, unit.owner) + 1 >= skeleton->second) {
      unit.gameFlags.erase(skeleton);
      unit.gameFlags.erase(mark::skeleton_crew);
    }
  }
}
void NavalRules::settle(State &s) const {
  if (gameplay_)
    gameplay_->settle(s);
  if (s.isWorld()) offerScreeningContinuation(s);
}
} // namespace game::campaign
