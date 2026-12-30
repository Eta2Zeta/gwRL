import {bounds,contains,clearance} from "./outlines.js";
import {stacksIn,stackPoint,stackOrder} from "./stacks.js";

// Leave room for the rounded counter and its rim. All measurements through
// arrangeZone are in source pixels, shared by every viewport and zoom level.
export const radiusRatio=.66;
export const minPin=5;
export function allowedSpot(rings,x,y) {
    return Number.isSafeInteger(x)&&Number.isSafeInteger(y)&&contains(rings,x,y)&&clearance(rings,x,y)>=minPin;
}

function samples(area,focus) {
    const {left,top,right,bottom,rings}=area;
    const step=Math.max(3,Math.round(Math.sqrt((right-left)*(bottom-top)/1024)));
    const points=[];
    function add(x,y){
        if(!contains(rings,x,y))return;
        const radius=clearance(rings,x,y);
        if(radius<minPin)return;
        const distance=Math.hypot(x-focus[0],y-focus[1]);
        points.push({x,y,radius,distance});
    }
    add(...focus);
    for(let x=left+step/2;x<right;x+=step)
        for(let y=top+step/2;y<bottom;y+=step)add(Math.round(x),Math.round(y));
    return points;
}

// On-board facilities retain their printed locations and recorded sea
// accesses. Extra structures (including purchases) use the remaining space.
export function arrangeSites(areas,snapshot,symbols,forces) {
    const sites=[],reserved=new Map();
    for(const [id,f] of Object.entries(snapshot.facilities).sort(([a],[b])=>a<b?-1:1)){
        const center=symbols[id];
        if(center){
            sites.push({id,f,center,printed:true});
            continue;
        }
        const area=areas.get(f.zone);
        area.samples??=samples(area,area.focus);
        if(!reserved.has(f.zone)){
            const taken=forces.get(f.zone)?.spots?.map(p=>[p.x,p.y,Math.min(p.radius,32)])||[];
            reserved.set(f.zone,[...area.marks,[...area.focus,28],...taken]);
        }
        const occupied=reserved.get(f.zone);
        let best=null;
        for(const {x,y,radius,distance} of area.samples){
            let free=radius;
            for(const [px,py,r] of occupied)free=Math.min(free,Math.hypot(x-px,y-py)-r);
            const score=Math.min(24,free)-.019*distance;
            if(!best || score>best.score)best={score,x,y,free};
        }
        if(best?.free>=minPin){
            const {x,y,free}=best;
            sites.push({id,f,center:[x,y],radius:free});
            occupied.push([x,y,Math.min(free,19)]);
        }
    }
    return sites;
}

export function areasFor(meta) {
    return new Map(Object.entries(meta.outlines.zones).map(([key,rings])=>
        [key,{rings,...bounds(rings),focus:meta.zones[key].pos,marks:[]}]));
}

function separate(pool,placed) {
    for(const p of pool) {
        const d=Math.hypot(p.x-placed.x,p.y-placed.y);
        p.space=Math.min(p.space,d/2);
    }
}

function pack(area,stacks,layout) {
    const {rings,focus,marks}=area;
    area.samples??=samples(area,focus);
    const pool=area.samples.map(p=>{
        let free=p.radius;
        for(const [x,y,r] of marks)free=Math.min(free,Math.hypot(x-p.x,y-p.y)-r);
        return {...p,space:p.radius,free};
    });
    const spots=[],remaining=[];
    function put(stack,x,y,radius,pinned){
        const point={stack,x,y,radius,pinned};
        for(const other of spots) {
            const distance=Math.hypot(point.x-other.x,point.y-other.y);
            const share=distance/2;
            point.radius=Math.min(point.radius,share);
            other.radius=Math.min(other.radius,share);
        }
        spots.push(point);
        separate(pool,point);
    }
    for(const stack of stacks){
        const pin=stackPoint(stack,layout);
        // Newly split stacks can have the same old slot. Keep one there.
        if(pin && allowedSpot(rings,...pin) && !spots.some(p=>p.x===pin[0]&&p.y===pin[1]))
            put(stack,...pin,clearance(rings,...pin),true);
        else remaining.push(stack);
    }
    for(const stack of remaining) {
        let best=null,value=-Infinity;
        for(const p of pool) {
            if(p.space<minPin)continue;
            // Prefer open areas around the printed name and roundel at equal fit.
            const d=Math.min(p.free,p.space);
            const score=Math.min(42,p.space)+2*Math.max(-10,Math.min(35,d))
                +.55*Math.max(-5,Math.min(35,p.distance-32))-.032*p.distance+.04*p.space;
            if(score>value){value=score;best=p;}
        }
        if(!best)break;
        put(stack,best.x,best.y,Math.min(best.radius,Math.max(13,best.free)),false);
    }
    return spots;
}

export function arrangeZone(area,stacks,layout) {
    const spots=pack(area,stacks,layout);
    const radius=Math.min(...spots.map(p=>p.radius));
    const total=stacks.reduce((n,s)=>n+s.ids.length,0);
    const near=area.samples.reduce((best,p)=>!best || p.radius>best.radius?p:best,null);
    const [x,y]=area.focus;
    const center={x,y,radius:clearance(area.rings,x,y)};
    const compact=center.radius>21?center:near;
    return {stacks,total,spots,radius,compact};
}

export function arrangeForces(areas,snapshot,layout) {
    const byZone=new Map();
    for(const stack of stacksIn(snapshot).values()){
        if(!byZone.has(stack.u.zone))byZone.set(stack.u.zone,[]);
        byZone.get(stack.u.zone).push(stack);
    }
    const places=new Map();
    for(const [id,list] of byZone){
        const area=areas.get(id);
        // A stable order makes two clients agree even after incremental updates.
        list.sort(stackOrder);
        const signature=JSON.stringify([area.marks,list.map(s=>[s.ids,stackPoint(s,layout)])]);
        if(signature!==area.signature) {
            area.placed=arrangeZone(area,list,layout);
            area.signature=signature;
        } else {
            const current=new Map(list.map(s=>[s.ids[0],s]));
            for(const p of area.placed.spots||[])p.stack=current.get(p.stack.ids[0]);
            area.placed.stacks=list;
        }
        places.set(id,area.placed);
    }
    return places;
}
