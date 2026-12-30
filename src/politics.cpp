#include "game/politics.hpp"
#include "game/world.hpp"
#include "game/economy.hpp"
#include "game/air.hpp"
#include "game/catalog.hpp"
#include "game/movement.hpp"

#include <algorithm>
#include <deque>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace game::campaign {
namespace {
using V=json::Value;
using O=V::Object;
using A=V::Array;
// Builds the message only on failure; most messages are literals.
template <class Message> void require(bool condition, const Message &message) {if(!condition)throw std::runtime_error(message);}
bool marked(const Marks& flags,const MarkKey& key) { return flags.value(key)!=0; }
bool chinese(const Id& nation) {return nation=="ccp"||nation=="kmt"||nation=="dadao"||isWarlord(nation);}
bool chinese(const State& s,NationId nation) {return chinese(nationName(s,nation));}
bool warlord(const State& s,NationId nation) {return isWarlord(nationName(s,nation));}
// The nations an invasion of China (RB 4.9) puts at war with the invader: the
// KMT, the CCP and every warlord, while each is still in the game, except a
// nation of the invader's own alliance (RCL-022, the developers' answer).
bool chinaInvasionTarget(const State& s,NationId invader,NationId id,const NationState& n) {
    const auto& known=knownNations(s);
    const auto& alliance=s.nations.at(invader).alliance;
    return !marked(n.gameFlags,mark::incorporated)&&!s.politics.surrendered.contains(id)&&
           (id==known.ccp||id==known.kmt||warlord(s,id))&&!(alliance&&n.alliance==alliance);
}
bool hasUnits(const State& s,NationId nation) {
    return std::any_of(s.units.begin(),s.units.end(),[&](const auto& item){return item.second.owner==nation;});
}
Id uniqueContinuation(State& s,const Id& kind) {
    auto& n=s.flags[mark::politics_sequence];
    require(n<std::numeric_limits<int>::max(),"Political event sequence overflow");
    return kind+"_"+std::to_string(++n);
}
void refreshUnitMovement(State& s,UnitState& unit) {
    const auto allowance=s.definition->catalog->stats(unit.type,unit.damage,catalogContext(s,unit.owner,unit.zone)).movement;
    const int used=unit.movementAllowance&&unit.movementRemaining?std::max(0,*unit.movementAllowance-*unit.movementRemaining):0;
    unit.movementAllowance=allowance;
    if(allowance)unit.movementRemaining=marked(unit.turnFlags,mark::placed_this_turn)?0:std::max(0,*allowance-used);
}
void warPair(State& s,NationId first,NationId second) {
    if(first==second)return;
    s.nations.at(first).atWarWith.insert(second);s.nations.at(second).atWarWith.insert(first);
}
void releaseDecision(State& s,const Action& action) {
    require(action.decision&& !s.decisions.empty()&&s.decisions.back().id==*action.decision,"Missing political choice");
    erasePoliticalContinuation(s,s.decisions.back().continuation);s.decisions.pop_back();
}
// A pending capital choice offers only land its nation still possesses. With
// none left it is withdrawn, so a later evolution offers the land held then.
void pruneCapitalChoices(State& s,NationId nation,ZoneId zone) {
    for(auto it=s.decisions.begin();it!=s.decisions.end();) {
        if(it->kind!="politics_evolution"||it->nation!=nationName(s,nation)) {++it;continue;}
        std::erase_if(it->options,[&](const Action& option){return option.parameters.require("zone").asString()==zoneName(s,zone);});
        if(!it->options.empty()) {++it;continue;}
        erasePoliticalContinuation(s,it->continuation);s.flags.erase(MarkKey(mark::evolution_pending, nationName(s, nation)));it=s.decisions.erase(it);
    }
}
void chooseEvolution(State& s,NationId nation) {
    if(s.politics.evolutionAwarded.contains(nation))return;
    const auto key=MarkKey(mark::evolution_pending, nationName(s, nation));
    if(marked(s.flags,key))return;
    std::vector<Action> options;
    for(const auto& zone:possessedLand(s,nation)) {
        for(bool factory:{false,true})options.push_back(politicalAction(s,nation,"politics_choose_capital",
            V(O{{"zone",V(zoneName(s,zone))},{"factory",V(factory)}})));
    }
    require(!options.empty(),"Evolving nation has no capital choice");
    s.flags[key]=1;
    queuePoliticalDecision(s,nation,"politics_evolution",std::move(options));
}
void queueObjectiveBonus(State& s) {
    const auto ccpNation=knownNations(s).ccp;
    if(!s.nations.contains(ccpNation))return;
    auto& ccp=s.nations.at(*ccpNation);
    if(!marked(ccp.gameFlags,mark::one_china_bonus_eligible_at_surrender)||marked(ccp.gameFlags,mark::one_china_bonus_awarded))return;
    for(const auto& [type,count]:std::vector<std::pair<UnitTypeId,int>>{{knownUnitTypes(s).cavalry,3},{knownUnitTypes(s).infantry,2}}) {
        for(int i=0;i<count;++i) {
            BuildProject award;award.id=uniqueContinuation(s,"one_china_award");award.owner=*ccpNation;award.type=type;
            award.flags[mark::completed]=1;award.flags[mark::national_objective_award]=1;
            s.construction.emplace(award.id,std::move(award));
        }
    }
    ccp.gameFlags[mark::one_china_bonus_awarded]=1;
}

std::vector<ZoneId> nearestFriendlyLand(const State& s,NationId owner,ZoneId origin) {
    std::deque<ZoneId> queue{origin};std::map<ZoneId,int> distances{{origin,0}};
    std::vector<ZoneId> destinations;int nearest=std::numeric_limits<int>::max();
    while(!queue.empty()) {
        const auto zone=queue.front();queue.pop_front();const int distance=distances.at(zone);
        if(distance>nearest)break;
        if(zone!=origin&&s.territories.contains(zone)) {
            const auto possessor=s.territories.at(zone).possessor;
            if(possessor&&politicallyFriendly(s,owner,*possessor)) {destinations.push_back(zone);nearest=distance;continue;}
        }
        if(distance>=nearest)continue;
        for(const auto next:mapNeighbors(s,zone))
            if(!distances.contains(next)) {distances[next]=distance+1;queue.push_back(next);}
    }
    std::sort(destinations.begin(),destinations.end());return destinations;
}
void relocateNeutralUnit(State& s,const Id& unit,ZoneId destination) {
    auto& u=s.units.at(unit);u.zone=destination;
    // RB0.3 is a forced relocation, not a normal move or an aircraft flight.
    // Ownership, damage, cargo and the owner's unused movement remain intact.
    for(const auto& cargo:u.cargo)s.units.at(cargo).zone=destination;
}
void destroyUnrelocatableNeutralUnit(State& s,const Id& unit,ZoneId origin) {
    // RCL-015 is the adopted campaign consequence, not a printed destruction
    // rule. Use the shared removal path so cargo, repairs and battle references
    // cannot survive the destroyed unit.
    std::set<Id> removed{unit};bool changed=true;
    while(changed) {
        changed=false;
        for(const auto& [id,u]:s.units)
            if(u.carriedBy&&removed.contains(*u.carriedBy))changed=removed.insert(id).second||changed;
    }
    A destroyed;
    for(const auto& id:removed) {
        const auto& u=s.units.at(id);
        destroyed.emplace_back(O{{"id",V(id)},{"type",V(unitTypeName(s,u.type))},{"owner",V(nationName(s,u.owner))},
            {"zone",V(zoneName(s,u.zone))},{"carried_by",u.carriedBy?V(*u.carriedBy):V(nullptr)}});
    }
    removePoliticalUnits(s,removed);
    refreshPoliticalState(s);
    s.history.push_back(Event{"unit_destruction",V(O{{"rule",V(std::string("RCL-015"))},
        {"authority",V(std::string("user_adopted_campaign_interpretation"))},
        {"reason",V(std::string("no_friendly_land_destination"))},
        {"origin",V(zoneName(s,origin))},{"unit",V(unit)},{"units",V(std::move(destroyed))}}),s.planningKey()});
}
void continueNeutralRelocation(State& s,const Id& key) {
    auto context=s.politics.pending.at(key).asObject();auto units=context.at("units").asArray();
    const auto origin=zoneNumber(s,context.at("origin").asString());
    while(!units.empty()) {
        const auto id=units.front().asString();
        if(!s.units.contains(id)||s.units.at(id).zone!=origin) {units.erase(units.begin());continue;}
        const auto owner=s.units.at(id).owner;
        const auto destinations=nearestFriendlyLand(s,owner,origin);
        if(destinations.empty()) {
            const bool friendlyLandExists=std::any_of(s.territories.begin(),s.territories.end(),[&](const auto& item) {
                return item.second.possessor&&politicallyFriendly(s,owner,*item.second.possessor);
            });
            require(!friendlyLandExists,"Cannot determine nearest neutral relocation destination from disconnected geography");
            destroyUnrelocatableNeutralUnit(s,id,origin);units.erase(units.begin());continue;
        }
        if(destinations.size()==1) {relocateNeutralUnit(s,id,destinations.front());units.erase(units.begin());continue;}
        context["units"]=V(units);s.politics.pending[key]=V(context);
        std::vector<Action> options;
        for(const auto& zone:destinations)options.push_back(politicalAction(s,owner,"politics_relocate_neutral",
            V(O{{"relocation",V(key)},{"unit",V(id)},{"zone",V(zoneName(s,zone))}})));
        queuePoliticalDecision(s,owner,"politics_neutral_relocation",std::move(options));return;
    }
    s.politics.pending.erase(key);
}
void queueNeutralRelocation(State& s,ZoneId origin,const std::vector<Id>& units) {
    if(units.empty())return;A pending;for(const auto& id:units)pending.emplace_back(id);
    const auto key=uniqueContinuation(s,"neutral_land_relocation");
    s.politics.pending[key]=V(O{{"origin",V(zoneName(s,origin))},{"units",V(pending)}});continueNeutralRelocation(s,key);
}

bool ownCapital(const State& s,NationId nation) {
    const auto it=s.politics.capitals.find(nation);
    return it!=s.politics.capitals.end()&&s.territories.at(it->second).possessor==nation;
}
void startWar(State& s,NationId actor,NationId target,bool sameDeclaration=false) {
    if(actor== knownNations(s).japan&&s.nations.at(target).alliance=="allies"&&s.nations.at(target).powerStatus=="major"&&!marked(s.nations.at(actor).gameFlags,mark::first_allies_major_war_declared)) {
        s.nations.at(actor).gameFlags[mark::first_allies_major_war_declared]=1;
        s.nations.at(actor).turnFlags[mark::surprise_attack_available]=1;
        s.nations.at(actor).turnFlags[MarkKey(mark::surprise_attack_target, nationName(s,target))]=1;
    }
    warPair(s,actor,target);
    if (s.isWorld()) world::onDeclaration(s,actor,target,sameDeclaration);
}
void commitDeclaration(State& s,NationId actor,NationId target) {
    startWar(s,actor,target);
    // Sharing an alliance alone grants neither passage nor combined defense.
    // Its separate alignment condition is a common Major-Power enemy.
    for(auto& [id,n]:s.nations) {
        if(id==actor||!n.alliance||n.alliance!=s.nations.at(actor).alliance)continue;
        if(n.atWarWith.contains(target)&&s.nations.at(target).powerStatus=="major") {
            n.allies.insert(actor);s.nations.at(actor).allies.insert(id);
        }
    }
    refreshPoliticalState(s);
}
void queueDeclarationPriority(State& s,NationId actor,NationId target,std::size_t start=0) {
    const auto active=s.currentNation();
    if (s.isWorld()) {
        // RB 5.1 gives priority to all allies. In a split alliance each
        // country must answer for itself, starting with the active nation.
        std::vector<NationId> order{active};
        for (const auto& [n,country]:s.nations)
            if (n!=active && country.player && country.alliance && country.alliance==s.nations.at(active).alliance)
                order.push_back(n);
        if (!mayDeclareWar(s,actor,target).allowed) return;
        for (std::size_t i=start;i<order.size();++i) {
            const auto n=order[i];
            std::vector<Action> answers;
            for (const auto& [enemy,e]:s.nations)
                if (mayDeclareWar(s,n,enemy).allowed)
                    answers.push_back(politicalAction(s,n,"politics_priority_declare",
                        V(O{{"declaring_nation",nationName(s,n)},{"target",nationName(s,enemy)}})));
            if (answers.empty()) continue;
            answers.push_back(politicalAction(s,n,"politics_priority_decline",
                V(O{{"actor",nationName(s,actor)},{"target",nationName(s,target)}})));
            queuePoliticalDecision(s,n,"politics_declaration_priority",std::move(answers),
                V(O{{"actor",nationName(s,actor)},{"target",nationName(s,target)},
                    {"next",world::num(static_cast<int>(i+1))}}));
            return;
        }
        declareWar(s,actor,target,DeclarationMode::MajorPowerDeclaration);
        return;
    }
    std::vector<Action> options;
    for(const auto& [nation,n]:s.nations) {
        if(nation!=active&&(!n.alliance||n.alliance!=s.nations.at(active).alliance))continue;
        for(const auto& [enemy,e]:s.nations)if(mayDeclareWar(s,nation,enemy).allowed) {
            options.push_back(politicalAction(s,active,"politics_priority_declare",
                V(O{{"declaring_nation",V(nationName(s,nation))},{"target",V(nationName(s,enemy))}})));
        }
    }
    options.push_back(politicalAction(s,active,"politics_priority_decline"));
    queuePoliticalDecision(s,active,"politics_declaration_priority",std::move(options),
        V(O{{"actor",V(nationName(s,actor))},{"target",V(nationName(s,target))}}));
}
}

