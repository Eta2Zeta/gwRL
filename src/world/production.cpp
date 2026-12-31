#include "internal.hpp"

namespace game::campaign::world {
namespace {
// The Commonwealth shares both the technologies and the limit on attempts.
// Opening capacities live with the individual economies, including in saves
// made before research was pooled. A bonus die never occupies a factory.
std::vector<NationId> researchAccounts(const State& s, NationId n) {
    if (!commonwealth(s,n)) return {n};
    std::vector<NationId> members;
    for (auto id:{"great_britain","fec","anzac"})
        if (active(s,id)) members.push_back(nation(s,id));
    return members;
}

int unspent(const State& s,NationId n) {
    const auto& flags=s.nations.at(n).turnFlags;
    if (flags.value(mark::economy_research_finished)) return 0;
    if ((isNation(s,n,"usa") && income(s,"usa")<10) ||
        (isNation(s,n,"ussr") && income(s,"ussr")<15)) return 0;
    return std::max(0,flags.value(mark::economy_research_capacity)-flags.value(mark::economy_research_used));
}
}

int researchRolls(const State& s,NationId n) {
    if (s.clock.phase!=Phase::Production || !active(s,n) || !major(s,n) || !controlsEconomy(s,n)) return 0;
    const auto members=researchAccounts(s,n);
    if (members.front()!=n) return 0;
    int rolls=isNation(s,n,"ussr")?get(s,"extra_research"):0;
    for (auto member:members) rolls+=unspent(s,member);
    // Avoid requiring a player to forfeit rolls that cannot be spent,
    // e.g. when all remaining technologies are waiting for July 1939.
    if (!rolls) return 0;
    int available=0;
    for (auto tech:s.definition->catalog->technologies().numbers())
        if (canResearchTechnology(s,s.nations.at(n),tech) && ++available==rolls) break;
    return available;
}

void spendResearchRoll(State& s,NationId n) {
    if (isNation(s,n,"ussr") && get(s,"extra_research")>0) {
        increment(s,"extra_research",-1);
        return;
    }
    for (auto member:researchAccounts(s,n)) if (unspent(s,member)>0) {
        ++s.nations.at(member).turnFlags[mark::economy_research_used];
        return;
    }
    throw std::runtime_error("No research rolls left");
}

bool neededForResearch(const State& s,NationId n,const FacilityState& factory) {
    if (factory.type!=knownFacilityTypes(s).major_factory || factory.damage) return false;
    // Assign the rolls only when a factory actually moves. Count the
    // unused opening capacity even after the player has finished research.
    // A factory destroyed after Production could still have supplied a die.
    int used=0,capacity=0;
    const auto members=researchAccounts(s,n);
    for (auto member:members) {
        const auto& flags=s.nations.at(member).turnFlags;
        used+=flags.value(mark::economy_research_used);
        capacity+=flags.value(mark::economy_research_capacity);
    }
    if (!used) return false;
    const auto contributed=[&](const FacilityState& f) {
        if (f.type!=knownFacilityTypes(s).major_factory || f.damage || f.flags.value(mark::placed_this_turn)) return false;
        const auto owner=s.territories.at(f.zone).possessor;
        if (!owner || std::find(members.begin(),members.end(),*owner)==members.end()) return false;
        const auto& flags=s.nations.at(*owner).turnFlags;
        const Id original=f.id+":major_factory";
        return flags.value(MarkKey(mark::economy_start_type,original)) &&
               !flags.value(MarkKey(mark::economy_start_damage,f.id));
    };
    if (!contributed(factory)) return false;
    for (const auto& [id,f]:s.facilities)
        if (f.flags.value(mark::moved_this_turn) && contributed(f)) --capacity;
    return capacity<=used;
}

bool localPlacement(const State& s, BuildType type) {
    if (!type.isUnit()) return false;
    const auto& t=knownUnitTypes(s);
    return type==t.foreign_legion || type==t.gurkha || type==unitTypeNumber(s,"colonial_infantry") ||
           (decentralizedProduction(s,s.currentNation()) &&
            (type==t.artillery || type==t.anti_aircraft_artillery));
}

bool canPlaceLocal(const State& s,NationId n,UnitTypeId type,ZoneId z) {
    if (!heldSinceTurnStart(s,n,z,false)) return false;
    const auto& id=zoneName(s,z);
    const auto& t=knownUnitTypes(s);
    if (type==t.foreign_legion) return effectiveTerritorialIpp(s,z)>0;
    if (type==t.gurkha) {
        const auto& list=s.definition->rules.require("charts").require("himalayan_border").asArray();
        return std::any_of(list.begin(),list.end(),[&](const V& item){return id==item.asString();});
    }
    if (type==unitTypeNumber(s,"colonial_infantry")) {
        return originalNation(s,z)==n && !home(s,n,z) &&
             get(s,"colonial:"+id+":"+nationName(s,n)+":"+std::to_string(round(s)))<effectiveTerritorialIpp(s,z);
    }
    if (n==knownNations(s).ccp) return ccpSovietRailConnected(s,z);
    return id=="land_china_yunnan" && burmaRoadOpen(s);
}

bool authorizedPurchase(const State& s,const BuildChartRow& r) {
    if (r.kind=="upgrade" && !in(r.nation,{"free_france","vichy"})) return true;
    const auto n=s.currentNation();
    const auto& t=knownUnitTypes(s);
    if (r.type==t.gurkha) {
        const auto nepal=owner(s,"land_nepal");
        if (!nepal || (!commonwealth(s,*nepal) && !isNeutral(s,*nepal))) return false;
    }
    if (localPlacement(s,r.type)) {
        int remaining=0;
        for (const auto& [z,territory]:s.territories)
            if (territory.possessor==n && canPlaceLocal(s,n,r.type.unit(),z)) {
                if (r.type!=unitTypeNumber(s,"colonial_infantry")) return true;
                remaining+=effectiveTerritorialIpp(s,z)-get(s,"colonial:"+zoneName(s,z)+":"+r.nation+":"+std::to_string(round(s)));
            }
        for (const auto& [id,p]:s.construction)
            if (p.owner==n && p.type==r.type && p.remainingPayments.empty()) --remaining;
        return remaining>0;
    }
    if (in(r.nation,{"vichy","free_france"}) && r.type.isUnit() && r.type!=t.militia) {
        for (const auto& [id,f]:s.facilities)
            if (knownFacilityTypes(s).factory(f.type) && s.territories.at(f.zone).possessor==n) return true;
        return false;
    }
    return true;
}

// Printed national exceptions, RB §§8.7 and 14.1.
bool lendLease(const State& s,NationId sender,NationId recipient) {
    const auto& a=nationName(s,sender);
    const auto& b=nationName(s,recipient);
    if (!active(s,recipient) || !s.nations.at(recipient).player || get(s,"interdict:"+b+":"+a)) return false;
    if (a=="free_france" || a=="vichy") return false;
    const auto& source=s.nations.at(sender);
    const auto& target=s.nations.at(recipient);
    if (source.alliance && target.alliance && source.alliance!=target.alliance) {
        for (const auto& [other,power]:s.nations) {
            if (!active(s,other) || !major(s,other) || power.alliance!=source.alliance) continue;
            for (auto enemy:power.atWarWith)
                if (major(s,enemy) && active(s,enemy) && s.nations.at(enemy).alliance==target.alliance) return false;
        }
    }
    if (option(s,"interdiction").asString()=="alliance" && s.nations.at(sender).alliance &&
        get(s,"interdict_alliance:"+b+":"+*s.nations.at(sender).alliance)) return false;
    if (b=="vichy") return a=="germany";
    if (a=="usa" && b=="kmt" && done(s,"contain_communism")) return true;
    if (a=="usa" && income(s,a)<15) return false;
    if (treaty(s,"nonaggression") &&
        ((a=="ussr" && war(s,b,"japan")) || (a=="japan" && war(s,b,"ussr")))) return false;
    if (commonwealth(a) && (commonwealth(b)||b=="abyssinia")) return false;
    if (spanish(b)) {
        if (spanishWar(s)) {
            if (in(a,{"germany","italy"})) return b=="spanish_nationalists";
            if (a=="ussr") return b=="spanish_republicans";
            if (!in(a,{"france","great_britain","usa"})) return false;
            const auto other=text(s,"spain_sender:"+std::to_string(round(s)));
            return other.empty() || other==a;
        }
        if (text(s,"spain")!=b) return false;
    }
    if (b=="finland" && treaty(s,"molotov") && war(s,"finland","ussr"))
        return !side(s,sender,"comintern");
    if (a=="japan" && b=="dadao") return controlledBy(s,recipient,sender);
    if (a=="ussr") {
        if (b=="ccp") return true;
        if (side(s,recipient,"allies")||side(s,recipient,"axis")) return false;
    }
    if (commonwealth(a) && s.clock.phase==Phase::Production) {
        for (auto other:{"great_britain","anzac","fec"})
            if (other!=a && s.nations.at(nation(s,other)).turnFlags.value(MarkKey(mark::lease_declared,b))) return false;
    }
    return atWarWithMajor(s,recipient);
}

// A construction bill can change between turns. Paid stages never change.
// Keep the current quote on the same project used for affordability, payment,
// lend-lease and the player's construction list (RB §§3.3, 8.2, 8.3).
void refreshPayments(State& s) {
    const bool current=option(s,"stage_discounts").asString()=="current";
    const bool phase=option(s,"soviet_war_price").asString()=="phase";
    const auto& cat=*s.definition->catalog;
    for (auto& [id,p]:s.construction) {
        const auto left=p.remainingPayments.size();
        if (!left) continue;
        const Id who=nationName(s,p.owner);
        const bool ship=p.type.isUnit() && cat.unit(p.type.unit()).classes.contains(knownUnitClasses(s).naval);
        if (!ship && !p.type.isFacility()) continue;
        const bool capital=ship && cat.unit(p.type.unit()).classes.contains(knownUnitClasses(s).capital_ship);
        const auto row=p.flags.argumentAfter(mark::row);
        if (!row && (!ship || !p.flags.value(mark::stages_total))) continue;
        const auto& printed=row?cat.row(*row).purchaseCosts:
            ship?cat.unit(p.type.unit()).purchaseCosts:cat.facility(p.type.facility()).purchaseCosts;
        if (left>printed.size()) continue;
        const bool combined=p.flags.value(MarkKey(mark::price,"improved_construction_combine"));
        const bool construction=current && !combined && hasTechnology(s,p.owner,knownTechnologies(s).improved_construction);
        const bool fleet=current && capital && get(s,"discount:"+who);
        const bool soviet=ship && who=="ussr";
        const bool thisPhase=soviet && phase && get(s,"motherland")==round(s) &&
            slot(s)==who && s.clock.phase==Phase::Production &&
            p.flags.value(mark::economy_last_paid_turn)!=int(s.clock.playerTurnSerial+1);
        for (size_t i=0;i<left;++i) {
            int due=printed[printed.size()-left+i];
            if (!current) {
                // The stored schedule already includes discounts locked at purchase.
                const auto index=std::to_string(p.flags.value(mark::stages_total)-int(left-i));
                if (row && p.flags.contains(MarkKey(mark::payment,index)))
                    due=p.flags.value(MarkKey(mark::payment,index));
            } else {
                due-=int(fleet)+int(construction);
                if (soviet && !phase && get(s,"motherland_order:"+id)) --due;
            }
            if (!i && thisPhase) --due;
            p.remainingPayments[i]=std::max(0,due);
        }
    }
}

void afterEconomy(State& s,const Action& a) {
    if (a.kind=="economy_finish_research") {
        for (auto member:researchAccounts(s,nation(s,a.nation))) {
            s.nations.at(member).turnFlags[mark::economy_research_finished]=1;
            used(s,"finished_research:"+nationName(s,member));
        }
        if (a.nation=="ussr") s.world.erase("extra_research");
    }
    if (a.kind=="economy_lease_upgrade" && side(s,nation(s,a.nation),"allies") &&
        spanish(field(a,"recipient")))
        s.world["spain_sender:"+std::to_string(round(s))]=a.nation;
    if (a.kind=="economy_lease_deliver" && a.parameters.find("recipient")) {
        if (a.nation=="ussr" && field(a,"recipient")=="ccp") used(s,"contain_communism");
        auto recipient=nation(s,field(a,"recipient"));
        for (const auto enemy:s.nations.at(recipient).atWarWith)
            if (major(s,enemy) && side(s,enemy,"allies")) s.world["aggression:"+a.nation]=num(1);
    }
    if (a.kind=="economy_research" && commonwealth(a.nation))
        for (auto other:{"great_britain","fec","anzac"})
            s.nations.at(nation(s,other)).gameFlags[MarkKey(mark::economy_researched_round,field(a,"technology"))]=round(s);
}
} // namespace game::campaign::world
