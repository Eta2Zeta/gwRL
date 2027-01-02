import test from "node:test";
import assert from "node:assert/strict";
import { mkdtempSync, rmSync, statSync, writeFileSync } from "node:fs";
import { spawnSync } from "node:child_process";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { request } from "node:http";
import { gzipSync } from "node:zlib";
import { applyUpdate } from "../web/world/public/updates.js";
import { serve } from "../web/world/server.mjs";
import { Room, distribution, HOTSEAT } from "../web/world/room.mjs";
import { outcomes } from "../web/world/history.mjs";
import { describe, summarize, orderRows, constructionSites, purchaseOptions, facilityFamily } from "../web/world/public/orders.js";
import { Engine,seatFor,setup } from "../web/world/engine.mjs";

const options={timeout:90000};

function call(base,path,key,data,headers={}) {
    return new Promise((resolve,reject)=>{
        const req=request(base+path,{method:data?"POST":"GET",timeout:20000,headers:{
            ...(data?{"Content-Type":"application/json"}:{}),
            ...(key?{Authorization:"Bearer "+key}:{}),...headers,
        }},res=>{
            let text="";
            res.setEncoding("utf8");
            res.on("data",chunk=>text+=chunk);
            res.on("end",()=>resolve({status:res.statusCode,data:JSON.parse(text)}));
        });
        req.on("error",reject);
        req.on("timeout",()=>req.destroy(new Error("Request timed out.")));
        req.end(data?JSON.stringify(data):undefined);
    });
}

test("The log connects captures and losses with the changes in score",options,()=>{
    const meta={participants:{},facilities:{},units:{infantry:{name:"Infantry"}},zones:{capital:{name:"Paris"}}};
    const unit={owner:"france",type:"infantry",zone:"capital"};
    const before={turn:"germany",date:194001,nations:{france:{enemies:["germany"],cash:4,income:6,technology:{}}},
        land:{capital:{owner:"france"}},score:{totals:{allies:2},objectives:[{title:"Vive",nation:"france",points:1}]},
        units:{troop1:unit,troop2:unit},facilities:{}};
    const after=structuredClone(before);
    after.units={};
    after.nations.france.surrendered=true;
    after.land.capital.owner="germany";
    after.score.totals.allies=0;
    after.score.objectives[0].points=0;
    const result=outcomes(meta,before,after);
    const held={...before,world:{"waiting:calls_tech":1,calls_tech:1}};
    assert(outcomes(meta,before,held).changes.some(c=>c.text==="Call to Arms · 1 advance held for July 1939"));
    assert(!outcomes(meta,held,held).changes.some(c=>c.text.includes("held for")));
    assert.equal(result.highlight,true);
    assert.deepEqual(result.changes.filter(c=>c.zone).map(c=>c.text),[
        "Paris · France → Germany","2 × France · Infantry removed · Paris",
    ]);
    assert.deepEqual(result.changes.filter(c=>!c.zone).map(c=>c.text),[
        "France surrenders","Allies score 2 → 0","France · Vive 1 → 0 VP",
    ]);
    assert.deepEqual(outcomes(meta,after,after),{highlight:false,changes:[]});
    for(const [winner,text] of Object.entries({allies:"Allied victory",axis:"Axis victory",comintern:"Comintern victory"})){
        const final={...after,terminal:true,score:{...after.score,winner}};
        assert.deepEqual(outcomes(meta,after,final),{highlight:true,changes:[{text}]});
    }
    before.world={liberated_france:8};
    before.nations.france.technology={radar:4};
    meta.tech={radar:{name:"Radar"}};
    const restored=outcomes(meta,after,before).changes;
    assert.equal(restored.filter(c=>c.text.includes("returns to play")).length,1);
    meta.zones.coast={name:"Coast"};
    const rail=structuredClone(after);
    rail.railroads={link:{capital:1,coast:0}};
    const repaired={...after,railroads:{link:{capital:0,coast:0}}};
    assert.deepEqual(outcomes(meta,rail,repaired).changes,[{text:"Rail · Paris – Coast · Paris damage 1 → 0",zone:"capital"}]);
    assert.match(outcomes(meta,repaired,after).changes[0].text,/destroyed/);
    assert.match(outcomes(meta,after,repaired).changes[0].text,/built/);
    assert(restored.some(c=>c.text==="France · Radar complete"));
});

test("Only a local host can branch a game, with a separate history and fresh keys",options,async t=>{
    const folder=mkdtempSync(join(tmpdir(),"world-copy-"));
    const app=await serve({port:0,folder,publicOrigin:"https://board.example"});
    const {local,room}=app;
    const others=[];
    t.after(async()=>{
        for (const r of others) await r.close();
        await app.close();
        rmSync(folder,{force:true,recursive:true});
    });
    assert.throws(()=>new Room(folder),{status:409});
    const {players}=await room.start({count:2});
    const duplicate=spawnSync(process.execPath,["--input-type=module","-e",
        'import {Room} from "./web/world/room.mjs"; try { new Room(process.argv[1]); } catch(e){ process.exit(e.status===409?0:1); } process.exit(2);',
        folder],{timeout:10000});
    assert.equal(duplicate.status,0);
    const {key}=room.claim({invite:players[0].invite,name:"Player one"});
    const second=room.claim({invite:players[1].invite,name:"Player two"}).key;
    const initial=room.state(1);
    const save=(name,revision,auth=room.hostKey,headers)=>call(local,"/api/copy",auth,{name,revision},headers);
    const list=async()=> (await call(local,"/api/saves",room.hostKey)).data;
    assert.equal((await call(local,"/api/saves",key)).status,403);
    assert.equal((await save("public",1,room.hostKey,{Host:"board.example"})).status,401);
    assert.equal((await save("player",1,key)).status,403);
    assert.equal((await save("../table",1)).status,400);
    assert.equal((await save("world",1)).status,409);
    assert.equal((await list()).length,1);
    assert.throws(()=>new Room(folder),{status:409});
    const move=async kind=>{
        const {actingSeat,revision}=room.state(0);
        const options=room.state(actingSeat).offers.filter(a=>!a.interrupt);
        const action=kind?options.find(a=>a.kind===kind):options.find(a=>a.kind==="end_phase")||options[0];
        assert(action,kind);
        await room.select(actingSeat===1?key:second,{index:action.index,revision});
    };
    await move("economy_research");
    const progress=room.state(1);
    assert.deepEqual((await save("research",progress.revision)).data,{name:"research",revision:2});
    assert.equal((await save("research",1)).status,409);
    await move("economy_finish_research");
    assert.equal((await save("late",progress.revision)).status,409);
    while (room.position.snapshot.turn==="germany") {
        assert(room.revision<15);
        await move();
    }
    const handoff=room.state(0);
    assert.equal(handoff.snapshot.turn,"ccp");
    await move();
    const points=await list();
    assert.deepEqual(points.map(r=>r.revision),[room.revision,handoff.revision,initial.revision]);
    for (const [name,expected] of [["research",progress],["start",initial],["handoff",handoff]]){
        if (name!=="research")assert.equal((await save(name,expected.revision)).status,200);
        const copy=new Room(folder,name);
        others.push(copy);
        await copy.init();
        assert.deepEqual(copy.state(0).snapshot,expected.snapshot);
        assert.deepEqual(copy.journal(),expected.recent);
        assert.equal(copy.revision,expected.revision);
        assert.equal(copy.authenticate(key),null);
        assert.equal(copy.authenticate(room.hostKey),null);
        assert.throws(()=>copy.claim({invite:players[1].invite,name:"New"}),{status:403});
        for(const p of copy.lobby().players) {
            assert(!p.name && !p.online);
            assert.equal(copy.claim({invite:p.invite,name:"New "+p.id}).seat,p.id);
        }
    }
    assert.equal(room.authenticate(key),1);
    assert.equal(room.authenticate(second),2);
    assert.equal(room.revision,handoff.revision+1);
});

