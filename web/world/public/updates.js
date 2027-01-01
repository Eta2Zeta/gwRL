import {power,pretty,what,zoneName,victoryLabel} from "./orders.js";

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

// One order can settle several requests, including rolls by other nations.
// Only remove dice actually shown by the battle board. A movement plan or
// an earlier engagement in the same reply may no longer have a board.
export function rollsSince(previous,view,shown=[]){
    if(!previous || view.revision<=previous.revision)return [];
    const covered=new Set(shown.map(v=>v.key));
    return view.recent.filter(row=>row.revision>previous.revision).reverse().flatMap(row=>
        row.events.filter((_,i)=>!covered.has(row.revision+"."+i)));
}

const rollNames={
    recruitment_roll:"Recruitment",influence_roll:"Influence",warlord_alignment:"Warlord alignment",
    world_diplomacy:"Diplomacy",world_anti_diplomacy:"Disrupt diplomacy",world_income:"Income",
    world_game_end:"Game end",world_force_strait:"Strait passage",world_coastal_fire:"Coastal artillery",
    naval_port_capture:"Ship capture",world_french_surrender:"French surrender",
    politics_surrender_queues:"Ships under construction",world_convoy:"Convoy raid",
    world_convoy_defense:"Convoy defense",world_interdiction:"Interdiction",
    world_interdict_escort:"Escort fire",naval_movement_slip:"Raider evasion",
    naval_raider_discovery:"Raider search",naval_shore_dispute:"Casualty dispute",
    naval_casualty_dispute:"Casualty dispute",land_casualty_dispute:"Casualty dispute",
    air_bomb_damage:"Bomb damage",air_interception_roll:"Interception",air_facility_aa:"Air defense",
    air_rocket_aa:"Rocket defense",naval_port_aa:"Port defense",naval_shore_roll:"Shore fire",
    land_combat_roll:"Land battle",naval_combat_roll:"Naval battle",
};
export const rollName=r=>r.technology?"Research":rollNames[r.purpose]||
    pretty(r.purpose.replace(/^world_/,"").split(":")[0]);

