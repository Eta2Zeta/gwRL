import test from "node:test";
import assert from "node:assert/strict";
import {readFileSync,existsSync} from "node:fs";
import {createHash} from "node:crypto";
import {bounds,clearance,contains,zoneAt} from "../web/world/public/outlines.js";
import {allowedSpot} from "../web/world/public/placement.js";

const load=file=>JSON.parse(readFileSync(new URL("../game_content/"+file,import.meta.url)));
const {nodes}=load("maps/gw36_manual_map.json");
const board=load("maps/gw36_outlines.json");
const points=load("scenarios/world_1936/positions.json");
const marks=load("maps/authoring/land_marks.json");
const areas=Object.entries(board.zones).map(([id,rings])=>[id,{...bounds(rings),rings}]);
const pair=(a,b)=>[a,b].sort().join(" ");

test("Every zone has a closed area on the supplied board with a unique focus point",()=>{
    const image=new URL("../"+board.source,import.meta.url);
    if(existsSync(image))
        assert.equal(createHash("sha256").update(readFileSync(image)).digest("hex"),board.sha256);
    assert.equal(board.sha256,marks.sources.map.sha256);
    for(const k of ["source","width","height"])assert.equal(board[k],points[k]);
    assert.deepEqual(Object.keys(board.zones).sort(),Object.keys(nodes).sort());
    for(const [id,{rings}] of areas){
        const [x,y]=points.positions[id];
        assert.deepEqual(areas.filter(([,r])=>contains(r.rings,x,y)).map(([name])=>name),[id]);
        assert(allowedSpot(rings,x,y),id+" cannot hold a piece at its focus");
    }
    for(const marksByZone of [marks.ipp_labels,marks.airfields])
        for(const [id,[x,y]] of Object.entries(marksByZone))assert.equal(zoneAt(areas,x,y),id);
    for(const {land_id,facilities} of load("maps/authoring/naval_facilities.json").territories){
        for(const {id,center:[x,y]} of facilities){
            const rings=board.zones[land_id];
            // A printed symbol can hang over the water, e.g. New York's major shipyard.
            assert(contains(rings,x,y) || clearance(rings,x,y)<25,id);
            const hit=zoneAt(areas,x,y);
            assert(hit===land_id || hit?.startsWith("sea_"),id);
        }
    }
});

test("Narrow crossing diamonds select water, including the ones off Scotland, Denmark and Sumatra",()=>{
    const {narrow_crossings}=load("maps/authoring/geographic_features.json");
    for(const {diamond_center,blocking_sea_ids,land_ids} of narrow_crossings){
        const hit=zoneAt(areas,...diamond_center);
        assert(blocking_sea_ids.includes(hit),land_ids.join(" / ")+" selected "+hit);
    }
});

test("Clicks and stack placement put the railway south of Lake Baikal in Buryatia",()=>{
    const mongolia="land_mongolia_central_mongolia",buryatia="land_usr_buryatia";
    for(const [x,y,id] of [[6584,1477,buryatia],[6584,1509,buryatia],[6584,1541,mongolia]]){
        assert.equal(zoneAt(areas,x,y),id);
        assert(allowedSpot(board.zones[id],x,y));
        assert(!allowedSpot(board.zones[id===mongolia?buryatia:mongolia],x,y));
    }
});

test("Coastlines pass under offshore symbols and printed names",()=>{
    for(const [x,y,sea]of [
        [2081,1069,"sea_a17"],[3559,2281,"sea_m5"], // Northern Ireland and Albania
        [3703,2716,"sea_m6"],[3718,2719,"sea_m7"], // one port on two seas
        [4400,1959,"sea_m11"],[953,2982,"sea_a41"],[6839,3770,"sea_p61"],[7670,3121,"sea_p43"],
    ])assert.equal(zoneAt(areas,x,y),sea,x+","+y);
});