test("Hotseat follows the decision, keeps separate seats and resumes locally",options,async t=>{
    const folder=mkdtempSync(join(tmpdir(),"world-hotseat-"));
    const start=opts=>serve({folder,port:0,...opts});
    let app=await start({hotseat:true});
    t.after(async()=>{await app?.close();rmSync(folder,{force:true,recursive:true});});
    const headers={"X-World-Hotseat":"1"};
    const request=async(path,data)=>{
        const result=await call(app.local,"/api/"+path,null,data,headers);
        assert.equal(result.status,200,result.data.error||path);
        return result.data;
    };
    assert.equal(app.adminURL,app.local+"/");
    assert.equal((await request("info")).hotseat,true);
    assert.equal((await call(app.local,"/api/state")).status,401);
    for(const extra of [{"X-Forwarded-For":"127.0.0.1"},{Forwarded:"for=localhost"},{Origin:"https://example.org"}])
        assert.equal((await call(app.local,"/api/state",null,null,{...headers,...extra})).status,403);
    assert.equal((await call(app.local,"/api/rotate",null,{id:1},headers)).status,403);
    assert.equal((await call(app.local,"/api/claim",null,{invite:"a".repeat(43),name:"One"})).status,403);
    let view=await request("state");
    assert.deepEqual(view.snapshot.world.player_seats,distribution(3));
    assert.deepEqual(view.players.map(p=>p.name),["Axis","Comintern","Allies"]);
    assert(!view.players.some(p=>"invite" in p));
    assert.equal(view.snapshot.actor,"germany");
    assert.equal(view.seat,1);
    assert.equal(view.offers.length,app.room.position.actions.length);
    assert(!app.room.state(0).offers.length);
    const command=(kind,nation)=>{
        const a=view.offers.find(a=>a.kind===kind && a.nation===nation);
        assert(a,kind+" for "+nation);
        return {index:a.index,position:view.snapshot.key,revision:view.revision};
    };
    const french=Object.entries(view.snapshot.units).find(([,u])=>u.zone==="land_fra_paris");
    const point={unit:french[0],zone:french[1].zone,x:2570,y:1655,revision:view.revision,version:0};
    assert.deepEqual((await request("layout",point)).points[point.unit],[2570,1655]);
    const offer=command("world_offer_pact","japan");
    const result=await request("order",offer);
    view=applyUpdate(view,result.update);
    assert.equal(view.seat,2);
    assert.equal(view.actingSeat,2);
    assert.equal(view.snapshot.turn,"germany");
    assert.equal(view.snapshot.actor,"ussr");
    assert.deepEqual(view.recent.map(r=>r.seat),[1]);
    assert.equal((await call(app.local,"/api/order",null,offer,headers)).status,409);
    const revision=view.revision;
    await request("copy",{name:"pact",revision});
    await app.close();app=null;
    await assert.rejects(start({hotseat:true,tunnel:true}),{status:400});
    await assert.rejects(start({name:"pact",publicOrigin:"https://board.example"}),{status:400});
    app=await start({name:"pact"});
    const copy=await request("state");
    assert.deepEqual(copy,{...view,room:"pact"});
    view=copy;
    const accept=command("world_accept_pact","ussr");
    await request("preview",accept);
    assert.equal(app.room.revision,revision);
    view=applyUpdate(view,(await request("order",accept)).update);
    assert.equal(view.seat,1);
    assert.equal(view.snapshot.actor,"germany");
    assert.deepEqual(view.recent.map(r=>r.seat),[2,1]);
    assert.deepEqual((await request("layout",{reset:true,version:1})).points,{});
    await app.close();app=await start({hotseat:true});
    assert.deepEqual(await request("state"),{...copy,room:"hotseat"});
    await app.close();app=await start({name:"friends"});
    await app.room.start({count:3,hotseat:true});
    assert.equal((await call(app.local,"/api/state",null,null,headers)).status,401);
    assert(app.room.lobby().players.every(p=>p.invite));
    await app.close();app=null;
    await assert.rejects(start({name:"friends",hotseat:true}),{status:409});
});

