import {readFileSync} from "node:fs";
import {join} from "node:path";
import {root} from "./engine.mjs";

const read=name=>JSON.parse(readFileSync(join(root,"game_content/maps",name),"utf8"));
export const outlines=read("gw36_outlines.json");
const {airfields}=read("authoring/land_marks.json");
const {territories}=read("authoring/naval_facilities.json");
export const symbols=map=>Object.fromEntries([
    ...territories.flatMap(t=>t.facilities.map(f=>[f.id,f.center])),
    ...Object.values(map.facilities)
        .filter(f=>f.type==="airfield").map(f=>[f.id,airfields[f.land_id]]),
]);
