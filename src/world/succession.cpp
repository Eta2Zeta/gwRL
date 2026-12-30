#include "internal.hpp"
#include "game/air.hpp"
#include "game/naval.hpp"
#include "game/world_battle.hpp"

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
    if (isNation(s,to,"vichy") || isNation(s,to,"free_france")) t.flags[mark::aligned_turn]=int(s.clock.playerTurnSerial);
    for (auto& [id,u]:s.units)
        if (u.zone==z && isNation(s,u.owner,"france") && !unitClass(s,u,knownUnitClasses(s).naval) &&
            (!u.carriedBy || !unitClass(s,s.units.at(*u.carriedBy),knownUnitClasses(s).naval))) u.owner=to;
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

void readyVichy(State& s) {
    for (auto& [id,u]:s.units) if (isNation(s,u.owner,"vichy") && !unitClass(s,u,knownUnitClasses(s).naval) &&
        !u.carriedBy && !boundToBattle(s,id)) {
        u.turnFlags.erase(mark::placed_this_turn);
        u.turnOrigin=u.zone;
        u.movementAllowance=catalogStats(s,u.type,u.damage,u.owner,u.zone).movement;
        u.movementRemaining=u.movementAllowance;
    }
}

// A battle elsewhere can still be waiting when Paris changes hands.
// Follow the transferred armies, and release missions against a new friend.
void frenchBattles(State& s) {
    const auto french=nation(s,"france"),free=nation(s,"free_france"),vichy=nation(s,"vichy");
    const auto successor=active(s,french)?french:free;
    const auto involved=[&](NationId n){return n==french || n==free || n==vichy;};
    for (auto& [id,b]:s.battles) {
        if (!in(b.stage,{"awaiting_combat_rules","amphibious_declared","air_declared","naval_declared"})) continue;
        if (!involved(b.attacker) && !involved(b.defender) &&
            std::none_of(b.defenders.begin(),b.defenders.end(),[&](const Id& uid){
                return involved(s.units.at(uid).owner);
            })) continue;
        const auto oldAttacker=b.attacker;
        if (involved(b.attacker) && !active(s,b.attacker)) b.attacker=successor;
        const bool land=s.territories.contains(b.zone);
        const auto hostile=[&](NationId n){
            return s.nations.at(b.attacker).atWarWith.contains(n) || (land && localDefender(s,b.attacker,n,b.zone));
        };
        std::erase_if(b.defenders,[&](const Id& uid){
            return !hostile(s.units.at(uid).owner);
        });
        const auto holder=land?s.territories.at(b.zone).possessor:std::nullopt;
        if (holder && hostile(*holder)) b.defender=*holder;
        else if (!b.defenders.empty()) b.defender=s.units.at(b.defenders.front()).owner;
        else {
            // Keep the old defender as a historical reference. Air missions
            // already recheck the target before launching the raid.
            auto data=b.data.asObject();
            data[battle::standDown]=true;
            b.data=std::move(data);
            if (b.attacker==b.defender) b.defender=oldAttacker;
        }
    }
}

