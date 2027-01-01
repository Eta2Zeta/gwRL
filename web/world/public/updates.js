// Most zones, pieces and projects are identical across orders. Replace
// changed rows in full so removing a flag also removes it on the client.
const collections=new Set(["units","facilities","railroads","nations","land","construction","battles","world"]);
const different=(a,b)=>JSON.stringify(a)!==JSON.stringify(b);

export function changes(before,after) {
    const rows={},fields={};
    const removed=Object.keys(before).filter(k=>!Object.hasOwn(after,k));
    for(const [k,value] of Object.entries(after)){
        if(!collections.has(k)){
            if(different(before[k],value))fields[k]=value;
            continue;
        }
        const old=before[k];
        const deleted=Object.keys(old).filter(id=>!Object.hasOwn(value,id));
        const changed=Object.entries(value).filter(([id,v])=>different(old[id],v));
        if(changed.length || deleted.length)rows[k]={deleted,changed};
    }
    return {fields,removed,rows};
}

// A full reply also covers reconnects, skipped orders and host restarts.
export function applyUpdate(previous,message){
    if(message.snapshot)return message;
    const {base,patch,recent,...view}=message;
    if(!previous || previous.seat!==view.seat || previous.room!==view.room ||
        previous.revision!==base.revision || previous.snapshot.key!==base.key)return null;
    const snapshot={...previous.snapshot,...patch.fields};
    for(const key of patch.removed)delete snapshot[key];
    for(const [key,{deleted,changed}] of Object.entries(patch.rows)){
        const rows={...snapshot[key],...Object.fromEntries(changed)};
        for(const id of deleted)delete rows[id];
        snapshot[key]=rows;
    }
    return {...view,config:previous.config,snapshot,recent:[...recent,...previous.recent].slice(0,65)};
}

// Several combat decisions may settle in one reply. A removed piece can
// still have fired, and the last decision can remove the battle itself.
const declared=new Set(["awaiting_combat_rules","naval_declared","air_declared","amphibious_declared"]);
export function combatIn(snapshot,recent=[]){
    const {battles,decisionBattle}=snapshot;
    const pending=battles[decisionBattle];
    if(pending)return pending.plan?null:decisionBattle;
    // A naval battle may run while a land battle awaits post-capture
    // decisions. Key order is unrelated to the order in which they fought.
    const active=id=>battles[id] && !battles[id].plan && !declared.has(battles[id].stage);
    for(const row of recent)if(active(row.action.params.battle))return row.action.params.battle;
    return Object.keys(battles).find(active);
}

// Keep only the public information that a later snapshot cannot supply.
// This goes in the same journal row as the order, even for automatic steps.
export function combatChanges(before,after,action,events){
    const roll=events.find(r=>r.battle);
    const id=roll?.battle || action.params.battle || before.decisionBattle;
    const b=before.battles[id] || rolledBattle(roll,before);
    if(!b || b.plan || (declared.has(b.stage) && !after.battles[id] && !events.length))return;
    const current=after.battles[id],report={battle:b,forces:new Map()};
    includeForces(report,b,before);
    includeReaction(report,before,action);
    const removed=[];
    for(const [key,{unit,side}] of report.forces){
        if(after.units[key])continue;
        const {owner,type,attack,defense}=unit;
        removed.push({key,side,owner,type,attack,defense});
    }
    if(removed.length || !current){
        const row={id,zone:b.zone,round:current?.round||b.round||1};
        if(removed.length)row.removed=removed;
        if(!current && b.result)row.result=b.result;
        return row;
    }
}

function rolledBattle(roll,snapshot){
    if(!roll)return;
    // Older hosts only recorded the interrupted movement and the shots.
    const move=snapshot?.battles[snapshot.decisionBattle];
    const forces=roll.forces || (move?.plan && move.zone===roll.zone && {
        attacker:move.attacker,defender:snapshot.units[move.reaction_units?.[0]]?.owner,
        attackers:move.fleet||move.attackers,defenders:move.reaction_units||[],
    });
    if(forces)return {...forces,zone:roll.zone,round:roll.round,stage:roll.stage,
        raid:roll.purpose.startsWith("air_"),invasion:roll.purpose.startsWith("naval_shore")};
}

