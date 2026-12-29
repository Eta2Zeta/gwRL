#pragma once

#include "game/campaign.hpp"
#include "game/catalog.hpp"
#include "game/economy.hpp"
#include "game/politics.hpp"

namespace game::campaign {
State loadWorld(const std::filesystem::path& directory, const json::Value::Object& settings = {});
std::shared_ptr<const Rules> worldRules();

namespace world {
using V = json::Value;
using O = V::Object;
using A = V::Array;

inline V num(int value) { return V(static_cast<double>(value)); }
inline int get(const State& s, const Id& key, int missing = 0) {
    const auto it = s.world.find(key);
    return it == s.world.end() ? missing : it->second.asInt();
}
inline Id text(const State& s, const Id& key, const Id& missing = {}) {
    const auto it = s.world.find(key);
    return it == s.world.end() ? missing : it->second.asString();
}
inline const V& setup(const State& s) { return s.definition->rules.require("world_setup"); }
inline const V& option(const State& s, const Id& key) {
    return s.definition->rules.require("table").require(key);
}
inline bool commonwealth(const Id& who) {
    return who == "great_britain" || who == "fec" || who == "anzac";
}
inline bool commonwealth(const State& s, NationId n) {
    return commonwealth(nationName(s,n));
}
inline int date(const State& s) {
    const auto [y,m] = s.calendarDate();
    return 100*y+m;
}
inline Id slot(const State& s) { return s.definition->turnOrder.at(s.clock.nationIndex); }

V score(const State&);
int income(const State&,const Id&);
IncomeBreakdown incomeRate(const State&, NationId);
bool localPlacement(const State&, BuildType);
bool canPlaceLocal(const State&, NationId, UnitTypeId, ZoneId);
bool authorizedPurchase(const State&,const BuildChartRow&);
bool lendLease(const State&,NationId,NationId);
bool controlsEconomy(const State&,NationId);
bool canEnter(const State&,NationId,ZoneId,bool combat);
bool canAttack(const State&,NationId,ZoneId);
bool allies(const State&,NationId,NationId);
bool sharesTurn(const State&,NationId,NationId);
bool diplomacyAccess(const State&,NationId,NationId);
bool protectedZone(const State&,ZoneId);
bool escorting(const UnitState&);
bool raidCommitted(const State&,const UnitState&);
bool mayPass(const State&,NationId,ZoneId,ZoneId,const UnitState*,bool);
bool sphere(const State&,ZoneId);
void tookLand(State&,ZoneId,std::optional<NationId>,NationId,PossessionCause);
void onDeclaration(State&,NationId,NationId);
PoliticalPermission permission(const State&, NationId,NationId,DeclarationMode);

std::shared_ptr<const Catalog> catalog(const std::filesystem::path& directory, const V& sources);
void putPieces(State&, NationId, ZoneId, const V& pieces, const Id& prefix);
void queueShip(State&, const Id& nation, const Id& type, int position, const Id& prefix);
}
} // namespace game::campaign
