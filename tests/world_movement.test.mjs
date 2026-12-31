import {test} from "node:test";
import assert from "node:assert/strict";
import {mkdtempSync,rmSync} from "node:fs";
import {join} from "node:path";
import {tmpdir} from "node:os";
import {serve} from "../web/world/server.mjs";
import {Room,HOTSEAT} from "../web/world/room.mjs";
import {applyUpdate} from "../web/world/public/updates.js";
import {targetsFor,reachable,moveChoices,selectedMoves} from "../web/world/public/movement.js";

const galicia="land_esp_galicia_and_leon",madrid="land_esp_madrid",east="land_esp_eastern_andalucia";
const west="land_esp_western_andalucia",berlin="land_ger_berlin",germany="land_ger_eastern_germany";
const limit={timeout:70000};
async function movementGame(t,online=false){
    const folder=mkdtempSync(join(tmpdir(),"world-movement-"));
    const app=await serve({folder,port:0,hotseat:!online});
    t.after(async()=>{await app.close();rmSync(folder,{recursive:true,force:true});});
    const {room}=app;
    let keys={1:HOTSEAT};
    if(online){
        const {players}=await room.start({count:3});
        keys=Object.fromEntries(players.map(p=>[p.id,room.claim({name:"Player "+p.id,invite:p.invite}).key]));
    }
    const state=()=>room.state(online?1:HOTSEAT);
    const params=data=>({revision:room.revision,position:state().snapshot.key,...data});
    const play=data=>room.select(keys[1],params(data));
    const step=kind=>play({index:state().offers.find(a=>a.kind===kind && !a.interrupt).index});
    const ids=(z,type)=>Object.keys(state().snapshot.units).filter(id=>{
        const u=state().snapshot.units[id];
        return u.zone===z && (!type || u.type===type);
    });
    const orders=(ids,zone)=>{
        const {snapshot,offers}=state();
        const byUnit=targetsFor(snapshot,offers);
        return selectedMoves(moveChoices(snapshot,byUnit,ids,zone)).map(o=>o.index);
    };
    const move=(ids,zone)=>play({moves:orders(ids,zone),zone});
    const request=async(path,body,seat=1)=>{
        const headers={"Content-Type":"application/json",...(online?{Authorization:"Bearer "+keys[seat]}:{"X-World-Hotseat":"1"})};
        const reply=await fetch(app.local+"/api/"+path,{method:"POST",headers,body:JSON.stringify(body)});
        return {status:reply.status,data:await reply.json()};
    };
    await step("economy_finish_research");
    await step("end_phase");
    return {folder,room,state,play,params,step,ids,orders,move,request,keys};
}

test("Madrid receives mixed attackers and can lose any attacker without rewinding a different battle",limit,async t=>{
    const {room,folder,state,ids,move,play,step}=await movementGame(t);
    const initial=state(),all=ids(galicia),soldier=ids(galicia,"infantry")[0],fighter=ids(galicia,"fighter")[0];
    const targets=targetsFor(initial.snapshot,initial.offers);
    assert.equal(reachable(targets,all).get(madrid),4);
    assert.equal(reachable(targets,all).get(east),2);
    assert.equal(reachable(targets,all).has(west),false);
    const sent=await move([fighter,...all.filter(id=>id!==fighter)],madrid);
    assert.deepEqual(new Set(sent.moved),new Set(all));
    const attack=z=>Object.values(state().snapshot.battles).find(b=>b.zone===z);
    assert.deepEqual(new Set(attack(madrid).attackers),new Set(all));
    assert.equal(room.journal()[0].action.kind,"air_support");
    assert.deepEqual(room.journal().find(o=>o.action.params.unit===ids(madrid,"cavalry")[0]).action.params.path,[galicia,madrid]);
    assert.deepEqual(applyUpdate(initial,room.update(HOTSEAT,initial.revision,initial.snapshot.key)),state());
    const group=state().movement.moves,units=group.map(m=>m.units[0]);
    assert.equal(new Set(group.map(m=>m.batch)).size,1);
    const remove=k=>group.filter(m=>k.includes(m.units[0])).map(m=>({id:m.id}));
    await play({edit:{remove:remove([soldier])}});
    assert.equal(state().snapshot.units[soldier].zone,galicia);
    assert.equal(state().snapshot.units[soldier].move,1);
    assert.equal(attack(madrid).attackers.length,3);
    await play({edit:{remove:remove(units.filter(id=>id!==fighter && id!==soldier))}});
    assert.deepEqual(attack(madrid).attackers,[fighter]);
    await room.recover();
    assert.equal(state().movement.redo,true);
    await play({edit:{redo:true}});await play({edit:{redo:true}});
    assert.deepEqual(new Set(attack(madrid).attackers),new Set(all));
    await play({edit:{remove:remove(all)}});
    assert.deepEqual(state().snapshot,initial.snapshot);
    assert.equal(state().movement.moves.length,0);
    await room.copy({name:"branch",revision:room.revision});
    const branch=new Room(folder,"branch");
    try {
        await branch.init();
        await branch.select(HOTSEAT,{position:initial.snapshot.key,revision:branch.revision,edit:{redo:true}});
        assert.deepEqual(new Set(Object.values(branch.position.snapshot.battles)[0].attackers),new Set(all));
    }finally{await branch.close();}
    const partial=await move(all,east);
    assert.deepEqual(new Set(partial.moved),new Set([fighter,ids(east,"cavalry").find(id=>all.includes(id))]));
    assert.equal(state().movement.redo,false);
    await assert.rejects(play({edit:{redo:true}}),{status:400});
    const earlier=state().movement.moves;
    await move(ids(galicia),madrid);
    await play({edit:{remove:earlier.map(o=>({id:o.id}))}});
    assert(!attack(east));
    assert.equal(attack(madrid).attackers.length,2);
    const beforeEnd=state().movement.moves;
    await step("end_phase");
    assert.equal(state().movement,null);
    assert.equal(state().snapshot.phase,"combat");
    await assert.rejects(play({edit:{remove:beforeEnd}}),{status:409});
    assert.equal(state().offers.filter(o=>o.kind==="land_begin_battle").length,1);
});

