#include "game/world.hpp"

#include "game/catalog.hpp"
#include "game/economy.hpp"
#include "game/movement.hpp"
#include "game/naval.hpp"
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

Action matching(const std::vector<Action>& menu, const Id& kind, const Id& who="", const O& params={}) {
    for (const auto& a:menu) {
        if (a.kind!=kind || (!who.empty() && a.nation!=who)) continue;
        bool ok=true;
        for(const auto& [k,v]:params)
            if (!a.parameters.find(k) || canonicalJson(a.parameters.require(k))!=canonicalJson(v)) ok=false;
        if (ok) return a;
    }
    throw std::runtime_error("No "+who+" "+kind+" "+canonicalJson(V(params)));
}

void play(Engine& e,const Id& kind,const Id& who="",const O& params={}) {
    try {
        e.step(matching(*e.legalActionMenu(),kind,who,params));
    } catch(const std::exception& error) {
        const auto& s=e.state();
        throw std::runtime_error(s.currentNationName()+" "+toString(s.clock.phase)+" "+
            (s.chance ? s.chance->purpose : !s.decisions.empty() ? s.decisions.back().kind : "")+" "+error.what());
    }
}
void interrupt(Engine& e,const Id& kind,const Id& who,const O& params={}) {
    e.interrupt(matching(*e.legalInterruptMenu(),kind,who,params));
}
void moveClock(State& s,int r,int turn,Phase phase=Phase::Production) {
    s.clock.roundIndex=s.clock.completedRounds=r;
    s.clock.nationIndex=turn;
    s.clock.phase=phase;
    s.clock.playerTurnSerial=r*9+turn;
    for (int i=0;i<9;++i) s.completedTurns[s.definition->turnNations.at(i)]=r+(i<turn);
    s.captureTurnStart();
}

Id addUnit(State& s,const Id& who,const Id& type,const Id& where,const Id& prefix) {
    putPieces(s,nationNumber(s,who),zoneNumber(s,where),V(O{{type,num(1)}}),prefix);
    for(auto& [id,u]:s.units) if (id.starts_with(prefix+"_")) {
        u.turnFlags.clear();
        u.movementRemaining=u.movementAllowance;
        return id;
    }
    throw std::runtime_error("Missing test piece "+prefix);
}

void conflict(State& s,const Id& a,const Id& b) {
    const auto n=nationNumber(s,a),m=nationNumber(s,b);
    s.nations.at(n).atWarWith.insert(m);
    s.nations.at(m).atWarWith.insert(n);
}
bool offered(const Engine& e,const Id& kind,const Id& id="") {
    for (const auto& a:*e.legalActionMenu()) if (a.kind==kind &&
        (id.empty() || (a.parameters.find("unit") && a.parameters.require("unit").asString()==id))) return true;
    return false;
}
void sail(Engine& e,const Id& ship,const A& path) {
    play(e,"naval_start_move","",{{"unit",ship}});
    for (const auto& a:e.legalActions()) if (a.kind=="naval_route" &&
        canonicalJson(a.parameters.require("request").require("path"))==canonicalJson(V(path))) {
        e.step(a);
        return;
    }
    throw std::runtime_error("No sailing from "+ship+" via "+canonicalJson(V(path)));
}