test("Only player invitations reach the public origin and a seat is claimed once",options,async t=>{
    const folder=mkdtempSync(join(tmpdir(),"world-http-"));
    const app=await serve({port:0,folder,publicOrigin:"https://board.example"});
    t.after(async()=>{await app.close();rmSync(folder,{force:true,recursive:true});});
    const {local}=app, admin=app.adminURL.split("=")[1];
    assert.equal((await call(local,"/api/start",admin,{count:3,hotseat:true})).status,400);
    assert.equal((await call(local,"/api/lobby",admin)).data.canHotseat,false);
    assert.equal((await call(local,"/api/state",null,null,{"X-World-Hotseat":"1"})).status,401);
    const playerRoute={Host:"board.example",Origin:"https://board.example"};
    const info=(await call(local,"/api/info",null,null,playerRoute)).data;
    assert.equal(info.hostAvailable,false);
    // Only the public clip library can be cached across games.
    assert.equal(Object.keys(info.dice).length,20);
    const state=await fetch(local+"/api/info");
    assert.equal(state.headers.get("cache-control"),"no-store");
    assert.deepEqual((await state.json()).dice,info.dice);
    const directions=(await call(local,info.dice.motion,null,null,playerRoute)).data;
    assert.equal(Object.keys(directions).length,18);
    for(const key of ["faces",...Object.keys(directions)]){
        const clip=await fetch(local+info.dice[key]);
        assert.equal(clip.headers.get("content-type"),"image/webp");
        assert.match(clip.headers.get("cache-control"),/immutable/);
        assert.equal(Buffer.from(await clip.arrayBuffer()).toString("ascii",8,12),"WEBP");
    }
    assert.equal((await call(local,"/dice/unlisted.webp")).status,401);
    assert.equal((await call(local,"/api/info")).data.hostAvailable,true);
    assert.equal((await call(local,"/api/lobby",admin,null,playerRoute)).status,401);
    assert.equal((await call(local,"/api/lobby",admin,null,{"X-Forwarded-For":"127.0.0.1"})).status,401);
    assert.equal((await call(local,"/api/state")).status,401);
    assert.equal((await call(local,"/api/board")).status,401);
    assert.equal((await call(local,"/api/claim",null,{invite:"nope",name:"G"})).status,403);
    assert.equal((await call(local,"/api/lobby",admin,null,{Host:"unknown.example"})).status,421);
    assert.equal((await call(local,"/api/start",admin,{count:3},{Origin:"https://unrelated.example"})).status,403);
    assert.equal((await call(local,"/api/start",admin,{count:10})).status,400);
    assert.equal((await call(local,"/api/start",admin,{count:3,quickCombat:"yes"})).status,400);
    assert.throws(()=>new Room(folder,"../table"));
    assert.equal((await call(local,"/api/start",admin,{count:3,seats:{...distribution(3),fec:1}})).status,400);
    assert.equal((await call(local,"/api/start",admin,{count:3,settings:{unknown:"x"}})).status,400);
    assert.equal((await call(local,"/api/lobby",admin)).data.config,null);
    const meta=(await call(local,"/api/meta",admin)).data;
    for(const {note,source} of Object.values(meta.rulings)) {
        if(!source.includes("RCL-") && !source.startsWith("Q-"))continue;
        assert(note.status && note.question && note.body,source);
        assert(!JSON.stringify(note).includes("discord.com"));
        for(const id of note.zones??[])assert(Object.hasOwn(meta.zones,id),source+" "+id);
    }
    assert.equal(meta.rulings.islands.note.status,"Open");
    assert.equal(meta.rulings.neutral_ports.note.status,"Open");
    assert.equal(meta.rulings.repair_income.note.status,"Fix in v4.4");
    assert.equal(meta.rulings.dadao_timing.note.status,"Developer answered");
    assert.equal(meta.rulings.escort_fire.note.status,"Players answered");
    assert.match(meta.rulings.danish.note.body,/A12/);
    assert.equal(meta.rulings.danish.note.related,"Q-047");
    assert.deepEqual(meta.rulings.danish.note.zones,["sea_a12","sea_a10","land_denmark"]);
    assert.match(meta.rulings.naval_purpose.note.body,/Carriers/);
    assert.equal(meta.rulings.naval_purpose.note.related,"Q-076");
    assert.deepEqual(meta.rulings.landing_screen.note.zones,["sea_m1","sea_m2","land_tunisia"]);
    assert.deepEqual(meta.rulings.mixed_screen.note.zones,["sea_a23","land_gbr_london","land_gbr_southern_england"]);
    assert.match(meta.rulings.scramble_return.note.body,/§10.4 p63/);
    assert.match(meta.rulings.blocked_advance.note.body,/Call to Arms lets Britain/);
    assert.equal(meta.rulings.blocked_advance.note.related,"RCL-028");
    assert.equal(meta.rulings.blocked_advance.note.status,"Open");
    assert.match(meta.rulings.delivered_upgrade.note.body,/Spanish Nationalists/);
    const choices=Object.fromEntries(Object.entries(meta.rulings).map(([k,v])=>[k,v.default]));
    const lobby=await call(local,"/api/start",admin,{count:4,settings:{...choices,australia:"separate",istanbul:"one",
        delivered_upgrade:"expire",blocked_advance:"wait",naval_purpose:"committed",mixed_screen:"together",
        landing_screen:"separate",scramble_return:"battle"}});
    assert.equal(lobby.status,200);
    assert.equal(lobby.data.network,"online");
    assert.equal(lobby.data.external,"https://board.example");
    const invitation=lobby.data.players[0].invite;
    const claim=await call(local,"/api/claim",null,{invite:invitation,name:"Anna"},playerRoute);
    assert.equal(claim.data.seat,1);
    const first=claim.data.key;
    assert.equal((await call(local,"/api/claim",null,{invite:invitation,name:"B"})).status,403);
    assert.equal((await call(local,"/api/lobby",first)).status,403);
    assert.equal((await call(local,"/api/rotate",first,{id:1})).status,403);
    assert.equal((await call(local,"/api/start",admin,{count:5})).status,409);
    const other=await call(local,"/api/claim",null,{invite:lobby.data.players[1].invite,name:"B"},playerRoute);
    const view=await call(local,"/api/state",first,null,playerRoute);
    assert.equal(view.data.actingSeat,1);
    assert.deepEqual(view.data.snapshot.world.player_seats,distribution(4));
    assert.equal(view.data.config.settings.australia,"separate");
    assert.equal(view.data.config.settings.delivered_upgrade,"expire");
    assert.equal(view.data.config.settings.blocked_advance,"wait");
    assert.equal(view.data.config.settings.naval_purpose,"committed");
    assert.equal(view.data.config.settings.mixed_screen,"together");
    assert.equal(view.data.config.settings.landing_screen,"separate");
    assert.equal(view.data.config.settings.scramble_return,"battle");
    const supply=(nation,zone,revision=1,key=first)=>call(local,"/api/supply",key,{nation,zone,revision},playerRoute);
    assert.equal((await supply("germany","sea_a12",1,null)).status,401);
    assert.equal((await supply("germany","land_iraq")).status,400);
    assert.equal((await supply("vichy","sea_m1")).status,400);
    assert.equal((await supply("constructor","sea_i5")).status,400);
    assert.equal((await supply("germany","sea_a12",2)).status,409);
    const route=await supply("great_britain","land_lower_egypt");
    assert.equal(route.status,200);
    assert(route.data.connected && route.data.held);
    assert.equal(route.data.path.at(-2),"sea_m8");
    assert.equal(route.data.ports.at(-1),"facility_lower_egypt_major_dockyard");
    const gulf=await supply("germany","land_ger_konigsberg");
    assert.deepEqual(gulf.data.path,["land_ger_eastern_germany","sea_a12","land_ger_konigsberg"]);
    assert.equal((await supply("germany","land_usa_washington_dc")).data.connected,false);
    assert.equal((await supply("anzac","land_aus_sydney")).data.region,"separate");
    const ask=(nation,revision=1,key=first)=>call(local,"/api/declarations",key,{nation,revision},playerRoute);
    assert.equal((await ask("germany",1,null)).status,401);
    assert.equal((await ask("ussr",2)).status,409);
    assert.equal((await ask("constructor")).status,400);
    assert.equal((await ask("free_france")).status,400);
    const {targets,home}=(await ask("germany")).data;
    assert.equal(targets.italy,"Same alliance");
    assert.equal(targets.usa,"");
    assert(!Object.hasOwn(targets,"poland"));
    assert(home.includes("land_ger_berlin") && home.length===4);
    assert.match((await ask("usa")).data.targets.japan,/wartime income/);
    assert.match((await ask("ussr")).data.targets.japan,/19/);
    assert.equal(app.room.revision,1);
    assert.equal(app.room.journal().length,0);
    for (const zone of Object.keys(meta.zones)) {
        const nation=view.data.snapshot.land[zone]?.owner ||
            Object.values(view.data.snapshot.units).find(u=>u.zone===zone)?.owner || "japan";
        const route=await app.room.inspect(first,"supply",{revision:1,nation,zone});
        assert.equal(route.connected,!!route.path.length);
        if(route.connected)assert.equal(route.path.at(-1),zone);
        assert(route.path.every(id=>meta.zones[id]));
        assert(route.ports.every(id=>view.data.snapshot.facilities[id]));
    }
    assert.equal(view.data.config.settings.istanbul,"one");
    assert(!view.data.snapshot.facilities.facility_istanbul_major_port_black_sea);
    // A player must be able to tell separate repair targets apart, even
    // when both yards serve P15. A combined Istanbul port serves both seas.
    const site=target=>describe(meta,view.data.snapshot,
        {kind:"economy_repair",nation:"japan",params:{target,damage:1}}).title;
    assert.match(site("facility_istanbul_major_port_aegean"),/M7, M10/);
    assert.match(site("facility_western_germany_major_shipyard_east"),/A12/);
    assert.match(site("facility_western_germany_major_shipyard_west"),/A11/);
    assert.match(site("facility_honshu_northwest_major_shipyard"),/Northwest.*P15/);
    assert.match(site("facility_honshu_south_major_shipyard"),/South.*P15/);
    assert.equal(view.data.snapshot.gaugeChanges.length,13);
    assert(view.data.snapshot.gaugeChanges.every(id=>view.data.snapshot.railroads[id]));
    assert.equal(view.data.snapshot.turn,"germany");
    assert.equal(view.data.snapshot.highResearch,true);
    assert.equal(view.data.snapshot.nations.germany.cash,20);
    assert.equal(view.data.offers.some(o=>o.nation==="japan"),false);
    assert.equal(view.data.offers.some(o=>o.nation==="germany"),true);
    assert.equal(view.data.players.some(p=>Object.hasOwn(p,"invite")),false);
    for (const privateValue of [admin,first,other.data.key,lobby.data.players[2].invite,'"random"','"test_tape"'])
        assert(!JSON.stringify(view.data).includes(privateValue));
    const otherView=await call(local,"/api/state",other.data.key,null,playerRoute);
    assert(otherView.data.offers.every(o=>o.interrupt && ["ccp","ussr"].includes(o.nation)));
    const technologies=view.data.offers.filter(o=>o.kind==="economy_research");
    assert.equal(view.data.snapshot.nations.germany.research,3);
    assert.equal(technologies.length,16);
    assert.equal(new Set(technologies.map(o=>o.params.technology)).size,technologies.length);
    for(const choice of technologies){
        assert.deepEqual(Object.keys(choice.params),["technology"]);
        const order=describe(meta,view.data.snapshot,choice);
        assert.equal(order.related.size,0);
        assert.deepEqual(order.route,[]);
    }
    const research=technologies[0];
    const order={revision:view.data.revision,index:research.index,position:view.data.snapshot.key};
    assert.equal((await call(local,"/api/order",first,{...order,position:"old"},playerRoute)).status,409);
    assert.equal((await call(local,"/api/order",other.data.key,order,playerRoute)).status,403);
    assert.equal((await call(local,"/api/order",admin,order)).status,403);
    assert.equal((await call(local,"/api/preview",admin,order)).status,403);
    const quote=async a=>(await call(local,"/api/preview",first,{revision:1,index:a.index},playerRoute)).data;
    const war=await quote(view.data.offers.find(a=>a.kind==="politics_declare_war" && a.params.target==="great_britain"));
    assert.equal(war.wars.flatMap(w=>w.enemies).length,3);
    assert(war.payments.some(p=>p.nation==="usa" && p.production===5));
    assert(war.payments.some(p=>p.nation==="great_britain" && p.production===14));
    const purchase=await quote(view.data.offers.find(a=>a.kind==="economy_purchase" && a.type==="infantry" && !a.fromType));
    assert.deepEqual(purchase.payments,[{nation:"germany",cash:-3}]);
    const replies=await Promise.all([1,2].map(()=>call(local,"/api/order",first,order,playerRoute)));
    assert.deepEqual(replies.map(x=>x.status).sort(),[200,409]);
    const {events,update}=replies.find(x=>x.status===200).data;
    const current=async(key,since="")=>(await call(local,"/api/state"+since,key,null,playerRoute)).data;
    const since="?since=1&position="+encodeURIComponent(order.position);
    const own=await current(first);
    const otherKey=other.data.key;
    const waiting=await current(otherKey),delta=await current(otherKey,since);
    assert(!update.snapshot && !delta.snapshot && !delta.config);
    assert.deepEqual(applyUpdate(view.data,update),own);
    assert.deepEqual(applyUpdate(otherView.data,delta),waiting);
    assert.equal(applyUpdate(view.data,delta),null);
    assert.equal(applyUpdate(waiting,delta),null);
    assert.deepEqual(await current(otherKey,since+"x"),waiting);
    assert(!delta.offers.some(a=>a.nation==="germany"));
    const size=x=>gzipSync(JSON.stringify(x),{level:2}).length;
    t.diagnostic("Research, gzip bytes. Active seat "+size(own)+" to "+size(update)+
        ", waiting seat "+size(waiting)+" to "+size(delta));
    assert(size(delta)<size(waiting)/3 && size(update)<size(own));
    await app.room.recover();
    assert.deepEqual(await current(first,since),own);
    const die=events[0];
    assert.equal(die.kind,"roll");
    assert.equal(die.technology,research.params.technology);
    assert.equal(die.high,true);
    assert.equal(die.stage,1);
    assert.equal(die.threshold,meta.tech[die.technology].thresholds[0]);
    assert.equal(die.values[0],die.faces[0].at(-1));
    assert(die.faces[0][0]>=1 && die.faces[0][0]<=12);
    const journal=(await call(local,"/api/journal",first)).data;
    assert.equal(journal.length,1);
    assert.deepEqual(journal[0].events[0],die);
    assert.equal(own.snapshot.nations.germany.research,2);
    assert.equal(own.offers.filter(a=>a.kind==="economy_research").length,15);
    const legacy={...research,params:{...research.params,facility:"setup_germany_land_ger_bavaria_major_factory_1"}};
    const old={...journal[0],action:legacy,caption:"Germany · Advanced Artillery · Bavaria · stage 1"};
    assert.equal(summarize(meta,own.snapshot,old),journal[0].caption);
    assert.equal(describe(meta,view.data.snapshot,legacy).related.size,0);
    const replacement=await call(local,"/api/rotate",admin,{id:1});
    assert.equal(replacement.status,200);
    assert.equal((await call(local,"/api/state",first)).status,401);
    const again=await call(local,"/api/claim",null,{invite:replacement.data.players[0].invite,name:"Anna"});
    assert.equal((await call(local,"/api/state",again.data.key)).data.revision,2);
});