bool isWarlord(const Id& nation) {return nation.rfind("warlord_",0)==0;}

// The answers a nation can ever have (politics.hpp). Each follows from the only
// places that write the fact; change one of those and its rule here with it.
bool canEvolve(const Id& nation) {return nation=="ccp"||nation=="kmt";}
bool canBeMajorPower(const Id& nation) {return nation=="japan"||canEvolve(nation);}
// Setup makes Japan a major power and the unaligned warlords warlords; every
// other nation starts as a minor, and so does Dadao when ensureDadao creates it.
// The only later change is the promotion in refreshPoliticalState.
bool powerStatusPossible(const Id& nation,const Id& status) {
    if(nation=="japan")return status=="major";
    if(isWarlord(nation))return status=="warlord";
    return status=="minor"||(status=="major"&&canEvolve(nation));
}
// Setup puts Japan in the Axis, the KMT in the Allies and the CCP and Mongolia
// in the Comintern, each with the player of that name, and ensureDadao creates
// Dadao in the Axis. After that incorporateNation gives the nation it
// incorporates its recipient's alliance and player. It refuses the KMT, the CCP
// and a major power, and is called only for a warlord, or for Dadao joining
// Japan, which leaves Dadao in the Axis. surrenderNation changes the two only
// for a nation the surrendered one controlled without incorporating: Dadao,
// which stays in the Axis.
bool alliancePossible(const Id& nation,const std::optional<Id>& alliance) {
    if(isWarlord(nation))return true;
    if(!alliance)return false;
    if(nation=="japan"||nation=="dadao")return *alliance=="axis";
    if(nation=="kmt")return *alliance=="allies";
    return (nation=="ccp"||nation=="mongolia")&&*alliance=="comintern";
}
// Setup makes Japan, the KMT and the CCP their own controllers and gives
// Mongolia and the warlords none. ensureDadao puts Dadao under Japan, and
// surrenderNation leaves it under nobody if Japan surrenders first.
// incorporateNation puts a warlord under its recipient: the KMT, the CCP or
// Dadao, or Japan once Dadao has itself joined Japan (applyInfluenceChance).
bool controllerPossible(const Id& nation,const std::optional<Id>& controller) {
    if(nation=="japan"||nation=="kmt"||nation=="ccp")return controller==nation;
    if(nation=="dadao")return !controller||*controller=="japan";
    if(isWarlord(nation))return !controller||*controller=="kmt"||*controller=="ccp"||*controller=="dadao"||*controller=="japan";
    return !controller;
}
// surrenderNation is called for the KMT when it holds no land
// (refreshPoliticalState) and for Japan when an enemy holds its capital
// (PoliticsRules::finishTurn), and it refuses the CCP.
bool canSurrender(const Id& nation) {return nation=="kmt"||nation=="japan";}
// recordLandAttack records the invader of China only when the attacker is not
// Chinese: Japan or Mongolia, the nations that are not, may each attack land
// that was Chinese at the start.
bool canInvadeChina(const Id& nation) {return !chinese(nation);}
// A war starts in one of four ways. Setup has one war, between the KMT and the
// CCP. A nation declares it: mayDeclareWar lets only Japan, the KMT, the CCP
// and Dadao declare, never on their own alliance, and Dadao only on a Chinese
// nation. A nation that is not Chinese, Japan or Mongolia, attacks Chinese
// land: recordLandAttack puts it at war with the KMT, the CCP and the
// warlords, except those of its own alliance (RCL-022). Or a nation is
// incorporated: incorporateNation hands its wars to the recipient, the KMT,
// the CCP, Dadao or Japan, except those with the recipient's own alliance.
// So:
// - Japan and Dadao, in the Axis for good, never fight, nor do the CCP and
//   Mongolia, in the Comintern for good.
// - A warlord fights only Japan, the CCP, Dadao and Mongolia. It declares no
//   war, and one the KMT attacks joins the CCP there and then
//   (recordLandAttack), which ends that war at once.
// - Mongolia fights Japan and the KMT, the nations that may declare war on it,
//   the warlords, by invading China, and Dadao, when Dadao wins over a warlord
//   at war with Mongolia and takes over that war by incorporation.
bool warPossible(const Id& first,const Id& second) {
    const auto fights=[](const Id& a,const Id& b) {
        if(a=="mongolia")return b=="japan"||b=="kmt"||b=="dadao"||isWarlord(b);
        if(isWarlord(a))return b=="japan"||b=="ccp"||b=="dadao"||b=="mongolia";
        return !((a=="japan"&&b=="dadao")||(a=="dadao"&&b=="japan"));
    };
    return first!=second&&fights(first,second)&&fights(second,first);
}
// refreshAlliances lists as a nation's allies those politicallyFriendly to it:
// the KMT and the CCP under the Chinese Truce, or two major powers of one
// alliance with a common major enemy. The only possible major powers, Japan,
// the KMT and the CCP, are in three different alliances for good.
bool alliesPossible(const Id& first,const Id& second) {
    return (first=="ccp"&&second=="kmt")||(first=="kmt"&&second=="ccp");
}
// Setup (loadScenario) creates every nation but Dadao, which ensureDadao creates
// when Japan first wins over a warlord, and no code removes a nation: a warlord
// that is incorporated keeps its record.
bool alwaysInGame(const Id& nation) {
    return nation=="japan"||nation=="kmt"||nation=="ccp"||nation=="mongolia"||isWarlord(nation);
}
// Setup puts the KMT and the CCP at war (china_minor_setup.json), and only
// incorporateNation ends a war, for the nation it incorporates, which is never
// the KMT or the CCP. Under the Chinese Truce they are friends while the war
// stays recorded (politicallyFriendly).
bool alwaysAtWar(const Id& first,const Id& second) {
    return (first=="kmt"&&second=="ccp")||(first=="ccp"&&second=="kmt");
}
// recordLandAttack records who attacked a warlord's land, unless it is the
// KMT, whose attack makes the warlord join the CCP there and then. Before it
// records the attacker, it declares the attacker's war on the warlord if they
// are not at war yet. So the attacker is a nation that can be at war with a
// warlord (warPossible): Japan, the CCP, Dadao or Mongolia.
bool warlordAttackPossible(const Id& warlord,const Id& attacker) {
    return isWarlord(warlord)&&warPossible(attacker,warlord);
}

