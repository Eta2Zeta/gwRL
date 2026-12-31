#pragma once

#include "game/campaign.hpp"

namespace game::campaign {

struct IncomeBreakdown {
    std::map<Id, int> components;
    int total{0};
    bool collectable{false};
};

int effectiveTerritorialIpp(const State &, ZoneId zone);
bool canAdvanceProject(const State &, const BuildProject &);
void advanceProject(State &, BuildProject &);
// Whether upgrading this unit to `type` leaves its transport, if it is aboard
// one, with cargo it may carry (RB 13.1.5, 13.1.6). An upgrade that would not
// cannot reach the unit and waits on the build queue (RB 12.3; RCL-021, answered
// by the rulebook).
bool upgradeKeepsCargo(const State &, const UnitState &unit, UnitTypeId type);
// Whether the nation keeps an account, its treasury. The scenario opens one for
// Japan, the KMT and the CCP (campaign_setup.cpp). None is opened or closed
// afterwards; a lost capital or a surrender only empties one. The network's
// input asks about these three treasuries only (zone_encoding.cpp).
bool keepsAccount(const Id &nation);
// Whether the rules can ever give this nation this part of an income: land
// for the three nations that keep an account, and Japan's bonus for the
// Chinese land it holds. evaluateIncome names no other part, and the network's
// input asks about these pairs only.
bool incomePartPossible(const Id &nation, const Id &part);
// Whether the nation can ever research. Only a major power is given research
// capacity, on its own turn (beginEconomyTurn), so only a nation that is or
// can become one ever holds a technology stage or a research attempt.
bool researchPossible(const Id &nation);
// Stage and Calendar Turn limits apply to every source of a research die.
bool canResearchTechnology(const State&, const NationState&, TechnologyId);
// The nation's income as the position stands: its parts, whether the nation
// may collect it, and the total it would collect.
IncomeBreakdown evaluateIncome(const State &, NationId nation);
// Stores the parts of every nation's income in the state. EconomyRules::settle
// does this at the end of every transition, so a recorded position never
// carries an income from before land changed hands.
void refreshIncome(State &);
void reconcileCapturedFacilities(State &, ZoneId zone, std::optional<NationId> oldOwner,
                                 NationId newOwner);
bool lendLeasePermitted(const State &, NationId sender, NationId recipient);
std::vector<Action> lendLeaseActions(const State &);
bool applyLendLeaseAction(State &, const Action &);
// Beginning-of-turn capacities are caps; damage and lost supply can lower them.
int facilityCapacity(const State &, NationId nation, const Id &facility, bool repair = false);
void beginEconomyTurn(State &);
void finishEconomyPlacement(State &);
// Used by strategic bombing. Setbacks undo progress, never refund payments.
void damageConstruction(State &, const Id &project, int damage);
std::vector<Action> economyActions(const State &);
bool applyEconomyAction(State &, const Action &);
bool applyEconomyChance(State &, const ChanceRequest &, const ChanceOutcome &);

class EconomyRules final : public Rules {
  public:
    explicit EconomyRules(std::shared_ptr<const Rules> gameplay = nullptr);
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
