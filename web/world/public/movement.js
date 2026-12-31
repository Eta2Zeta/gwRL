// An entry always comes from a legal order. Never infer reach from a
// unit's movement value, map distance or its controlling major power.
export const movementPhase=s=>s.phase==="combat_movement" || s.phase==="non_combat_movement";
const travel=new Set(["movement_route","air_fly","air_land_noncombat","air_support","air_ground_attack",
    "air_assault","air_bomb","air_start_patrol","air_end_patrol","naval_air_attack","naval_port_attack",
    "naval_declare_assault","naval_unload","naval_load","naval_enter_port","world_special_sailing",
    "naval_route"]);
const isFlightAttack=a=>a.kind==="air_ground_attack" || a.kind==="air_support";
const unitIds=p=>p.request?.units||[p.cargo||p.unit,...(p.towed?[p.towed]:[])];

export function movement(s,a){
    if(!travel.has(a.kind) || a.interrupt)return null;
    const p=a.params;
    const units=unitIds(p);
    const from=s.units[units[0]]?.zone;
    const path=p.path||p.request?.path;
    let to=path?.at(-1)||p.zone||s.units[p.destination]?.zone||p.destination||p.sea;
    if(a.kind==="naval_load")to=s.units[p.transport]?.zone;
    if(a.kind==="naval_enter_port")to=s.facilities[p.facility]?.zone;
    if(!from || !to || from===to)return null;
    return {from,to,units};
}

// Attack orders become support orders as soon as the first attacker
// starts the battle. Numbered battle and fleet IDs can also change when
// a different, earlier move is withdrawn. Keep every other term exact.
export function matchMove(expected,actions){
    const {kind,params,nation}=expected;
    const flight=isFlightAttack(expected);
    const terms=a=>{
        const {battle,plan,...rest}=a.params;
        return JSON.stringify(rest);
    };
    const key=terms(expected);
    const matches=actions.filter(a=>!a.interrupt && a.nation===nation &&
        (a.kind===kind || (flight && isFlightAttack(a))) && terms(a)===key);
    return matches.find(a=>a.kind===kind && a.params.battle===params.battle && a.params.plan===params.plan)
        || (matches.length===1 ? matches[0] : null);
}

export function targetsFor(s,offers){
    const byUnit=new Map();
    for(const a of offers){
        const m=movement(s,a);
        if(!m)continue;
        for(const id of m.units){
            if(!byUnit.has(id))byUnit.set(id,new Map());
            const targets=byUnit.get(id);
            if(!targets.has(m.to))targets.set(m.to,[]);
            targets.get(m.to).push(a);
        }
    }
    return byUnit;
}

function included(a,picked){
    const {unit,towed}=a.params;
    return !towed || picked.has(unit) && picked.has(towed);
}

export function reachable(byUnit,ids){
    const counts=new Map(),picked=new Set(ids);
    for(const id of ids){
        for(const [zone,options] of byUnit.get(id)||[]){
            if(options.some(a=>included(a,picked)))
                counts.set(zone,(counts.get(zone)||0)+1);
        }
    }
    return counts;
}

// A direct attack takes precedence over a detour along the same mode.
// Different missions, ports and equally short approaches are explicit.
function preferred(actions){
    if(actions.length<2)return actions;
    const [first]=actions;
    if(actions.every(a=>a.kind==="movement_route" && a.params.mode===first.params.mode && !a.params.towed)){
        const direct=actions.filter(a=>a.params.path.length===2);
        if(direct.length===1)return direct;
    }
    if(actions.every(a=>a.kind==="naval_route" && !a.params.request.strategic)){
        const direct=actions.filter(a=>a.params.request.path.length===2);
        if(direct.length===1)return direct;
    }
    return actions;
}

export function moveChoices(s,byUnit,ids,zone){
    const picked=new Set(ids),groups=new Map();
    for(const id of picked){
        const actions=byUnit.get(id)?.get(zone)||[];
        // Towing a gun requires both pieces. Never pull along an unselected gun.
        const eligible=actions.filter(a=>included(a,picked));
        const simple=eligible.filter(a=>!a.params.towed);
        const options=preferred(simple.length?simple:eligible);
        if(!options.length)continue;
        const u=s.units[id];
        const key=JSON.stringify([u.owner,u.zone,u.type,options.map(a=>{
            const {unit,cargo,plan,...rest}=a.params;
            return [a.kind,rest];
        })]);
        if(!groups.has(key))groups.set(key,{ids:[],options,orders:[],choice:0});
        const group=groups.get(key);
        group.ids.push(id);group.orders.push(options);
    }
    return [...groups.values()];
}

export function selectedMoves(groups){
    const orders=[],taken=new Set();
    const candidates=groups.flatMap(g=>g.orders.map(opts=>opts[g.choice])).filter(Boolean);
    // A towed unit or an amphibious passenger must not be sent twice.
    const rank=a=>a.params.towed?0:a.kind==="movement_route"?1:isFlightAttack(a)?3:2;
    for(const a of candidates.sort((a,b)=>rank(a)-rank(b))){
        const ids=unitIds(a.params);
        if(ids.some(id=>taken.has(id)))continue;
        ids.forEach(id=>taken.add(id));
        orders.push(a);
    }
    return orders;
}