NationId originalNation(const State& s,ZoneId zone) {
    const auto& name=zoneName(s,zone);
    const auto* index=s.definition->rules.find("faction_index");
    if(index)return nationNumber(s,index->require("land_original_owners").require(name).require("original_faction_id").asString());
    const auto& original=mapNode(s,zone).require("original_owner").asString();
    if(s.definition->factions.contains(original))return nationNumber(s,original);
    for(const auto& [id,f]:s.definition->factions)if(f.displayName==original)return nationNumber(s,id);
    throw std::runtime_error("Unresolved original nationality: "+name);
}
std::vector<ZoneId> possessedLand(const State& s,NationId nation) {
    std::vector<ZoneId> out;for(const auto& [id,t]:s.territories)if(t.possessor==nation)out.push_back(id);return out;
}
std::vector<ZoneId> originalLand(const State& s,NationId nation) {
    std::vector<ZoneId> out;for(const auto& [id,t]:s.territories)if(originalNation(s,id)==nation)out.push_back(id);return out;
}
bool passableLandBorder(const State& s,ZoneId from,ZoneId to) {
    if(!s.territories.contains(from)||!s.territories.contains(to))return false;
    const auto& target=zoneName(s,to);
    for(const auto& edge:mapNode(s,from).require("neighbors").asArray()) {
        if(edge.require("neighbor_id").asString()!=target)continue;
        if(const auto* passable=edge.find("passable"))if(passable->isBool()&&!passable->asBool())return false;
        const auto* terrain=edge.find("border_terrain");
        if(terrain&&terrain->isString()&&terrain->asString()=="impassable")return false;
        if(terrain&&terrain->isArray())for(const auto& x:terrain->asArray())if(x.asString()=="impassable")return false;
        if(const auto* impassable=edge.find("impassable"))if(impassable->isBool()&&impassable->asBool())return false;
        return true;
    }return false;
}
bool controlledBy(const State& s,NationId minor,NationId controller) {
    const auto it=s.nations.find(minor);
    return it!=s.nations.end()&&minor!=controller&&it->second.controllerNation==controller
        &&!marked(it->second.gameFlags,mark::incorporated)&&!s.politics.surrendered.contains(minor);
}
bool atWarWithMajor(const State& s,NationId nation) {
    for (auto other:s.nations.at(nation).atWarWith)
        if (s.nations.at(other).powerStatus=="major" && (!s.isWorld() || !s.politics.surrendered.contains(other))) return true;
    return false;
}
bool politicallyFriendly(const State& s,NationId a,NationId b) {
    if(a==b)return true;
    if(s.politics.chineseTruce&&((a== knownNations(s).ccp&&b== knownNations(s).kmt)||(a== knownNations(s).kmt&&b== knownNations(s).ccp)))return true;
    const auto& first=s.nations.at(a);const auto& second=s.nations.at(b);
    if(first.atWarWith.contains(b))return false;
    if (s.isWorld() && world::allies(s,a,b)) return true;
    if(controlledBy(s,a,b)||controlledBy(s,b,a))return false; // control grants named permissions, not alignment
    if(first.alliance!=second.alliance||!first.alliance)return false;
    // Ordinary minor alignment incorporates that nation; it does not create a
    // second, independent friendly army. Mongolia's named recipient is absent
    // in this profile, so shared Comintern control grants no substitute link.
    if(first.powerStatus!="major"||second.powerStatus!="major")return false;
    for (auto enemy:first.atWarWith) if (second.atWarWith.contains(enemy) &&
        s.nations.at(enemy).powerStatus=="major" && (!s.isWorld() || !s.politics.surrendered.contains(enemy))) return true;
    return false;
}
bool chineseHomeCountry(const State& s,ZoneId zone) {
    const auto& ccp=knownNations(s).ccp;require(ccp.has_value(),"Unknown nation: ccp");
    const auto& f=nationFaction(s,*ccp);return f.homeCountryKnown&&f.homeZones.contains(zone);
}
bool chineseMovementAllowed(const State& s,NationId nation,ZoneId zone) {
    if(nation!= knownNations(s).ccp&&nation!= knownNations(s).kmt)return true;
    const auto n=s.nations.find(nation);
    if(n==s.nations.end()||n->second.powerStatus=="major"||chineseHomeCountry(s,zone))return true;
    if(mapNode(s,zone).require("type").asString()!="sea")return false;
    for(const auto next:mapNeighbors(s,zone))if(chineseHomeCountry(s,next))return true;
    return false;
}
bool decentralizedProduction(const State& s,NationId nation) {
    if(nation!= knownNations(s).ccp&&nation!= knownNations(s).kmt)return false;
    const auto& n=s.nations.at(nation);if(n.powerStatus!="major")return true;
    const auto it=n.gameFlags.find(mark::evolved_turn_serial);
    return s.currentNation()==nation&&marked(n.gameFlags,mark::evolved_during_own_turn)
        &&it!=n.gameFlags.end()&&it->second==static_cast<int>(s.clock.playerTurnSerial);
}
Id politicalPlayer(const State& s,NationId nation) {
    const auto& n=s.nations.at(nation);if(n.player)return *n.player;
    if(n.controllerNation)return politicalPlayer(s,*n.controllerNation);
    if(const auto it=s.politics.pending.find("warlord_defense_player:"+ nationName(s, nation));it!=s.politics.pending.end()) {
        const auto player=it->second.asString();require(s.definition->players.contains(player),"Invalid temporary warlord defense player");return player;
    }
    throw std::runtime_error("Political nation has no controlling player: "+ nationName(s, nation));
}
void addPoliticalUnit(State& s,NationId nation,const Id& type,ZoneId zone,int count) {
    require(count>0&&s.territories.at(zone).possessor==nation,"Invalid political unit placement");
    for(int i=0;i<count;++i) {
        UnitState u;u.id=uniqueContinuation(s,"political_"+type);u.type=unitTypeNumber(s, type);u.owner=nation;u.zone=zone;u.turnOrigin=zone;
        u.movementAllowance=s.definition->catalog->stats(u.type,0,catalogContext(s,nation,zone)).movement;
        u.movementRemaining=0;u.turnFlags[mark::placed_this_turn]=1;s.units.emplace(u.id,std::move(u));
    }
}
// RB 14.3: a Chinese faction left with no surviving units has been eliminated.
// The mark stays once set, because the KMT may attack warlords and Mongolia once
// the CCP "previously has been eliminated" (RB 5.1, page 35; KMT sheet, page 2),
// even after the CCP has units again.
void markEliminatedChineseFactions(State& s) {
    for(const char* name:{"ccp","kmt"}) {
        const auto found=findNation(s,name);
        if(s.nations.contains(found)&&!hasUnits(s,*found))s.nations.at(*found).gameFlags[mark::civil_war_eliminated]=1;
    }
}