void passages(State s) {
    auto z=[&](const Id& id){return zoneNumber(s,"sea_"+id);};
    const auto uk=nationNumber(s,"great_britain"),ger=nationNumber(s,"germany"),su=nationNumber(s,"ussr");
    const Id ship=addUnit(s,"germany","destroyer","sea_a44","forced");
    const Id sub=addUnit(s,"germany","submarine","sea_a44","silent");
    const Id cap=addUnit(s,"germany","battleship","sea_a44","capital");
    const auto& u=s.units.at(ship);
    const auto& submarine=s.units.at(sub);
    const auto& battleship=s.units.at(cap);
    moveClock(s,2,0,Phase::CombatMovement);
    check(mayPass(s,ger,z("a44"),z("m2"),&u,false),"Gibraltar closed at peace");
    check(!mayPass(s,uk,z("a10"),z("a12"),&u,false) && mayPass(s,uk,z("a10"),z("a12"),&submarine,false),
          "Danish neutrality ignored");
    check(!mayPass(s,ger,z("m7"),z("m10"),&battleship,false) && mayPass(s,ger,z("m7"),z("m10"),&u,false),
          "Neutral Turkey did not distinguish battleships");
    check(!mayPass(s,ger,z("a18"),z("a24"),&u,false),"Neutral access to St. Lawrence without consent");
    auto negotiation=s;
    moveClock(negotiation,2,0);
    Engine asks(negotiation,worldRules(),5);
    play(asks,"world_request_passage","germany",{{"passage","canal_st_lawrence"}});
    play(asks,"world_grant_passage","great_britain");
    check(mayPass(asks.state(),ger,z("a18"),z("a24"),&u,false),"Canal access not recorded");
    interrupt(asks,"world_revoke_passage","great_britain");
    check(!mayPass(asks.state(),ger,z("a18"),z("a24"),&u,false),"Access survived revocation");
    conflict(s,"germany","great_britain");
    check(!mayPass(s,ger,z("m8"),z("i5"),&submarine,false),"Submarine used a closed canal");
    check(!mayPass(s,ger,z("m7"),z("m10"),&u,false),"Belligerent passed neutral Turkey");
    check(!mayPass(s,ger,z("a44"),z("m2"),nullptr,false) &&
          !mayPass(s,ger,z("a44"),z("m2"),&u,true),"Supply or strategic crossing forced Gibraltar");
    check(mayPass(s,ger,z("a44"),z("m2"),&u,false),"Could not force closed strait");
    for (const auto& [id,unit]:s.units) if(unit.zone==z("m2") || unit.zone==z("a44")) {
        if (unit.owner!=ger) s.units.at(id).zone=s.units.at(id).turnOrigin=z("a35");
    }
    Engine gate(s,worldRules(),42);
    gate.setDiceTapeForTesting({8,3});
    sail(gate,ship,{"sea_a44","sea_m2"});
    check(gate.state().chance && gate.state().chance->purpose=="world_force_strait","No strait defense");
    gate.resolveChance();
    check(gate.state().decisions.back().nation=="great_britain","Coastal battery decision routed incorrectly");
    auto saved=Engine::restore(s.definition,worldRules(),gate.serialize());
    play(saved,"world_coastal_fire","great_britain");
    saved.resolveChance();
    check(!saved.state().units.contains(ship) && saved.state().battles.empty(),"Sunk ship continued route");
    sail(saved,sub,{"sea_a44","sea_m2"});
    check(saved.state().units.at(sub).zone==z("m2") && !saved.state().chance &&
          saved.state().decisions.empty(),"Guns shot at a submarine");
    auto captured=s;
    captured.territories.at(zoneNumber(s,"land_lower_egypt")).possessor=ger;
    check(!mayPass(captured,ger,z("i5"),z("m8"),&u,false) &&
          mayPass(captured,ger,z("i5"),z("m8"),nullptr,false),"Same-turn canal restriction on supply");
    check(!mayLand(s,z("p72"),zoneNumber(s,"land_aus_queensland")),"Assault crossed Great Barrier Reef");
    conflict(s,"ussr","germany");
    check(!mayPass(s,su,z("m10"),z("m7"),nullptr,false) &&
          mayPass(s,su,z("m10"),z("m7"),nullptr,false,nationNumber(s,"spanish_republicans")),
          "Soviet aid exception leaked to ordinary supply");
    const auto polar=addUnit(s,"ussr","submarine","sea_a9","north");
    const auto polar2=addUnit(s,"ussr","submarine","sea_a9","north2");
    moveClock(s,2,2,Phase::NonCombatMovement);
    Engine e(s,worldRules(),7);
    play(e,"world_special_sailing","ussr",{{"unit",polar},{"destination","sea_p1"}});
    check(e.state().units.at(polar).zone==z("p1") && !offered(e,"naval_start_move",polar) &&
          !specialSailing(e.state(),e.state().units.at(polar2),z("p1")),"Northern route capacity or cost");
    const auto baltic=addUnit(s,"ussr","submarine","sea_a14","baltic");
    Engine submarineCanal(s,worldRules(),8);
    play(submarineCanal,"world_special_sailing","ussr",{{"unit",baltic},{"destination","sea_a9"}});
    check(submarineCanal.state().units.at(baltic).movementRemaining==0,"Baltic shortcut left movement");
}

