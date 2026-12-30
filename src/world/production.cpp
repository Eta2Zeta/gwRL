#include "internal.hpp"

namespace game::campaign::world {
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

void afterEconomy(State& s,const Action& a) {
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