void franceFalls(State& s) {
    const auto france=nation(s,"france");
    const bool creates=slot(s)=="germany";
    const auto victor=owner(s,"land_fra_paris");
    const bool encircled=!victor || *victor==france;
    const auto conqueror=encircled?s.currentNation():*victor;
    if (encircled) s.world["paris_surrounded"]=num(int(s.clock.playerTurnSerial+1));
    auto& old=s.nations.at(france);
    if (side(s,conqueror,"axis") && s.nations.at(conqueror).treasury)
        *s.nations.at(conqueror).treasury+=get(s,"french_treasury",old.treasury.value_or(0));
    old.treasury=0;
    s.world.erase("french_treasury");
    s.world["france_fell"]=num(round(s));
    s.world["conqueror_france"]=nationName(s,conqueror);
    s.politics.surrendered.insert(france);
    const auto wars=old.atWarWith;
    old.atWarWith.clear();
    s.politics.capitals.erase(france);
    createFrenchFaction(s,"free_france","france","allies");
    if (creates) createFrenchFaction(s,"vichy","germany","axis");
    const auto free=nation(s,"free_france");
    auto& next=s.nations.at(free);
    for (auto enemy:wars) {
        next.atWarWith.insert(enemy);
        s.nations.at(enemy).atWarWith.insert(free);
        s.nations.at(enemy).atWarWith.erase(france);
    }
    if (creates) {
        s.world["formation_turn"]=num(int(s.clock.playerTurnSerial+1));
        const auto vichy=nation(s,"vichy");
        next.atWarWith.insert(vichy);
        s.nations.at(vichy).atWarWith.insert(free);
    }
    const auto& hc=nationFaction(s,france).homeZones;
    std::set<Id> destroyed;
    A shipIds,projects;
    for (auto& [id,u]:s.units) {
        if (encircled && zoneName(s,u.zone)=="land_fra_paris" && side(s,u.owner,"allies")) {
            destroyed.insert(id);
            continue;
        }
        if (u.owner!=france) continue;
        if (unitClass(s,u,knownUnitClasses(s).naval)) {
            if (creates) {
                shipIds.emplace_back(id);
                if (const auto marker=u.gameFlags.argumentAfter(mark::captured_port_pending))
                    u.gameFlags.erase(MarkKey(mark::captured_port_pending,*marker));
            } else {
                u.owner=free;
                for (const auto& child:u.cargo) s.units.at(child).owner=free;
            }
        } else if (u.carriedBy && unitClass(s,s.units.at(*u.carriedBy),knownUnitClasses(s).naval)) {
            if (!isNation(s,s.units.at(*u.carriedBy).owner,"france")) u.owner=free;
        } else if (onMaritimeAirPatrol(s,u)) u.owner=free;
        else if ((hc.contains(u.zone) || zoneName(s,u.zone)=="land_fra_corsica") &&
                 (creates || option(s,"france_outside_germany").asString()=="disband" ||
                  enemyHolds(s,free,u.zone))) destroyed.insert(id);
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
        if (creates && homeOwner==france && zoneName(s,z)!="land_fra_southern_france")
            reconcileCapturedFacilities(s,z,france,nation(s,"germany"));
        if (homeOwner!=france) continue;
        if (creates && zoneName(s,z)=="land_fra_southern_france") assignFrench(s,z,nation(s,"vichy"));
        else if (creates) assignFrench(s,z,nation(s,"germany"));
        else if (zoneName(s,z)=="land_fra_paris") assignFrench(s,z,conqueror);
        else assignFrench(s,z,free);
    }
    if (creates) {
        const auto vichy=nation(s,"vichy");
        for (auto z:nationFaction(s,vichy).homeZones) {
            auto& t=s.territories.at(z);
            if (t.possessor==france) assignFrench(s,z,vichy);
            if (side(s,t.possessor,"axis")) {
                t.possessor=vichy;
                t.flags[mark::last_possession_change_turn]=int(s.clock.playerTurnSerial);
                t.flags[mark::aligned_turn]=int(s.clock.playerTurnSerial);
            }
        }
        for (const auto& [where,force]:setup(s).require("reinforcements").require("vichy_formation").asObject()) {
            const auto z=zone(s,where);
            if (s.territories.at(z).possessor==vichy) putPieces(s,vichy,z,force,"vichy");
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
    else {
        frenchBattles(s);
        readyVichy(s);
        prepareFrenchMoves(s,{},{});
        refreshAlliances(s);
        setFrenchCapital(s);
    }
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
            if (t.possessor==former || (originalNation(s,z)==french && side(s,t.possessor,"allies"))) {
                reconcileCapturedFacilities(s,z,t.possessor,french);
                t.possessor=french;
            }
        for (auto& [id,r]:s.repairs) if (r.owner==former) r.owner=french;
        for (auto& [other,v]:s.nations) v.atWarWith.erase(former);
        s.nations.at(former).atWarWith.clear();
        s.politics.surrendered.insert(former);
        s.politics.capitals.erase(former);
    }
    s.politics.capitals[french]=zone(s,"land_fra_paris");
    *nationState.treasury=s.nations.at(free).treasury.value_or(0);
    for (auto n:{free,vichy}) if (s.nations.contains(n)) s.nations.at(n).treasury=0;
    s.world["resistance"]=num(4);
    s.world["liberated_france"]=num(round(s));
    frenchBattles(s);
    refreshAlliances(s);
}

const std::map<Id,std::vector<Id>> requiredSites{
    {"italy",{"land_ita_rome"}},
    {"usa",{"land_usa_washington_dc","land_usa_chicago","land_usa_new_york","land_usa_san_francisco"}},
    {"great_britain",{"land_gbr_london","land_cape_town","land_can_ottawa","land_aus_sydney","land_india_calcutta"}},
    {"anzac",{"land_aus_sydney","land_nz_north_island","land_nz_south_island"}},
};

std::vector<Id> successors(const State& s,NationId loser) {
    std::vector<Id> majors,others;
    const auto& defeated=s.nations.at(loser);
    for (const auto& id:s.definition->turnOrder) {
        const auto n=nation(s,id);
        const auto& power=s.nations.at(n);
        if (n==loser || power.alliance!=defeated.alliance) continue;
        if (active(s,n) && major(s,n)) majors.push_back(id);
        else if (active(s,n) || (id=="france" && active(s,"free_france")) ||
            (id=="great_britain" && active(s,"anzac"))) others.push_back(id);
    }
    return majors.empty()?others:majors;
}

bool transferMinors(State& s) {
    auto it=s.world.find("transfer_minors");
    if (it==s.world.end()) return false;
    auto tasks=it->second.asArray();
    while (!tasks.empty()) {
        const auto task=tasks.front();
        tasks.erase(tasks.begin());
        const Id loser=task.require("loser").asString(),minor=task.require("minor").asString();
        if (!active(s,minor)) continue;
        const auto who=nation(s,loser);
        const auto candidates=successors(s,who);
        if (candidates.empty()) continue;
        auto& m=s.nations.at(nation(s,minor));
        if (candidates.size()==1 || option(s,"minor_transfer").asString()=="automatic") {
            m.controllerNation=nation(s,candidates.front());
            continue;
        }
        std::vector<Action> options;
        for (const auto& ally:candidates)
            options.push_back(choice(s,loser,"transfer_minor",{{"minor",minor},{"recipient",ally}}));
        it->second=std::move(tasks);
        offer(s,loser,"transfer_minor",std::move(options));
        return true;
    }
    s.world.erase(it);
    return false;
}

void resolveSurrenders(State& s) {
    while (!s.chance && s.decisions.empty() && s.world.contains("surrenders")) {
        auto items=s.world.at("surrenders").asArray();
        const auto loser=nation(s,items.front().require("nation").asString());
        const auto victor=nation(s,items.front().require("victor").asString());
        items.erase(items.begin());
        if (items.empty()) s.world.erase("surrenders");
        else s.world["surrenders"]=std::move(items);
        surrenderNation(s,loser,victor);
    }
    if (!s.chance && s.decisions.empty()) transferMinors(s);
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

// Commonwealth economies share their national turn even after a surrender.
// The transfer applies only to actual controlled minors (RB §5.7).
void inheritMinors(State& s,NationId loser) {
    const auto& name=nationName(s,loser);
    A tasks=s.world.contains("transfer_minors")?s.world.at("transfer_minors").asArray():A{};
    for (const auto& [id,m]:s.nations) {
        if (!active(s,id) || m.powerStatus!="minor" || m.controllerNation!=loser || id==loser ||
            commonwealth(s,id) || isNation(s,id,"free_france")) continue;
        tasks.emplace_back(O{{"loser",name},{"minor",nationName(s,id)}});
    }
    if (!tasks.empty()) s.world["transfer_minors"]=std::move(tasks);
}

void tookLand(State& s,ZoneId z,std::optional<NationId> old,NationId recipient,PossessionCause cause) {
    const auto& name=zoneName(s,z);
    const auto& who=nationName(s,recipient);
    closePassages(s,z);
    if (option(s,"surrender_ships").asString()=="last")
        for (const auto& [id,sites]:requiredSites)
            if (std::find(sites.begin(),sites.end(),name)!=sites.end() && enemyHolds(s,nation(s,id),z))
                s.world["last_site:"+id]=name;
    if (name=="land_gbr_london" && !side(s,recipient,"allies")) {
        if (once(s,"london_usa")) raise(s,"usa",25);
        if (who=="germany" && once(s,"london_ussr")) schedule(s,"ussr",1);
    }
    if (side(s,recipient,"axis") && sphere(s,z) && !war(s,who,"ussr") &&
        !isNation(s,old,"ussr") && !(treaty(s,"molotov") && name.starts_with("land_pol_")) &&
        cause==PossessionCause::Capture) schedule(s,"ussr",1);
    if (isNation(s,originalNation(s,z),"ussr")) {
        const Id loss="soviet_income_loss:"+name;
        if (isNation(s,old,"ussr")) {
            const int lost=std::min(get(s,"income:ussr"),mapNode(s,z).require("ipp_value").asInt());
            s.world["income:ussr"]=num(get(s,"income:ussr")-lost);
            if (lost && option(s,"soviet_recapture").asString()=="restore") s.world[loss]=num(lost);
        } else if (who=="ussr" && s.world.contains(loss)) {
            raise(s,who,get(s,loss));
            s.world.erase(loss);
        }
    }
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
    if (nextFrenchMove(s)) return;
    if (s.world.contains("surrenders") || s.world.contains("transfer_minors")) {
        resolveSurrenders(s);
        if (s.chance || !s.decisions.empty()) return;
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
    if (frenchMove(s,a)) return true;
    if (a.kind=="world_transfer_minor") {
        release(s,a);
        auto& minor=s.nations.at(nation(s,field(a,"minor")));
        minor.controllerNation=nation(s,field(a,"recipient"));
        minor.player=s.nations.at(*minor.controllerNation).player;
    } else if (a.kind=="world_return_capital") {
        s.politics.capitals[nation(s,a.nation)]=zone(s,field(a,"zone"));
    } else if (a.kind=="world_capital") {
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
    A homeFleet,vichyFleet;
    for (const auto& ship:context.require("ships").asArray()) {
        int die=results.at(i++);
        auto& u=s.units.at(ship.asString());
        const auto where=zoneName(s,u.zone);
        const auto dock=u.gameFlags.argumentAfter(mark::in_port,"");
        const bool inFrance=dock && (home(s,france,u.zone) ||
            (originalNation(s,u.zone)==france && owner(s,where)!=france && !side(s,owner(s,where),"allies")));
        if (die<=7 && (die>=4 || inFrance)) {destroyed.insert(u.id); continue;}
        if (die<=3) u.owner=free;
        else if (die<=10) {
            u.owner=nation(s,"vichy");
            vichyFleet.push_back(ship);
            if (dock) u.gameFlags.erase(MarkKey(mark::in_port,*dock));
            u.zone=zone(s,"sea_m1");
        } else {
            bool east=where.starts_with("sea_i")||where.starts_with("sea_p");
            if (dock) for(auto water:navalFacilitySeaZones(s,*dock))
                if (zoneName(s,water).starts_with("sea_i")||zoneName(s,water).starts_with("sea_p")) east=true;
            u.owner=nation(s,east?"japan":"germany");
            homeFleet.push_back(ship);
        }
        if (u.gameFlags.value(mark::skeleton_crew_until_own_turn) || u.gameFlags.value(mark::skeleton_crew))
            u.gameFlags[mark::skeleton_crew_until_own_turn]=navalCompletedTurns(s,u.owner)+(movementController(s,u.owner)?2:1);
        for (auto& k:u.cargo) {
            auto& cargo=s.units.at(k);
            if (u.owner!=free || cargo.owner==france) cargo.owner=u.owner;
            cargo.zone=u.zone;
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
    frenchBattles(s);
    readyVichy(s);
    prepareFrenchMoves(s,homeFleet,vichyFleet);
    refreshAlliances(s);
    setFrenchCapital(s);
    if (s.decisions.empty()) nextFrenchMove(s);
    return true;
}

void endEvents(State& s) {
    // Establish every result before removing pieces or rolling for a build
    // queue. Britain, FEC and ANZAC may all surrender on the same turn.
    A pending;
    for (const auto& who:accounts(s)) {
        const auto n=nation(s,who);
        if (!requiredSites.contains(who)) continue;
        const auto& required=requiredSites.at(who);
        if (!std::all_of(required.begin(),required.end(),[&](const auto& z){return enemyHolds(s,n,zone(s,z));})) continue;
        const auto site=text(s,"last_site:"+who,required.front());
        const Id victor=nationName(s,*owner(s,site));
        pending.emplace_back(O{{"nation",who},{"victor",victor}});
        if (who=="great_britain" && active(s,"fec")) {
            const Id captor=option(s,"surrender_ships").asString()=="last"?victor:
                nationName(s,*owner(s,"land_india_calcutta"));
            pending.emplace_back(O{{"nation","fec"},{"victor",captor}});
        }
    }
    if (!pending.empty()) s.world["surrenders"]=std::move(pending);
    resolveSurrenders(s);
}
} // namespace game::campaign::world