export function shotResult(shot,face){
    if(shot.low_morale && face>=10)return "Low morale";
    if(face<=shot.threshold)return "Hit";
    if(shot.asw_sub_bonus && face<=shot.threshold+shot.asw_sub_bonus){
        if(shot.submarine_target===undefined)return "Submarine only";
        if(shot.submarine_target)return "Submarine hit";
    }
    return "Miss";
}
export const scored=outcome=>outcome==="Hit" || outcome==="Submarine hit";

const sides=["attacker","defender"];
function includeForces(report,battle,snapshot){
    const dead=new Set([...(battle.pending_dead||[]),...(battle.naval_pending_dead||[]),
        ...(battle.air_pending_dead||[]),...(battle.airborne_return_fire||[])]);
    const withdrawn=new Set(battle.retreated_units||[]);
    const include=(id,side,status)=>{
        const unit=snapshot.units[id];
        if(!unit)return;
        if(dead.has(id))status="Pending loss";
        else if(withdrawn.has(id))status="Retreated";
        else if(battle.grounded?.[id])status="Grounded";
        else if(battle.naval_excluded?.[id])status="Out of combat";
        report.forces.set(id,{unit,side,status});
    };
    for(const id of battle.amphibious_waiting||[])include(id,"attacker","Aboard");
    for(const id of battle.waiting||[])include(id,"attacker","Waiting");
    for(const id of battle.bombarding||[])include(id,"attacker","Bombarding");
    for(const id of Object.keys(battle.grounded||{}))include(id,"defender","Grounded");
    for(const id of battle.air_pending_dead||[])include(id,sideOf(report,snapshot.units[id]?.owner),"Pending loss");
    if(battle.invasion){
        for(const id of battle.cargo||[]){
            const transport=snapshot.units[id]?.aboard;
            if(transport && snapshot.units[transport]?.zone===battle.sea){
                include(transport,"attacker","Transport");
                include(id,"attacker","Aboard");
            }
        }
        for(const [id,u] of Object.entries(snapshot.units)){
            if(u.zone===battle.zone && !u.aboard && u.owner===battle.defender)include(id,"defender","On shore");
        }
    }else for(const id of battle.attackers)include(id,"attacker","");
    for(const id of battle.defenders)include(id,"defender","");
}

// The engine can add an interceptor, resolve the entire raid and remove
// its battle in a single order. Preserve that plane for the recap.
function includeReaction(report,snapshot,action){
    if(!["air_intercept","air_scramble","naval_scramble"].includes(action.kind))return;
    const key=action.params.unit,unit=snapshot.units[key];
    if(unit && !report.forces.has(key))report.forces.set(key,{unit,side:"defender",status:""});
}

function sideOf(report,nation){
    if(!nation)return null;
    return sides.find(side=>report.battle[side]===nation) ||
        [...report.forces.values()].find(p=>p.unit.owner===nation)?.side;
}

// One request may roll for both sides. The request's nation can be the
// attacker even for a defender's die. Attribute each shot individually.
export function combatDice(report,roll){
    return roll.faces.map((faces,index)=>{
        const shot=roll.fire?.[index],value=roll.values?.[index]??faces.at(-1);
        const nation=shot?.nation || roll.contestants?.[index] || roll.nation;
        let side=shot?.side || sideOf(report,nation);
        if(roll.purpose==="naval_raider_discovery")side=index?"attacker":"defender";
        if(roll.purpose==="naval_port_aa")side="defender";
        const outcome=shot?shotResult(shot,value):"";
        return {side,owner:shot?.nation || roll.contestants?.[index] || report.battle[side] || nation,
            type:shot?.type,threshold:shot?.threshold,bonus:shot?.asw_sub_bonus,faces,value,
            sides:roll.sides || (roll.purpose==="air_bomb_damage"?6:12),outcome,hit:scored(outcome)};
    });
}