void removePoliticalUnits(State& s,const std::set<Id>& ids) {
    auto removed=ids;bool changed=true;
    while(changed) {changed=false;for(const auto& [id,u]:s.units)if(u.carriedBy&&removed.contains(*u.carriedBy))changed=removed.insert(id).second||changed;}
    const auto& known=knownNations(s);bool chineseLoss=false;
    for(const auto& id:removed)if(s.units.contains(id)) {const auto owner=s.units.at(id).owner;chineseLoss=chineseLoss||owner==known.ccp||owner==known.kmt;}
    for(const auto& id:removed)s.units.erase(id);
    // Marked at once: a faction can lose its last unit and place a new one
    // before the next refreshPoliticalState.
    if(chineseLoss)markEliminatedChineseFactions(s);
    for(auto& [id,u]:s.units)u.cargo.erase(std::remove_if(u.cargo.begin(),u.cargo.end(),[&](const auto& item){return removed.contains(item);}),u.cargo.end());
    for(auto it=s.repairs.begin();it!=s.repairs.end();)if(removed.contains(it->second.target))it=s.repairs.erase(it);else ++it;
    for(auto& [id,b]:s.battles)for(auto* group:{&b.attackers,&b.defenders})group->erase(std::remove_if(group->begin(),group->end(),[&](const auto& x){return removed.contains(x);}),group->end());
}
void ensureDadao(State& s) {
    if(s.nations.contains(knownNations(s).dadao))return;
    require(s.definition->factions.contains("dadao"),"Definition lacks dormant Dadao identity");
    const auto japan=nationNumber(s,"japan");
    NationState n;n.controllerNation=japan;n.player=politicalPlayer(s,japan);n.alliance="axis";n.incomeKnown=true;
    s.nations.emplace(nationNumber(s, "dadao"),std::move(n));
}
void incorporateNation(State& s,NationId minor,NationId recipient) {
    require(minor!=recipient&&s.nations.contains(minor)&&s.nations.contains(recipient),"Invalid faction incorporation");
    require(minor!= knownNations(s).ccp&&minor!= knownNations(s).kmt&&s.nations.at(minor).powerStatus!="major",
            "Chinese national factions and Major Powers retain their identities");
    require(!s.politics.surrendered.contains(recipient),"Cannot align with a surrendered nation");
    // Aligned land is not captured land: it may be entered this turn (RB 4.6, 11.1).
    for(auto& [zone,t]:s.territories)if(t.possessor==minor) {
        t.possessor=recipient;t.flags[mark::last_possession_change_turn]=static_cast<int>(s.clock.playerTurnSerial);
        t.flags[mark::aligned_turn]=static_cast<int>(s.clock.playerTurnSerial);
    }
    for(auto& [id,u]:s.units)if(u.owner==minor) {
        u.owner=recipient;
        refreshUnitMovement(s,u);
    }
    if (s.isWorld()) world::inheritQueue(s,minor,recipient);
    else for(auto& [id,b]:s.construction)if(b.owner==minor)b.owner=recipient;
    auto& old=s.nations.at(minor);const auto oldWars=old.atWarWith;
    old.gameFlags[mark::incorporated]=1;old.controllerNation=recipient;old.player=s.nations.at(recipient).player;
    old.alliance=s.nations.at(recipient).alliance;
    // Incorporation retires the minor's independent relations. The recipient
    // inherits hostile relations, not a war against itself, its controller, or
    // members of its own alliance (notably a warlord joining Axis Dadao after
    // Japan's invasion). Preserve wars with genuinely opposing nations.
    for(auto& [id,nation]:s.nations)nation.atWarWith.erase(minor);
    old.atWarWith.clear();
    for(const auto& other:oldWars) {
        if(other==recipient||other==minor)continue;
        const auto& target=s.nations.at(other);const auto& receiving=s.nations.at(recipient);
        if((receiving.alliance&&receiving.alliance==target.alliance)||
            controlledBy(s,recipient,other)||controlledBy(s,other,recipient))continue;
        warPair(s,recipient,other);
    }
    s.politics.pending.erase("warlord_defense_player:"+ nationName(s, minor));
}
Action politicalAction(const State& s,NationId nation,const Id& kind,V parameters,const std::optional<Id>& decision) {
    Action a;a.kind=kind;a.nation=nationName(s,nation);a.player=politicalPlayer(s,nation);a.parameters=std::move(parameters);a.decision=decision;
    a.id=kind+"_"+ nationName(s, nation)+"_"+contentDigest(canonicalJson(a.parameters)).substr(0,16);return a;
}
void queuePoliticalDecision(State& s,NationId nation,const Id& kind,std::vector<Action> options,V continuation) {
    require(!options.empty(),"Political decision needs an option");
    Decision d;d.id=uniqueContinuation(s,kind);d.kind=kind;d.nation=nationName(s,nation);d.reaction=nation!=s.currentNation();d.continuation=d.id;
    s.politics.pending[d.continuation]=std::move(continuation);
    const auto player=politicalPlayer(s,nation);
    for(auto& option:options){option.nation=d.nation;option.player=player;option.decision=d.id;}
    d.options=std::move(options);s.decisions.push_back(std::move(d));
}
void requestPoliticalRoll(State& s,NationId nation,const Id& kind,int sides,V parameters,int dice) {
    require(!s.chance&&dice>0,"Political chance is already pending or empty");
    ChanceRequest c;c.id=uniqueContinuation(s,kind);c.purpose=kind;c.nation=nationName(s,nation);c.continuation=c.id;
    for(int i=0;i<dice;++i)c.dice.push_back(DieSpec{sides,0,{},0});
    s.politics.pending[c.continuation]=std::move(parameters);s.chance=std::move(c);
}
const V& pendingPolitical(const State& s,const Id& continuation) {return s.politics.pending.at(continuation);}
void erasePoliticalContinuation(State& s,const Id& continuation) {s.politics.pending.erase(continuation);}

