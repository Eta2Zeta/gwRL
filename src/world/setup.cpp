#include "game/world.hpp"
#include "game/catalog.hpp"
#include "game/politics.hpp"

#include <algorithm>
#include <fstream>
#include <deque>
#include <iterator>
#include <stdexcept>

namespace game::campaign {
namespace world {
namespace {

// Saves made before these choices existed already used these outcomes.
// Only a differing choice needs to change the saved definition.
const O implicitChoices{{"blocked_advance","lose"},{"delivered_upgrade","transfer"},
    {"landing_screen","own"},{"mixed_screen","separate"},{"scramble_return","phase"}};

std::string bytes(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("Missing world source: " + path.string());
    return {std::istreambuf_iterator<char>(in), {}};
}

O settings(const O& input,const V& setup,const V& catalog) {
    O values;
    for (const auto& [name,spec]:catalog.asObject()) {
        const auto& value=spec.require("default");
        if (!spec.require("options").find(value.asString())) throw std::runtime_error("Missing table default");
        values[name]=value;
    }
    for (const auto& zone : setup.require("islands_pending_ruling").asArray())
        values[zone.asString()] = "fec";
    for (const auto& [key,v] : input) {
        if (!values.contains(key) || !v.isString() ||
            !catalog.require(catalog.find(key)?key:"islands").require("options").find(v.asString()))
            throw std::runtime_error("Unknown table choice: " + key);
        values[key] = v;
    }
    for (const auto& zone : setup.require("islands_pending_ruling").asArray())
        if (!input.contains(zone.asString())) values[zone.asString()] = values.at("islands");
    for (const auto& [key,value]:implicitChoices)
        if (values.contains(key) && values.at(key).asString()==value.asString()) values.erase(key);
    return values;
}

Id pieceId(const Id& prefix, const Id& who, const Id& where, const Id& kind, int index) {
    return prefix + "_" + who + "_" + where + "_" + kind + "_" + std::to_string(index);
}

void berthStartingFleets(State& s) {
    for (const auto& [sea,group] : setup(s).require("in_port").asObject()) {
        const auto& where = group.require("facility").asString();
        const auto& port = s.facilities.at(where);
        const auto& access = s.definition->geography.require("facilities").require(where).require("sea_accesses").asArray();
        if (!std::any_of(access.begin(), access.end(), [&](const V& v){return v.asString()==sea;}))
            throw std::runtime_error("Starting port faces wrong sea: " + where);
        for (const auto& [kind,count] : group.require("ships").asObject())
            for (int i=1; i<=count.asInt(); ++i) {
                auto& unit = s.units.at(pieceId("setup",group.require("nation").asString(),sea,kind,i));
                unit.zone = unit.turnOrigin = port.zone;
                unit.gameFlags[MarkKey(mark::in_port, where)] = 1;
            }
    }
    for (const auto& [zone,assignment] : setup(s).require("carrier_aircraft").asObject()) {
        for (const auto& [carrier,cargo] : assignment.asObject()) {
            auto parent = std::find_if(s.units.begin(),s.units.end(),[&](const auto& it) {
                return it.second.zone == zoneNumber(s,zone) && unitTypeName(s,it.second.type) == carrier;
            });
            if (parent == s.units.end()) throw std::runtime_error("Missing carrier at " + zone);
            auto& ship = parent->second;
            for (const auto& type : cargo.asArray()) {
                auto next = std::find_if(s.units.begin(),s.units.end(),[&](const auto& it) {
                    const auto& u = it.second;
                    return !u.carriedBy && u.owner == ship.owner && u.zone == ship.zone &&
                           unitTypeName(s,u.type) == type.asString();
                });
                if (next == s.units.end()) throw std::runtime_error("Missing aircraft at " + zone);
                next->second.carriedBy = ship.id;
                ship.cargo.push_back(next->first);
            }
        }
    }
}

void infrastructure(State& s) {
    for (const auto& [id,source] : s.definition->geography.require("facilities").asObject()) {
        const auto& t = source.require("type").asString();
        if (id=="facility_istanbul_major_port_black_sea" && option(s,"istanbul").asString()=="one") continue;
        FacilityState f;
        f.id = id;
        f.type = facilityTypeNumber(s,t == "airfield" ? "airbase" : t);
        f.zone = zoneNumber(s,source.require("land_id").asString());
        if (id=="facility_istanbul_major_port_aegean" && option(s,"istanbul").asString()=="one")
            f.flags[MarkKey(mark::border,"sea_m10")]=1;
        s.facilities.emplace(id,std::move(f));
    }
    for (const auto& [a,territory] : s.territories)
        for (const auto b : mapNeighbors(s,a)) {
            if (a>=b || !s.territories.contains(b) || !mapEdge(s,a,b)->require("railway_connection").asBool()) continue;
            const Id id = railroadId(s,a,b);
            s.rails.emplace(id,RailState{id,a,b,{{a,0},{b,0}}});
        }
}
} // namespace

const V& option(const State& s,const Id& key) {
    const auto& table=s.definition->rules.require("table");
    if (const auto* value=table.find(key)) return *value;
    return implicitChoices.at(key);
}

O tableSettings(const State& s) {
    auto result=s.definition->rules.require("table").asObject();
    result.insert(implicitChoices.begin(),implicitChoices.end());
    return result;
}

void queueShip(State& s,const Id& nation,const Id& type,int position,const Id& prefix) {
    BuildProject p;
    p.id = prefix + "_" + nation + "_" + type;
    p.owner = nationNumber(s,nation);
    p.type = buildTypeNumber(s,type);
    const auto& costs = s.definition->catalog->unit(type).purchaseCosts;
    if (position < 1 || size_t(position) > costs.size()) throw std::runtime_error("Invalid ship queue position");
    p.queuePosition = position;
    p.flags[mark::stages_total]=static_cast<int>(costs.size());
    p.flags[mark::stages_paid]=static_cast<int>(costs.size())-position+1;
    for (int i=0; i<int(costs.size()); ++i) {
        if (i <= int(costs.size())-position) p.paidIpp += costs[i];
        else p.remainingPayments.push_back(costs[i]);
    }
    const Id id = p.id;
    if (!s.construction.emplace(id,std::move(p)).second) throw std::runtime_error("Duplicate queue project: " + id);
}

void putPieces(State& s,NationId nation,ZoneId zone,const V& pieces,const Id& prefix) {
    const auto& who = nationName(s,nation);
    const auto& where = zoneName(s,zone);
    for (const auto& [kind,count] : pieces.asObject()) {
        const auto type = buildTypeNumber(s,kind);
        if (count.asInt() <= 0) throw std::runtime_error("Invalid stack count");
        for (int i=1; i<=count.asInt(); ++i) {
            const Id id = pieceId(prefix,who,where,kind,i);
            if (type.isUnit()) {
                UnitState unit;
                unit.id=id; unit.owner=nation; unit.zone=unit.turnOrigin=zone; unit.type=type.unit();
                unit.movementAllowance=catalogStats(s,unit.type,0,nation,zone).movement;
                unit.movementRemaining = prefix == "setup" ? unit.movementAllowance : std::optional<int>(0);
                if (prefix != "setup") unit.turnFlags[mark::placed_this_turn]=1;
                if (!s.units.emplace(id,std::move(unit)).second) throw std::runtime_error("Duplicate unit: "+id);
            } else {
                FacilityState f;
                f.id=id; f.zone=zone; f.type=type.facility();
                if (prefix!="setup") {
                    f.flags[mark::placed_this_turn]=1;
                    f.flags[MarkKey(mark::original_owner,who)]=1;
                    f.flags[MarkKey(mark::original_type,kind)]=1;
                }
                if (prefix == "setup" && (kind=="coastal_artillery" || kind=="fortification")) {
                    if (const auto* dst=setup(s).require(kind+"_facing").find(where)) {
                        if (!mapEdge(s,zone,zoneNumber(s,dst->asString()))) throw std::runtime_error("Nonadjacent defence");
                        f.flags[MarkKey(mark::border,dst->asString())]=1;
                    }
                }
                if (!s.facilities.emplace(id,std::move(f)).second) throw std::runtime_error("Duplicate facility: "+id);
            }
        }
    }
}
} // namespace world

State loadWorld(const std::filesystem::path& directory, const json::Value::Object& input) {
    using namespace world;
    const auto root = std::filesystem::absolute(directory).lexically_normal().parent_path().parent_path().parent_path();
    const auto config = json::parseFile(directory/"setup.json");
    const auto& sources = config.require("sources");
    for (const auto& [key,row] : sources.asObject())
        if (contentDigest(bytes(root/row.require("path").asString())) != row.require("sha256").asString())
            throw std::runtime_error("Stale national setup: "+key);
    const auto choices=settings(input,config,json::parseFile(directory/"rulings.json"));
    const auto mapData = bytes(root/"game_content/maps/gw36_manual_map.json");
    const auto home = json::parseFile(root/"game_content/maps/gw36_nation_home_country.json");
    if (home.require("_meta").require("source_map_sha256").asString() != contentDigest(mapData))
        throw std::runtime_error("World map and Home Countries disagree");
    Definition d;
    d.scenarioId = config.require("scenario_id").asString();
    if (d.scenarioId!="world_1936" || config.require("calendar_start").asString()!="1936-07")
        throw std::runtime_error("Unsupported world scenario");
    d.calendarRounds=10000; // The world clock ends on a victory roll, without a fixed campaign horizon.
    d.players={"axis","allies","comintern"};
    d.geography=json::parse(mapData);
    d.catalog=world::catalog(directory,sources);
    for (const auto& nation : config.require("turn_order").asArray()) d.turnOrder.push_back(nation.asString());
    for (const auto& [id,spec] : config.require("participants").asObject()) {
        FactionDefinition f;
        f.id=id; f.displayName=spec.require("name").asString(); f.homeCountryKnown=true;
        f.dormant = spec.find("reserve") != nullptr;
        const auto* list=home.require("nations").find(f.displayName);
        if (!list && (spec.find("starting_ipp") || id=="vichy" || id=="free_france"))
            throw std::runtime_error("Missing Home Country definition for "+id);
        if (list)
            for (const auto& z : list->require("home_country_land_zone_ids").asArray()) f.homeCountry.insert(z.asString());
        d.factions.emplace(id,std::move(f));
    }
    std::set<Id> offshore;
    for (const auto& z : config.require("offshore_territories").asArray()) offshore.insert(z.asString());
    O owners;
    for (const auto& [z,v] : d.geography.require("nodes").asObject()) {
        if (v.require("type").asString()!="land") continue;
        const Id owner = choices.contains(z) ? choices.at(z).asString() :
                         config.require("map_owners").require(v.require("original_owner").asString()).asString();
        owners[z]=O{{"original_faction_id",owner}};
        auto& f=d.factions.at(owner);
        if (!home.require("nations").find(f.displayName) && !offshore.contains(z)) f.homeCountry.insert(z);
    }
    const auto geographicRules=json::parseFile(root/"game_content/rules/map_geography_rules.json");
    const int range=geographicRules.require("rules").require("japan_kamikaze").require("range").require("sea_zones").asInt();
    O reach;
    std::deque<std::pair<Id,int>> frontier;
    for (const auto& z:d.factions.at("japan").homeCountry) frontier.emplace_back(z,0);
    while (!frontier.empty()) {
        const auto [here,distance]=frontier.front();
        frontier.pop_front();
        if (distance>=range) continue;
        for (const auto& edge:d.geography.require("nodes").require(here).require("neighbors").asArray()) {
            const auto& next=edge.require("neighbor_id").asString();
            if (!edge.require("passable").asBool() || !next.starts_with("sea_") || reach.contains(next)) continue;
            reach[next]=num(distance+1);
            frontier.emplace_back(next,distance+1);
        }
    }
    d.rules=O{{"faction_index",O{{"land_original_owners",owners}}},
              {"world_setup",config},{"table",choices},{"charts",json::parseFile(directory/"charts.json")},
              {"politics",O{{"offshore_land_zone_ids",config.require("offshore_territories")}}},
              {"geography",geographicRules},{"kamikaze_range",reach}};
    State s;
    s.definition=freezeDefinition(std::move(d));
    for (const auto& [id,spec] : config.require("participants").asObject()) {
        if (spec.find("reserve")) continue;
        const auto n=nationNumber(s,id);
        NationState nation;
        if (const auto* a=spec.find("alliance")) nation.alliance=nation.player=a->asString();
        if (const auto* p=spec.find("power")) nation.powerStatus=p->asString();
        if (const auto* c=spec.find("controller")) nation.controllerNation=nationNumber(s,c->asString());
        if (const auto* cash=spec.find("starting_ipp")) {
            nation.controllerNation=commonwealth(id) ? nationNumber(s,"great_britain") : n;
            nation.treasury=cash->asInt();
            s.world["income:"+id]=*cash;
        }
        if (const auto* cap=spec.find("capital")) s.politics.capitals[n]=zoneNumber(s,cap->asString());
        s.nations.emplace(n,std::move(nation));
    }
    for (const auto& war : config.require("starting_wars").asArray()) {
        const auto a=nationNumber(s,war.asArray().at(0).asString());
        const auto b=nationNumber(s,war.asArray().at(1).asString());
        s.nations.at(a).atWarWith.insert(b);
        s.nations.at(b).atWarWith.insert(a);
    }
    for (const auto& [z,v] : owners)
        s.territories.emplace(zoneNumber(s,z),TerritoryState{nationNumber(s,v.require("original_faction_id").asString()),{}});
    infrastructure(s);
    for (const auto& [nation,zones] : config.require("deployments").asObject())
        for (const auto& [zone,stacks] : zones.asObject())
            putPieces(s,nationNumber(s,nation),zoneNumber(s,zone),stacks,"setup");
    berthStartingFleets(s);
    for (const auto& row : config.require("ship_queues").asArray())
        for (int i=0; i<row.require("count").asInt(); ++i)
            queueShip(s,row.require("nation").asString(),row.require("type").asString(),
                      row.require("position").asInt(),"queue_"+std::to_string(i+1));
    for (const auto nation : s.definition->turnNations) s.completedTurns.emplace(nation,0);
    initializeCatalogState(s);
    s.captureTurnStart();
    s.validate();
    return s;
}
} // namespace game::campaign
