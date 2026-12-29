#include "game/air.hpp"
#include "game/world.hpp"
#include "game/campaign.hpp"
#include "game/catalog.hpp"
#include "game/naval.hpp"
#include "game/politics.hpp"
#include "game/position_facts.hpp"

#include <algorithm>
#include <functional>
#include <charconv>
#include <cmath>
#include <limits>
#include <list>
#include <mutex>
#include <stdexcept>
#include <unordered_map>

namespace game::campaign {
namespace {
using V = json::Value;
using O = V::Object;
using A = V::Array;

// Builds the message only on failure; most messages are literals.
template <class Message> void require(bool condition, const Message &message) {
    if (!condition) throw std::runtime_error(message);
}

// This thread's open position scopes, innermost first.
thread_local const PositionScope::Open* openScopes = nullptr;

std::uint64_t nextRandom(std::uint64_t& state) {
    std::uint64_t value = (state += UINT64_C(0x9e3779b97f4a7c15));
    value = (value ^ (value >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    value = (value ^ (value >> 27)) * UINT64_C(0x94d049bb133111eb);
    return value ^ (value >> 31);
}

std::uint64_t counter(const V& value) {
    const auto& text = value.asString();
    require(!text.empty() && (text.size() == 1 || text.front() != '0'), "Invalid execution counter");
    std::uint64_t result = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), result);
    require(error == std::errc{} && end == text.data() + text.size(), "Invalid execution counter");
    return result;
}

void validateStream(const std::string& stream) {
    require(stream == "actual" || stream == "search" || stream == "training", "Unknown random stream");
}

void validateDie(const DieSpec& die) {
    require(die.sides >= 2 && die.maxRerolls >= 0, "Invalid die sides or reroll count");
    for (int face : die.rerollFaces) require(face > 0 && face <= die.sides, "Invalid conditional reroll face");
}

bool workClear(const State& state) {
    return state.decisions.empty() && !state.chance && state.battles.empty() && state.battleOrder.empty();
}

bool sameClock(const Clock& a, const Clock& b, bool ignoreIncome = false) {
    return a.roundIndex == b.roundIndex && a.nationIndex == b.nationIndex
        && a.phase == b.phase && a.completedRounds == b.completedRounds
        && a.playerTurnSerial == b.playerTurnSerial
        && (ignoreIncome || a.incomeCollected == b.incomeCollected);
}

void checkHookClock(const State& state, const Clock& before, bool terminal, bool ignoreIncome = false) {
    require(sameClock(state.clock, before, ignoreIncome) && state.terminal == terminal,
            "Rules hooks must not advance the campaign clock or terminal state");
}

bool phaseWorkClear(const State& state) {
    const auto immediate = state.flags.find(mark::immediate_land_battles);
    if (immediate != state.flags.end() && immediate->second) return false;
    const auto naval = state.flags.find(mark::immediate_naval_battles);
    if (naval != state.flags.end() && naval->second) return false;
    if (workClear(state)) return true;
    if (!state.decisions.empty() || state.chance) return false;
    // Assaults that can no longer go ahead are called off as Combat ends (RCL-018).
    if (state.clock.phase == Phase::Combat)
        return std::all_of(state.battles.begin(), state.battles.end(),
                           [&](const auto& entry) { return assaultCalledOff(state, entry.second); }) &&
               std::all_of(state.battleOrder.begin(), state.battleOrder.end(),
                           [&](const Id& id) { return state.battles.contains(id); });
    if (state.clock.phase != Phase::CombatMovement) return false;
    for (const auto& [id,battle] : state.battles)
        if (battle.stage != "awaiting_combat_rules" && battle.stage != "air_declared"
                && battle.stage != "naval_declared" && battle.stage != "amphibious_declared") return false;
    return true;
}

// Combat Movement ends once every airborne aircraft can land as the carriers
// stand, after the owner gives up any that no plan can land. Should no legal
// move reach that, the phase may still end when nothing else is legal, and the
// aircraft that cannot land are lost before combat.
bool strandedAircraftMayEndPhase(const State& state, const Rules& rules) {
    if (state.clock.phase != Phase::CombatMovement || strandedAircraft(state).empty()) return false;
    State after = state.clone();
    eliminateStrandedAircraft(after);
    return phaseWorkClear(after) && rules.phaseComplete(after);
}

Action endPhaseAction(const State& state, const Id& player) {
    Action action;
    action.id = "end_phase";
    action.kind = "end_phase";
    action.player = player;
    action.nation = state.currentNationName();
    return action;
}

bool reserved(const Action& action) {
    return action.id == "end_phase" || action.kind == "end_phase";
}

void increment(int& value, const std::string& name) {
    require(value < std::numeric_limits<int>::max(), name + " overflow");
    ++value;
}

// A transition rereads only the history it added. Rules hold a mutable State,
// so check that they only appended: copies of a log share their events, so the
// last event's address identifies everything recorded up to it. Holding the event
// keeps that address from being reused by a rewritten log, since a search copy's
// own events have no other owner.
class RecordedHistory {
  public:
    explicit RecordedHistory(const State& state)
        : size_(state.history.size()), last_(state.history.lastEntry()) {}
    void validate(const State& state) const {
        require(state.history.size() >= size_ && (!last_ || &state.history[size_ - 1] == last_.get()),
                "Rules changed recorded history");
        state.validate(size_);
    }

