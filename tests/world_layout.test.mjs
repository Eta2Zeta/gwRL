import {test} from "node:test";
import assert from "node:assert/strict";
import {mkdtempSync,rmSync,readFileSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {serve} from "../web/world/server.mjs";
import {Room} from "../web/world/room.mjs";
import {Board} from "../web/world/public/board.js";
import {outlines} from "../web/world/geometry.mjs";
import {areasFor,arrangeForces,arrangeSites,arrangeZone,allowedSpot} from "../web/world/public/placement.js";
import {contains} from "../web/world/public/outlines.js";
import {countersFor} from "../web/world/public/counters.js";
import {afterOrder,stacksIn} from "../web/world/public/stacks.js";

const empty={version:0,points:{}};
const zones=JSON.parse(readFileSync(new URL("../game_content/scenarios/world_1936/positions.json",import.meta.url))).positions;
const meta={outlines,zones:Object.fromEntries(Object.entries(zones).map(([k,pos])=>[k,{pos}]))};
const germany="land_ger_eastern_germany";
const berlin="land_ger_berlin";

function checkInside(areas,id,place){
    const {rings}=areas.get(id);
    assert(place.spots,id);
    const pieces=countersFor(place,6);
    assert.equal(pieces.length,place.stacks.length,id);
    for(const p of pieces){
        assert(!p.compact,id);
        assert(allowedSpot(rings,p.x,p.y),id);
        for(const sign of [1,-1])for(const flip of [1,-1])
            assert(contains(rings,p.x+sign*p.w/12,p.y+flip*p.h/12),id+" corner");
        for(const q of pieces)if(p!==q)
            assert(Math.hypot(p.x-q.x,p.y-q.y)*6>=(Math.hypot(p.w,p.h)+Math.hypot(q.w,q.h))/2-.01,id+" overlap");
    }
    const [total]=countersFor(place,.1);
    assert(total.compact && contains(rings,total.x,total.y));
}

test("All 539 shapes can hold a stack, including island groups and city arcs",{timeout:15000},()=>{
    const areas=areasFor(meta);
    for(const [id,area]of areas){
        const stacks=["infantry","militia","fighter","artillery"].map((type,i)=>({u:{type},ids:["unit"+i]}));
        const place=arrangeZone(area,stacks,empty);
        checkInside(areas,id,place);
        assert.equal(place.total,4);
    }
    assert(!allowedSpot(outlines.zones.sea_p29,...zones.land_usa_hawaii));
    assert(!allowedSpot(outlines.zones[germany],...zones[berlin]));
});

test("An old pin across a corrected border falls back to the unit's own zone",()=>{
    const zone="land_mongolia_central_mongolia";
    const area=areasFor(meta).get(zone);
    const stack={ids:["rider"],u:{zone,type:"cavalry"}};
    const {spots:[p]}=arrangeZone(area,[stack],{points:{rider:[6584,1477]}});
    assert(!p.pinned);
    assert(allowedSpot(area.rings,p.x,p.y));
});

test("Ships widen without growing taller, and a fleet total has no single type",()=>{
    const stacks=["battleship","destroyer","fighter"].map(type=>({ids:[type],u:{type}}));
    const zone={stacks,radius:100,spots:stacks.map(stack=>({stack,radius:100})),compact:{radius:100}};
    for(const scale of [.4,.67,1,1.25,6]){
        const [bb,dd,air]=countersFor(zone,scale);
        assert.equal(bb.code,"BB");assert.equal(dd.code,"DD");assert.equal(air.code,"");
        assert(bb.w>air.w && bb.w===dd.w);
        assert(Math.abs(bb.h-air.h)<1);
    }
    const [total]=countersFor(zone,.2);
    assert(total.compact && !total.code);
});

test("A click before repaint finds the shipyard, while Position checks the shoreline",()=>{
    const zone="land_gbr_northern_ireland";
    const center=[2081,1069];
    const board=Object.assign(Object.create(Board.prototype),{
        meta,areas:areasFor(meta),targets:new Map(),w:900,h:700,scale:1,draw(){},
        options:{facilities:true},facilities:[{center,printed:true,f:{zone}}],
    });
    board.center(berlin);
    board.projectUnits();
    assert.equal(board.sites.length,0);
    board.center(zone);
    const yard=board.project(...center);
    assert.equal(board.hit(...yard).id,zone);
    board.placing={id:zone};
    assert.equal(board.hit(...yard).id,null);
    assert.equal(board.hit(...board.screen(zone)).id,zone);
    board.placing={id:"sea_a17"};
    assert.equal(board.hit(...yard).id,"sea_a17");
});

test("Movement, damage, split stacks and embarkation keep the right pieces together",()=>{
    const zone=germany;
    const a={zone,type:"infantry",owner:"germany",move:1};
    const snapshot={world:{},units:{a,b:{...a},c:{...a,move:0},d:{...a,damage:1}}};
    const stacks=[...stacksIn(snapshot).values()];
    assert.deepEqual(stacks.map(p=>p.ids),[["a","b"],["c"],["d"]]);
    const areas=areasFor(meta);
    const old={version:6,points:{a:[3350,1140],b:[3350,1140]}};
    const start=arrangeForces(areas,snapshot,old).get(zone);
    assert.equal(start.spots[0].x,3350);
    assert.equal(countersFor(start,.13)[0].damage,1);
    const split=structuredClone(snapshot);
    split.units.a.move=0;
    const separated=afterOrder(old,snapshot,split);
    assert.deepEqual(separated,{version:7,points:{a:[3350,1140]}});
    checkInside(areas,zone,arrangeForces(areas,split,separated).get(zone));
    // c already shares a location with a. When b joins both, its old
    // location cannot prevent an unrelated player from using that spot.
    const bothPinned={version:8,points:{...separated.points,b:[3241,1160]}};
    const united=structuredClone(split);
    united.units.b.move=0;
    const merged=afterOrder(bothPinned,split,united);
    assert.deepEqual(merged,{version:9,points:{a:[3350,1140]}});
    assert.equal(afterOrder(merged,united,united),merged);
    for(const variant of [{...a,zone:berlin},{...a,owner:"france"},{...a,aboard:"carrier"},{...a,port:"dock"},undefined]){
        const next=structuredClone(snapshot);
        if(variant)next.units.a=variant;
        else delete next.units.a;
        const now=afterOrder(old,snapshot,next);
        assert.deepEqual(now,{version:7,points:{b:[3350,1140]}});
        assert.deepEqual(afterOrder(now,next,snapshot),now,"Do not resurrect a slot on return");
    }
});

test("On a tiny island excess stacks stay in the list and a player can put one on the board",()=>{
    const id="land_ifni";
    const area=areasFor(meta).get(id);
    const stacks=Array.from({length:25},(_,i)=>({ids:["unit"+i],u:{type:"infantry"}}));
    const zone=arrangeZone(area,stacks,empty);
    const counters=countersFor(zone,6);
    assert(counters[0].more>0);
    assert.equal(counters[0].more+counters.length,stacks.length);
    const {x,y}=zone.spots[0];
    const layout={points:{unit24:[x,y]}};
    const after=arrangeZone(area,stacks,layout);
    assert.equal(after.spots[0].stack,stacks.at(-1));
    assert.equal(after.total,stacks.length);
});

test("Shared positions are seat-scoped, durable and separate from game orders",{timeout:45000},async t=>{
    const folder=mkdtempSync(join(tmpdir(),"world-positions-"));
    let app=await serve({folder,port:0});
    t.after(async()=>{await app?.close();rmSync(folder,{recursive:true,force:true});});
    const {room}=app;
    const {players}=await room.start({count:3});
    const [one,two,three]=players.map(p=>room.claim({invite:p.invite,name:"Player "+p.id}).key);
    async function call(path,key,body){
        const result=await fetch(app.local+"/api/"+path,{headers:{Authorization:"Bearer "+key,
            ...(body?{"Content-Type":"application/json"}:{})},method:body?"POST":"GET",
            body:body?JSON.stringify(body):undefined,signal:AbortSignal.timeout(10000)});
        return {status:result.status,data:await result.json()};
    }
    const initial=room.state(1),state=initial.snapshot;
    const board=(await call("meta",one)).data;
    const areas=areasFor(board);
    const places=arrangeForces(areas,state,empty);
    for(const [id,place] of places)checkInside(areas,id,place);
    assert.equal([...places.values()].reduce((total,p)=>total+p.total,0),Object.keys(state.units).length);
    const sites=arrangeSites(areas,state,board.symbols,places);
    assert.equal(sites.length,Object.keys(state.facilities).length);
    for(const p of sites)if(!p.printed)assert(contains(areas.get(p.f.zone).rings,...p.center));
    for(const scale of [.39,.52,.67,1,1.25])for(const [id,place] of places){
        const counters=countersFor(place,scale);
        if(scale===1.25)assert(counters.every(c=>!c.compact && !c.more),id);
        for(const p of counters)assert(Math.hypot(p.w,p.h)/2<=p.radius*scale,id+" corner clearance");
        for(const p of counters)for(const site of sites){
            const w=site.printed?Math.min(37,scale*30):Math.min(29,scale*Math.min(31,site.radius*1.3));
            const [x,y]=site.center;
            assert(Math.abs(p.x-x)*scale>=(p.w+w)/2 || Math.abs(p.y-y)*scale>=(p.h+w)/2,
                id+" overlaps "+site.id+" at zoom "+scale);
        }
    }
    const {ids}=places.get(germany).stacks.find(s=>s.u.type==="infantry");
    const point=[3350,1140];
    const order={revision:initial.revision,zone:germany,unit:ids[0],version:0,x:point[0],y:point[1]};
    const move=(key,p)=>call("layout",key,p);
    for(const [token,params,code]of [[two,{},403],[room.hostKey,{},403],[one,{unit:"__proto__"},400],
        [one,{reset:true},403],[one,{version:3},409],[one,{zone:berlin},409],[one,{x:3132,y:1306},400],
        [one,{x:"3350"},400],[one,{x:null},400],[one,{x:9900},400],[one,{y:1140.25},400],
        [one,{revision:0},409],["bad",{},401]])
        assert.equal((await move(token,{...order,...params})).status,code,JSON.stringify(params));
    const watcher=call("status?revision=1&epoch=0&layout=0",two);
    const responses=await Promise.all([move(one,order),move(one,{...order,unit:ids[1]})]);
    assert.deepEqual(responses.map(r=>r.status).sort(),[200,409]);
    const saved={version:1,points:Object.fromEntries(ids.map(id=>[id,point]))};
    assert.deepEqual((await watcher).data.layout,saved);
    assert.deepEqual(room.state(2).layout,saved);
    assert.deepEqual(initial.snapshot,room.state(0).snapshot);
    assert.equal(room.revision,1);
    assert.equal(room.journal().length,0);
    assert.equal(room.state(2).actingSeat,1);
    const paris="land_fra_paris";
    const ally=places.get(paris).stacks[0].ids[0];
    const alliedMove={unit:ally,zone:paris,revision:1,version:1,x:2570,y:1655};
    assert.equal((await move(three,alliedMove)).status,200,"Waiting player can arrange");
    assert.deepEqual(room.state(1).layout.points[ally],[2570,1655]);
    const research=initial.offers.find(a=>a.kind==="economy_research");
    const result=await call("order",one,{revision:initial.revision,index:research.index,position:state.key});
    assert.equal(result.status,200);
    assert.deepEqual(result.data.update.layout.points[ids[0]],point);
    const revision=room.revision;
    assert.equal((await move(one,{...order,version:2})).status,409);
    assert.equal((await move(one,{...order,revision,version:2,x:null,y:null})).status,200);
    assert.deepEqual(room.layout.points,{[ally]:[2570,1655]});
    await room.copy({name:"opening",revision:1});
    await room.copy({name:"current",revision});
    const oldKey=room.position.snapshot.key;
    const journal=room.journal();
    await app.close();app=null;
    app=await serve({folder,port:0});
    assert.equal(app.room.position.snapshot.key,oldKey);
    assert.deepEqual(app.room.journal(),journal);
    assert.deepEqual(app.room.layout,{version:3,points:{[ally]:[2570,1655]}});
    const reset=await move(app.room.hostKey,{reset:true,version:3});
    assert.deepEqual(reset.data,{version:4,points:{}});
    assert.equal(app.room.revision,revision);
    assert.equal(app.room.position.snapshot.key,oldKey);
    assert.deepEqual(app.room.journal(),journal);
    for(const name of ["opening","current"]){
        const copy=new Room(folder,name);
        try{
            await copy.init();
            assert.deepEqual(copy.state(1).layout.points[ally],[2570,1655]);
            assert.equal(copy.state(1).layout.version,name==="opening"?2:3);
            assert.deepEqual(copy.state(1).layout.points[ids[0]],name==="opening"?point:undefined);
        } finally {await copy.close();}
    }
});