export function battleReport(prior,previous,view,preview){
    const {snapshot:state,revision,recent}=view;
    if(prior?.revision===revision && !preview)return prior;
    if(!preview && !previous && !Object.keys(state.battles).length)return null;
    const changes=recent.filter(e=>e.revision>(previous?.revision??revision)).reverse();
    const rolls=changes.flatMap(e=>e.events).filter(r=>r.battle);
    const last=changes.at(-1)?.action;
    const resolved=last?.params.battle;
    const ended=previous?.snapshot.battles[resolved];
    const id=preview || rolls.at(-1)?.battle || combatIn(state,recent) ||
        (ended && !ended.plan && !declared.has(ended.stage) && !state.battles[resolved]?resolved:null);
    const now=state.battles[id],before=previous?.snapshot.battles[id] ||
        rolledBattle(rolls.find(r=>r.battle===id),previous?.snapshot);
    let battle=now||before;
    if(!id || !battle || battle.plan)return null;
    const history=recent.filter(row=>row.combat?.id===id && row.combat.zone===battle.zone);
    if(!now){
        const result=history.find(row=>row.combat.result)?.combat.result || battle.result;
        const round=history[0]?.combat.round || rolls.findLast(r=>r.battle===id)?.round || battle.round;
        battle={...battle,result,round};
    }
    const keep=prior?.id===id;
    const report={id,revision,battle,ended:!now,preview:!!preview,forces:new Map(keep?prior.forces:[]),
        rounds:keep?prior.rounds:new Map(),newRolls:[],round:battle.round||1,changed:new Set()};
    if(before){
        includeForces(report,before,previous.snapshot);
        for(const row of changes)if(row.action.params.battle===id)includeReaction(report,previous.snapshot,row.action);
    }
    for(const r of rolls){
        if(r.battle!==id || !r.forces)continue;
        includeForces(report,r.forces,previous.snapshot);
    }
    if(now)includeForces(report,now,state);
    for(const row of history)for(const {key,side,...unit} of row.combat.removed||[])
        if(!state.units[key])report.forces.set(key,{side,unit,status:"Lost"});
    for(const [key,entry] of report.forces){
        const unit=state.units[key];
        if(!unit)report.forces.set(key,{...entry,status:"Lost"});
        else if(unit.zone!==entry.unit.zone || (unit.damage||0)!==(entry.unit.damage||0)){
            const left=unit.zone!==entry.unit.zone && unit.zone!==battle.zone;
            const status=left?(battle.raid || unit.aboard || changes.some(r=>r.action.kind==="air_land" &&
                r.action.params.unit===key)?"Returned":"Withdrew"):entry.status;
            report.forces.set(key,{...entry,unit,status});
        }
        const old=keep?prior.forces.get(key):null;
        if(old && (old.status!==report.forces.get(key).status || old.unit.damage!==unit?.damage))
            report.changed.add(key);
    }
    report.effects=recent.filter(row=>row.action.params.battle===id || row.events.some(r=>r.battle===id))
        .flatMap(row=>(row.changes||[]).filter(c=>c.zone===battle.zone).map(c=>c.text));
    // The host returns the journal newest first, including automatic steps.
    // Reconnection restores the recap without rolling old dice again.
    for(const row of [...recent].reverse())for(const [i,roll] of row.events.entries()){
        if(roll.battle!==id || roll.zone!==battle.zone)continue;
        const round=roll.round||1,key=row.revision+"."+i;
        if(!report.rounds.has(round))report.rounds.set(round,new Map());
        const entries=report.rounds.get(round);
        if(entries.has(key))continue;
        const volley={key,round,roll,dice:combatDice(report,roll),automatic:row.automatic};
        entries.set(key,volley);
        if(previous && row.revision>previous.revision)report.newRolls.push(volley);
    }
    return report;
}
