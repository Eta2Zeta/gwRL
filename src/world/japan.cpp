#include "game/world_battle.hpp"
#include "internal.hpp"

namespace game::campaign::world {
namespace {
const V& profile(const State& s) {
    return s.definition->rules.require("geography").require("rules").require("japan_kamikaze");
}

bool target(const State& s,const UnitState& u) {
    return !s.territories.contains(u.zone) && !u.carriedBy &&
        unitClass(s,u,knownUnitClasses(s).surface_ship) &&
        s.nations.at(nation(s,"japan")).atWarWith.contains(u.owner);
}

Id calendarKey(const State& s) {
    return "kamikaze:"+std::to_string(round(s));
}
} // namespace

int kamikazeAvailable(const State& s) {
    if (!s.isWorld() || !active(s,"japan") || (income(s,"usa")<63 && !get(s,"kamikaze_active"))) return 0;
    return std::max(0,std::min(profile(s).require("maximum_per_calendar_turn").asInt()-get(s,calendarKey(s)),
                               profile(s).require("maximum_per_game").asInt()-get(s,"kamikaze_total")));
}

int kamikazeRange(const State& s,ZoneId sea) {
    if (!s.isWorld()) return 0;
    const auto* entry=s.definition->rules.require("kamikaze_range").find(zoneName(s,sea));
    return entry?entry->asInt():0;
}
void commitKamikaze(State& s,int count) {
    if (count<0 || count>kamikazeAvailable(s)) throw std::runtime_error("Kamikaze limit exceeded");
    if (!count) return;
    increment(s,calendarKey(s),count);
    increment(s,"kamikaze_total",count);
}

bool offerKamikaze(State& s,BattleState& b,bool shore) {
    if (!s.isWorld() || b.data.find(world::battle::kamikaze) || b.attacker==knownNations(s).japan ||
        !s.nations.at(nation(s,"japan")).atWarWith.contains(b.attacker)) return false;
    const auto left=kamikazeAvailable(s);
    if (!left) return false;
    auto water=b.zone;
    if (shore) {
        if (!home(s,nation(s,"japan"),b.zone) || !isNation(s,b.defender,"japan")) return false;
        water=zone(s,b.data.require("sea").asString());
        if (b.data.require("cargo").asArray().empty()) return false;
    } else {
        if (b.data.require("context").asString()=="port_attack" || kamikazeRange(s,water)!=1 ||
            std::none_of(b.defenders.begin(),b.defenders.end(),[&](const auto& id) {
                return s.units.contains(id) && s.units.at(id).owner==knownNations(s).japan;
            }) || std::none_of(b.attackers.begin(),b.attackers.end(),[&](const auto& id) {
                return s.units.contains(id) && target(s,s.units.at(id));
            })) return false;
    }
    const Id kind=shore?"naval_kamikaze_shore":"naval_kamikaze_defense";
    Decision d;
    d.id=unique(s,"kamikaze_choice");
    d.nation="japan";d.kind=kind;d.reaction=true;d.continuation=b.id;
    for (int count=0;count<=left;++count)
        d.options.push_back(politicalAction(s,nation(s,"japan"),kind,
            V(O{{"count",num(count)},{"battle",b.id},{"sea",zoneName(s,water)}}),d.id));
    s.decisions.push_back(std::move(d));
    return true;
}

void japaneseActions(const State& s,std::vector<Action>& out) {
    if (slot(s)!="japan" || s.clock.phase!=Phase::CombatMovement ||
        s.flags.value(mark::immediate_naval_battles) || s.flags.value(mark::immediate_land_battles) ||
        !kamikazeAvailable(s)) return;
    std::set<ZoneId> targets;
    for (const auto& [id,u]:s.units) if (target(s,u) && kamikazeRange(s,u.zone)) targets.insert(u.zone);
    for (auto z:targets) {
        int allocated=0;
        for (const auto& [bid,b]:s.battles)
            if (b.zone==z && b.data.find(world::battle::kamikaze)) allocated+=b.data.require(world::battle::kamikaze).asInt();
        out.push_back(choice(s,"japan","kamikaze",{{"sea",zoneName(s,z)},{"count",num(allocated+1)}}));
    }
}

bool japaneseAction(State& s,const Action& a) {
    if (a.kind!="world_kamikaze") return false;
    const auto z=zone(s,field(a,"sea"));
    const auto japan=nation(s,"japan");
    commitKamikaze(s,1);
    for (auto& [id,b]:s.battles) {
        if (b.zone!=z || b.stage!="naval_declared" || b.attacker!=japan ||
            !b.data.find("context") || b.data.require("context").asString()!="standard") continue;
        auto data=b.data.asObject();
        data[world::battle::kamikaze]=num(1+(b.data.find(world::battle::kamikaze)?b.data.require(world::battle::kamikaze).asInt():0));
        for (const auto& [ship,u]:s.units)
            if (u.zone==z && target(s,u) && std::find(b.defenders.begin(),b.defenders.end(),ship)==b.defenders.end())
                b.defenders.push_back(ship);
        b.data=std::move(data);
        return true;
    }
    BattleState b;
    b.id=unique(s,"kamikaze");b.attacker=japan;b.zone=z;b.stage="naval_declared";
    b.flags[mark::naval_battle]=1;
    b.data=O{{world::battle::kamikaze,num(1)},{"context","standard"},{"origins",O{}},{"naval_entry_origins",A{}},{"round",num(1)}};
    for (const auto& [id,u]:s.units) if (u.zone==z && target(s,u)) {
        b.defenders.push_back(id);
        if (!b.defender.valid()) b.defender=u.owner;
    }
    if (b.defenders.empty()) throw std::runtime_error("No surface ship to target");
    const auto id=b.id;
    s.battleOrder.push_back(id);
    s.battles.emplace(id,std::move(b));
    return true;
}
} // namespace game::campaign::world
