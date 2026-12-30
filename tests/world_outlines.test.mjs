import test from "node:test";
import assert from "node:assert/strict";
import {readFileSync,existsSync} from "node:fs";
import {createHash} from "node:crypto";
import {bounds,clearance,contains,zoneAt} from "../web/world/public/outlines.js";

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
        assert(clearance(rings,x,y)>0,id);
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
            if(!edges.has(k))edges.set(k,{id,end:b});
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
});

test("Peninsulas, detached islands, interior seas and cutouts are selectable",()=>{
    for(const [x,y,id] of [
        [2110,1518,"sea_a21"],[2150,1518,"sea_a22"],[2150,1851,"sea_a29"],
        [2131,1624,"land_fra_normandy"],[2569,1697,"land_fra_paris"],
        [381,1580,"sea_a24"],[643,1581,"sea_a24"],[445,491,"land_can_district_of_keewatin"],
        [8938,2200,"land_usa_hawaii"],[9152,2325,"land_usa_hawaii"],[8879,2298,"sea_p29"],
        [4151,2278,"sea_m7"],[4211,2252,"sea_m10"],[4162,2340,"land_tur_istanbul"],
        [50,4731,null],[9004,4651,null],[6,1740,null],[5115,3510,"land_aden"],
    ])assert.equal(zoneAt(areas,x,y),id,x+","+y);
});
