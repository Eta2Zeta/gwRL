#include "game/world_battle.hpp"
#include "internal.hpp"
#include "game/air.hpp"
#include "game/land_combat.hpp"
#include "game/naval.hpp"

namespace game::campaign::world {

bool clash(const State& s,const BattleState& b) { return s.isWorld() && b.data.find(world::battle::borderClash); }
bool secondSequence(const State& s) {
    return slot(s)=="germany" && get(s,"blitzkrieg")==round(s) && get(s,"sequence_two")==round(s);
}
bool barbarossa(const State& s) {
    return slot(s)=="germany" && get(s,"barbarossa")==round(s) &&
        (!secondSequence(s) || option(s,"barbarossa_blitz").asString()=="both");
}
bool africaCorps(const State& s,const Id& unit) { return s.world.contains("dak:"+unit); }
bool maginot(const State& s,const FacilityState& f) {
    return s.isWorld() && f.type==knownFacilityTypes(s).fortification &&
        f.id.starts_with("setup_france_") && zoneName(s,f.zone)=="land_fra_alsace_lorraine" &&
        isNation(s,s.territories.at(f.zone).possessor,"france") &&
        f.flags.value(MarkKey(mark::border,"land_ger_bavaria"));
}

bool germanTargetAllowed(const State& s,ZoneId z,bool bombing) {
    if (slot(s)!="ussr" || get(s,"soviet_limit")!=round(s) ||
        (bombing && option(s,"barbarossa_bombing").asString()=="exclude") ||
        !s.territories.contains(z) || !isNation(s,s.territories.at(z).possessor,"germany")) return true;
    return !s.world.contains("counterattack") || text(s,"counterattack")==zoneName(s,z);
}

bool militiaAttack(const State& s,NationId n,ZoneId z) {
    if (!isNation(s,n,"ussr") || !home(s,n,z)) return false;
    int pairs=0;
    for (const auto& [id,b]:s.battles) {
        if (b.attacker!=n || b.zone!=z || b.stage!="awaiting_combat_rules" || clash(s,b) ||
            b.flags.value(mark::attrition)) continue;
        for (const auto& attacker:b.attackers) {
            const auto& u=s.units.at(attacker);
            if (u.owner==n && unitClass(s,u,knownUnitClasses(s).land) &&
                !unitClass(s,u,knownUnitClasses(s).rocket))
                pairs+=(u.type==knownUnitTypes(s).militia?-1:1);
        }
    }
    return pairs>0;
}

void requireLiberationExit(State& s,NationId attacker,ZoneId z) {
    for (const auto& [id,u]:s.units)
        if (u.owner==attacker && u.zone==z && !u.carriedBy && unitClass(s,u,knownUnitClasses(s).land))
            s.world["liberation:"+id]=zoneName(s,z);
}

namespace {
bool exitOrders(const State& s,std::vector<Action>& out) {
    if (s.clock.phase!=Phase::NonCombatMovement) return false;
    std::set<Id> waiting;
    for (const auto& [key,value]:s.world) if (key.starts_with("liberation:")) {
        const auto id=key.substr(11);
        if (s.units.contains(id)) {
            const auto& u=s.units.at(id);
            if (!u.carriedBy && value.asString()==zoneName(s,u.zone) && !friendlyLand(s,u.owner,u.zone))
                waiting.insert(id);
        }
    }
    if (waiting.empty()) return false;
    out.clear();
    for (const auto& id:waiting) {
        const auto& u=s.units.at(id);
        const auto& actor=nationName(s,u.owner);
        State view=s.clone();
        view.units.at(id).turnFlags[mark::must_withdraw_from_chinese_gift]=1;
        for (auto next:mapNeighbors(s,u.zone)) if (s.territories.contains(next) &&
            validateRoute(view,{id,{u.zone,next},MovementMode::Ordinary,false}).allowed)
            out.push_back(choice(s,actor,"leave_liberated",{{"unit",id},{"zone",zoneName(s,next)}}));
        for (const auto& [ship,v]:s.units)
            if (unitClass(s,v,knownUnitClasses(s).naval_transport) && navalLoadAllowed(view,ship,id))
                out.push_back(choice(s,actor,"board_after_liberation",{{"unit",id},{"transport",ship}}));
    }
    if (out.empty()) for (const auto& id:waiting) {
        const auto& u=s.units.at(id);
        const auto& actor=nationName(s,u.owner);
        if (option(s,"stranded").asString()=="relocate") {
            const auto& distance=s.definition->indexedGeography->hopDistances.at(u.zone.index());
            int nearest=10000;
            for (const auto& [z,t]:s.territories)
                if (friendlyLand(s,u.owner,z) && distance.at(z.index())>0)
                    nearest=std::min(nearest,int(distance.at(z.index())));
            if (nearest!=10000) {
                for (const auto& [z,t]:s.territories)
                    if (friendlyLand(s,u.owner,z) && distance.at(z.index())==nearest)
                        out.push_back(choice(s,actor,"leave_liberated",{{"unit",id},{"zone",zoneName(s,z)}}));
                continue;
            }
        }
        out.push_back(choice(s,actor,"stranded_loss",{{"unit",id}}));
    }
    return true;
}

bool clashZone(const State& s,NationId attacker,ZoneId from,ZoneId to) {
    const auto enemy=s.territories.at(to).possessor;
    if (!enemy || s.territories.at(from).possessor!=attacker || *enemy==attacker ||
        s.nations.at(attacker).atWarWith.contains(*enemy) || !passableLandBorder(s,from,to)) return false;
    const auto& who=nationName(s,attacker);
    const auto& old=zoneName(s,from);
    const auto& next=zoneName(s,to);
    if ((who=="japan" && isNation(s,enemy,"ussr")) || (who=="ussr" && isNation(s,enemy,"japan"))) {
        const auto& russian=who=="ussr"?old:next;
        const auto& manchurian=who=="ussr"?next:old;
        return !treaty(s,"nonaggression") && in(russian,{"land_usr_chita","land_usr_amur","land_usr_primorsky_krai"}) &&
            in(manchurian,{"land_manchuria_northern","land_manchuria_western","land_manchuria_eastern"});
    }
    if (!get(s,"poland_attacked") || (!get(s,"signed:molotov") && option(s,"rhine_clash").asString()=="pact"))
        return false;
    return (who=="germany" && isNation(s,enemy,"france") && old=="land_ger_bavaria" && next=="land_fra_alsace_lorraine") ||
           (who=="france" && isNation(s,enemy,"germany") && old=="land_fra_alsace_lorraine" && next=="land_ger_bavaria");
}

bool standing(const State& s,const UnitState& u) {
    return !u.carriedBy && u.cargo.empty() && u.route.empty() && !u.turnFlags.value(mark::placed_this_turn) &&
           !u.turnFlags.value(mark::repairing) && u.commitments.empty() && !boundToBattle(s,u.id);
}

void borderChoices(const State& s,std::vector<Action>& out) {
    const auto actor=s.currentNation();
    const auto& who=slot(s);
    if (!in(who,{"japan","ussr","germany","france"})) return;
    for (const auto& [id,u]:s.units) {
        if (u.owner!=actor || !s.territories.contains(u.zone) || u.zone!=u.turnOrigin ||
            u.type==knownUnitTypes(s).militia || s.world.contains("clashed:"+id) || !standing(s,u)) continue;
        const auto stats=catalogStats(s,u.type,u.damage,u.owner,u.zone);
        if (!stats.attack || u.type==knownUnitTypes(s).seaplane ||
            unitClass(s,u,knownUnitClasses(s).strategic_bomber) ||
            !(unitClass(s,u,knownUnitClasses(s).land) || isAircraft(s,u))) continue;
        for (auto next:mapNeighbors(s,u.zone)) {
            if (!s.territories.contains(next) || !clashZone(s,actor,u.zone,next)) continue;
            bool opposition=false;
            for (const auto& [other,v]:s.units)
                if (v.zone==next && v.owner==s.territories.at(next).possessor && !v.carriedBy &&
                    (isAircraft(s,v) || unitClass(s,v,knownUnitClasses(s).land))) {
                    opposition=true;
                    break;
                }
            if (opposition) out.push_back(choice(s,who,"border_clash",
                {{"unit",id},{"from",zoneName(s,u.zone)},{"zone",zoneName(s,next)}}));
        }
    }
}

void addClash(State& s,const Action& a) {
    const auto& id=field(a,"unit");
    auto& u=s.units.at(id);
    const auto z=zone(s,field(a,"zone"));
    const auto defender=*s.territories.at(z).possessor;
    const Id key="clash:"+serial(s)+":"+field(a,"zone");
    if (!s.battles.contains(key)) {
        BattleState b;
        b.id=key;
        b.stage="awaiting_combat_rules";
        b.zone=z;
        b.attacker=u.owner;
        b.defender=defender;
        b.data=O{{world::battle::borderClash,true},{"round",num(1)},{"attack_pairs",O{}},{"defense_pairs",O{}},
                 {"air_defence_ready",true},{"origins",O{}},{"grounded",O{}}};
        for (const auto& [other,v]:s.units)
            if (v.owner==defender && v.zone==z && !v.carriedBy && (isAircraft(s,v) || unitClass(s,v,knownUnitClasses(s).land)))
                b.defenders.push_back(other);
        s.battles.emplace(key,std::move(b));
        s.battleOrder.push_back(key);
    }
    auto& b=s.battles.at(key);
    b.attackers.push_back(id);
    auto data=b.data.asObject();
    auto origins=data.at("origins").asObject();
    origins[id]=zoneName(s,u.zone);
    data["origins"]=std::move(origins);
    b.data=std::move(data);
    u.movementRemaining=0;
    u.commitments.insert(mark::combat_move);
    u.commitments.insert(mark::combat);
    s.world["clashed:"+id]=num(1);
}

void demolitions(const State& s,std::vector<Action>& out) {
    const auto n=nation(s,"ussr");
    for (const auto& [id,f]:s.facilities) {
        if (!heldSinceTurnStart(s,n,f.zone,false)) continue;
        bool berthed=false;
        for (const auto& [uid,u]:s.units)
            if (u.gameFlags.argumentAfter(mark::in_port)==id || u.commitments.contains(MarkKey(mark::naval_scramble_origin,id)))
                berthed=true;
        if (!berthed) out.push_back(choice(s,"ussr","scorch_facility",{{"facility",id},{"zone",zoneName(s,f.zone)}}));
    }
    for (const auto& [id,r]:s.rails) if (heldSinceTurnStart(s,n,r.endpointA,false) || heldSinceTurnStart(s,n,r.endpointB,false))
        out.push_back(choice(s,"ussr","scorch_rail",{{"rail",id},{"path",A{zoneName(s,r.endpointA),zoneName(s,r.endpointB)}}}));
}

void scorch(State& s,const Id& id) {
    for (auto it=s.repairs.begin();it!=s.repairs.end();) {
        if (it->second.target==id) it=s.repairs.erase(it);
        else ++it;
    }
    for (auto it=s.construction.begin();it!=s.construction.end();) {
        if (it->second.site==id || it->second.flags.argumentAfter(mark::target)==id ||
            it->second.flags.argumentAfter(mark::lease_repair_target)==id) it=s.construction.erase(it);
        else ++it;
    }
    if (s.facilities.contains(id)) s.facilities.erase(id);
    else s.rails.erase(id);
    enforcePatrolLandingAvailability(s);
}

bool secondOrder(const State& s,const Action& a) {
    if (a.kind=="movement_factory_rail" || a.kind=="world_enter_paris") return true;
    if (a.kind.starts_with("naval_") && !in(a.kind,{"naval_air_attack","naval_port_attack",
        "naval_patrol_attack","naval_begin_battle","naval_progress_battle","naval_finish_battle"})) return false;
    if (a.kind.starts_with("world_") && a.kind!="world_convoy_raid" && a.kind!="world_resolve_convoy" &&
        a.kind!="world_cancel_convoy_raid") return false;
    if (a.nation!="germany" && !a.parameters.find("battle")) return false;
    if (const auto* unit=a.parameters.find("unit");unit && s.units.contains(unit->asString())) {
        const auto& u=s.units.at(unit->asString());
        if (!isNation(s,u.owner,"germany") || unitClass(s,u,knownUnitClasses(s).naval) ||
            s.world.contains("clashed:"+u.id)) return false;
    }
    return !a.kind.starts_with("influence_") && !a.kind.starts_with("warlord_");
}

std::optional<ZoneId> sovietTarget(const State& s,const Action& a) {
    if (slot(s)!="ussr" || get(s,"soviet_limit")!=round(s)) return {};
    const bool bombing=in(a.kind,{"air_bomb","air_rocket_attack","naval_port_attack"});
    if (bombing && option(s,"barbarossa_bombing").asString()=="exclude") return {};
    if (!bombing && !in(a.kind,{"movement_route","land_declare_attrition","air_ground_attack",
            "air_assault","air_carpet_bomb","naval_declare_assault","air_blitz"})) return {};
    const auto& p=a.parameters;
    if (const auto* f=p.find("facility"); f && s.facilities.contains(f->asString())) return s.facilities.at(f->asString()).zone;
    for (const auto key:{"zone","target","destination"}) if (const auto* z=p.find(key); z && z->isString()) {
        if (s.facilities.contains(z->asString())) return s.facilities.at(z->asString()).zone;
        if (const auto found=findZone(s,z->asString()); found && s.territories.contains(*found)) return found;
    }
    if (const auto* path=p.find("path");path && !path->asArray().empty()) return zone(s,path->asArray().back().asString());
    return {};
}
} // namespace

void operationMenu(const State& s,std::vector<Action>& out) {
    if (exitOrders(s,out)) return;
    const auto& who=slot(s);
    if (!active(s,s.currentNation()) || s.flags.value(mark::immediate_naval_battles) ||
        s.flags.value(mark::immediate_land_battles)) return;
    bool underway=false;
    for (const auto& [id,b]:s.battles)
        if (!in(b.stage,{"naval_declared","air_declared","awaiting_combat_rules","amphibious_declared"})) underway=true;
    if (!underway && s.clock.phase==Phase::CombatMovement) {
        if (!secondSequence(s)) borderChoices(s,out);
        if (who=="germany" && date(s)<194107 && !get(s,"blitzkrieg"))
            out.push_back(choice(s,who,"blitzkrieg"));
    }
    if (!underway && who=="germany" && s.clock.phase==Phase::CombatMovement &&
        get(s,"barbarossa_due")==s.completedTurns.at(s.currentNation())+1 && war(s,who,"ussr") &&
        !get(s,"barbarossa_used")) out.push_back(choice(s,who,"barbarossa"));
    if (!underway && s.clock.phase==Phase::NonCombatMovement &&
        get(s,"paris_surrounded")==int(s.clock.playerTurnSerial+1) && text(s,"conqueror_france")==who &&
        owns(s,who,"land_fra_paris")) {
        const auto paris=zone(s,"land_fra_paris");
        for (const auto& [id,u]:s.units)
            if (u.owner==s.currentNation() && !u.carriedBy && unitClass(s,u,knownUnitClasses(s).land) &&
                !u.turnFlags.value(mark::placed_this_turn) && passableLandBorder(s,u.zone,paris))
                out.push_back(choice(s,who,"enter_paris",{{"unit",id},{"zone","land_fra_paris"}}));
    }
    if (!underway && who=="ussr" && s.clock.phase==Phase::Combat && s.battles.empty()) demolitions(s,out);
    std::erase_if(out,[&](const Action& a) {
        if (s.clock.phase!=Phase::PlaceUnits && secondSequence(s) && !secondOrder(s,a)) return true;
        if (who=="germany" && get(s,"blitzkrieg")==round(s) && !secondSequence(s) &&
            s.clock.phase==Phase::NonCombatMovement &&
            (a.kind=="movement_factory_rail" || (a.kind=="movement_route" &&
             field(a,"mode").starts_with("strategic_")))) return true;
        if (const auto* unit=a.parameters.find("unit");unit && unit->isString() &&
            s.world.contains("clashed:"+unit->asString()) && !a.parameters.find("battle")) return true;
        if (const auto* b=a.parameters.find("battle");b && b->isString() && s.battles.contains(b->asString()) &&
            clash(s,s.battles.at(b->asString())) && a.kind.starts_with("air_")) return true;
        const auto z=sovietTarget(s,a);
        return z && !germanTargetAllowed(s,*z);
    });
}

bool operationAction(State& s,const Action& a) {
    if (in(a.kind,{"world_leave_liberated","world_board_after_liberation","world_stranded_loss"})) {
        const auto& id=field(a,"unit");
        auto& u=s.units.at(id);
        s.world.erase("liberation:"+id);
        if (a.kind=="world_stranded_loss") removePoliticalUnits(s,{id});
        else {
            if (a.kind=="world_board_after_liberation") attachCargo(s,field(a,"transport"),id);
            else u.zone=zone(s,field(a,"zone"));
            u.route.push_back(u.zone);
            u.movementRemaining=0;
        }
    } else if (a.kind=="world_enter_paris") {
        auto& u=s.units.at(field(a,"unit"));
        u.zone=zone(s,"land_fra_paris");u.route.push_back(u.zone);u.movementRemaining=0;
    } else if (a.kind=="world_border_clash") addClash(s,a);
    else if (a.kind=="world_scorch_facility") scorch(s,field(a,"facility"));
    else if (a.kind=="world_scorch_rail") scorch(s,field(a,"rail"));
    else if (a.kind=="world_blitzkrieg") s.world["blitzkrieg"]=num(round(s));
    else if (a.kind=="world_barbarossa") {
        s.world["barbarossa"]=num(round(s));
        s.world["barbarossa_used"]=num(1);
        s.world["soviet_limit"]=num(round(s));
        s.world.erase("counterattack");
    } else return false;
    return true;
}

void operationPlayed(State& s,const Action& a) {
    if (auto z=sovietTarget(s,a);z && s.territories.contains(*z) &&
        isNation(s,s.territories.at(*z).possessor,"germany")) s.world["counterattack"]=zoneName(s,*z);
}

bool repeatMovement(State& s) {
    if (slot(s)!="germany" || get(s,"blitzkrieg")!=round(s) || secondSequence(s) ||
        !active(s,"germany")) return false;
    s.world["sequence_two"]=num(round(s));
    for (auto& [id,u]:s.units) {
        if (u.owner!=s.currentNation() || unitClass(s,u,knownUnitClasses(s).naval) ||
            u.turnFlags.value(mark::placed_this_turn) || s.world.contains("clashed:"+id) ||
            u.gameFlags.value(mark::on_map)) continue;
        u.turnOrigin=u.zone;
        u.turnFlags.clear();
        u.commitments.clear();
        u.route.clear();
        u.movementAllowance=catalogStats(s,u.type,u.damage,u.owner,u.zone).movement;
        u.movementRemaining=u.movementAllowance;
    }
    s.nations.at(s.currentNation()).turnFlags.erase(mark::politics_combat_finished);
    return true;
}

void operationsBegin(State& s) {
    if (slot(s)=="france" && atWar(s,"france")) used(s,"france_mobilizing");
}
void afterSequence(State& s) {
    if (slot(s)=="germany" && get(s,"barbarossa_due")==s.completedTurns.at(s.currentNation())+1)
        s.world.erase("barbarossa_due");
}
void operationsEnd(State& s) {
    if (slot(s)=="france" && done(s,"france_mobilizing") && atWar(s,"france")) increment(s,"france_war_turns");
    std::erase_if(s.world,[](const auto& item) {
        return item.first=="surprise_beach" || item.first.starts_with("clashed:") || item.first.starts_with("landing_due:") ||
               item.first.starts_with("liberation:");
    });
}
} // namespace game::campaign::world