  private:
    std::size_t size_;
    std::shared_ptr<const Event> last_;
};

void prepareTurnStart(State& state) {
    const auto active = state.currentNation();
    state.nations.at(active).turnFlags.clear();
    for (auto& [id, unit] : state.units) {
        if (unit.owner != active) continue;
        unit.turnFlags.clear();
        unit.commitments.clear();
        unit.turnOrigin = unit.zone;
        unit.route.clear();
        if(state.definition->catalog) {
            unit.movementAllowance=state.definition->catalog->stats(
                unit.type,unit.damage,catalogContext(state,unit.owner,unit.zone)).movement;
        }
        unit.movementRemaining = unit.movementAllowance;
    }
    // An alignment's mark (see incorporateNation) lasts only for its own
    // Player Turn, so observations carry no stale marks.
    for (auto& [id, territory] : state.territories)
        territory.flags.erase(mark::aligned_turn);
    state.captureTurnStart();
}

// Each game thread applies its own engine's moves, so the mark is per thread.
thread_local const Action* menuCheckedAction = nullptr;

}  // namespace

MenuCheckedAction::MenuCheckedAction(const Action& action) : outer_(menuCheckedAction) {
    menuCheckedAction = &action;
}
MenuCheckedAction::~MenuCheckedAction() { menuCheckedAction = outer_; }
bool MenuCheckedAction::marks(const Action& action) { return menuCheckedAction == &action; }

struct Engine::ActionMenu {
    std::vector<Action> actions;
};

namespace {

// Every action of a menu has an identity of its own.
void requireDistinctIds(const std::vector<Action>& actions, const char* message) {
    std::vector<const Id*> ids;
    ids.reserve(actions.size());
    for (const auto& action : actions) ids.push_back(&action.id);
    std::sort(ids.begin(), ids.end(), [](const Id* a, const Id* b) { return *a < *b; });
    for (std::size_t i = 1; i < ids.size(); ++i) require(*ids[i - 1] != *ids[i], message);
}

// Whether a menu allows `action`: it is one of the menu's own actions, as the
// search plays them, or it equals the menu's action of its identity in every
// public feature, as an action from a policy, a replay or Python must.
bool allowedBy(const std::vector<Action>& menu, const Action& action) {
    const std::less<const Action*> before;
    if (!menu.empty() && !before(&action, menu.data()) && before(&action, menu.data() + menu.size())) return true;
    for (const auto& listed : menu)
        if (listed.id == action.id) return canonicalJson(actionJson(listed)) == canonicalJson(actionJson(action));
    return false;
}

}  // namespace

struct Engine::DecisionCache {
    std::mutex mutex;
    std::shared_ptr<const ActionMenu> actions;
    std::shared_ptr<const ActionMenu> interrupts;
    // The state's planning key (State::planningKey), seeded only from a newly
    // computed final runtime-event key; loaded event history can contain
    // intermediate/stale keys and is never trusted here.
    std::optional<std::string> stateKey;
    // Its canonical key (State::canonicalKey), worked out only when asked for.
    std::optional<std::string> canonicalKey;
};

struct Engine::MenuTable {
    static constexpr std::size_t limit = 64;
    std::mutex mutex;
    std::list<std::string> recent;
    std::unordered_map<std::string, std::pair<std::shared_ptr<const ActionMenu>, std::list<std::string>::iterator>> menus;