void americanWaters(State s) {
    auto z=[&](const Id& id){return zoneNumber(s,"sea_"+id);};
    const auto usa=nationNumber(s,"usa");
    moveClock(s,2,8,Phase::CombatMovement);
    const auto ship=addUnit(s,"usa","destroyer","sea_a40","duty");
    NavalRouteRequest panama{{ship},{z("a40"),z("p76")},true};
    check(!validateNavalRoute(s,panama).allowed,"US navy moved below 35");
    auto coastal=s;
    const auto soviet=addUnit(coastal,"ussr","destroyer","sea_p76","monroe");
    Engine doctrine(coastal,worldRules(),37);
    sail(doctrine,ship,{"sea_a40","sea_p76"});
    const auto& skirmish=doctrine.state();
    check(skirmish.battles.size()==1 &&
          skirmish.battles.begin()->second.defenders==std::vector<Id>{soviet} &&
          !skirmish.nations.at(usa).atWarWith.contains(nationNumber(s,"ussr")) &&
          income(skirmish,"usa")==6,"Monroe defense was treated as a declaration");
    play(doctrine,"end_phase");
    play(doctrine,"naval_begin_battle");
    s.world["income:usa"]=num(35);
    check(!validateNavalRoute(s,panama).allowed,"Peacetime Panama access");
    auto duty=s;
    const auto guard=addUnit(duty,"usa","destroyer","sea_a25","guard");
    Engine protecting(duty,worldRules(),27);
    sail(protecting,guard,{"sea_a25","sea_a18","sea_a19"});
    check(escorting(protecting.state().units.at(guard)),"Peacetime convoy duty was not enforced");
    s.world["income:usa"]=num(63);
    check(validateNavalRoute(s,panama).allowed,"USA at wartime income cannot use Panama");
    s.world["income:usa"]=num(6);
    moveClock(s,2,0,Phase::CombatMovement);
    const auto ship2=addUnit(s,"germany","destroyer","sea_a43","outside");
    Engine e(s,worldRules(),42);
    sail(e,ship2,{"sea_a43","sea_a42"});
    play(e,"end_phase");
    check(income(e.state(),"usa")==63 && e.state().nations.at(usa).atWarWith.contains(nationNumber(s,"germany")),
          "Monroe marker did not trigger war");
}

