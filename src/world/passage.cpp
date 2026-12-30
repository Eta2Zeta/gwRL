#include "internal.hpp"
#include "game/air.hpp"
#include "game/naval.hpp"

namespace game::campaign::world {
namespace {
const V* crossing(const State& s,ZoneId from,ZoneId to) {
    const auto* edge=mapEdge(s,from,to);
    const auto* names=edge?edge->find("passage_ids"):nullptr;
    if (!names || names->asArray().empty()) return nullptr;
    for (const auto& p:s.definition->geography.require("passages").asArray())
        if (p.require("id").asString()==names->asArray().front().asString()) return &p;
    throw std::runtime_error("Passage on edge missing from map");
}

NationId controller(const State& s,NationId n) {
    const auto sponsor=s.nations.at(n).controllerNation;
    return sponsor.value_or(n);
}
bool hostile(const State& s,NationId a,NationId b) {
    return s.nations.at(a).atWarWith.contains(b);
}
bool permit(const State& s,NationId n,NationId holder,const Id& passage) {
    if (n==holder) return true;
    if (isNation(s,n,"germany") && isNation(s,holder,"ussr") && treaty(s,"molotov") &&
        passage=="canal_baltic_white_sea") return true;
    const auto grantor=controller(s,holder);
    if (hostile(s,n,holder) || hostile(s,n,grantor)) return false;
    return n==grantor || politicallyFriendly(s,n,holder) ||
           get(s,"transit:"+passage+":"+nationName(s,grantor)+":"+nationName(s,n));
}

bool straitClosed(const State& s,NationId n,const V& p) {
    const auto holder=owner(s,p.require("controlling_land_ids").asArray().front().asString());
    if (!holder || n==*holder) return false;
    if (hostile(s,n,*holder)) return true;
    if (p.require("id").asString()!="strait_danish") return false;
    const auto& who=nationName(s,n);
    if (commonwealth(who) || in(who,{"france","free_france","usa"}))
        return !side(s,controller(s,*holder),"allies");
    return false;
}

bool balticOpen(const State& s,NationId n,bool supply) {
    for (const auto& z:{"land_usr_leningrad","land_usr_karelia"}) {
        auto holder=owner(s,z);
        if (!holder || (!supply && !heldSinceTurnStart(s,*holder,zone(s,z),false)) ||
            !permit(s,n,*holder,"canal_baltic_white_sea")) return false;
    }
    return true;
}

bool touches(const A& values,const Id& x) {
    return std::any_of(values.begin(),values.end(),[&](const V& v){return v.asString()==x;});
}
bool opposite(const A& values,const Id& a,const Id& b) {
    return a!=b && touches(values,a) && touches(values,b);
}
} // namespace

bool guardsCrossing(const State& s,const FacilityState& f,const V& link) {
    if (f.damage || f.type!=knownFacilityTypes(s).coastal_artillery ||
        !touches(link.require("land_ids").asArray(),zoneName(s,f.zone))) return false;
    if (protectedZone(s,f.zone)) return true;
    for (const auto& [flag,value]:f.flags)
        if (value && flag.base()==mark::border)
            return touches(link.require("blocking_sea_ids").asArray(),Id(flag.argument()));
    return true;
}
namespace {
int usedShots(const State& s,const FacilityState& f) {
    return f.flags.value(mark::coastal_fire_turn)==static_cast<int>(s.clock.playerTurnSerial+1)?
        f.flags.value(mark::coastal_shots_used):0;
}
void finishTransit(State& s,const V& context) {
    const auto& task=context.require("task").asString();
    if (task=="route" || task=="sortie") resumeTransit(s,context.require("plan").asString(),task=="sortie");
    if (task=="port") {
        const auto& id=context.require("unit").asString();
        if (s.units.contains(id)) enterPort(s,id,context.require("facility").asString(),context.require("unload").asBool());
    }
    // A scramble resumes in the existing naval_scrambling battle stage.
}

void shoot(State& s,O context) {
    auto batteries=context.at("batteries").asArray();
    while (!batteries.empty()) {
        auto battery=batteries.front();
        batteries.erase(batteries.begin());
        const auto& holder=battery.require("nation").asString();
        const auto& facility=battery.require("facility").asString();
        const auto& ships=battery.require("ships").asArray();
        if (facility.empty()) {
            context["batteries"]=std::move(batteries);
            context["targets"]=ships;
            roll(s,holder,"force_strait",static_cast<int>(ships.size()),12,std::move(context));
            return;
        }
        if (!s.facilities.contains(facility) || usedShots(s,s.facilities.at(facility))>=3) continue;
        std::vector<Action> choices;
        for (const auto& ship:ships) if (s.units.contains(ship.asString()))
            choices.push_back(choice(s,holder,"coastal_fire",{{"unit",ship},{"facility",facility},
                {"shots_left",num(3-usedShots(s,s.facilities.at(facility)))}}));
        if (choices.empty()) continue;
        choices.push_back(choice(s,holder,"hold_fire",{{"facility",facility}}));
        context["batteries"]=std::move(batteries);
        context["battery"]=battery;
        offer(s,holder,"coastal_crossing",std::move(choices),std::move(context));
        return;
    }
    finishTransit(s,V(std::move(context)));
}

void damageShip(State& s,const Id& id) {
    if (!s.units.contains(id)) return;
    auto& u=s.units.at(id);
    if (u.damage+1>=s.definition->catalog->unit(u.type).maxHits) {
        removePoliticalUnits(s,{id});
        return;
    }
    ++u.damage;
    u.movementRemaining=std::max(0,u.movementRemaining.value_or(0)-1);
    u.movementAllowance=std::max(0,u.movementAllowance.value_or(0)-1);
}

void requestChoices(const State& s,const Id& route,NationId holder,NationId user,std::vector<Action>& out) {
    const auto grantor=controller(s,holder);
    if (!s.nations.at(grantor).player || grantor==user || hostile(s,holder,user) || hostile(s,grantor,user)) return;
    const auto& who=nationName(s,user);
    const auto& approver=nationName(s,grantor);
    const auto key="transit:"+route+":"+approver+":"+who;
    if (!get(s,key) && (route=="route_northern_sea" || !permit(s,user,holder,route)) && !done(s,key)) {
        out.push_back(choice(s,who,"request_passage",{{"passage",route},{"from",approver}}));
    }
}

void axisWar(State& s,NationId n) {
    if (side(s,n,"axis") && major(s,n) && active(s,n) && active(s,"usa") && mayDeclareWar(s,n,nation(s,"usa")).allowed) {
        declareWar(s,n,nation(s,"usa"),DeclarationMode::MajorPowerDeclaration);
        s.world["monroe:"+nationName(s,n)]=num(round(s));
    }
}
} // namespace

bool closedStrait(const State& s,NationId n,ZoneId a,ZoneId b) {
    const auto* p=crossing(s,a,b);
    return p && p->require("kind").asString()=="strait" && straitClosed(s,n,*p);
}

bool mayPass(const State& s,NationId n,ZoneId a,ZoneId b,const UnitState* u,bool strategic,
             std::optional<NationId> recipient) {
    const auto* p=crossing(s,a,b);
    if (!p) return true;
    const auto& id=p->require("id").asString();
    const auto z=zone(s,p->require("controlling_land_ids").asArray().front().asString());
    auto holder=s.territories.at(z).possessor;
    if (!holder) return false;
    if (p->require("kind").asString()=="strait") {
        if (u && !strategic && unitClass(s,*u,knownUnitClasses(s).submarine)) return true;
        if (id=="strait_danish" && isNeutral(s,*holder) && u &&
            option(s,"danish").asString()=="warships" && in(nationName(s,n),{"germany","ussr"}) &&
            !unitClass(s,*u,knownUnitClasses(s).surface_warship)) return false;
        if (!straitClosed(s,n,*p)) return true;
        return u && !strategic && s.clock.phase==Phase::CombatMovement &&
               (hostile(s,n,*holder) || mayDeclareWar(s,n,*holder).allowed);
    }
    if (u && !heldSinceTurnStart(s,*holder,z,false)) return false;
    if (hostile(s,n,*holder)) return false;
    if (id=="canal_panama" || id=="canal_suez") return true;
    if (id=="canal_turkish_straits" && isNeutral(s,*holder)) {
        if (u && (unitClass(s,*u,knownUnitClasses(s).carrier) || u->type==knownUnitTypes(s).battleship ||
                  u->type==knownUnitTypes(s).heavy_battleship)) return false;
        if (!u && isNation(s,n,"ussr") && isNation(s,recipient,"spanish_republicans")) return true;
        return !atWarWithMajor(s,n);
    }
    return permit(s,n,*holder,id);
}

bool mayFlyOver(const State& s,NationId n,ZoneId from,ZoneId to) {
    const auto* p=crossing(s,from,to);
    if (!p || p->require("kind").asString()!="canal" || s.territories.contains(from)) return true;
    for (const auto& l:p->require("controlling_land_ids").asArray()) {
        const auto z=zone(s,l.asString());
        const auto holder=s.territories.at(z).possessor;
        if (!holder || !hostile(s,n,*holder)) continue;
        for (const auto& [id,u]:s.units)
            if (u.zone==z && hostile(s,n,u.owner) && unitClass(s,u,knownUnitClasses(s).fighter)) return false;
    }
    return true;
}

bool balticDelivery(const State& s,NationId n) { return balticOpen(s,n,true); }

bool mayLand(const State& s,ZoneId sea,ZoneId land) {
    const auto* e=mapEdge(s,sea,land);
    return e && (!e->find("amphibious_assault_allowed") || e->require("amphibious_assault_allowed").asBool());
}

bool specialSailing(const State& s,const UnitState& u,ZoneId to) {
    if ((s.clock.phase!=Phase::CombatMovement && s.clock.phase!=Phase::NonCombatMovement) ||
        !movementController(s,u.owner) || !unitClass(s,u,knownUnitClasses(s).naval) ||
        s.territories.contains(u.zone) || u.turnOrigin!=u.zone || !u.route.empty() ||
        !u.movementRemaining.value_or(0) || u.commitments.contains(mark::combat_move) ||
        u.commitments.contains(mark::naval_combat) || u.commitments.contains(mark::repair) ||
        u.turnFlags.value(mark::placed_this_turn) || u.turnFlags.value(mark::repairing) ||
        u.gameFlags.value(mark::skeleton_crew) || u.gameFlags.contains(mark::skeleton_crew_until_own_turn) ||
        boundToBattle(s,u.id) || raidCommitted(s,u) || escorting(u) || submerged(u) ||
        !chineseMovementAllowed(s,u.owner,to) || !canEnter(s,u.owner,to,s.clock.phase==Phase::CombatMovement))
        return false;
    const auto& from=zoneName(s,u.zone);
    const auto& dest=zoneName(s,to);
    const auto& actor=nationName(s,u.owner);
    if (s.clock.phase==Phase::NonCombatMovement)
        for (const auto& [id,v]:s.units)
            if (v.zone==to && !v.carriedBy && ((!submerged(v) && !unitClass(s,u,knownUnitClasses(s).submarine) &&
                hostile(s,u.owner,v.owner) && unitClass(s,v,knownUnitClasses(s).surface_warship) && !escorting(v)) ||
                (!hostile(s,u.owner,v.owner) && (mayDeclareWar(s,v.owner,u.owner).allowed ||
                 mayDeclareWar(s,u.owner,v.owner).allowed)))) return false;
    if (!usShipMove(s,u,to,false)) return false;
    if (s.clock.phase==Phase::CombatMovement && option(s,"naval_purpose").asString()=="restricted" &&
        !supportsCombat(s,u,to) && std::none_of(s.units.begin(),s.units.end(),[&](const auto& item) {
            const auto& other=item.second;
            return other.zone==to && !other.carriedBy && !submerged(other) &&
                (hostile(s,u.owner,other.owner) || mayDeclareWar(s,u.owner,other.owner).allowed ||
                 mayDeclareWar(s,other.owner,u.owner).allowed);
        })) return false;
    if (unitClass(s,u,knownUnitClasses(s).carrier)) {
        auto probe=s.clone();
        probe.units.at(u.id).zone=to;
        probe.units.at(u.id).movementRemaining=0;
        for (const auto& id:u.cargo) probe.units.at(id).zone=to;
        if (!airLandingPlanAvailable(probe)) return false;
    }
    for (const auto& cargo:u.cargo)
        if (s.units.at(cargo).type==knownUnitTypes(s).militia &&
            !militiaCanLandFrom(s,{u.id},{to})) return false;
    if ((from=="sea_a9" && dest=="sea_p1") || (from=="sea_p1" && dest=="sea_a9"))
        return !done(s,"north:"+slot(s)) && (actor=="ussr" || (!war(s,"ussr",actor) &&
               (get(s,"transit:route_northern_sea:ussr:"+actor) || (actor=="germany" && treaty(s,"molotov")))));
    return ((from=="sea_a9" && dest=="sea_a14") || (from=="sea_a14" && dest=="sea_a9")) &&
        s.clock.phase==Phase::NonCombatMovement && unitClass(s,u,knownUnitClasses(s).submarine) &&
        !done(s,"baltic:"+slot(s)) && balticOpen(s,u.owner,false);
}

void passageActions(const State& s,std::vector<Action>& out,bool interrupts) {
    if (s.flags.value(mark::immediate_naval_battles) || s.flags.value(mark::immediate_land_battles) ||
        s.flags.value(mark::strategic_naval_movement_in_progress)) return;
    if (interrupts) {
        for (const auto& [key,v]:s.world) if (key.starts_with("transit:")) {
            const auto middle=key.find(':',8),last=key.rfind(':');
            if (middle==Id::npos || middle==last) continue;
            const auto grantor=key.substr(middle+1,last-middle-1);
            if (!active(s,grantor)) continue;
            out.push_back(choice(s,grantor,"revoke_passage",{{"passage",key.substr(8,middle-8)},{"user",key.substr(last+1)}}));
        }
        return;
    }
    if (!s.battles.empty()) {
        for (const auto& [id,b]:s.battles)
            if (!in(b.stage,{"naval_declared","air_declared","awaiting_combat_rules","amphibious_declared"})) return;
    }
    const auto n=s.currentNation();
    if (s.clock.phase==Phase::Production && active(s,n) && major(s,n)) {
        for (const auto& p:s.definition->geography.require("passages").asArray()) {
            const auto& id=p.require("id").asString();
            if (!in(id,{"canal_baltic_white_sea","canal_kaiser_wilhelm","canal_st_lawrence","canal_turkish_straits"}))
                continue;
            NumberSet<NationId> asked;
            for (const auto& control:p.require("controlling_land_ids").asArray()) {
                const auto holder=owner(s,control.asString());
                if (holder && !isNeutral(s,*holder) && !asked.contains(controller(s,*holder))) {
                    asked.insert(controller(s,*holder));
                    requestChoices(s,id,*holder,n,out);
                }
            }
        }
        if (active(s,"ussr")) requestChoices(s,"route_northern_sea",nation(s,"ussr"),n,out);
    }
    if (s.clock.phase!=Phase::CombatMovement && s.clock.phase!=Phase::NonCombatMovement) return;
    for (const auto& [id,u]:s.units) {
        if (!unitClass(s,u,knownUnitClasses(s).naval) || !movementController(s,u.owner)) continue;
        for (const auto& route:s.definition->geography.require("exceptional_routes").asArray()) {
            if (route.require("kind").asString()!="naval_special_transit") continue;
            const auto& ends=route.require("endpoint_ids").asArray();
            if (!touches(ends,zoneName(s,u.zone))) continue;
            const auto dest=zone(s,ends[ends[0].asString()==zoneName(s,u.zone)?1:0].asString());
            if (specialSailing(s,u,dest)) out.push_back(choice(s,nationName(s,u.owner),"special_sailing",
                {{"unit",id},{"passage",route.require("id")},{"destination",zoneName(s,dest)}}));
        }
    }
}

void closePassages(State& s,ZoneId z) {
    for (const auto& p:s.definition->geography.require("passages").asArray())
        if (touches(p.require("controlling_land_ids").asArray(),zoneName(s,z))) {
            const auto key="transit:"+p.require("id").asString()+":";
            std::erase_if(s.world,[&](const auto& entry){return entry.first.starts_with(key);});
        }
}

namespace {
std::map<Id,NationId> crossingBatteries(const State& s,ZoneId from,ZoneId to,const Id& facility) {
    const auto& a=zoneName(s,from);
    const auto& b=zoneName(s,to);
    std::map<Id,NationId> batteries;
    for (const auto& link:s.definition->geography.require("narrow_crossings").asArray()) {
        bool across=false;
        for (const auto& t:link.require("naval_transit_paths").asArray()) {
            if (facility.empty()) {
                if (const auto* pair=t.find("sea_zone_ids");pair && opposite(pair->asArray(),a,b)) across=true;
            } else if (t.find("facility_id") && t.require("facility_id").asString()==facility &&
                       (t.require("sea_id").asString()==a || t.require("sea_id").asString()==b)) across=true;
        }
        if (!across) continue;
        for (const auto& [id,f]:s.facilities) {
            if (!guardsCrossing(s,f,link) || usedShots(s,f)>=3) continue;
            const auto defender=s.territories.at(f.zone).possessor;
            if (!defender || !s.nations.at(*defender).player) continue;
            batteries.emplace(id,*defender);
        }
    }
    return batteries;
}
}

NumberSet<NationId> coastalDefenders(const State& s,ZoneId from,ZoneId to,const Id& facility) {
    NumberSet<NationId> nations;
    for (const auto& [id,owner]:crossingBatteries(s,from,to,facility)) nations.insert(owner);
    return nations;
}

bool shoreGuns(State& s,const std::vector<Id>& ships,ZoneId from,ZoneId to,const Id& facility,O resume) {
    if (ships.empty()) return false;
    A batteries;
    if (facility.empty()) {
        const auto n=s.units.at(ships.front()).owner;
        if (closedStrait(s,n,from,to)) {
            A surface;
            for (const auto& id:ships)
                if (unitClass(s,s.units.at(id),knownUnitClasses(s).surface_ship)) surface.emplace_back(id);
            if (!surface.empty()) {
                const auto* p=crossing(s,from,to);
                const auto holder=*owner(s,p->require("controlling_land_ids").asArray().front().asString());
                if (!hostile(s,n,holder)) declareWar(s,n,holder,DeclarationMode::MajorPowerDeclaration);
                batteries.emplace_back(O{{"facility",""},{"nation",nationName(s,holder)},{"ships",surface}});
            }
        }
    }
    for (const auto& [id,defender]:crossingBatteries(s,from,to,facility)) {
        A units;
        for (const auto& ship:ships) {
            if (!s.units.contains(ship)) continue;
            const auto& u=s.units.at(ship);
            if (unitClass(s,u,knownUnitClasses(s).surface_ship) && hostile(s,u.owner,defender))
                units.emplace_back(ship);
        }
        if (!units.empty()) batteries.emplace_back(O{{"facility",id},{"nation",nationName(s,defender)},{"ships",units}});
    }
    if (batteries.empty()) return false;
    resume["batteries"]=std::move(batteries);
    shoot(s,std::move(resume));
    return true;
}

bool passageAction(State& s,const Action& a) {
    if (a.kind=="world_request_passage") {
        const auto& from=field(a,"from");
        const auto& id=field(a,"passage");
        const auto key="transit:"+id+":"+from+":"+a.nation;
        used(s,key);
        O p{{"passage",id},{"user",a.nation}};
        offer(s,from,"canal_permission",{choice(s,from,"grant_passage",p),choice(s,from,"deny_passage",p)});
    } else if (a.kind=="world_revoke_passage" || a.kind=="world_grant_passage" || a.kind=="world_deny_passage") {
        if (a.decision) release(s,a);
        const auto key="transit:"+field(a,"passage")+":"+a.nation+":"+field(a,"user");
        if (a.kind=="world_grant_passage") s.world[key]=num(1);
        else s.world.erase(key);
    } else if (a.kind=="world_special_sailing") {
        const bool north=field(a,"passage")=="route_northern_sea";
        startSpecialSailing(s,field(a,"unit"),zone(s,field(a,"destination")));
        used(s,(north?"north:":"baltic:")+slot(s));
    } else if (a.kind=="world_coastal_fire" || a.kind=="world_hold_fire") {
        auto data=release(s,a).asObject();
        if (a.kind=="world_hold_fire") shoot(s,std::move(data));
        else {
            auto battery=data.at("battery").asObject();
            auto targets=battery.at("ships").asArray();
            const auto& ship=field(a,"unit");
            std::erase_if(targets,[&](const auto& id){return id.asString()==ship;});
            battery["ships"]=std::move(targets);
            auto rest=data.at("batteries").asArray();
            rest.insert(rest.begin(),V(std::move(battery)));
            data["batteries"]=std::move(rest);
            data["targets"]=A{V(ship)};
            auto& f=s.facilities.at(field(a,"facility"));
            f.flags[mark::coastal_shots_used]=usedShots(s,f)+1;
            f.flags[mark::coastal_fire_turn]=static_cast<int>(s.clock.playerTurnSerial+1);
            roll(s,a.nation,"coastal_fire",1,12,std::move(data));
        }
    } else return false;
    return true;
}

bool passageRoll(State& s,const Id& kind,const V& context,const std::vector<int>& faces) {
    if (!in(kind,{"force_strait","coastal_fire"})) return false;
    const auto& ships=context.require("targets").asArray();
    for (size_t i=0;i<ships.size();++i)
        if (faces.at(i)<=3) damageShip(s,ships[i].asString());
    shoot(s,context.asObject());
    return true;
}

bool americanLand(const State& s,ZoneId z) {
    if (!s.territories.contains(z)) return false;
    const auto& name=zoneName(s,z);
    const auto& region=s.definition->geography.require("rail_geography").require("memberships").require(name);
    return (region.isString() && in(region.asString(),{"north_america","south_america"})) ||
        name.starts_with("land_can_") || in(name,{"land_panama","land_bermuda","land_greenland",
            "land_usa_aleutian_islands","land_usa_kodiak_island","land_usa_st_lawrence_island","land_usa_attu_and_kiska",
            "land_trinidad","land_bahamas","land_cuba","land_jamaica","land_haiti","land_dominican_republic",
            "land_puerto_rico","land_leeward_islands","land_windward_islands","land_netherlands_antilles",
            "land_galapagos","land_falkland_islands"});
}

bool americanCoast(const State& s,ZoneId z) {
    for (const auto next:mapNeighbors(s,z)) if (americanLand(s,next)) return true;
    return false;
}
bool monroeSea(const State& s,ZoneId z) { return touches(setup(s).require("monroe_seas").asArray(),zoneName(s,z)); }

bool usMonroeTarget(const State& s,NationId n,ZoneId z) {
    if (!isNation(s,n,"usa")) return false;
    if (s.territories.contains(z)) return americanLand(s,z) && side(s,s.territories.at(z).possessor,"comintern");
    if (!americanCoast(s,z)) return false;
    for (const auto& [id,u]:s.units)
        if (u.zone==z && side(s,u.owner,"comintern") && !u.carriedBy && !submerged(u)) return true;
    return false;
}

bool usShipMove(const State& s,const UnitState& u,ZoneId to,bool panama) {
    if (!isNation(s,u.owner,"usa") || income(s,"usa")>=63) return true;
    if (s.clock.phase==Phase::CombatMovement && usMonroeTarget(s,u.owner,to)) return true;
    if (income(s,"usa")<35 || panama) return false;
    if (visibleCoast(s,to,u.owner)) return true;
    if (zoneName(s,to).starts_with("sea_a") && monroeSea(s,to) &&
        unitClass(s,u,knownUnitClasses(s).surface_warship) && s.clock.phase==Phase::CombatMovement &&
        !u.gameFlags.value(mark::raider) && (u.cargo.empty() || unitClass(s,u,knownUnitClasses(s).carrier))) {
        for (const auto& line:s.definition->geography.require("convoy_lines").asArray()) {
            const auto& target=line.require("beneficiary_nation_id").asString();
            if (in(target,{"britain","usa","fec","anzac"}) &&
                touches(line.require("sea_zone_ids").asArray(),zoneName(s,to))) return true;
        }
    }
    return false;
}
void checkAmericanAttack(State& s,NationId attacker,ZoneId z) {
    if (side(s,attacker,"axis") && major(s,attacker) && americanLand(s,z)) axisWar(s,attacker);
}
void monroeEnd(State& s) {
    if (!side(s,s.currentNation(),"axis")) return;
    const auto usa=nation(s,"usa");
    for (const auto& [id,u]:s.units)
        if (u.owner==s.currentNation() && !u.route.empty() && unitClass(s,u,knownUnitClasses(s).surface_ship) &&
            !hostile(s,u.owner,usa) && monroeSea(s,u.zone)) {
            axisWar(s,u.owner);
            return;
        }
}
} // namespace game::campaign::world
