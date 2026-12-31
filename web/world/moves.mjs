// A reversible movement belongs to one player's uninterrupted movement
// phase. Keep one private engine checkpoint and the exact orders since it.
// Replaying the remaining legal orders also restores movement points, rail
// allowances, cargo and battle membership. The browser cannot supply a save.
import {movementPhase,movement,matchMove} from "./public/movement.js";
import {seatFor} from "./engine.mjs";
import {stacksIn,stackPoint} from "./public/stacks.js";
import {minPin} from "./public/placement.js";

export function canEdit(before,next,action){
    const after=next.snapshot;
    if(!movementPhase(before) || before.prompt || action.interrupt || !movement(before,action) ||
        next.events.length || after.terminal || after.prompt || after.phase!==before.phase ||
        after.turn!==before.turn || after.actor!==before.actor || after.date!==before.date)return false;
    // A declaration, even one without an income roll, is a separate commitment.
    return Object.entries(before.nations).every(([id,n])=>{
        const now=after.nations[id];
        return now && now.cash===n.cash && now.production===n.production && now.controller===n.controller &&
            now.enemies.length===n.enemies.length && now.enemies.every((enemy,i)=>enemy===n.enemies[i]);
    });
}

export function pendingMoves(history){
    if(!history)return [];
    const removed=new Set(history.redo.flat());
    return history.orders.flatMap(order=>{
        const units=order.units.filter(id=>!removed.has(order.id+"/"+id));
        return units.length?[{...order,units}]:[];
    });
}

export function editableOrders(history,seat){
    if(!history || history.seat!==seat)return null;
    const moves=pendingMoves(history).map(({id,units,from,to,batch,action})=>({
        id,units,from,to,batch,kind:action.kind,path:action.params.path||action.params.request?.path,
    }));
    return {moves,redo:history.redo.length>0};
}

export function addMove(history,snapshot,entry,batch,layout){
    const {revision:id,seat,action}=entry;
    const {from,to,units}=movement(snapshot,action);
    const orders=history?.redo.length?pendingMoves(history):history?.orders||[];
    const pins=Object.fromEntries(units.filter(k=>layout.points[k]).map(k=>[k,layout.points[k]]));
    return {seat,orders:[...orders,{id,batch:batch||id,action,units,from,to,pins}],redo:[]};
}

// Undo also puts a manually positioned stack back where the player left
// it, unless another stack now uses the spot or the host reset the board.
export function restorePins(layout,snapshot,history){
    const previous=new Map();
    const changed=new Set(history.redo.at(-1));
    for(const order of history.orders)for(const [id,point] of Object.entries(order.pins||{})){
        if(changed.has(order.id+"/"+id) && snapshot.units[id]?.zone===order.from)previous.set(id,point);
    }
    if(!previous.size)return layout;
    const points={...layout.points};
    for(const stack of stacksIn(snapshot).values()){
        const point=previous.get(stack.ids.find(id=>previous.has(id)));
        if(!point || stackPoint(stack,layout))continue;
        if(Object.entries(points).some(([id,[x,y]])=>snapshot.units[id]?.zone===stack.u.zone &&
            Math.hypot(point[0]-x,point[1]-y)<minPin*2))continue;
        for(const id of stack.ids)if(previous.has(id))points[id]=point;
    }
    return {...layout,points};
}

export function editMoves(history,{remove,redo}){
    if(redo===true && !remove && history.redo.length)
        return {...history,redo:history.redo.slice(0,-1)};
    if(!Array.isArray(remove) || !remove.length || redo!==undefined)return null;
    const byId=new Map(pendingMoves(history).map(o=>[o.id,o]));
    const keys=new Set();
    for(const selection of remove){
        const order=byId.get(selection?.id);
        if(!order)return null;
        const {units,action}=order;
        const chosen=selection.units??units;
        if(!Array.isArray(chosen) || !chosen.length || chosen.some(id=>!units.includes(id)))return null;
        // A towing order is indivisible. Ships in a fleet can be removed
        // separately if the remaining ships can still make the voyage.
        if(action.kind!=="naval_route" && new Set(chosen).size!==units.length)return null;
        for(const id of chosen)keys.add(order.id+"/"+id);
    }
    return {...history,redo:[...history.redo,[...keys]]};
}

export const commandFor=(snapshot,action,op)=>({op,key:snapshot.key,id:action.id,
    nation:action.nation,interrupt:action.interrupt,
    ...(action.fleet?{fleet:action.fleet}:{})});

export async function fleetOrders(engine,snapshot,units){
    const menu=await engine.request({op:"fleet",key:snapshot.key,fleet:units});
    return menu.map(a=>({...a,fleet:units}));
}

// Resolve again after every step. A second aircraft can join a battle
// just begun by the first. No action from another seat can be substituted.
export async function resolveMove(engine,position,expected,units,seats,seat){
    const {snapshot,actions}=position;
    let menu=actions;
    if(expected.kind==="naval_route"){
        const available=new Set(actions.filter(a=>a.kind==="naval_start_move" && !a.interrupt &&
            seatFor(snapshot,a,seats)===seat).map(a=>a.params.unit));
        if(!units.every(id=>available.has(id)))return null;
        menu=await fleetOrders(engine,snapshot,units);
        const params={...expected.params,request:{...expected.params.request,units}};
        expected={...expected,params};
    }
    const current=matchMove(expected,menu);
    return current && seatFor(snapshot,current,seats)===seat?current:null;
}

export async function replayMoves(engine,save,history,seats){
    let position=await engine.request({op:"restore",save});
    for(const {action,units,from,to} of pendingMoves(history)){
        const current=await resolveMove(engine,position,action,units,seats,history.seat);
        const step=current && movement(position.snapshot,current);
        if(!step || step.from!==from || step.to!==to)throw new Error("Dependent movement");
        const next=await engine.request(commandFor(position.snapshot,current,"select"));
        if(!canEdit(position.snapshot,next,current))throw new Error("Changed decision");
        position=next;
    }
    return position;
}
