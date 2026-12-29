#include "internal.hpp"

namespace game::campaign::world {
namespace {
bool enemyHolds(const State& s,NationId n,ZoneId z) {
    const auto o=s.territories.at(z).possessor;
    return o && s.nations.at(n).atWarWith.contains(*o);
}

void createFrenchFaction(State& s,const Id& who,const Id& control,const Id& alliance) {
    const auto n=nation(s,who);
    NationState entry;
    entry.controllerNation=nation(s,control);
    entry.player=entry.alliance=alliance;
    entry.treasury=0;
    entry.incomeKnown=true;
    s.nations.emplace(n,std::move(entry));
}

void assignFrench(State& s,ZoneId z,NationId to) {
    auto& t=s.territories.at(z);
    if (t.possessor!=nation(s,"france")) return;
    t.possessor=to;
    t.flags[mark::last_possession_change_turn]=int(s.clock.playerTurnSerial);
    for (auto& [id,u]:s.units)
        if (u.zone==z && isNation(s,u.owner,"france") && !unitClass(s,u,knownUnitClasses(s).naval)) u.owner=to;
}

bool franceLost(const State& s) {
    const auto france=nation(s,"france");
    const auto paris=zone(s,"land_fra_paris");
    if (enemyHolds(s,france,paris)) return true;
    for (auto near:mapNeighbors(s,paris))
        if (s.territories.contains(near) && !enemyHolds(s,france,near)) return false;
    return true;
}

void setFrenchCapital(State& s) {
    const auto f=nation(s,"free_france");
    std::vector<Action> options;
    for (const auto z:possessedLand(s,f))
        options.push_back(choice(s,"free_france","capital",{{"zone",zoneName(s,z)}}));
    if (!options.empty()) offer(s,"free_france","relocation",std::move(options));
}

void franceFalls(State& s) {
    const auto france=nation(s,"france");
    const bool creates=slot(s)=="germany";
    const auto victor=owner(s,"land_fra_paris");
    const auto conqueror=victor && *victor!=france ? *victor:s.currentNation();
    auto& old=s.nations.at(france);
    if (side(s,conqueror,"axis") && s.nations.at(conqueror).treasury)
        *s.nations.at(conqueror).treasury+=get(s,"french_treasury",old.treasury.value_or(0));
    old.treasury=0;
    s.world.erase("french_treasury");
    s.world["france_fell"]=num(round(s));
    s.world["conqueror_france"]=nationName(s,conqueror);
    s.politics.surrendered.insert(france);
    createFrenchFaction(s,"free_france","france","allies");
    const auto free=nation(s,"free_france");
    auto& next=s.nations.at(free);
    for (auto enemy:old.atWarWith) {
        next.atWarWith.insert(enemy);
        s.nations.at(enemy).atWarWith.insert(free);
        s.nations.at(enemy).atWarWith.erase(france);
    }
    old.atWarWith.clear();
    if (creates) {
        createFrenchFaction(s,"vichy","germany","axis");
        const auto vichy=nation(s,"vichy");
        next.atWarWith.insert(vichy);
        s.nations.at(vichy).atWarWith.insert(free);
    }
    const auto& hc=nationFaction(s,france).homeZones;
    std::set<Id> destroyed;
    A shipIds,projects;
    for (auto& [id,u]:s.units) if (u.owner==france) {
        if (unitClass(s,u,knownUnitClasses(s).naval) && creates) shipIds.emplace_back(id);
        else if (u.carriedBy) continue;
        else if (hc.contains(u.zone) || zoneName(s,u.zone)=="land_fra_corsica") destroyed.insert(id);
        else if (!s.territories.contains(u.zone) || s.territories.at(u.zone).possessor!=france) u.owner=free;
    }
    removePoliticalUnits(s,destroyed);
    for (auto it=s.construction.begin();it!=s.construction.end();) {
        if (it->second.owner!=france) {++it;continue;}
        if (it->second.type.isUnit() &&
            s.definition->catalog->unit(it->second.type.unit()).classes.contains(knownUnitClasses(s).naval)) {
            projects.emplace_back(it->first);
            ++it;
        } else it=s.construction.erase(it);
    }
    for (auto z:hc) {
        const auto homeOwner=s.territories.at(z).possessor;
        if (homeOwner!=france) continue;
        if (creates && zoneName(s,z)=="land_fra_southern_france") assignFrench(s,z,nation(s,"vichy"));
        else if (creates) assignFrench(s,z,nation(s,"germany"));
        else if (zoneName(s,z)=="land_fra_paris") assignFrench(s,z,conqueror);
        else assignFrench(s,z,free);
    }
    if (creates) {
        const auto vichy=nation(s,"vichy");
        assignFrench(s,zone(s,"land_fra_corsica"),vichy);
        for (const auto& [where,force]:setup(s).require("reinforcements").require("vichy_formation").asObject()) {
            const auto z=zone(s,where);
            s.territories.at(z).possessor=vichy;
            putPieces(s,vichy,z,force,"vichy");
        }
    }
    std::map<Id,A> groups;
    const std::vector<std::vector<Id>> grouped{
        {"land_annam_tonkin","land_cochinchina","land_gambier_islands","land_new_caledonia"},
        {"land_french_somaliland","land_madagascar","land_reunion"},
        {"land_northern_algeria","land_western_algeria","land_southern_algeria"},
        {"land_mauritania","land_french_guinea","land_french_sudan","land_ivory_coast"},
        {"land_dahomey","land_niger","land_chad","land_cameroon","land_oubangui_chari"}};
    for (auto z:possessedLand(s,france)) {
        const Id& name=zoneName(s,z);
        if (!creates || originalNation(s,z)!=france || in(name,{"land_french_guiana","land_can_st_pierre_island"})) {
            assignFrench(s,z,free);
            continue;
        }
        Id key=name;
        for (const auto& group:grouped)
            if (std::find(group.begin(),group.end(),name)!=group.end()) key=group.front();
        groups[key].emplace_back(name);
    }
    A rolls;
    for (auto& [key,lands]:groups)
        rolls.emplace_back(O{{"zones",std::move(lands)},{"recipient",key=="land_annam_tonkin"?"japan":"vichy"}});
    int count=int(rolls.size()+shipIds.size()+projects.size());
    if (count) roll(s,nationName(s,conqueror),"french_surrender",count,12,
                     {{"ships",shipIds},{"projects",projects},{"territories",rolls},
                      {"victor",nationName(s,conqueror)},{"vichy",creates}});
    else setFrenchCapital(s);
}

void restoreFrance(State& s) {
    const auto french=nation(s,"france"),free=nation(s,"free_france"),vichy=nation(s,"vichy");
    s.politics.surrendered.erase(french);
    auto& nationState=s.nations.at(french);
    for (auto enemy:s.nations.at(free).atWarWith) if (enemy!=vichy && s.nations.contains(enemy)) {
        nationState.atWarWith.insert(enemy);
        s.nations.at(enemy).atWarWith.insert(french);
    }
    for (auto former:{free,vichy}) {
        if (!s.nations.contains(former)) continue;
        for (auto& [id,u]:s.units) if (u.owner==former) u.owner=french;
        for (auto& [id,c]:s.construction) if (c.owner==former) c.owner=french;
        for (auto& [z,t]:s.territories)
            if (t.possessor==former || (originalNation(s,z)==french && side(s,t.possessor,"allies"))) t.possessor=french;
        for (auto& [other,v]:s.nations) v.atWarWith.erase(former);
        s.nations.at(former).atWarWith.clear();
        s.politics.surrendered.insert(former);
        s.politics.capitals.erase(former);
    }
    s.politics.capitals[french]=zone(s,"land_fra_paris");
    *nationState.treasury=s.nations.at(free).treasury.value_or(0);
    s.world["resistance"]=num(4);
    s.world["liberated_france"]=num(round(s));
    refreshAlliances(s);
}

void capitalChoices(State& s) {
    for (Id who:{"usa","ussr","great_britain","france","free_france"}) {
        auto n=nation(s,who);
        if (!active(s,n) || !s.politics.capitals.contains(n)) continue;
        const auto here=s.politics.capitals.at(n);
        if (s.territories.at(here).possessor==n ||
            (who=="great_britain" && side(s,s.territories.at(here).possessor,"allies"))) continue;
        std::vector<Action> options;
        for (const auto& [z,t]:s.territories) {
            const auto& name=zoneName(s,z);
            const bool eligible=who=="great_britain" ?
                (in(name,{"land_gbr_london","land_cape_town","land_can_ottawa","land_aus_sydney","land_india_calcutta"}) &&
                    t.possessor && commonwealth(s,*t.possessor)):
                (t.possessor==n && (who=="free_france" || nationFaction(s,n).homeZones.contains(z)));
            if (eligible) options.push_back(choice(s,who,"capital",{{"zone",name}}));
        }
        if (!options.empty()) {offer(s,who,"relocation",std::move(options));return;}
    }
}
} // namespace

void tookLand(State& s,ZoneId z,std::optional<NationId> old,NationId recipient,PossessionCause cause) {
    const auto& name=zoneName(s,z);
    const auto& who=nationName(s,recipient);
    closePassages(s,z);
    if (name=="land_gbr_london" && !side(s,recipient,"allies")) {
        if (once(s,"london_usa")) raise(s,"usa",25);
        if (who=="germany" && once(s,"london_ussr")) schedule(s,"ussr",1);
    }
    if (side(s,recipient,"axis") && sphere(s,z) && !war(s,who,"ussr") &&
        !isNation(s,old,"ussr") && !(treaty(s,"molotov") && name.starts_with("land_pol_")) &&
        cause==PossessionCause::Capture) schedule(s,"ussr",1);
    if (isNation(s,old,"ussr") && originalNation(s,z)==*old)
        s.world["income:ussr"]=num(std::max(0,get(s,"income:ussr")-mapNode(s,z).require("ipp_value").asInt()));
    if (name=="land_fin_viipuri_province" && who=="ussr" && get(s,"signed:molotov") && !get(s,"signed:moscow")) {
        bool other=false;
        for (auto place:originalLand(s,nation(s,"finland")))
            if (place!=z && s.territories.at(place).possessor==recipient) other=true;
        if (!other) s.world["winter_choice"]=num(1);
    }
    if (name=="land_esp_madrid" && !spanishWar(s) && !spanish(who) &&
        !side(s,recipient,text(s,"spain")=="spanish_nationalists"?"axis":"comintern")) s.world["madrid_lost"]=num(1);
}

void settleEvents(State& s) {
    if (s.world.contains("surrender_fec")) {
        const auto victor=nation(s,text(s,"surrender_fec"));
        s.world.erase("surrender_fec");
        surrenderNation(s,nation(s,"fec"),victor);
        if (s.chance) return;
    }
    if (s.world.erase("winter_choice"))
        offer(s,"ussr","winter_war",{choice(s,"ussr","moscow_treaty"),choice(s,"ussr","continue_winter_war")});
    if (!s.decisions.empty()) return;
    if (!get(s,"france_fell") && franceLost(s)) {franceFalls(s);return;}
    if (active(s,"free_france") && sideHolds(s,"allies","land_fra_paris")) restoreFrance(s);
    if (get(s,"resistance")>0) {
        std::vector<Action> options;
        for (auto z:nationFaction(s,nation(s,"france")).homeZones)
            if (s.territories.at(z).possessor==nation(s,"france"))
                options.push_back(choice(s,"france","resistance",{{"zone",zoneName(s,z)}}));
        if (!options.empty()) { offer(s,"france","resistance",std::move(options));return; }
    }
    capitalChoices(s);
    if (s.decisions.empty() && s.battles.empty()) reconcileAlignments(s);
}

bool successionAction(State& s,const Action& a) {
    if (a.kind=="world_capital") {
        release(s,a);
        s.politics.capitals[nation(s,a.nation)]=zone(s,field(a,"zone"));
    } else if (a.kind=="world_resistance") {
        release(s,a);
        putPieces(s,nation(s,"france"),zone(s,field(a,"zone")),V(O{{"militia",num(1)}}),unique(s,"resistance"));
        increment(s,"resistance",-1);
    } else return false;
    return true;
}

bool successionRoll(State& s,const Id& kind,const V& context,const std::vector<int>& results) {
    if (kind!="french_surrender") return false;
    size_t i=0;
    std::set<Id> destroyed;
    const auto france=nation(s,"france");
    auto free=nation(s,"free_france");
    for (const auto& ship:context.require("ships").asArray()) {
        int die=results.at(i++);
        auto& u=s.units.at(ship.asString());
        const auto where=zoneName(s,u.zone);
        const auto dock=u.gameFlags.argumentAfter(mark::in_port,"");
        const bool inFrance=dock && (home(s,france,u.zone) || !side(s,owner(s,where),"allies"));
        if (die<=7 && (die>=4 || inFrance)) {destroyed.insert(u.id); continue;}
        if (die<=3) u.owner=free;
        else if (die<=10) {
            u.owner=nation(s,"vichy"); u.zone=zone(s,"sea_m1");u.movementRemaining=0;
            if (dock) u.gameFlags.erase(MarkKey(mark::in_port,*dock));
        } else {
            bool east=where.starts_with("sea_i")||where.starts_with("sea_p");
            if (dock) for(auto water:navalFacilitySeaZones(s,*dock))
                if (zoneName(s,water).starts_with("sea_i")||zoneName(s,water).starts_with("sea_p")) east=true;
            u.owner=nation(s,east?"japan":"germany");
        }
        for (auto& k:u.cargo) {
            auto& cargo=s.units.at(k);cargo.owner=u.owner;cargo.zone=u.zone;
        }
    }
    removePoliticalUnits(s,destroyed);
    for (const auto& project:context.require("projects").asArray()) {
        const auto& id=project.asString();
        int die=results.at(i++);
        if (die<=7) s.construction.erase(id);
        else s.construction.at(id).owner=nation(s,context.require("vichy").asBool() && die<=10 ?
                                                  Id("vichy"):context.require("victor").asString());
    }
    for (const auto& group:context.require("territories").asArray()) {
        auto recipient=results.at(i++)<=6 ? free:nation(s,group.require("recipient").asString());
        for (const auto& z:group.require("zones").asArray()) assignFrench(s,zone(s,z.asString()),recipient);
    }
    refreshAlliances(s);
    setFrenchCapital(s);
    return true;
}

void endEvents(State& s) {
    for (const auto& who:accounts(s)) {
        const auto n=nation(s,who);
        std::vector<Id> required;
        if (who=="italy") required={"land_ita_rome"};
        else if (who=="usa") required={"land_usa_washington_dc","land_usa_chicago","land_usa_new_york","land_usa_san_francisco"};
        else if (who=="great_britain") required={"land_gbr_london","land_cape_town","land_can_ottawa","land_aus_sydney","land_india_calcutta"};
        else if (who=="anzac") required={"land_nz_north_island","land_nz_south_island","land_aus_sydney"};
        else continue;
        if (!std::all_of(required.begin(),required.end(),[&](const auto& z){ return enemyHolds(s,n,zone(s,z)); })) continue;
        const auto victor=owner(s,required.front());
        if (victor) surrenderNation(s,n,*victor);
        if (who=="great_britain" && active(s,"fec")) s.world["surrender_fec"]=nationName(s,*victor);
        if (s.chance) break;
    }
}
} // namespace game::campaign::world
