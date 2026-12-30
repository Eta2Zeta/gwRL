import { dateLabel, power, pretty, victoryLabel, what, zoneName } from "./public/orders.js";

// Compare public positions. One order can trigger several effects after rolls,
// including diplomacy, surrender or an automatic award in a different theatre.
export function outcomes(meta,before,after) {
    const changes=[];
    let highlight=false;
    const report=(text,zone,major=false)=>{
        changes.push(zone?{text,zone}:{text});
        highlight ||= major;
    };
    const nation=id=>power(meta,id);
    const delta=(from,to)=>from+" → "+to;
    const area=id=>zoneName(meta,id);
    if(after.terminal)report(victoryLabel(after.score.winner),null,true);
    else if(before.turn!==after.turn || before.date!==after.date)
        report(dateLabel(after.date)+" · "+nation(after.turn)+" begins its turn",null,true);
    if(after.score.sudden_death && !before.score.sudden_death)report("Sudden death begins",null,true);
    if(!before.world?.liberated_france && after.world?.liberated_france)
        report("Paris liberated · France returns to play","land_fra_paris",true);
    if(before.truce!==after.truce)report("Chinese truce "+(after.truce?"begins":"ends"),null,true);
    for(const [key,label] of [["calls_tech","Call to Arms"],["winter_tech","Winter War"]]){
        const pending="waiting:"+key;
        if(!before.world?.[pending] && after.world?.[pending]){
            const count=after.world[key];
            report(label+" · "+count+" advance"+(count===1?"":"s")+" held for July 1939",null,true);
        }
    }
    for (const [id,n] of Object.entries(after.nations)) {
        const was=before.nations[id];
        if (!was)continue;
        const title=nation(id);
        if(n.eliminated && !was.eliminated)report(title+" is eliminated",null,true);
        if(n.surrendered!==was.surrendered && (n.surrendered || id!=="france"))
            report(title+(n.surrendered?" surrenders":" returns to play"),null,true);
        if(n.power!==was.power)report(title+" · "+pretty(n.power),null,true);
        if(n.side!==was.side)report(title+(n.side?" joins "+pretty(n.side):" leaves "+pretty(was.side)),null,true);
        if(!n.eliminated && n.controller!==was.controller)report(title+" · "+(n.controller?"controlled by "+nation(n.controller):"control released"),null,true);
        if(n.capital && n.capital!==was.capital)report(title+" moves its capital to "+area(n.capital),n.capital,true);
        // Each belligerent lists the other. Show each pair once.
        for(const other of n.enemies)
            if(id<other && !was.enemies.includes(other))
                report(title+" and "+nation(other)+" are at war",null,true);
        for(const other of was.enemies)
            if(id<other && !n.enemies.includes(other))
                report("War ends between "+title+" and "+nation(other),null,true);
    }
    for (const [id,land] of Object.entries(after.land)) {
        const old=before.land[id];
        if(land.owner!==old.owner)
            report(area(id)+" · "+delta(nation(old.owner),nation(land.owner)),id,true);
        if(land.destroyed!==old.destroyed)report(area(id)+(land.destroyed?" destroyed":" restored"),id,true);
        else if(land.damage!==old.damage)report(area(id)+" damage "+delta(old.damage||0,land.damage||0),id);
    }
    for(const [side,total] of Object.entries(after.score.totals)) {
        const old=before.score.totals[side];
        if(old!==total)report(pretty(side)+" score "+delta(old,total),null,true);
    }
    for(const obj of after.score.objectives){
        const old=before.score.objectives.find(o=>o.nation===obj.nation && o.title===obj.title);
        if(old && old.points!==obj.points)
            report(nation(obj.nation)+" · "+obj.title+" "+delta(old.points,obj.points)+" VP",null,true);
    }
    for (const [id,n] of Object.entries(after.nations)){
        const old=before.nations[id];
        if(!old || n.cash==null)continue;
        const rows=[];
        if(n.income!==old.income)rows.push("income "+delta(old.income,n.income));
        if(n.cash!==old.cash)rows.push("treasury "+delta(old.cash??0,n.cash));
        if(rows.length)report(nation(id)+" · "+rows.join(", ")+" IPP");
        for (const [key,stage] of Object.entries(n.technology))
            if(stage && stage!==old.technology[key])
                report(nation(id)+" · "+what(meta,key)+(stage===4?" complete":" stage "+stage),null,stage===4);
    }
    const prior=before.railroads||{},current=after.railroads||{};
    for(const id in prior) {
        const [a,b]=Object.keys(prior[id]);
        const title="Rail · "+area(a)+" – "+area(b);
        if(!current[id])report(title+" destroyed",a);
        else for(const z of [a,b])if(prior[id][z]!==current[id][z])
            report(title+" · "+area(z)+" damage "+delta(prior[id][z],current[id][z]),z);
    }
    for(const id in current)if(!prior[id]){
        const [a,b]=Object.keys(current[id]);
        report("Rail · "+area(a)+" – "+area(b)+" built",a);
    }
    const pieces=new Map();
    const note=(piece,action)=>{
        const {zone,owner,type}=piece;
        const line=(owner?nation(owner)+" · ":"")+what(meta,type)+" "+action+" · "+area(zone);
        const key=zone+" "+line;
        if(!pieces.has(key))pieces.set(key,{line,zone,count:0});
        pieces.get(key).count++;
    };
    for(const field of ["units","facilities"]){
        const current=after[field],prior=before[field];
        for(const id in prior){
            const p=prior[id],n=current[id];
            if(!n)note(p,"removed");
            else if(n.owner!==p.owner)note(n,"from "+nation(p.owner));
            else if(n.type!==p.type)note(n,"replaced "+what(meta,p.type));
            else if((p.damage||0)!==(n.damage||0))note(n,"damage "+delta(p.damage||0,n.damage||0));
        }
        for(const id in current)if(!prior[id])note(current[id],"added");
    }
    for(const {count,line,zone} of pieces.values())report((count>1?count+" × ":"")+line,zone);
    return {changes,highlight};
}
