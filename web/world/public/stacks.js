// Movement, damage and transport state can give otherwise identical pieces
// different orders. The host and board must agree which pieces a drag covers.
export function stacksIn(snapshot,zone) {
    const groups=new Map();
    for(const [id,u] of Object.entries(snapshot.units)) {
        if(zone && u.zone!==zone)continue;
        const key=JSON.stringify([u.zone,u.owner,u.type,u.move,u.attack,u.defense,u.damage,u.port,u.aboard,
            u.skeleton,u.escort,u.raider,u.patrol,u.submerged,u.commitments,u.cargo,
            !!snapshot.world["overlord_unit:"+id],!!snapshot.world["raid_order:"+id],
            !!snapshot.world["landing_due:"+id]]);
        if(!groups.has(key))groups.set(key,{u,ids:[]});
        groups.get(key).ids.push(id);
    }
    for(const {ids} of groups.values())ids.sort();
    return groups;
}

export const stackOrder=(a,b)=>a.ids[0]<b.ids[0]?-1:a.ids[0]>b.ids[0]?1:0;

export function stackPoint(stack,layout) {
    for(const id of stack.ids)if(Object.hasOwn(layout.points,id))return layout.points[id];
    return null;
}

// A piece may remain in its slot through a new turn or a change in movement
// allowance. It must lose the slot on departure, even if it later returns.
export function afterOrder(layout,before,next) {
    const pinned=Object.keys(layout.points);
    if(!pinned.length)return layout;
    const kept={},points={};
    for(const id of pinned){
        const old=before.units[id],now=next.units[id];
        if(now && old && now.zone===old.zone && now.owner===old.owner && now.aboard===old.aboard && now.port===old.port)
            kept[id]=layout.points[id];
    }
    // A merge keeps one point and frees the other. After a split only the
    // first remaining stack may retain the spot. Never reserve a hidden slot.
    const taken=new Set();
    for(const stack of Array.from(stacksIn(next).values()).sort(stackOrder)){
        const point=stackPoint(stack,{points:kept});
        if(!point)continue;
        const slot=stack.u.zone+"|"+point.join(",");
        if(taken.has(slot))continue;
        taken.add(slot);
        // Keep the point on the pieces that contributed it. An arriving unit
        // has no preference if it leaves this group again next phase.
        for(const id of stack.ids)if(kept[id] && kept[id][0]===point[0] && kept[id][1]===point[1])
            points[id]=kept[id];
    }
    const same=pinned.length===Object.keys(points).length && pinned.every(id=>layout.points[id]===points[id]);
    return same?layout:{version:layout.version+1,points};
}
