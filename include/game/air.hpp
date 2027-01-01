#pragma once
#include "game/campaign.hpp"
namespace game::campaign {
struct FlightResult {
    bool allowed{false};
    std::string reason;
    int cost{0};
};
bool isAircraft(const State &, const UnitState &);
// Whether an aircraft may carry a land unit of this type outside an airborne
// assault: an air transport one infantry-class unit, a Heavy Air Transport also
// one artillery or anti-aircraft artillery unit (RB 11.3.1 and 13.1.5). A
// strategic bomber carries only airborne infantry.
bool airCargoTypeFits(const State &, const UnitState &aircraft, UnitTypeId type);
// An aircraft flying a Maritime Air Patrol (RB 9.3.1). An aircraft aboard a
// carrier is not one: in a sea battle it keeps the deck choice of RB 10.7,
// step 2, and is lost with the battle if it stays on deck.
bool onMaritimeAirPatrol(const State &, const UnitState &);
// Whether this nation has an aircraft with an attack value in the zone,
// carried or not. A patrol plane may decline combat with its ships only when
// it has none (RB 9.3.1 and 9.4).
bool attackAircraftPresent(const State &, NationId nation, ZoneId zone);
FlightResult validateFlight(const State &, const Id &unit, const std::vector<ZoneId> &path, bool combat,
                            bool attackDestination = false);
// Where an airborne aircraft may land: zone names and carrier unit ids.
std::vector<Id> airLandingSpots(const State &, const Id &unit);
// Whether the aircraft may land in this zone.
bool airLandingAvailable(const State &, const Id &unit, ZoneId zone);
// Whether it may land at a destination named as a landing action names it:
// a carrier's unit id or a zone's name.
bool airLandingAvailable(const State &, const Id &unit, const Id &destination);
// Empty aircraft list checks every airborne attacker and aircraft on MAP.
// Carrier seats occupied by grounded cargo or reserved for scramble returns
// cannot also support another aircraft's proposed return.
bool airLandingPlanAvailable(const State &, const std::vector<Id> &aircraft = {});
// The joint plan that every move must keep (RB 9.3): carriers the mover can
// still sail may end in any sea zone they can reach, a carrier that sails
// launches its own aircraft first, and carried aircraft that can still fly
// ashore free their seats.
bool airLandingPlanReachable(const State &);
// How many of the moving side's airborne aircraft no such plan lands. Moves
// never raise it, so it is zero unless dice or another nation's turn left
// aircraft without a landing; those must not block moves that strand no one.
int airLandingShortfall(const State &);
// Whether a plan lands all of them but at most `shortfall`.
bool airLandingPlanReachableWithin(const State &, int shortfall);
// Whether `after`, a probe of a move from `before`, leaves no more aircraft
// without a landing; it solves `before` only when `after` lacks a complete plan.
bool airLandingsKept(const State &before, const State &after);
// Whether `unit` flying `path` keeps itself a landing and leaves no more
// aircraft without one, without changing or copying the state.
bool airFlightKeepsLandings(const State &, const Id &unit, const std::vector<ZoneId> &path);
// Whether `unit` can still land ashore after flying `path`: it then needs no
// carrier's seat, and takes none from another aircraft.
bool flightLandsAshore(const State &, const Id &unit, const std::vector<ZoneId> &path);
// The orders by which this nation's aircraft can attack the land zone in Combat
// Movement or support its attack there: those of AirRules::actions for the
// zone, without listing the others.
std::vector<Action> airAttackOrders(const State &, NationId nation, ZoneId zone);
// Whether the moving side has aircraft in flight or on patrol, whose landings
// its moves must keep; without them no move can strand one.
bool movingSideAirborne(const State &);
// The fewest airborne aircraft whose loss lets the rest land as the carriers
// stand; where there is a choice, earlier aircraft in unit order keep theirs.
std::vector<Id> strandedAircraft(const State &);
// Removes them, counting them in the state flag "stranded_aircraft_lost",
// when Combat Movement ends with nothing else legal. Normally their owner gives
// up the aircraft that must be lost first, choosing which.
void eliminateStrandedAircraft(State &);
void enforcePatrolLandingAvailability(State &);
void beginAirDefence(State &, const Id &battle);
void prepareLandAirborneDrop(State &, const Id &battle);
void finishAirCombat(State &, const Id &battle);
void returnScrambledAircraft(State &, bool finishedBattlesOnly);
bool canRecoverAttacker(const State &, const UnitState &carrier, ZoneId destination);
// RB10.2: carpet bombers return immediately after round one while the rest of
// the land battle pauses. The pending return choices live in BattleState.data.
void returnCarpetBombers(State &, const Id &battle, const std::vector<Id> &bombers);
int aaThreshold(const State &, const BattleState &);
void applyFacilityBombDamage(State &, const Id &facility, int damage);
void applyCityBombDamage(State &, ZoneId zone, int damage);
void applyRailBombDamage(State &, ZoneId zone, ZoneId borderNeighbor, int damage);
class AirRules final : public Rules {
  public:
    explicit AirRules(std::shared_ptr<const Rules> gameplay = nullptr);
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