test("Every opening purchase remains reachable through its type, location and payment plan",options,async t=>{
    const folder=mkdtempSync(join(tmpdir(),"world-purchases-"));
    const app=await serve({folder,hotseat:true,port:0});
    t.after(async()=>{await app.close();rmSync(folder,{recursive:true,force:true});});
    const {room}=app;
    const {data:meta}=await call(app.local,"/api/meta",null,null,{"X-World-Hotseat":"1"});
    const seen=new Set();
    for(let i=0;room.position.snapshot.round===1;i++){
        assert(i<150,"First round stalled");
        const {snapshot:s,revision,offers}=room.state(HOTSEAT);
        const active=offers.filter(a=>!a.interrupt);
        if(s.phase==="production" && !s.prompt && !seen.has(s.turn)){
            seen.add(s.turn);
            const purchases=active.filter(a=>a.kind==="economy_purchase" || a.kind==="economy_request_rail");
            const orders=purchases.map(a=>describe(meta,s,a));
            const choices=[],types=new Set();
            for(const row of orderRows(s,orders,true)){
                const first=row[0].action;
                assert(row.every(o=>o.action.nation===first.nation && o.type===first.type));
                if(!first.params.zone){
                    assert.equal(purchaseOptions(row).length,1);
                    choices.push(...row);
                    continue;
                }
                assert.equal(row[0].group,"Facilities");
                assert.notEqual(facilityFamily(first.type),"Other facilities");
                const key=first.nation+" "+first.type;
                assert(!types.has(key),key);
                types.add(key);
                for(const [zone,sites] of constructionSites(row)){
                    for(const plans of purchaseOptions(sites)){
                        const {kind,params:p}=plans[0].action;
                        for(const o of plans){
                            const a=o.action;
                            assert.equal(a.kind,kind);
                            assert.equal(a.params.zone,zone);
                            assert.deepEqual([a.params.border,a.params.border2],[p.border,p.border2]);
                            choices.push(o);
                        }
                    }
                }
            }
            assert.equal(choices.length,purchases.length);
            assert.deepEqual(new Set(choices.map(o=>o.action.index)),new Set(purchases.map(a=>a.index)));
        }
        const next=active.find(a=>a.kind==="end_phase")||active.find(a=>a.kind==="economy_finish_research")
            ||active.find(a=>a.kind==="economy_place")||active[0];
        await room.select(HOTSEAT,{revision,index:next.index});
    }
    assert.deepEqual([...seen],setup.turn_order);
});

