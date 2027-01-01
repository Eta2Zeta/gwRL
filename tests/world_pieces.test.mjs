import test from "node:test";
import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {silhouettes} from "../web/world/public/silhouettes.js";
import {diePose,nationCode,nationInk,pieceLabel,shipCode} from "../web/world/public/pieces.js";

test("A throw loses height on each bounce and settles identically from either direction",()=>{
    for(let i=0;i<12;i++){
        const frames=Array.from({length:241},(_,step)=>diePose(step/240,i));
        const peaks=frames.filter(({lift},n)=>lift>frames[n-1]?.lift && lift>=frames[n+1]?.lift);
        assert.equal(peaks.length,3);
        assert(peaks[0].lift>peaks[1].lift && peaks[1].lift>peaks[2].lift);
        assert(frames.every((p,n)=>p.lift>=0 && (!n || p.travel<=frames[n-1].travel)));
        const end=frames.at(-1);
        assert.equal(end.angle,0);
        assert.equal(end.lift,0);
        assert.equal(end.travel,0);
        assert.equal(end.spin,diePose(1,i,-1).spin);
    }
});

const load=file=>JSON.parse(readFileSync(new URL("../game_content/"+file+".json",import.meta.url)));
test("Every catalog piece has its own drawing and every national counter has a distinct label",()=>{
    const pieces=["land_air","naval","facilities"].flatMap(file=>{
        const data=load("catalog/gw36_v43/"+file);
        return (data.units||data.facilities).map(r=>r.id);
    });
    assert.deepEqual(Object.keys(silhouettes).sort(),pieces.sort());
    assert.equal(new Set(Object.values(silhouettes).map(d=>JSON.stringify(d))).size,pieces.length);
    const nations=Object.keys(load("scenarios/world_1936/setup").participants);
    for(const id of nations){
        assert.match(nationCode(id),/^[A-Z]{2}$/,id);
        assert.match(nationInk(id),/^#[\da-f]{6}$/i,id);
    }
    assert.equal(new Set(nations.map(nationCode)).size,nations.length);
    assert.equal(new Set(nations.map(nationInk)).size,nations.length);
});

test("Every ship has a distinct type code, separate from its national label",()=>{
    const ships=load("catalog/gw36_v43/naval").units;
    const codes=ships.map(({id})=>shipCode(id));
    for(const code of codes)assert.match(code,/^[A-Z]{2,3}$/);
    assert.equal(new Set(codes).size,ships.length);
    for(const type of Object.keys(silhouettes))
        if(!ships.some(u=>u.id===type))assert.equal(shipCode(type),"",type);
    assert.equal(pieceLabel("battleship","Battleship"),"Battleship (BB)");
    assert.equal(pieceLabel("infantry","Infantry"),"Infantry");
    assert.equal(shipCode("destroyer"),"DD");
    assert.equal(shipCode("submarine"),"SS");
    assert.equal(shipCode("fleet_carrier"),"CV");
    assert.equal(nationCode("spanish_nationalists"),"SN");
});
