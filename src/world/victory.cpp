#include "internal.hpp"
#include <deque>

namespace game::campaign::world {
namespace {
const std::vector<Id> atlantic{"land_denmark","land_ger_western_germany","land_neu_netherlands",
    "land_neu_belgium","land_fra_picardy","land_fra_normandy","land_fra_aquitaine"};
const std::vector<Id> pacific{"land_guam","land_usa_midway","land_usa_wake_island","land_usa_attu_and_kiska"};
const std::vector<Id> indochina{"land_burma","land_siam","land_cochinchina","land_annam_tonkin","land_british_malaya"};
const std::vector<Id> eastAfrica{"land_eritrea","land_abyssinia","land_italian_somaliland"};
const std::vector<Id> manchuria{"land_manchuria_rehe","land_manchuria_northern","land_manchuria_western","land_manchuria_eastern"};

const std::vector<Id> europe{"land_pol_warsaw","land_rom_central_romania"};
const std::vector<Id> italianEmpire{"land_albania","land_cyprus","land_malta","land_gre_crete",
    "land_gre_macedonia","land_gre_peloponnese","land_gre_thessaly"};
const std::vector<Id> commonwealthBases{"land_gibraltar","land_malta","land_lower_egypt","land_cape_town","land_british_malaya"};
const std::vector<Id> resources{"land_borneo","land_java","land_sumatra"};

bool holds(const State& s,const Id& who,const std::vector<Id>& zones) {
    return std::all_of(zones.begin(),zones.end(),[&](const Id& z){
        auto n=owner(s,z);
        return n && (commonwealth(who) ? commonwealth(s,*n) : nationName(s,*n)==who);
    });
}

bool africanRail(const State& s) {
    const auto start=zone(s,"land_lower_egypt"),finish=zone(s,"land_cape_town");
    std::deque<ZoneId> todo{start};
    NumberSet<ZoneId> seen;
    while (!todo.empty()) {
        auto z=todo.front();todo.pop_front();
        auto holder=s.territories.at(z).possessor;
        if (!holder || !commonwealth(s,*holder) || !seen.insert(z).second) continue;
        if (z==finish) return true;
        for (auto next:mapNeighbors(s,z))
            if (s.territories.contains(next) && !seen.contains(next) && railUndamaged(s,z,next)) todo.push_back(next);
    }
    return false;
}
bool garrisoned(const State& s,const Id& name) {
    const auto germany=nation(s,"germany");
    const auto z=zone(s,name);
    return std::any_of(s.units.begin(),s.units.end(),[&](const auto& entry){
        const auto& u=entry.second;
        return u.zone==z && !u.carriedBy && u.owner==germany && unitClass(s,u,knownUnitClasses(s).land);
    });
}
bool fighting(const State& s,const Id& who,const Id& alliance) {
    for (auto enemy:s.nations.at(nation(s,who)).atWarWith)
        if (active(s,enemy) && side(s,enemy,alliance) && major(s,enemy)) return true;
    return false;
}

const std::vector<Id>& technologiesFor(const Id& who) {
    static const std::vector<Id> soviet{"strategic_rockets","jet_fighters"};
    static const std::vector<Id> american{"strategic_rockets","jet_fighters","long_range_aircraft","heavy_strategic_bombers"};
    return who=="ussr"?soviet:american;
}
bool supremacy(const State& s,const Id& who) {
    const auto& techs=technologiesFor(who);
    return std::all_of(techs.begin(),techs.end(),[&](const Id& tech){
        return hasTechnology(s,nation(s,who),technologyNumber(s,tech));
    });
}

std::vector<Id> sovietCities(const State& s,const Id& who={}) {
    std::vector<Id> cities;
    for (auto z:nationFaction(s,nation(s,"ussr")).homeZones)
        if (mapNode(s,z).require("is_city").asBool() &&
            (who.empty() || s.territories.at(z).possessor==nation(s,who))) cities.push_back(zoneName(s,z));
    return cities;
}
bool allSovietCities(const State& s) {
    for (auto z:nationFaction(s,nation(s,"ussr")).homeZones)
        if (mapNode(s,z).require("is_city").asBool() && s.territories.at(z).possessor!=nation(s,"ussr"))
            return false;
    return true;
}

bool inPacific(const State& s,const UnitState& u) {
    if (zoneName(s,u.zone).starts_with("sea_p")) return true;
    if (const auto id=u.gameFlags.argumentAfter(mark::in_port))
        for (auto sea:navalFacilitySeaZones(s,*id)) if (zoneName(s,sea).starts_with("sea_p")) return true;
    return false;
}

std::map<Id,int> fleet(const State& s) {
    std::map<Id,int> weights;
    for (const auto& [id,u]:s.units) {
        if (u.damage || !unitClass(s,u,knownUnitClasses(s).capital_ship) || !inPacific(s,u)) continue;
        const int w=unitTypeName(s,u.type).starts_with("heavy_")?2:1;
        weights[nationName(s,u.owner)]+=w;
        if (side(s,u.owner,"allies")) weights["allies"]+=w;
    }
    return weights;
}

struct Objective { Id nation, label; int points,possible; };
std::vector<Objective> goals(const State& s,std::map<Id,int> weights) {
    bool japan=holds(s,"japan",manchuria);
    bool soviet=holds(s,"ussr",manchuria);
    const bool buffer=holds(s,"ussr",europe);
    const bool lebensraum=sovietCities(s,"germany").size()>=3;
    auto rate=[&](const Id& who){return incomeRate(s,nation(s,who)).total;};
    const auto won=[&](const Id& who){return text(s,"spain")==who && !get(s,"madrid_lost");};
    bool worldPower=active(s,"france") && fighting(s,"france","axis") &&
        (option(s,"world_power").asString()=="war" || owns(s,"france","land_fra_paris"));
    const auto& ccp=s.nations.at(nation(s,"ccp")).gameFlags;
    const bool oneChina=ccp.value(mark::objective_one_china) && (option(s,"one_china").asString()=="printed" ||
        (s.politics.surrendered.contains(nation(s,"kmt"))?ccp.value(mark::one_china_bonus_eligible_at_surrender)!=0:
        !possessedLand(s,nation(s,"ccp")).empty()));
    const bool expansion=(soviet && owns(s,"ussr","land_usr_south_sakhalin")) ||
        (option(s,"pacific_expansion").asString()=="opponent" && get(s,"pacific_secured"));
    return {
        {"germany","Festung Europa",get(s,"atlantic_wall"),1},
        {"germany","Lebensraum",lebensraum?2:get(s,"permanent:lebensraum"),2},
        {"germany","Spanish Civil War",won("spanish_nationalists"),1},
        {"japan","Pacific Buffer Zone",holds(s,"japan",pacific),1},
        {"japan","Kidō Butai",weights["japan"]>weights["allies"] && fighting(s,"japan","allies"),1},
        {"japan","Access to Resources",japan && holds(s,"japan",resources),1},
        {"japan","Asia for Asians",holds(s,"japan",indochina),1},
        {"italy","Impero Italiano",holds(s,"italy",italianEmpire),1},
        {"italy","Africa Orientale Italiana",holds(s,"italy",eastAfrica),1},
        {"great_britain","African Colonialism",africanRail(s),1},
        {"great_britain","The Sun Never Sets",holds(s,"great_britain",commonwealthBases)?2:0,2},
        {"france","A World Power",worldPower?2:(get(s,"liberated_france")?1:0),2},
        {"kmt","Chinese Civil War",major(s,nation(s,"kmt")),1},
        {"usa","Sphere of Influence",holds(s,"usa",pacific),1},
        {"usa","Big Blue Fleet",weights["usa"]>0 && weights["usa"]>=2*weights["japan"],1},
        {"usa","Triumph of Capitalism",atWar(s,"usa") && rate("great_britain")+rate("usa")>2*rate("ussr"),1},
        {"usa","American Technological Supremacy",supremacy(s,"usa"),1},
        {"ccp","Chinese Civil War",major(s,nation(s,"ccp")),1},
        {"ccp","One China",oneChina,1},
        {"ussr","Pacific Expansion",expansion,1},
        {"ussr","Winter War",owns(s,"ussr","land_fin_helsinki"),1},
        {"ussr","Rapid Industrialization",get(s,"rapid",1),1},
        {"ussr","Soviet Technological Supremacy",supremacy(s,"ussr"),1},
        {"ussr","Spanish Civil War",won("spanish_republicans"),1},
        {"ussr","Access to the Mediterranean",owns(s,"ussr","land_tur_istanbul"),1},
        {"ussr","European Buffer Zone",buffer?2:get(s,"permanent:europe"),2}
    };
}

bool eligible(const State& s,NationId n) {
    if (!active(s,n)) return false;
    for (auto enemy:s.nations.at(n).atWarWith)
        if (active(s,enemy) && major(s,enemy)) return true;
    return false;
}
int threshold(int turn) {
    return turn<17?0:turn==17?1:turn==18?2:turn==19?3:turn==20?5:6;
}
int lostCapitals(const State& s) {
    int lost=0;
    for (const auto& [id,spec]:setup(s).require("participants").asObject())
        if (const auto* capital=spec.find("capital")) {
            const auto now=owner(s,capital->asString());
            if (now && (s.nations.at(nation(s,id)).atWarWith.contains(*now) ||
                (id=="france" && get(s,"france_fell") && !side(s,now,"allies")))) ++lost;
        }
    return lost;
}
// Show the live checks as well as the points already secured. For example,
// the Atlantic Wall is judged only at the end of German noncombat movement.
void progress(const State& s,const Objective& obj,O& card) {
    const auto& title=obj.label;
    const auto& who=obj.nation;
    const auto n=nation(s,who);
    std::vector<Id> sites;
    if (title=="Festung Europa") sites=atlantic;
    else if (title=="Lebensraum" || title=="Rapid Industrialization") sites=sovietCities(s);
    else if (title=="Pacific Buffer Zone" || title=="Sphere of Influence") sites=pacific;
    else if (title=="Access to Resources" || title=="Pacific Expansion") {
        sites=manchuria;
        if (who=="japan") sites.insert(sites.end(),resources.begin(),resources.end());
        else sites.push_back("land_usr_south_sakhalin");
    } else if (title=="Asia for Asians") sites=indochina;
    else if (title=="Impero Italiano") sites=italianEmpire;
    else if (title=="Africa Orientale Italiana") sites=eastAfrica;
    else if (title=="African Colonialism") sites={"land_lower_egypt","land_cape_town"};
    else if (title=="The Sun Never Sets") sites=commonwealthBases;
    else if (title=="European Buffer Zone") sites=europe;
    else if (title=="Winter War") sites={"land_fin_helsinki"};
    else if (title=="Access to the Mediterranean") sites={"land_tur_istanbul"};
    else if (title=="A World Power") {
        sites={"land_fra_paris"};
        card["atWar"]=fighting(s,who,"axis");
    } else if (title=="Spanish Civil War") {
        sites={"land_esp_madrid"};
        card["winner"]=text(s,"spain");
        card["lost"]=bool(get(s,"madrid_lost"));
    } else if (title=="Kidō Butai") card["atWar"]=fighting(s,who,"allies");
    else if (title=="Chinese Civil War") {
        int total=0;
        for (auto z:possessedLand(s,n)) total+=effectiveTerritorialIpp(s,z);
        card["landValue"]=num(total);
    } else if (title=="One China") {
        for (auto z:possessedLand(s,nation(s,"kmt")))
            if (chineseHomeCountry(s,z) && !in(zoneName(s,z),{"land_hainan","land_formosa"}))
                sites.push_back(zoneName(s,z));
        card["remaining"]=num(static_cast<int>(sites.size()));
        card["land"]=s.politics.surrendered.contains(nation(s,"kmt")) ?
            bool(s.nations.at(n).gameFlags.value(mark::one_china_bonus_eligible_at_surrender)):!possessedLand(s,n).empty();
    } else if (title.ends_with("Technological Supremacy")) {
        A list;
        for (const auto& tech:technologiesFor(who)) list.emplace_back(tech);
        card["technologies"]=std::move(list);
    }
    if (sites.empty()) return;
    A check;
    for (const auto& id:sites) {
        const auto holder=owner(s,id);
        auto ok=holder && (commonwealth(who)?commonwealth(s,*holder):*holder==n);
        if (title=="Festung Europa") ok=garrisoned(s,id);
        if (title=="Spanish Civil War") ok=obj.points!=0;
        check.emplace_back(O{{"zone",id},{"met",ok}});
    }
    card["sites"]=std::move(check);
}
} // namespace

V score(const State& s) {
    std::map<Id,int> points{{"axis",0},{"allies",0},{"comintern",0}};
    A cities,objectives;
    for (const auto& [z,t]:s.territories) {
        if (!mapNode(s,z).require("is_victory_city").asBool()) continue;
        const bool destroyed=t.flags.value(mark::city_destroyed);
        const bool count=!destroyed && t.possessor && eligible(s,*t.possessor) && s.nations.at(*t.possessor).alliance;
        if (count) ++points[*s.nations.at(*t.possessor).alliance];
        cities.emplace_back(O{{"zone",zoneName(s,z)},{"points",num(count?1:0)},{"destroyed",destroyed}});
    }
    auto weights=fleet(s);
    for (const auto& obj:goals(s,weights)) {
        const auto n=nation(s,obj.nation);
        const bool canScore=eligible(s,n);
        const auto earned=canScore?obj.points:0;
        points[*s.nations.at(n).alliance]+=earned;
        O card{{"nation",obj.nation},{"title",obj.label},{"points",num(earned)},{"eligible",canScore},
               {"qualified",num(obj.points)},{"possible",num(obj.possible)}};
        progress(s,obj,card);
        objectives.emplace_back(std::move(card));
    }
    O fleets;
    for (const Id who:{"japan","usa","allies"}) fleets[who]=num(weights[who]);
    int high=-1;
    Id leader;
    O totals;
    for (const auto& [id,count]:points) {
        totals[id]=num(count);
        if (count>high) {high=count;leader=id;}
        else if (count==high) leader.clear();
    }
    return O{{"totals",totals},{"fleets",fleets},{"leader",leader},{"cities",cities},{"objectives",objectives},
             {"sudden_death",bool(get(s,"sudden_death"))},{"threshold",num(threshold(round(s)))},
             {"lost_capitals",num(lostCapitals(s))},{"winner",text(s,"winner")}};
}

void scoreAtTurnStart(State& s) {
    if (slot(s)=="ussr") {
        s.world["rapid"]=num(allSovietCities(s));
        const int extra=get(s,"rapid")+get(s,"soviet_trade_roll");
        s.world.erase("soviet_trade_roll");
        if (extra) s.world["extra_research"]=num(extra);
    } else s.world.erase("extra_research");
}

void updateGoals(State& s) {
    if (holds(s,"ussr",manchuria) && owns(s,"ussr","land_usr_south_sakhalin"))
        s.world["pacific_secured"]=num(1);
    else for (const Id alliance:{"axis","allies"})
        if (std::all_of(manchuria.begin(),manchuria.end(),[&](const Id& place){return sideHolds(s,alliance,place);}))
            s.world.erase("pacific_secured");
    for (const auto& obj:goals(s,fleet(s))) {
        const auto& id=obj.label;
        if (id=="Lebensraum" && obj.points==2) s.world["permanent:lebensraum"]=num(1);
        if (obj.points && (id=="Asia for Asians" || id=="Africa Orientale Italiana" || id=="African Colonialism"))
            s.world["earned:"+id]=num(1);
        if (id=="European Buffer Zone" && obj.points==2) s.world["permanent:europe"]=num(1);
        if (id=="Kidō Butai" || id=="Big Blue Fleet") s.world["discount:"+obj.nation]=num(obj.points);
        if (id=="Access to Resources" || id=="Pacific Expansion")
            s.world["movement_bonus:"+obj.nation]=num(obj.points);
        if (id=="African Colonialism") s.world["african_rail"]=num(obj.points);
        if (id=="Sphere of Influence" || id=="The Sun Never Sets")
            s.world["naval_bonus:"+obj.nation]=num(obj.points>0);
        if (id=="Triumph of Capitalism") s.world["capitalism"]=num(obj.points);
        if (id=="Impero Italiano" && obj.points) s.world["italian_air_supply"]=num(1);
        if (id=="Access to the Mediterranean") s.world["med_rail"]=num(obj.points);
    }
}

void reviewWall(State& s) {
    if (slot(s)=="germany") s.world["atlantic_wall"]=num(std::all_of(atlantic.begin(),atlantic.end(),
        [&](const Id& name){return garrisoned(s,name);}));
}

void checkVictory(State& s) {
    if (!s.clock.incomeCollected || s.chance || !s.decisions.empty() || !s.battles.empty() ||
        round(s)<17 || s.world.contains("winner") || !once(s,"scored:"+serial(s))) return;
    const auto tally=score(s);
    const auto leader=tally.require("leader").asString();
    if (!get(s,"sudden_death")) {
        if (slot(s)=="usa") roll(s,"usa","game_end");
    } else if (!leader.empty() && !done(s,"end_attempt:"+leader)) {
        Id who=leader=="axis"?"germany":leader=="allies"?"usa":"ussr";
        if (!active(s,who)) {
            for (const auto& candidate:{"great_britain","anzac","france","free_france","kmt"})
                if (active(s,candidate)) {who=candidate;break;}
        }
        offer(s,who,"game_end_choice",{
            choice(s,who,"try_game_end",{{"alliance",leader}}),
            choice(s,who,"defer_game_end",{{"alliance",leader}})});
    }
}

bool victoryAction(State& s,const Action& a) {
    if (a.kind=="world_try_game_end" || a.kind=="world_defer_game_end") {
        release(s,a);
        if (a.kind=="world_try_game_end") {
            used(s,"end_attempt:"+field(a,"alliance"));
            roll(s,a.nation,"game_end");
        }
        return true;
    }
    return false;
}

bool victoryRoll(State& s,const Id& kind,int die) {
    if (kind!="game_end") return false;
    const auto points=score(s);
    const auto leader=points.require("leader").asString();
    const int modified=die-points.require("lost_capitals").asInt();
    s.world["end_roll"]=O{{"face",num(die)},{"modified",num(modified)},
        {"target",points.require("threshold")},{"round",num(round(s))},{"turn",slot(s)}};
    if (modified<=points.require("threshold").asInt()) {
        if (leader.empty()) s.world["sudden_death"]=num(1);
        else s.world["winner"]=leader;
    }
    return true;
}
} // namespace game::campaign::world

