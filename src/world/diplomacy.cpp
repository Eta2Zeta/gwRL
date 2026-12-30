#include "internal.hpp"

namespace game::campaign::world {
namespace {

struct Agreement { Id id, first, second; int from, cost; };
const Agreement agreements[]={{"nonaggression","japan","ussr",193607,5},
                                {"molotov","germany","ussr",193901,0}};

bool annexable(const State& s,const Id& who,ZoneId z) {
    const auto& id=zoneName(s,z);
    if (who=="germany")
        return !done(s,"annexation") && in(id,{"land_aut_austria","land_cze_bohemia","land_cze_slovakia"});
    if (who=="italy") return id=="land_albania";
    return who=="ussr" && treaty(s,"molotov") &&
        in(id,{"land_lithuania","land_latvia","land_estonia","land_rom_bessarabia"});
}

void annexationOrders(const State& s,std::vector<Action>& out) {
    const auto n=s.currentNation();
    const auto& who=s.currentNationName();
    if (s.clock.phase!=Phase::CombatMovement || !in(who,{"germany","italy","ussr"})) return;
    for (const auto& [id,u]:s.units) {
        if (u.owner!=n || u.carriedBy || u.movementRemaining.value_or(0)<1 ||
            !unitClass(s,u,knownUnitClasses(s).land) || u.type==knownUnitTypes(s).militia ||
            u.commitments.contains(mark::combat_move) || !s.territories.contains(u.zone)) continue;
        for (const auto dest:mapNeighbors(s,u.zone)) {
            if (!s.territories.contains(dest) || !annexable(s,who,dest) ||
                !passableLandBorder(s,u.zone,dest) || mapEdge(s,u.zone,dest)->require("narrow_crossing").asBool()) continue;
            const auto target=originalNation(s,dest);
            if (s.territories.at(dest).possessor!=target || !isNeutral(s,target)) continue;
            out.push_back(choice(s,who,"annex",{{"unit",id},{"zone",zoneName(s,dest)}}));
        }
    }
}

void annex(State& s,const Action& a) {
    const auto z=zone(s,field(a,"zone"));
    const auto n=nation(s,a.nation);
    const auto original=originalNation(s,z);
    auto& moving=s.units.at(field(a,"unit"));
    moving.route={moving.zone,z};
    moving.zone=z; moving.movementRemaining=0; moving.commitments.insert(mark::combat_move);
    std::set<Id> remove;
    for (auto& [id,u]:s.units) if (u.zone==z && u.owner==original) {
        if (a.nation=="germany") {
            u.owner=n;
            u.movementRemaining=0;
        } else remove.insert(id);
    }
    removePoliticalUnits(s,remove);
    s.world["annexed:"+zoneName(s,z)]=num(1);
    changePossession(s,z,n,PossessionCause::Transfer);
    if (a.nation=="germany") {
        used(s,"annexation");
        raise(s,"great_britain",1); raise(s,"france",1);
    }
    if (field(a,"zone")=="land_rom_bessarabia") {
        auto& romania=s.nations.at(original);
        romania.controllerNation=nation(s,"germany");romania.player="axis";
    }
}

bool validTarget(const State& s,NationId n,NationId actor) {
    const auto& target=s.nations.at(n);
    if (target.powerStatus!="minor" || !active(s,n) || target.alliance || target.atWarWith.contains(actor)) return false;
    if (target.controllerNation && option(s,"diplomatic_targets").asString()=="alliance" &&
        s.nations.at(*target.controllerNation).alliance!=s.nations.at(actor).alliance) return false;
    return true;
}

struct DiplomaticCapacity {
    int factories=0,dice=0;
    std::vector<Id> relationships;
};
DiplomaticCapacity capacity(const State& s,NationId actor) {
    DiplomaticCapacity result;
    for (const auto& [id,f]:s.facilities) {
        if (f.type!=knownFacilityTypes(s).major_factory) continue;
        const auto n=s.territories.at(f.zone).possessor;
        if (!n || (*n!=actor && !sharesTurn(s,actor,*n))) continue;
        ++result.factories;
        if (!f.damage) ++result.dice;
    }
    for (const auto& [n,m]:s.nations)
        if (diplomacyAccess(s,actor,n)) result.relationships.push_back(nationName(s,n));
    return result;
}

bool supplied(const State& s,NationId actor,NationId other) {
    return diplomacyRoute(s,actor,other).connected;
}

void diplomacy(const State& s,std::vector<Action>& out) {
    const Id who=s.currentNationName();
    const auto actor=s.currentNation();
    if (!major(s,actor)) return;
    if (technology(s,actor,"improved_logistics") && !done(s,"anti_diplomacy:"+who)) {
        const bool restricted=option(s,"anti_diplomacy").asString()=="supply";
        if (!restricted || atWarWithMajor(s,actor))
            for (const auto& [key,value]:s.world) {
                if (!key.starts_with("diplomacy:") || value.asInt()<=0) continue;
                constexpr auto prefix=std::string_view("diplomacy:").size();
                const auto at=key.find(':',prefix);
                const auto rival=key.substr(prefix,at-prefix),target=key.substr(at+1);
                const auto other=nation(s,rival),minor=nation(s,target);
                if (actor==other || sharesTurn(s,actor,other) || !active(s,other) || !major(s,other) ||
                    !diplomacyAccess(s,other,minor)) continue;
                if (restricted && (!validTarget(s,minor,actor) || !supplied(s,actor,minor))) continue;
                out.push_back(choice(s,who,"anti_diplomacy",{{"rival",rival},{"target",target},{"stage",value}}));
            }
    }
    const auto [factories,dice,relationships]=capacity(s,actor);
    const int count=static_cast<int>(relationships.size());
    const auto usedKey="diplomacy_rolls:"+who;
    if (!get(s,usedKey) && !done(s,"production_started:"+who))
        for (const auto& target:relationships) out.push_back(choice(s,who,"recall_diplomat",{{"target",target}}));
    if (!atWarWithMajor(s,actor) || get(s,usedKey)>=dice || count>factories) return;
    for (const auto& [n,m]:s.nations) {
        if (!validTarget(s,n,actor)) continue;
        const auto& target=nationName(s,n);
        const auto key="diplomacy:"+who+":"+target;
        if (get(s,key)>=2 || (!get(s,key) && count>=factories) || done(s,key)) continue;
        if (supplied(s,actor,n)) out.push_back(choice(s,who,"diplomacy",{{"target",target}}));
    }
}

// Permission covers a national turn, including the three Commonwealth
// accounts. Building a railroad has its own separate decision.
Id railPrincipal(const Id& who) { return commonwealth(who)?"great_britain":who; }
void railOrders(const State& s,std::vector<Action>& out,bool interrupts) {
    if (s.clock.phase!=Phase::NonCombatMovement) return;
    std::set<std::pair<Id,Id>> seen;
    for (const auto& [traveller,party]:s.nations) {
        if (!movementController(s,traveller) || !active(s,traveller) || !party.player) continue;
        for (const auto& [holder,power]:s.nations) {
            if (!active(s,holder) || !power.player || holder==traveller ||
                !politicallyFriendly(s,traveller,holder) || railAccess(s,traveller,holder)) continue;
            auto from=railPrincipal(nationName(s,traveller)),to=railPrincipal(nationName(s,holder));
            if (!seen.emplace(from,to).second) continue;
            if (interrupts) out.push_back(choice(s,to,"grant_rail",{{"requester",from}}));
            else if (!done(s,"rail_request:"+from+":"+to))
                out.push_back(choice(s,from,"request_rail",{{"holder",to}}));
        }
    }
}

void treatyActions(const State& s,std::vector<Action>& out) {
    for (const auto& p:agreements) {
        if (date(s)<p.from || !active(s,p.first) || !active(s,p.second) || war(s,p.first,p.second)) continue;
        for (const Id& from:{p.first,p.second}) {
            if (!get(s,"signed:"+p.id) && !done(s,"offer:"+p.id+":"+from))
                out.push_back(choice(s,from,"offer_pact",{{"treaty",p.id},{"to",from==p.first?p.second:p.first}}));
            if (treaty(s,p.id) && s.nations.at(nation(s,from)).treasury.value_or(0)>=p.cost)
                out.push_back(choice(s,from,"break_pact",{{"treaty",p.id},{"cost",num(p.cost)}}));
        }
    }
    if (treaty(s,"moscow") && s.nations.at(nation(s,"ussr")).treasury.value_or(0)>=5)
        out.push_back(choice(s,"ussr","break_pact",{{"treaty","moscow"},{"cost",num(5)}}));
}
} // namespace

bool railAccess(const State& s,NationId traveller,NationId holder) {
    if (traveller==holder) return true;
    if (!politicallyFriendly(s,traveller,holder)) return false;
    if (commander(s,traveller)==commander(s,holder)) return true;
    const auto owner=nation(s,railPrincipal(nationName(s,holder)));
    const auto requester=railPrincipal(nationName(s,traveller));
    return s.nations.at(owner).turnFlags.value(MarkKey(mark::rail_permission,requester));
}

bool diplomacyAccess(const State& s,NationId actor,NationId other) {
    auto id=nationName(s,actor);
    if (commonwealth(id)) id="great_britain";
    return get(s,"diplomacy:"+id+":"+nationName(s,other))>0 &&
           validTarget(s,other,actor);
}

bool recallExcessDiplomats(State& s) {
    // Damaged factories still support relationships. A lost factory may force a recall.
    for (const auto& name:s.definition->turnOrder) {
        const auto actor=nation(s,name);
        if (!active(s,actor) || !major(s,actor)) continue;
        const auto prefix="diplomacy:"+name+":";
        if (std::none_of(s.world.begin(),s.world.end(),[&](const auto& entry){return entry.first.starts_with(prefix);})) continue;
        const auto limit=capacity(s,actor);
        if (int(limit.relationships.size())<=limit.factories) continue;
        std::vector<Action> options;
        for (const auto& target:limit.relationships) options.push_back(choice(s,name,"recall_diplomat",{{"target",target}}));
        offer(s,name,"recall_diplomat",std::move(options));
        return true;
    }
    return false;
}

int diplomacyIncome(const State& s,NationId n) {
    const auto id=nationName(s,n);
    if (!major(s,n) || !active(s,n)) return 0;
    const auto prefix="diplomacy:"+id+":";
    int amount=0;
    for (auto it=s.world.lower_bound(prefix);it!=s.world.end() && it->first.starts_with(prefix);++it) {
        if (it->second.asInt()!=2) continue;
        const auto target=it->first.substr(prefix.size());
        const auto other=nation(s,target);
        if (slot(s)==id && !supplySurvived(s,"diplomat:"+target)) continue;
        if (validTarget(s,other,n) && supplied(s,n,other)) ++amount;
    }
    return amount;
}

void relationActions(const State& s,std::vector<Action>& out,bool interrupts) {
    railOrders(s,out,interrupts);
    if (interrupts) {
        treatyActions(s,out);
        return;
    }
    if (!active(s,s.currentNation())) return;
    annexationOrders(s,out);
    const auto& id=s.currentNationName();
    if (s.clock.phase==Phase::Production) {
        diplomacy(s,out);
        if (in(id,{"great_britain","france","usa","ussr"}) && s.politics.capitals.contains(s.currentNation())) {
            const auto& original=setup(s).require("participants").require(id).require("capital").asString();
            if (owns(s,id,original) && s.politics.capitals.at(s.currentNation())!=zone(s,original))
                out.push_back(choice(s,id,"return_capital",{{"zone",original}}));
        }
    }
    if (s.clock.phase==Phase::PlaceUnits) {
        if (id=="germany" && get(s,"france_fell") && round(s)>get(s,"france_fell") &&
            round(s)<=get(s,"france_fell")+3 && !done(s,"align"))
            for (auto name:{"hungary","bulgaria","romania"})
                if (active(s,name) && !possessedLand(s,nation(s,name)).empty() && !war(s,id,name))
                    out.push_back(choice(s,id,"align",{{"target",name}}));
    }
    if (s.clock.phase==Phase::PlaceUnits && id=="germany" && active(s,"vichy"))
        out.push_back(choice(s,id,"vichy_income",{{"recipient",get(s,"german_vichy_income")?"vichy":"germany"}}));
    if (s.clock.phase==Phase::PlaceUnits && !done(s,"brigade") && s.world.contains("spain") &&
        !get(s,"madrid_lost") &&
        ((id=="germany" && text(s,"spain")=="spanish_nationalists") ||
         (id=="ussr" && text(s,"spain")=="spanish_republicans"))) {
        const auto capital=s.politics.capitals.find(s.currentNation());
        std::set<Id> places{"land_esp_madrid"};
        if (capital!=s.politics.capitals.end()) places.insert(zoneName(s,capital->second));
        for (const auto& place:places) {
            if (!owns(s,id,place) && !owns(s,text(s,"spain"),place)) continue;
            bool found=false;
            for (const auto& [key,f]:s.facilities)
                if (zoneName(s,f.zone)==place && knownFacilityTypes(s).factory(f.type) &&
                    s.territories.at(f.zone).possessor==s.currentNation()) {
                    found=true;
                    if (facilityCapacity(s,s.currentNation(),key)>0)
                        out.push_back(choice(s,id,"brigade",{{"zone",place},{"facility",key}}));
                }
            if (!found && place=="land_esp_madrid") out.push_back(choice(s,id,"brigade",{{"zone",place}}));
        }
    }
}

bool relationAction(State& s,const Action& a) {
    const auto& who=a.nation;
    const auto& kind=a.kind;
    if (kind=="world_annex") annex(s,a);
    else if (kind=="world_request_rail") {
        const auto& to=field(a,"holder");
        used(s,"rail_request:"+who+":"+to);
        offer(s,to,"rail_access",{choice(s,to,"grant_rail",{{"requester",who}}),
                                  choice(s,to,"deny_rail",{{"requester",who}})});
    } else if (kind=="world_grant_rail" || kind=="world_deny_rail") {
        if (a.decision) release(s,a);
        if (kind=="world_grant_rail")
            s.nations.at(nation(s,who)).turnFlags[MarkKey(mark::rail_permission,field(a,"requester"))]=1;
    } else if (kind=="world_offer_pact") {
        const auto& to=field(a,"to");
        const auto& pact=field(a,"treaty");
        used(s,"offer:"+pact+":"+who);
        offer(s,to,"treaty_response",{
            choice(s,to,"accept_pact",{{"treaty",pact},{"from",who}}),
            choice(s,to,"decline_pact",{{"treaty",pact},{"from",who}})});
    } else if (kind=="world_accept_pact" || kind=="world_decline_pact") {
        release(s,a);
        if (kind=="world_accept_pact") {
            const auto& pact=field(a,"treaty");
            s.world["signed:"+pact]=num(1);
            s.world["pact:"+pact]=num(1);
        }
    } else if (kind=="world_break_pact") {
        const auto& pact=field(a,"treaty");
        *s.nations.at(nation(s,who)).treasury-=a.parameters.require("cost").asInt();
        s.world.erase("pact:"+pact);
        if (pact=="moscow" && active(s,"finland") && active(s,"ussr") &&
            option(s,"winter_war").asString()=="resume") {
            const auto soviet=nation(s,"ussr"),finland=nation(s,"finland");
            s.nations.at(soviet).atWarWith.insert(finland);
            s.nations.at(finland).atWarWith.insert(soviet);
        }
    } else if (kind=="world_align") {
        align(s,field(a,"target"),who); used(s,"align");
    } else if (kind=="world_vichy_income") {
        s.world["german_vichy_income"]=num(field(a,"recipient")=="germany");
    } else if (kind=="world_brigade") {
        used(s,"brigade");
        if (const auto* f=a.parameters.find("facility"))
            ++s.nations.at(nation(s,who)).turnFlags[MarkKey(mark::economy_used,f->asString())];
        putPieces(s,nation(s,who),zone(s,field(a,"zone")),V(O{{"infantry",num(1)}}),unique(s,"volunteers"));
    } else if (kind=="world_anti_diplomacy") {
        used(s,"anti_diplomacy:"+who);
        roll(s,who,"anti_diplomacy",1,12,a.parameters.asObject());
    } else if (kind=="world_diplomacy" || kind=="world_recall_diplomat") {
        const auto& target=field(a,"target");
        const auto key="diplomacy:"+who+":"+target;
        if (kind=="world_recall_diplomat") {
            if (a.decision) release(s,a);
            s.world.erase(key);
            used(s,key);
        }
        else {
            increment(s,"diplomacy_rolls:"+who); used(s,key);
            roll(s,who,"diplomacy",1,12,{{"key",key},{"target",target},{"stage",num(get(s,key))}});
        }
    } else if (kind=="world_moscow_treaty" || kind=="world_continue_winter_war") {
        release(s,a);
        if (kind=="world_moscow_treaty") {
            s.world["pact:moscow"]=num(1);
            s.world["signed:moscow"]=num(1);
            auto aId=nation(s,"ussr"),bId=nation(s,"finland");
            s.nations.at(aId).atWarWith.erase(bId); s.nations.at(bId).atWarWith.erase(aId);
        }
    } else return successionAction(s,a);
    return true;
}

bool relationRoll(State& s,const Id& kind,const V& context,const std::vector<int>& results) {
    if (kind=="anti_diplomacy") {
        if (results.front()<=2) {
            const auto rival=context.require("rival").asString();
            s.world.erase("diplomacy:"+rival+":"+context.require("target").asString());
        }
        return true;
    }
    if (kind=="diplomacy") {
        if (results.front()<=2) increment(s,context.require("key").asString());
        return true;
    }
    return successionRoll(s,kind,context,results);
}
} // namespace game::campaign::world
