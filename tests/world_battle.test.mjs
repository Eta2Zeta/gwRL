import test from "node:test";
import assert from "node:assert/strict";
import {battleReport,combatChanges,combatIn,combatDice,shotResult} from "../web/world/public/updates.js";
import {landBattleNotice} from "../web/world/public/orders.js";

const zone="sea_a43";
const units={
    ship:{zone,owner:"germany",type:"battleship",attack:8,defense:8},
    sub:{zone,owner:"great_britain",type:"submarine",attack:3,defense:3},
};
const fleet={zone,attacker:"germany",defender:"great_britain",attackers:["ship"],defenders:["sub"]};
const entry=(revision,battle,events=[])=>({revision,events,action:{kind:"naval_progress_battle",params:{battle}}});
const roll={battle:"fight",zone,purpose:"naval_combat_roll",round:1,nation:"germany",
    faces:[[7],[2]],values:[7,2],fire:[{type:"battleship",nation:"germany",threshold:8},
        {type:"submarine",nation:"great_britain",threshold:3}]};

test("Movement plans and declared attacks stay off the battle board until combat starts",()=>{
    for(const stage of ["awaiting_combat_rules","naval_declared","air_declared","amphibious_declared"])
        assert(!combatIn({battles:{one:{stage}}}));
    const plan={stage:"naval_moving",plan:true};
    assert(!combatIn({decisionBattle:"move",battles:{move:plan}}));
    const battles={land:{stage:"post_capture"},fleet:{stage:"naval_air_defence"}};
    assert.equal(combatIn({battles},[entry(5,"fleet")]),"fleet");
    assert.equal(combatIn({battles,decisionBattle:"land"},[entry(5,"fleet")]),"land");
});

test("A city announces its limit before the last round and requires a retreat only when unresolved",()=>{
    const meta={zones:{madrid:{name:"Madrid",city:true,terrain:"mountain"}}};
    const city={zone:"madrid",roundLimit:3,stage:"retreat"};
    const early=landBattleNotice(meta,{...city,round:2,forced_retreat:false});
    assert.equal(early.count,"Round 2 of 3");
    assert(!early.forced);
    const final={...city,round:3,forced_retreat:true};
    const watching=landBattleNotice(meta,final,[]);
    assert.equal(watching.count,"Round 3 of 3");
    assert(watching.forced);
    assert.match(watching.reason,/Madrid is a city.*three rounds.*must retreat/);
    assert.match(watching.source,/1\.7\.7/);
    assert(!landBattleNotice(meta,{...city,round:3,result:"attacker_wins",stage:"finished"}).reason);
    for(const key of ["raid","invasion","attrition","clash","cancelled","plan"])
        assert.equal(landBattleNotice(meta,{...final,[key]:true}),null);
    assert.equal(landBattleNotice(meta,{...final,context:"port_attack"}),null);
    assert.equal(landBattleNotice(meta,{...final,zone:"sea_m1"}),null);
    const surprise=landBattleNotice(meta,{...city,attacker:"japan",roundLimit:0,surprise:true,round:4});
    assert.equal(surprise.count,"Round 4");
    assert.match(surprise.reason,/Surprise Attack/);
    assert(!surprise.forced);
});

test("The battle board distinguishes the one-round terrain rule, no possible fire, and optional retreats",()=>{
    const meta={zones:{field:{name:"Field",terrain:"normal"},city:{name:"Rome",city:true}}};
    const b={zone:"field",round:1,stage:"retreat"};
    const cold=landBattleNotice(meta,{...b,roundLimit:1,forced_retreat:true});
    assert(cold.forced);
    assert.match(cold.source,/1\.7\.5/);
    const stuck=landBattleNotice(meta,{...b,roundLimit:0,forced_retreat:true});
    assert.match(stuck.reason,/Neither side can fire/);
    assert.equal(landBattleNotice(meta,b),null);
    const old={...b,zone:"city",round:3};
    const retreat={kind:"land_retreat_begin"};
    assert(landBattleNotice(meta,old,[retreat]).forced);
    assert(!landBattleNotice(meta,old,[retreat,{kind:"land_continue_fighting"}]).forced);
    assert(!landBattleNotice(meta,{...old,stage:"choose_hits"}).forced);
    assert(!landBattleNotice(meta,{...old,surprise:true}).forced);
});

