#pragma once

#include "game/campaign.hpp"
#include "game/catalog.hpp"
#include "game/economy.hpp"
#include "game/politics.hpp"
#include "game/movement.hpp"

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
const V& option(const State&, const Id& key);
O tableSettings(const State&);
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

// Carrier aircraft earn the extra movement point on the attack flight to the chosen zone.
inline int surpriseFlight(const State& s,const UnitState& u,ZoneId z) {
    return s.isWorld() && u.owner==knownNations(s).japan &&
        (s.clock.phase==Phase::CombatMovement || s.clock.phase==Phase::Combat) &&
        (u.carriedBy || (u.turnFlags.value(mark::launched_from_carrier) && u.route.empty())) &&
        s.nations.at(u.owner).turnFlags.value(MarkKey(mark::surprise_attack_zone,zoneName(s,z)));
}
V score(const State&);
Id commander(const State&,NationId);
void assignSeats(State&,const O&);
int income(const State&,const Id&);
int ceiling(const State&,const Id&);
IncomeBreakdown incomeRate(const State&, NationId);
// A technology is chosen for the nation (or the whole Commonwealth). Keep
// enough factories stationary to cover rolls already taken, RB pp45, 49.
int researchRolls(const State&, NationId);
void spendResearchRoll(State&, NationId);
bool neededForResearch(const State&, NationId, const FacilityState&);
bool localPlacement(const State&, BuildType);
bool canPlaceLocal(const State&, NationId, UnitTypeId, ZoneId);
bool authorizedPurchase(const State&,const BuildChartRow&);
bool lendLease(const State&,NationId,NationId);
void inheritQueue(State&,NationId minor,NationId recipient);
SupplyRoute traceWorldSupply(const State&,NationId,ZoneId,std::optional<NationId>,bool naval,
                             const NumberSet<ZoneId>& excluded,const Id& factory={});
bool navalSupplyCut(const State&,NationId,ZoneId);
bool extraAidPort(const State&,NationId,std::optional<NationId>,NationId);
void refreshSailingOrders(State&,const Id&);
void addAidOptions(const State&,const BuildProject&,std::vector<Action>&);
bool controlsEconomy(const State&,NationId);
bool vacantTurn(const State&);
bool canEnter(const State&,NationId,ZoneId,bool combat,bool aircraft=false);
bool allies(const State&,NationId,NationId);
bool sharesTurn(const State&,NationId,NationId);
const BattleState* partnerSeaAttack(const State&,NationId,ZoneId);
bool diplomacyAccess(const State&,NationId,NationId);
bool railAccess(const State&,NationId traveller,NationId holder);
bool protectedZone(const State&,ZoneId);
bool secondSequence(const State&);
bool repeatMovement(State&);
bool militiaAttack(const State&,NationId,ZoneId);
bool germanTargetAllowed(const State&,ZoneId,bool bombing=false);
bool maginot(const State&,const FacilityState&);
bool barbarossa(const State&);
bool africaCorps(const State&,const Id&);
bool spanishPort(const State&,NationId,NationId);
bool limitedAttack(const State&,NationId,ZoneId);
bool localDefender(const State&,NationId,NationId,ZoneId);
void japaneseChinaBonus(State&);
void japaneseOriginalAttack(State&,NationId original,bool direct);
void requireLiberationExit(State&,NationId,ZoneId);
bool clash(const State&,const BattleState&);
bool jointFront(const State&,NationId,NationId,ZoneId);
bool overlord(const State&,ZoneId);
bool alliedParticipant(const State&,const UnitState&);
bool alliedLoad(const State&,const UnitState&,const UnitState&);
bool jointSea(const State&,ZoneId);
NationId attackLeader(const State&,NationId,ZoneId);
void recordCoalition(State&,BattleState&,const std::vector<Id>&);
bool jointConquest(const State&,NationId,ZoneId);
int kamikazeAvailable(const State&);
int kamikazeRange(const State&,ZoneId);
void commitKamikaze(State&,int count);
bool offerKamikaze(State&,BattleState&,bool shore);
bool escorting(const UnitState&);
void assignEscort(State&,const Id&);
bool raidCommitted(const State&,const UnitState&);
bool mayPass(const State&,NationId,ZoneId,ZoneId,const UnitState*,bool strategic,
             std::optional<NationId> recipient=std::nullopt);
bool mayFlyOver(const State&,NationId,ZoneId,ZoneId);
bool closedStrait(const State&,NationId,ZoneId,ZoneId);
bool balticDelivery(const State&,NationId);
bool supportsCombat(const State&,const UnitState&,ZoneId);
NumberSet<NationId> coastalDefenders(const State&,ZoneId from,ZoneId to,const Id& facility={});
bool shoreGuns(State&,const std::vector<Id>&,ZoneId from,ZoneId to,const Id& facility,O resume);
void resumeTransit(State&,const Id&,bool sortie);
void enterPort(State&,const Id&,const Id&,bool);
bool mayLand(const State&,ZoneId sea,ZoneId land);
bool specialSailing(const State&,const UnitState&,ZoneId);
bool americanCoast(const State&,ZoneId);
bool americanLand(const State&,ZoneId);
bool monroeSea(const State&,ZoneId);
bool usShipMove(const State&,const UnitState&,ZoneId,bool);
bool usMonroeTarget(const State&,NationId,ZoneId);
void checkAmericanAttack(State&,NationId,ZoneId);
void monroeEnd(State&);
void startSpecialSailing(State&,const Id&,ZoneId);
bool sphere(const State&,ZoneId);
void inheritMinors(State&,NationId defeated);
void tookLand(State&,ZoneId,std::optional<NationId>,NationId,PossessionCause);
void onDeclaration(State&,NationId,NationId,bool sameDeclaration=false);
PoliticalPermission permission(const State&, NationId,NationId,DeclarationMode);

std::shared_ptr<const Catalog> catalog(const std::filesystem::path& directory, const V& sources);
void putPieces(State&, NationId, ZoneId, const V& pieces, const Id& prefix);
void queueShip(State&, const Id& nation, const Id& type, int position, const Id& prefix);
}
} // namespace game::campaign