void refreshPoliticalState(State& s) {
    for(auto& [id,n]:s.nations) {
        int total=0;for(const auto& zone:possessedLand(s,id))total+=effectiveTerritorialIpp(s,zone);
        n.gameFlags[mark::possessed_land_ipp]=total;
    }
    for(const char* name:{"ccp","kmt"}) {
        const auto found=findNation(s,name);
        if(!s.nations.contains(found))continue;
        const auto nation=*found;
        auto& n=s.nations.at(nation);
        if(!hasUnits(s,nation))n.gameFlags[mark::civil_war_eliminated]=1;
        if(n.powerStatus=="major"||s.politics.surrendered.contains(nation))continue;
        int total=0;for(const auto& zone:possessedLand(s,nation))total+=effectiveTerritorialIpp(s,zone);
        if(total<13)continue;
        n.powerStatus="major";
        require(s.clock.playerTurnSerial<=static_cast<std::uint64_t>(std::numeric_limits<int>::max()),"Evolution turn counter overflow");
        n.gameFlags[mark::evolved_turn_serial]=static_cast<int>(s.clock.playerTurnSerial);
        n.gameFlags[mark::evolved_during_own_turn]=s.currentNation()==nation;
        n.gameFlags[mark::objective_evolution]=1;
        for(auto& [id,u]:s.units)if(u.owner==nation)refreshUnitMovement(s,u);
        if(s.politics.chineseTruce)terminateChineseTruce(s,nation,true);
        chooseEvolution(s,nation);
    }
    const auto& known=knownNations(s);
    if(s.nations.contains(known.kmt)&&!s.politics.surrendered.contains(known.kmt)&&possessedLand(s,*known.kmt).empty()) {
        const auto* invader=s.politics.pending.contains("last_conqueror_kmt")?&s.politics.pending.at("last_conqueror_kmt"):nullptr;
        surrenderNation(s,*known.kmt,invader?nationNumber(s,invader->asString()):s.currentNation());
    }
    if(s.nations.contains(known.ccp)&&s.nations.contains(known.kmt)) {
        bool objective=true;
        for(const auto zone:possessedLand(s,*known.kmt))if(chineseHomeCountry(s,zone)&&zoneName(s,zone)!="land_hainan"&&zoneName(s,zone)!="land_formosa")objective=false;
        s.nations.at(*known.ccp).gameFlags[mark::objective_one_china]=objective;
    }
    queueObjectiveBonus(s);
    refreshAlliances(s);
}

void refreshAlliances(State& s) {
    if (s.isWorld() && world::option(s,"relationships").asString()=="permanent") {
        for (const auto& [a,n]:s.nations) {
            if (n.powerStatus!="major" || !n.alliance || s.politics.surrendered.contains(a)) continue;
            for (const auto& [b,m]:s.nations) {
                if (b<=a || m.powerStatus!="major" || n.alliance!=m.alliance || s.politics.surrendered.contains(b)) continue;
                for (auto enemy:n.atWarWith) if (s.nations.at(enemy).powerStatus=="major" && m.atWarWith.contains(enemy)) {
                    s.world["partners:"+nationName(s,a)+":"+nationName(s,b)]=world::num(1);
                    break;
                }
            }
        }
    }
    for(auto& [id,n]:s.nations)n.allies.clear();
    for(auto& [id,n]:s.nations) {
        for(const auto& [other,m]:s.nations)if(id!=other&&politicallyFriendly(s,id,other))n.allies.insert(other);
    }
}

void changePossession(State& s,ZoneId zone,NationId recipient,PossessionCause cause,std::optional<NationId> conqueror) {
    require(s.nations.contains(recipient)&&!s.politics.surrendered.contains(recipient),"Invalid possession recipient");
    auto& territory=s.territories.at(zone);const auto old=territory.possessor;
    if(old==recipient)return;
    if(old&&s.politics.capitals.contains(*old)&&s.politics.capitals.at(*old)==zone&&s.nations.at(*old).treasury) {
        if (s.isWorld() && isNation(s,old,"france") && !world::get(s,"france_fell"))
            s.world["french_treasury"]=world::num(*s.nations.at(*old).treasury);
        s.nations.at(*old).treasury=0;
    }
    territory.possessor=recipient;territory.flags[mark::last_possession_change_turn]=static_cast<int>(s.clock.playerTurnSerial);
    territory.flags.erase(mark::aligned_turn);  // Captured or given after aligning: no longer just aligned.
    if(old)pruneCapitalChoices(s,*old,zone);
    if(s.isWorld()) world::tookLand(s,zone,old,recipient,cause);
    if(cause==PossessionCause::Capture||cause==PossessionCause::Liberation) {
        reconcileCapturedFacilities(s,zone,old.value_or(recipient),recipient);
        std::set<Id> removed;
        for(auto it=s.facilities.begin();it!=s.facilities.end();) {
            if(it->second.zone==zone&&(it->second.type == knownFacilityTypes(s).fortification||it->second.type == knownFacilityTypes(s).coastal_artillery||marked(it->second.flags,mark::under_construction))) {removed.insert(it->first);it=s.facilities.erase(it);}else ++it;
        }
        for(auto it=s.construction.begin();it!=s.construction.end();) {
            const auto& b=it->second;const bool facility=b.type.isFacility();
            if(facility&&b.site&&(*b.site==zoneName(s,zone)||removed.contains(*b.site)))it=s.construction.erase(it);else ++it;
        }
        for(auto it=s.repairs.begin();it!=s.repairs.end();)if(removed.contains(it->second.target))it=s.repairs.erase(it);else ++it;
    }
    if(old)s.politics.pending["last_conqueror_"+ nationName(s, *old)]=V(nationName(s, conqueror.value_or(recipient)));
    // Current territorial value is tracked at the transfer event, independently
    // of later legal-income evaluation and income collection.
    for(auto& [id,n]:s.nations) {int total=0;for(const auto& z:possessedLand(s,id))total+=effectiveTerritorialIpp(s,z);n.gameFlags[mark::possessed_land_ipp]=total;}
    refreshPoliticalState(s);
    if(s.definition->catalog)enforcePatrolLandingAvailability(s);
}
void captureLand(State& s,NationId attacker,ZoneId zone,const NumberSet<NationId>& withdrawalEligibleRecipients) {
    require(s.nations.contains(attacker),"Unknown land conqueror");
    require(std::any_of(s.units.begin(),s.units.end(),[&](const auto& item){const auto& u=item.second;return (u.owner==attacker || (s.isWorld() && world::jointFront(s,attacker,u.owner,zone))) &&
        u.zone==zone && !u.carriedBy && s.definition->catalog->unit(u.type).classes.contains(knownUnitClasses(s).land) &&
        (!s.isWorld() || u.type!=knownUnitTypes(s).strategic_rocket);}),"Land capture requires a surviving attacking land unit");
    std::vector<Id> neutralNonparticipants;const auto previous=s.territories.at(zone).possessor;
    if(previous)for(const auto& [id,u]:s.units)
        if(u.zone==zone&&!u.carriedBy&&u.owner!=attacker&&u.owner!=*previous&&
            !s.nations.at(attacker).atWarWith.contains(u.owner)&&politicallyFriendly(s,u.owner,*previous)&&
            !s.definition->catalog->unit(u.type).classes.contains(knownUnitClasses(s).naval))neutralNonparticipants.push_back(id);
    const NationId original=originalNation(s,zone);NationId recipient=attacker;
    const bool joint=s.isWorld() && world::jointConquest(s,attacker,zone);
    if (joint) recipient=s.currentNation();
    if(!joint && original!=attacker&&s.nations.at(original).powerStatus=="major"&&s.nations.at(original).alliance==s.nations.at(attacker).alliance&&!s.politics.surrendered.contains(original))recipient=original;
    changePossession(s,zone,recipient,recipient==attacker?PossessionCause::Capture:PossessionCause::Liberation,attacker);
    if (s.isWorld() && recipient!=attacker && !politicallyFriendly(s,attacker,recipient))
        world::requireLiberationExit(s,attacker,zone);
    // RB 10.10.1 lets an outside Major Power give conquered Chinese land to a
    // Chinese faction; the CCP and KMT themselves simply keep what they conquer.
    if(recipient==attacker&&attacker!= knownNations(s).ccp&&attacker!= knownNations(s).kmt&&s.nations.at(attacker).powerStatus=="major"&&
       chineseHomeCountry(s,zone)&&original!=attacker) {
        std::vector<Action> options{politicalAction(s,attacker,"politics_keep_capture",V(O{{"zone",V(zoneName(s,zone))}}))};
        for(const char* name:{"ccp","kmt"}) {
            const auto china=nationNumber(s,name);
            if(!s.politics.surrendered.contains(china)
                    &&(politicallyFriendly(s,attacker,china)||withdrawalEligibleRecipients.contains(china)))
                options.push_back(politicalAction(s,attacker,"politics_give_capture",V(O{
                    {"zone",V(zoneName(s,zone))},{"recipient",V(std::string(name))},
                    {"requires_withdrawal",V(!politicallyFriendly(s,attacker,china))}})));
        }
        // An unaligned transfer needs an actual friendly retreat/transport path.
        // The movement module supplies that proof; a policy flag never substitutes for validation.
        if(options.size()>1)queuePoliticalDecision(s,attacker,"politics_chinese_liberation",std::move(options));
    }
    queueNeutralRelocation(s,zone,neutralNonparticipants);
}

