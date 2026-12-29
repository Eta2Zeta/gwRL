#include "game/world.hpp"

#include "game/catalog.hpp"
#include "game/economy.hpp"
#include "game/movement.hpp"
#include "game/politics.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using namespace game::campaign;
using namespace game::campaign::world;
const auto directory = std::filesystem::path(GWRL_SOURCE_DIR) / "game_content/scenarios/world_1936";

void check(bool valid, const std::string& explanation) {
    if (!valid) throw std::runtime_error(explanation);
}
void setupAndRestore(const State& s) {
    check(s.definition->geography.require("nodes").asObject().size()==539 && s.territories.size()==381,
          "World scenario must use the full map");
    check(s.nations.size()==70 && s.units.size()==551 && s.facilities.size()==302 && s.rails.size()==274,
          "Starting inventories disagree");
    check(s.construction.size()==17 && s.construction.at("queue_1_germany_battleship").remainingPayments==std::vector<int>{6,6},
          "Ship stage counted twice");
    int berthed=0, carried=0;
    for(const auto& [id,unit]:s.units) {
        if (unit.carriedBy) ++carried;
        if (auto dock=unit.gameFlags.argumentAfter(mark::in_port,"")) {
            ++berthed;
            check(s.facilities.at(*dock).zone==unit.zone,"Ship left outside its setup port");
        }
    }
    check(berthed==24 && carried==4,"Printed berths or carrier loads lost");
    check(s.nations.at(nationNumber(s,"japan")).treasury==16,"Regional cash leaked to world");
    check(originalNation(s,zoneNumber(s,"land_fiji"))==nationNumber(s,"fec"),"Default Pacific table ruling");
    check(railRegion(s,zoneNumber(s,"land_aus_queensland"))=="asia","Australian rail selection missing");
    const auto germany=nationNumber(s,"germany");
    auto c=catalogContext(s,germany);
    const auto& cat=*s.definition->catalog;
    check(!cat.purchaseEligibility("germany_major_medium_armor",c).allowed,"German armor appeared early");
    c.year=1938; c.month=7;
    check(cat.purchaseEligibility("germany_major_medium_armor",c).allowed,"July 1938 German armor absent");
    check(!cat.purchaseEligibility("germany_major_tiger_i",c).allowed,"Tiger needs technology");
    c.technologies.insert(technologyNumber(s,"heavy_armor"));
    check(cat.purchaseEligibility("germany_major_tiger_i",c).allowed,"German heavy armor unlock missing");
    auto game=Engine::start(s,worldRules(),7);
    check(game.state().currentNationName()=="germany","Incorrect first turn");
    auto restored=Engine::restore(s.definition,worldRules(),game.serialize());
    check(restored.serialize()==game.serialize(),"World save changed at reload");
    check(game.state().serialize()==canonicalJson(game.state().toJson()),"World state representations disagree");
    const auto start=game.state().planningKey();
    auto altered=game.state().clone();
    altered.world["income:usa"]=num(14);
    check(altered.planningKey()!=start,"World income not included in decision key");
}

void riverChoice(State s, bool continuous) {
    const auto who=nationNumber(s,"kmt");
    const auto path=zoneNumbers(s,{"land_tibet","land_china_sikang","land_china_yunnan","land_china_kweichow"});
    for (const auto zone:path) s.territories.at(zone).possessor=who;
    s.clock.nationIndex=7;
    s.clock.phase=Phase::NonCombatMovement;
    auto& unit=s.units.at("setup_kmt_land_china_nanking_infantry_1");
    unit.zone=unit.turnOrigin=path.front();
    s.captureTurnStart();
    auto result=validateRoute(s,{unit.id,path,MovementMode::StrategicRiver});
    check(result.allowed!=continuous,"Changing channel in a zone: "+result.reason);
    check(validateRoute(s,{unit.id,{path[0],path[1],path[2]},MovementMode::StrategicRiver}).allowed,
          "Continuous western route rejected");
    check(validateRoute(s,{unit.id,{path[0],path[1]},MovementMode::StrategicRiver}).allowed,
          "Single river link rejected");
}

void choices(const State& s) {
    auto changed=loadWorld(directory,{{"land_fiji","great_britain"},{"australia","separate"},{"rivers","continuous"}});
    check(originalNation(changed,zoneNumber(changed,"land_fiji"))==nationNumber(changed,"great_britain"),
          "Island setting not applied");
    check(originalNation(changed,zoneNumber(changed,"land_gilbert_islands"))==nationNumber(changed,"fec"),
          "One island override changed another island");
    check(railRegion(changed,zoneNumber(changed,"land_aus_queensland"))=="separate","Rail override ignored");
    riverChoice(s,false);
    riverChoice(changed,true);
    bool failed=false;
    try { State::fromJson(changed.definition,s.toJson()); } catch(const std::exception&) { failed=true; }
    check(failed,"Restored a save under different table rules");
}
}
int main() {
    try {
        auto s=loadWorld(directory);
        setupAndRestore(s);
        choices(s);
        std::cout<<"World tests passed\n";
    } catch (const std::exception& ex) {
        std::cerr<<ex.what()<<'\n';
        return 1;
    }
}