test("Quantities recheck each piece, bill and seat and stop for war or dice",options,async t=>{
    const folder=mkdtempSync(join(tmpdir(),"world-orders-"));
    const app=await serve({folder,port:0});
    t.after(async()=>{await app.close();rmSync(folder,{force:true,recursive:true});});
    const {room,local}=app;
    const {players}=await room.start({count:2});
    const [first,second]=players.map(p=>room.claim({invite:p.invite,name:"Seat "+p.id}).key);
    const state=()=>room.state(1);
    const optionsFor=k=>state().offers.filter(a=>!a.interrupt && a.kind===k);
    const order=(a,quantity,key=first,revision=room.revision)=>call(local,"/api/order",key,{
        revision,index:(typeof a==="string"?optionsFor(a)[0]:a).index,quantity,
    });
    assert.equal((await order("economy_research",2)).status,400);
    assert.equal((await order("economy_finish_research",1)).status,200);
    const buy=optionsFor("economy_purchase").find(a=>a.type==="infantry" && !a.fromType);
    for (const invalid of [0,1.2,"2",null,-4,7,65]) assert.equal((await order(buy,invalid)).status,400);
    assert.equal((await order(buy,3,second)).status,403);
    assert.equal(room.revision,2);
    const before=state();
    const replies=await Promise.all([order(buy,4),order(buy,4)]);
    assert.deepEqual(replies.map(r=>r.status).sort(),[200,409]);
    assert.equal(replies.find(r=>r.status===200).data.completed,4);
    assert.equal(room.revision,6);
    assert.equal(state().snapshot.nations.germany.cash,8);
    const batch=room.update(1,before.revision,before.snapshot.key);
    assert.equal(batch.recent.length,4);
    assert.deepEqual(applyUpdate(before,batch),state());
    assert.equal((await order("end_phase")).status,200);
    assert.deepEqual(room.update(1,before.revision,before.snapshot.key),state());
    const attack=from=>optionsFor("movement_route").find(a=>a.params.path[0]===from &&
        a.params.path.at(-1)==="land_pol_west_poland" && state().snapshot.units[a.params.unit].type==="infantry");
    const eastern=attack("land_ger_eastern_germany");
    assert.equal((await order(eastern,3)).status,400);
    const preview=(revision,auth=first)=>call(local,"/api/preview",auth,{revision,index:eastern.index});
    const saved=await room.engine.request({op:"save"});
    assert.equal((await preview(7,second)).status,403);
    assert.equal((await preview(6)).status,409);
    const check=await preview(7);
    assert.equal(check.status,200);
    const pairs=check.data.wars.flatMap(w=>w.enemies.map(n=>[w.nation,n].sort()));
    assert(pairs.some(p=>p.join(" ")==="germany poland"));
    assert.deepEqual(check.data.rolls.map(d=>[d.nation,d.dice,d.sides]),[["great_britain",2,12],["france",2,12]]);
    assert(!/faces|random|secret|options/.test(JSON.stringify(check.data)));
    assert.deepEqual(await preview(7),check);
    assert.deepEqual(await room.engine.request({op:"save"}),saved);
    assert.equal(room.journal().length,6);
    const partial=await order(eastern,2);
    assert.equal((await preview(7)).status,409);
    assert.equal(partial.data.completed,1);
    assert(partial.data.events.some(e=>e.purpose==="world_income"));
    for(const roll of partial.data.events.filter(e=>e.purpose==="world_income")){
        assert.equal(roll.sides,12);
        assert.equal(roll.after,Math.min(roll.ceiling,roll.before+roll.values.reduce((a,b)=>a+b,0)));
        assert.equal(roll.after,state().snapshot.nations[roll.nation].production);
    }
    assert(state().snapshot.nations.germany.enemies.includes("poland"));
    const filtered=async mode=>call(local,"/api/journal?mode="+mode,first);
    assert.equal((await filtered("other")).status,400);
    const highlights=await filtered("highlights");
    assert.equal(highlights.status,200);
    const declaration=highlights.data[0];
    assert.equal(declaration.revision,8);
    assert.equal(declaration.changes.filter(c=>c.text==="Germany and Poland are at war").length,1);
    assert(declaration.changes.some(c=>/income .+ → .+ IPP/.test(c.text)));
    assert.equal((await filtered("rolls")).data[0].revision,8);
    assert.equal(room.journal(8,"highlights").length,0);
    assert(room.journal(7)[0].changes.some(c=>/Germany · treasury 11 → 8 IPP/.test(c.text)));
    const other=attack("land_ger_konigsberg");
    assert.equal((await order(other,2)).data.completed,2);
    const moves=room.journal().slice(0,3);
    assert.equal(new Set(moves.map(entry=>entry.action.params.unit)).size,3);
    assert.equal(moves[0].action.params.path[0],"land_ger_konigsberg");
    assert.equal(moves[1].action.params.path[0],"land_ger_konigsberg");
    assert.equal(room.revision,10);
    await room.recover();
    assert.equal(room.state(2).revision,10);
    assert.equal(Object.values(state().snapshot.battles)[0].attackers.length,3);
});

test("Forced combat matches manual play without passing an interrupt, choice or phase",options,async t=>{
    const folder=mkdtempSync(join(tmpdir(),"world-quick-"));
    const quick=new Room(folder,"quick"),manual=new Room(folder,"manual");
    t.after(async()=>{await quick.close();await manual.close();rmSync(folder,{force:true,recursive:true});});
    const request=Engine.prototype.request;
    Engine.prototype.request=function(data) {
        return request.call(this,data.op==="open"?{...data,seed:"19"}:data);
    };
    const keys=new Map();
    try {
        for(const r of [quick,manual]) {
            const {players}=await r.start({count:2,quickCombat:r===quick});
            keys.set(r,[null,...players.map(p=>r.claim({invite:p.invite,name:"Seat "+p.id}).key)]);
        }
    } finally {Engine.prototype.request=request;}
    let automatic=0;
    async function step(kind,match=()=>true) {
        const watcher=quick.state(0);
        const {revision,actingSeat}=watcher;
        const a=quick.state(actingSeat).offers.find(o=>o.kind===kind && match(o));
        assert(a,kind);
        const submit=(r,seat,index)=>r.select(keys.get(r)[seat],{revision:r.revision,index});
        const result=await submit(quick,actingSeat,a.index);
        const first=await submit(manual,actingSeat,a.index);
        const events=[...first.events];
        const extras=quick.journal().filter(row=>row.revision>revision+1).reverse();
        assert.equal(extras.length,result.automatic||0);
        for (const row of extras) {
            assert(row.automatic && !row.name);
            assert.equal(manual.position.actions.length,1);
            const [only]=manual.position.actions;
            assert(!only.interrupt && only.kind!=="end_phase");
            assert.equal(row.action.kind,only.kind);
            assert.deepEqual(row.action.params,only.params);
            events.push(...(await submit(manual,row.seat,0)).events);
            automatic++;
        }
        assert.deepEqual(events,result.events);
        assert.deepEqual(applyUpdate(watcher,quick.update(0,revision,watcher.snapshot.key)),quick.state(0));
        assert.equal(quick.revision,manual.revision);
        assert.equal(quick.position.snapshot.key,manual.position.snapshot.key);
    }
    await step("economy_finish_research");
    await step("end_phase");
    for (let i=0;i<3;i++)await step("movement_route",a=>a.params.path.at(-1)==="land_pol_west_poland" &&
        quick.position.snapshot.units[a.params.unit].type==="infantry");
    await step("end_phase");
    await step("land_begin_battle");
    for(let i=0;i<35 && (quick.position.snapshot.prompt || Object.keys(quick.position.snapshot.battles).length);++i) {
        const choices=quick.position.actions.filter(a=>!a.interrupt);
        const next=choices.find(a=>a.kind==="land_continue_fighting")||choices[0];
        assert(next && next.kind!=="end_phase");
        await step(next.kind);
    }
    assert(automatic>0,"Expected at least one forced casualty");
    assert.equal(quick.position.snapshot.phase,"combat");
    assert.equal(quick.position.snapshot.prompt,"");
    await quick.recover();
    assert.equal(quick.position.snapshot.key,manual.position.snapshot.key);
    assert.equal(quick.config.quickCombat,true);
    assert.equal(quick.journal().filter(r=>r.automatic).length,automatic);
});