PoliticalPermission mayDeclareWar(const State& s,NationId actor,NationId target,DeclarationMode mode) {
    if(!s.nations.contains(actor)||!s.nations.contains(target)||actor==target)return {false,"Unknown/self declaration"};
    const auto& a=s.nations.at(actor);const auto& b=s.nations.at(target);
    if(s.politics.surrendered.contains(actor)||marked(a.gameFlags,mark::incorporated))return {false,"Inactive declaring nation"};
    if(s.politics.surrendered.contains(target)||marked(b.gameFlags,mark::incorporated))return {false,"Inactive target nation"};
    if(a.atWarWith.contains(target))return {false,"Already at war"};
    if(a.alliance&&a.alliance==b.alliance)return {false,"Same alliance"};
    const auto& known=knownNations(s);
    if(s.politics.chineseTruce&&((actor==known.ccp&&target==known.kmt)||(actor==known.kmt&&target==known.ccp)))return {false,"Use Chinese Truce termination"};
    if(b.powerStatus!="major"&&mode==DeclarationMode::MajorPowerDeclaration)return {false,"Minor declarations require land combat movement"};
    if(mode==DeclarationMode::LandAttack&&(s.clock.phase!=Phase::CombatMovement||(actor!=s.currentNation()&&!controlledBy(s,actor,s.currentNation()))))return {false,"Land attack outside actor's combat movement"};
    if(actor==known.kmt&&(warlord(s,target)||target==known.mongolia)) {
        // "If CCP previously has been eliminated" (RB 5.1, page 35; KMT sheet,
        // page 2): from the CCP's first elimination to the end of the game.
        const auto ccp=nationNumber(s, "ccp");
        const bool eliminated=!hasUnits(s,ccp)||(s.nations.contains(ccp)&&marked(s.nations.at(ccp).gameFlags,mark::civil_war_eliminated));
        if(!eliminated)return {false,"CCP has not been eliminated"};
        return {mode==DeclarationMode::LandAttack,"KMT warlord/Mongolia attack requires combat movement"};
    }
    if(actor==known.ccp&&warlord(s,target))return {mode==DeclarationMode::LandAttack,"Warlord attack requires combat movement"};
    if(actor== knownNations(s).ccp||actor== knownNations(s).kmt) {
        if(a.powerStatus=="major")return {true,{}};
        bool present=false;
        for(const auto& zone:possessedLand(s,target))present=present||chineseHomeCountry(s,zone);
        for(const auto& [id,u]:s.units)if(u.owner==target&&s.territories.contains(u.zone))present=present||chineseHomeCountry(s,u.zone);
        return {present,present?"":"Target has no presence in Chinese Home Country"};
    }
    if (s.isWorld() && actor!=known.dadao) return world::permission(s,actor,target,mode);
    if(actor== knownNations(s).japan)return {true,{}};
    if(actor==known.dadao&&chinese(s,target))return {mode==DeclarationMode::LandAttack,"Dadao Chinese attack exception"};
    return {false,"Controlled minors cannot initiate a new war"};
}
void declareWar(State& s,NationId actor,NationId target,DeclarationMode mode) {
    const auto permission=mayDeclareWar(s,actor,target,mode);require(permission.allowed,"Illegal declaration: "+permission.reason);
    commitDeclaration(s,actor,target);
}
bool invadesChina(const State& s,NationId attacker,ZoneId zone) {
    if(chinese(s,attacker))return false;
    const auto& known=knownNations(s);
    const auto original=originalNation(s,zone);
    return (original==known.ccp||original==known.kmt||warlord(s,original))&&
           !isNation(s,s.territories.at(zone).possessor,"dadao");
}
bool landAttackedByPartner(const State& s,NationId attacker,ZoneId zone) {
    const MarkKey key(mark::land_attack,zoneName(s,zone));
    for(const auto& [id,n]:s.nations)if(id!=attacker&&marked(n.turnFlags,key)&&
        !(s.isWorld() && world::jointFront(s,attacker,id,zone)))return true;
    return false;
}
void noteLandAttack(State& s,NationId attacker,ZoneId zone) {
    require(!landAttackedByPartner(s,attacker,zone),partnerAttackedLand);
    bool shared=false;  // Another nation moves in this Player Turn.
    for(const auto& [id,n]:s.nations)shared=shared||(id!=attacker&&movementController(s,id));
    if(shared)s.nations.at(attacker).turnFlags[MarkKey(mark::land_attack,zoneName(s,zone))]=1;
}
static void recordAttack(State& s,NationId attacker,ZoneId zone,std::optional<Bombardment> bombardment) {
    require(s.territories.contains(zone),"Land attack target is not land");
    const auto defender=s.territories.at(zone).possessor;
    require(defender!=attacker,"Cannot attack one's own possession");
    if(defender&&s.politics.chineseTruce&&((attacker== knownNations(s).ccp&&*defender== knownNations(s).kmt)||(attacker== knownNations(s).kmt&&*defender== knownNations(s).ccp)))
        throw std::runtime_error("Chinese Truce prevents attacking the other faction");
    if (!bombardment) noteLandAttack(s,attacker,zone);
    if (s.isWorld()) {
        world::checkAmericanAttack(s,attacker,zone);
        if (world::limitedAttack(s,attacker,zone)) return;
    }
    const bool invasion=invadesChina(s,attacker,zone);
    // Whether this attack starts a war with the KMT or the CCP: by invading
    // China, it starts one with each of them that is not of the attacker's
    // alliance and not yet at war with it.
    bool newChinaDeclaration=false;
    if(!chinese(s,attacker))for(const char* name:{"ccp","kmt"}) {
        const auto china=findNation(s,name);  // Empty if absent.
        if(china&&chinaInvasionTarget(s,attacker,*china,s.nations.at(*china))&&
           !s.nations.at(attacker).atWarWith.contains(*china))
            newChinaDeclaration=true;
    }
    const bool direct=defender && !s.nations.at(attacker).atWarWith.contains(*defender);
    if(direct)declareWar(s,attacker,*defender,DeclarationMode::LandAttack);
    if (s.isWorld() && isNation(s,attacker,"japan")) world::japaneseOriginalAttack(s,originalNation(s,zone),false);
    if(defender&&warlord(s,*defender)) {
        if(attacker== knownNations(s).kmt) {incorporateNation(s,*defender,nationNumber(s, "ccp"));refreshPoliticalState(s);}
        else {
            s.politics.attackedWarlords[*defender].insert(attacker);
            // RB4.9: warlords count as KMT to foreign powers, and those attacked
            // by CCP/Dadao join KMT only after Combat. RB4.5 assigns defense
            // choices before formal control. This records the defending policy
            // only; it grants no control, alignment, possession or asset credit.
            s.politics.pending["warlord_defense_player:"+ nationName(s, *defender)]=V(politicalPlayer(s,nationNumber(s, "kmt")));
        }
    }
    if(isNation(s, defender, "dadao")&&!chinese(s,attacker))s.politics.pending["dadao_attacked_by"]=V(nationName(s,attacker));
    if (s.isWorld() && attacker==knownNations(s).japan && !atWarWithMajor(s,attacker) &&
            bombardment!=Bombardment::RemoteFire && world::get(s,"oil_turn")!=s.clock.roundIndex+1) {
        s.world["oil_turn"]=world::num(s.clock.roundIndex+1);
        s.world["oil_lost"]=world::num(std::min(3,world::get(s,"oil_lost")+1));
    }
    if(invasion) {
        if (s.isWorld()) {
            bool counted=direct && chinese(s,*defender);
            // RCL-022 applies even if the holder is already at war or is
            // foreign. A warlord is part of China for this declaration.
            for(const auto& id:{knownNations(s).kmt,knownNations(s).ccp}) {
                if (!id || !chinaInvasionTarget(s,attacker,*id,s.nations.at(*id)) ||
                    s.nations.at(attacker).atWarWith.contains(*id)) continue;
                startWar(s,attacker,*id,counted);
                counted=true;
            }
            if (isNation(s,attacker,"japan") && world::option(s,"china_income").asString()=="attack")
                world::japaneseChinaBonus(s);
        }
        s.politics.foreignChinaWarPending=true;s.politics.chinaInvader=attacker;
        bool truce=newChinaDeclaration;
        if (s.isWorld() && s.nations.at(attacker).powerStatus=="major") {
            const auto& timing=world::option(s,"truce").asString();
            const auto key="invasion:"+nationName(s,attacker);
            truce=timing=="first"?!world::get(s,key):timing=="always"||newChinaDeclaration;
            s.world[key]=world::num(1);
        }
        if(truce)s.politics.pending["truce_foreign_declaration"]=V(true);
        for(auto& [id,n]:s.nations)if(chinaInvasionTarget(s,attacker,id,n)) {
            warPair(s,attacker,id);
            if(s.isWorld() && world::commonwealth(s,attacker))
                for(const auto& [partner,member]:s.nations)
                    if(world::sharesTurn(s,attacker,partner) && !s.politics.surrendered.contains(partner))
                        warPair(s,partner,id);
        }
        if(s.isWorld())refreshAlliances(s);
    }
}
void recordLandAttack(State& s,NationId attacker,ZoneId zone) {
    recordAttack(s,attacker,zone,std::nullopt);
}

