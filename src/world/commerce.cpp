#include "internal.hpp"
#include "game/air.hpp"
#include "game/naval.hpp"

#include <limits>

namespace game::campaign::world {

bool technology(const State& s,NationId n,const Id& name) {
    return hasTechnology(s,n,technologyNumber(s,name));
}
bool onPatrol(const State& s,const UnitState& u,bool carrier) {
    if (!unitClass(s,u,knownUnitClasses(s).aircraft)) return false;
    return u.gameFlags.value(mark::on_map) || u.turnFlags.value(mark::on_map) ||
           u.commitments.contains(mark::maritime_air_patrol) ||
           (carrier && u.carriedBy && unitClass(s,s.units.at(*u.carriedBy),knownUnitClasses(s).carrier));
}
bool submerged(const UnitState& u) {
    return u.turnFlags.value(mark::submerged) || u.gameFlags.value(mark::submerged);
}
bool escorting(const UnitState& u) {
    return u.gameFlags.value(mark::escort) || u.gameFlags.value(mark::naval_escort);
}
bool raidCommitted(const State& s,const UnitState& u) {
    return s.world.contains("raid_order:"+u.id) || s.world.contains("raided:"+u.id);
}
bool boundToBattle(const State& s,const Id& id) {
    for (const auto& [key,b]:s.battles) {
        for (const auto* participants:{&b.attackers,&b.defenders})
            if (std::find(participants->begin(),participants->end(),id)!=participants->end()) return true;
        if (const auto* list=b.data.find("bombarding"))
            for (const auto& piece:list->asArray()) if (piece.asString()==id) return true;
    }
    return false;
}
namespace {
const A& routes(const State& s) { return s.definition->geography.require("convoy_lines").asArray(); }
const V& convoy(const State& s,const Id& id) {
    for (const auto& r:routes(s)) if (r.require("id").asString()==id) return r;
    throw std::runtime_error("Unknown convoy line");
}
Id beneficiary(const V& line) {
    const auto& id=line.require("beneficiary_nation_id").asString();
    return id=="britain"?"great_britain":id;
}
bool crosses(const V& line,const Id& sea) {
    const auto& seas=line.require("sea_zone_ids").asArray();
    return std::any_of(seas.begin(),seas.end(),[&](const V& v){return v.asString()==sea;});
}
int capacity(const State& s,const V& line) {
    const auto& cap=line.require("maximum_ipp_loss");
    if (cap.isNull()) return option(s,"arctic").asString()=="uncapped"?std::numeric_limits<int>::max():0;
    return cap.asInt()-get(s,"convoy_loss:"+line.require("id").asString());
}
bool open(const State& s,const V& line,NationId attacker) {
    const auto n=nation(s,beneficiary(line));
    if (!active(s,n) || !s.nations.at(attacker).atWarWith.contains(n) || capacity(s,line)<=0) return false;
    for (const auto& end:line.require("endpoints").asArray())
        if (end.require("kind").asString()=="land") {
            const auto holder=owner(s,end.require("node_id").asString());
            if (holder && s.nations.at(n).atWarWith.contains(*holder)) return false;
        }
    return true;
}

bool submarine(const State& s,const UnitState& u) { return unitClass(s,u,knownUnitClasses(s).submarine); }
bool cruiser(const State& s,const UnitState& u) { return u.type==knownUnitTypes(s).battlecruiser; }
bool defends(const State& s,NationId n,const A& lines) {
    const auto& side=s.nations.at(n).alliance;
    if (!side) return false;
    for (const auto& line:lines)
        if (s.nations.at(nation(s,beneficiary(convoy(s,line.asString())))).alliance==side) return true;
    return false;
}

bool specialPatrol(const State& s,const UnitState& u) {
    return onPatrol(s,u,true) && (nationName(s,u.owner)!="usa" || income(s,"usa")>=35);
}
bool canRaid(const State& s,const UnitState& u) {
    if (escorting(u) || submerged(u) || u.commitments.contains(mark::naval_combat)) return false;
    const auto& types=knownUnitTypes(s);
    return submarine(s,u) || cruiser(s,u) ||
           (onPatrol(s,u) && (u.type==types.seaplane || u.type==types.tactical_bomber || u.type==types.medium_bomber));
}
void declarations(const State& s,const UnitState& u,std::vector<Action>& out) {
    const auto& here=zoneName(s,u.zone);
    const auto& actor=nationName(s,u.owner);
    std::vector<Id> eligible;
    for (const auto& r:routes(s)) {
        if (!crosses(r,here) || !open(s,r,u.owner)) continue;
        if (onPatrol(s,u)) {
            const auto& side=s.nations.at(nation(s,beneficiary(r))).alliance;
            bool covered=false;
            for (const auto& [id,v]:s.units)
                if (v.zone==u.zone && specialPatrol(s,v) && s.nations.at(v.owner).alliance==side) covered=true;
            if (covered) continue;
        }
        eligible.push_back(r.require("id").asString());
    }
    // At P50 a raider can attack only the American line to avoid British ASW.
    for (unsigned subset=1;subset<(1u<<eligible.size());++subset) {
        A lines;
        for (size_t i=0;i<eligible.size();++i)
            if (subset & (1u<<i)) lines.emplace_back(eligible[i]);
        out.push_back(choice(s,actor,"convoy_raid",{{"unit",u.id},{"sea",here},{"lines",lines}}));
    }
}

void finishDefense(State& s,O data) {
    auto shots=data.at("hits").asArray();
    while (!shots.empty()) {
        auto targets=shots.front().asArray();
        shots.erase(shots.begin());
        std::vector<Action> options;
        for (const auto& v:targets) {
            const auto& id=v.asString();
            if (s.units.contains(id))
                options.push_back(choice(s,slot(s),"raid_casualty",{{"unit",id},{"sea",data.at("sea")}}));
        }
        if (options.empty()) continue;
        if (options.size()==1) {
            removePoliticalUnits(s,{field(options.front(),"unit")});
            continue;
        }
        data["hits"]=std::move(shots);
        offer(s,slot(s),"raid_losses",std::move(options),std::move(data));
        return;
    }
}

void defensiveRolls(State& s,const O& data) {
    const auto& shots=data.at("shots").asArray();
    if (!shots.empty())
        roll(s,slot(s),"convoy_defense",static_cast<int>(shots.size()),12,{{"sea",data.at("sea")},{"shots",shots}});
}

void pay(State& s,const Id& line,int loss) {
    auto& cash=s.nations.at(nation(s,beneficiary(convoy(s,line)))).treasury.value();
    if (loss<1 || loss>cash || loss>capacity(s,convoy(s,line))) throw std::runtime_error("Invalid convoy loss");
    cash-=loss;
    increment(s,"convoy_loss:"+line,loss);
}

void assignLosses(State& s,O data) {
    auto pending=data.at("pending").asArray();
    while (!pending.empty()) {
        const auto& task=pending.front();
        const int amount=task.require("loss").asInt();
        std::map<Id,int> limits;
        if (amount>0) for (const auto& v:task.require("lines").asArray()) {
            const auto& r=convoy(s,v.asString());
            const int cash=s.nations.at(nation(s,beneficiary(r))).treasury.value_or(0);
            if (const int limit=std::min({cash,capacity(s,r),amount});limit>0) limits[v.asString()]=limit;
        }
        if (limits.size()<=1) {
            if (!limits.empty()) pay(s,limits.begin()->first,limits.begin()->second);
            pending.erase(pending.begin());
            continue;
        }
        std::vector<Action> options;
        for (const auto& [id,limit]:limits)
            for (int take=1;take<=limit;++take)
                options.push_back(choice(s,slot(s),"allocate_convoy_loss",{{"line",id},{"loss",num(take)},
                    {"remaining",num(amount)},{"sea",data.at("sea")},{"unit",task.require("unit")}}));
        data["pending"]=std::move(pending);
        offer(s,slot(s),"convoy_allocation",std::move(options),std::move(data));
        return;
    }
    defensiveRolls(s,data);
}

// Freeze the wolfpack, targets and die modifiers before any casualty. One D6
// pair per raider, one ASW shot per submarine, one shot per escort (RCL-050).
void resolveRaids(State& s,const Id& sea) {
    const auto z=zone(s,sea);
    const auto& tech=knownTechnologies(s);
    O orders;
    int subs=0;
    std::vector<Id> completed;
    for (const auto& [key,order]:s.world) if (key.starts_with("raid_order:") && order.require("sea").asString()==sea) {
        completed.push_back(key);
        const auto& id=order.require("unit").asString();
        if (!s.units.contains(id)) continue;
        const auto& u=s.units.at(id);
        if (u.zone!=z || submerged(u)) continue;
        A lines;
        for (const auto& v:order.require("lines").asArray())
            if (open(s,convoy(s,v.asString()),u.owner)) lines.emplace_back(v);
        if (lines.empty()) continue;
        orders[id]=lines;
        if (submarine(s,u)) ++subs;
    }
    for (const auto& key:completed) s.world.erase(key);
    A rolls,shots;
    std::map<Id,A> escorts;
    for (const auto& [id,targets]:orders) {
        const auto& lines=targets.asArray();
        const auto& u=s.units.at(id);
        const bool sub=submarine(s,u);
        int attack=u.type==knownUnitTypes(s).advanced_submarine ? 4 :
                    (cruiser(s,u) || unitTypeName(s,u.type)=="submarine") ? 2 : 1;
        attack+=hasTechnology(s,u.owner,tech.radar);
        attack+=sub && subs>1 && technology(s,u.owner,"advanced_submarines");
        bool radar=false,asw=false,range=false;
        for (const auto& v:lines) {
            const auto n=nation(s,beneficiary(convoy(s,v.asString())));
            asw|=hasTechnology(s,n,tech.anti_submarine_warfare);
            range|=hasTechnology(s,n,tech.long_range_aircraft);
            radar|=hasTechnology(s,n,tech.radar);
        }
        int defense=radar+asw+range;
        if (sub && asw) shots.emplace_back(O{{"target",num(2)},{"units",A{V(id)}}});
        for (const auto& [other,piece]:s.units) {
            if (piece.zone!=z || !defends(s,piece.owner,lines)) continue;
            if (escorting(piece)) {
                ++defense;
                if (!cruiser(s,u)) escorts[other].emplace_back(id);
            }
            if (specialPatrol(s,piece)) defense+=2;
        }
        rolls.emplace_back(O{{"unit",id},{"attack",num(attack)},{"defense",num(defense)},{"lines",lines}});
        s.units.at(id).commitments.insert(mark::combat_move);
        s.world["raid:"+id]=sea;
        s.world["raided:"+id]=num(1);
    }
    for (const auto& [id,targets]:escorts) {
        const auto& u=s.units.at(id);
        const auto target=catalogStats(s,u.type,u.damage,u.owner,u.zone).defense.value_or(0);
        if (target) shots.emplace_back(O{{"escort",id},{"target",num(target)},{"units",targets}});
    }
    if (!rolls.empty()) roll(s,slot(s),"convoy",static_cast<int>(rolls.size()*2),6,
                             {{"sea",sea},{"raids",rolls},{"shots",shots}});
}

bool standardCombatant(const State& s,const UnitState& u) {
    return !u.turnFlags.value(mark::placed_this_turn) && !u.turnFlags.value(mark::repairing) &&
        !u.commitments.contains(mark::repair) && !u.gameFlags.value(mark::skeleton_crew) &&
        !u.gameFlags.contains(mark::skeleton_crew_until_own_turn) && !u.carriedBy &&
        !u.commitments.contains(mark::naval_combat) && !u.commitments.contains(mark::shore_bombardment) &&
        !u.turnFlags.value(mark::naval_combat_unloaded) && !waitingOnScreening(s,u.id) && !boundToBattle(s,u.id);
}
} // namespace

// The narrower table choice still allows staging a landing, supplying a
// landing deck, shore support, escorts and raids (RB §§9.3–9.4, RCL-115).
bool supportsCombat(const State& s,const UnitState& u,ZoneId to) {
    const auto& c=knownUnitClasses(s);
    const auto& ship=s.definition->catalog->unit(u.type);
    if (jointSea(s,to) || usMonroeTarget(s,u.owner,to)) return true;
    if (unitClass(s,u,c.carrier) &&
        (option(s,"naval_purpose").asString()!="committed" || canRecoverAttacker(s,u,to))) return true;
    if (unitClass(s,u,c.surface_ship) && side(s,u.owner,"axis") && major(s,u.owner) &&
        !war(s,nationName(s,u.owner),"usa") && monroeSea(s,to)) return true;
    if (unitClass(s,u,c.naval_transport) || (isNation(s,u.owner,"japan") && u.type==knownUnitTypes(s).destroyer) ||
        ship.states.at(u.damage).bombardment)
        for (auto land:mapNeighbors(s,to)) {
            if (!s.territories.contains(land) || !mayLand(s,to,land)) continue;
            const auto owner=s.territories.at(land).possessor;
            if (owner && (s.nations.at(u.owner).atWarWith.contains(*owner) ||
                mayDeclareWar(s,u.owner,*owner,DeclarationMode::LandAttack).allowed || limitedAttack(s,u.owner,land))) return true;
        }
    for (const auto& line:routes(s)) {
        if (!crosses(line,zoneName(s,to))) continue;
        if (canRaid(s,u) && open(s,line,u.owner)) return true;
        const auto n=nation(s,beneficiary(line));
        if (unitClass(s,u,c.surface_warship) && s.nations.at(u.owner).alliance &&
            side(s,n,*s.nations.at(u.owner).alliance)) {
            auto arrived=u;
            arrived.zone=to;
            if (mayEscort(s,arrived)) return true;
        }
    }
    return false;
}

bool mayEscort(const State& s,const UnitState& u) {
    if (!unitClass(s,u,knownUnitClasses(s).surface_warship) || u.gameFlags.value(mark::raider) ||
        u.gameFlags.value(mark::naval_raider)) return false;
    if (!u.cargo.empty() && !unitClass(s,u,knownUnitClasses(s).carrier)) return false;
    if (nationName(s,u.owner)!="usa" || income(s,"usa")>=63) return true;
    if (income(s,"usa")<35 || !monroeSea(s,u.zone) || !zoneName(s,u.zone).starts_with("sea_a")) return false;
    for (const auto& r:routes(s))
        if (crosses(r,zoneName(s,u.zone)) && side(s,nation(s,beneficiary(r)),"allies")) return true;
    return false;
}

bool rangingRaids(const State& s) {
    auto it=s.world.lower_bound("raid_order:");
    return it!=s.world.end() && it->first.starts_with("raid_order:");
}

void commerceActions(const State& s,std::vector<Action>& out) {
    if (s.flags.value(mark::immediate_naval_battles) || s.flags.value(mark::immediate_land_battles) ||
        s.flags.value(mark::strategic_naval_movement_in_progress)) return;
    for (const auto& [id,b]:s.battles)
        if (!in(b.stage,{"naval_declared","air_declared","awaiting_combat_rules","amphibious_declared"})) return;
    const bool declaring=s.clock.phase==Phase::CombatMovement;
    if (declaring) {
        for (const auto& [battle,b]:s.battles) {
            if (b.stage!="naval_declared" || !movementController(s,b.attacker) ||
                !b.data.find("context") || !in(b.data.require("context").asString(),{"standard","screening"}) ||
                b.data.find("port_evacuation")) continue;
            bool available=false,joined=false,other=false;
            for (const auto& [unit,u]:s.units) {
                if (u.zone!=b.zone || !s.nations.at(b.attacker).atWarWith.contains(u.owner)) continue;
                bool included=std::find(b.defenders.begin(),b.defenders.end(),unit)!=b.defenders.end();
                if (escorting(u)) {available=true;joined|=included;}
                else if (included && !u.carriedBy) other=true;
            }
            if (available && (!joined || other))
                out.push_back(choice(s,nationName(s,b.attacker),joined?"ignore_escorts":"engage_escorts",
                    {{"battle",battle},{"sea",zoneName(s,b.zone)}}));
        }
    }
    if (s.clock.phase==Phase::Combat && rangingRaids(s)) {
        std::set<Id> zones;
        for (const auto& [key,order]:s.world)
            if (key.starts_with("raid_order:")) zones.insert(order.require("sea").asString());
        for (const auto& sea:zones) out.push_back(choice(s,slot(s),"resolve_convoy",{{"sea",sea}}));
    }
    for (const auto& [id,u]:s.units) {
        if (!movementController(s,u.owner) || s.territories.contains(u.zone)) continue;
        const auto& who=nationName(s,u.owner);
        if (escorting(u)) {
            if (!boundToBattle(s,id))
                out.push_back(choice(s,who,"end_escort",{{"unit",id}}));
            continue;
        }
        if (!declaring || s.world.contains("escort_move:"+id)) continue;
        if (raidCommitted(s,u)) {
            out.push_back(choice(s,who,"cancel_convoy_raid",{{"unit",id}}));
            continue;
        }
        if (!standardCombatant(s,u)) continue;
        if (mayEscort(s,u)) out.push_back(choice(s,who,"escort",{{"unit",id}}));
        if (canRaid(s,u)) declarations(s,u,out);
    }
    std::erase_if(out,[&](const Action& a){
        if (a.kind!="naval_patrol_attack" && a.kind!="naval_declare_assault" && a.kind!="naval_load") return false;
        const auto* id=a.parameters.find(a.kind=="naval_patrol_attack"?"unit":"transport");
        if (!id || !s.units.contains(id->asString())) return false;
        const auto& u=s.units.at(id->asString());
        return raidCommitted(s,u) || escorting(u) || s.world.contains("escort_move:"+u.id);
    });
}

void assignEscort(State& s,const Id& ship) {
    auto& u=s.units.at(ship);
    if (!mayEscort(s,u)) throw std::runtime_error("Cannot escort here");
    u.gameFlags[mark::escort]=1;
    u.commitments.insert(mark::combat_move);
    u.movementRemaining=0;
    s.world["escort_move:"+u.id]=num(1);
}

bool commerceAction(State& s,const Action& a) {
    if (a.kind=="world_engage_escorts" || a.kind=="world_ignore_escorts") {
        auto& b=s.battles.at(field(a,"battle"));
        const auto wasEscort=[&](const Id& id) {
            const auto& u=s.units.at(id);
            return escorting(u) || (u.carriedBy && escorting(s.units.at(*u.carriedBy)));
        };
        std::erase_if(b.defenders,wasEscort);
        if (a.kind=="world_engage_escorts") {
            for (const auto& [id,u]:s.units)
                if (u.zone==b.zone && s.nations.at(b.attacker).atWarWith.contains(u.owner) && wasEscort(id))
                    b.defenders.push_back(id);
        }
        b.defender=s.units.at(b.defenders.front()).owner;
    } else if (a.kind=="world_escort") {
        assignEscort(s,field(a,"unit"));
    } else if (a.kind=="world_end_escort") {
        auto& u=s.units.at(field(a,"unit"));
        u.gameFlags.erase(mark::escort);
        u.gameFlags.erase(mark::naval_escort);
    } else if (a.kind=="world_convoy_raid") {
        auto& u=s.units.at(field(a,"unit"));
        s.world["raid_order:"+u.id]=a.parameters;
    } else if (a.kind=="world_cancel_convoy_raid") {
        s.world.erase("raid_order:"+field(a,"unit"));
    } else if (a.kind=="world_resolve_convoy") {
        resolveRaids(s,field(a,"sea"));
    } else if (a.kind=="world_allocate_convoy_loss") {
        auto data=release(s,a).asObject();
        auto pending=data.at("pending").asArray();
        auto item=pending.front().asObject();
        const int take=a.parameters.require("loss").asInt();
        pay(s,field(a,"line"),take);
        item["loss"]=num(item.at("loss").asInt()-take);
        pending.front()=V(std::move(item));
        data["pending"]=std::move(pending);
        assignLosses(s,std::move(data));
    } else if (a.kind=="world_raid_casualty") {
        auto data=release(s,a).asObject();
        removePoliticalUnits(s,{field(a,"unit")});
        finishDefense(s,std::move(data));
    } else return false;
    return true;
}

bool commerceRoll(State& s,const Id& name,const V& data,const std::vector<int>& faces) {
    if (name=="convoy") {
        A pending;
        size_t i=0;
        for (const auto& row:data.require("raids").asArray()) {
            const int difference=faces.at(i)+row.require("attack").asInt()-faces.at(i+1)-row.require("defense").asInt();
            pending.emplace_back(O{{"unit",row.require("unit")},{"lines",row.require("lines")},{"loss",num(difference)}});
            i+=2;
        }
        assignLosses(s,{{"sea",data.require("sea")},{"pending",pending},{"shots",data.require("shots")}});
    } else if (name=="convoy_defense") {
        A hits;
        size_t i=0;
        for (const auto& shot:data.require("shots").asArray())
            if (faces.at(i++)<=shot.require("target").asInt()) hits.push_back(shot.require("units"));
        finishDefense(s,{{"sea",data.require("sea")},{"hits",hits}});
    } else return false;
    return true;
}

void clearRaids(State& s) {
    std::erase_if(s.world,[](const auto& entry) {
        const auto& k=entry.first;
        return k.starts_with("convoy_loss:") || k.starts_with("raided:") || k.starts_with("escort_move:");
    });
}

void updateRaiders(State& s) {
    std::erase_if(s.world,[&](const auto& entry) {
        if (!entry.first.starts_with("raid:")) return false;
        const auto it=s.units.find(entry.first.substr(5));
        return it==s.units.end() || movementController(s,it->second.owner) || zoneName(s,it->second.zone)!=entry.second.asString();
    });
}
} // namespace game::campaign::world
