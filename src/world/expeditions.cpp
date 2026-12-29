#include "internal.hpp"

#include <array>

namespace game::campaign::world {
namespace {
constexpr std::array<std::string_view,4> libya{
    "land_tripoli","land_tripolitania","land_cyrenaica","land_tobruk"};

bool africa(const State& s,ZoneId z) {
    if (!s.territories.contains(z)) return false;
    const auto& r=s.definition->geography.require("rail_geography").require("memberships").require(zoneName(s,z));
    return r.isString() && r.asString()=="africa";
}

bool italianWar(const State& s) {
    for (const auto& other:s.nations.at(nation(s,"italy")).atWarWith)
        if (major(s,other) && side(s,other,"allies")) return true;
    return false;
}

bool openSlot(const State& s,const UnitState& u) {
    const auto& t=knownUnitTypes(s);
    auto number=[&](const Id& type){return get(s,"dak_count:"+type);};
    if (u.type==t.infantry) return number("infantry")<3;
    if (u.type==t.motorized_infantry) return number("motorized_infantry")<1;
    if (unitClass(s,u,knownUnitClasses(s).artillery_class)) return get(s,"dak_guns")<2;
    return (u.type==t.light_armor || (u.type==t.medium_armor && !number("medium_armor"))) &&
        number("medium_armor")+number("light_armor")<2;
}

Id pending(const Id& unit) { return "expedition:"+unit; }
void enqueue(State& s,const Id& id,const Id& corps) {
    const auto& u=s.units.at(id);
    s.world[pending(id)]=O{{"unit",id},{"type",unitTypeName(s,u.type)},{"corps",corps},
                         {"from",zoneName(s,u.zone)},{"damage",num(u.damage)}};
    removePoliticalUnits(s,{id});
}

std::vector<std::pair<Id,SupplyRoute>> deliverySites(const State& s,const Id& corps) {
    std::vector<std::pair<Id,SupplyRoute>> result;
    const auto germany=nation(s,"germany");
    if (corps=="condor") {
        const auto nationalists=nation(s,"spanish_nationalists");
        for (const auto z:possessedLand(s,nationalists)) {
            const auto path=traceWorldSupply(s,germany,z,nationalists,false,{});
            if (path.connected) result.emplace_back(zoneName(s,z),path);
        }
    } else for (auto name:libya) {
        const auto z=zone(s,Id(name));
        if (!friendlyLand(s,germany,z)) continue;
        auto path=supplyRoute(s,germany,z);
        if (path.connected) result.emplace_back(Id(name),std::move(path));
    }
    return result;
}

void restoreUnit(State& s,const Id& id,const Id& type,NationId owner,ZoneId where,int damage) {
    UnitState u;
    u.id=id;u.owner=owner;
    u.zone=u.turnOrigin=where;
    u.type=unitTypeNumber(s,type);
    u.damage=damage;
    u.movementRemaining=0;
    u.movementAllowance=catalogStats(s,u.type,u.damage,owner,where).movement;
    u.turnFlags[mark::placed_this_turn]=1;
    if (!s.units.emplace(id,std::move(u)).second) throw std::runtime_error("Expedition piece is already in play");
}
} // namespace

void reviewExpeditions(State& s) {
    std::vector<Id> lost;
    for (const auto& [key,v]:s.world)
        if (key.starts_with("dak:") && !s.units.contains(key.substr(4))) {
            increment(s,"dak_vacancy:"+v.asString());
            lost.push_back(key);
        }
    for (const auto& key:lost) s.world.erase(key);
    if (text(s,"spain")=="spanish_republicans" && s.world.contains("condor_fighter"))
        s.world.erase(pending(text(s,"condor_fighter")));
}

void expeditionActions(const State& s,std::vector<Action>& out) {
    if (slot(s)!="germany" || !active(s,"germany")) return;
    const auto germany=nation(s,"germany");
    const auto& account=s.nations.at(germany);
    const int cash=account.treasury.value_or(0);
    if (s.clock.phase==Phase::Production) {
        const bool condor=spanishWar(s) && !s.world.contains("condor_fighter") && cash>=5;
        const bool create=(!get(s,"dak_created") && italianWar(s)) || get(s,"dak_created")==round(s);
        for (const auto& [id,u]:s.units) {
            if (u.owner!=germany || !s.territories.contains(u.zone) || u.carriedBy || !u.cargo.empty() ||
                u.turnFlags.value(mark::placed_this_turn) || u.turnFlags.value(mark::repairing) ||
                africaCorps(s,id) || !inSupply(s,germany,u.zone)) continue;
            if (condor && u.type==knownUnitTypes(s).fighter)
                out.push_back(choice(s,"germany","form_condor",{{"unit",id},{"spend",num(5)}}));
            if (!unitClass(s,u,knownUnitClasses(s).land)) continue;
            const auto& type=unitTypeName(s,u.type);
            const bool replacement=get(s,"dak_vacancy:"+type)>0 && get(s,"dak_created")<round(s);
            const int cost=(replacement || get(s,"dak_total")<5)?1:0;
            if ((replacement || (create && openSlot(s,u))) && cash>=cost)
                out.push_back(choice(s,"germany",replacement?"replace_dak":"form_dak",{{"unit",id},{"spend",num(cost)}}));
        }
    }
    if (s.clock.phase==Phase::PlaceUnits) {
        std::map<Id,std::vector<std::pair<Id,SupplyRoute>>> destinations;
        for (const auto& [key,v]:s.world) if (key.starts_with("expedition:")) {
            const auto& corps=v.require("corps").asString();
            if (!destinations.contains(corps)) destinations[corps]=deliverySites(s,corps);
            for (const auto& [to,route]:destinations.at(corps)) {
                A path;
                for (auto z:route.zones) path.emplace_back(zoneName(s,z));
                out.push_back(choice(s,"germany","send_expedition",{{"unit",v.require("unit")},
                    {"corps",corps},{"type",v.require("type")},{"zone",to},{"path",path}}));
            }
        }
    }
    if (s.clock.phase==Phase::NonCombatMovement && !secondSequence(s)) {
        for (const auto& [id,u]:s.units) {
            const bool legion=id==text(s,"condor_fighter") && text(s,"spain")=="spanish_nationalists" &&
                !get(s,"condor_returned") && (u.owner==germany || isNation(s,u.owner,"spanish_nationalists"));
            if (!legion && (!africaCorps(s,id) || !africa(s,u.zone))) continue;
            if (!s.territories.contains(u.zone) || u.carriedBy || !u.cargo.empty() || !u.route.empty() ||
                u.commitments.contains(mark::combat_move)) continue;
            const auto connection=legion?traceWorldSupply(s,germany,u.zone,nation(s,"spanish_nationalists"),false,{}):
                supplyRoute(s,germany,u.zone);
            if (!connection.connected) continue;
            for (const auto destination:nationFaction(s,germany).homeZones)
                if (heldSinceTurnStart(s,germany,destination,false))
                    out.push_back(choice(s,"germany","recall_expedition",{{"unit",id},
                        {"corps",legion?"condor":"dak"},{"zone",zoneName(s,destination)}}));
        }
    }
}

bool mandatoryExpedition(const State& s) {
    if (slot(s)!="germany") return false;
    for (const auto& [key,v]:s.world)
        if (key.starts_with("expedition:") && !deliverySites(s,v.require("corps").asString()).empty()) return true;
    return false;
}

bool expeditionRoute(const State& s,const Action& a,SupplyRoute& route,Id& receiver) {
    if (a.kind!="world_send_expedition" && a.kind!="world_recall_expedition") return false;
    const auto sender=nation(s,"germany");
    if (field(a,"corps")=="condor") receiver="spanish_nationalists";
    const auto place=a.kind=="world_recall_expedition"?s.units.at(field(a,"unit")).zone:zone(s,field(a,"zone"));
    if (receiver.empty()) route=supplyRoute(s,sender,place);
    else route=traceWorldSupply(s,sender,place,nation(s,receiver),false,{});
    if (!route.connected) throw std::runtime_error("Expedition is out of supply");
    return true;
}

bool expeditionAction(State& s,const Action& a,bool lost) {
    if (!in(a.kind,{"world_form_condor","world_form_dak","world_replace_dak",
                    "world_send_expedition","world_recall_expedition"})) return false;
    const auto& id=field(a,"unit");
    const auto germany=nation(s,"germany");
    if (a.kind=="world_recall_expedition") {
        if (lost) removePoliticalUnits(s,{id});
        else {
            auto& u=s.units.at(id);
            u.owner=germany;
            u.zone=zone(s,field(a,"zone"));
            u.route.push_back(u.zone);
            u.movementRemaining=0;
            if (field(a,"corps")=="condor") s.world["condor_returned"]=num(1);
            else s.world.erase("dak:"+id);
        }
        return true;
    }
    if (a.kind=="world_send_expedition") {
        const auto key=pending(id);
        const auto& p=s.world.at(key);
        const bool condor=field(a,"corps")=="condor";
        const Id type=field(a,"type");
        if (lost) {
            if (!condor) increment(s,"dak_vacancy:"+type);
        } else {
            const auto owner=condor?nation(s,"spanish_nationalists"):germany;
            restoreUnit(s,id,type,owner,zone(s,field(a,"zone")),p.require("damage").asInt());
            if (!condor) s.world["dak:"+id]=type;
        }
        s.world.erase(key);
        return true;
    }
    const Id type=unitTypeName(s,s.units.at(id).type);
    *s.nations.at(germany).treasury-=a.parameters.require("spend").asInt();
    if (a.kind=="world_form_condor") {
        s.world["condor_fighter"]=id;
        s.world["condor_recruit"]=num(s.completedTurns.at(nation(s,"ussr"))+1);
        enqueue(s,id,"condor");
    } else {
        if (a.kind=="world_replace_dak") increment(s,"dak_vacancy:"+type,-1);
        else {
            s.world["dak_created"]=num(round(s));
            increment(s,"dak_count:"+type);
            increment(s,"dak_total");
            if (unitClass(s,s.units.at(id),knownUnitClasses(s).artillery_class)) increment(s,"dak_guns");
        }
        enqueue(s,id,"dak");
    }
    return true;
}
} // namespace game::campaign::world