void recordBombing(State& s,NationId attacker,ZoneId zone,Bombardment attack) {
    // The mission targets the zone. Registering an attrition battle also
    // marks the garrison as attacked. Strategic raids leave it available.
    if (s.isWorld()) recordAttack(s,attacker,zone,attack);
}

void surrenderNation(State& s,NationId nation,NationId attacker) {
    if(s.politics.surrendered.contains(nation))return;
    require(nation!= knownNations(s).ccp,"CCP never surrenders");
    s.politics.surrendered.insert(nation);
    if(nation== knownNations(s).kmt&&s.nations.contains(knownNations(s).ccp))s.nations.at(nationNumber(s, "ccp")).gameFlags[mark::one_china_bonus_eligible_at_surrender]=!possessedLand(s,nationNumber(s, "ccp")).empty();
    std::set<Id> removed;for(const auto& [id,u]:s.units)if(u.owner==nation)removed.insert(id);removePoliticalUnits(s,removed);
    for(auto& [id,t]:s.territories)if(t.possessor==nation)t.possessor.reset();
    auto& n=s.nations.at(nation);n.gameFlags[mark::surrendered]=1;if(n.treasury)n.treasury=0;
    for(auto it=s.repairs.begin();it!=s.repairs.end();)if(it->second.owner==nation)it=s.repairs.erase(it);else ++it;
    if (s.isWorld()) world::inheritMinors(s,nation);
    else for(auto& [id,minor]:s.nations)if(id!=nation&&minor.controllerNation==nation&&!marked(minor.gameFlags,mark::incorporated)) {
        std::optional<NationId> controller;
        for(const auto& [candidate,other]:s.nations)if(candidate!=nation&&other.alliance==n.alliance&&other.powerStatus=="major"&&!s.politics.surrendered.contains(candidate)) {controller=candidate;break;}
        minor.controllerNation=controller;if(controller)minor.player=s.nations.at(*controller).player;
        else if(nation== knownNations(s).japan&&id== knownNations(s).dadao) {
            minor.player="axis";minor.alliance="axis";minor.gameFlags[mark::direct_axis_control_after_japan_surrender]=1;
        } else {minor.player.reset();minor.gameFlags[mark::controller_unresolved]=1;}
    }
    A ships;for(auto it=s.construction.begin();it!=s.construction.end();) {
        if(it->second.owner!=nation){++it;continue;}
        if(it->second.type.isUnit()&&s.definition->catalog->unit(it->second.type.unit()).classes.contains(knownUnitClasses(s).naval)){ships.emplace_back(it->first);++it;}else it=s.construction.erase(it);
    }
    if(!ships.empty()) {
        require(!s.chance,"Cannot queue surrender dice over another chance event");
        requestPoliticalRoll(s,attacker,"politics_surrender_queues",12,V(O{{"nation",V(nationName(s,nation))},{"attacker",V(nationName(s,attacker))},{"ships",V(ships)}}),static_cast<int>(ships.size()));
    }
    queueObjectiveBonus(s);
}

