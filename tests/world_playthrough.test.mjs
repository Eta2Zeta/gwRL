// Opt-in integration game. Give only the engine a fixed seed in this test.
// The players still receive the normal menus and submit seat-scoped orders.
import test from "node:test";
import assert from "node:assert/strict";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { Engine } from "../web/world/engine.mjs";
import { HOTSEAT } from "../web/world/room.mjs";
import { applyUpdate, battleReport, rollsSince, rollRows } from "../web/world/public/updates.js";
import { areasFor,arrangeForces,allowedSpot } from "../web/world/public/placement.js";
import { silhouettes } from "../web/world/public/silhouettes.js";
import { serve } from "../web/world/server.mjs";
import { describe, quantityLimit, stackKey } from "../web/world/public/orders.js";

const priority={
    world_try_game_end:1000,politics_priority_decline:990,politics_priority_declare:-600,
    world_blitzkrieg:600,world_barbarossa:600,world_annex:580,world_align:500,
    economy_finish_research:700,economy_place:600,world_place_award:590,world_call_to_arms:590,
    economy_advance:460,economy_repair:450,economy_lease_deliver:560,
    world_advance_technology:510,world_brigade:440,recruitment_roll:420,influence_roll:430,
    naval_route:460,naval_engage_force:550,naval_cancel_move:10,naval_force_remove:-420,
    naval_reaction_engage:320,naval_scramble:320,naval_screen_confirm:640,naval_screen_add:300,
    naval_declare_assault:470,naval_begin_assault:480,naval_select_surprise_zone:490,
    air_support:460,air_assault:450,air_ground_attack:440,air_land_noncombat:240,air_bomb:420,
    naval_air_attack:420,naval_port_attack:390,world_resolve_convoy:615,end_phase:100,
};
function choose(offers,played,units,random,required) {
    const landing=new Set(required.filter(r=>["flight","deck","screen"].includes(r.reason)).map(r=>r.unit));
    const militia=new Set(required.filter(r=>r.reason==="militia").map(r=>r.unit));
    let best=-Infinity,choice;
    for(const a of offers) {
        if(a.interrupt)continue;
        const k=a.kind,count=played.get(k)||0;
        let weight=priority[k]||0;
        if (k==="economy_research" && count<2) weight=800;
        if (k==="economy_purchase" && count<2 && !a.fromType &&
            ["infantry","artillery","destroyer","submarine","fighter","cavalry","militia"].includes(a.type)) weight=530;
        if (k==="world_diplomacy" && !count) weight=360;
        if (k==="economy_lease_declare" && !count) weight=400;
        if (k==="world_convoy_raid" && count<2) weight=520;
        if (k==="world_escort" && !count) weight=360;
        if (k==="movement_route" && count<(a.params.combat?7:9)) weight=410;
        // Repeated transfers between two decks in a sea zone can be
        // reversed indefinitely. A new flight still needs a landing.
        if (k==="air_land_noncombat" && played.has(k+":"+a.params.unit)) weight=70;
        if (landing.has(a.params.unit) && ["air_land_noncombat","air_failed_landing","air_screen_continue"].includes(k))
            weight=k==="air_failed_landing"?180:810;
        if ((k==="naval_unload" && militia.has(a.params.unit)) ||
            (k==="air_unload" && militia.has(a.params.cargo))) weight=720;
        if (k==="naval_force_add") weight=played.has(a.params.plan)?-300:540;
        if (k==="naval_start_move" && count<2 && !units.has(a.params.unit)) weight=450;
        if (k==="naval_load" && count<2) weight=320;
        if (/_(begin_battle|progress_battle|finish_battle|progress_mission)$/.test(k)) weight=630;
        if (k.includes("casualty")) weight=300;
        if (k.includes("continue")) weight=290;
        if (k.includes("retreat")) weight=140;
        const value=weight+random();
        if (value>best) {choice=a;best=value;}
    }
    return choice;
}