// Work only from the saved event. The position on screen may be many
// turns later, and a subject may even have changed sides or disappeared.
export function rollRows(meta,r){
    const k=r.purpose,nation=id=>power(meta,id),place=z=>zoneName(meta,z),name=nation(r.nation);
    const values=r.values||r.faces.map(f=>f.at(-1)),first=values[0];
    // Legacy income entries omit the die size. Both D6 and D12 occur.
    const sides=r.sides??(k==="world_convoy"||k==="air_bomb_damage"?6:
        k==="world_income" && !values.some(v=>v>6)?null:12);
    const dice=r.faces.map((faces,i)=>({faces,sides,value:values[i]}));
    const at=place(r.sea||r.zone),join=(...items)=>items.filter(Boolean).join(" · ");
    const low=n=>n===1?"1":n+" or less";
    const row=(title,target,result,success,group=dice)=>({title,target,result,success,dice:group});
    const each=project=>dice.map((die,i)=>({...project(die.value,i),dice:[die]}));
    const total=values.reduce((a,b)=>a+b,0);
    const subject=u=>u?.type?join(nation(u.owner),what(meta,u.type),place(u.zone)):"";
    if(r.technology){
        const ok=r.high?first>=r.threshold:first<=r.threshold;
        return [row(what(meta,r.technology),join("Stage "+r.stage,"Needed "+(r.high?r.threshold+"+":low(r.threshold))),
            ok?r.stage===4?"Complete":"Advanced":"No advance",ok)];
    }
    if(k==="recruitment_roll" && r.threshold!=null){
        const ok=first<=r.threshold;
        return [row(name,"Needed "+low(Math.min(12,r.threshold)),ok?"Recruitment successful":"No recruits",ok)];
    }
    if(k==="influence_roll" && r.threshold!=null){
        const ok=first!==12 && first<=r.threshold+r.spend;
        const needed=join("Needed "+low(Math.min(11,r.threshold+r.spend)),r.spend?r.spend+" IPP spent":"","12 favors the KMT");
        return [row(nation(r.target),needed,first===12?"Joins the KMT":ok?
            r.recipient?"Joins "+nation(r.recipient):"Influence successful":"No change",ok)];
    }
    if(k==="warlord_alignment" && r.warlord){
        const split=r.ccp_neighbor && r.dadao_neighbor?"1–5 CCP · 6–10 KMT · 11–12 Dadao":
            (r.ccp_neighbor?"1–6 CCP":"1–6 Dadao")+" · 7–12 KMT";
        return [row(nation(r.warlord),split,r.recipient?"Joins "+nation(r.recipient):"No change")];
    }
    if((k==="world_diplomacy" || k==="world_anti_diplomacy") && r.threshold!=null){
        const ok=first<=r.threshold;
        return [row(r.rival?nation(r.rival)+" in "+nation(r.target):nation(r.target),"Needed "+low(r.threshold),
            ok?"Stage "+r.stage+" → "+(r.rival?0:r.stage+1):"Stayed at stage "+r.stage,ok)];
    }
    if(k==="world_income"){
        const known=r.after!=null && r.before!=null;
        const amount=known?r.after-r.before:total;
        return [row(name,known?join("Production "+r.before+" → "+r.after+" IPP",
            r.after===r.ceiling?"At full production":""):"Income roll",
            known?"+"+amount+" IPP":total+" rolled")];
    }
    if(k==="world_game_end" && r.modified!=null){
        const end=r.modified<=r.threshold;
        return [row("Victory check",join("Needed "+low(r.threshold),r.lost_capitals?
            first+" − "+r.lost_capitals+" lost capital"+(r.lost_capitals===1?"":"s")+" = "+r.modified:""),
            end?victoryLabel(r.leader)||"Sudden death":"Play continues",end)];
    }
    if(k==="naval_port_capture"){
        const ok=first>=(r.threshold??10);
        return [row(subject(r.ship)||"Ship in port","Capture on 10 or more",
            ok?r.recipient?"Captured by "+nation(r.recipient):"Captured":"Destroyed",ok)];
    }
    if(r.subjects){
        return each((v,i)=>{
            const unit=r.subjects[i],to=r.recipients?.[i];
            const title=unit?.zones?unit.zones.map(place).join(", "):subject(unit)||"Ship "+(i+1);
            return row(title,unit?.project?"Under construction":unit?.zones?"Territories":"Fleet",
                to?nation(to):unit?.project?"Scrapped":"Destroyed");
        });
    }
    if(k==="world_coastal_fire" || k==="world_force_strait"){
        return each((v,i)=>{
            const target=r.threshold??3;
            return row(subject(r.targets?.[i])||"Ship "+(i+1),"Hit on "+low(target),v<=target?"Hit":"Miss",v<=target);
        });
    }
    if(r.raids && r.raids.length*2===dice.length){
        return r.raids.map((raid,i)=>{
            const a=values[2*i]+raid.attack,d=values[2*i+1]+raid.defense;
            return row(join(at,"Raid "+(i+1)),"Attack "+a+" vs defense "+d,
                a>d?"Up to "+(a-d)+" IPP":"No loss",a>d,
                dice.slice(i*2,i*2+2).map((die,j)=>({...die,label:j?"Defense +"+raid.defense:"Attack +"+raid.attack})));
        });
    }
    if(r.shots || r.interdiction){
        const shots=r.shots||r.interdiction;
        return each((v,i)=>{
            const shot=shots[i],hit=v<=shot.target;
            const label=r.shots?(shot.escort?"Escort":"Anti-submarine fire"):
                k==="world_interdiction"?nation(shot.nation||r.nation):"Escort";
            return row(join(label,at,pretty(r.shipment)),"Hit on "+low(shot.target),
                hit?k==="world_interdiction"?"Supply cut":"Hit":"Miss",hit);
        });
    }
    if(r.bonuses){
        const [a,b]=values.map((v,i)=>v+r.bonuses[i]);
        return [row(at||"Raider","Raider "+a+" vs pursuers "+b,
            a===b?"Tie · roll again":a<b?"Raider detected":k==="naval_movement_slip"?"Slipped past":"May evade",
            a===b?undefined:a>b,dice.map((die,i)=>({...die,label:(i?"Pursuit +":"Raider +")+r.bonuses[i]})))];
    }
    if(r.contestants){
        const top=Math.max(...values),tied=values.filter(v=>v===top).length>1;
        return each((v,i)=>row(nation(r.contestants[i]),"Highest roll chooses",v<top?"Lower roll":tied?"Tie":"Chooses",v===top&&!tied));
    }
    if(r.fire){
        return each((v,i)=>{
            const shot=r.fire[i],result=shotResult(shot,v);
            return row(join(nation(shot.nation||r.nation),what(meta,shot.type)||at),shot.threshold?
                "Hit on "+low(shot.threshold)+(shot.asw_sub_bonus?" · +"+shot.asw_sub_bonus+" vs submarines":""):
                "Morale check",result,scored(result));
        });
    }
    if(k==="air_bomb_damage")return [row(join(name,at),"Damage roll",total+" damage rolled")];
    return [row(join(name,at),"",values.length===1?"Rolled "+first:values.length+" dice rolled")];
}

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
        const search={};
        if(roll.purpose==="naval_raider_discovery" && roll.bonuses){
            const other=1-index,bonus=roll.bonuses[index],total=value+bonus;
            const opponent=roll.faces[other].at(-1)+roll.bonuses[other];
            search.bonusText=(index?"Pursuit":"Raider")+" +"+bonus;
            search.searchResult=total+" · "+(total===opponent?"Tie":total>opponent?
                index?"Detected":"May evade":"Lower total");
        }
        return {side,owner:shot?.nation || roll.contestants?.[index] || report.battle[side] || nation,
            type:shot?.type,threshold:shot?.threshold,bonus:shot?.asw_sub_bonus,faces,value,...search,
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