PoliticsRules::PoliticsRules(std::shared_ptr<const Rules> gameplay):gameplay_(std::move(gameplay)) {}
Id PoliticsRules::id() const {return "gw36_v43_politics"+(gameplay_?"+"+gameplay_->id():"");}
std::vector<Action> PoliticsRules::actions(const State& s) const {
    auto out=influenceActions(s);auto warlords=warlordActions(s);out.insert(out.end(),warlords.begin(),warlords.end());
    if(gameplay_) {auto more=gameplay_->actions(s);out.insert(out.end(),more.begin(),more.end());}

    return out;
}
std::vector<Action> PoliticsRules::interrupts(const State& s) const {
    if(s.flags.contains(mark::strategic_naval_movement_in_progress)&&s.flags.at(mark::strategic_naval_movement_in_progress))return {};
    if(!s.decisions.empty())return {};
    std::vector<Action> out;
    for(const auto& [actor,a]:s.nations) {
        if(!a.player)continue;
        for(const auto& [target,b]:s.nations)if(mayDeclareWar(s,actor,target).allowed)out.push_back(politicalAction(s,actor,"politics_declare_war",V(O{{"target",V(nationName(s,target))}})));
    }
    return out;
}
bool PoliticsRules::phaseComplete(const State& s) const {
    return !gameplay_||gameplay_->phaseComplete(s);
}
void PoliticsRules::apply(State& s,const Action& a) const {
    if(a.kind=="politics_declare_war") {
        const auto actor=nationNumber(s,a.nation);
        const auto target=nationNumber(s,a.parameters.require("target").asString());
        if(actor!=s.currentNation()&&s.nations.at(actor).alliance!=s.nations.at(s.currentNation()).alliance) {
            queueDeclarationPriority(s,actor,target);
        }else declareWar(s,actor,target,DeclarationMode::MajorPowerDeclaration);
        return;
    }
    if(a.kind=="politics_priority_decline"||a.kind=="politics_priority_declare") {
        const auto context=pendingPolitical(s,s.decisions.back().continuation);
        releaseDecision(s,a);
        if(a.kind=="politics_priority_declare")declareWar(s,nationNumber(s,a.parameters.require("declaring_nation").asString()),
            nationNumber(s,a.parameters.require("target").asString()),DeclarationMode::MajorPowerDeclaration);
        const auto actor=nationNumber(s,context.require("actor").asString()),target=nationNumber(s,context.require("target").asString());
        if(!s.nations.at(actor).atWarWith.contains(target)) {
            if(a.kind=="politics_priority_declare")queueDeclarationPriority(s,actor,target);
            else if (s.isWorld()) queueDeclarationPriority(s,actor,target,context.require("next").asInt());
            else declareWar(s,actor,target,DeclarationMode::MajorPowerDeclaration);
        }
        return;
    }
    if(a.kind=="politics_choose_capital") {
        const auto nation=nationNumber(s,a.nation);
        const auto zone=zoneNumber(s,a.parameters.require("zone").asString());require(s.territories.at(zone).possessor==nation,"Capital choice lost possession");
        releaseDecision(s,a);s.politics.capitals[nation]=zone;s.politics.evolutionAwarded.insert(nation);s.flags.erase(MarkKey(mark::evolution_pending, a.nation));
        if(a.parameters.require("factory").asBool()) {
            const auto& node=mapNode(s,zone);const auto* city=node.find("is_city");
            FacilityState facility;facility.id=uniqueContinuation(s,"evolution_factory");facility.zone=zone;facility.type=city&&city->asBool()?knownFacilityTypes(s).major_factory:knownFacilityTypes(s).medium_factory;
            facility.flags[mark::placed_this_turn]=1;s.facilities.emplace(facility.id,std::move(facility));
        }
        continueCombatPoliticalResolution(s);return;
    }
    if(a.kind=="politics_relocate_neutral") {
        const auto key=a.parameters.require("relocation").asString();
        const auto unit=a.parameters.require("unit").asString();const auto zone=zoneNumber(s,a.parameters.require("zone").asString());
        require(s.politics.pending.contains(key)&&s.units.contains(unit),"Neutral relocation is no longer pending");
        const auto context=s.politics.pending.at(key);
        const auto destinations=nearestFriendlyLand(s,s.units.at(unit).owner,zoneNumber(s,context.require("origin").asString()));
        require(std::find(destinations.begin(),destinations.end(),zone)!=destinations.end(),"Neutral relocation destination is no longer nearest Friendly land");
        releaseDecision(s,a);relocateNeutralUnit(s,unit,zone);
        auto next=s.politics.pending.at(key).asObject();auto units=next.at("units").asArray();
        require(!units.empty()&&units.front().asString()==unit,"Unexpected neutral relocation continuation");
        units.erase(units.begin());next["units"]=V(units);s.politics.pending[key]=V(next);continueNeutralRelocation(s,key);return;
    }
    if(a.kind=="politics_keep_capture"||a.kind=="politics_give_capture") {
        releaseDecision(s,a);
        if(a.kind=="politics_give_capture") {
            const auto giver=nationNumber(s,a.nation);
            const auto zone=zoneNumber(s,a.parameters.require("zone").asString());
            const auto recipient=nationNumber(s,a.parameters.require("recipient").asString());
            changePossession(s,zone,recipient,PossessionCause::Transfer,giver);
            // A way out was required when offering the gift. Evolution may
            // have aligned the recipient with the giver in the meantime.
            if(a.parameters.require("requires_withdrawal").asBool() &&
                (!s.isWorld() || !politicallyFriendly(s,giver,recipient)))
                for(auto& [id,u]:s.units)if(u.owner==giver&&u.zone==zone&&
                    s.definition->catalog->unit(u.type).classes.contains(knownUnitClasses(s).land))
                    u.turnFlags[mark::must_withdraw_from_chinese_gift]=1;
        }
        return;
    }
    if(applyWarlordAction(s,a)||applyInfluenceAction(s,a))return;
    if(gameplay_){gameplay_->apply(s,a);refreshPoliticalState(s);return;}
    throw std::runtime_error("Unknown political action: "+a.kind);
}
void PoliticsRules::applyChance(State& s,const ChanceRequest& request,const ChanceOutcome& outcome) const {
    if(request.purpose=="politics_surrender_queues") {
        const auto context=pendingPolitical(s,request.continuation);erasePoliticalContinuation(s,request.continuation);
        const auto faces=effectiveResults(request,outcome);const auto& ships=context.require("ships").asArray();
        for(std::size_t i=0;i<ships.size();++i) {const auto id=ships[i].asString();if(faces[i]<=7)s.construction.erase(id);else s.construction.at(id).owner=nationNumber(s,context.require("attacker").asString());}
        continueCombatPoliticalResolution(s);return;
    }
    if(applyWarlordChance(s,request,outcome)||applyInfluenceChance(s,request,outcome))return;
    if(gameplay_){gameplay_->applyChance(s,request,outcome);refreshPoliticalState(s);return;}
    throw std::runtime_error("Unknown political chance continuation");
}
void PoliticsRules::beginTurn(State& s) const {
    const auto active=s.currentNation();
    for(auto& [id,n]:s.nations)if(controlledBy(s,id,active)||(id== knownNations(s).dadao&&active== knownNations(s).japan&&marked(n.gameFlags,mark::direct_axis_control_after_japan_surrender))) {
        n.turnFlags.clear();
        for(auto& [unitId,u]:s.units)if(u.owner==id){u.turnFlags.clear();u.commitments.clear();u.route.clear();u.turnOrigin=u.zone;u.movementAllowance=s.definition->catalog->stats(u.type,u.damage,catalogContext(s,id,u.zone)).movement;u.movementRemaining=u.movementAllowance;}
    }
    if(gameplay_)gameplay_->beginTurn(s);
    refreshPoliticalState(s);
}
void PoliticsRules::finishPhase(State& s) const {
    if(gameplay_)gameplay_->finishPhase(s);
    // No land attack comes after the Combat Phase, so RCL-024's marks go with it.
    if(s.clock.phase==Phase::Combat)
        for(auto& [id,n]:s.nations)
            for(auto it=n.turnFlags.begin();it!=n.turnFlags.end();) {
                if(it->first.base()==mark::land_attack)it=n.turnFlags.erase(it);
                else ++it;
            }
    if(s.clock.phase==Phase::Combat&&!marked(s.nations.at(s.currentNation()).turnFlags,mark::politics_combat_finished)) {
        s.nations.at(s.currentNation()).turnFlags[mark::politics_combat_finished]=1;
        beginCombatPoliticalResolution(s);
    }
}
void PoliticsRules::finishTurn(State& s) const {
    if(s.politics.surrendered.contains(s.currentNation()))s.clock.incomeCollected=true;
    else if(gameplay_)gameplay_->finishTurn(s);
    else {
        auto& n=s.nations.at(s.currentNation());
        const bool incomeAccount=s.currentNation()== knownNations(s).japan||s.currentNation()== knownNations(s).ccp||s.currentNation()== knownNations(s).kmt||n.powerStatus=="major";
        require(!incomeAccount||n.incomeKnown,"National income evaluation is not installed");
        int income=0;for(const auto& [id,value]:n.incomeComponents)income+=value;
        if(incomeAccount&&n.treasury&&(n.powerStatus!="major"||ownCapital(s,s.currentNation()))) {
            require(income>=0&&*n.treasury<=std::numeric_limits<int>::max()-income,"Invalid income collection");*n.treasury+=income;
        }
        s.clock.incomeCollected=true;
    }
    if(s.currentNation()== knownNations(s).japan&&!s.politics.surrendered.contains(knownNations(s).japan)) {
        const auto it=s.politics.capitals.find(nationNumber(s, "japan"));
        if(it!=s.politics.capitals.end()) {const auto owner=s.territories.at(it->second).possessor;if(owner&&s.nations.at(nationNumber(s, "japan")).atWarWith.contains(*owner))surrenderNation(s,nationNumber(s, "japan"),*owner);}
    }
}
void PoliticsRules::settle(State& s) const {
    if(gameplay_)gameplay_->settle(s);
}
} // namespace game::campaign
