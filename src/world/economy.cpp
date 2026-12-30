#include "internal.hpp"

#include <deque>
#include <numeric>

namespace game::campaign::world {
namespace {

bool noRaider(const State& s,const Id& who) {
    const auto n=nation(s,who);
    for (const auto& line : s.definition->geography.require("convoy_lines").asArray()) {
        const auto& beneficiary=line.require("beneficiary_nation_id").asString();
        if (!in(beneficiary,{"britain","fec","anzac"})) continue;
        for (const auto& sea : line.require("sea_zone_ids").asArray()) {
            const auto z=zone(s,sea.asString());
            for (const auto& [id,u] : s.units)
                if (u.zone==z && s.nations.at(n).atWarWith.contains(u.owner) &&
                    (u.gameFlags.value(mark::raider) || u.commitments.contains(mark::raider) ||
                     text(s,"raid:"+id)==zoneName(s,z))) return false;
        }
    }
    return true;
}

bool clearWaters(const State& s, const Id& who) {
    const auto n=nation(s,who);
    NumberSet<ZoneId> seas;
    if (who=="italy") {
        for (int i=1;i<=9;++i) seas.insert(zone(s,"sea_m"+std::to_string(i)));
    } else if (who=="ussr") {
        for (const auto& line : s.definition->geography.require("convoy_lines").asArray())
            if (line.require("id").asString()=="convoy_soviet_arctic_line")
                for (const auto& z : line.require("sea_zone_ids").asArray()) seas.insert(zone(s,z.asString()));
    } else {
        for (const auto z : nationFaction(s,n).homeZones) {
            if (!zoneName(s,z).starts_with("land_aus_")) continue;
            for (const auto next : mapNeighbors(s,z)) {
                if (s.territories.contains(next)) continue;
                seas.insert(next);
                for (const auto second : mapNeighbors(s,next))
                    if (!s.territories.contains(second)) seas.insert(second);
            }
        }
    }
    for (const auto& [id,u] : s.units) {
        if (!seas.contains(u.zone) || u.carriedBy) continue;
        const auto& c=knownUnitClasses(s);
        if (who=="italy" ? !side(s,u.owner,"allies") : !s.nations.at(n).atWarWith.contains(u.owner)) continue;
        if (unitClass(s,u,c.submarine) || (who!="ussr" && unitClass(s,u,c.surface_warship))) return false;
    }
    return true;
}

// A CCP purchase can reach any Soviet possession. The income bonus needs a
// path to Soviet Home Country held since turn start (CCP pp2–3, RCL-004).
bool ccpBonus(const State& s) {
    const auto ccp=nation(s,"ccp"), ussr=nation(s,"ussr");
    NumberSet<ZoneId> seen;
    std::deque<ZoneId> todo;
    for (const auto& [z,t] : s.territories)
        if (t.possessor==ccp && heldSinceTurnStart(s,ccp,z,false)) {
            seen.insert(z);
            todo.push_back(z);
        }
    while (!todo.empty()) {
        const auto from=todo.front(); todo.pop_front();
        for (const auto next:mapNeighbors(s,from)) {
            if (seen.contains(next) || !s.territories.contains(next) ||
                !heldSinceTurnStart(s,ussr,next,false) || !railUndamaged(s,from,next,true)) continue;
            if (home(s,ussr,next)) return true;
            seen.insert(next);
            todo.push_back(next);
        }
    }
    return false;
}

int held(const State& s,const Id& who,std::initializer_list<Id> list) {
    return int(std::count_if(list.begin(),list.end(),[&](const Id& z){return owns(s,who,z);}));
}

bool holdsOriginal(const State& s,const Id& who,const Id& original) {
    const auto n=nation(s,original);
    for (const auto& [z,t]:s.territories)
        if (originalNation(s,z)==n && t.possessor!=nation(s,who)) return false;
    return true;
}

bool molotovTrade(const State& s) {
    if (!treaty(s,"molotov")) return false;
    for (const auto& [z,t]:s.territories)
        if (originalNation(s,z)==nation(s,"poland") && t.possessor!=nation(s,"germany") &&
            t.possessor!=nation(s,"ussr")) return false;
    return true;
}

void bonuses(const State& s,NationId n, IncomeBreakdown& out) {
    const auto& id=nationName(s,n);
    const bool wartime=atWarWithMajor(s,n);
    auto add=[&](const Id& reason,int value){if(value)out.components[reason]+=value;};
    if (id=="japan") {
        add("china_control_bonus",held(s,id,{"land_china_beiping","land_china_hopeh","land_china_shantung",
            "land_china_nanking","land_china_hunan","land_kwangtung"}));
        if (!wartime) add("oil_trade",std::max(0,3-get(s,"oil_lost")));
        else {
            add("pacific",2*held(s,id,{"land_borneo","land_java","land_british_malaya","land_usa_hawaii",
                    "land_luzon_and_the_visayas"}) +
                held(s,id,{"land_usa_midway","land_usa_wake_island","land_solomon_islands"}));
        }
    }
    if (id=="ccp" && (wartime || !s.nations.at(nation(s,"kmt")).gameFlags.value(mark::civil_war_eliminated)) &&
        ccpBonus(s)) add("soviet_rail",2);
    if (!wartime) return;
    if (id=="kmt" && burmaRoadOpen(s)) add("burma_road",2);
    if (id=="usa") {
        bool safe=true;
        for (const auto z:nationFaction(s,n).homeZones)
            if (mapNode(s,z).require("is_city").asBool() && s.territories.at(z).possessor!=n) safe=false;
        if (safe) add("home_cities",12);
    }
    if (id=="germany") {
        if (isNeutral(s,nation(s,"sweden")) || holdsOriginal(s,id,"sweden")) add("sweden",3);
        if (holdsOriginal(s,id,"romania")) add("romania",3);
        if (owns(s,id,"land_nor_northern_norway")) add("norway",2);
        add("oil",2*held(s,id,{"land_northern_iraq","land_usr_transcaucasia","land_iran_southern_iran"}));
    }
    if (id=="ussr") {
        add("propaganda",held(s,id,{"land_usr_moscow","land_usr_leningrad","land_usr_stalingrad"}));
        bool enemy=false;
        for (const auto other:s.nations.at(n).atWarWith)
            if (major(s,other) && side(s,other,"allies")) enemy=true;
        if (!enemy && owns(s,id,"land_usr_kola") && clearWaters(s,id)) add("arctic",2);
    }
    if (id=="italy") {
        add("mediterranean",2*held(s,id,{"land_gibraltar","land_lower_egypt"}));
        if (clearWaters(s,id)) add("clear_seas",2);
    }
    if (id=="great_britain") {
        if (owns(s,id,"land_lower_egypt")) add("suez",3);
        bool iran=true;
        for (auto z:{"land_azerbaijan","land_iran_northern_iran","land_iran_southern_iran"})
            if (!sideHolds(s,"allies",z) && !owns(s,"iran",z)) iran=false;
        if (iran) add("iran",2);
        if (noRaider(s,id)) add("convoys",2);
    }
    if (id=="fec" && sideHolds(s,"allies","land_aden") && sideHolds(s,"allies","land_lower_egypt")) add("suez",2);
    if (id=="anzac" && clearWaters(s,id)) add("clear_seas",2);
    if (id=="france") {
        if (sideHolds(s,"allies","land_lower_egypt")) add("suez",1);
        if (held(s,id,{"land_annam_tonkin","land_cochinchina"})==2) add("indochina",2);
    }
}
} // namespace

int ceiling(const State& s,const Id& id) {
    const auto& spec=setup(s).require("participants").require(id);
    if (id!="ussr") return spec.find("full_production") ? spec.require("full_production").asInt() : 0;
    int amount=0;
    const auto n=nation(s,id);
    for (const auto z:nationFaction(s,n).homeZones)
        if (s.territories.at(z).possessor==n) amount+=mapNode(s,z).require("ipp_value").asInt();
    return amount;
}

int income(const State& s,const Id& who) {
    return std::min(get(s,"income:"+who),ceiling(s,who));
}
namespace {
void setIncome(State& s,const Id& who,int amount) {
    const auto old=income(s,who);
    const int threshold=who=="usa"?10:who=="ussr"?15:0;
    const auto rate=std::clamp(amount,0,ceiling(s,who));
    s.world["income:"+who]=num(rate);
    if (threshold && slot(s)==who && s.clock.phase==Phase::Production && old<threshold && rate>=threshold) {
        // Opening income rolls precede research (RB §§8.1–8.2). Give access
        // now, without resetting any existing repair or purchase limits.
        auto& flags=s.nations.at(nation(s,who)).turnFlags;
        int capacity=0;
        for (const auto& [id,f]:s.facilities)
            if (f.type==knownFacilityTypes(s).major_factory && !f.damage &&
                s.territories.at(f.zone).possessor==nation(s,who) && !f.flags.value(mark::placed_this_turn) &&
                !f.flags.value(mark::moved_this_turn)) ++capacity;
        flags[mark::economy_research_capacity]=capacity;
        if (capacity>flags.value(mark::economy_research_used) && !done(s,"finished_research:"+who))
            flags[mark::economy_research_finished]=0;
    }
}
}
void raise(State& s,const Id& who,int change) {
    setIncome(s,who,income(s,who)+change);
    if (who=="usa" && income(s,who)>=63) s.world["kamikaze_active"]=num(1);
}
void raiseFull(State& s,const Id& who) {
    setIncome(s,who,ceiling(s,who));
    if (who=="usa") s.world["kamikaze_active"]=num(1);
    if (commonwealth(who))
        for(auto id:{"great_britain","fec","anzac"}) s.world[Id("income:")+id]=num(ceiling(s,id));
}

IncomeBreakdown incomeRate(const State& s,NationId n) {
    IncomeBreakdown out;
    const auto& country=s.nations.at(n);
    if (!active(s,n) || !country.treasury) return out;
    const auto& id=nationName(s,n);
    const auto capital=s.politics.capitals.find(n);
    out.collectable=!major(s,n) || id=="fec" || id=="anzac" ||
        (capital!=s.politics.capitals.end() && (s.territories.at(capital->second).possessor==n ||
         (id=="great_britain" && side(s,s.territories.at(capital->second).possessor,"allies"))));
    int total=0;
    const int full=ceiling(s,id), current=income(s,id);
    for (const auto& [z,t]:s.territories) {
        if (t.possessor!=n) continue;
        if (id=="ussr" && current<full && originalNation(s,z)!=n && !get(s,"annexed:"+zoneName(s,z))) continue;
        total+=effectiveTerritorialIpp(s,z);
    }
    out.components["territorial"]=total;
    if (full>current) out.components["mobilization"]=current-full;
    if (get(s,"diplomacy_income:"+id)) out.components["diplomacy"]=get(s,"diplomacy_income:"+id);
    bonuses(s,n,out);
    for (const auto& [k,v] : out.components) out.total+=v;
    out.total=out.collectable?std::max(0,out.total):0;
    return out;
}

void schedule(State& s,const Id& who,int count,int sides) {
    if (!active(s,who)||income(s,who)>=ceiling(s,who)) return;
    A pending;
    if (s.world.contains("increases")) pending=s.world.at("increases").asArray();
    pending.emplace_back(O{{"nation",who},{"dice",num(count)},{"sides",num(sides)}});
    s.world["increases"]=std::move(pending);
}
bool nextIncrease(State& s) {
    if (s.chance || !s.world.contains("increases")) return false;
    auto pending=s.world.at("increases").asArray();
    while (!pending.empty()) {
        auto item=pending.front(); pending.erase(pending.begin());
        const auto& who=item.require("nation").asString();
        if (income(s,who)>=ceiling(s,who)) continue;
        s.world["increases"]=std::move(pending);
        roll(s,who,"income",item.require("dice").asInt(),item.require("sides").asInt());
        return true;
    }
    s.world.erase("increases");
    return false;
}
void rearm(State& s) {
    const auto id=slot(s);
    const int now=date(s);
    if (id=="ussr" && in(std::to_string(now),{"193701","193801","193901"})) schedule(s,id,1,6);
    if (now>=193907 && in(id,{"ussr","usa","france","great_britain"})) schedule(s,id,1);
}

void japaneseChinaBonus(State& s) {
    if (once(s,"japan_china_war")) raise(s,"usa",5);
}
void japaneseOriginalAttack(State& s,NationId original,bool direct) {
    if (!naturalMinor(s,original)) return;
    const auto key="japan_neutral:"+nationName(s,original);
    const bool repeat=option(s,"neutral_income").asString()=="turn";
    if (repeat ? done(s,key) : get(s,key)!=0) return;
    if (repeat) used(s,key); else s.world[key]=num(1);
    for (const Id country:{"great_britain","fec","anzac"}) raise(s,country,2);
    // A separate declaration against an aligned territory's holder also counts for France.
    if (!direct && active(s,"france")) raise(s,"france",1);
    schedule(s,"usa",2);
}

void declarationBonuses(State& s,const Id& a,const Id& b) {
    const bool uk=commonwealth(b), french=b=="france";
    const bool china=b=="kmt" || b=="ccp" || isWarlord(b);
    const auto recipient=nation(s,b);
    const bool neutral=naturalMinor(s,recipient) || (spanish(b) && !spanishWar(s));
    if (major(s,nation(s,a)) && major(s,nation(s,b))) raiseFull(s,b);
    if (a=="great_britain" && major(s,nation(s,b))) raiseFull(s,a);
    if (in(a,{"germany","italy"})) {
        if (uk || french) {
            raiseFull(s,"great_britain"); raiseFull(s,"france");
            if (a=="germany" || once(s,"italy_western_war")) raise(s,"usa",5);
        } else if (b=="ussr") {
            if (a=="germany") { raise(s,"france",5); raise(s,"usa",5); }
            if (once(s,"axis_soviet_war")) schedule(s,"great_britain",1);
        } else {
            int dice=(a=="germany" && b=="poland" && treaty(s,"molotov")) ? 1:2;
            for (auto id:{"great_britain","france"}) schedule(s,id,dice);
        }
    }
    if (a=="japan") {
        if (french) raiseFull(s,"great_britain");
        raise(s,"france",1);
        if (b=="ussr") raise(s,"usa",5);
        if (b=="free_france" && once(s,"japan_free_france")) schedule(s,"usa",2);
        if ((uk||french) && !get(s,"allied_war_on_japan") && once(s,"japan_western_war"))
            schedule(s,"usa",5);
        if (neutral) japaneseOriginalAttack(s,recipient,true);
        if (china) {
            for (auto id:{"great_britain","fec","anzac"}) raise(s,id,2);
            japaneseChinaBonus(s);
        }
    }
    if (a=="ussr" && side(s,nation(s,b),"allies")) {
        if (income(s,"ussr")<ceiling(s,"ussr")) raise(s,"ussr",-10);
        if ((uk || french) && once(s,"ussr_western_war")) raise(s,"usa",5);
        if (french) raiseFull(s,"great_britain");
    }
    if (side(s,nation(s,a),"allies") && major(s,nation(s,a)) && b=="japan")
        s.world["allied_war_on_japan"]=num(1);
    if (neutral && in(a,{"great_britain","france","free_france","usa"})) {
        auto& cash=s.nations.at(nation(s,a)).treasury;
        if (cash) *cash=std::max(0,*cash-10);
        if (!atWar(s,"usa")) raise(s,"usa",-10);
    }
    if (((a=="japan" && b=="usa") || (b=="japan" && a=="usa")) && once(s,"japan_war_carriers")) {
        const auto& queue=setup(s).require("reinforcements").require("war_with_usa").require("japan");
        for (const auto& [stage,types] : queue.asObject())
            for(const auto& [kind,count]:types.asObject())
                for(int i=0;i<count.asInt();++i) queueShip(s,"japan",kind,stage.back()-'0',stage+"_"+std::to_string(i));
    }
}

void economicEvent(State& s,const Action& a,bool start,bool finish) {
    if (start && a.nation=="japan") raise(s,"usa",1);
    if (!finish) return;
    if (a.nation=="germany") raise(s,"great_britain",1);
    if (a.nation=="japan") { raise(s,"fec",1); raise(s,"usa",1); }
}

std::vector<Id> accounts(const State& s) {
    const auto id=slot(s);
    std::vector<Id> list;
    if (active(s,id)) list.push_back(id);
    if (id=="great_britain")
        for (auto other:{"fec","anzac"}) if (active(s,other)) list.push_back(other);
    if (id=="germany" && active(s,"vichy")) list.push_back("vichy");
    if (id=="france" && active(s,"free_france")) list.push_back("free_france");
    return list;
}

bool controlsEconomy(const State& s,NationId n) {
    if (s.currentNation()==n) return true;
    if (slot(s)=="great_britain" && commonwealth(s,n)) return true;
    return controlledBy(s,n,s.currentNation());
}

void collect(State& s) {
    for (const auto& id:accounts(s)) {
        const auto n=nation(s,id);
        auto& power=s.nations.at(n);
        if (!power.treasury) continue;
        auto rate=incomeRate(s,n);
        s.world["collected:"+id]=num(rate.total);
        if (id=="vichy" && get(s,"german_vichy_income"))
            *s.nations.at(nation(s,"germany")).treasury+=rate.total;
        else *power.treasury+=rate.total;
    }
}
void endCalendar(State& s) {
    if (molotovTrade(s)) {
        *s.nations.at(nation(s,"germany")).treasury+=5;
        *s.nations.at(nation(s,"ussr")).treasury+=3;
        increment(s,"soviet_trade_roll");
    }
}
} // namespace game::campaign::world
