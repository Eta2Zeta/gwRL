import test from "node:test";
import assert from "node:assert/strict";
import {combatDice,rollName,rollRows,rollsSince} from "../web/world/public/updates.js";

const meta={participants:{kmt:{name:"KMT"},ccp:{name:"CCP"}},zones:{sea_m1:{name:"M1"},land_paris:{name:"Paris"}},
    units:{destroyer:{name:"Destroyer"}},facilities:{},tech:{radar:{name:"Radar"}}};
const roll=(purpose,faces,extra={})=>({purpose,nation:"germany",faces:faces.map(v=>[v]),...extra});
function rows(purpose,faces,extra){
    const event=roll(purpose,faces,extra),output=rollRows(meta,event);
    assert(rollName(event));
    assert.deepEqual(output.flatMap(o=>o.dice.map(d=>d.faces)),event.faces);
    for(const r of output)assert(!/undefined|NaN|\[object Object\]/.test([r.title,r.target,r.result].join(" ")));
    return output;
}

test("An order shows all new dice in order, except those already on the battle board",()=>{
    const income=roll("world_income",[1,5]),shot=roll("land_combat_roll",[3],{battle:"spain"}),
        second=roll("world_income",[5,6]),escape=roll("naval_movement_slip",[4,6],{battle:"plan"});
    const view={revision:9,recent:[{revision:9,events:[escape]},{revision:8,events:[shot,second]},
        {revision:7,events:[income]},{revision:6,events:[shot]}]};
    assert.deepEqual(rollsSince({revision:6},view,[{key:"8.0"}]),[income,second,escape]);
    assert.deepEqual(rollsSince({revision:6},view),[income,shot,second,escape]);
    assert.deepEqual(rollsSince(view,view),[]);
    assert.deepEqual(rollsSince(null,view),[]);
});

test("Political targets use saved territories, paid influence, the natural 12 and both research options",()=>{
    assert(rows("recruitment_roll",[4],{threshold:4})[0].success);
    assert(!rows("recruitment_roll",[5],{threshold:4})[0].success);
    assert(rows("influence_roll",[5],{threshold:3,spend:2,target:"yunnan"})[0].success);
    const twelve=rows("influence_roll",[12],{threshold:7,spend:6,target:"yunnan"})[0];
    assert.equal(twelve.result,"Joins the KMT");
    assert.equal(twelve.success,false);
    assert.match(twelve.target,/11 or less/);
    assert.equal(rows("world_anti_diplomacy",[2],{target:"sweden",rival:"france",stage:2,threshold:2})[0].result,"Stage 2 → 0");
    assert.equal(rows("world_diplomacy",[3],{target:"sweden",stage:1,threshold:2})[0].result,"Stayed at stage 1");
    assert.equal(rows("warlord_alignment",[11],{warlord:"yunnan",recipient:"dadao",ccp_neighbor:true,dadao_neighbor:true})[0].result,"Joins Dadao");
    for(const high of [false,true]){
        const r={technology:"radar",threshold:7,stage:4,high};
        assert.equal(rows("economy_research:radar",[7],r)[0].result,"Complete");
        assert.equal(rows("economy_research:radar",[high?6:8],r)[0].result,"No advance");
    }
});

test("Production measures the credited increase, and the end roll uses the modified face and actual leader",()=>{
    const growth=rows("world_income",[12,4],{sides:12,before:6,after:18,ceiling:18})[0];
    assert.equal(growth.result,"+12 IPP");
    assert.match(growth.target,/full production/);
    assert.equal(rows("world_income",[2],{sides:6})[0].dice[0].sides,6);
    assert.equal(rows("world_income",[2])[0].dice[0].sides,null);
    const end={lost_capitals:2,threshold:1,modified:1};
    assert.equal(rows("world_game_end",[3],{...end,leader:"axis"})[0].result,"Axis victory");
    assert.equal(rows("world_game_end",[3],{...end,leader:""})[0].result,"Sudden death");
    assert.equal(rows("world_game_end",[4],{...end,modified:2,leader:"axis"})[0].result,"Play continues");
});

test("Convoy attacks pair D6 dice and distinguish possible losses, defenses, and shipment hits",()=>{
    const sea="sea_m1",raid={attack:2,defense:1};
    const pairs=rows("world_convoy",[5,2,1,6],{sea,raids:[raid,raid]});
    assert.deepEqual(pairs.map(r=>r.result),["Up to 4 IPP","No loss"]);
    assert(pairs.every(r=>r.dice.every(d=>d.sides===6)));
    const shots=[{target:2},{target:3,escort:"ship"}];
    assert.deepEqual(rows("world_convoy_defense",[3,3],{sea,shots}).map(r=>r.result),["Miss","Hit"]);
    const supply={sea,shipment:"lend_lease",interdiction:shots};
    assert.deepEqual(rows("world_interdiction",[2,4],supply).map(r=>r.result),["Supply cut","Miss"]);
    assert.equal(rows("world_interdict_escort",[2,4],supply)[0].result,"Hit");
    for(const purpose of ["world_force_strait","world_coastal_fire"])
        assert.deepEqual(rows(purpose,[3,4],{threshold:3}).map(r=>r.result),["Hit","Miss"]);
});

test("A capture or surrender still identifies missing ships, unfinished projects and transferred territories",()=>{
    const ship={owner:"france",type:"destroyer",zone:"sea_m1"};
    assert.equal(rows("naval_port_capture",[9],{ship})[0].result,"Destroyed");
    assert.equal(rows("naval_port_capture",[10],{ship,recipient:"italy"})[0].result,"Captured by Italy");
    const project={...ship,project:true};
    const summary=rows("world_french_surrender",[5,10,6],
        {subjects:[ship,project,{zones:["land_paris"]}],recipients:[null,"vichy","free_france"]});
    assert.deepEqual(summary.map(r=>r.result),["Destroyed","Vichy","Free France"]);
    assert.match(summary[0].title,/Destroyer.*M1/);
    assert.equal(summary[2].title,"Paris");
    assert.equal(rows("politics_surrender_queues",[7],{subjects:[project],recipients:[null]})[0].result,"Scrapped");
});

test("Raider and casualty disputes show ties and all throws, including rerolls and modifiers",()=>{
    const bonuses=[6,2];
    assert.equal(rows("naval_movement_slip",[4,8],{bonuses})[0].result,"Tie · roll again");
    assert.equal(rows("naval_movement_slip",[4,7],{bonuses})[0].result,"Slipped past");
    const search=roll("naval_raider_discovery",[3,9],{bonuses});
    assert.equal(rollRows(meta,search)[0].result,"Raider detected");
    const result=combatDice({battle:{attacker:"germany",defender:"france"}},search);
    assert.match(result[1].searchResult,/11.*Detected/);
    assert.equal(result[1].side,"attacker");
    const dispute={contestants:["germany","france"]};
    assert.deepEqual(rows("naval_shore_dispute",[5,5],dispute).map(r=>r.result),["Tie","Tie"]);
    assert.equal(rows("land_casualty_dispute",[5,6],dispute)[1].result,"Chooses");
    const old=roll("future_result",[5],{faces:[[4,5]],values:[6],sides:6});
    assert.deepEqual(rollRows(meta,old)[0].dice,[{faces:[4,5],value:6,sides:6}]);
    const firing=rows("naval_combat_roll",[3],{fire:[{threshold:2,asw_sub_bonus:1,submarine_target:true}]});
    assert.equal(firing[0].result,"Submarine hit");
});