namespace game::campaign::world {
namespace {
bool buildingAt(const State& s,ZoneId z,FacilityTypeId type,const Id& border={}) {
    for (const auto& [id,f]:s.facilities)
        if (f.zone==z && f.type==type &&
            (border.empty() || protectedZone(s,z) || f.flags.value(MarkKey(mark::border,border)))) return true;
    return false;
}

void awards(const State& s,std::vector<Action>& out,const Id& who,const Id& name,const Id& piece,const std::vector<Id>& locations,
            bool annual=false,bool own=true) {
    if (annual ? done(s,"award:"+name) : get(s,"award:"+name)) return;
    auto type=buildTypeNumber(s,piece);
    for (const auto& target:locations) {
        auto z=zone(s,target);
        if (own && !owns(s,who,target)) continue;
        const int count=(name=="East Africa militia" || name=="European Buffer Zone infantry")?2:1;
        O p{{"objective",name},{"type",piece},{"zone",target},{"annual",annual},{"count",num(count)}};
        if (type.isFacility()) {
            auto facility=type.facility();
            if (piece=="airbase" && (buildingAt(s,z,facility) || std::any_of(s.construction.begin(),
                s.construction.end(),[&](const auto& item){return item.second.site==target && item.second.type==type;})))
                continue;
            if (piece=="minor_factory" && name.starts_with("Lebensraum") && get(s,"lebensraum:"+target)) continue;
            if (piece=="minor_factory" && option(s,"factory_awards").asString()=="empty") {
                bool filled=false;
                for (const auto& [id,f]:s.facilities)
                    if (f.zone==z && knownFacilityTypes(s).factory(f.type)) filled=true;
                if (filled) continue;
            }
            if (piece=="coastal_artillery" || piece=="fortification") {
                for(auto next:mapNeighbors(s,z)) {
                    if (piece=="coastal_artillery" && s.territories.contains(next)) continue;
                    const Id& border=zoneName(s,next);
                    if (piece=="fortification") {
                        if (buildingAt(s,z,facility,border)) continue;
                        if (std::any_of(s.construction.begin(),s.construction.end(),[&](const auto& item){
                            const auto& pending=item.second;
                            return pending.site==target && pending.type==type &&
                                (protectedZone(s,z) || pending.flags.value(MarkKey(mark::border,border)));
                        })) continue;
                    }
                    p["border"]=border;
                    out.push_back(choice(s,who,"place_award",p));
                    if (protectedZone(s,z)) break;
                }
                continue;
            }
        }
        out.push_back(choice(s,who,"place_award",p));
    }
}

void oneTimeAwards(const State& s,std::vector<Action>& out,const Id& who) {
    const auto n=nation(s,who);
    if (who=="germany" && get(s,"permanent:lebensraum") && get(s,"lebensraum_factories")<2)
        awards(s,out,who,"Lebensraum "+std::to_string(1+get(s,"lebensraum_factories")),
               "minor_factory",sovietCities(s,"germany"));
    if (who=="japan" && get(s,"earned:Asia for Asians")) {
        awards(s,out,who,"Asia for Asians factory","minor_factory",indochina);
        awards(s,out,who,"Asia for Asians base","airbase",indochina);
    }
    if (who=="italy") {
        if (get(s,"italian_air_supply")) {
            std::vector<Id> cities;
            for (auto z:possessedLand(s,n)) if(mapNode(s,z).require("is_city").asBool())cities.push_back(zoneName(s,z));
            awards(s,out,who,"Impero Italiano","airbase",cities);
        }
        if (get(s,"earned:Africa Orientale Italiana")) {
            if (option(s,"east_africa_militia").asString()=="together")
                awards(s,out,who,"East Africa militia","militia",eastAfrica);
            else
                for (const auto key:{"East Africa militia 1","East Africa militia 2"})
                    awards(s,out,who,key,"militia",eastAfrica);
            awards(s,out,who,"East Africa airbase","airbase",eastAfrica);
            awards(s,out,who,"East Africa factory","minor_factory",eastAfrica);
        }
    }
    if (who=="great_britain" && (get(s,"african_rail") || get(s,"earned:African Colonialism"))) {
        std::vector<Id> africa;
        for (auto& [z,t]:s.territories) {
            if (!t.possessor || !commonwealth(s,*t.possessor)) continue;
            const auto& r=s.definition->geography.require("rail_geography").require("memberships").require(zoneName(s,z));
            if (r.isString() && r.asString()=="africa") africa.push_back(zoneName(s,z));
        }
        awards(s,out,who,"African Colonialism","airbase",africa,false,false);
    }
    if (who=="ussr" && get(s,"permanent:europe")) {
        awards(s,out,who,"European Buffer Zone fortification","fortification",{"land_pol_warsaw"});
        awards(s,out,who,"European Buffer Zone infantry","infantry",{"land_rom_central_romania"});
    }
}

void bonusTechnology(State& s,const Id& who, const Id& key, const std::vector<Id>& list) {
    const Id waiting="waiting:"+key;
    if (!active(s,who)) {
        s.world.erase(waiting);
        s.world.erase(key);
        return;
    }
    if (get(s,waiting)) {
        if (date(s)<193907 || slot(s)!=who || s.clock.phase!=Phase::Production) return;
        s.world.erase(waiting);
    }
    std::vector<Action> options;
    int blocked=0;
    const auto& stages=s.nations.at(nation(s,who)).technologyStages;
    for (const auto& tech:list) {
        auto t=technologyNumber(s,tech);
        const auto stage=stages.contains(t)?stages.at(t):0;
        if (stage==4 || get(s,key+":"+tech)) continue;
        if (stage==2 && date(s)<193907) { ++blocked; continue; }
        options.push_back(choice(s,who,"advance_technology",{{"technology",tech},{"offer",key}}));
    }
    if (options.empty()) {
        // Q-072 concerns only advances that the date prevents, never a
        // voluntary decline or a second advance of the same technology.
        const int held=option(s,"blocked_advance").asString()=="wait"?std::min(blocked,get(s,key)):0;
        s.world[key]=num(held);
        if (held) s.world[waiting]=num(1);
        return;
    }
    if (key=="calls_tech") options.push_back(choice(s,who,"decline_technology",{{"offer",key}}));
    offer(s,who,"technology_bonus",std::move(options));
}
} // namespace

void awardActions(const State& s,std::vector<Action>& out) {
    const auto who=slot(s);
    if (!active(s,who)) return;
    const auto n=nation(s,who);
    if (s.clock.phase==Phase::Production && get(s,"extra_research")>0) {
        const auto& country=s.nations.at(n);
        for (auto id:s.definition->catalog->technologies().numbers()) {
            const auto& tech=s.definition->catalog->technology(id);
            if (country.gameFlags.value(MarkKey(mark::economy_researched_round,tech.id))==round(s)) continue;
            auto stage=country.technologyStages.contains(id)?country.technologyStages.at(id):0;
            if (stage==4 || (stage==2 && date(s)<tech.stageThreeFrom)) continue;
            out.push_back(choice(s,who,"research",{{"technology",tech.id}}));
        }
    }
    if (who=="great_britain" && s.clock.phase==Phase::Production && get(s,"calls_placement")==round(s)) {
        for (auto z:possessedLand(s,n)) {
            const auto& name=zoneName(s,z);
            if (home(s,n,z) && get(s,"call:militia")<2)
                out.push_back(choice(s,who,"call_to_arms",{{"type","militia"},{"zone",name}}));
            if (get(s,"call:colonial_infantry")<2 &&
                canPlaceLocal(s,n,unitTypeNumber(s,"colonial_infantry"),z))
                out.push_back(choice(s,who,"call_to_arms",{{"type","colonial_infantry"},{"zone",name}}));
        }
    }
    if (s.clock.phase!=Phase::PlaceUnits) return;
    if (who=="usa" && get(s,"capitalism") && !done(s,"place_in_britain")) {
        auto britain=nation(s,"great_britain");
        for (const auto& [id,project]:s.construction) {
            if (project.owner!=n || !project.remainingPayments.empty() || !project.type.isUnit() ||
                project.flags.value(mark::unit_upgrade) || project.flags.argumentAfter(mark::lend_to) ||
                !project.flags.value(mark::economy_purchased) ||
                s.definition->catalog->unit(project.type.unit()).classes.contains(knownUnitClasses(s).naval)) continue;
            for (const auto& [fid,f]:s.facilities)
                if (knownFacilityTypes(s).factory(f.type) && home(s,britain,f.zone) &&
                    heldSinceTurnStart(s,britain,f.zone,false) && !f.damage && inSupply(s,britain,f.zone) &&
                    !f.flags.value(mark::placed_this_turn) && buildTypeName(s,project.type)!="b_29" &&
                    project.type!=knownUnitTypes(s).militia && politicallyFriendly(s,n,britain))
                    out.push_back(choice(s,who,"place_in_britain",{{"project",id},{"facility",fid},{"zone",zoneName(s,f.zone)}}));
        }
    }
    if (who=="germany" && get(s,"atlantic_wall"))
        for (auto piece:{"coastal_artillery","fortification"}) awards(s,out,who,"Atlantic Wall",piece,atlantic,true);
    if (who=="japan" && holds(s,who,pacific))
        for (auto piece:{"coastal_artillery","fortification"}) awards(s,out,who,"Pacific Buffer Zone",piece,pacific,true);
    if (who=="france" && (option(s,"world_power").asString()=="war" || owns(s,"france","land_fra_paris")) &&
        fighting(s,"france","axis")) {
        std::vector<Id> zones;
        for (auto z:possessedLand(s,n))
            if (heldSinceTurnStart(s,n,z,false) && effectiveTerritorialIpp(s,z)>0) zones.push_back(zoneName(s,z));
        awards(s,out,who,"A World Power","foreign_legion",zones,true);
    }
    if (option(s,"award_timing").asString()=="placement") oneTimeAwards(s,out,who);
}

void grantAwards(State& s) {
    if (s.clock.incomeCollected || s.chance || !s.decisions.empty()) return;
    if (option(s,"award_timing").asString()=="immediate") {
        for (const Id who:{"germany","japan","italy","great_britain","ussr"}) {
            if (!active(s,who)) continue;
            std::vector<Action> options;
            oneTimeAwards(s,options,who);
            if (options.empty()) continue;
            offer(s,who,"objective_award",std::move(options));
            return;
        }
    }
    if (owns(s,"ussr","land_fin_helsinki") && once(s,"winter_awarded")) s.world["winter_tech"]=num(2);
    if (get(s,"winter_tech")>0) {
        bonusTechnology(s,"ussr","winter_tech",{"advanced_artillery","advanced_mechanized_infantry","heavy_armor"});
        if (!s.decisions.empty()) return;
    }
    if (get(s,"calls_tech")>0) {
        bonusTechnology(s,"great_britain","calls_tech",{"anti_submarine_warfare","long_range_aircraft","heavy_strategic_bombers"});
        if (!s.decisions.empty()) return;
    }
    for (const Id who:{"usa","ussr"}) {
        if (!supremacy(s,who) || !active(s,who)) continue;
        const auto n=nation(s,who);
        for (const Id piece:{"b_29","jet_fighter","strategic_rocket"}) {
            if ((piece=="b_29" && who!="usa") || get(s,"supremacy:"+who+":"+piece)) continue;
            std::vector<Action> options;
            for (const auto& [k,f]:s.facilities)
                if (s.territories.at(f.zone).possessor==n && knownFacilityTypes(s).factory(f.type) &&
                    heldSinceTurnStart(s,n,f.zone,false) && !f.damage && !f.flags.value(mark::placed_this_turn) &&
                    !f.flags.value(mark::moved_this_turn) && inSupply(s,n,f.zone) &&
                    (piece!="b_29" || home(s,n,f.zone)))
                    options.push_back(choice(s,who,"supremacy_unit",{{"type",piece},{"zone",zoneName(s,f.zone)},{"facility",k}}));
            if (!options.empty()) {
                offer(s,who,"technological_supremacy",std::move(options));
                return;
            }
        }
    }
}

bool awardChoice(State& s,const Action& a) {
    const auto n=nation(s,a.nation);
    if (a.kind=="world_call_to_arms") {
        const auto& type=field(a,"type");
        increment(s,"call:"+type);
        if (type=="colonial_infantry")
            increment(s,"colonial:"+field(a,"zone")+":"+a.nation+":"+std::to_string(round(s)));
        putPieces(s,n,zone(s,field(a,"zone")),V(O{{type,num(1)}}),unique(s,"call"));
    } else if (a.kind=="world_place_in_britain") {
        const auto& id=field(a,"project");
        const auto type=buildTypeName(s,s.construction.at(id).type);
        used(s,"place_in_britain");
        putPieces(s,n,zone(s,field(a,"zone")),V(O{{type,num(1)}}),unique(s,"capitalism"));
        s.construction.erase(id);
    } else if (a.kind=="world_research") {
        const auto tech=field(a,"technology");
        increment(s,"extra_research",-1);
        s.nations.at(n).gameFlags[MarkKey(mark::economy_researched_round,tech)]=round(s);
        ChanceRequest request;
        request.id=unique(s,"world_research");
        request.purpose="economy_research:"+tech;
        request.continuation=tech;
        request.nation=a.nation;
        request.dice.push_back(DieSpec{12,0,{},0});
        s.chance=std::move(request);
    } else if (a.kind=="world_place_award") {
        if (a.decision) release(s,a);
        const Id key=field(a,"objective"), piece=field(a,"type");
        if (a.parameters.require("annual").asBool()) used(s,"award:"+key);
        else s.world["award:"+key]=num(1);
        if (key.starts_with("Lebensraum")) {
            increment(s,"lebensraum_factories");
            s.world["lebensraum:"+field(a,"zone")]=num(1);
        }
        const auto z=zone(s,field(a,"zone"));
        const int count=a.parameters.require("count").asInt();
        const auto prefix=unique(s,"award");
        const auto pieceOwner=key=="African Colonialism"?s.territories.at(z).possessor.value_or(n):n;
        putPieces(s,pieceOwner,z,V(O{{piece,num(count)}}),prefix);
        if (const auto* border=a.parameters.find("border"))
            for (auto& [id,f]:s.facilities)
                if (id.starts_with(prefix+"_")) f.flags[MarkKey(mark::border,border->asString())]=1;
    } else if (a.kind=="world_supremacy_unit") {
        release(s,a);
        const auto& type=field(a,"type");
        s.world["supremacy:"+a.nation+":"+type]=num(1);
        putPieces(s,n,zone(s,field(a,"zone")),V(O{{type,num(1)}}),unique(s,"technology"));
    } else if (a.kind=="world_advance_technology" || a.kind=="world_decline_technology") {
        release(s,a);
        auto key=field(a,"offer");
        if (a.kind=="world_decline_technology") s.world[key]=num(0);
        else {
            auto name=field(a,"technology");
            const auto tech=technologyNumber(s,name);
            increment(s,key,-1);
            s.world[key+":"+name]=num(1);
            const int stage=++s.nations.at(n).technologyStages[tech];
            if (commonwealth(a.nation))
                for (auto c:{"fec","anzac"}) s.nations.at(nation(s,c)).technologyStages=s.nations.at(n).technologyStages;
            if (stage==4) {
                for (auto& [unitId,u]:s.units) {
                    if (u.owner!=n && !sharesTurn(s,u.owner,n)) continue;
                    const auto ctx=catalogContext(s,u.owner,u.zone);
                    const auto conversions=s.definition->catalog->automaticConversions(u.type,ctx);
                    if (!conversions.empty()) u.type=conversions.front().to.unit();
                    const auto movement=catalogStats(s,u.type,u.damage,u.owner,u.zone).movement;
                    if (!movement || !u.movementAllowance) continue;
                    const int delta=*movement-*u.movementAllowance;
                    u.movementAllowance=movement;
                    if (u.movementRemaining && !u.turnFlags.value(mark::placed_this_turn))
                        u.movementRemaining=std::max(0,*u.movementRemaining+delta);
                }
            }
        }
    } else return false;
    return true;
}
} // namespace game::campaign::world
