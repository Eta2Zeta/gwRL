// Line-delimited JSON between the local room server and a single world game.
// Clients may select a menu entry. Dice, private state and checkpoints stay here.
#include "game/world.hpp"
#include "game/air.hpp"
#include "game/land_combat.hpp"
#include "game/world_battle.hpp"
#include "game/campaign_audit.hpp"
#include "game/naval.hpp"
#include "game/movement.hpp"
#include "game/zone_orders.hpp"
#include "game/economy.hpp"

#include <algorithm>
#include <charconv>
#include <iostream>
#include <limits>
#include <numeric>
#include <optional>

namespace {
using namespace game::campaign;
using namespace game::campaign::world;

V brief(const State& s) {
    const auto [y,m]=s.calendarDate();
    const auto& question=s.decisions;
    return O{{"date",num(y*100+m)},{"round",num(s.clock.roundIndex+1)},{"turn",slot(s)},
        {"phase",toString(s.clock.phase)},{"actor",question.empty()?s.currentNationName():question.back().nation},
        {"prompt",question.empty()?Id{}:question.back().kind},{"terminal",s.terminal},
        {"score",score(s)},{"key",s.planningKey()}};
}
V allowances(const State& s) {
    O rail;
    for (const auto& id:s.definition->geography.require("rail_geography").require("region_ids").asArray())
        rail[id.asString()]=num(strategicRailCapacity(s,id.asString())-strategicRailUsed(s,id.asString()));
    if (option(s,"australia").asString()=="separate")
        rail["separate"]=num(strategicRailCapacity(s,"separate")-strategicRailUsed(s,"separate"));
    const auto n=s.currentNation();
    const auto used=s.nations.at(n).turnFlags.value(mark::strategic_naval_used);
    return O{{"rail",rail},{"naval",num(std::max(0,strategicNavalCapacity(s,n)-used))}};
}

// Reasons for a missing End phase button. Reuse the engine menu and
// aircraft checks so the browser never has to reconstruct legality.
V requiredWork(const Engine& game) {
    const auto& s=game.state();
    A issues;
    if (s.terminal || !s.decisions.empty()) return issues;
    const auto options=game.legalActionMenu();
    const auto has=[&](const Id& kind){
        return std::any_of(options->begin(),options->end(),[&](const Action& a){return a.kind==kind;});
    };
    if (has("end_phase")) return issues;
    auto report=[&](const Id& reason,const Id& piece=Id{}){
        O item{{"reason",reason}};
        if (!piece.empty())item["unit"]=piece;
        issues.emplace_back(std::move(item));
    };
    const auto phase=s.clock.phase;
    if (phase==Phase::Production && has("economy_finish_research"))report("research");
    if (phase==Phase::PlaceUnits) {
        if (has("economy_place") || has("economy_request_rail"))report("place");
        if (has("economy_lease_deliver") || has("economy_lease_place") || has("world_red_aid"))report("aid");
        if (has("naval_roll_capture")) report("captures");
        if (has("world_send_expedition")) report("expedition");
    }
    if (phase==Phase::Combat) {
        if (!s.battles.empty())report("battles");
        if (has("world_resolve_convoy"))report("convoys");
    }
    if (phase==Phase::CombatMovement || phase==Phase::NonCombatMovement || phase==Phase::Combat) {
        const bool nonCombat=phase==Phase::NonCombatMovement;
        std::vector<Id> patrols;
        for (const auto& [id,u]:s.units) {
            if (!movementController(s,u.owner))continue;
            if (phase==Phase::Combat) {
                if (u.turnFlags.value(mark::air_screening_ready) || u.turnFlags.value(mark::air_screening_wait))
                    report("screen",id);
                continue;
            }
            if (nonCombat && u.carriedBy && u.type==knownUnitTypes(s).militia)report("militia",id);
            if (nonCombat && (u.turnFlags.value(mark::must_withdraw_from_chinese_gift) ||
                (!u.carriedBy && text(s,"liberation:"+id)==zoneName(s,u.zone) && !friendlyLand(s,u.owner,u.zone))))
                report("withdraw",id);
            if (isAircraft(s,u) && u.turnFlags.value(mark::air_in_flight) &&
                (nonCombat || !u.commitments.contains(mark::air_combat))) report("flight",id);
            if (nonCombat && onMaritimeAirPatrol(s,u))patrols.push_back(id);
        }
        if (phase==Phase::CombatMovement && !airLandingPlanAvailable(s))
            for (const auto& id:strandedAircraft(s))report("deck",id);
        if (!patrols.empty() && !airLandingPlanAvailable(s,patrols))report("patrol");
    }
    return issues;
}

V snapshot(const Engine& e) {
    const auto& s=e.state();
    auto result=brief(s).asObject();
    O units,facilities,nations,land,rails,builds,battles;
    for (const auto& [n,t]:s.nations) {
        const auto& id=nationName(s,n);
        const auto rate=evaluateIncome(s,n);
        A enemies,friends;O components,technologies;
        for (const auto& [name,value]:rate.components) components[name]=num(value);
        for (const auto& [tech,level]:t.technologyStages) technologies[technologyName(s,tech)]=num(level);
        for(auto other:t.atWarWith) enemies.emplace_back(nationName(s,other));
        for(auto other:t.allies) friends.emplace_back(nationName(s,other));
        O entry{{"power",t.powerStatus},{"side",t.alliance.value_or("")},{"enemies",enemies},
            {"friends",friends},{"technology",technologies},{"income",num(rate.total)},
            {"controller",t.controllerNation?nationName(s,*t.controllerNation):Id{}},
            {"incorporated",bool(t.gameFlags.value(mark::incorporated))},
            {"eliminated",s.world.contains("eliminated:"+id)},
            {"surrendered",s.politics.surrendered.contains(n)},{"components",components}};
        if (t.treasury) {
            entry["cash"]=num(*t.treasury);
            entry["production"]=num(income(s,id));
            if (id=="ussr" || id=="usa" || id=="great_britain" || id=="france" || id=="fec" || id=="anzac")
                entry["full"]=num(ceiling(s,id));
            if (s.clock.phase==Phase::Production && !s.politics.surrendered.contains(n) &&
                (n==s.currentNation() || controlledBy(s,n,s.currentNation()))) {
                entry["research"]=num(researchRolls(s,n));
            }
        }
        if (s.politics.capitals.contains(n)) entry["capital"]=zoneName(s,s.politics.capitals.at(n));
        if (s.world.contains("control:"+id)) entry["defender"]=text(s,"control:"+id);
        if (isWarlord(id) && !t.controllerNation) entry["defender"]="kmt";
        nations[id]=std::move(entry);
    }
    for (const auto& [id,u]:s.units) {
        O row{{"owner",nationName(s,u.owner)},{"zone",zoneName(s,u.zone)},{"type",unitTypeName(s,u.type)},
              {"move",num(u.movementRemaining.value_or(0))}};
        if(u.damage) row["damage"]=num(u.damage);
        const auto stats=catalogStats(s,u.type,u.damage,u.owner,u.zone);
        row["attack"]=stats.attack?num(*stats.attack):V(nullptr);
        row["defense"]=stats.defense?num(*stats.defense):V(nullptr);
        row["hitsLeft"]=num(s.definition->catalog->unit(u.type).maxHits-u.damage);
        if (u.gameFlags.value(mark::skeleton_crew_until_own_turn) || u.gameFlags.value(mark::skeleton_crew))
            row["skeleton"]=true;
        if(escorting(u)) row["escort"]=true;
        if(u.gameFlags.value(mark::raider)) row["raider"]=true;
        if(u.gameFlags.value(mark::on_map)) row["patrol"]=true;
        if(u.turnFlags.value(mark::submerged)) row["submerged"]=true;
        if(u.carriedBy) row["aboard"]=*u.carriedBy;
        if(auto berth=u.gameFlags.argumentAfter(mark::in_port)) row["port"]=*berth;
        if(!u.cargo.empty()){ A list; for(const auto& item:u.cargo) list.emplace_back(item);row["cargo"]=list; }
        if(!u.commitments.empty()){ A list;for(const auto& c:u.commitments) list.emplace_back(c.name());row["commitments"]=list; }
        units[id]=std::move(row);
    }
    for (const auto& [id,f]:s.facilities) {
        O row{{"zone",zoneName(s,f.zone)},{"type",facilityTypeName(s,f.type)},{"damage",num(f.damage)}};
        A borders;
        for(const auto& [key,flag]:f.flags)
            if (flag && key.base()==mark::border) borders.emplace_back(Id(key.argument()));
        if(!borders.empty()) row["borders"]=std::move(borders);
        facilities[id]=std::move(row);
    }
    for (const auto& [z,t]:s.territories) {
        O row{{"owner",t.possessor?nationName(s,*t.possessor):Id{}},{"value",num(effectiveTerritorialIpp(s,z))}};
        if(t.flags.value(mark::city_damage)) row["damage"]=num(t.flags.value(mark::city_damage));
        if(t.flags.value(mark::city_destroyed)) row["destroyed"]=true;
        land[zoneName(s,z)]=std::move(row);
    }
    A gauges;
    for (const auto& [id,r]:s.rails) {
        if (railGaugeChange(s,r.endpointA,r.endpointB)) gauges.emplace_back(id);
        O ends;
        for (const auto& [z,d]:r.damageByEndpoint) ends[zoneName(s,z)]=num(d);
        rails[id]=std::move(ends);
    }
    for (const auto& [id,b]:s.battles) {
        A attacking,defending;
        for (const auto& u:b.attackers) attacking.emplace_back(u);
        for (const auto& u:b.defenders) defending.emplace_back(u);
        O battle{{"zone",zoneName(s,b.zone)},{"stage",b.stage},{"attacker",nationName(s,b.attacker)},
            {"defender",nationName(s,b.defender)},{"attackers",attacking},{"defenders",defending}};
        for (const auto& k:{"round","context","target_kind","target","facility","sea","rolling_phase","result","selected",
                           "screening","entry_nation","entry_zone","reaction_units","reaction_context","pending_dead","naval_pending_dead","air_pending_dead","airborne_return_fire","grounded","retreated_units",
                           "amphibious_waiting","cargo","bombarding","naval_excluded","air_landing_queue"})
            if (const auto* v=b.data.find(k)) battle[k]=*v;
        if (b.data.find(world::battle::standDown)) battle["cancelled"]=true;
        if (b.flags.value(mark::naval_movement_plan)) battle["plan"]=true;
        if (b.flags.value(mark::amphibious_preparation)) battle["invasion"]=true;
        if (b.flags.value(mark::air_mission)) battle["raid"]=true;
        if (b.flags.value(mark::japanese_surprise_attack)) battle["surprise"]=true;
        if (b.flags.value(mark::amphibious_assault)) battle["landing"]=true;
        if (b.flags.value(mark::airborne_assault)) battle["airborne"]=true;
        if (b.flags.value(mark::attrition)) battle["attrition"]=true;
        if (world::clash(s,b)) battle["clash"]=true;
        if (b.data.find("land_entry_origins") && !battle.contains("clash") && !battle.contains("cancelled")) {
            battle["roundLimit"]=num(landCombatRoundLimit(s,b));
            if (const auto* forced=b.data.find("forced_retreat")) battle["forced_retreat"]=*forced;
            if (b.stage=="retreat") {
                A zones;
                for (const auto z:landRetreatOrigins(s,b)) zones.emplace_back(zoneName(s,z));
                battle["retreatOrigins"]=std::move(zones);
            }
        }
        if (const auto* r=b.data.find("request")) {
            battle["path"]=r->require("path");
            battle["fleet"]=r->require("units");
        }
        A waiting;
        auto addWaiting=[&](const V* group) {
            if (group) for (const auto& u:group->asArray())
                if (s.units.contains(u.asString())) waiting.push_back(u);
        };
        addWaiting(b.data.find("air_screening_continuing"));
        if (const auto* move=b.data.find("naval_movement"))
            addWaiting(move->find("continuing"));
        if (const auto* more=b.data.find(world::battle::screeningRoutes))
            for (const auto& route:more->asArray()) addWaiting(route.find("continuing"));
        if (!waiting.empty()) battle["waiting"]=std::move(waiting);
        if (!s.decisions.empty() && s.decisions.back().continuation==id) result["decisionBattle"]=id;
        battles[id]=std::move(battle);
    }
    for (const auto& [id,b]:s.construction) {
        A costs; for (int c:b.remainingPayments) costs.push_back(num(c));
        O row{{"owner",nationName(s,b.owner)},{"type",buildTypeName(s,b.type)},{"paid",num(b.paidIpp)},
              {"position",num(b.queuePosition)},{"remaining",costs},{"site",b.site.value_or("")}};
        A borders;
        for (const auto& [k,v]:b.flags)
            if (v && k.base()==mark::border) borders.emplace_back(Id(k.argument()));
        if (!borders.empty()) row["borders"]=std::move(borders);
        if (b.flags.value(mark::lease_militia_upgrade)) row["type"]="militia_upgrade";
        if (const auto target=b.flags.argumentAfter(mark::lease_repair_target)) {
            row["type"]="repair_payment";
            row["site"]=*target;
        }
        if (auto to=b.flags.argumentAfter(mark::lend_to)) {
            row["to"]=*to;
            if (b.flags.argumentAfter(mark::target)) row["type"]="ship_payment";
        }
        builds[id]=std::move(row);
    }
    if (!s.decisions.empty()) {
        const auto& pending=s.decisions.back();
        if (pending.kind=="economy_rail_permission") {
            const auto& request=pendingPolitical(s,pending.continuation);
            const auto& leg=request.require("parameters");
            result["trackRequest"]=O{{"from",request.require("sender")},{"zone",leg.require("zone")},
                {"border",leg.require("border")},{"placing",leg.find("project")!=nullptr}};
        } else if (pending.kind=="politics_declaration_priority") {
            const auto& declaration=pendingPolitical(s,pending.continuation);
            result["declaration"]=O{{"from",declaration.require("actor")},{"target",declaration.require("target")}};
        }
    }
    result["required"]=requiredWork(e);
    result["world"]=s.world;
    result["highResearch"]=option(s,"research").asString()=="high";
    result["kamikaze"]=O{{"remaining",num(kamikazeAvailable(s))},{"spent",num(get(s,"kamikaze_total"))},
                            {"range",s.definition->rules.require("kamikaze_range")}};
    if (s.clock.phase==Phase::NonCombatMovement) result["remaining"]=allowances(s);
    result["nations"]=std::move(nations);result["land"]=std::move(land);
    result["units"]=std::move(units);result["facilities"]=std::move(facilities);
    result["construction"]=std::move(builds);result["battles"]=std::move(battles);
    result["gaugeChanges"]=std::move(gauges);
    result["railroads"]=std::move(rails);result["truce"]=s.politics.chineseTruce;
    return result;
}

V menu(const Engine& e) {
    const auto& s=e.state();
    A list;
    std::map<Id,Id> stack;
    std::map<std::pair<NationId,Id>,int> capacity;
    auto append=[&](const auto& source,bool interrupt) {
        for (const auto& a:*source) {
            O row{{"kind",a.kind},{"nation",a.nation},{"player",a.player},{"params",a.parameters},
                  {"id",a.id},{"interrupt",interrupt}};
            if ((a.kind=="movement_route" && a.parameters.require("mode").asString().starts_with("strategic_")) ||
                a.kind=="movement_factory_rail") {
                std::set<Id> regions;
                for (const auto& id:a.parameters.require("path").asArray())
                    regions.insert(railRegion(s,zoneNumber(s,id.asString())));
                O usage;
                const auto factory=a.parameters.find("facility");
                const int cost=factory && s.facilities.at(factory->asString()).type==knownFacilityTypes(s).major_factory?2:1;
                for (const auto& region:regions) usage[region]=num(cost);
                row["rail"]=usage;
            }
            if (a.kind=="movement_route" || a.kind=="naval_force_add" || a.kind=="naval_force_remove" ||
                a.kind=="air_support" || a.kind=="air_ground_attack") {
                const auto& id=a.parameters.require("unit").asString();
                const auto& unit=s.units.at(id);
                if (!unit.carriedBy && unit.cargo.empty() && !a.parameters.find("towed")) {
                    if (!stack.contains(id)) {
                        auto key=unitStackKey(s,unit);
                        for (const Id prefix:{"overlord_unit:","dak:","escort_move:","raid_order:","raided:"})
                            if (s.world.contains(prefix+id)) key+="|"+prefix+canonicalJson(s.world.at(prefix+id));
                        stack[id]=contentDigest(key);
                    }
                    row["stack"]=stack.at(id);
                }
            } else if (a.kind=="economy_place" && !a.parameters.find("target")) {
                const auto& id=a.parameters.require("project").asString();
                const auto& b=s.construction.at(id);
                if (b.type.isUnit() && !b.flags.argumentAfter(mark::lend_to)) {
                    O flags;
                    for (const auto& [k,v]:b.flags) flags[k.name()]=num(v);
                    row["stack"]=contentDigest(canonicalJson(V(flags)));
                    if (const auto f=a.parameters.find("facility")) {
                        const auto key=std::make_pair(b.owner,f->asString());
                        if (!capacity.contains(key)) capacity[key]=facilityCapacity(s,b.owner,key.second);
                        row["capacity"]=num(capacity.at(key));
                    }
                }
            }
            if (auto r=a.parameters.find("row")) {
                const auto& catalog=*s.definition->catalog;
                const auto& offer=catalog.row(r->asString());
                row["type"]=catalog.buildTypeName(offer.type);
                if (a.kind=="economy_purchase" && offer.type.isUnit() && !offer.upgradesFrom)
                    row["stack"]=offer.id;
                if (offer.upgradesFrom) row["fromType"]=catalog.buildTypeName(*offer.upgradesFrom);
                auto context=catalogContext(s,nationNumber(s,a.nation));
                for (const auto& price:catalog.priceOptions(offer.id,context))
                    if (a.parameters.find("price") && price.method==a.parameters.require("price").asString()) {
                        A costs;for(int p:price.payments) costs.push_back(num(p));
                        row["cost"]=costs;
                    }
            }
            list.emplace_back(std::move(row));
        }
    };
    append(e.legalActionMenu(),false);
    append(e.legalInterruptMenu(),true);
    return list;
}

// The public journal must still describe a ship or project after a surrender
// has removed it. Keep the same order as the engine's dice, without exposing
// the pending decision or the random stream.
O rollSubject(const State& s,const Id& id) {
    if (s.units.contains(id)) {
        const auto& unit=s.units.at(id);
        return {{"type",unitTypeName(s,unit.type)},{"owner",nationName(s,unit.owner)},
                {"zone",zoneName(s,unit.zone)}};
    }
    if (s.construction.contains(id)) {
        const auto& project=s.construction.at(id);
        return {{"type",buildTypeName(s,project.type)},{"owner",nationName(s,project.owner)},{"project",true}};
    }
    return {};
}

O rollContext(const State& s,const ChanceRequest& request) {
    O info;
    if (!request.dice.empty()) info["sides"]=num(request.dice.front().sides);
    if (request.purpose=="world_income") {
        info["before"]=num(income(s,request.nation));
        info["ceiling"]=num(ceiling(s,request.nation));
    }
    if (request.purpose=="world_game_end") {
        const auto tally=score(s);
        for (const auto* field:{"leader","lost_capitals","threshold"}) info[field]=tally.require(field);
    }
    if (request.purpose=="warlord_alignment") {
        const auto& data=pendingPolitical(s,request.continuation);
        for (const auto* field:{"warlord","ccp_neighbor","dadao_neighbor"}) info[field]=data.require(field);
    }
    if (request.purpose=="world_force_strait" || request.purpose=="world_coastal_fire") {
        const auto& data=pendingPolitical(s,request.continuation);
        A targets;
        for (const auto& target:data.require("targets").asArray())
            targets.emplace_back(rollSubject(s,target.asString()));
        info["targets"]=std::move(targets);
        info["threshold"]=num(3);
    }
    if (request.purpose=="naval_port_capture") {
        info["ship"]=rollSubject(s,request.continuation);
        info["threshold"]=num(10);
    }
    if (request.purpose=="politics_surrender_queues" || request.purpose=="world_french_surrender") {
        const auto& data=pendingPolitical(s,request.continuation);
        A subjects;
        for (const auto* key:{"ships","projects"})
            if (const auto* items=data.find(key))
                for (const auto& item:items->asArray()) subjects.emplace_back(rollSubject(s,item.asString()));
        if (const auto* groups=data.find("territories"))
            for (const auto& group:groups->asArray()) subjects.emplace_back(O{{"zones",group.require("zones")}});
        info["subjects"]=std::move(subjects);
    }
    if (request.purpose.starts_with("economy_research:")) {
        auto n=nationNumber(s,request.nation);
        const auto tech=technologyNumber(s,request.continuation);
        const auto& stages=s.nations.at(n).technologyStages;
        int stage=stages.contains(tech)?stages.at(tech):0;
        if (stage<4) {
            info["technology"]=request.continuation;
            info["stage"]=num(stage+1);
            info["threshold"]=num(s.definition->catalog->technology(tech).thresholds[stage]);
            info["high"]=option(s,"research").asString()=="high";
        }
    }
    if (request.purpose=="world_diplomacy" || request.purpose=="world_anti_diplomacy") {
        const auto& context=pendingPolitical(s,request.continuation);
        info["target"]=context.require("target");
        info["stage"]=context.require("stage");
        info["threshold"]=num(2);
        if (const auto* who=context.find("rival")) info["rival"]=*who;
    }
    if (request.purpose=="recruitment_roll" || request.purpose=="influence_roll") {
        const auto& parameters=pendingPolitical(s,request.continuation);
        info["threshold"]=parameters.require("threshold");
        if (const auto* target=parameters.find("target")) {
            info["target"]=*target;
            info["spend"]=parameters.require("spend");
        } else {
            A territories;
            for (const auto z:recruitmentTerritories(s,nationNumber(s,request.nation)))
                territories.emplace_back(zoneName(s,z));
            info["territories"]=std::move(territories);
        }
    }
    const auto battle=s.battles.find(request.continuation);
    if (battle==s.battles.end()) return info;
    const auto& b=battle->second;
    info["zone"]=zoneName(s,b.zone);
    if (request.purpose=="naval_movement_slip" || request.purpose=="naval_raider_discovery") {
        const bool moving=request.purpose=="naval_movement_slip";
        const auto bonus=moving?raiderSlipModifiers(s,b):raiderDiscoveryModifiers(s,b);
        info["bonuses"]=A{num(bonus.raider),num(bonus.pursuers)};
        // A movement plan can disappear on success. It is not a battle.
        if (moving) return info;
    }
    info["battle"]=b.id;
    // A reaction can open and finish between two public positions. Record
    // the participants before firing, even when a hit leaves no decision.
    if (b.flags.value(mark::naval_movement_immediate) || b.flags.value(mark::air_mission)) {
        A attackers,defenders;
        for (const auto& id:b.attackers) attackers.emplace_back(id);
        for (const auto& id:b.defenders) defenders.emplace_back(id);
        info["forces"]=O{{"attacker",nationName(s,b.attacker)},{"defender",nationName(s,b.defender)},
                         {"attackers",std::move(attackers)},{"defenders",std::move(defenders)}};
    }
    info["stage"]=b.stage;
    if (request.purpose=="land_combat_roll" && b.data.find("rolling_phase"))
        info["stage"]=b.data.require("rolling_phase");
    if (auto r=b.data.find("round")) info["round"]=*r;
    if (request.purpose=="naval_shore_dispute") info["contestants"]=b.data.require("shore_disputing_nations");
    if (request.purpose=="naval_casualty_dispute" || request.purpose=="land_casualty_dispute")
        info["contestants"]=b.data.require(request.purpose=="naval_casualty_dispute"?
            "naval_disputing_nations":"disputing_nations");
    if (request.purpose=="naval_port_aa" || request.purpose=="air_facility_aa" || request.purpose=="air_rocket_aa") {
        const auto threshold=request.purpose=="naval_port_aa"?portAirDefenseThreshold:aaThreshold(s,b);
        info["fire"]=A(request.dice.size(),V(O{{"nation",nationName(s,b.defender)},{"type","anti_aircraft_fire"},
                                               {"threshold",num(threshold)},{"side","defender"}}));
        return info;
    }
    const Id key=request.purpose=="land_combat_roll"?"shots":request.purpose=="naval_combat_roll"?"naval_shots":
        request.purpose=="air_interception_roll"?"air_shots":request.purpose=="naval_shore_roll"?"shore_shots":"";
    if (key.empty() || !b.data.find(key)) return info;
    A lines;
    for (const auto& shot:b.data.require(key).asArray()) {
        O line{{"threshold",shot.require("threshold")}};
        if (const auto* victim=shot.find("victim_attacker"))
            line["side"]=victim->asBool()?"defender":"attacker";
        if (const auto* bonus=shot.find("asw_sub_bonus"); bonus && bonus->asInt()>0) {
            const auto& eligible=shot.require("eligible").asArray();
            line["submarine_target"]=std::any_of(eligible.begin(),eligible.end(),[&](const V& item) {
                const auto it=s.units.find(item.asString());
                return it!=s.units.end() && s.definition->catalog->unit(it->second.type).classes.contains(knownUnitClasses(s).submarine);
            });
        }
        if (const auto* country=shot.find("nation")) line["nation"]=*country;
        if (const auto* shooter=shot.find("unit")) {
            const auto& id=shooter->asString();
            if (s.units.contains(id)) {
                const auto& u=s.units.at(id);
                line["type"]=unitTypeName(s,u.type);
                line["nation"]=nationName(s,u.owner);
            } else if (s.facilities.contains(id)) line["type"]=facilityTypeName(s,s.facilities.at(id).type);
            else if (id=="kamikaze") line["type"]="kamikaze";
        }
        if (!line.contains("nation") && key=="shore_shots") {
            const bool incoming=shot.require("owner").asString()==nationName(s,b.attacker);
            line["nation"]=nationName(s,incoming?b.defender:b.attacker);
            line["side"]=incoming?"defender":"attacker";
            line["type"]=incoming?(shot.find("target")?"kamikaze":"coastal_artillery"):"shore_bombardment";
        } else if (key=="air_shots") {
            const bool defending=shot.require("target").asString()=="attacker";
            line["nation"]=nationName(s,defending?b.defender:b.attacker);
            line["side"]=defending?"defender":"attacker";
            line["type"]="interception";
        }
        for (const auto& k:{"low_morale","asw_sub_bonus","target"})
            if (const auto* v=shot.find(k);v && !v->isString()) line[k]=*v;
        lines.emplace_back(std::move(line));
    }
    if (lines.size()==request.dice.size()) info["fire"]=std::move(lines);
    return info;
}

// Some outcomes depend on more than the face (a production ceiling, a
// surrendered power, a captured port). Record the ruling when it happens.
void rollResult(const State& s,const ChanceRequest& request,const V& context,O& info) {
    const auto& kind=request.purpose;
    if (kind=="world_income") info["after"]=num(income(s,request.nation));
    if (kind=="world_game_end") info["modified"]=s.world.at("end_roll").require("modified");
    if (kind=="warlord_alignment" || kind=="influence_roll") {
        const auto n=nationNumber(s,info.at(kind=="influence_roll"?"target":"warlord").asString());
        if (auto owner=s.nations.at(n).controllerNation) info["recipient"]=nationName(s,*owner);
    }
    if (kind=="naval_port_capture" && s.units.contains(request.continuation))
        info["recipient"]=nationName(s,s.units.at(request.continuation).owner);
    if (info.contains("subjects")) {
        A recipients;
        for (const auto* key:{"ships","projects"})
            if (const auto* items=context.find(key))
                for (const auto& item:items->asArray()) {
                    const auto row=rollSubject(s,item.asString());
                    recipients.emplace_back(row.contains("owner")?row.at("owner"):V(nullptr));
                }
        if (const auto* groups=context.find("territories"))
            for (const auto& group:groups->asArray()) {
                const auto z=zoneNumber(s,group.require("zones").asArray().front().asString());
                const auto n=s.territories.at(z).possessor;
                recipients.emplace_back(n?nationName(s,*n):Id{});
            }
        info["recipients"]=std::move(recipients);
    }
}

void settle(Engine& e,A& events) {
    for (int steps=0;steps<1024;++steps) {
        const auto& s=e.state();
        if (s.terminal) return;
        if (s.chance) {
            auto request=*s.chance;
            V context;
            if (request.purpose=="world_convoy" || request.purpose=="world_convoy_defense" ||
                request.purpose=="world_interdiction" || request.purpose=="world_interdict_escort" ||
                request.purpose=="world_french_surrender" || request.purpose=="politics_surrender_queues")
                context=pendingPolitical(s,request.continuation);
            auto details=rollContext(s,request);
            e.resolveChance();
            const auto& event=e.state().history[e.state().history.size()-1];
            const auto& outcome=event.payload.require("outcome");
            details["kind"]="roll";
            details["purpose"]=request.purpose;
            details["nation"]=request.nation;
            details["faces"]=outcome.require("faces");
            A values;
            for (auto v:effectiveResults(request,outcomeFromJson(outcome))) values.push_back(num(v));
            details["values"]=std::move(values);
            rollResult(e.state(),request,context,details);
            if (!context.isNull() && context.find("sea")) {
                details["sea"]=context.require("sea");
                if (request.purpose=="world_convoy") details["raids"]=context.require("raids");
                else if (request.purpose=="world_convoy_defense") details["shots"]=context.require("shots");
                else {
                    details["shipment"]=context.require("type");
                    details["interdiction"]=context.require(request.purpose=="world_interdiction"?"chosen":"return_fire");
                }
            }
            events.emplace_back(std::move(details));
        } else if ((s.clock.incomeCollected || vacantTurn(s)) && s.decisions.empty()) {
            auto m=e.legalActionMenu();
            if (m->size()!=1 || m->front().kind!="end_phase") throw std::runtime_error("Missing turn handoff");
            e.step(m->front());
        } else return;
    }
    throw std::runtime_error("Chance sequence did not settle");
}

V response(Engine& e,A events) {
    settle(e,events);
    const auto& s=e.state();
    const auto options=menu(e);
    if (!s.terminal && options.asArray().empty()) throw std::runtime_error("No legal move after order");
    return O{{"snapshot",snapshot(e)},{"actions",options},{"events",std::move(events)}};
}

std::uint64_t seedOf(const V& input) {
    const auto& text=input.require("seed").asString();
    std::uint64_t n=0;
    const auto [p,ec]=std::from_chars(text.data(),text.data()+text.size(),n);
    if (ec!=std::errc{} || p!=text.data()+text.size()) throw std::runtime_error("Invalid seed");
    return n;
}

// Show one route on the current board, before choosing a specific order
// or resolving interdiction. This query is read-only on the live position.
V trace(const State& s,const V& input) {
    const auto country=nationNumber(s,input.require("nation").asString());
    const auto place=zoneNumber(s,input.require("zone").asString());
    const bool land=s.territories.contains(place);
    const auto supply=supplyRoute(s,country,place);
    O report{{"connected",supply.connected},{"cut",!land && navalSupplyCut(s,country,place)},
             {"blocked",!land && seaBlockaded(s,country,place)}};
    A path,ports;
    for(auto step:supply.zones)path.emplace_back(zoneName(s,step));
    for(const auto& id:supply.facilities)ports.emplace_back(id);
    report["path"]=std::move(path);
    report["ports"]=std::move(ports);
    if (land) {
        report["home"]=nationFaction(s,country).homeZones.contains(place);
        report["held"]=heldSinceTurnStart(s,country,place);
        const auto& geography=s.definition->geography.require("rail_geography");
        const auto& name=zoneName(s,place);
        const auto* status=geography.require("unassigned").find(name);
        if (geography.require("memberships").require(name).isString() ||
            (status && status->require("status").asString()!="not_applicable"))report["region"]=railRegion(s,place);
    }
    return report;
}

// Eligibility and timing differ. The seat menu owns the actual declaration
// button, including priority windows. This read-only query explains the rule.
V declarations(const State& s,const V& input) {
    const auto who=nationNumber(s,input.require("nation").asString());
    O result;
    for (const auto& [n,other]:s.nations) {
        if (n==who || other.powerStatus!="major" || s.politics.surrendered.contains(n) ||
            other.gameFlags.value(mark::incorporated)) continue;
        const auto check=mayDeclareWar(s,who,n);
        result[nationName(s,n)]=check.allowed ? Id{} : check.reason;
    }
    A home;
    for (const auto z:nationFaction(s,who).homeZones) home.emplace_back(zoneName(s,z));
    return O{{"targets",std::move(result)},{"home",std::move(home)}};
}

// Stop at the next chance node or response. Never reveal a die face, a
// proposed response menu, a private key or any part of the random stream.
V preview(const State& before,const State& after) {
    A wars,payments,rolls;
    for (const auto& [id,n]:after.nations) {
        if (!before.nations.contains(id)) continue;
        const auto& old=before.nations.at(id);
        const auto& who=nationName(after,id);
        A enemies;
        for (const auto enemy:n.atWarWith) {
            if (old.atWarWith.contains(enemy) || id>=enemy) continue;
            enemies.push_back(nationName(after,enemy));
        }
        if (!enemies.empty())wars.emplace_back(O{{"nation",who},{"enemies",std::move(enemies)}});
        if (!n.treasury || !old.treasury)continue;
        O bill{{"nation",who}};
        if (*n.treasury!=*old.treasury)bill["cash"]=num(*n.treasury-*old.treasury);
        const int growth=income(after,who)-income(before,who);
        if (growth)bill["production"]=num(growth);
        if (bill.size()>1)payments.emplace_back(std::move(bill));
    }
    if (after.chance && after.chance->purpose=="world_income")
        rolls.emplace_back(O{{"nation",after.chance->nation},{"dice",num(static_cast<int>(after.chance->dice.size()))},
                             {"sides",num(after.chance->dice.front().sides)}});
    if (after.world.contains("increases"))
        for (const auto& r:after.world.at("increases").asArray())rolls.push_back(r);
    O result{{"wars",std::move(wars)},{"payments",std::move(payments)},{"rolls",std::move(rolls)}};
    if (after.chance) result["rollPending"]=true;
    if (after.chance && (after.chance->purpose=="influence_roll" || after.chance->purpose=="recruitment_roll"))
        result["attempt"]=rollContext(after,*after.chance);
    else if (after.chance && !after.chance->dice.empty() && after.chance->purpose!="world_income")
        result["throw"]=O{{"count",num(static_cast<int>(after.chance->dice.size()))},
                          {"sides",num(after.chance->dice.front().sides)}};
    if (!after.decisions.empty()) {
        result["decision"]=after.decisions.back().kind;
        result["responder"]=after.decisions.back().nation;
    }
    return result;
}

// The ordinary fleet picker produces the legal paths only after the ships
// have been added. Assemble on a copy so that looking at a destination or
// cancelling a drag never opens a decision or consumes an order.
Engine assemble(const Engine& game, const V& fleet) {
    auto next=game.clone();
    bool first=true;
    for (const auto& unit:fleet.asArray()) {
        const auto menu=next.legalActionMenu();
        const auto choice=std::find_if(menu->begin(),menu->end(),[&](const Action& a) {
            return a.kind==(first?"naval_start_move":"naval_force_add") &&
                   a.parameters.require("unit").asString()==unit.asString();
        });
        if (choice==menu->end()) throw std::runtime_error("Ship no longer available to this fleet");
        next.step(*choice);
        first=false;
    }
    if (first) throw std::runtime_error("Missing ships");
    return next;
}

V transact(std::optional<Engine>& current,const std::filesystem::path& folder,const V& input) {
    const auto& op=input.require("op").asString();
    if (op=="open") {
        auto settings=input.find("settings");
        auto start=loadWorld(folder, settings?settings->asObject():O{});
        if (const auto* seats=input.find("seats")) assignSeats(start,seats->asObject());
        auto game=Engine::start(std::move(start),worldRules(),seedOf(input));
        auto result=response(game,{}).asObject();
        result["table"]=tableSettings(game.state());
        result["definition"]=game.state().definition->fingerprint;
        current=std::move(game);
        return result;
    }
    if (!current) throw std::runtime_error("No game");
    if (op=="save") return game::json::parse(current->serialize(false));
    if (op=="restore") {
        auto game=Engine::restore(current->state().definition,worldRules(),canonicalJson(input.require("save")));
        auto result=response(game,{});
        current=std::move(game);
        return result;
    }
    if (op=="read") return response(*current,{});
    if (op=="supply" || op=="declarations") {
        const auto& state=current->state();
        if (input.require("key").asString()!=state.planningKey()) throw std::runtime_error("Stale position query");
        return op=="supply" ? trace(state,input) : declarations(state,input);
    }
    if (op!="select" && op!="preview" && op!="fleet") throw std::runtime_error("Unknown command");
    if (input.require("key").asString()!=current->state().planningKey()) throw std::runtime_error("Stale order");
    if (op=="fleet") {
        auto plan=assemble(*current,input.require("fleet"));
        A routes;
        const auto menu=plan.legalActionMenu();
        for (const auto& a:*menu)
            if (a.kind=="naval_route")
                routes.emplace_back(O{{"id",a.id},{"kind",a.kind},{"nation",a.nation},
                                      {"params",a.parameters},{"interrupt",false}});
        return routes;
    }
    const auto interrupts=input.require("interrupt").asBool();
    const auto& id=input.require("id").asString();
    const auto* fleet=input.find("fleet");
    auto next=fleet?assemble(*current,*fleet):current->clone();
    const auto choices=interrupts?next.legalInterruptMenu():next.legalActionMenu();
    const auto item=std::find_if(choices->begin(),choices->end(),[&](const auto& a){return a.id==id;});
    if (item==choices->end()) throw std::runtime_error("Action not in this menu");
    if (fleet && item->kind!="naval_route") throw std::runtime_error("Choose a sailing order");
    if (item->nation!=input.require("nation").asString()) throw std::runtime_error("Nation mismatch");
    if (interrupts) next.interrupt(*item); else next.step(*item);
    if (op=="preview") return preview(current->state(),next.state());
    auto result=response(next,{});
    current=std::move(next);
    return result;
}
} // namespace

int main(int argc,char** argv) {
    if (argc!=2) { std::cerr<<"Use the world server to start a game.\n";return 2; }
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    for (std::optional<Engine> game;std::cin.good();) {
        std::string line;
        if (!std::getline(std::cin,line)) break;
        try {
            auto body=transact(game,argv[1],game::json::parse(line));
            std::cout<<canonicalJson(V(O{{"result",std::move(body)}}))<<'\n'<<std::flush;
        } catch (const std::exception& error) {
            std::cout<<canonicalJson(V(O{{"error",error.what()}}))<<'\n'<<std::flush;
        }
    }
}