test("A separate player grants transit to an ally and the permission survives a restart",options,async t=>{
    const folder=mkdtempSync(join(tmpdir(),"world-rail-"));
    const room=new Room(folder);
    t.after(async()=>{await room.close();rmSync(folder,{force:true,recursive:true});});
    const {players}=await room.start({count:6});
    const keys=[null,...players.map(p=>room.claim({invite:p.invite,name:"Seat "+p.id}).key)];
    const submit=(seat,kind,match=()=>true)=>{
        const a=room.state(seat).offers.find(a=>a.kind===kind && match(a));
        assert(a,"Seat "+seat+" cannot select "+kind);
        return room.select(keys[seat],{revision:room.revision,index:a.index});
    };
    await submit(1,"politics_declare_war",a=>a.params.target==="great_britain");
    await submit(6,"politics_declare_war",a=>a.params.target==="great_britain");
    await submit(1,"economy_finish_research");
    for(let i=0;i<3;i++)await submit(1,"end_phase");
    await submit(1,"world_request_rail",a=>a.params.holder==="italy");
    const {actingSeat,revision}=room.state(1);
    assert.equal(actingSeat,6);
    assert.equal(room.state(1).offers.length,0);
    const yes=room.state(6).offers.find(a=>a.kind==="world_grant_rail");
    assert.equal(yes.params.requester,"germany");
    await assert.rejects(room.select(keys[1],{revision,index:yes.index}),{status:403});
    await submit(6,"world_grant_rail");
    await room.recover();
    assert.equal(room.state(1).actingSeat,1);
    assert(!room.state(1).offers.some(a=>a.kind==="world_request_rail" && a.params.holder==="italy"));
    assert(!room.state(6).offers.some(a=>a.kind==="world_grant_rail"));
});

test("A builder requests track across a named border and pays only after the other seat agrees",options,async t=>{
    const folder=mkdtempSync(join(tmpdir(),"world-construction-"));
    const app=await serve({folder,port:0});
    t.after(async()=>{await app.close();rmSync(folder,{force:true,recursive:true});});
    const {room}=app;
    const {players}=await room.start({count:6});
    const keys=[null,...players.map(p=>room.claim({invite:p.invite,name:"Seat "+p.id}).key)];
    const meta=(await call(app.local,"/api/meta",keys[1])).data;
    const submit=(seat,action)=>room.select(keys[seat],{revision:room.revision,index:action.index});
    const attempts=new Set();
    for(let i=0;i<30;i++){
        const {actingSeat:seat,snapshot:s}=room.state(0);
        const menu=room.state(seat).offers.filter(a=>!a.interrupt);
        if(s.turn==="ussr"){
            const action=menu.find(a=>a.kind==="economy_request_rail" && s.land[a.params.border].owner==="japan");
            if(action){
                const {zone,border}=action.params;
                assert.equal(seat,2);
                const before=s.nations;
                await submit(seat,action);
                assert.equal(room.state(0).snapshot.prompt,"economy_rail_permission");
                await room.recover();
                const {snapshot,actingSeat,offers}=room.state(4);
                assert.equal(actingSeat,4);
                assert.deepEqual(snapshot.trackRequest,{from:"ussr",zone,border,placing:false});
                assert.equal(snapshot.nations.ussr.cash,before.ussr.cash);
                const accept=offers.find(a=>a.kind==="economy_approve_rail");
                const card=describe(meta,snapshot,accept);
                assert.deepEqual(card.route,[zone,border]);
                for(const name of [meta.participants.ussr.name,meta.zones[zone].name,meta.zones[border].name])
                    assert(card.note.includes(name),card.note);
                await assert.rejects(submit(seat,accept),{status:403});
                await submit(4,accept);
                const result=room.state(2).snapshot;
                assert.equal(result.trackRequest,undefined);
                assert.equal(result.nations.ussr.cash,before.ussr.cash-action.cost[0]);
                assert.equal(result.nations.japan.cash,before.japan.cash);
                const [id,build]=Object.entries(result.construction).find(([,p])=>p.type==="railroad");
                assert.deepEqual(build.borders,[border]);
                assert.equal(build.site,zone);
                for(let n=0;n<10;n++){
                    const now=room.state(2);
                    const choices=now.offers.filter(a=>!a.interrupt);
                    const place=choices.find(a=>a.kind==="economy_place" && a.params.project===id);
                    if(place){
                        const card=describe(meta,now.snapshot,place);
                        assert.deepEqual(card.route,[zone,border]);
                        assert(card.note.includes(meta.zones[border].name));
                        await submit(seat,place);
                        break;
                    }
                    await submit(seat,choices.find(a=>a.kind==="end_phase")||choices[0]);
                }
                const link="rail_"+[zone,border].sort().join("__");
                const laid=room.state(2).snapshot;
                assert.equal(laid.railroads[link][zone],0);
                assert(laid.gaugeChanges.includes(link));
                assert(room.journal()[0].changes.some(c=>c.text.endsWith(" built")));
                assert.deepEqual([...attempts].sort(),["influence_roll","recruitment_roll"]);
                return;
            }
        }
        const attempt=menu.find(a=>s.turn==="ccp" && !attempts.has(a.kind) &&
            (a.kind==="recruitment_roll" || a.kind==="influence_roll" && !a.params.spend));
        if(attempt){
            const {attempt:odds}=await room.preview(keys[seat],{revision:room.revision,index:attempt.index});
            assert(odds.threshold>0);
            assert.equal(odds.target,attempt.params.target);
            assert.equal(odds.spend,attempt.params.spend);
            assert.equal(room.state(0).snapshot.key,s.key);
            const {events}=await submit(seat,attempt);
            const roll=events.find(e=>e.purpose===attempt.kind);
            for(const k in odds)assert.deepEqual(roll[k],odds[k]);
            if(attempt.kind==="recruitment_roll"){
                assert.equal(roll.territories.length,roll.threshold);
                assert(roll.territories.every(z=>s.land[z].owner===roll.nation));
            }
            assert(roll.values[0]>=1 && roll.values[0]<=12);
            attempts.add(attempt.kind);
        } else {
            const a=menu.find(a=>a.kind==="end_phase")||menu.find(a=>a.kind==="economy_finish_research")||menu[0];
            assert(a,"No progress at "+s.turn+" "+s.phase);
            await submit(seat,a);
        }
    }
    assert.fail("No Soviet request reached the Japanese player");
});