test("Only the moving seat can submit or cancel a group, including after reconnecting",limit,async t=>{
    const {request,params,state,room,orders,ids}=await movementGame(t,true);
    const initial=state(),indices=orders(ids(galicia),madrid);
    const submit=params({moves:indices,zone:madrid});
    assert.equal((await request("order",submit,2)).status,403);
    assert.equal((await request("order",{...submit,zone:east})).status,400);
    assert.equal((await request("order",{...submit,moves:[indices[0],indices[0]]})).status,400);
    assert.equal((await request("order",{...submit,moves:[initial.offers.find(a=>a.kind==="end_phase").index]})).status,400);
    assert.equal((await request("order",{...submit,position:"stale"})).status,409);
    assert.equal(room.revision,initial.revision);
    const accepted=await request("order",submit);
    assert.equal(accepted.status,200);
    assert.equal(accepted.data.moved.length,4);
    assert(!/test_tape|"random"|checkpoint|saved_position/.test(JSON.stringify(accepted.data)));
    assert.equal((await request("order",submit)).status,409);
    assert.equal(room.state(2).movement,null);
    assert.equal(room.state(0).movement,null);
    const ally=ids("land_fra_paris","artillery")[0];
    const pinned=await request("layout",{revision:room.revision,version:0,unit:ally,
        zone:"land_fra_paris",x:2570,y:1655},3);
    assert.equal(pinned.status,200);
    const attack=state().movement.moves,remove=attack.map(o=>({id:o.id}));
    const cancellation=params({edit:{remove}});
    assert.equal((await request("order",cancellation,3)).status,403);
    assert.equal((await request("order",params({edit:{remove:[{id:1}]}}))).status,400);
    assert.equal((await request("order",params({edit:{remove:[{id:attack[0].id,units:["stranger"]}]}}))).status,400);
    const before=room.state(2);
    const results=await Promise.all([request("order",cancellation),request("order",cancellation)]);
    assert.deepEqual(results.map(r=>r.status).sort(),[200,409]);
    assert.deepEqual(applyUpdate(before,room.update(2,before.revision,before.snapshot.key)),room.state(2));
    assert.deepEqual(state().snapshot,initial.snapshot);
    assert.equal(state().recent[0].action.kind,"cancel_move");
    assert.equal(state().recent[0].seat,1);
    assert.deepEqual(state().layout.points[ally],[2570,1655]);
    assert.equal((await request("order",submit)).status,409);
    await room.recover();
    assert.equal((await request("order",params({edit:{redo:true}}))).status,200);
    assert.equal(state().movement.moves.length,4);
    assert.deepEqual(state().layout.points[ally],[2570,1655]);
    assert.equal((await request("order",params({edit:{redo:true}}),2)).status,403);
});

