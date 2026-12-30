#include "internal.hpp"
#include "game/air.hpp"
#include "game/naval.hpp"
#include "game/position_facts.hpp"

#include <deque>

namespace game::campaign::world {
namespace {
Id navalKey(const State& s,NationId n,ZoneId sea) {
    return "supply:sea:"+toString(s.clock.phase)+":"+nationName(s,n)+":"+zoneName(s,sea);
}
Id productionKey(const Id& who,const Id& facility) { return "supply:factory:"+who+":"+facility; }
bool battleTarget(const State& s,const Id& id) {
    if (s.clock.phase!=Phase::CombatMovement) return false;
    if (get(s,"supply:attacked:"+id)) return true;
    for (const auto& [bid,b]:s.battles)
        if (std::find(b.defenders.begin(),b.defenders.end(),id)!=b.defenders.end()) return true;
    return false;
}

bool mayInterdict(const State& s,NationId sender,NationId owner,const Id& recipient) {
    const auto& who=nationName(s,owner);
    const auto& n=s.nations.at(owner);
    const auto& other=s.nations.at(sender);
    if (sender==owner || who==recipient || !active(s,owner) || !n.player) return false;
    if (other.atWarWith.contains(owner)) return true;
    if (other.alliance==n.alliance || politicallyFriendly(s,sender,owner) ||
        controlledBy(s,owner,sender) || controlledBy(s,sender,owner)) return false;
    if ((spanish(who) && spanish(recipient) && spanishWar(s)) ||
        (in(who,{"kmt","ccp"}) && in(recipient,{"kmt","ccp"}) && war(s,who,recipient))) return true;
    if (who=="free_france") return option(s,"free_french_interdiction").asString()=="yes";
    return major(s,owner) && income(s,who)>=ceiling(s,who);
}

int attackValue(const State& s,const UnitState& u) {
    const auto& c=knownUnitClasses(s);
    const bool sub=unitClass(s,u,c.submarine);
    const bool raider=u.type==knownUnitTypes(s).battlecruiser && u.gameFlags.value(mark::raider);
    if (u.carriedBy || submerged(u) || (!sub && !raider && !onPatrol(s,u))) return 0;
    if ((!raider || option(s,"attacked_raider").asString()=="blocked") && battleTarget(s,u.id)) return 0;
    int target=catalogStats(s,u.type,u.damage,u.owner,u.zone).attack.value_or(0);
    if (sub && technology(s,u.owner,"advanced_submarines")) target*=2;
    return target;
}

A dangers(const State& s,NationId sender,const Id& recipient,const SupplyRoute& route) {
    A groups;
    NumberSet<ZoneId> visited;
    std::set<Id> batteries;
    for (std::size_t i=0;i<route.zones.size();++i) {
        const auto z=route.zones[i];
        if (s.territories.contains(z) || visited.contains(z)) continue;
        visited.insert(z);
        A defenses;
        std::map<Id,A> units;
        const auto& sea=zoneName(s,z);
        for (const auto& [id,u]:s.units) {
            if (u.zone!=z) continue;
            if (escorting(u) && s.nations.at(u.owner).alliance==s.nations.at(sender).alliance) {
                const int target=catalogStats(s,u.type,u.damage,u.owner,u.zone).defense.value_or(0);
                if (target) defenses.emplace_back(O{{"unit",id},{"target",num(target)}});
            }
            if (!mayInterdict(s,sender,u.owner,recipient)) continue;
            const int attack=attackValue(s,u);
            if (attack>0)
                units[nationName(s,u.owner)].emplace_back(O{{"unit",id},{"target",num(attack)},
                    {"vulnerable",u.type!=knownUnitTypes(s).battlecruiser}});
        }
        for (const auto& crossing:s.definition->geography.require("narrow_crossings").asArray()) {
            bool passed=false;
            for (const auto& transit:crossing.require("naval_transit_paths").asArray()) {
                if (const auto* pair=transit.find("sea_zone_ids");pair && i>0) {
                    const auto& other=zoneName(s,route.zones[i-1]);
                    const auto& a=pair->asArray()[0].asString();
                    const auto& b=pair->asArray()[1].asString();
                    passed|=(a==other && b==sea) || (a==sea && b==other);
                } else if (transit.find("facility_id") && transit.require("sea_id").asString()==sea)
                    passed|=std::find(route.facilities.begin(),route.facilities.end(),
                        transit.require("facility_id").asString())!=route.facilities.end();
            }
            if (!passed) continue;
            for (const auto& [id,f]:s.facilities) {
                if (batteries.contains(id) || !guardsCrossing(s,f,crossing)) continue;
                const auto holder=s.territories.at(f.zone).possessor;
                if (!holder || !s.nations.at(sender).atWarWith.contains(*holder)) continue;
                if (f.flags.value(mark::coastal_fire_turn)==static_cast<int>(s.clock.playerTurnSerial+1) &&
                    f.flags.value(mark::coastal_shots_used)>=3) continue;
                batteries.insert(id);
                units[nationName(s,*holder)].emplace_back(O{{"facility",id},{"target",num(3)},{"vulnerable",false}});
            }
        }
        if (units.empty()) continue;
        A forces;
        for (auto& [who,list]:units)
            forces.emplace_back(O{{"nation",who},{"units",list},
                {"mandatory",s.nations.at(sender).atWarWith.contains(nation(s,who))}});
        groups.emplace_back(O{{"sea",sea},{"forces",forces},{"escorts",defenses}});
    }
    return groups;
}

void deliver(State& s,const V& request,bool lost) {
    const auto& key=request.require("key").asString();
    const auto& type=request.require("type").asString();
    const auto& who=request.require("sender").asString();
    const auto& recipient=request.require("recipient").asString();
    if (!key.empty()) s.world[key]=num(lost?-1:1);
    s.world["last_shipment"]=O{{"type",type},{"sender",who},{"recipient",recipient},
           {"lost",lost},{"path",request.require("path")},{"order",num(get(s,"sequence"))}};
    if (type=="diplomatic_income") return;
    const auto a=actionFromJson(request.require("order"));
    if (type=="special" && lost) {
        if (!expeditionAction(s,a,true)) throw std::runtime_error("Unknown expedition");
        return;
    }
    if (type=="naval" && a.kind=="naval_route") {
        const auto& r=a.parameters.require("request");
        NavalRouteRequest proposed;
        for (const auto& z:r.require("path").asArray()) proposed.path.push_back(zone(s,z.asString()));
        for (const auto& u:r.require("units").asArray()) proposed.units.push_back(u.asString());
        proposed.combat=r.require("combat").asBool();
        proposed.strategic=r.require("strategic").asBool();
        if (proposed.strategic) {
            proposed.originFacility=r.require("origin_facility").asString();
            proposed.destinationFacility=r.require("destination_facility").asString();
        }
        if (!validateNavalRoute(s,proposed).allowed) {
            refreshSailingOrders(s,field(a,"plan"));
            return;
        }
    }
    if (lost && a.kind=="world_anti_diplomacy") {
        used(s,"anti_diplomacy:"+who);
        return;
    }
    if (lost && type=="diplomacy") {
        increment(s,"diplomacy_rolls:"+who);
        used(s,"diplomacy:"+who+":"+recipient);
        return;
    }
    if (lost && type=="lend_lease") {
        auto& flags=s.nations.at(nation(s,who)).turnFlags;
        flags[MarkKey(mark::lease_delivered,recipient)]=1;
        if (a.parameters.find("factory")) ++flags[MarkKey(mark::economy_used,field(a,"factory"))];
        s.construction.erase(field(a,"project"));
        return;
    }
    if (lost && type=="production") {
        auto& flags=s.nations.at(nation(s,who)).turnFlags;
        for (const auto& order:request.require("batch").asArray()) {
            const auto pending=actionFromJson(order);
            s.construction.erase(field(pending,"project"));
            if (pending.parameters.find("facility")) ++flags[MarkKey(mark::economy_used,field(pending,"facility"))];
        }
        return;
    }
    if (lost && type=="repair") {
        s.nations.at(nation(s,who)).turnFlags[MarkKey(mark::economy_used,field(a,"facility"))]+=
            a.parameters.require("damage").asInt();
        return;
    }
    auto submit=[&](const Action& approved) {
        s.world["release_shipment"]=num(1);
        worldRules()->apply(s,approved);
    };
    if (type=="production") {
        for (const auto& order:request.require("batch").asArray()) submit(actionFromJson(order));
    } else if (type=="naval" && a.kind=="naval_route") {
        // A joint fleet must finish each constituent's supply check before it sails.
        worldRules()->apply(s,a);
    } else submit(a);
}

void nextSea(State& s,O context);

void escortLoss(State& s,O data) {
    auto hits=data.at("hits").asArray();
    while (!hits.empty()) {
        const auto pool=hits.front().asArray();
        hits.erase(hits.begin());
        std::vector<Action> choices;
        Id who;
        for (const auto& name:pool) if (s.units.contains(name.asString())) {
            const auto& u=s.units.at(name.asString());
            if (who.empty()) who=nationName(s,u.owner);
            choices.push_back(choice(s,who,"interdict_loss",{{"unit",u.id},{"sea",data.at("sea")}}));
        }
        if (choices.empty()) continue;
        if (choices.size()==1) {
            removePoliticalUnits(s,{field(choices.front(),"unit")});
            continue;
        }
        data["hits"]=std::move(hits);
        offer(s,who,"interdict_casualty",std::move(choices),std::move(data));
        return;
    }
    nextSea(s,std::move(data));
}

void fireInterdictors(State& s,O context) {
    const auto& lines=context.at("chosen").asArray();
    if (lines.empty()) { nextSea(s,std::move(context));return; }
    const auto& sender=context.at("sender").asString();
    const auto& side=s.nations.at(nation(s,sender)).alliance;
    for (const auto& line:lines) {
        const auto& who=line.require("nation").asString();
        s.world["interdict:"+who+":"+sender]=num(1);
        if (side) s.world["interdict_alliance:"+who+":"+*side]=num(1);
        if (const auto* facility=line.find("facility")) {
            auto& f=s.facilities.at(facility->asString());
            if (f.flags.value(mark::coastal_fire_turn)!=static_cast<int>(s.clock.playerTurnSerial+1)) {
                f.flags[mark::coastal_shots_used]=0;
                f.flags[mark::coastal_fire_turn]=static_cast<int>(s.clock.playerTurnSerial+1);
            }
            ++f.flags[mark::coastal_shots_used];
        }
    }
    const auto actor=lines.front().require("nation").asString();
    const int count=static_cast<int>(lines.size());
    roll(s,actor,"interdiction",count,12,std::move(context));
}

void forces(State& s,O context) {
    auto countries=context.at("forces").asArray();
    auto chosen=context.at("chosen").asArray();
    while (!countries.empty()) {
        auto next=countries.front();
        countries.erase(countries.begin());
        const auto& who=next.require("nation").asString();
        if (!next.require("mandatory").asBool()) {
            std::vector<Action> options;
            for (const auto& row:next.require("units").asArray()) if (row.find("unit")) {
                O args{{"unit",row.require("unit")},{"target_roll",row.require("target")},{"sender",context.at("sender")},
                       {"recipient",context.at("recipient")},{"sea",context.at("sea")},{"shipment",context.at("type")}};
                options.push_back(choice(s,who,"interdict",std::move(args)));
            }
            if (!options.empty()) {
                options.push_back(choice(s,who,"allow_delivery",{{"sender",context.at("sender")},
                    {"recipient",context.at("recipient")},{"sea",context.at("sea")},{"shipment",context.at("type")}}));
                context["chosen"]=std::move(chosen);
                context["forces"]=std::move(countries);
                context["country"]=next;
                offer(s,who,"interdiction",std::move(options),std::move(context));
                return;
            }
        }
        for (const auto& item:next.require("units").asArray()) {
            auto row=item.asObject();
            row["nation"]=who;
            chosen.emplace_back(std::move(row));
        }
    }
    context["chosen"]=std::move(chosen);
    fireInterdictors(s,std::move(context));
}

void nextSea(State& s,O context) {
    auto groups=context.at("groups").asArray();
    if (context.at("lost").asBool() || groups.empty()) {
        const bool lost=context.at("lost").asBool();
        deliver(s,V(std::move(context)),lost);
        return;
    }
    const auto& next=groups.front();
    context["chosen"]=A{};
    context["sea"]=next.require("sea");
    context["forces"]=next.require("forces");
    context["escorts"]=next.require("escorts");
    groups.erase(groups.begin());
    context["groups"]=std::move(groups);
    forces(s,std::move(context));
}

void chooseBatch(State& s,O data) {
    const auto order=actionFromJson(data.at("order"));
    if (!order.parameters.find("facility")) {nextSea(s,std::move(data));return;}
    const auto& facility=field(order,"facility");
    const auto n=nation(s,order.nation);
    const auto& batch=data.at("batch").asArray();
    std::set<Id> included;
    for (const auto& v:batch) included.insert(field(actionFromJson(v),"project"));
    if (facilityCapacity(s,n,facility)>static_cast<int>(batch.size())) {
        std::vector<Action> options;
        State view=s.clone();
        if (order.nation!=slot(s)) view.world["account"]=order.nation;
        PositionScope facts(view);
        for (const auto& other:economyActions(view)) {
            if (other.kind!="economy_place" || !other.parameters.find("facility") ||
                field(other,"facility")!=facility || included.contains(field(other,"project"))) continue;
            auto args=other.parameters.asObject();
            args["count"]=num(static_cast<int>(batch.size()));
            options.push_back(choice(s,order.nation,"include_in_shipment",std::move(args)));
        }
        if (!options.empty()) {
            options.push_back(choice(s,order.nation,"dispatch_shipment",{{"facility",facility},
                              {"count",num(static_cast<int>(batch.size()))}}));
            offer(s,order.nation,"production_shipment",std::move(options),std::move(data));
            return;
        }
    }
    nextSea(s,std::move(data));
}

void dispatch(State& s,O data) {
    if (data.at("type").asString()=="production") chooseBatch(s,std::move(data));
    else nextSea(s,std::move(data));
}

O itinerary(const State& s,const SupplyRoute& route,A groups) {
    A path;
    for (auto z:route.zones) path.emplace_back(zoneName(s,z));
    return {{"path",std::move(path)},{"groups",std::move(groups)}};
}

// Only request a decision when the supplier can change which forces the
// shipment meets. A risk-free route takes precedence over a dangerous one.
bool send(State& s,const Id& type,const Id& who,const Id& recipient,const SupplyRoute& initial,
          const Id& key,const Action* order,bool naval=false) {
    if (!initial.connected || initial.zones.empty()) return false;
    const auto actor=nation(s,who);
    O data{{"sender",who},{"recipient",recipient},{"type",type},{"key",key},{"lost",false}};
    if (order) {
        data["order"]=actionJson(*order);
        data["batch"]=A{actionJson(*order)};
    }
    const auto subject=in(type,{"diplomacy","diplomatic_income","lend_lease","special"}) && !recipient.empty()?
        std::optional<NationId>(nation(s,recipient)):std::nullopt;
    auto danger=dangers(s,actor,recipient,initial);
    if (danger.empty()) {
        if (!key.empty()) s.world[key]=num(1);
        return false;
    }
    std::vector<O> alternatives;
    alternatives.push_back(itinerary(s,initial,danger));
    std::set<Id> signatures{canonicalJson(V(danger))};
    std::deque<std::pair<NumberSet<ZoneId>,A>> search;
    search.emplace_back(NumberSet<ZoneId>{},danger);
    std::set<std::set<Id>> tried;
    while (!search.empty()) {
        auto [avoid,groups]=std::move(search.front());
        search.pop_front();
        for (const auto& group:groups) {
            auto excluded=avoid;
            excluded.insert(zone(s,group.require("sea").asString()));
            std::set<Id> names;
            for (auto x:excluded) names.insert(zoneName(s,x));
            if (!tried.insert(names).second) continue;
            const auto factory=order && order->parameters.find("factory") ? field(*order,"factory"):Id{};
            const auto alt=traceWorldSupply(s,actor,initial.zones.back(),subject,naval,excluded,factory);
            if (!alt.connected) continue;
            auto risks=dangers(s,actor,recipient,alt);
            if (risks.empty()) {
                if (!key.empty()) s.world[key]=num(1);
                return false;
            }
            if (!signatures.insert(canonicalJson(V(risks))).second) continue;
            alternatives.push_back(itinerary(s,alt,risks));
            search.emplace_back(std::move(excluded),std::move(risks));
        }
    }
    if (alternatives.size()==1) {
        data.insert(alternatives[0].begin(),alternatives[0].end());
        dispatch(s,std::move(data));
    } else {
        A routes;
        std::vector<Action> choices;
        for (auto& alt:alternatives) {
            A threats;
            for (const auto& group:alt.at("groups").asArray()) threats.push_back(group.require("sea"));
            choices.push_back(choice(s,who,"supply_route",{{"path",alt.at("path")},{"risk",threats},
                {"route",num(static_cast<int>(routes.size()))},{"shipment",type}}));
            routes.emplace_back(std::move(alt));
        }
        data["routes"]=std::move(routes);
        offer(s,who,"supply_route",std::move(choices),std::move(data));
    }
    return true;
}
} // namespace

bool navalSupplyCut(const State& s,NationId n,ZoneId sea) { return get(s,navalKey(s,n,sea))<0; }
bool supplySurvived(const State& s,const Id& key) { return get(s,"supply:"+key)>=0; }

void resetSupply(State& s) {
    std::erase_if(s.world,[](const auto& e){
        return e.first.starts_with("supply:") || e.first.starts_with("sailed:") ||
               e.first=="last_shipment";
    });
}

bool extraAidPort(const State& s,NationId sender,std::optional<NationId> recipient,NationId holder) {
    return isNation(s,sender,"usa") && isNation(s,recipient,"kmt") && done(s,"contain_communism") &&
           in(nationName(s,holder),{"fec","france","free_france"});
}

SupplyRoute diplomacyRoute(const State& s,NationId actor,NationId other) {
    for (auto z:nationFaction(s,other).homeZones) {
        if (s.territories.at(z).possessor!=other) continue;
        auto path=lendLeaseSupplyRoute(s,actor,other,z);
        if (path.connected) return path;
    }
    return {};
}
bool supplyIncome(State& s) {
    const auto& who=slot(s);
    if (!active(s,who)) return false;
    for (const auto& [n,m]:s.nations) {
        const auto& minor=nationName(s,n);
        const auto key="supply:diplomat:"+minor;
        if (get(s,key) || get(s,"diplomacy:"+who+":"+minor)!=2 || !diplomacyAccess(s,s.currentNation(),n)) continue;
        if (send(s,"diplomatic_income",who,minor,diplomacyRoute(s,s.currentNation(),n),key,nullptr)) return true;
    }
    return false;
}

bool beforeShipment(State& s,const Action& a) {
    if (a.kind=="world_diplomacy" || (a.kind=="world_anti_diplomacy" && option(s,"anti_diplomacy").asString()=="supply")) {
        const auto& other=field(a,"target");
        return send(s,"diplomacy",a.nation,other,diplomacyRoute(s,nation(s,a.nation),nation(s,other)),"",&a);
    }
    if (a.kind=="economy_lease_deliver") {
        const auto& other=field(a,"recipient");
        const auto& p=s.construction.at(field(a,"project"));
        const bool naval=p.type.isUnit() && !p.flags.argumentAfter(mark::target) &&
            s.definition->catalog->unit(p.type.unit()).classes.contains(knownUnitClasses(s).naval);
        const auto route=lendLeaseSupplyRoute(s,p.owner,nation(s,other),zone(s,field(a,"zone")),naval,
            a.parameters.find("factory")?field(a,"factory"):Id{});
        return send(s,"lend_lease",a.nation,other,route,"",&a,naval);
    }
    if (a.kind=="economy_place" || a.kind=="economy_repair") {
        ZoneId dest;
        Id key;
        if (a.parameters.find("facility")) {
            const auto& id=field(a,"facility");
            key=productionKey(a.nation,id);
            if (get(s,key)>0) return false;
            dest=s.facilities.at(id).zone;
        } else if (a.kind=="economy_place" && a.parameters.find("target")) {
            const auto& id=field(a,"target");
            if (s.units.contains(id)) dest=s.units.at(id).zone;
            if (s.facilities.contains(id)) dest=s.facilities.at(id).zone;
        }
        const auto n=nation(s,a.nation);
        if (!dest.valid() || home(s,n,dest)) return false;
        return send(s,a.kind=="economy_place"?"production":"repair",a.nation,"",supplyRoute(s,n,dest),key,&a);
    }
    if (a.kind=="naval_route" || a.kind=="world_escort" || a.kind=="world_special_sailing") {
        std::vector<Id> ships;
        ZoneId start;
        if (a.kind=="naval_route") {
            const auto& r=a.parameters.require("request");
            for (const auto& id:r.require("units").asArray()) ships.push_back(id.asString());
            start=zone(s,r.require("path").asArray().front().asString());
        } else {
            ships.push_back(field(a,"unit"));
            start=s.units.at(ships.front()).zone;
        }
        NumberSet<NationId> checked;
        for (const auto& id:ships) {
            const auto& u=s.units.at(id);
            const auto n=u.owner;
            if (!major(s,n) || !unitClass(s,u,knownUnitClasses(s).surface_ship) ||
                u.gameFlags.value(mark::raider) || u.turnFlags.value(mark::naval_movement_spent) ||
                !checked.insert(n).second) continue;
            const auto key=navalKey(s,n,start);
            if (!get(s,key) && send(s,"naval",nationName(s,n),"",supplyRoute(s,n,start),key,&a)) return true;
        }
        return false;
    }
    SupplyRoute route;
    Id receiver;
    if (expeditionRoute(s,a,route,receiver))
        return send(s,"special",a.nation,receiver,route,"",&a);
    return false;
}

bool shipmentAction(State& s,const Action& a) {
    if (a.kind=="world_supply_route") {
        auto data=release(s,a).asObject();
        auto alt=data.at("routes").asArray().at(a.parameters.require("route").asInt()).asObject();
        data.erase("routes");
        data.insert(alt.begin(),alt.end());
        dispatch(s,std::move(data));
    } else if (a.kind=="world_include_in_shipment" || a.kind=="world_dispatch_shipment") {
        auto data=release(s,a).asObject();
        if (a.kind=="world_include_in_shipment") {
            auto batch=data.at("batch").asArray();
            auto args=a.parameters.asObject();
            args.erase("count");
            auto original=actionFromJson(data.at("order"));
            original.parameters=V(std::move(args));
            const auto prefix=original.nation==slot(s)?Id{}:"account:"+original.nation+":";
            original.id=prefix+"economy_place:"+contentDigest(canonicalJson(original.parameters));
            batch.emplace_back(actionJson(original));
            data["batch"]=std::move(batch);
            chooseBatch(s,std::move(data));
        } else nextSea(s,std::move(data));
    } else if (a.kind=="world_interdict" || a.kind=="world_allow_delivery") {
        auto data=release(s,a).asObject();
        if (a.kind=="world_interdict") {
            auto country=data.at("country").asObject();
            auto pieces=country.at("units").asArray();
            auto chosen=data.at("chosen").asArray();
            const auto& unit=field(a,"unit");
            for (const auto& row:pieces) if (row.require("unit").asString()==unit) {
                auto shot=row.asObject();shot["nation"]=a.nation;
                chosen.emplace_back(std::move(shot));
            }
            data["chosen"]=std::move(chosen);
            std::erase_if(pieces,[&](const auto& q){return q.require("unit").asString()==unit;});
            if (!pieces.empty()) {
                country["units"]=std::move(pieces);
                auto countries=data.at("forces").asArray();
                countries.insert(countries.begin(),V(std::move(country)));
                data["forces"]=std::move(countries);
            }
        }
        forces(s,std::move(data));
    } else if (a.kind=="world_interdict_loss") {
        auto data=release(s,a).asObject();
        removePoliticalUnits(s,{field(a,"unit")});
        escortLoss(s,std::move(data));
    } else return false;
    return true;
}

bool shipmentRoll(State& s,const Id& name,const V& context,const std::vector<int>& faces) {
    if (name=="interdiction") {
        auto data=context.asObject();
        A vulnerable;
        std::set<Id> raised;
        std::size_t i=0;
        const auto& sender=context.require("sender").asString();
        const auto n=nation(s,sender);
        for (const auto& shot:context.require("chosen").asArray()) {
            const auto& who=shot.require("nation").asString();
            if (shot.require("vulnerable").asBool()) vulnerable.push_back(shot.require("unit"));
            if (faces.at(i++)>shot.require("target").asInt()) continue;
            data["lost"]=true;
            if (!war(s,sender,who) && raised.insert(who).second) schedule(s,sender,1,6);
            if (context.require("type").asString()=="lend_lease" && side(s,n,"allies"))
                s.world["aggression:"+who]=num(1);
        }
        A shots;
        if (!vulnerable.empty()) for (const auto& defender:context.require("escorts").asArray()) {
            const auto& target=defender.require("target");
            if (option(s,"escort_fire").asString()=="each") {
                for (const auto& v:vulnerable) shots.emplace_back(O{{"target",target},{"units",A{v}}});
            } else shots.emplace_back(O{{"target",target},{"units",vulnerable}});
        }
        if (!shots.empty()) {
            const int count=static_cast<int>(shots.size());
            data["return_fire"]=std::move(shots);
            roll(s,sender,"interdict_escort",count,12,std::move(data));
        } else nextSea(s,std::move(data));
        return true;
    }
    if (name=="interdict_escort") {
        auto data=context.asObject();
        std::size_t i=0;
        A hits;
        for (const auto& shot:context.require("return_fire").asArray())
            if (faces.at(i++)<=shot.require("target").asInt()) hits.push_back(shot.require("units"));
        data["hits"]=std::move(hits);
        escortLoss(s,std::move(data));
        return true;
    }
    return false;
}

namespace {
// The transport must budget the flight home as well as the delivery.
std::map<ZoneId,std::vector<ZoneId>> aidFlights(const State& s,ZoneId start,int range) {
    const auto ussr=nation(s,"ussr");
    std::map<ZoneId,std::vector<ZoneId>> result{{start,{start}}};
    std::deque<ZoneId> q{start};
    while (!q.empty()) {
        const auto z=q.front();
        q.pop_front();
        if (static_cast<int>(result.at(z).size())>range) continue;
        for (const auto to:mapNeighbors(s,z)) {
            if (result.contains(to) || !mayFlyOver(s,ussr,z,to)) continue;
            if (s.territories.contains(to)) {
                const auto holder=s.territories.at(to).possessor;
                if (!holder || (!isWarlord(nationName(s,*holder)) && !isNation(s,holder,"ccp") &&
                    !politicallyFriendly(s,ussr,*holder) && !controlledBy(s,*holder,ussr))) continue;
            }
            bool blocked=false;
            for (const auto& [id,u]:s.units)
                if (u.zone==to && unitClass(s,u,knownUnitClasses(s).fighter) && s.nations.at(ussr).atWarWith.contains(u.owner))
                    blocked=true;
            if (blocked) continue;
            result[to]=result.at(z);
            result[to].push_back(to);
            q.push_back(to);
        }
    }
    return result;
}
} // namespace

void addAidOptions(const State& s,const BuildProject& p,std::vector<Action>& out) {
    if (!isNation(s,p.owner,"ussr") || !p.flags.value(mark::lease_militia_upgrade) ||
        !p.flags.value(MarkKey(mark::lend_to,"ccp")) || done(s,"red_aid")) return;
    for (const auto& [id,u]:s.units) {
        if (u.owner!=p.owner || (u.type!=knownUnitTypes(s).air_transport && u.type!=knownUnitTypes(s).heavy_air_transport) ||
            !u.cargo.empty() || !u.route.empty() || u.carriedBy || u.turnOrigin!=u.zone ||
            u.turnFlags.value(mark::placed_this_turn) || !u.commitments.empty() || !inSupply(s,u.owner,u.zone)) continue;
        const int range=u.movementRemaining.value_or(0);
        for (const auto& [target,path]:aidFlights(s,u.zone,range-1)) {
            if (!s.territories.contains(target) || !isNation(s,s.territories.at(target).possessor,"ccp")) continue;
            for (const auto& [end,back]:aidFlights(s,target,range+1-static_cast<int>(path.size()))) {
                if (!s.territories.contains(end) || s.territories.at(end).possessor!=p.owner) continue;
                A trace;
                for (auto z:path) trace.emplace_back(zoneName(s,z));
                for (size_t i=1;i<back.size();++i) trace.emplace_back(zoneName(s,back[i]));
                out.push_back(choice(s,"ussr","red_aid",{{"project",p.id},{"unit",id},
                    {"zone",zoneName(s,target)},{"destination",zoneName(s,end)},{"path",trace}}));
            }
        }
    }
}

bool airAidAction(State& s,const Action& a) {
    if (a.kind!="world_red_aid") return false;
    const auto ussr=nation(s,"ussr"),ccp=nation(s,"ccp");
    auto& u=s.units.at(field(a,"unit"));
    for (const auto& z:a.parameters.require("path").asArray()) u.route.push_back(zone(s,z.asString()));
    u.route.erase(u.route.begin());
    u.zone=u.route.back();
    u.movementRemaining=0;
    auto& p=s.construction.at(field(a,"project"));
    p.flags.erase(MarkKey(mark::lend_to,"ccp"));
    p.owner=ccp;
    p.site.reset();
    p.flags[mark::lease_received]=1;
    p.flags[MarkKey(mark::lease_sender,"ussr")]=1;
    p.flags[MarkKey(mark::lease_wait_controller,"ccp")]=1;
    p.flags[mark::lease_available_after_turns]=s.completedTurns.at(ccp);
    s.nations.at(ussr).turnFlags[MarkKey(mark::lease_delivered,"ccp")]=1;
    used(s,"red_aid");
    return true;
}
} // namespace game::campaign::world
