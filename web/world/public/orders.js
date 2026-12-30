export const phases={production:"Production",combat_movement:"Combat movement",combat:"Combat",
    non_combat_movement:"Noncombat movement",place_units:"Place units"};
export const shortPhases=["Produce","Attack","Combat","Move","Place"];
export const hints={
    production:"Research, buy and plan construction in any order.",
    combat_movement:"Select a starting zone to see attacks and routes.",
    combat:"Choose a battle, then resolve its rolls and decisions.",
    non_combat_movement:"Relocate units, land aircraft and send fleets to port.",
    place_units:"Deploy finished pieces, deliver aid and recruit.",
};
export const dateLabel=value=>(value%100===1?"January":"July")+" "+Math.floor(value/100);
export const pretty=t=>String(t??"").replaceAll("_"," ").replace(/\b\w/g,c=>c.toUpperCase());
export const railName=id=>id==="separate"?"Australia":pretty(id);
export const power=(m,k)=>m.participants[k]?.name || (k?pretty(k):"Unoccupied");
export const zoneName=(m,k)=>m.zones[k]?.name ?? "";
export const what=(m,k)=>m.units[k]?.name||m.facilities[k]?.name||m.tech[k]?.name||pretty(k);

const words={
    economy_research:"Research",economy_finish_research:"Finish research",economy_purchase:"Purchase",
    economy_place:"Place",economy_advance:"Advance construction",economy_request_rail:"Request rail access",
    end_phase:"End phase",politics_declare_war:"Declare war on",politics_priority_declare:"Declare first",
    politics_priority_decline:"Pass priority",movement_route:"Move",world_annex:"Annex",
    world_offer_pact:"Offer pact",world_diplomacy:"Send a diplomat",world_accept_pact:"Accept pact",
    world_decline_pact:"Decline pact",world_break_pact:"Break pact",world_research:"Bonus research",
    world_call_to_arms:"Call to Arms",world_advance_technology:"Advance technology",world_place_award:"Place award",
    world_blitzkrieg:"Blitzkrieg",world_barbarossa:"Operation Barbarossa",world_scorch_rail:"Destroy railroad",
    world_scorch_facility:"Destroy facility",world_border_clash:"Border clash",
    land_muster_crew:"Defend ashore as militia",land_keep_crew:"Keep crew aboard",
    land_begin_battle:"Begin battle",land_progress_battle:"Continue battle",naval_start_move:"Assemble fleet",
    land_take_casualty:"Take casualty",air_start_patrol:"Begin air patrol",air_ground_attack:"Air attack",
    naval_fight_together:"Fight with the whole fleet",naval_screen_confirm:"Send screening force",
    naval_sub_decline:"Stay out and remain surfaced",naval_sub_protected:"Defend and refuse ordinary hits",
    naval_sub_unprotected:"Defend and accept ordinary hits",naval_pair_destroyer:"Pair destroyer with patrol aircraft",
    naval_decline_pair:"Keep destroyer unpaired",naval_carrier_land:"Land after carrier loss",
    naval_intercept_evacuation:"Attack evacuating ships",naval_keep_port_attack:"Continue port attack",
    naval_designate_raider:"Designate raider",naval_enter_port:"Enter port",naval_load:"Load transport",
    air_recall_mission:"Call off raid · target unavailable",
    air_fly:"Fly",air_land_noncombat:"Land",world_capital:"Move capital",economy_lease_declare:"Offer lend-lease",
    world_french_berth:"Move to port",world_french_sail:"Move to sea",world_french_stay:"Stay here",
    world_french_control:"Take control",world_french_board:"Evacuate aboard",world_french_withdraw:"Withdraw",
    world_enter_paris:"Occupy encircled Paris",world_return_capital:"Restore capital",
    world_try_game_end:"Roll for victory",world_defer_game_end:"Wait to roll",recruitment_roll:"Recruit",
    economy_lease_ship_payment:"Fund Vichy construction",economy_lease_repair:"Fund repairs",
    economy_lease_upgrade:"Lend militia upgrade",economy_lease_deliver:"Deliver lend-lease",
};
const types=["world","naval","air","economy","politics","land","movement"];
const removePrefix=k=>types.some(p=>k.startsWith(p+"_"))?k.slice(k.indexOf("_")+1):k;
export const verb=kind=>words[kind] || pretty(removePrefix(kind));
const tactics={ordinary:"By land",strategic_rail:"Strategic rail",strategic_river:"River",
    narrow_crossing:"Narrow crossing",blitz:"Blitz"};