void convoyRaids(State s) {
    conflict(s,"germany","great_britain");
    const auto gb=nationNumber(s,"great_britain"),ger=nationNumber(s,"germany");
    const Id atlantic="convoy_atlantic_line",africa="convoy_west_african_line";
    const Id a=addUnit(s,"germany","advanced_submarine","sea_a44","alpha");
    const Id b=addUnit(s,"germany","submarine","sea_a44","bravo");
    const Id c=addUnit(s,"great_britain","destroyer","sea_a44","charlie");
    s.nations.at(ger).technologyStages[technologyNumber(s,"advanced_submarines")]=4;
    s.nations.at(gb).treasury=19;
    moveClock(s,1,4,Phase::CombatMovement);
    Engine own(s,worldRules(),41);
    play(own,"world_escort","great_britain",{{"unit",c}});
    check(escorting(own.state().units.at(c)) && !offered(own,"naval_start_move",c),"Escort moved again");
    auto s2=own.state();
    play(own,"world_end_escort","great_britain",{{"unit",c}});
    check(!offered(own,"naval_start_move",c),"Cancelling escort reset movement");
    moveClock(s2,2,0,Phase::CombatMovement);
    Engine e(s2,worldRules(),5);
    play(e,"world_convoy_raid","germany",{{"unit",a},{"lines",A{atlantic,africa}}});
    check(!offered(e,"naval_start_move",a),"Committed raider could sail");
    play(e,"world_cancel_convoy_raid","germany",{{"unit",a}});
    play(e,"world_convoy_raid","germany",{{"unit",a},{"lines",A{atlantic,africa}}});
    play(e,"world_convoy_raid","germany",{{"unit",b},{"lines",A{atlantic}}});
    play(e,"end_phase");
    check(!offered(e,"end_phase"),"Skipped unresolved raid");
    e.setDiceTapeForTesting({6,1,6,1,4});
    play(e,"world_resolve_convoy");
    check(e.state().chance && e.state().chance->dice.size()==4,"Expected two D6 rolls per raider");
    e.resolveChance();
    auto next=Engine::restore(s.definition,worldRules(),e.serialize());
    check(matching(*next.legalActionMenu(),"world_allocate_convoy_loss").parameters.require("remaining").asInt()==9,
          "Wolfpack or escort modifier lost");
    play(next,"world_allocate_convoy_loss","germany",{{"line",africa},{"loss",num(3)}});
    check(next.state().nations.at(gb).treasury==10 && get(next.state(),"convoy_loss:"+atlantic)==6,
          "Shared convoy cap or bank loss wrong");
    check(next.state().chance && next.state().chance->dice.size()==1 && next.state().units.contains(b),
          "Escort fired too soon or per raider");
    next.resolveChance();
    play(next,"world_raid_casualty","germany",{{"unit",b}});
    check(next.state().units.contains(a) && !next.state().units.contains(b),"Wrong raider removed");
    play(next,"end_phase");
    play(next,"end_phase");
    play(next,"end_phase");
    check(!get(next.state(),"convoy_loss:"+atlantic),"Loss tracker not cleared");
    s2.territories.at(zoneNumber(s,"land_gbr_southern_england")).possessor=ger;
    Engine closed(s2,worldRules(),5);
    for (const auto& action:closed.legalActions())
        if (action.kind=="world_convoy_raid") for (const auto& line:action.parameters.require("lines").asArray())
            check(line.asString()!=atlantic,"An enemy held endpoint left a convoy open");
    s2.nations.at(gb).technologyStages[knownTechnologies(s2).anti_submarine_warfare]=4;
    Engine asw(s2,worldRules(),2);
    play(asw,"world_convoy_raid","germany",{{"unit",b},{"lines",A{africa}}});
    play(asw,"end_phase");
    play(asw,"world_resolve_convoy");
    asw.setDiceTapeForTesting({1,6,2,12});
    asw.resolveChance();
    check(asw.state().chance && asw.state().chance->dice.size()==2,"Missing ASW shot");
    asw.resolveChance();
    check(!asw.state().units.contains(b) && asw.state().nations.at(gb).treasury==19,
          "Failed raid escaped the ASW roll");
}

void accountsAndResearch(State s) {
    check(evaluateIncome(s,nationNumber(s,"ussr")).total==4,"Soviet peacetime income");
    check(evaluateIncome(s,nationNumber(s,"japan")).total==19,"Japan starts with oil trade");
    check(!mayDeclareWar(s,nationNumber(s,"usa"),nationNumber(s,"germany")).allowed,"Unmobilized USA declared war");
    moveClock(s,0,4);
    worldRules()->beginTurn(s);
    Engine e(s,worldRules(),14);
    const auto tech="improved_logistics";
    e.setDiceTapeForTesting({1});
    play(e,"economy_research","great_britain",{{"technology",tech}});
    e.resolveChance();
    for (auto name:{"great_britain","fec","anzac"}) {
        auto key=nationNumber(s,name);
        check(e.state().nations.at(key).technologyStages.at(technologyNumber(s,tech))==1,"Shared technology missing");
    }
    play(e,"economy_finish_research","great_britain");
    play(e,"economy_purchase","fec",{{"row","fec_major_gurkha"}});
    play(e,"economy_purchase","anzac",{{"row","anzac_major_infantry"}});
    check(e.state().nations.at(nationNumber(s,"fec")).treasury==1,"Indian purchase charged to wrong account");
    check(e.state().nations.at(nationNumber(s,"anzac")).treasury==0,"Australian purchase charged to wrong account");
    check(e.state().nations.at(nationNumber(s,"great_britain")).treasury==11,"Treasuries were combined");
    for(int i=0;i<4;++i) play(e,"end_phase");
    play(e,"economy_place","fec",{{"zone","land_india_bengal"}});
    play(e,"economy_place","anzac",{{"zone","land_aus_sydney"}});
    for (int i=0;i<2;++i) play(e,"economy_place","great_britain");
    play(e,"end_phase");
    check(e.state().currentNationName()=="france","Shared turn did not advance to France");
    check(e.state().nations.at(nationNumber(s,"fec")).treasury==6 &&
          e.state().nations.at(nationNumber(s,"anzac")).treasury==3 &&
          e.state().nations.at(nationNumber(s,"great_britain")).treasury==22,"Commonwealth income collection");
}

