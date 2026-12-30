#include "internal.hpp"
#include "game/air.hpp"
#include "game/world_battle.hpp"

#include <limits>

namespace game::campaign::world {
namespace {
Id primary(const Id& name) { return commonwealth(name) ? "great_britain" : name; }
bool axisCause(const State& s,const Id& who) {
    if (get(s,"aggression:"+who)) return true;
    const auto n=nation(s,who);
    for (const auto& [z,t]:s.territories)
        if (t.possessor==n && side(s,originalNation(s,z),"allies") && major(s,originalNation(s,z))) return true;
    return false;
}

bool cominternCause(const State& s) {
    if (get(s,"comintern_attacked_allies")) return true;
    for (const auto& [z,t]:s.territories) if (side(s,t.possessor,"comintern")) {
        auto original=originalNation(s,z);
        if (major(s,original) && side(s,original,"allies")) return true;
        if (t.possessor==knownNations(s).ussr && naturalMinor(s,original) && !sphere(s,z)) return true;
    }
    return false;
}

Id defenderOf(const State& s,NationId attacker,NationId minor) {
    if (!side(s,attacker,"allies")) {
        const auto& members=s.definition->geography.require("rail_geography").require("memberships");
        for (const auto z:nationFaction(s,minor).homeZones) {
            const auto& r=members.require(zoneName(s,z));
            if (r.isString() && (r.asString()=="north_america"||r.asString()=="south_america")) return "usa";
        }
        if (in(nationName(s,minor),{"cuba","haiti","dominican_republic","panama"})) return "usa";
        return "great_britain";
    }
    const auto& distances=s.definition->indexedGeography->hopDistances;
    int best=std::numeric_limits<int>::max();
    Id result="germany";
    for (const Id who:{"germany","italy","japan"}) if (active(s,who))
        for (const auto from:nationFaction(s,nation(s,who)).homeZones)
            for (const auto to:nationFaction(s,minor).homeZones) {
                const int d=distances.at(from.index()).at(to.index());
                if (d>=0 && d<best) { best=d;result=who; }
            }
    return result;
}

void setControl(State& s,NationId minor,NationId controller) {
    auto& m=s.nations.at(minor);
    m.controllerNation=controller;
    m.player=s.nations.at(controller).player;
}

void pairWar(State& s,NationId a,NationId b) {
    if (a==b) return;
    s.nations.at(a).atWarWith.insert(b);
    s.nations.at(b).atWarWith.insert(a);
}

// A new enemy already in an attacked zone defends in the pending battle.
// Sharing an otherwise quiet sea never creates a battle (RB §0.3 pp8–9).
void joinDefense(State& s,NationId attacker,NationId defender) {
    if (s.clock.phase!=Phase::CombatMovement && s.clock.phase!=Phase::Combat) return;
    const auto& c=knownUnitClasses(s);
    for (auto& [key,b]:s.battles) {
        if (b.attacker!=attacker || b.flags.value(mark::finished) || b.data.find(battle::standDown)) continue;
        const bool naval=b.stage=="naval_declared";
        if (naval) {
            if (b.data.find("port_evacuation") || !b.data.find("context") ||
                !in(b.data.require("context").asString(),{"standard","screening"})) continue;
            const auto& alliance=s.nations.at(defender).alliance;
            if (s.clock.phase==Phase::Combat && (!alliance ||
                std::none_of(b.defenders.begin(),b.defenders.end(),[&](const Id& uid) {
                    return s.nations.at(s.units.at(uid).owner).alliance==alliance;
                }))) continue;
        } else if (b.stage!="awaiting_combat_rules" || clash(s,b)) continue;
        auto add=[&](const Id& id){
            if (std::find(b.defenders.begin(),b.defenders.end(),id)==b.defenders.end()) b.defenders.push_back(id);
            if (naval && s.clock.phase==Phase::CombatMovement) s.world["supply:attacked:"+id]=num(1);
        };
        for (const auto& [id,u]:s.units) {
            if (u.owner!=defender || u.zone!=b.zone || u.carriedBy) continue;
            if (naval) {
                if ((!unitClass(s,u,c.naval) && !onMaritimeAirPatrol(s,u)) || escorting(u) ||
                    u.gameFlags.value(mark::submerged) || u.turnFlags.value(mark::submerged)) continue;
                add(id);
                if (unitClass(s,u,c.carrier))
                    for (const auto& child:u.cargo)if (isAircraft(s,s.units.at(child)))add(child);
            } else if (unitClass(s,u,c.land) || (!b.flags.value(mark::attrition) && isAircraft(s,u))) add(id);
        }
    }
}

bool present(const State& s,const Id& name) {
    return active(s,name) && !possessedLand(s,nation(s,name)).empty();
}

void endSpain(State& s) {
    if (!spanishWar(s)) return;
    for (const Id winner:{"spanish_nationalists","spanish_republicans"}) {
        bool controls=true;
        for (const Id z:{"land_esp_galicia_and_leon","land_esp_western_andalucia","land_esp_basque_country",
                         "land_esp_madrid","land_esp_catalonia","land_esp_eastern_andalucia"})
            if (!owns(s,winner,z)) controls=false;
        if (!controls) continue;
        const auto victor=nation(s,winner);
        const auto defeated=nation(s,winner=="spanish_nationalists"?"spanish_republicans":"spanish_nationalists");
        s.world["spain"]=winner;
        s.nations.at(victor).alliance.reset();
        s.nations.at(victor).atWarWith.erase(defeated);
        s.nations.at(defeated).atWarWith.erase(victor);
        std::set<Id> removed;
        for (const auto& [k,u]:s.units) if (u.owner==defeated) removed.insert(k);
        removePoliticalUnits(s,removed);
        for (auto& [z,t]:s.territories)
            if (t.possessor==defeated) t.possessor=victor;
        for (auto& [k,f]:s.facilities)
            if (spanish(nationName(s,originalNation(s,f.zone)))) f.damage=0;
        std::erase_if(s.construction,[&](const auto& entry){
            return entry.second.owner==defeated && entry.second.flags.value(mark::lease_received);
        });
        s.politics.surrendered.insert(defeated);
        return;
    }
}

// A Danish ship still at sea keeps Denmark in play after its last land
// zone is lost. Wait until all related battles are resolved (RCL-088).
void retireMinors(State& s) {
    NumberSet<NationId> present;
    for (const auto& [id,u]:s.units) present.insert(u.owner);
    for (const auto& [z,t]:s.territories) if (t.possessor) present.insert(*t.possessor);
    for (const auto& [id,p]:s.construction)
        if (p.type.isUnit() && !p.flags.value(mark::lease_militia_upgrade)) present.insert(p.owner);
    for (auto& [n,m]:s.nations) {
        if (present.contains(n) || !active(s,n) || m.powerStatus!="minor" || m.treasury) continue;
        const auto& name=nationName(s,n);
        // Dadao can acquire new land through influence. Spain ends its
        // civil war by the six mainland zones, independently of fleet losses.
        if (name=="dadao" || (spanish(name) && spanishWar(s)))continue;
        s.world["eliminated:"+name]=num(1);
        std::erase_if(s.construction,[&](const auto& entry){
            return entry.second.owner==n && entry.second.flags.value(mark::lease_received);
        });
        for (const auto enemy:m.atWarWith)s.nations.at(enemy).atWarWith.erase(n);
        m.atWarWith.clear();
        m.controllerNation.reset();
        m.player.reset();
        s.world.erase("control:"+name);
        for (const auto& actor:s.definition->turnOrder) s.world.erase("diplomacy:"+actor+":"+name);
    }
}

void ordinaryAlignments(State& s) {
    for (const auto& [n,m]:s.nations) {
        const auto& name=nationName(s,n);
        if (m.powerStatus!="minor" || !m.controllerNation || !active(s,n)) continue;
        auto controller=*m.controllerNation;
        if (!active(s,controller) || controller==n || !major(s,controller) ||
            in(name,{"turkey","dadao","siam","mongolia","vichy","free_france","abyssinia",
                     "spanish_nationalists","spanish_republicans"})) continue;
        if (name=="finland" && treaty(s,"moscow")) continue;
        for (const auto enemy:m.atWarWith)
            if (major(s,enemy) && s.nations.at(controller).atWarWith.contains(enemy)) {
                align(s,name,nationName(s,controller));
                break;
            }
    }
}
} // namespace

void assignSeats(State& s,const O& assignments) {
    const auto& powers=setup(s).require("seats").require("6").asObject();
    if (powers.size()!=assignments.size()) throw std::runtime_error("Missing seat assignment");
    for (const auto& [id,v]:assignments)
        if (!powers.contains(id) || v.asInt()<1 || v.asInt()>9 ||
            (commonwealth(id) && v.asInt()!=assignments.at("great_britain").asInt()))
            throw std::runtime_error("Invalid seat assignment");
    s.world["player_seats"]=assignments;
}

// Political eligibility uses an alliance. Consent and disputes belong to the
// humans playing the nations, including a neutral country's interim defender.
Id commander(const State& s,NationId n) {
    if (!s.isWorld()) return politicalPlayer(s,n);
    const auto& id=nationName(s,n);
    Id principal;
    if (id=="free_france") principal="france";
    else if (s.world.contains("control:"+id)) principal=text(s,"control:"+id);
    else if (const auto controller=s.nations.at(n).controllerNation;controller && *controller!=n)
        return commander(s,*controller);
    else if (isWarlord(id)) principal="kmt";
    else if (id=="dadao") principal="japan";
    else principal=id;
    if (s.world.contains("player_seats")) {
        if (const auto* seat=s.world.at("player_seats").find(principal))
            return "seat:"+std::to_string(seat->asInt());
    }
    return principal;
}

bool sharesTurn(const State& s,NationId a,NationId b) {
    return commonwealth(s,a) && commonwealth(s,b);
}

bool allies(const State& s,NationId a,NationId b) {
    if (!active(s,a) || !active(s,b)) return false;
    if (sharesTurn(s,a,b)) return true;
    if (major(s,a) && major(s,b) && s.nations.at(a).alliance==s.nations.at(b).alliance &&
        s.world.contains("partners:"+nationName(s,std::min(a,b))+":"+nationName(s,std::max(a,b)))) return true;
    if (isNation(s,a,"free_france") || isNation(s,b,"free_france")) {
        const auto other=isNation(s,a,"free_france") ? b : a;
        if (major(s,other) && side(s,other,"allies"))
            for (auto enemy:s.nations.at(other).atWarWith) if (side(s,enemy,"axis")) return true;
    }
    return false;
}

bool sphere(const State& s,ZoneId z) {
    if (!s.territories.contains(z) || !naturalMinor(s,originalNation(s,z)) ||
        isWarlord(nationName(s,originalNation(s,z))) || isNation(s,originalNation(s,z),"tannu_tuva")) return false;
    for (const auto x:mapNeighbors(s,z))
        if (nationFaction(s,nation(s,"ussr")).homeZones.contains(x) && passableLandBorder(s,z,x)) return true;
    return false;
}

bool spanishPort(const State& s,NationId n,NationId holder) {
    return controlledBy(s,holder,n) && text(s,"spain")==nationName(s,holder) &&
          (isNation(s,n,"germany") || isNation(s,n,"ussr"));
}

bool limitedAttack(const State& s,NationId attacker,ZoneId z) {
    if (!s.territories.contains(z)) return false;
    const auto holder=s.territories.at(z).possessor;
    if (!holder || *holder==attacker || s.nations.at(attacker).atWarWith.contains(*holder)) return false;
    if (usMonroeTarget(s,attacker,z)) return true;
    const auto& who=nationName(s,attacker);
    const auto& target=nationName(s,*holder);
    const auto& id=zoneName(s,z);
    if (who=="ussr" && sphere(s,z) && *holder!=originalNation(s,z) &&
        (income(s,who)>=19 || (treaty(s,"molotov") && isNation(s,originalNation(s,z),"poland"))))
        return !side(s,holder,"comintern") && (s.world.contains("aligned:"+nationName(s,originalNation(s,z))) ||
            s.nations.at(originalNation(s,z)).gameFlags.value(mark::incorporated));
    if (!s.world.contains("abyssinia_victor") || !in(id,{"land_abyssinia","land_eritrea"})) return false;
    return (who=="italy" && in(target,{"france","free_france"})) ||
           (target=="italy" && in(who,{"france","free_france"}));
}

bool localDefender(const State& s,NationId attacker,NationId defender,ZoneId z) {
    if (!limitedAttack(s,attacker,z)) return false;
    const auto holder=s.territories.at(z).possessor;
    return holder && (defender==*holder || politicallyFriendly(s,defender,*holder));
}

bool protectedZone(const State& s,ZoneId z) {
    return mapNode(s,z).require("is_city").asBool() ||
        in(zoneName(s,z),{"land_panama","land_british_malaya","land_usr_crimea"});
}

bool canEnter(const State& s,NationId n,ZoneId z,bool combat,bool aircraft) {
    const auto& id=nationName(s,n);
    if (spanishWar(s)) {
        if (spanish(id)) {
            if (s.territories.contains(z)) return spanish(nationName(s,originalNation(s,z)));
            for (auto next:mapNeighbors(s,z))
                if (s.territories.contains(next) && spanish(nationName(s,originalNation(s,next)))) return true;
            return false;
        }
        if (s.territories.contains(z) && spanish(nationName(s,originalNation(s,z)))) return false;
    }
    if (!s.territories.contains(z)) return true;
    const auto& place=zoneName(s,z);
    const auto possessor=s.territories.at(z).possessor;
    if (possessor==n) return true;
    if (id=="abyssinia" && combat && place!="land_eritrea") return false;
    if (id=="vichy" && combat && possessor!=nation(s,"free_france")) return false;
    if (id=="france" && combat && !aircraft && get(s,"france_war_turns")==0 &&
        (!possessor || !politicallyFriendly(s,n,*possessor)) &&
        (home(s,nation(s,"germany"),z) || home(s,nation(s,"italy"),z))) return false;
    if (id=="ussr" && treaty(s,"molotov")) {
        const auto& orig=nationName(s,originalNation(s,z));
        if (in(orig,{"bulgaria","hungary"}) || place=="land_rom_central_romania") return false;
        if (orig=="poland" && !in(place,{"land_pol_podlachia","land_pol_lubelskie","land_pol_east_poland"}))
            return false;
        if (orig=="finland" && place!="land_fin_viipuri_province" && income(s,id)<19) return false;
    }
    if (id=="germany" && treaty(s,"molotov") && in(place,{"land_pol_podlachia","land_pol_lubelskie","land_pol_east_poland"}) &&
        !heldSinceTurnStart(s,n,zone(s,"land_pol_warsaw"),false)) return false;
    return true;
}

PoliticalPermission permission(const State& s,NationId actor,NationId target,DeclarationMode mode) {
    const auto& a=nationName(s,actor);
    const auto& b=nationName(s,target);
    const auto& x=s.nations.at(actor);
    const auto& y=s.nations.at(target);
    auto answer=[](bool ok,const Id& why){return PoliticalPermission{ok,ok?Id{}:why};};
    if (commonwealth(a) && a!="great_britain" && mode==DeclarationMode::LandAttack)
        return permission(s,nation(s,"great_britain"),target,mode);
    if (a=="fec" || a=="anzac" || (!major(s,actor) && a!="free_france"))
        return {false,"No independent declaration"};
    if (spanishWar(s) && spanish(b)) return {false,"Spanish Civil War"};
    if (spanish(b) && ((b=="spanish_nationalists"&&x.alliance=="axis") ||
        (b=="spanish_republicans"&&x.alliance=="comintern"))) return {false,"Protected Spain"};
    if (in(a,{"ussr","japan"}) && in(b,{"ussr","japan"}) && treaty(s,"nonaggression"))
        return {false,"Non-aggression pact"};
    if (in(a,{"ussr","germany"}) && in(b,{"ussr","germany"}) && treaty(s,"molotov"))
        return {false,"Molotov–Ribbentrop Pact"};
    if (x.alliance=="axis") return {true,{}};
    if (a=="ussr") {
        if (b=="finland" && treaty(s,"moscow")) return {false,"Moscow Peace Treaty"};
        if (treaty(s,"molotov") && in(b,{"hungary","bulgaria","romania"})) return {false,"Pact restriction"};
        if (mode==DeclarationMode::LandAttack && treaty(s,"molotov") && in(b,{"poland","finland"}))
            return {true,{}};
        if (income(s,a)<19) return {false,"Soviet income below 19"};
        return answer(y.alliance!="allies" || income(s,primary(b))>=ceiling(s,primary(b)),"Target below full production");
    }
    if (isWarlord(b)) return {false,"Allies cannot declare war on Chinese warlords"};
    if (a=="free_france") {
        if (y.alliance=="axis") {
            const auto prefix="declared:"+b+":";
            return answer(std::any_of(s.world.begin(),s.world.end(),[&](const auto& item){
                return item.first.starts_with(prefix);}),"Axis nation has not declared war");
        }
        if (y.alliance=="comintern") return answer(war(s,"usa","ussr"),"USA at peace with USSR");
    } else if (y.alliance=="comintern") {
        return answer(income(s,"usa")>=63 && cominternCause(s),"US income or Comintern condition missing");
    } else {
        if (x.alliance!="allies" || income(s,a)<ceiling(s,a)) return {false,"Below wartime income"};
        if (y.alliance=="axis" && major(s,target)) return answer(axisCause(s,b),"Axis condition missing");
    }
    const bool neutral=naturalMinor(s,target) || (spanish(b) && !spanishWar(s));
    return answer(!neutral || x.treasury.value_or(0)>=10,"Cannot pay declaration penalty");
}

void onDeclaration(State& s,NationId actor,NationId target,bool sameDeclaration) {
    const auto& a=nationName(s,actor);
    const auto& b=nationName(s,target);
    const auto& other=s.nations.at(target);
    s.world["aggression:"+a]=num(1);
    s.world["declared:"+a+":"+b]=num(round(s));
    if (a=="germany" && b=="ussr" && !get(s,"barbarossa_used")) {
        const bool now=slot(s)=="germany" && (s.clock.phase==Phase::Production || s.clock.phase==Phase::CombatMovement);
        s.world["barbarossa_due"]=num(s.completedTurns.at(actor)+(now ? 1 : slot(s)=="germany" ? 2 : 1));
    }
    if (side(s,actor,"comintern") && other.alliance=="allies") s.world["comintern_attacked_allies"]=num(1);
    if (commonwealth(b)) for (const Id c:{"great_britain","fec","anzac"}) {
        if (!active(s,c)) continue;
        pairWar(s,actor,nation(s,c));
        if (isNation(s,actor,"japan") && s.nations.at(actor).turnFlags.value(MarkKey(mark::surprise_attack_target,b))) {
            s.nations.at(actor).turnFlags[MarkKey(mark::surprise_attack_target,c)]=1;
        }
    }
    if (commonwealth(a)) for (auto c:{"great_britain","fec","anzac"}) if (active(s,c)) pairWar(s,nation(s,c),target);
    if (naturalMinor(s,target) && !other.controllerNation && !other.player) {
        Id who=defenderOf(s,actor,target);
        if (a=="ussr" && get(s,"signed:molotov") && b=="finland") who="germany";
        s.nations.at(target).player=s.nations.at(nation(s,who)).player;
        s.world["control:"+b]=who;
    }
    if (isWarlord(b)) s.politics.pending["warlord_defense_player:"+b]="allies";
    if (sameDeclaration) {
        // RB §4.9 starts several wars with one declaration. Each major under
        // attack still mobilizes, but the income charts apply only once.
        if (major(s,actor) && major(s,target)) {
            raiseFull(s,b);
            if (commonwealth(a)) raiseFull(s,"great_britain");
        }
    } else if (major(s,actor) || a=="free_france") declarationBonuses(s,primary(a),primary(b));
    if (a=="ussr" && in(b,{"sweden","norway","denmark"}) && !other.controllerNation)
        s.world["sweden_alignment"]=num(1);
    if (a=="germany" && b=="poland") s.world["poland_attacked"]=num(1);
    if (b=="vichy" && a!="free_france") s.world["vichy_attacked"]=num(1);
    if (in(b,{"tannu_tuva","mongolia"}) && a!="kmt") s.world["mongolia_attack"]=num(1);
    s.world.erase("diplomacy:"+primary(a)+":"+b);
    if (!s.battles.empty()) {
        for (const auto& [x,y]:{std::pair{actor,target},std::pair{target,actor}}) {
            joinDefense(s,x,y);
            if (!commonwealth(s,x)) continue;
            for (auto constituent:{"great_britain","fec","anzac"}) {
                const auto n=nation(s,constituent);
                if (n==x || !active(s,n)) continue;
                joinDefense(s,n,y);
                joinDefense(s,y,n);
            }
        }
    }
}

void inheritQueue(State& s,NationId minor,NationId recipient) {
    // Q-073 applies after delivery. Items still with a sender follow RCL-072.
    const bool expire=option(s,"delivered_upgrade").asString()=="expire";
    if (expire) std::erase_if(s.construction,[&](const auto& entry){
        const auto& p=entry.second;
        return p.owner==minor && p.flags.value(mark::lease_received) && p.flags.value(mark::lease_militia_upgrade);
    });
    for (auto& [id,project]:s.construction) if (project.owner==minor) project.owner=recipient;
}

void align(State& s,const Id& minor,const Id& who) {
    if (!active(s,minor) || !active(s,who) || minor==who || minor=="turkey") return;
    auto m=nation(s,minor), n=nation(s,who);
    if (s.nations.at(m).atWarWith.contains(n)) return;
    if (minor=="vichy" && s.nations.at(m).treasury) {
        *s.nations.at(n).treasury+=*s.nations.at(m).treasury;
        *s.nations.at(m).treasury=0;
    }
    if (side(s,n,"axis") && !war(s,who,"ussr") && !war(s,minor,"ussr") &&
        !(minor=="poland" && get(s,"signed:molotov")))
        for (auto z:possessedLand(s,m)) if (sphere(s,z)) schedule(s,"ussr",1);
    incorporateNation(s,m,n);
    s.world.erase("control:"+minor);
    s.world["aligned:"+minor]=who;
    refreshAlliances(s);
}

void mobilize(State& s) {
    if (!active(s,s.currentNation())) return;
    const auto& id=s.currentNationName();
    if (id=="great_britain" && (war(s,id,"germany") || war(s,id,"japan") || war(s,id,"italy")) &&
        once(s,"calls")) {
        s.world["calls_tech"]=num(2);
        s.world["calls_placement"]=num(round(s));
    }
    if (id=="usa" && atWar(s,id) && !get(s,"draft")) s.world["draft"]=num(round(s));
    if (id=="japan" && date(s)>=193901) align(s,"siam","japan");
    if (in(id,{"germany","italy"}) && present(s,"iraq") &&
        (isNeutral(s,nation(s,"iraq")) || controlledBy(s,nation(s,"iraq"),nation(s,"great_britain")))) {
        for (const auto& [k,u]:s.units)
            if (u.owner==s.currentNation() && !u.carriedBy &&
                unitClass(s,u,knownUnitClasses(s).land) && s.territories.contains(u.zone)) {
                for (auto next:mapNeighbors(s,u.zone))
                    if (s.territories.contains(next) && s.territories.at(next).possessor==nation(s,"iraq") &&
                        passableLandBorder(s,u.zone,next)) { align(s,"iraq",id); return; }
            }
    }
}

void afterCombat(State& s) {
    retireMinors(s);
    for (const auto& [n,m]:s.nations) {
        const auto& minor=nationName(s,n);
        if (s.world.contains("control:"+minor)) {
            auto controller=nation(s,text(s,"control:"+minor));
            setControl(s,n,controller);
            s.world.erase("control:"+minor);
        }
        if (in(minor,{"bulgaria","romania","hungary"}) && get(s,"declared:ussr:"+minor) && war(s,"ussr",minor))
            align(s,minor,"germany");
        if (spanish(minor) && !spanishWar(s) && m.atWarWith.size() && active(s,n))
            align(s,minor,minor=="spanish_nationalists"?"germany":"ussr");
    }
    if (s.world.erase("sweden_alignment") && present(s,"sweden")) align(s,"sweden","germany");
    if (get(s,"vichy_attacked")) align(s,"vichy","germany");
    if (get(s,"mongolia_attack")) {
        align(s,"mongolia","ussr"); align(s,"tannu_tuva","ussr");
    }
    endSpain(s);
    if (!s.world.contains("abyssinia_victor")) {
        if (owns(s,"italy","land_abyssinia")) s.world["abyssinia_victor"]="italy";
        if (owns(s,"abyssinia","land_eritrea")) s.world["abyssinia_victor"]="abyssinia";
    }
    ordinaryAlignments(s);
}

void reconcileAlignments(State& s) {
    if (atWar(s,"great_britain") && isNeutral(s,nation(s,"poland"))) align(s,"poland","great_britain");
    if (atWar(s,"ussr")) {
        align(s,"mongolia","ussr"); align(s,"tannu_tuva","ussr");
    }
    if (option(s,"dadao_timing").asString()=="immediate" && active(s,"dadao") && atWar(s,"japan") &&
        controlledBy(s,nation(s,"dadao"),nation(s,"japan")) && (war(s,"japan","ccp") || war(s,"japan","kmt")))
        align(s,"dadao","japan");
    if (war(s,"germany","ussr")) {
        if (get(s,"france_fell"))
            for (auto who:{"hungary","bulgaria","romania"}) if (present(s,who)) align(s,who,"germany");
        if (get(s,"annexed:land_rom_bessarabia")) align(s,"romania","germany");
        if (war(s,"ussr","finland") && !treaty(s,"moscow") && get(s,"signed:molotov")) align(s,"finland","germany");
    }
    if (atWar(s,"france") && text(s,"abyssinia_victor")=="abyssinia" && !get(s,"france_fell"))
        align(s,"abyssinia","france");
    if (text(s,"spain")=="spanish_nationalists" && (sideHolds(s,"axis","land_gbr_london") ||
        (sideHolds(s,"axis","land_gibraltar") && sideHolds(s,"axis","land_lower_egypt"))))
        align(s,"spanish_nationalists","germany");
    ordinaryAlignments(s);
}
} // namespace game::campaign::world