function group(a,meta) {
    const k=a.kind;
    if(["world_request_rail","world_grant_rail","world_deny_rail","movement_factory_rail"].includes(k))return "Strategic rail";
    if(a.interrupt || k.includes("pact") || k.includes("diplom") || k.includes("politics_"))return "Diplomacy";
    if(k.includes("interdict")||k.includes("shipment")||k==="world_allow_delivery"||k==="world_supply_route")return "Supply";
    if(k==="world_red_aid")return "Lend-lease";
    if(k.includes("passage")||k==="world_special_sailing")return "Canals and straits";
    if(k.includes("convoy")||k.includes("raid_casualty")||k.startsWith("world_")&&k.includes("escort"))return "Convoys";
    if(k.includes("research")||k.includes("technology"))return "Research";
    if(k.startsWith("economy_lease"))return "Lend-lease";
    if(k.includes("recruit")||k.includes("influence"))return "Recruitment";
    if(k==="economy_purchase" || k==="economy_request_rail"){
        if(a.fromType)return "Upgrades";
        const u=meta.units[a.type];
        if(!u)return "Facilities";
        if(u.classes.includes("naval"))return "Ships";
        return u.classes.includes("aircraft")||u.classes.includes("rocket")?"Aircraft & rockets":"Land units";
    }
    if(k.includes("casualty")||k.includes("retreat")||k.includes("battle"))return "Combat";
    if(k.includes("place")||k.startsWith("economy"))return "Construction";
    if(k.startsWith("naval_"))return "Naval orders";
    if(k.startsWith("air_"))return "Air orders";
    if(k==="movement_route")return a.params.combat?"Attacks":tactics[a.params.mode]||"Movement";
    if(k.startsWith("world_"))return "National actions";
    return "Other orders";
}

function objectNames(meta,state,value) {
    if (Array.isArray(value)) return value.map(v=>objectNames(meta,state,v)).join(" → ");
    if (value && typeof value==="object")
        return Object.entries(value).map(([k,v])=>pretty(k)+" "+objectNames(meta,state,v)).join(", ");
    if(typeof value === "boolean")return value?"yes":"no";
    if(typeof value !== "string")return String(value);
    if(meta.zones[value])return meta.zones[value].name;
    if(meta.participants[value])return power(meta,value);
    const obj=state.units[value] || state.facilities[value] || state.construction[value];
    if(obj)return what(meta,obj.type)+(obj.zone?" in "+zoneName(meta,obj.zone):"");
    if (state.battles[value])return zoneName(meta,state.battles[value].zone);
    if (value.startsWith("setup_"))return pretty(value.split("_").slice(-3,-1).join("_"));
    if (value.startsWith("rail_land_"))return value.slice(5).split("__").map(z=>zoneName(meta,z)).join(" – ");
    return what(meta,value);
}

// The engine supplies stack only for pieces with the same history and flags.
// A quantity still requires identical orders, including the route and price.
export function stackKey(state,a) {
    if (!a.stack || a.interrupt || (state.prompt && state.prompt!=="naval_force_selection")) return null;
    const {unit,project,...params}=a.params;
    return JSON.stringify([a.nation,a.kind,a.stack,params,a.cost,
        unit && state.units[unit],project && state.construction[project]]);
}