    std::shared_ptr<const ActionMenu> find(const std::string& key) {
        std::lock_guard lock(mutex);
        const auto found = menus.find(key);
        if (found == menus.end()) return nullptr;
        recent.splice(recent.end(), recent, found->second.second);
        return found->second.first;
    }

    void insert(const std::string& key, std::shared_ptr<const ActionMenu> menu) {
        std::lock_guard lock(mutex);
        if (menus.contains(key)) return;
        recent.push_back(key);
        menus.emplace(key, std::make_pair(std::move(menu), std::prev(recent.end())));
        while (menus.size() > limit) {
            menus.erase(recent.front());
            recent.pop_front();
        }
    }
};

void Engine::invalidateDecisionCache() {
    decisionCache_ = std::make_shared<DecisionCache>();
}

RandomStreams RandomStreams::seeded(std::uint64_t seed) {
    RandomStreams result;
    result.actual = nextRandom(seed);
    result.search = nextRandom(seed);
    result.training = nextRandom(seed);
    return result;
}

int RandomStreams::roll(int sides) {
    require(sides > 0, "Die must have positive sides");
    validateStream(active);
    if (!testTape.empty()) {
        require(tapePosition < testTape.size(), "Test dice tape exhausted");
        const int face = testTape[tapePosition];
        require(face > 0 && face <= sides, "Test dice tape face outside die range");
        ++tapePosition;
        return face;
    }
    require(tapePosition == 0, "Empty test dice tape has nonzero position");
    auto& state = active == "actual" ? actual : active == "search" ? search : training;
    const auto bound = static_cast<std::uint64_t>(sides);
    const auto threshold = -bound % bound;
    std::uint64_t value;
    do { value = nextRandom(state); } while (value < threshold);
    return static_cast<int>(value % bound) + 1;
}

V RandomStreams::toJson() const {
    validateStream(active);
    require(tapePosition <= testTape.size(), "Invalid test dice tape position");
    A tape;
    for (int face : testTape) {
        require(face > 0, "Invalid test dice tape face");
        tape.emplace_back(static_cast<double>(face));
    }
    return V(O{{"actual", V(std::to_string(actual))}, {"search", V(std::to_string(search))},
               {"training", V(std::to_string(training))}, {"active", V(active)},
               {"test_tape", V(std::move(tape))}, {"tape_position", V(std::to_string(tapePosition))}});
}

RandomStreams RandomStreams::fromJson(const V& value) {
    require(value.asObject().size() == 6, "Invalid random stream fields");
    RandomStreams result;
    result.actual = counter(value.require("actual"));
    result.search = counter(value.require("search"));
    result.training = counter(value.require("training"));
    result.active = value.require("active").asString();
    validateStream(result.active);
    for (const auto& face : value.require("test_tape").asArray()) {
        const int number = face.asInt();
        require(number > 0, "Invalid test dice tape face");
        result.testTape.push_back(number);
    }
    const auto position = counter(value.require("tape_position"));
    require(position <= result.testTape.size(), "Invalid test dice tape position");
    result.tapePosition = static_cast<std::size_t>(position);
    return result;
}

std::vector<int> effectiveResults(const ChanceRequest& request, const ChanceOutcome& outcome) {
    require(outcome.faces.size() == request.dice.size(), "Chance outcome has wrong dice count");
    std::vector<int> result;
    for (std::size_t index = 0; index < request.dice.size(); ++index) {
        const auto& die = request.dice[index];
        const auto& faces = outcome.faces[index];
        validateDie(die);
        require(!faces.empty() && faces.size() - 1 <= static_cast<std::size_t>(die.maxRerolls),
                "Chance outcome has invalid reroll count");
        for (std::size_t roll = 0; roll < faces.size(); ++roll) {
            require(faces[roll] > 0 && faces[roll] <= die.sides, "Chance face outside die range");
            const bool mustReroll = die.rerollFaces.contains(faces[roll])
                && roll < static_cast<std::size_t>(die.maxRerolls);
            require(mustReroll == (roll + 1 < faces.size()), "Chance outcome violates conditional reroll");
        }
        const auto effective = static_cast<long long>(faces.back()) + die.modifier;
        require(effective >= std::numeric_limits<int>::min() && effective <= std::numeric_limits<int>::max(),
                "Modified die result overflow");
        result.push_back(static_cast<int>(effective));
    }
    return result;
}

double outcomeProbability(const ChanceRequest& request, const ChanceOutcome& outcome) {
    (void)effectiveResults(request, outcome);
    double probability = 1;
    for (std::size_t index = 0; index < request.dice.size(); ++index)
        for (std::size_t roll = 0; roll < outcome.faces[index].size(); ++roll)
            probability /= request.dice[index].sides;
    return probability;
}

Engine::Engine(State initial, std::shared_ptr<const Rules> rules, std::uint64_t seed)
    : state_(std::move(initial)), rules_(std::move(rules)), random_(RandomStreams::seeded(seed)),
      decisionCache_(std::make_shared<DecisionCache>()), menuTable_(std::make_shared<MenuTable>()) {
    require(rules_ && !rules_->id().empty(), "Campaign execution requires an explicit rules module");
    state_.validate();
}

Engine Engine::start(State initial, std::shared_ptr<const Rules> rules, std::uint64_t seed) {
    Engine result(std::move(initial), std::move(rules), seed);
    const auto& clock = result.state_.clock;
    require(!result.state_.terminal && clock.roundIndex == 0 && clock.nationIndex == 0
            && clock.phase == Phase::Production && clock.completedRounds == 0
            && clock.playerTurnSerial == 0 && !clock.incomeCollected
            && result.state_.history.empty() && workClear(result.state_)
            && !result.state_.flags.contains(mark::campaign_started), "Campaign start requires a fresh state");
    for (const auto& [nation, count] : result.state_.completedTurns)
        require(count == 0, "Campaign start has completed national turns");
    // The __ prefix is reserved for runtime bookkeeping. Keep this marker in
    // state so a fresh-position restore cannot accidentally begin twice.
    result.state_.flags[mark::campaign_started] = 1;
    prepareTurnStart(result.state_);
    const auto before = result.state_.clock;
    result.rules_->beginTurn(result.state_);
    checkHookClock(result.state_, before, false);
    result.settle();
    result.state_.validate();
    return result;
}

PositionFacts* positionFacts(const State& state) {
    for (auto* open = openScopes; open; open = open->outer)
        if (open->state == &state) return open->facts;
    return nullptr;
}
PositionScope::PositionScope(const State& state) : previous_(openScopes) {
    if (positionFacts(state)) return;
    open_ = {&state, &facts_.emplace(), openScopes};
    openScopes = &open_;
}
PositionScope::~PositionScope() { openScopes = previous_; }

std::shared_ptr<const Engine::ActionMenu> Engine::actionMenu() const {
    requireIntact();
    std::lock_guard lock(decisionCache_->mutex);
    if (decisionCache_->actions) return decisionCache_->actions;
    auto menu = std::make_shared<ActionMenu>();
    const auto finish = [&]() -> std::shared_ptr<const ActionMenu> {
        decisionCache_->actions = menu;
        return menu;
    };
    if (state_.terminal || state_.chance) return finish();
    const auto player = state_.decisionPlayer();
    if (!player) return finish();
    // Rules read only the complete decision state that the planning key covers,
    // never history or random streams. Clones of this engine reaching the same
    // state therefore share one immutable menu; step still compares payloads.
    if (!decisionCache_->stateKey) decisionCache_->stateKey = state_.planningKey();
    const auto& key = *decisionCache_->stateKey;
    if (auto shared = menuTable_->find(key)) {
        decisionCache_->actions = shared;
        return shared;
    }
    const bool decisionPending = !state_.decisions.empty();
    auto& actions = menu->actions;
    const PositionScope scope(state_);  // Covers the phase check below too.
    actions = decisionPending ? state_.decisions.back().options : rules_->actions(state_);
    const auto immediate = state_.flags.find(mark::immediate_land_battles);
    if (!decisionPending && immediate != state_.flags.end() && immediate->second)
        actions.erase(std::remove_if(actions.begin(), actions.end(), [](const Action& action) {
            return action.kind != "land_begin_battle" && action.kind != "land_progress_battle";
        }), actions.end());
    for (auto& action : actions) {
        require(!action.id.empty() && !action.kind.empty() && !reserved(action), "Rules action uses an empty or reserved identity");
        require(action.parameters.isObject(), "Action parameters must be an object");
        require(action.player == *player, "Rules action routes to wrong player");
        if (decisionPending) {
            const auto& decision = state_.decisions.back();
            require(action.nation == decision.nation && action.decision == decision.id,
                    "Rules action does not match pending decision");
        } else {
            const auto acting=findNation(state_,action.nation);
            require(state_.nations.contains(acting),"Rules action names an unknown nation");
            const auto &nation=state_.nations.at(*acting);
            const bool directAxis=*acting==knownNations(state_).dadao && state_.currentNation()==knownNations(state_).japan &&
                nation.gameFlags.contains(mark::direct_axis_control_after_japan_surrender) &&
                nation.gameFlags.at(mark::direct_axis_control_after_japan_surrender)!=0;
            require((*acting == state_.currentNation() ||
                     controlledBy(state_,*acting,state_.currentNation()) || directAxis) && !action.decision,
                    "Rules action does not match active nation");
        }
    }
    requireDistinctIds(actions, "Rules actions have duplicate IDs");
    if (!decisionPending && phaseWorkClear(state_) &&
        (rules_->phaseComplete(state_) || (actions.empty() && strandedAircraftMayEndPhase(state_, *rules_))))
        actions.push_back(endPhaseAction(state_, *player));  // Its reserved identity no rules action has.
    menuTable_->insert(key, menu);
    return finish();
}

std::vector<Action> Engine::legalActions() const {
    return actionMenu()->actions;
}

std::shared_ptr<const std::vector<Action>> Engine::legalActionMenu() const {
    const auto menu = actionMenu();
    return {menu, &menu->actions};
}

// An ordinary engine changes a copy and swaps it in, so a failure leaves it as
// it was. A disposable engine changes itself. A failure then leaves no position
// behind, and CampaignEnv copies still share their source's cached key and
// observation, so unfinished_ stays set and every later call is refused.
template <class Change> void Engine::transition(Change&& change) {
    if (disposable_) {
        unfinished_ = true;
        invalidateDecisionCache();
        change(*this);
        if (failTransitionsForTesting_) throw std::runtime_error("A transition failed, as a test asked");
        unfinished_ = false;
        return;
    }
    Engine next = clone();
    next.invalidateDecisionCache();
    change(next);
    if (failTransitionsForTesting_) throw std::runtime_error("A transition failed, as a test asked");
    *this = std::move(next);
}

void Engine::step(const Action& action) {
    const auto menu = actionMenu();
    require(allowedBy(menu->actions, action), "Illegal campaign action");
    // Changing state_ in place can destroy the decision option passed here.
    transition([chosen = action](Engine& next) {
        const RecordedHistory recorded(next.state_);
        if (reserved(chosen)) next.endPhase();
        else {
            const auto before = next.state_.clock;
            const bool terminal = next.state_.terminal;
            {
                // The menu check above found this very action in the menu of
                // the position it is applied to.
                const MenuCheckedAction checked(chosen);
                next.rules_->apply(next.state_, chosen);
            }
            checkHookClock(next.state_, before, terminal);
        }
        next.settle();
        recorded.validate(next.state_);
        const auto stateKey=next.state_.planningKey();
        next.state_.history.push_back(Event{"action", actionJson(chosen), stateKey});
        next.decisionCache_->stateKey=stateKey;
    });
}

std::shared_ptr<const Engine::ActionMenu> Engine::interruptMenu() const {
    requireIntact();
    std::lock_guard lock(decisionCache_->mutex);
    if (decisionCache_->interrupts) return decisionCache_->interrupts;
    auto menu = std::make_shared<ActionMenu>();
    const auto finish = [&]() -> std::shared_ptr<const ActionMenu> {
        decisionCache_->interrupts = menu;
        return menu;
    };
    if(state_.terminal||state_.chance)return finish();
    const auto immediate = state_.flags.find(mark::immediate_land_battles);
    if (immediate != state_.flags.end() && immediate->second) return finish();
    const auto naval = state_.flags.find(mark::immediate_naval_battles);
    if (naval != state_.flags.end() && naval->second) return finish();
    auto& actions=menu->actions;
    const PositionScope scope(state_);
    actions=rules_->interrupts(state_);
    for(auto& action:actions) {
        require(!reserved(action)&&!action.id.empty(),"Invalid political interrupt identity");
        const auto acting=findNation(state_,action.nation);
        require(state_.nations.contains(acting)&&state_.nations.at(*acting).player==action.player,
                "Interrupt entitlement mismatch");
        require(!action.decision&&action.parameters.isObject(),"Invalid interrupt payload");
    }
    requireDistinctIds(actions, "Invalid political interrupt identity");
    return finish();
}

std::vector<Action> Engine::legalInterrupts() const {
    return interruptMenu()->actions;
}

std::shared_ptr<const std::vector<Action>> Engine::legalInterruptMenu() const {
    const auto menu = interruptMenu();
    return {menu, &menu->actions};
}

void Engine::interrupt(const Action& action) {
    const auto menu=interruptMenu();
    require(allowedBy(menu->actions, action), "Illegal campaign interrupt");
    transition([chosen=action](Engine& next) {
        const RecordedHistory recorded(next.state_);
        const auto before=next.state_.clock;
        const bool beforeTerminal=next.state_.terminal;
        next.rules_->apply(next.state_,chosen);
        checkHookClock(next.state_,before,beforeTerminal);
        next.settle();
        recorded.validate(next.state_);
        const auto stateKey=next.state_.planningKey();
        next.state_.history.push_back(Event{"interrupt",actionJson(chosen),stateKey});
        next.decisionCache_->stateKey=stateKey;
    });
}

void Engine::resolveChance() {
    requireIntact();
    require(!state_.terminal && state_.chance.has_value(), "No pending campaign chance request");
    transition([](Engine& next) {
        const ChanceRequest request = *next.state_.chance;
        ChanceOutcome outcome;
        for (const auto& die : request.dice) {
            validateDie(die);
            std::vector<int> faces;
            for (int count = 0;; ++count) {
                const int face = next.random_.roll(die.sides);
                faces.push_back(face);
                if (!die.rerollFaces.contains(face) || count == die.maxRerolls) break;
            }
            outcome.faces.push_back(std::move(faces));
        }
        next.commitChance(request, outcome);
    });
}

void Engine::applyChanceOutcome(const std::string& expectedKey, const ChanceOutcome& outcome) {
    requireIntact();
    require(!state_.terminal && state_.chance.has_value(), "No pending campaign chance request");
    require(planningKey() == expectedKey, "Stale campaign chance outcome");
    (void)effectiveResults(*state_.chance, outcome);  // An invalid outcome changes nothing, in place or not.
    transition([&outcome](Engine& next) {
        const auto request = *next.state_.chance;
        next.commitChance(request, outcome);
    });
}

void Engine::commitChance(const ChanceRequest& request, const ChanceOutcome& outcome) {
    (void)effectiveResults(request, outcome);
    const RecordedHistory recorded(state_);
    const auto before = state_.clock;
    const bool terminal = state_.terminal;
    state_.chance.reset();
    rules_->applyChance(state_, request, outcome);
    checkHookClock(state_, before, terminal);
    settle();
    recorded.validate(state_);
    const auto stateKey = state_.planningKey();
    state_.history.push_back(Event{"chance", V(O{{"request_id", V(request.id)}, {"outcome", outcomeJson(outcome)}}), stateKey});
    decisionCache_->stateKey = stateKey;
}

void Engine::settle() {
    const auto before = state_.clock;
    const bool terminal = state_.terminal;
    rules_->settle(state_);
    checkHookClock(state_, before, terminal);
    if (state_.isWorld() && state_.world.contains("winner")) {
        require(workClear(state_) && state_.clock.incomeCollected, "World victory with unresolved decisions");
        state_.terminal=true;
        increment(state_.completedTurns[state_.currentNation()], "Completed national turns");
        ++state_.clock.playerTurnSerial;
        if (state_.clock.nationIndex+1==int(state_.definition->turnOrder.size()))
            ++state_.clock.completedRounds;
    }
}

void Engine::endPhase() {
    // Aircraft that cannot land as the carriers stand are lost as Combat Movement ends.
    if (state_.clock.phase == Phase::CombatMovement && !airLandingPlanAvailable(state_))
        eliminateStrandedAircraft(state_);
    require(phaseWorkClear(state_) && rules_->phaseComplete(state_), "Campaign phase is not complete");
    const auto beforePhase=state_.clock;
    const bool beforeTerminal=state_.terminal;
    rules_->finishPhase(state_);
    checkHookClock(state_,beforePhase,beforeTerminal);
    if(!phaseWorkClear(state_))return;
    switch (state_.clock.phase) {
        case Phase::Production: state_.clock.phase = Phase::CombatMovement; return;
        case Phase::CombatMovement: state_.clock.phase = Phase::Combat; return;
        case Phase::Combat: state_.clock.phase = Phase::NonCombatMovement; return;
        case Phase::NonCombatMovement:
            state_.clock.phase = state_.isWorld() && world::repeatMovement(state_) ?
                Phase::CombatMovement : Phase::PlaceUnits;
            return;
        case Phase::PlaceUnits: break;
    }
    if (!state_.clock.incomeCollected) {
        const auto before = state_.clock;
        const bool terminal = state_.terminal;
        rules_->finishTurn(state_);
        checkHookClock(state_, before, terminal, true);
        require(state_.clock.incomeCollected, "Rules finishTurn did not complete income/accounting");
    }
    if (!workClear(state_)) return;
    increment(state_.completedTurns[state_.currentNation()], "Completed national turns");
    require(state_.clock.playerTurnSerial < std::numeric_limits<std::uint64_t>::max(), "Player turn serial overflow");
    ++state_.clock.playerTurnSerial;
    const auto& order = state_.definition->turnOrder;
    if (state_.clock.nationIndex + 1 == static_cast<int>(order.size())) {
        increment(state_.clock.completedRounds, "Completed calendar rounds");
        if (state_.clock.completedRounds == state_.definition->calendarRounds) {
            state_.terminal = true;
            return;
        }
        ++state_.clock.roundIndex;
        state_.clock.nationIndex = 0;
    } else ++state_.clock.nationIndex;
    state_.clock.phase = Phase::Production;
    state_.clock.incomeCollected = false;
    prepareTurnStart(state_);
    const auto before = state_.clock;
    const bool terminal = state_.terminal;
    rules_->beginTurn(state_);
    checkHookClock(state_, before, terminal);
}

Engine Engine::clone() const {
    requireIntact();
    Engine result = *this;
    result.disposable_ = false;
    return result;
}

Engine Engine::cloneForSearch(std::uint64_t seed) const {
    requireIntact();
    // A search copy leaves the game's past events behind but its last (EventLog::LeftBehind).
    Engine result = [this] {
        const EventLog::LeftBehind leave;
        return *this;
    }();
    result.disposable_ = true;
    result.random_.search = RandomStreams::seeded(seed).search;
    result.random_.active = "search";
    result.random_.testTape.clear();
    result.random_.tapePosition = 0;
    return result;
}

Engine Engine::cloneForSearchContinuing(const Engine& source) const {
    require(source.random_.active == "search" && source.random_.testTape.empty(),
            "Search dice continue only another search copy's stream");
    Engine result = cloneForSearch(0);
    result.random_.search = source.random_.search;
    return result;
}

Engine Engine::cloneForSearchFrom(std::uint64_t searchStream) const {
    Engine result = cloneForSearch(0);
    result.random_.search = searchStream;
    return result;
}

void Engine::setDiceTapeForTesting(std::vector<int> tape) {
    requireIntact();
    for (int face : tape) require(face > 0, "Invalid test dice tape face");
    random_.testTape = std::move(tape);
    random_.tapePosition = 0;
}

std::string Engine::serialize(bool includeHistory) const {
    requireIntact();
    return canonicalJson(V(O{{"schema_version", V(1.0)}, {"rules_id", V(rules_->id())},
                             {"state", state_.toJson(includeHistory)}, {"random", random_.toJson()}}));
}

Engine Engine::restore(std::shared_ptr<const Definition> definition, std::shared_ptr<const Rules> rules,
                       const std::string& serialized) {
    const auto value = json::parse(serialized);
    require(value.asObject().size() == 4 && value.require("schema_version").asNumber() == 1, "Invalid engine checkpoint schema");
    require(rules && value.require("rules_id").asString() == rules->id(), "Checkpoint rules module mismatch");
    Engine result(State::fromJson(std::move(definition), value.require("state")), std::move(rules));
    result.random_ = RandomStreams::fromJson(value.require("random"));
    return result;
}

Engine Engine::replay(std::shared_ptr<const Definition> definition, std::shared_ptr<const Rules> rules,
                      const std::string& checkpoint, const std::vector<Event>& events) {
    Engine result = restore(std::move(definition), std::move(rules), checkpoint);
    for (std::size_t first = 0; first < events.size();) {
        // Rules may emit deterministic audit effects before the input event
        // that caused them. Apply that input once, then verify its whole batch;
        // effects are evidence, never independent commands or policy choices.
        std::size_t input = first;
        while (input < events.size() && events[input].kind == "unit_destruction") ++input;
        require(input < events.size(), "Replay audit effects have no causing input event");
        const auto& event = events[input];
        const auto historyOffset = result.state_.history.size();
        if (event.kind == "action") result.step(actionFromJson(event.payload));
        else if (event.kind == "interrupt") result.interrupt(actionFromJson(event.payload));
        else if (event.kind == "chance") result.resolveChance();
        else throw std::runtime_error("Unknown replay event kind");
        const auto count = input - first + 1;
        require(result.state_.history.size() == historyOffset + count, "Campaign replay audit batch divergence");
        for (std::size_t offset = 0; offset < count; ++offset) {
            const auto& expected = events[first + offset];
            const auto& actual = result.state_.history[historyOffset + offset];
            require(actual.kind == expected.kind && canonicalJson(actual.payload) == canonicalJson(expected.payload)
                    && actual.afterStateKey == expected.afterStateKey, "Campaign replay divergence");
        }
        first = input + 1;
    }
    return result;
}

std::string Engine::exactReplayIdentity() const { return contentDigest(serialize()); }

std::string Engine::planningKey() const {
    requireIntact();
    std::lock_guard lock(decisionCache_->mutex);
    if(!decisionCache_->stateKey)decisionCache_->stateKey=state_.planningKey();
    return contentDigest(canonicalJson(V(O{{"rules_id", V(rules_->id())}, {"state_key", V(*decisionCache_->stateKey)}})));
}

std::string Engine::stateKey() const {
    requireIntact();
    std::lock_guard lock(decisionCache_->mutex);
    if(!decisionCache_->stateKey)decisionCache_->stateKey=state_.planningKey();
    return *decisionCache_->stateKey;
}

std::string Engine::canonicalKey() const {
    requireIntact();
    std::lock_guard lock(decisionCache_->mutex);
    if(!decisionCache_->canonicalKey)decisionCache_->canonicalKey=state_.canonicalKey();
    return contentDigest(canonicalJson(V(O{{"rules_id", V(rules_->id())}, {"state_key", V(*decisionCache_->canonicalKey)}})));
}

}  // namespace game::campaign