test("Noncombat moves restore strategic allowances and reject withdrawals that would break a later order",limit,async t=>{
    const {play,state,ids,move,step,room}=await movementGame(t);
    await step("end_phase");await step("end_phase");
    const initial=state().snapshot;
    assert.equal(initial.phase,"non_combat_movement");
    const infantry=ids(germany,"infantry");
    const rail="land_ger_bavaria";
    await move(infantry,rail);
    assert.equal(state().movement.moves.length,2);
    assert.notDeepEqual(state().snapshot.remaining.rail,initial.remaining.rail);
    const first=state().movement.moves[0];
    await play({edit:{remove:[{id:first.id}]}});
    assert.equal(ids(germany,"infantry").length,1);
    assert.equal(state().snapshot.units[first.units[0]].move,1);
    await play({edit:{remove:state().movement.moves}});
    assert.deepEqual(state().snapshot,initial);
    const cavalry=ids(berlin,"cavalry")[0];
    await move([cavalry],germany);
    const leg=state().movement.moves[0];
    const other=state().offers.find(a=>a.kind==="movement_route" && a.params.unit===cavalry);
    assert(other);
    await play({index:other.index});
    const before=state();
    await assert.rejects(play({edit:{remove:[{id:leg.id}]}}),{status:409});
    assert.deepEqual(state().snapshot,before.snapshot);
    assert.equal(room.revision,before.revision);
    await play({edit:{remove:before.movement.moves}});
    assert.deepEqual(state().snapshot,initial);
});

test("Cancelling an attack respects saved counter positions, occupied spots and host resets",limit,async t=>{
    const {state,ids,room,move,play}=await movementGame(t);
    const [infantry]=ids(galicia,"infantry"),[gun]=ids(galicia,"artillery");
    const place=unit=>room.arrange(HOTSEAT,{unit,version:room.layout.version,revision:room.revision,
        zone:galicia,x:2102,y:2184});
    const back=()=>play({edit:{remove:state().movement.moves}});
    place(infantry);
    await move([infantry],madrid);
    assert(!room.layout.points[infantry]);
    await room.recover();
    await back();
    assert.deepEqual(room.layout.points[infantry],[2102,2184]);
    await play({edit:{redo:true}});
    place(gun);
    await back();
    assert(!room.layout.points[infantry]);
    assert.deepEqual(room.layout.points[gun],[2102,2184]);
    await move([gun],madrid);
    room.arrange(HOTSEAT,{version:room.layout.version,reset:true});
    await back();
    assert.deepEqual(room.layout.points,{});
});

test("Looking at sea routes never starts an order and a fleet member can return alone",limit,async t=>{
    const {request,params,state,room,play}=await movementGame(t,true);
    const before=state(),units=before.snapshot.units;
    const indices=before.offers.filter(a=>a.kind==="naval_start_move"&&units[a.params.unit].zone==="sea_a44").map(a=>a.index);
    const data=params({indices});
    assert.equal((await request("fleet",data,2)).status,403);
    assert.equal((await request("fleet",{...data,indices:[indices[0],indices[0]]})).status,400);
    const routes=await request("fleet",data);
    assert.equal(routes.status,200);
    assert(routes.data.length);
    const zone="sea_a35";
    const order=routes.data.find(a=>a.params.request.path.at(-1)===zone);
    assert(!("id" in order));
    assert.deepEqual(state(),before);
    const command=params({zone,moves:[{indices,route:order.route}]});
    assert.equal((await request("order",command,3)).status,403);
    assert.equal((await request("order",{...command,zone:"sea_a1"})).status,400);
    const result=await request("order",command);
    assert.equal(result.status,200);
    assert.equal(result.data.moved.length,2);
    const [move]=state().movement.moves;
    await play({edit:{remove:[{id:move.id,units:[move.units[1]]}]}});
    assert.equal(state().snapshot.units[move.units[1]].zone,"sea_a44");
    assert.equal(state().snapshot.units[move.units[0]].zone,zone);
    await room.recover();
    await play({edit:{redo:true}});
    assert.equal(state().snapshot.units[move.units[1]].zone,zone);
    await play({edit:{remove:[{id:move.id}]}});
    assert.deepEqual(state().snapshot,before.snapshot);
});

test("Dropping on neutral territory previews war and never lets a player reroll income",limit,async t=>{
    const {room,play,state,move,ids,orders}=await movementGame(t);
    await move(ids(galicia),madrid);
    const before=state(),zone="land_pol_west_poland";
    const attack={moves:orders(ids(germany,"infantry"),zone),zone};
    const review=await play(attack);
    assert(review.review.impact.wars.length);
    assert.equal(review.review.impact.rolls.length,2);
    assert.equal(room.revision,before.revision);
    const result=await play({...attack,confirmed:true});
    assert(result.events.some(e=>e.purpose==="world_income"));
    assert.equal(result.moved.length,2);
    assert.equal(state().movement.moves.length,1);
    const dice=room.journal().find(e=>e.events.length);
    await assert.rejects(play({edit:{remove:before.movement.moves}}));
    await play({edit:{remove:state().movement.moves}});
    assert.equal(Object.values(state().snapshot.battles).find(b=>b.zone===zone).attackers.length,1);
    assert(state().snapshot.nations.germany.enemies.includes("poland"));
    await play({edit:{redo:true}});
    assert.equal(Object.values(state().snapshot.battles).find(b=>b.zone===zone).attackers.length,2);
    assert.deepEqual(room.journal().find(e=>e.revision===dice.revision),dice);
});