void politicsAndControl(const State& s) {
    auto game=Engine::start(s,worldRules(),9);
    interrupt(game,"world_offer_pact","ussr",{{"to","japan"}});
    play(game,"world_accept_pact","japan");
    const auto ussr=nationNumber(s,"ussr"),japan=nationNumber(s,"japan");
    check(!mayDeclareWar(game.state(),japan,ussr).allowed,"Pact did not prevent war");
    interrupt(game,"world_break_pact","japan");
    check(game.state().nations.at(japan).treasury==11 && mayDeclareWar(game.state(),japan,ussr).allowed,
          "Breaking Japanese-Soviet pact");
    play(game,"economy_finish_research");
    play(game,"end_phase");
    play(game,"world_annex","germany",{{"zone","land_aut_austria"}});
    auto austria=zoneNumber(s,"land_aut_austria");
    check(game.state().territories.at(austria).possessor==nationNumber(s,"germany"),"Austrian annexation failed");
    check(income(game.state(),"great_britain")==12 && income(game.state(),"france")==7,"Annexation raises incomes");
    for (const auto& a:game.legalActions()) check(a.kind!="world_annex","Two German annexations on one turn");
    auto mid=game.state();
    declareWar(mid,nationNumber(s,"germany"),nationNumber(s,"poland"),DeclarationMode::LandAttack);
    auto poland=nationNumber(s,"poland");
    check(politicalPlayer(mid,poland)=="allies" && !mid.nations.at(poland).controllerNation,"Early neutral control");
    worldRules()->settle(mid);
    Engine during(mid,worldRules(),1);
    during.setDiceTapeForTesting({1,1,2,2});
    during.resolveChance();
    during.resolveChance();
    check(income(during.state(),"great_britain")==14 && income(during.state(),"france")==11,"Immediate income rolls");
    play(during,"end_phase");
    play(during,"end_phase");
    check(controlledBy(during.state(),poland,nationNumber(s,"great_britain")),"Control not assigned after combat");
    interrupt(during,"politics_declare_war","germany",{{"target","great_britain"}});
    check(income(during.state(),"great_britain")==25 && income(during.state(),"france")==18 &&
          income(during.state(),"anzac")==7 && income(during.state(),"usa")==11,"War did not mobilize the West");
    check(during.state().territories.at(zoneNumber(s,"land_pol_warsaw")).possessor==nationNumber(s,"great_britain"),
          "Poland did not align after a common war");
    auto japanTurn=s;
    moveClock(japanTurn,0,3);
    declareWar(japanTurn,japan,nationNumber(s,"usa"),DeclarationMode::MajorPowerDeclaration);
    check(income(japanTurn,"usa")==63 && japanTurn.construction.size()==20,
          "Japan-USA war did not trigger mobilization or conditional carriers");
}

void frenchSurrender(State s) {
    auto germany=nationNumber(s,"germany"),france=nationNumber(s,"france");
    moveClock(s,0,0,Phase::Combat);
    declareWar(s,germany,france,DeclarationMode::MajorPowerDeclaration);
    changePossession(s,zoneNumber(s,"land_fra_paris"),germany,PossessionCause::Capture);
    auto rules=worldRules();
    rules->settle(s);
    while (s.chance && s.chance->purpose=="world_income") {
        Engine temp(s,rules,1);
        temp.resolveChance();
        s=temp.state();
    }
    check(s.chance && s.chance->purpose=="world_french_surrender","Missing French succession roll");
    Engine game(s,rules,45);
    game.setDiceTapeForTesting(std::vector<int>(s.chance->dice.size(),9));
    auto resumed=Engine::restore(s.definition,rules,game.serialize());
    game.resolveChance();resumed.resolveChance();
    check(game.serialize()==resumed.serialize(),"France surrender replay diverged");
    auto vichy=nationNumber(s,"vichy"),free=nationNumber(s,"free_france");
    check(game.state().nations.at(germany).treasury==26,"French cash was lost");
    check(game.state().territories.at(zoneNumber(s,"land_cochinchina")).possessor==nationNumber(s,"japan"),
          "Indochina grouping missed");
    check(game.state().territories.at(zoneNumber(s,"land_fra_southern_france")).possessor==vichy &&
          game.state().territories.at(zoneNumber(s,"land_french_guiana")).possessor==free,"French territorial split");
    play(game,"world_capital","free_france");
    check(game.state().politics.capitals.contains(free),"Free French capital missing");
}