test("A placement quantity fits the selected factory and leaves the rest in the queue",options,async t=>{
    const folder=mkdtempSync(join(tmpdir(),"world-capacity-"));
    const room=new Room(folder);
    t.after(async()=>{await room.close();rmSync(folder,{force:true,recursive:true});});
    const {players}=await room.start({count:2});
    const key=room.claim({invite:players[0].invite,name:"First"}).key;
    const order=(kind,quantity=1,match=()=>true)=>{
        const a=room.state(1).offers.find(item=>item.kind===kind && match(item));
        assert(a,kind);
        return room.select(key,{index:a.index,quantity,revision:room.revision});
    };
    await order("economy_finish_research");
    await order("economy_purchase",6,a=>a.type==="infantry" && !a.fromType);
    for (let i=0;i<3;i++) await order("end_phase");
    const {snapshot,offers}=room.state(1);
    assert.equal(snapshot.remaining.rail.europe,4);
    assert.equal(snapshot.remaining.naval,2);
    const rail=offers.find(a=>a.rail?.europe);
    assert(rail);
    assert.equal(rail.rail.europe,1);
    await order("end_phase");
    assert(room.state(1).snapshot.required.some(p=>p.reason==="place"));
    const factory=a=>a.params.zone==="land_ger_eastern_germany";
    await assert.rejects(order("economy_place",4,factory),{status:400});
    assert.equal((await order("economy_place",3,factory)).completed,3);
    const infantry=()=>Object.values(room.position.snapshot.construction).filter(b=>b.owner==="germany" && b.type==="infantry");
    assert.equal(infantry().length,3);
    await room.recover();
    assert(!room.state(1).offers.some(a=>a.kind==="economy_place" && factory(a)));
    assert.equal((await order("economy_place",3,a=>a.params.zone==="land_ger_bavaria")).completed,3);
    assert.equal(infantry().length,0);
    // The opening submarine is ready even when no ship has been bought.
    assert(room.state(1).snapshot.required.some(p=>p.reason==="place"));
    await order("economy_place",1,a=>room.position.snapshot.construction[a.params.project].type==="submarine");
    assert(!room.state(1).snapshot.required.some(p=>p.reason==="place"));
});

test("A local tunnel stand-in reports pending, ready and disconnected without exposing host commands",{
    ...options,skip:process.platform==="win32",
},async t=>{
    const folder=mkdtempSync(join(tmpdir(),"world-tunnel-"));
    const executable=join(folder,"cloudflared");
    // The child only emits a local test address. No tunnel or DNS request is made.
    writeFileSync(executable,`#!${process.execPath}
const send=()=>process.stderr.write("https://friends-table.trycloudflare.com");
if(require("node:fs").realpathSync(process.env.HOME)!==__dirname || process.env.TUNNEL_TOKEN)process.exit(2);
process.stderr.write("starting");
setTimeout(send,900);
setTimeout(()=>process.exit(0),4800);
`,{mode:0o700});
    const probes=[];
    const probeLink=async (address,options)=>{
        probes.push([address,options]);
        if (probes.length===1)return Response.json({health:"other-room"});
        const endpoint=new URL(address);
        const result=await call(app.local,endpoint.pathname,null,null,{Host:endpoint.host});
        return Response.json(result.data,{status:result.status});
    };
    const previous=process.env.TUNNEL_TOKEN;
    process.env.TUNNEL_TOKEN="unrelated-test-connector";
    t.after(()=>{
        if(previous===undefined)delete process.env.TUNNEL_TOKEN;
        else process.env.TUNNEL_TOKEN=previous;
    });
    // The first hostname is announced before the deadline, but the
    // successful retry comes later. Replacing it would restart DNS setup.
    const app=await serve({folder,port:0,tunnel:true,connector:executable,probeLink,announcementTimeoutMs:2000});
    t.after(async()=>{await app.close();rmSync(folder,{force:true,recursive:true});});
    const key=app.room.hostKey;
    const {players}=await app.room.start({count:2});
    const seat=app.room.claim({invite:players[0].invite,name:"Host player"});
    const position=app.room.position.snapshot.key;
    const lobby=async()=> (await call(app.local,"/api/lobby",key)).data;
    const first=await lobby();
    assert.equal(first.network,"starting");
    assert(!first.external);
    if (process.platform!=="win32") assert.equal(statSync(join(folder,"world.sqlite")).mode&0o777,0o600);
    let epoch=0;
    for (const state of ["online","offline","starting","online"]) {
        if(state==="starting") {
            assert.equal((await call(app.local,"/api/reconnect",seat.key,{})).status,403);
            assert.equal((await call(app.local,"/api/reconnect",key,{})).status,200);
            assert.equal((await call(app.local,"/api/reconnect",key,{})).status,409);
        }
        const response=await call(app.local,"/api/status?revision=1&epoch="+epoch,key);
        assert.equal(response.status,200);
        epoch=response.data.epoch;
        const result=await lobby();
        assert.equal(result.network,state);
        assert.equal(response.data.network,state);
        assert.equal(result.external,state==="online"?"https://friends-table.trycloudflare.com":"");
        assert.equal(app.room.position.snapshot.key,position);
        assert.equal(app.room.authenticate(seat.key),1);
        if(state==="online") {
            assert(probes.length>=2);
            assert.equal((await call(app.local,"/api/reconnect",key,{}, {Host:"friends-table.trycloudflare.com"})).status,401);
            assert(probes.every(([url,options])=>url==="https://friends-table.trycloudflare.com/api/health" &&
                !options.headers && options.redirect==="error"));
        }
        assert.equal((await call(app.local,"/api/lobby",key,null,{Host:"friends-table.trycloudflare.com"})).status,
            state==="online"?401:421);
    }
});

test("Treaty consent crosses seats. Restart restores both players and their exact decision",options,async t=>{
    const folder=mkdtempSync(join(tmpdir(),"world-room-"));
    let room=new Room(folder);
    t.after(async()=>{await room.close();rmSync(folder,{force:true,recursive:true});});
    const lobby=await room.start({count:6});
    const keys=[null,...lobby.players.map(p=>room.claim({invite:p.invite,name:"Player "+p.id}).key)];
    const move=(seat,kind)=>{
        const action=room.state(seat).offers.find(a=>a.kind===kind);
        assert(action,kind);
        return room.select(keys[seat],{index:action.index,revision:room.revision});
    };
    await move(2,"world_offer_pact");
    const before=room.state(4);
    assert.equal(before.actingSeat,4);
    assert.equal(before.snapshot.actor,"japan");
    assert(!room.state(1).offers.length);
    const oldHost=room.hostKey;
    await room.close();
    room=new Room(folder);
    await room.init();
    assert.equal(room.authenticate(oldHost),null);
    assert.equal(room.authenticate(keys[4]),4);
    assert.equal(room.state(4).snapshot.key,before.snapshot.key);
    assert.deepEqual(room.state(4).offers,before.offers);
    await move(4,"world_accept_pact");
    assert.equal(room.state(1).snapshot.world["pact:nonaggression"],1);
    const status=await room.inspect(keys[4],"declarations",{nation:"japan",revision:room.revision});
    assert.equal(status.targets.ussr,"Non-aggression pact");
    assert.equal(room.state(1).actingSeat,1);
    assert.equal(seatFor(room.position.snapshot,{nation:"spanish_republicans"},room.config.seats),2);
    assert.equal(seatFor(room.position.snapshot,{nation:"siam"},room.config.seats),4);
    room.engine.close();
    await move(1,"economy_finish_research");
    assert.equal(room.revision,4);
    assert.equal(room.journal().length,3);
    // The CCP can declare war on Japan while Germany is playing. Each Axis
    // seat has its own priority window, even though all three share a side.
    const interrupt=room.state(2).offers.find(a=>a.kind==="politics_declare_war" &&
        a.nation==="ccp" && a.params.target==="japan");
    assert(interrupt);
    const forecast=await room.preview(keys[2],{revision:room.revision,index:interrupt.index});
    assert.equal(forecast.decision,"politics_declaration_priority");
    assert.equal(forecast.responder,"germany");
    assert(!forecast.wars.length);
    await room.select(keys[2],{revision:room.revision,index:interrupt.index});
    const answers=new Set();
    while(room.state(0).snapshot.prompt==="politics_declaration_priority"){
        const {actingSeat,snapshot}=room.state(0);
        assert.deepEqual(snapshot.declaration,{from:"ccp",target:"japan"});
        assert(!answers.has(actingSeat));
        answers.add(actingSeat);
        for(const a of room.state(actingSeat).offers) {
            assert.equal(a.nation,snapshot.actor);
            if(a.kind==="politics_priority_declare")assert.equal(a.params.declaring_nation,snapshot.actor);
        }
        await move(actingSeat,"politics_priority_decline");
    }
    assert.deepEqual([...answers].sort(),[1,4,6]);
    assert(room.state(4).snapshot.nations.japan.enemies.includes("ccp"));
});