const hotseat=process.env.GWRL_TEST_HOTSEAT==="1";
const count=hotseat?3:Number(process.env.GWRL_TEST_SEATS||6);
const quickCombat=!hotseat && process.env.GWRL_TEST_AUTOMATIC==="1";
test((hotseat?"Hotseat":count+" connected seats")+" · production and combat through final scoring",{
    skip:!process.env.GWRL_ACTIVE_GAME,timeout:3600000,
},async t=>{
    const seed=Number(process.env.GWRL_TEST_SEED||103);
    const request=Engine.prototype.request;
    // TestContext mocks retain every returned promise, including its entire
    // game state. Replace just this isolated test worker's seed and keep no history.
    Engine.prototype.request=function(command){
        if(command.op==="open")command={...command,seed:String(seed)};
        return request.call(this,command);
    };
    t.after(()=>{Engine.prototype.request=request;});
    let value=seed;
    const random=()=>((value=(Math.imul(value,1664525)+1013904223)>>>0)/4294967296);
    const folder=mkdtempSync(join(tmpdir(),"world-play-"));
    const start=()=>serve({folder,port:0,hotseat});
    let app=await start();
    t.after(async()=>{await app?.close();rmSync(folder,{force:true,recursive:true});});
    async function call(path,key,data) {
        const res=await fetch(app.local+"/api/"+path,{
            method:data?"POST":"GET",signal:AbortSignal.timeout(70000),
            headers:{"Content-Type":"application/json",...(hotseat?{"X-World-Hotseat":"1"}:key?{Authorization:"Bearer "+key}:{})},
            body:data?JSON.stringify(data):undefined,
        });
        const body=await res.json();
        assert.equal(res.status,200,body?.error||path);
        return body;
    }
    const settings=!hotseat && process.env.GWRL_TEST_RULINGS==="followups"?{
        naval_purpose:"committed",landing_screen:"separate",mixed_screen:"together",scramble_return:"battle",
        blocked_advance:"wait",delivered_upgrade:"expire",danish:"western",
    }:{};
    const keys=[null];
    if(!hotseat){
        const {players}=await call("start",app.room.hostKey,{count,quickCombat,settings});
        for(const p of players)keys.push((await call("claim",null,{name:"Seat "+p.id,invite:p.invite})).key);
    }
    const meta=await call("meta",keys[1]);
    const areas=areasFor(meta);
    const wars=[["germany","great_britain"],["germany","france"],["japan","usa"],
        ["italy","great_britain"],["japan","great_britain"],["germany","ussr"],["japan","ussr"]];
    const played=new Map(),units=new Set(),kinds=new Set(),seats=new Set(),rolls=new Set();
    const reopen=async()=>{
        const {snapshot,revision,actingSeat,layout}=app.room.state(0);
        await app.close();app=null;
        app=await start();
        const after=await call("state",keys[actingSeat||1]);
        assert.equal(after.revision,revision);
        assert.equal(after.snapshot.key,snapshot.key);
        assert.equal(after.actingSeat,actingSeat);
        assert.deepEqual(after.layout,layout);
        for(const [key,value] of Object.entries(settings))assert.equal(after.config.settings[key],value);
    };
    let turn="",steps=0,turns=0,round=0,automatic=0,defenses=0,report=null;
    while(!app.room.position.snapshot.terminal){
        const {snapshot:s,revision,actingSeat}=app.room.state(0);
        if(s.round!==round) {
            round=s.round;
            console.log("Round",round,"at order",revision,"heap",Math.round(process.memoryUsage().heapUsed/1e6),"MB");
            assert(round<=36,"Game did not reach scoring");
        }
        if(turn!==s.round+" "+s.turn) {
            turn=s.round+" "+s.turn;turns++;steps=0;played.clear();units.clear();
            const {layout,powers}=app.room.state(actingSeat);
            const occupied=arrangeForces(areas,s,layout);
            assert.equal([...occupied.values()].reduce((n,p)=>n+p.total,0),Object.keys(s.units).length);
            for(const u of [...Object.values(s.units),...Object.values(s.facilities)])assert(silhouettes[u.type],u.type);
            for(const [id,point] of Object.entries(layout.points))
                assert(allowedSpot(areas.get(s.units[id].zone).rings,...point),id);
            const force=[...occupied.values()].flatMap(p=>p.spots).find(p=>
                powers.includes(p.stack.u.owner)&&!p.pinned&&p.stack.ids.every(id=>!layout.points[id]));
            if(force){
                const {x,y,stack}=force;
                await call("layout",keys[actingSeat],{revision,version:layout.version,unit:stack.ids[0],zone:stack.u.zone,x,y});
                assert.equal(app.room.revision,revision);
            }
            if (turns===10 || turns===87) await reopen();
        }
        if(++steps>750){
            t.diagnostic(JSON.stringify({required:s.required,orders:app.room.journal().slice(0,5).map(r=>r.caption)}));
            assert.fail("Stalled in "+turn+" "+s.phase+" "+s.prompt);
        }
        let seat=actingSeat,action;
        if(!s.prompt && wars.length) {
            const [who,target]=wars.shift();
            seat=app.room.config.seats[who];
            action=app.room.state(seat).offers.find(a=>a.interrupt && a.kind==="politics_declare_war" &&
                a.nation===who && a.params.target===target);
            assert(action,who+" could not declare war on "+target);
        }
        const view=steps===1||revision%75===0?await call("state",keys[seat]):app.room.state(hotseat?HOTSEAT:seat);
        if(hotseat){
            assert.equal(view.seat,actingSeat);
            if(action)assert(view.offers.some(a=>a.index===action.index));
            if(s.decisionBattle && view.seat!==app.room.config.seats[s.turn])defenses++;
        }
        const {offers}=view;
        assert.equal(view.revision,revision);
        assert(offers.length,turn+" needs "+s.actor+" for "+s.prompt);
        action??=choose(offers,played,units,random,s.required);
        assert(action,turn+" seat "+seat+" has only interruptions");
        let pieces=0;
        const stack=stackKey(s,action);
        for (const a of offers) {
            const order=describe(meta,s,a);
            const text=order.title+" · "+order.note+" · "+order.cost;
            assert(order.title && !/undefined|NaN|\[object Object\]/.test(text),a.kind+" · "+text);
            if(stack && stack===stackKey(s,a))pieces++;
        }
        const quantity=Math.min(quantityLimit(s,action,pieces||1),2);
        const k=action.kind;
        let result;
        try {result=await call("order",keys[seat],{revision,index:action.index,quantity,position:s.key});}
        catch(e) {
            t.diagnostic(JSON.stringify({revision,turn,seat,phase:s.phase,prompt:s.prompt,action,quantity}));
            throw e;
        }
        automatic+=result.automatic||0;
        assert.equal(result.revision,revision+(result.completed??1)+(result.automatic||0));
        const updated=applyUpdate(view,result.update);
        if(hotseat){
            assert.equal(updated.actingSeat,app.room.state(0).actingSeat);
            if(!updated.snapshot.terminal)assert.equal(updated.seat,updated.actingSeat);
            assert.equal(updated.recent[0].seat,seat);
        }else assert(updated && result.update.patch);
        assert.equal(updated.revision,result.revision);
        assert.deepEqual(updated.snapshot,app.room.position.snapshot);
        report=battleReport(report,view,updated);
        const events=result.events.filter(e=>e.battle);
        assert.deepEqual((report?.newRolls||[]).map(v=>v.roll),events,"Battle rolls at "+revision);
        const others=rollsSince(view,updated,report?.newRolls);
        assert.deepEqual(others,result.events.filter(e=>!e.battle),"Other rolls at "+revision);
        for(const e of result.events){
            const rows=rollRows(meta,e);
            const dice=rows.flatMap(r=>r.dice);
            assert.deepEqual(dice.map(d=>d.faces),e.faces,e.purpose);
            assert.deepEqual(dice.map(d=>d.value),e.values,e.purpose);
            assert(dice.every(d=>[6,12].includes(d.sides)),e.purpose);
            for(const r of rows)assert(r.title && r.result && !/undefined|NaN|\[object Object\]/.test(
                [r.title,r.target,r.result].join(" ")),JSON.stringify(r));
        }
        for(const [i,event] of events.entries()){
            const seen=report.newRolls[i];
            assert.deepEqual(seen.dice.map(d=>d.value),event.values);
            if(event.fire)assert(seen.dice.every(d=>d.side && Number.isInteger(d.threshold)),event.purpose);
        }
        assert.deepEqual(updated.layout,app.room.layout);
        if(steps===1 || revision%75===0){
            const full=await call("state",keys[seat]);
            assert.deepEqual(updated.offers,full.offers);
            assert.deepEqual(updated.recent,full.recent);
        }
        assert(!result.stopped,result.stopped);
        for (const e of result.events)rolls.add(e.purpose);
        if(k==="air_land_noncombat")played.set(k+":"+action.params.unit,1);
        if(k==="naval_start_move")units.add(action.params.unit);
        if(k==="naval_force_add")played.set(action.params.plan,1);
        played.set(k,(played.get(k)||0)+1);kinds.add(k);seats.add(seat);
    }
    await reopen();
    const final=app.room.state(0);
    if(hotseat)assert(defenses>0,"Hotseat did not hand a battle to a defender");
    assert.equal(seats.size,count);
    if(!quickCombat)assert.equal(automatic,0);
    assert.equal(final.actingSeat,null);
    assert(final.snapshot.score.winner);
    const results=app.room.journal(Number.MAX_SAFE_INTEGER,"highlights");
    assert.equal(results[0].revision,final.revision);
    assert(results.some(row=>row.changes.some(change=>change.zone)));
    for(let cursor=final.revision+1;cursor>2;) {
        const rows=app.room.journal(cursor);
        assert(rows.length);
        for(const r of rows){
            assert(!/undefined|NaN|\[object Object\]/.test(r.caption),r.caption);
            for(const {text,zone} of r.changes) {
                assert(!/undefined|NaN|null/.test(text),text);
                if(zone)assert(meta.zones[zone],zone);
            }
        }
        cursor=rows.at(-1).revision;
    }
    assert.equal(final.snapshot.score.winner,final.snapshot.score.leader);
    for (const kind of ["economy_research","economy_purchase","economy_place","movement_route",
         "naval_route","land_begin_battle","naval_begin_battle"]) assert(kinds.has(kind),kind);
    for (const roll of ["world_game_end","land_combat_roll"])assert(rolls.has(roll),roll);
    assert.equal(app.room.journal()[0].revision,final.revision);
    t.diagnostic([turns+" national turns",final.revision-1+" orders",automatic+" automatic",kinds.size+" kinds",
        rolls.size+" dice purposes",final.snapshot.score.winner+" victory"].join(", "));
});