test("An interception that begins and ends inside one order retains both sides and the actual dice",()=>{
    const plan={...fleet,plan:true,stage:"naval_moving",fleet:["ship"],reaction_units:["sub"]};
    const before={units,battles:{move:plan},decisionBattle:"move"};
    const after={units:{ship:{...units.ship,damage:1}},battles:{}};
    const row=entry(10,"move",[{...roll,forces:fleet}]);
    row.action={kind:"naval_reaction_engage",params:{plan:"move"}};
    row.combat=combatChanges(before,after,row.action,row.events);
    assert.equal(row.combat.removed[0].type,"submarine");
    const previous={snapshot:before,revision:9};
    const view={snapshot:after,revision:10,recent:[row]};
    const result=battleReport(null,previous,view);
    assert(result.ended);
    assert.equal(result.forces.get("ship").unit.damage,1);
    assert.equal(result.forces.get("sub").status,"Lost");
    assert.deepEqual(result.newRolls[0].dice.map(d=>[d.side,d.value,d.hit]),
        [["attacker",7,true],["defender",2,true]]);
    assert.equal(battleReport(result,previous,view),result);
    assert.equal(battleReport(null,null,view),null,"No replay on loading an idle board");
    const oldHost=battleReport(null,previous,{...view,recent:[{...row,events:[roll],combat:undefined}]});
    assert.deepEqual(oldHost.newRolls[0].dice,result.newRolls[0].dice);
});

test("Simultaneous and repeated fire stays in engine order and never mixes another battle into this round",()=>{
    const fight={...fleet,stage:"naval_choose_hits",round:2,naval_pending_dead:["sub"]};
    const snapshot={units,battles:{fight},decisionBattle:"fight"};
    const view={revision:8,snapshot,recent:[entry(8,"fight",[{...roll,round:2}]),
        entry(7,"fight",[roll,roll]),entry(6,"other",[{...roll,battle:"other"}]),entry(5,"fight",[roll])]};
    const report=battleReport(null,{revision:6,snapshot},view);
    assert.deepEqual(report.newRolls.map(v=>v.key),["7.0","7.1","8.0"]);
    assert.equal(report.rounds.get(1).size,3);
    assert.equal(report.forces.get("sub").status,"Pending loss");
    const resumed=battleReport(null,null,view);
    assert.equal(resumed.newRolls.length,0);
    assert.deepEqual(resumed.rounds,report.rounds);
    const finished=entry(9,"fight");
    finished.combat={id:"fight",zone,result:"attacker_wins",round:2};
    const next=battleReport(report,view,{revision:9,snapshot:{units,battles:{}},recent:[finished,...view.recent]});
    assert.equal(next.battle.result,"attacker_wins");
    assert.equal(next.newRolls.length,0);
});

test("The firing side, die size, rerolls and modified results are independent of the player who clicked",()=>{
    const report={battle:fleet,forces:new Map()};
    const [shot]=combatDice(report,{...roll,faces:[[1,4]],values:[3],fire:[
        {type:"fighter",nation:"france",side:"defender",threshold:3}]});
    assert.equal(shot.side,"defender");
    assert.equal(shot.owner,"france");
    assert.deepEqual(shot.faces,[1,4]);
    assert.equal(shot.value,3);
    assert(shot.hit);
    const [damage]=combatDice(report,{...roll,purpose:"air_bomb_damage",fire:null,faces:[[5]],values:null});
    assert.equal(damage.sides,6);
    assert.equal(damage.value,5);
    assert(!damage.hit);
    assert.equal(shotResult({threshold:10,low_morale:true},10),"Low morale");
    const special={threshold:2,asw_sub_bonus:2};
    assert.equal(shotResult({...special,submarine_target:false},3),"Miss");
    assert.equal(shotResult({...special,submarine_target:true},4),"Submarine hit");
    assert.equal(shotResult(special,3),"Submarine only");
    assert.equal(shotResult(special,5),"Miss");
});