test("A surrendered nation passes its national turn without a player, including the US end roll",options,async t=>{
    const engine=new Engine();
    t.after(()=>engine.close());
    await engine.request({op:"open",seats:setup.seats[6],seed:"512"});
    const initial=await engine.request({op:"save"});
    for(const [country,next] of [["italy","kmt"],["usa","germany"]]) {
        const save=structuredClone(initial),state=save.state;
        const index=setup.turn_order.indexOf(country),round=country==="usa"?16:0;
        Object.assign(state.clock,{nation_index:index,player_turn_serial:String(round*9+index),
            round_index:round,completed_rounds:round});
        for(const [i,name] of setup.turn_order.entries())state.completed_turns[name]=round+Number(i<index);
        state.politics.surrendered.push(country);
        state.nations[country].game_flags.surrendered=1;
        state.nations[country].treasury=0;
        for(const site of Object.values(state.territories))if(site.possessor===country)site.possessor=null;
        for(const group of [state.units,state.construction])
            for(const [id,piece] of Object.entries(group))if(piece.owner===country)delete group[id];
        const handoff=await engine.request({op:"restore",save});
        assert.equal(handoff.snapshot.turn,next);
        assert.equal(handoff.snapshot.phase,"production");
        assert.equal(handoff.events.some(e=>e.purpose==="world_game_end"),country==="usa");
        if(country==="usa"){
            const end=handoff.events.find(e=>e.purpose==="world_game_end");
            assert.equal(end.sides,12);
            assert.equal(end.modified,end.values[0]-end.lost_capitals);
            assert.equal(end.threshold,handoff.snapshot.world.end_roll.target);
        }
        const resume=await engine.request({op:"restore",save:await engine.request({op:"save"})});
        assert.equal(resume.snapshot.key,handoff.snapshot.key);
        assert.deepEqual(resume.events,[]);
    }
});

test("Extra seats separate China and France without splitting the Commonwealth",options,async t=>{
    const folder=mkdtempSync(join(tmpdir(),"world-seats-"));
    let room=new Room(folder);
    t.after(async()=>{await room.close();rmSync(folder,{force:true,recursive:true});});
    for(let count=2;count<=9;count++) {
        const seats=distribution(count);
        assert.deepEqual(seats,room.lobby().assignments[count]);
        assert.equal(new Set(Object.values(seats)).size,count);
        assert(seats.great_britain===seats.fec && seats.fec===seats.anzac);
    }
    const {players}=await room.start({count:9});
    const keys=[null,...players.map(p=>room.claim({name:"Seat "+p.id,invite:p.invite}).key)];
    const expected=[1,7,2,4,3,9,6,8,5];
    const seen=new Set();
    for(let i=0;room.position.snapshot.round===1;i++) {
        assert(i<150,"First calendar turn stalled");
        const {snapshot,revision,actingSeat}=room.state(0);
        if(!snapshot.prompt && !seen.has(snapshot.turn)){
            assert.equal(actingSeat,expected[seen.size],snapshot.turn);
            seen.add(snapshot.turn);
        }
        const options=room.state(actingSeat).offers.filter(a=>!a.interrupt);
        const a=options.find(a=>a.kind==="end_phase") || options.find(a=>a.kind==="economy_finish_research") || options[0];
        assert(a,snapshot.turn+" has no order");
        await room.select(keys[actingSeat],{revision,index:a.index});
    }
    assert.equal(seen.size,9);
    await room.close();
    room=new Room(folder);
    await room.init();
    for (const [n,id] of Object.entries(distribution(9)))
        assert.equal(seatFor(room.position.snapshot,{nation:n},room.config.seats),id);
    assert.equal(room.authenticate(keys[9]),9);
    assert.equal(room.state(9).actingSeat,1);
});

test("All six seats reach the end roll and reopen the final score", {
    skip: !process.env.GWRL_LONG_GAME, timeout: 900000,
}, async t=>{
    const folder=mkdtempSync(join(tmpdir(),"world-calendar-"));
    let room=new Room(folder);
    t.after(async()=>{await room.close();rmSync(folder,{force:true,recursive:true});});
    const {players}=await room.start({count:6});
    const keys=[null,...players.map(p=>room.claim({invite:p.invite,name:"Seat "+p.id}).key)];
    const played=new Set();
    async function reopen(){
        const {snapshot,revision}=room.state(0);
        await room.close();
        room=new Room(folder);
        await room.init();
        assert.equal(room.state(0).snapshot.key,snapshot.key);
        assert.equal(room.revision,revision);
    }
    // Declaring war activates scoring. Decline optional actions so this exercises
    // the calendar, automatic rolls, seat changes and storage with a small journal.
    const priority=["end_phase","economy_finish_research","economy_place","world_try_game_end"];
    for(let i=0;!room.state(0).snapshot.terminal;i++) {
        assert(i<1800,"Expected an end roll with a sole leader.");
        const {actingSeat,revision,snapshot}=room.state(0);
        const {offers}=room.state(actingSeat);
        const actions=offers.filter(a=>!a.interrupt);
        const action=i===0 ? offers.find(a=>a.kind==="politics_declare_war" &&
            a.nation==="germany" && a.params.target==="great_britain")
            : priority.map(k=>actions.find(a=>a.kind===k)).find(Boolean) || actions[0];
        assert(action,snapshot.actor+" needs an order in "+snapshot.phase);
        await room.select(keys[actingSeat],{index:action.index,revision});
        played.add(actingSeat);
        if(i===100||i===728)await reopen();
    }
    assert.equal(played.size,6);
    await reopen();
    const final=room.state(0);
    assert.equal(final.actingSeat,null);
    assert(final.snapshot.score.winner);
    assert.equal(final.snapshot.score.winner,final.snapshot.score.leader);
    assert.equal(room.journal()[0].revision,final.revision);
    for(const seat of played)assert.equal(room.state(seat).offers.length,0);
});