export function quantityLimit(state,a,pieces) {
    if (!stackKey(state,a)) return 1;
    if(a.rail)for(const [id,cost] of Object.entries(a.rail))
        pieces=Math.min(pieces,Math.floor((state.remaining?.rail[id]??cost)/cost));
    if (a.kind==="economy_purchase") {
        const cost=a.cost?.[0];
        return cost>0?Math.max(1,Math.min(64,Math.floor(state.nations[a.nation].cash/cost))):1;
    }
    return Math.max(1,Math.min(64,pieces,a.capacity??64));
}

export function describe(meta,state,action) {
    const a=action,p=a.params,k=a.kind;
    const fmt=v=>objectNames(meta,state,v);
    const trace=p.path || p.request?.path;
    const path=Array.isArray(trace)?trace.filter(id=>meta.zones[id]):[];
    const subject=state.units[p.unit]||state.units[p.cargo]||state.units[p.transport];
    const fac=state.facilities[p.facility],project=state.construction[p.project];
    const type=a.type||p.type||subject?.type||project?.type;
    const battle=state.battles[p.battle||p.plan];
    const start=path[0]||subject?.zone||fac?.zone||project?.site;
    const end=path.at(-1)||p.zone||p.destination||p.sea||battle?.zone||p.target;
    const related=new Set([start,end,p.border,p.border2,fac?.zone,...path,...(Array.isArray(p.zones)?p.zones:[])].filter(id=>meta.zones[id]));
    for (const v of Object.values(p)) if (typeof v==="string") {
        const zone=state.units[v]?.zone||state.facilities[v]?.zone||state.battles[v]?.zone;
        if(zone) related.add(zone);
        if(meta.zones[v]) related.add(v);
    }
    let title=verb(k),detail=[],cost="",groupName=group(a,meta);
    if(battle?.cancelled && (k==="land_begin_battle"||k==="naval_begin_battle")){
        title="Stand down in "+fmt(battle.zone);
        detail.push("No enemy remains after France changed hands");
    }else if(k==="economy_purchase"||k==="economy_request_rail"){
        title=(a.fromType?what(meta,a.fromType)+" → ":"")+what(meta,type);
        if(k==="economy_request_rail")title="Request "+title;
        if(p.zone)detail.push([p.zone,p.border,p.border2].filter(Boolean).map(fmt).join(" ↔ "));
        if(p.price!=="printed")detail.push(pretty(p.price));
        if(a.cost) cost=a.cost.join(" / ")+" IPP";
    }else if(k==="economy_research"||k==="world_research"){
        title=what(meta,p.technology);
        const level=state.nations[a.nation]?.technology[p.technology]||0;
        const target=meta.tech[p.technology]?.thresholds[level];
        detail.push((fac?zoneName(meta,fac.zone):"Bonus roll")+" · stage "+(level+1));
        if(target)cost=(state.highResearch?"≥ ":"≤ ")+target+" / 12";
    }else if(["air_choose_casualty","land_take_casualty","naval_take_casualty","naval_shore_casualty","world_raid_casualty"].includes(k)){
        const damaged=subject?.hitsLeft>1;
        title=(damaged?"Damage ":p.targeted?"Target ":"Lose ")+what(meta,type);
        if(subject)detail.push(power(meta,subject.owner));
        if(battle)detail.push(fmt(battle.zone));
        if(damaged)detail.push(subject.hitsLeft-1+" hit"+(subject.hitsLeft===2?"":"s")+" left");
        else if(subject?.cargo?.length)detail.push("Carrying "+subject.cargo.map(fmt).join(", "));
        if(p.targeted)detail.push("Target selection");
    }else if(k==="world_diplomacy" || k==="world_anti_diplomacy" || k==="world_recall_diplomat"){
        const rival=p.rival || a.nation;
        const stage=state.world["diplomacy:"+rival+":"+p.target]||0;
        if(k==="world_diplomacy") {
            title="Diplomacy with "+fmt(p.target);
            detail.push("Stage "+stage+" → "+(stage+1),stage?"Bonus income":"Access and supply");
        } else {
            title=k==="world_recall_diplomat"?"Recall from "+fmt(p.target):"Disrupt "+fmt(rival)+" in "+fmt(p.target);
            detail.push("Stage "+stage+" → 0");
            if(p.rival)detail.push("Improved Logistics");
        }
        if(k!=="world_recall_diplomat")cost="≤ 2 / 12";
    }else if(k==="world_vichy_income"){
        title="Allocate Vichy income to "+fmt(p.recipient);
        detail.push("Currently goes to "+fmt(state.world.german_vichy_income?"germany":"vichy"));
    }else if(k==="world_propose_overlord"){
        title="Operation Overlord · "+fmt(p.zone);
        detail.push("Invite the British Commonwealth to a joint landing");
    }else if(k==="world_join_overlord"||k==="world_keep_reserve"){
        title=(k==="world_join_overlord"?"Commit ":"Withdraw ")+fmt(p.unit);
        detail.push(fmt(p.zone),p.committed+" units selected");
    }else if(k==="world_approve_overlord"||k==="world_decline_overlord"){
        title=k==="world_approve_overlord"?"Approve Operation Overlord":"Decline Operation Overlord";
        detail.push(fmt(p.zone));
        if(p.count)detail.push("USA may use the "+p.count+" selected units for this landing");
    }else if(k.includes("kamikaze")){
        title=k==="world_kamikaze"?"Assign kamikaze to "+fmt(p.sea):
            !p.count?"Decline kamikaze defense":"Defend with "+p.count+" kamikaze";
        detail.push((k==="world_kamikaze"?p.count+" assigned here · ":fmt(p.sea)+" · ")+
            state.kamikaze.remaining+" available");
        if(p.count)cost="≤ 7 / 12";
    }else if(p.proposed){
        const proposed=state.units[p.proposed];
        title=k.includes("dispute")?"Dispute casualty":"Accept casualty";
        detail.push(power(meta,proposed?.owner)+" · "+fmt(p.proposed));
    }else if(k==="world_form_condor"){
        title="Form Condor Legion";
        detail.push(fmt(p.unit),"Set aside for Spain · one extra Republican recruitment roll");
    }else if(k==="world_form_dak"||k==="world_replace_dak"){
        title=(k==="world_form_dak"?"Form Afrika Korps":"Replace Afrika Korps loss")+" · "+what(meta,type);
        detail.push(fmt(p.unit),"Set aside for transfer");
    }else if(k==="world_send_expedition"||k==="world_recall_expedition"){
        const which=p.corps==="dak"?"Afrika Korps":"Condor Legion";
        title=(k==="world_send_expedition"?"Send ":"Recall ")+which+" · "+what(meta,type);
        detail.push(fmt(p.zone));
        if(path.length)detail.push(fmt(path));
    }else if(k==="world_blitzkrieg"){
        detail.push("Second sequence for German land and air units. Save strategic rail for that sequence.");
    }else if(k==="world_barbarossa"){
        detail.push("Germany +1 attack and USSR −1 defense. The Soviet reply is limited to one German land zone.");
    }else if(k==="world_border_clash"){
        title="Clash at "+fmt(p.zone);
        detail.push(fmt(p.unit),"One round · no capture or declaration");
    }else if(k==="world_scorch_facility"||k==="world_scorch_rail"){
        title="Scorched Earth · "+(p.facility?fmt(p.facility):fmt(path));
        detail.push("Destroy permanently");
    }else if(k==="world_red_aid"){
        title="International Red Aid · "+fmt(p.zone);
        detail.push("Militia upgrade · "+fmt(path));
    }else if(k==="world_interdict"||k==="world_allow_delivery"){
        title=k==="world_interdict"?"Interdict with "+what(meta,type):"Pass on further attacks";
        detail.push(fmt(p.sea),power(meta,p.sender)+" · "+pretty(p.shipment));
        if(p.recipient)detail.push("To "+fmt(p.recipient));
        if(p.target_roll)cost="≤ "+p.target_roll+" / 12";
    }else if(k==="world_supply_route"){
        title="Via "+p.risk.map(fmt).join(" and ");
        detail.push(pretty(p.shipment),fmt(path));
    }else if(k==="world_include_in_shipment"){
        title="Add "+what(meta,project?.type)+" to shipment";
        detail.push(fmt(p.zone),String(p.count)+" already selected");
    }else if(k.startsWith("naval_entry_") && battle){
        const guest=k==="naval_entry_neutral" || k==="naval_entry_defender_declare";
        const target=power(meta,guest?battle.attacker:battle.entry_nation);
        title=k==="naval_entry_peaceful"?"Enter peacefully":k==="naval_entry_neutral"?"Remain neutral":"Declare war on "+target;
        detail.push(fmt(battle.entry_zone),guest?"Incoming fleet from "+target:"Encounter with "+target);
        if(battle.entry_zone)related.add(battle.entry_zone);
    }else if(k==="naval_reaction_engage" || k==="naval_reaction_decline"){
        title=k==="naval_reaction_engage"?"Fight one round":"Let the fleet pass";
        if(battle)detail.push(fmt(battle.zone),battle.reaction_context==="movement_map"?"Air patrol":"Submarines",
            ...(battle.reaction_units||[]).map(id=>what(meta,state.units[id]?.type)));
    }else if(k==="naval_screen_continue_route" || k==="naval_screen_stop_route"){
        title=k==="naval_screen_continue_route"?"Continue sailing":"Stop here";
        if(battle)detail.push(battle.path?fmt(battle.path):fmt(battle.zone));
    }else if((k==="air_defend" || k==="air_ground") && subject?.aboard){
        title=(k==="air_defend"?"Launch ":"Keep ")+what(meta,type)+(k==="air_ground"?" aboard":"");
        detail.push(fmt(subject.aboard),k==="air_ground"?"Lose the plane on defeat. If the carrier sinks and your side survives, land within one move.":"Join the defense");
    }else if(k==="world_transfer_minor"||k==="world_french_control"){
        title="Give "+fmt(p.recipient)+" control of "+fmt(p.minor);
        detail.push("After "+power(meta,a.nation)+" surrenders");
    }else if(k==="world_place_award"){
        title="Place "+(p.count>1?p.count+" × ":"")+what(meta,p.type)+" in "+fmt(p.zone);
        detail.push(p.objective,p.annual?"Per turn":"Once per game");
        if(p.border)detail.push("Facing "+fmt(p.border));
    }else if(k==="world_dispatch_shipment"){
        title="Send "+p.count+(p.count===1?" unit":" units");
        detail.push(fmt(p.facility));
    }else if(k==="world_special_sailing"){
        title=pretty(p.passage.replace(/^route_/,""))+" · "+fmt(end);
        detail.push(fmt(p.unit),"Uses all movement");
    }else if(k==="world_coastal_fire"){
        title="Fire on "+fmt(p.unit);
        detail.push(fmt(p.facility),p.shots_left+" shots left");
        cost="≤ 3 / 12";
    }else if(k==="naval_route"){
        const {units,strategic,destination_facility}=p.request;
        const mixed=new Set(units.map(id=>state.units[id]?.owner)).size>1;
        const fleet=units.map(id=>{
            const u=state.units[id];
            return (mixed?power(meta,u?.owner)+" ":"")+what(meta,u?.type);
        }).join(", ");
        title=(strategic?"Strategic move":"Sail")+" to "+fmt(end);
        detail.push(fleet,fmt(path));
        if(destination_facility)detail.push(fmt(destination_facility));
    }else if(k==="world_convoy_raid"){
        title="Raid with "+what(meta,type)+" · "+fmt(p.sea);
        detail.push(p.lines.map(id=>pretty(id.replace(/^convoy_/,""))).join(" + "));
    }else if(k==="world_allocate_convoy_loss"){
        title="Charge "+p.loss+" IPP to "+pretty(p.line.replace(/^convoy_/,""));
        detail.push(fmt(p.sea)+" · "+p.remaining+" IPP to allocate");
    }else if(k==="world_request_rail"){
        title="Request rail access from "+fmt(p.holder);
        detail.push("For strategic movement through aligned territory this turn");
    }else if(k==="world_grant_rail" || k==="world_deny_rail"){
        title=(k==="world_grant_rail"?"Allow ":"Decline ")+fmt(p.requester)+" rail access";
        detail.push("Use of "+fmt(a.nation)+" territory for strategic movement this turn");
    }else if(k==="movement_factory_rail"){
        title="Move "+what(meta,fac?.type)+" to "+fmt(end);
        detail.push(fmt(path));
    }else if(k==="movement_route"){
        title=what(meta,type)+" → "+fmt(end);
        detail.push((tactics[p.mode]||"Move")+" from "+fmt(start));
        if(path.length>2)detail.push("via "+fmt(path.slice(1,-1)));
        if(p.towed)detail.push("Towing "+fmt(p.towed));
    }else if(k==="economy_place" && project && !p.target){
        title="Place "+what(meta,project.type)+" in "+fmt(p.zone);
        if(fac)detail.push(fmt(p.facility));
        if(a.capacity!=null)detail.push(a.capacity+" production slot"+(a.capacity===1?"":"s")+" left");
    }else if(k==="naval_force_add" || k==="naval_force_remove"){
        title=(k==="naval_force_add"?"Add ":"Remove ")+what(meta,type);
        detail.push(power(meta,subject.owner),fmt(start),"Move "+subject.move);
        if(subject.cargo?.length)detail.push("Carrying "+subject.cargo.map(fmt).join(", "));
    }else if(k==="economy_advance"){
        if(project){title="Advance "+what(meta,project.type);detail.push("Step "+project.position+" → "+(project.position-1));cost=project.remaining[0]+" IPP";}
    }else if(k==="world_annex"){
        title="Annex "+fmt(p.zone);detail.push(fmt(p.unit));
    }else if(k==="politics_declare_war"){
        title+=" "+fmt(p.target);
    }else{
        if(type)title+=" · "+what(meta,type);
        if (subject && a.nation!==subject.owner)detail.push(power(meta,subject.owner));
        if(p.plan && battle?.zone)detail.push(fmt(battle.zone));
        if(path.length)detail.push(fmt(path));
        else if(start)detail.push(fmt(start));
        for (const [key,v]of Object.entries(p)){
            if(key==="type"||key==="path"||v==null||v==="")continue;
            if (key==="unit" && subject===state.units[p.unit] && subject) continue;
            if (key==="project" && project) continue;
            if (key==="facility" && fac && !path.length && !subject) {
                detail.push(what(meta,fac.type));continue;
            }
            if (key==="battle" && !battle)continue;
            if(["row","port_order","selected","declined","plan"].includes(key))continue;
            const val=fmt(v);
            if(!val || detail.includes(val))continue;
            detail.push(["zone","target","destination","technology","treaty","beneficiary","battle","recipient","sea","objective"].includes(key)?val:pretty(key)+" "+val);
        }
    }
    if (k==="economy_lease_upgrade")cost="2 IPP";
    if (k==="economy_lease_repair")cost=(state.facilities[p.target]?.damage??state.land[p.target]?.damage??"?")+" IPP";
    if (p.spend!=null)cost=p.spend+" IPP";
    if(a.rail)detail.push(Object.entries(a.rail).map(([id,cost])=>railName(id)+" · uses "+cost+
        " of "+(state.remaining?.rail[id]??cost)+" remaining").join(", "));
    const label=power(meta,a.nation);
    const route=path.length?path:[start,p.zone,p.border,end].filter((z,i,arr)=>meta.zones[z]&&arr.indexOf(z)===i);
    const note=[...new Set(detail)].join(" · ");
    return {action:a,title,note,cost,group:groupName,label,route,start,end,related,type,
        query:[title,note,label,groupName,...Array.from(related).map(fmt)].join(" ").toLowerCase()};
}

export function summarize(meta,state,entry){
    if(entry.caption)return entry.caption;
    const a=entry.action;
    const {label,title,note}=describe(meta,state,a);
    return label+" · "+(a.kind==="economy_purchase"?"Buy ":"")+title+(note?" · "+note:"");
}
