#include "internal.hpp"
#include "game/air.hpp"
#include "game/campaign_audit.hpp"
#include "game/position_facts.hpp"

#include <numeric>

namespace game::campaign {
namespace world {
bool vacantTurn(const State& s) {
    const auto n=s.currentNation();
    if (!s.politics.surrendered.contains(n)) return false;
    for (const auto& [other,member]:s.nations)
        if (member.controllerNation==n && controlledBy(s,other,n)) return false;
    return true;
}

namespace {

// An additional treasury shares the same phase. Selecting a payer is local
// to the economic operation and cannot change the national calendar.
struct Account {
    State& state;
    Account(State& s,const Id& who):state(s) {
        if (!s.world.emplace("account",who).second) throw std::runtime_error("Nested national account");
    }
    ~Account() { state.world.erase("account"); }
};

bool additionalAccount(const State& s, const Id& who) {
    if (who==slot(s)) return false;
    const auto all=accounts(s);
    return std::find(all.begin(),all.end(),who)!=all.end();
}

std::vector<Action> accountMenu(const State& s,const Id& who) {
    State view=s.clone();
    Account as(view,who);
    const PositionScope scope(view);
    auto list=economyActions(view);
    auto leases=lendLeaseActions(view);
    list.insert(list.end(),leases.begin(),leases.end());
    for (auto& a:list) a.id="account:"+who+":"+a.id;
    return list;
}

void shareTechnology(State& s,NationId researcher) {
    if (!commonwealth(s,researcher)) return;
    for (auto id:{"great_britain","fec","anzac"}) {
        const auto n=nation(s,id);
        if (n==researcher) continue;
        s.nations.at(n).technologyStages=s.nations.at(researcher).technologyStages;
        for (auto& [key,u]:s.units) {
            if (u.owner!=n) continue;
            const auto& catalog=*s.definition->catalog;
            const auto ctx=catalogContext(s,n,u.zone);
            auto upgrades=catalog.automaticConversions(u.type,ctx);
            if (!upgrades.empty()) u.type=upgrades.front().to.unit();
            const int used=u.movementAllowance.value_or(0)-u.movementRemaining.value_or(0);
            u.movementAllowance=catalog.stats(u.type,u.damage,ctx).movement;
            u.movementRemaining=std::max(0,u.movementAllowance.value_or(0)-used);
        }
    }
}

void returnUndeliveredAid(State& s) {
    if (option(s,"returned_aid").asString()=="wait") return;
    const auto senders=accounts(s);
    for (auto it=s.construction.begin();it!=s.construction.end();) {
        auto& p=it->second;
        auto to=p.flags.argumentAfter(mark::lend_to,"");
        if (!to || active(s,*to) || std::find(senders.begin(),senders.end(),nationName(s,p.owner))==senders.end()) {
            ++it;
            continue;
        }
        if (p.flags.value(mark::lease_militia_upgrade) || p.flags.value(mark::lease_repair) ||
            p.flags.argumentAfter(mark::target)) {
            auto& cash=s.nations.at(p.owner).treasury;
            if (cash) *cash+=p.paidIpp;
            it=s.construction.erase(it);
        } else {
            p.flags.erase(MarkKey(mark::lend_to,*to));
            ++it;
        }
    }
}

class WorldRules final:public Rules {
    std::shared_ptr<const Rules> base=campaignRules();
public:
    Id id() const override { return "gw36_world_v43+"+base->id(); }

    void beginTurn(State& s) const override {
        base->beginTurn(s);
        updateRaiders(s);
        resetSupply(s);
        returnUndeliveredAid(s);
        operationsBegin(s);
        for (const auto& who:accounts(s)) if (who!=slot(s)) {
            Account as(s,who);
            beginEconomyTurn(s);
        }
        s.world.erase("diplomacy_rolls:"+slot(s));
        scoreAtTurnStart(s);
        rearm(s);
        mobilize(s);
    }

    std::vector<Action> actions(const State& s) const override {
        if (s.clock.incomeCollected || vacantTurn(s)) return {};
        auto out=base->actions(s);
        const bool economic=s.clock.phase==Phase::Production || s.clock.phase==Phase::PlaceUnits;
        if (economic) {
            for (const auto& who:accounts(s)) if (who!=slot(s)) {
                auto extra=accountMenu(s,who);
                for (auto& a:extra) {
                    if (a.kind=="economy_lease_place") continue; // controller already offers these
                    out.push_back(std::move(a));
                }
            }
        }
        commerceActions(s,out);
        passageActions(s,out,false);
        if (s.battles.empty()) {
            relationActions(s,out,false);
            awardActions(s,out);
            expeditionActions(s,out);
        }
        japaneseActions(s,out);
        operationMenu(s,out);
        alliedActions(s,out);
        return out;
    }

    std::vector<Action> interrupts(const State& s) const override {
        if (s.clock.incomeCollected || !s.decisions.empty() ||
            s.flags.value(mark::strategic_naval_movement_in_progress)) return {};
        auto out=base->interrupts(s);
        relationActions(s,out,true);
        passageActions(s,out,true);
        return out;
    }

    bool phaseComplete(const State& s) const override {
        if (s.clock.incomeCollected || vacantTurn(s)) return true;
        if (s.clock.phase==Phase::Combat && rangingRaids(s)) return false;
        if (s.clock.phase==Phase::PlaceUnits && mandatoryExpedition(s)) return false;
        if (s.clock.phase==Phase::NonCombatMovement) {
            for (const auto& [key,name]:s.world) if (key.starts_with("liberation:") && s.units.contains(key.substr(11))) {
                const auto& u=s.units.at(key.substr(11));
                if (!u.carriedBy && name.asString()==zoneName(s,u.zone) && !friendlyLand(s,u.owner,u.zone)) return false;
            }
        }
        if ((s.clock.phase!=Phase::Production || active(s,s.currentNation())) && !base->phaseComplete(s)) return false;
        const auto phase=s.clock.phase;
        if (phase==Phase::Production || phase==Phase::PlaceUnits) {
            for (const auto& who:accounts(s)) if (who!=slot(s)) {
                const auto& n=s.nations.at(nation(s,who));
                if (phase==Phase::Production && !n.turnFlags.value(mark::economy_research_finished)) return false;
                if (phase==Phase::PlaceUnits && !accountMenu(s,who).empty()) return false;
            }
        }
        return true;
    }