void treatyAndVictory(State s) {
    check(score(s).require("objectives").asArray().size()==26,"Incomplete objective list");
    const auto rules=worldRules();
    const auto germany=nationNumber(s,"germany"), britain=nationNumber(s,"great_britain");
    moveClock(s,16,8,Phase::PlaceUnits);
    rules->beginTurn(s);
    rules->settle(s);
    while (s.chance) {
        Engine temp(s,rules,1);
        temp.resolveChance();
        s=temp.state();
    }
    Engine tied(s,rules,52);
    tied.setDiceTapeForTesting({1,1});
    play(tied,"end_phase");
    check(tied.state().chance && tied.state().chance->purpose=="world_game_end","July 1944 game end roll missing");
    tied.resolveChance();
    check(!tied.state().terminal && get(tied.state(),"sudden_death"),"Top tie must enter sudden death");
    play(tied,"end_phase");
    check(tied.state().currentNationName()=="germany","January 1945 did not start");
    auto position=tied.state();
    declareWar(position,germany,britain,DeclarationMode::MajorPowerDeclaration);
    moveClock(position,17,0,Phase::PlaceUnits);
    position.construction.clear();
    auto lead=score(position).require("leader").asString();
    check(!lead.empty(),"War left no leader");
    Engine ending(position,rules,7);
    play(ending,"end_phase");
    check(!ending.state().decisions.empty(),"Sudden death should offer a roll");
    check(ending.state().decisionPlayer()==lead,"Wrong alliance decides whether to roll");
    ending.setDiceTapeForTesting({1});
    play(ending,"world_try_game_end");
    ending.resolveChance();
    check(ending.state().terminal && get(ending.state(),"sudden_death") && text(ending.state(),"winner")==lead,
          "Sudden death did not finish on the correct national turn");
    check(ending.legalActions().empty() && ending.legalInterrupts().empty(),"Terminal game accepted new actions");
    auto restored=Engine::restore(s.definition,rules,ending.serialize());
    check(restored.serialize()==ending.serialize(),"Terminal replay mismatch");
    auto direct=position;
    direct.world.erase("sudden_death");
    direct.world.erase("scored:"+std::to_string(16*9+8));
    moveClock(direct,16,8,Phase::PlaceUnits);
    Engine normal(direct,rules,9);
    normal.setDiceTapeForTesting({1});
    play(normal,"end_phase");
    normal.resolveChance();
    check(normal.state().terminal && text(normal.state(),"winner")==lead && normal.state().clock.completedRounds==17,
          "Ordinary game end did not score the last round");
}

void firstRound(const State& s) {
    auto game=Engine::start(s,worldRules(),11);
    int choices=0;
    std::set<Id> nations;
    while (!game.state().clock.completedRounds && choices++<130) {
        const auto& state=game.state();
        nations.insert(state.currentNationName());
        if (state.chance) { game.resolveChance(); continue; }
        auto menu=game.legalActionMenu();
        check(!menu->empty(),"No move in "+state.currentNationName()+" "+toString(state.clock.phase));
        auto chosen=menu->front();
        for (const auto& kind:{"end_phase","economy_finish_research","economy_place"}) {
            auto it=std::find_if(menu->begin(),menu->end(),[&](const Action& a){return a.kind==kind;});
            if (it!=menu->end()) {chosen=*it;break;}
        }
        game.step(chosen);
    }
    check(nations.size()==9 && game.state().clock.completedRounds==1,"Opening round did not complete");
    check(game.state().nations.at(nationNumber(s,"japan")).treasury==35,"Japan collected regional income");
    check(game.state().nations.at(nationNumber(s,"usa")).treasury==12,"USA collected full production at peace");
    check(game.state().nations.at(nationNumber(s,"ussr")).treasury==8,"Soviet peacetime collection");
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
        accountsAndResearch(s);
        convoyRaids(s);
        passages(s);
        americanWaters(s);
        politicsAndControl(s);
        frenchSurrender(s);
        treatyAndVictory(s);
        firstRound(s);
        std::cout<<"World tests passed\n";
    } catch (const std::exception& ex) {
        std::cerr<<ex.what()<<'\n';
        return 1;
    }
}