test("Shared polygon segments agree with physical geography, including short shores",()=>{
    const edges=new Map(),actual=new Set();
    for(const [id,{rings}] of areas) for(const p of rings){
        assert(p.length>=6 && p.length%2===0,id);
        const vertices=new Set();
        let area=0;
        for(let i=0,j=p.length-2;i<p.length;j=i,i+=2){
            const x=p[i],y=p[i+1];
            assert(Number.isInteger(x)&&Number.isInteger(y)&&x>=0&&x<=board.width&&y>=0&&y<=board.height,id);
            area+=p[j]*y-p[j+1]*x;
            const a=p[j]+","+p[j+1],b=x+","+y;
            assert(!vertices.has(b),id+" revisits "+b);
            vertices.add(b);
            const k=pair(a,b);
            if(!edges.has(k))edges.set(k,{id,start:a,end:b});
            else{
                const other=edges.get(k);
                assert(other && other.end===a && other.id!==id,id+" overlaps "+k);
                actual.add(pair(id,other.id));
                edges.set(k,null);
            }
        }
        assert(Math.abs(area)>10,id);
    }
    const expected=new Set();
    for(const [id,n] of Object.entries(nodes))for(const e of n.neighbors){
        const to=e.neighbor_id;
        if(to<=id || e.narrow_crossing)continue;
        // The straits meet in the Sea of Marmara. The four other waterways
        // connect separated seas. Edges at the board seam do not share pixels.
        if(id.startsWith("sea_") && e.passage_ids?.some(p=>["canal_panama","canal_suez",
            "canal_st_lawrence","canal_kaiser_wilhelm"].includes(p)))continue;
        if(Math.abs(points.positions[id][0]-points.positions[to][0])>board.width/2)continue;
        expected.add(pair(id,to));
    }
    assert.deepEqual([...actual].filter(p=>!expected.has(p)),[]);
    assert.deepEqual([...expected].filter(p=>!actual.has(p)),[]);

    // A neighbor can still share most of its border when a few vertices
    // have split apart. Only the rim, printed tables and hatching are open.
    const boundary=new Map();
    for(const edge of edges.values())if(edge){
        assert(!boundary.has(edge.start),"Branch in board boundary at "+edge.start);
        boundary.set(edge.start,edge.end);
    }
    const openings=[[50,4731],[9004,4651],[5861,2103],[5914,2247],[5982,2469]];
    for(const [x,y] of openings)assert.equal(zoneAt(areas,x,y),null);
    let rim=0;
    while(boundary.size){
        const first=boundary.keys().next().value,ring=[];
        let at=first;
        do {
            assert(boundary.has(at),"Broken board boundary at "+at);
            ring.push(...at.split(",").map(Number));
            const next=boundary.get(at);
            boundary.delete(at);
            at=next;
        }while(at!==first);
        if(contains([ring],board.width/2,board.height/2)){rim++;continue;}
        const index=openings.findIndex(([x,y])=>contains([ring],x,y));
        assert(index>=0,"Unexpected gap at "+first);
        openings.splice(index,1);
    }
    assert.equal(rim,1);
    assert.deepEqual(openings,[]);
});

test("Peninsulas, detached islands, interior seas and cutouts are selectable",()=>{
    for(const [x,y,id] of [
        [2110,1518,"sea_a21"],[2150,1518,"sea_a22"],[2150,1851,"sea_a29"],
        [2131,1624,"land_fra_normandy"],[2569,1697,"land_fra_paris"],
        [381,1580,"sea_a24"],[643,1581,"sea_a24"],[445,491,"land_can_district_of_keewatin"],
        [8938,2200,"land_usa_hawaii"],[9152,2325,"land_usa_hawaii"],[8879,2298,"sea_p29"],
        [4151,2278,"sea_m7"],[4211,2252,"sea_m10"],[4162,2340,"land_tur_istanbul"],
        [6380,1290,"land_usr_novosibirsk"],[6413,1288,"land_usr_angara"],
        [5426,591,"land_usr_vyatka"],[7300,1672,"land_usr_amur"],
        [2917,1690,"land_ger_bavaria"],[2908,1748,"land_switzerland"],[3053,1791,"land_aut_austria"],
        [3279,970,"land_denmark"],[3031,1011,"sea_a12"],[4459,3083,"sea_m8"],
        [709,1663,"land_usa_new_york"],[509,1688,"land_usa_great_lakes"],
        [2030,985,"land_ireland"],[590,2562,"land_jamaica"],[2073,3213,"land_ifni"],
        [7995,4209,"sea_p71"],[7825,4082,"land_aus_queensland"],[9005,1685,"sea_p12"],
        [8338,4625,"sea_p73"],[8368,4665,"land_nz_south_island"],[6663,3406,"sea_p50"],
        [6,1740,null],[5115,3510,"land_aden"],
    ])assert.equal(zoneAt(areas,x,y),id,x+","+y);
});
