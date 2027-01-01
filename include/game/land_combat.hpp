#pragma once

#include "game/campaign.hpp"
#include "game/catalog.hpp"

namespace game::campaign {

// Movement supplies the final approach zone independently for every contingent.
// Registration does not resolve combat or roll dice, including empty attacks.
Id registerLandBattle(State &, ZoneId zone, NationId attacker, const std::vector<Id> &units,
                      const std::map<Id, ZoneId> &origins);
Id registerAttritionBattle(State &, ZoneId zone, NationId attacker, const std::vector<Id> &units);
void beginLandBattle(State &, const Id &battle);

struct LandCombatStats {
    std::optional<int> threshold;
    int dice{0};
    int targetSelection{0};
    std::set<Id> targetClasses;
    bool firstStrike{false};
};
LandCombatStats landCombatStats(const State &, const BattleState &, const Id &unit, bool attacking,
                                int round);
bool citySurrounded(const State &, ZoneId zone, NationId defender);
// Zero means terrain does not cap the number of rounds in this battle.
int landCombatRoundLimit(const State &, const BattleState &);
std::set<ZoneId> landRetreatOrigins(const State &, const BattleState &);
std::vector<Id> blitzEligible(const State &, const BattleState &);
// The combat menu's "progress battle" actions that clear finished land battles.
// A finished battle stays listed until its follow-ups (aircraft landings, blitz
// pairing, capture choices) are done, so these exist only when nothing is pending.
std::vector<Action> landBattleClearing(const State &);

class LandCombatRules final : public Rules {
  public:
    explicit LandCombatRules(std::shared_ptr<const Rules> gameplay = nullptr);
    Id id() const override;
    std::vector<Action> actions(const State &) const override;
    std::vector<Action> interrupts(const State &) const override;
    bool phaseComplete(const State &) const override;
    void apply(State &, const Action &) const override;
    void applyChance(State &, const ChanceRequest &, const ChanceOutcome &) const override;
    void finishTurn(State &) const override;
    void beginTurn(State &) const override;
    void finishPhase(State &) const override;
    void settle(State &) const override;

  private:
    std::shared_ptr<const Rules> gameplay_;
};

} // namespace game::campaign
