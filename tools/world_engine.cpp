// Line-delimited JSON between the local room server and a single world game.
// Clients may select a menu entry. Dice, private state and checkpoints stay here.
#include "game/world.hpp"
#include "game/campaign_audit.hpp"
#include "game/naval.hpp"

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
            {"surrendered",s.politics.surrendered.contains(n)},{"components",components}};
        if (t.treasury) entry["cash"]=num(*t.treasury);
        if (s.politics.capitals.contains(n)) entry["capital"]=zoneName(s,s.politics.capitals.at(n));
        if (s.world.contains("control:"+id)) entry["defender"]=text(s,"control:"+id);
        if (isWarlord(id) && !t.controllerNation) entry["defender"]="kmt";
        nations[id]=std::move(entry);
    }
    for (const auto& [id,u]:s.units) {
        O row{{"owner",nationName(s,u.owner)},{"zone",zoneName(s,u.zone)},{"type",unitTypeName(s,u.type)},
              {"move",num(u.movementRemaining.value_or(0))}};
        if(u.damage) row["damage"]=num(u.damage);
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
    for (const auto& [id,r]:s.rails) {
        O ends;
        for (const auto& [z,d]:r.damageByEndpoint) ends[zoneName(s,z)]=num(d);
        rails[id]=std::move(ends);
    }
    for (const auto& [id,b]:s.battles) {
        A attacking,defending;
        for (const auto& u:b.attackers) attacking.emplace_back(u);
        for (const auto& u:b.defenders) defending.emplace_back(u);
        battles[id]=O{{"zone",zoneName(s,b.zone)},{"stage",b.stage},{"attacker",nationName(s,b.attacker)},
            {"defender",nationName(s,b.defender)},{"attackers",attacking},{"defenders",defending}};
    }
    for (const auto& [id,b]:s.construction) {
        A costs; for (int c:b.remainingPayments) costs.push_back(num(c));
        O row{{"owner",nationName(s,b.owner)},{"type",buildTypeName(s,b.type)},{"paid",num(b.paidIpp)},
              {"position",num(b.queuePosition)},{"remaining",costs},{"site",b.site.value_or("")}};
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
    result["world"]=s.world;
    result["highResearch"]=option(s,"research").asString()=="high";
    result["kamikaze"]=O{{"remaining",num(kamikazeAvailable(s))},{"spent",num(get(s,"kamikaze_total"))},
                            {"range",s.definition->rules.require("kamikaze_range")}};
    result["nations"]=std::move(nations);result["land"]=std::move(land);
    result["units"]=std::move(units);result["facilities"]=std::move(facilities);
    result["construction"]=std::move(builds);result["battles"]=std::move(battles);
    result["railroads"]=std::move(rails);result["truce"]=s.politics.chineseTruce;
    return result;
}

V menu(const Engine& e) {
    const auto& s=e.state();
    A list;
    auto append=[&](const auto& source,bool interrupt) {
        for (const auto& a:*source) {
            O row{{"kind",a.kind},{"nation",a.nation},{"player",a.player},{"params",a.parameters},
                  {"id",a.id},{"interrupt",interrupt}};
            if (auto r=a.parameters.find("row")) {
                const auto& catalog=*s.definition->catalog;
                const auto& offer=catalog.row(r->asString());
                row["type"]=catalog.buildTypeName(offer.type);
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

void settle(Engine& e,A& events) {
    for (int steps=0;steps<1024;++steps) {
        const auto& s=e.state();
        if (s.terminal) return;
        if (s.chance) {
            auto request=*s.chance;
            V raid;
            if (request.purpose=="world_convoy" || request.purpose=="world_convoy_defense" ||
                request.purpose=="world_interdiction" || request.purpose=="world_interdict_escort")
                raid=pendingPolitical(s,request.continuation);
            e.resolveChance();
            const auto& event=e.state().history[e.state().history.size()-1];
            O details{{"kind","roll"},{"purpose",request.purpose},{"nation",request.nation},
                      {"faces",event.payload.require("outcome").require("faces")}};
            if (!raid.isNull()) {
                details["sea"]=raid.require("sea");
                if (request.purpose=="world_convoy") details["raids"]=raid.require("raids");
                else if (request.purpose=="world_convoy_defense") details["shots"]=raid.require("shots");
                else {
                    details["shipment"]=raid.require("type");
                    details["interdiction"]=raid.require(request.purpose=="world_interdiction"?"chosen":"return_fire");
                }
            }
            events.emplace_back(std::move(details));
        } else if (s.clock.incomeCollected && s.decisions.empty()) {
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

V transact(std::optional<Engine>& current,const std::filesystem::path& folder,const V& input) {
    const auto& op=input.require("op").asString();
    if (op=="open") {
        auto settings=input.find("settings");
        auto start=loadWorld(folder, settings?settings->asObject():O{});
        if (const auto* seats=input.find("seats")) assignSeats(start,seats->asObject());
        auto game=Engine::start(std::move(start),worldRules(),seedOf(input));
        auto result=response(game,{}).asObject();
        result["table"]=game.state().definition->rules.require("table");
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
    if (op!="select") throw std::runtime_error("Unknown command");
    if (input.require("key").asString()!=current->state().planningKey()) throw std::runtime_error("Stale order");
    const auto interrupts=input.require("interrupt").asBool();
    const auto& id=input.require("id").asString();
    const auto choices=interrupts?current->legalInterruptMenu():current->legalActionMenu();
    const auto item=std::find_if(choices->begin(),choices->end(),[&](const auto& a){return a.id==id;});
    if (item==choices->end()) throw std::runtime_error("Action not in this menu");
    if (item->nation!=input.require("nation").asString()) throw std::runtime_error("Nation mismatch");
    auto next=current->clone();
    if (interrupts) next.interrupt(*item); else next.step(*item);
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