    void apply(State& s,const Action& a) const override {
        if (s.clock.phase==Phase::Production && (a.kind.starts_with("economy_") || a.kind=="world_diplomacy" ||
            a.kind=="world_anti_diplomacy" || a.kind=="world_research")) used(s,"production_started:"+slot(s));
        if (!s.world.erase("release_shipment") && beforeShipment(s,a)) return;
        if (a.kind.starts_with("world_")) {
            if (!victoryAction(s,a) && !awardChoice(s,a) && !relationAction(s,a) &&
                !commerceAction(s,a) && !passageAction(s,a) &&
                !shipmentAction(s,a) && !airAidAction(s,a) && !operationAction(s,a) &&
                !expeditionAction(s,a) && !japaneseAction(s,a) && !alliedAction(s,a))
                throw std::runtime_error("Unknown world action: "+a.kind);
            operationPlayed(s,a);
            return;
        }
        if (a.kind.starts_with("economy_")) {
            bool start=false,finish=false;
            if (a.kind=="economy_purchase") {
                const auto& r=s.definition->catalog->row(field(a,"row"));
                start=r.type.isUnit() && s.definition->catalog->unit(r.type.unit()).classes.contains(knownUnitClasses(s).capital_ship);
            } else if (a.kind=="economy_place") {
                auto t=s.construction.at(field(a,"project")).type;
                finish=t.isUnit() && s.definition->catalog->unit(t.unit()).classes.contains(knownUnitClasses(s).capital_ship);
            }
            const Id debtor=(a.kind=="economy_approve_rail" || a.kind=="economy_decline_rail") ?
                pendingPolitical(s,s.decisions.back().continuation).require("sender").asString() : a.nation;
            if (additionalAccount(s,debtor) && a.kind!="economy_lease_place") {
                Account as(s,debtor);
                auto original=a;
                const auto prefix="account:"+debtor+":";
                if (a.id.starts_with(prefix)) original.id=a.id.substr(prefix.size());
                base->apply(s,original);
            } else base->apply(s,a);
            economicEvent(s,a,start,finish);
            afterEconomy(s,a);
        } else base->apply(s,a);
        operationPlayed(s,a);
        finishAlliedOrder(s,a);
    }

    void applyChance(State& s,const ChanceRequest& req,const ChanceOutcome& outcome) const override {
        if (req.purpose.starts_with("world_")) {
            const auto data=pendingPolitical(s,req.continuation);
            erasePoliticalContinuation(s,req.continuation);
            const auto faces=effectiveResults(req,outcome);
            if (req.purpose=="world_income") {
                raise(s,req.nation,std::accumulate(faces.begin(),faces.end(),0));
                return;
            }
            const Id name=req.purpose.substr(6);
            if (!victoryRoll(s,name,faces.front()) &&
                !relationRoll(s,name,data,faces) && !commerceRoll(s,name,data,faces) &&
                !passageRoll(s,name,data,faces) && !shipmentRoll(s,name,data,faces))
                throw std::runtime_error("Unknown world roll: "+req.purpose);
            return;
        }
        base->applyChance(s,req,outcome);
        if (req.purpose.starts_with("economy_research:")) shareTechnology(s,nation(s,req.nation));
    }

    void finishPhase(State& s) const override {
        if (s.clock.incomeCollected) return;
        if (s.clock.phase==Phase::PlaceUnits && supplyIncome(s)) return;
        base->finishPhase(s);
        if (s.clock.phase==Phase::CombatMovement || s.clock.phase==Phase::NonCombatMovement)
            monroeEnd(s);
        if (s.clock.phase==Phase::NonCombatMovement) reviewWall(s);
        if (s.clock.phase==Phase::Combat && s.battles.empty() && !s.chance && s.decisions.empty()) {
            afterSequence(s);
            afterCombat(s);
        }
    }

    void finishTurn(State& s) const override {
        base->finishTurn(s);
        clearRaids(s);
        operationsEnd(s);
        closeAlliedTurn(s);
        collect(s);
        if (slot(s)=="usa") endCalendar(s);
        endEvents(s);
        checkVictory(s);
    }

    void settle(State& s) const override {
        if (income(s,"usa")>=63) s.world["kamikaze_active"]=num(1);
        if (s.clock.phase==Phase::Production && slot(s)=="ussr" && atWar(s,"ussr") && !get(s,"motherland"))
            s.world["motherland"]=num(round(s));
        if (!s.chance) nextIncrease(s);
        if (!s.chance && s.decisions.empty()) settleEvents(s);
        base->settle(s);
        if (s.clock.phase==Phase::Combat && option(s,"scramble_return").asString()=="battle")
            returnScrambledAircraft(s,true);
        if (!s.chance && s.decisions.empty() && s.battles.empty()) {
            if (recallExcessDiplomats(s)) return;
            reviewExpeditions(s);
            updateGoals(s);
            refreshPayments(s);
            grantAwards(s);
            checkVictory(s);
        }
    }
};
}
} // namespace world

std::shared_ptr<const Rules> worldRules() { return std::make_shared<world::WorldRules>(); }
} // namespace game::campaign
