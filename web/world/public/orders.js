export const phases={production:"Production",combat_movement:"Combat movement",combat:"Combat",
    non_combat_movement:"Noncombat movement",place_units:"Place units"};
export const shortPhases=["Produce","Attack","Combat","Move","Place"];
export const hints={
    production:"Choose a category to research, buy or build.",
    combat_movement:"Select a starting zone to see attacks and routes.",
    combat:"Choose a battle, then resolve its rolls and decisions.",
    non_combat_movement:"Relocate units, land aircraft and send fleets to port.",
    place_units:"Deploy finished pieces, deliver aid and recruit.",
};
export const dateLabel=value=>(value%100===1?"January":"July")+" "+Math.floor(value/100);
export const pretty=t=>String(t??"").replaceAll("_"," ").replace(/\b\w/g,c=>c.toUpperCase());
export const victoryLabel=id=>({allies:"Allied victory",axis:"Axis victory",comintern:"Comintern victory"})[id];
export const railName=id=>id==="separate"?"Australia":pretty(id);
export const treatyName=id=>({molotov:"Molotov–Ribbentrop",nonaggression:"Japanese–Soviet non-aggression",
    moscow:"Moscow peace",truce:"Chinese truce"})[id] || pretty(id);
export const power=(m,k)=>m.participants[k]?.name || (k?pretty(k):"Unoccupied");
export const zoneName=(m,k)=>m.zones[k]?.name ?? "";
export const what=(m,k)=>m.units[k]?.name||m.facilities[k]?.name||m.tech[k]?.name||pretty(k);

// The same prompt covers an optional withdrawal and a mandatory one. Use
// the engine's decision, including for the player watching the other side.
export function landBattleNotice(meta,b,offers=[]){
    if(!b || b.plan || b.raid || b.invasion || b.attrition || b.clash || b.cancelled ||
        b.context==="port_attack" || b.zone.startsWith("sea_"))return null;
    const zone=meta.zones[b.zone],city=zone?.city??zone?.is_city;
    const round=b.round||1;
    // Hosts already running at the time of the UI update lack roundLimit
    // and forced_retreat. A missing menu alone never implies a retreat.
    const cold=[zone?.terrain].flat().some(t=>["ice","tundra","tundra/ice"].includes(t));
    const limit=b.roundLimit??(cold?1:city && !b.surprise?3:0);
    const offered=kind=>offers.some(o=>o.kind===kind && !o.interrupt);
    const reached=limit>0 && round>=limit;
    const retreatOnly=b.stage==="retreat" && !offered("land_continue_fighting") &&
        (offered("land_retreat_begin") || reached);
    const done=b.result==="forced_retreat";
    const forced=done || (b.forced_retreat??retreatOnly);
    const count="Round "+round+(limit?" of "+limit:"");
    if(forced && !reached){
        const reason=b.roundLimit!=null?"Neither side can fire in another round. Retreat is mandatory.":
            "The attackers must retreat. No further combat round is available.";
        return {count,city,forced,reason,source:b.roundLimit!=null?"Table ruling RCL-023":""};
    }
    if(b.result && !forced)return limit?{count,city}:null;
    if(limit===3){
        const reason=done?"The defenders held "+zone.name+" for all three rounds allowed this turn.":
            forced?zone.name+" is a city. The defenders held for three rounds, so the attackers must retreat.":
            "City combat lasts up to three rounds per turn. If defenders remain, the attackers must retreat.";
        return {count,city,forced,reason,source:"Rulebook §1.7.7, p. 13"};
    }
    if(limit===1){
        const reason="Tundra or ice limits combat to one round per turn."+(done?"":forced?
            " The attackers must retreat.":" If defenders remain, the attackers must retreat.");
        return {count,forced,reason,source:"Rulebook §1.7.5, p. 12"};
    }
    if(city && (b.surprise || (b.attacker==="japan" && b.roundLimit===0)))
        return {count,city,reason:"Japan’s Surprise Attack lifts the three-round city limit.",source:"Rulebook §1.7.7, p. 13"};
    return null;
}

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
    land_continue_fighting:"Fight another round",naval_continue_fighting:"Fight another round",
    land_retreat_begin:"Begin retreat",naval_retreat_begin:"Begin retreat",land_finish_blitz_pairing:"Finish blitz pairs",
    naval_begin_battle:"Begin naval battle",naval_progress_battle:"Continue naval battle",naval_finish_battle:"Finish naval battle",
    naval_engage_force:"Engage ships here",naval_cancel_move:"Cancel fleet move",naval_begin_assault:"Begin landing",
    naval_screen_add:"Add to screening force",naval_screen_remove:"Remove from screening force",
    naval_select_bombardment:"Add shore bombardment",naval_finish_shore_selection:"Finish shore selection",
    naval_air_attack:"Attack ships",naval_port_attack:"Attack ships in port",naval_roll_capture:"Roll for captured ship",
    air_intercept:"Intercept",air_decline_intercept:"Stay out of interception",air_scramble:"Scramble",
    air_decline_scramble:"Stay at base",air_ground:"Keep grounded",air_defend:"Join air defense",
    air_support:"Join attack",air_screen_continue:"Continue the screened flight",air_assault:"Airborne assault",
    air_escort:"Escort bombers",air_blitz:"Continue blitz",air_start_screening:"Begin air screening",
    world_escort:"Escort convoy",world_end_escort:"Leave escort duty",world_resolve_convoy:"Resolve raids",
    world_engage_escorts:"Include escorts in combat",world_ignore_escorts:"Let escorts pass",
    world_cancel_convoy_raid:"Cancel raid",world_hold_fire:"Hold fire",world_resistance:"Place resistance militia",
    world_continue_winter_war:"Continue the Winter War",world_moscow_treaty:"Sign peace with Finland",
    world_decline_technology:"Decline remaining technology advances",world_place_in_britain:"Place in Britain",
    truce_break:"Break the Chinese truce",truce_offer:"Offer a Chinese truce",truce_reject:"Reject truce",
    truce_decline_offer:"Continue the civil war",truce_accept:"Accept truce",
    naval_fight_together:"Fight with the whole fleet",naval_screen_confirm:"Send screening force",
    naval_sub_decline:"Stay out and remain surfaced",naval_sub_protected:"Defend and refuse ordinary hits",
    naval_sub_unprotected:"Defend and accept ordinary hits",naval_pair_destroyer:"Pair destroyer with patrol aircraft",
    naval_decline_pair:"Keep destroyer unpaired",naval_carrier_land:"Land after carrier loss",
    naval_intercept_evacuation:"Attack evacuating ships",naval_keep_port_attack:"Continue port attack",
    naval_designate_raider:"Designate raider",naval_enter_port:"Enter port",naval_load:"Load transport",
    air_recall_mission:"Call off raid · target unavailable",air_resume_bombing:"Resume raid",
    air_load:"Load aircraft",air_unload:"Unload aircraft",air_allied_load:"Embark on allied aircraft",
    air_allied_unload:"Leave allied aircraft",air_choose_rail_border:"Choose a railroad to bomb",
    air_end_patrol:"End air patrol",air_failed_landing:"Lose aircraft · no landing",
    naval_scramble:"Scramble from port",naval_decline_scramble:"Remain in port",
    naval_discover_raider:"Search for raider",naval_ignore_raider:"Ignore raider",
    naval_raider_slip:"Slip past patrol",naval_remove_raider:"End raider duty",
    naval_patrol_attack:"Attack on patrol",naval_raider_stay:"Stay and fight",
    naval_patrol_decline:"Stay on patrol",naval_patrol_engage:"Engage from patrol",
    land_select_surprise_zone:"Choose land surprise attack",naval_select_surprise_zone:"Choose naval surprise attack",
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

// Order the catalog by use, then by size within each family. Keep the
// actual legal choices from the engine, including alternate payment plans.
const facilityFamilies={
    "Factories":["minor_factory","medium_factory","major_factory"],
    "Defenses":["coastal_artillery","fortification"],
    "Bases":["airbase","seaplane_base","submarine_base"],
    "Ports and yards":["minor_port","major_port","minor_dockyard","major_dockyard","minor_shipyard","major_shipyard"],
    "Railroads":["railroad"],
};
const familyByType=new Map(Object.entries(facilityFamilies).flatMap(([name,types])=>types.map(type=>[type,name])));
const facilityTypes=[...familyByType.keys()];
export const facilityFamily=type=>familyByType.get(type)||"Other facilities";
export const productionGroups=["Research","Land units","Aircraft & rockets","Ships","Facilities","Upgrades","Construction","Repairs","Lend-lease"];
export const isSiteOrder=a=>(a.kind==="economy_purchase" || a.kind==="economy_request_rail") && !!a.params.zone;

// A pending response (for example, accepting a pact or passing declaration
// priority) stays directly in Orders. Only voluntary actions need menus.
const diplomaticActions={
    world_diplomacy:"Send a diplomat",
    world_recall_diplomat:"Recall a diplomat",
    world_anti_diplomacy:"Disrupt diplomacy",
    world_offer_pact:"Offer pact",
    world_break_pact:"Break pact",
    truce_break:"End truce",
    world_revoke_passage:"Revoke passage",
    politics_declare_war:"Declare war",
};

export function diplomacyGroups(rows){
    const groups=new Map();
    for(const matches of rows){
        const {kind}=matches[0].action;
        const label=diplomaticActions[kind]||verb(kind);
        if(!groups.has(label))groups.set(label,[]);
        groups.get(label).push(matches);
    }
    // Keep the longest list below the pact and diplomat controls.
    const order=Object.values(diplomaticActions);
    return [...groups].sort(([a],[b])=>order.indexOf(a)-order.indexOf(b));
}

// At a particular site, prices are alternatives for the same order only
// when all other parameters (including the two sea accesses) agree.
export function purchaseOptions(orders){
    const groups=new Map();
    for(const o of orders){
        const {kind,nation,params}=o.action;
        const {price,...terms}=params;
        const key=JSON.stringify([kind,nation,terms]);
        if(!groups.has(key))groups.set(key,[]);
        groups.get(key).push(o);
    }
    return [...groups.values()];
}

// Keep original order objects and indices, so grouping can never
// manufacture a site, a price or a permission the engine did not offer.
export function orderRows(state,list,catalog=false){
    const rows=new Map();
    for(const order of list){
        const a=order.action,p=a.params;
        let id;
        if(catalog && isSiteOrder(a))id=JSON.stringify(["site",a.nation,a.type]);
        else if(catalog && a.kind==="economy_purchase")id=JSON.stringify(["purchase",a.nation,p.row]);
        else if(catalog && a.kind==="economy_repair")id=JSON.stringify(["repair",a.nation,p.target,p.endpoint,p.facility]);
        else id=stackKey(state,a)||JSON.stringify([a.kind,a.nation,order.title,order.note,order.cost]);
        if(!rows.has(id))rows.set(id,[]);
        rows.get(id).push(order);
    }
    const result=[...rows.values()];
    if(catalog && result.every(([o])=>isSiteOrder(o.action)))
        result.sort(([a],[b])=>facilityTypes.indexOf(a.type)-facilityTypes.indexOf(b.type)||a.label.localeCompare(b.label));
    return result;
}

export function constructionSites(orders){
    const sites=new Map();
    for(const o of orders){
        const id=o.action.params.zone;
        if(!sites.has(id))sites.set(id,[]);
        sites.get(id).push(o);
    }
    return sites;
}

export function paymentMethod(price){
    return ({printed:"",improved_construction_discount:"Discounted stages",
        improved_construction_combine:"Combine first two stages"})[price]??pretty(price);
}

export function purchasePrice(matches){
    if(matches.every(o=>o.cost===matches[0].cost))return matches[0].cost;
    return "From "+Math.min(...matches.map(o=>o.action.cost[0]))+" IPP";
}

export function constructionLocation(meta,type,p){
    if(!p.zone)return "";
    const borders=[p.border,p.border2].filter(Boolean).map(id=>zoneName(meta,id));
    return zoneName(meta,p.zone)+(borders.length?(type==="railroad"?" to ":" facing ")+borders.join(" and "):"");
}

export function repairLocation(meta,state,{facility,endpoint}){
    return facility||endpoint?"At "+objectNames(meta,state,facility||endpoint):"";
}

function group(a,meta) {
    const k=a.kind;
    if(["world_request_rail","world_grant_rail","world_deny_rail","movement_factory_rail"].includes(k))return "Strategic rail";
    if(a.interrupt || k.includes("pact") || k.includes("diplom") || k.includes("politics_"))return "Diplomacy";
    if(k.includes("interdict")||k.includes("shipment")||k==="world_allow_delivery"||k==="world_supply_route")return "Supply";
    if(k==="world_red_aid")return "Lend-lease";
    if(k.includes("passage")||k==="world_special_sailing")return "Canals and straits";
    if(k.includes("convoy")||k.includes("raid_casualty")||k.startsWith("world_")&&k.includes("escort"))return "Convoys";
    if(k.includes("research")||k.includes("technology"))return "Research";
    if(k.startsWith("truce_") || ["economy_approve_rail","economy_decline_rail"].includes(k))return "Diplomacy";
    if(k.startsWith("economy_lease"))return "Lend-lease";
    if(k.includes("recruit")||k.includes("influence"))return "Recruitment";
    if(k==="economy_repair")return "Repairs";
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

export function facing(meta,id,facility) {
    return [...new Set([...(meta.accesses?.[id]||[]),...(facility.borders||[])])];
}

// Both Honshu yards face P15. Their map symbols, capacities and damage are separate.
export function facilityName(meta,id,facility) {
    const coast={facility_honshu_northwest_major_shipyard:"Northwest",facility_honshu_south_major_shipyard:"South"}[id];
    return (coast?coast+" ":"")+what(meta,facility.type);
}

function objectNames(meta,state,value) {
    if (Array.isArray(value)) return value.map(v=>objectNames(meta,state,v)).join(" → ");
    if (value && typeof value==="object")
        return Object.entries(value).map(([k,v])=>pretty(k)+" "+objectNames(meta,state,v)).join(", ");
    if(typeof value === "boolean")return value?"yes":"no";
    if(typeof value !== "string")return String(value);
    if(meta.zones[value])return meta.zones[value].name;
    if(meta.participants[value])return power(meta,value);
    const site=state.facilities[value];
    if(site) {
        const borders=facing(meta,value,site).map(z=>zoneName(meta,z));
        return facilityName(meta,value,site)+" in "+zoneName(meta,site.zone)+(borders.length?" ("+borders.join(", ")+")":"");
    }
    const obj=state.units[value] || state.construction[value];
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

export const researchOrder=a=>a.kind==="economy_research" || a.kind==="world_research";

export function describe(meta,state,action) {
    // A saved order from an earlier room may include a factory. Research
    // has no map endpoint, even when reading that older journal.
    const a=action,p=researchOrder(a)?{technology:a.params.technology}:a.params,k=a.kind;
    const fmt=v=>objectNames(meta,state,v);
    const trace=p.path || p.request?.path;
    const path=Array.isArray(trace)?trace.filter(id=>meta.zones[id]):[];
    const subject=state.units[p.unit]||state.units[p.cargo]||state.units[p.transport];
    const fac=state.facilities[p.facility],project=state.construction[p.project];
    const type=a.type||p.type||subject?.type||project?.type;
    const battle=state.battles[p.battle||p.plan];
    const start=path[0]||subject?.zone||fac?.zone||project?.site;
    const end=path.at(-1)||p.zone||state.units[p.destination]?.zone||p.destination||p.sea||battle?.zone||p.target;
    const related=new Set([start,end,p.border,p.border2,fac?.zone,...(project?.borders||[]),...path,...(Array.isArray(p.zones)?p.zones:[])].filter(id=>meta.zones[id]));
    for (const v of Object.values(p)) if (typeof v==="string") {
        const zone=state.units[v]?.zone||state.facilities[v]?.zone||state.battles[v]?.zone;
        if(zone) related.add(zone);
        if(meta.zones[v]) related.add(v);
    }
    let title=verb(k),detail=[],cost="",groupName=group(a,meta);
    if(battle?.cancelled && (k==="land_begin_battle"||k==="naval_begin_battle")){
        title="Stand down in "+fmt(battle.zone);
        detail.push("No enemy remains after France changed hands");
    }else if(k==="land_progress_battle" && battle && ["retreat_air","finished"].includes(battle.stage)){
        title=battle.stage==="finished"?"Finish battle":"Finish retreat";
        detail.push(fmt(battle.zone));
    }else if(k==="economy_purchase"||k==="economy_request_rail"){
        title=(a.fromType?what(meta,a.fromType)+" → ":"")+what(meta,type);
        if(k==="economy_request_rail")title="Request "+title;
        if(p.zone)detail.push(constructionLocation(meta,type,p));
        if(p.price!=="printed")detail.push(paymentMethod(p.price));
        if(a.cost) cost=a.cost.join(" / ")+" IPP";
    }else if((k==="economy_approve_rail" || k==="economy_decline_rail") && state.trackRequest){
        const {from,zone,border,placing}=state.trackRequest;
        title=(k==="economy_approve_rail"?"Allow ":"Decline ")+(placing?"track placement":"new track");
        detail.push(fmt(from),fmt(zone)+" ↔ "+fmt(border));
        path.push(zone,border);related.add(zone);related.add(border);
    }else if(k==="politics_priority_decline"){
        title="Pass priority";
        detail.push(fmt(p.actor)+" wants to declare war on "+fmt(p.target));
    }else if(k==="politics_priority_declare"){
        title="Declare war on "+fmt(p.target)+" first";
    }else if(k==="politics_choose_capital"){
        title="Choose "+fmt(p.zone)+" as capital";
        detail.push(p.factory?"Add a "+((meta.zones[p.zone].city??meta.zones[p.zone].is_city)?"major":"medium")+" factory":"No factory");
    }else if(k==="politics_give_capture"||k==="politics_keep_capture"){
        title=(p.recipient?"Give "+fmt(p.zone)+" to "+fmt(p.recipient):"Keep "+fmt(p.zone));
        if(p.requires_withdrawal)detail.push("Withdraw in noncombat movement unless this transfer brings alignment");
    }else if(k==="politics_relocate_neutral"){
        title="Move "+what(meta,type)+" to "+fmt(p.zone);
        detail.push("Withdraw from "+fmt(start));
    }else if(k==="world_offer_pact" || k==="world_accept_pact" || k==="world_decline_pact" || k==="world_break_pact"){
        title=verb(k);
        detail.push(treatyName(p.treaty));
        if(p.to)detail.push("To "+fmt(p.to));
        if(p.from)detail.push("From "+fmt(p.from));
        if(p.cost)cost=p.cost+" IPP";
    }else if(p.passage && k.endsWith("_passage")){
        const name={route_northern_sea:"Northern Sea Route",canal_turkish_straits:"Turkish Straits",
            canal_st_lawrence:"St. Lawrence Seaway",canal_baltic_white_sea:"Baltic–White Sea Canal",
            canal_kaiser_wilhelm:"Kaiser Wilhelm Canal"}[p.passage] || pretty(p.passage.replace(/^canal_/,""))+" Canal";
        if(k==="world_request_passage")title="Request passage from "+fmt(p.from);
        else title=(k==="world_grant_passage"?"Allow ":k==="world_deny_passage"?"Refuse ":"Revoke access for ")+fmt(p.user);
        detail.push(name);
    }else if(k==="economy_repair"){
        title="Repair "+fmt(p.target);
        detail.push("Remove "+p.damage+" damage");
        if(p.facility || p.endpoint)detail.push(repairLocation(meta,state,p));
        if(!state.units[p.target])cost=p.damage+" IPP";
    }else if(k==="influence_roll"){
        title="Influence "+fmt(p.target);
        detail.push("A natural 12 always gives control to the KMT");
    }else if(k==="recruitment_roll"){
        title="Recruit for "+fmt(p.beneficiary);
    }else if(k==="recruitment_place_infantry"){
        title="Place "+(p.beneficiary==="vichy"?"Foreign Legion":"infantry")+" in "+fmt(p.zone);
    }else if(k==="recruitment_place_militia"){
        const [first,second]=p.zones;
        title="Place two militia";
        detail.push(first===second?"Both in "+fmt(first):"One each in "+fmt(first)+" and "+fmt(second));
    }else if(k==="recruitment_advance_ship"){
        title="Advance "+fmt(p.project);
        detail.push("One construction step at no cost");
    }else if(k==="recruitment_repair_facility"){
        title="Repair "+fmt(p.facility);
        detail.push("Remove all damage");
    }else if(k==="world_advance_technology"){
        title="Advance "+fmt(p.technology);
        detail.push(p.offer==="calls_tech"?"Call to Arms":"Winter War",
            "Stage "+((state.nations[a.nation]?.technology[p.technology]||0)+1));
    }else if(k==="world_brigade"){
        title=a.nation==="germany"?"Place the Blue Division":"Place the International Brigade";
        detail.push("Infantry in "+fmt(p.zone));
    }else if(researchOrder(a)){
        title=what(meta,p.technology);
        const level=state.nations[a.nation]?.technology[p.technology]||0;
        const target=meta.tech[p.technology]?.thresholds[level];
        detail.push("Stage "+["I","II","III","IV"][level]);
        if(target)cost=target+(state.highResearch?"+":" or less");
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
        const edge=path.length===2 && meta.zones[path[0]].neighbors.find(n=>n[0]===path[1]);
        detail.push(edge&&!edge[1]?"This crossing cannot be rebuilt.":"Remove now. Repairs cannot restore it.");
    }else if(k==="air_artillery_city_bomb" || k==="land_declare_attrition"){
        const city=k==="air_artillery_city_bomb";
        title=(city?"Bombard ":"Attrition attack on ")+fmt(p.zone);
        detail.push(fmt(p.unit),city?"1D6 city damage":"One round against units","No return fire or further movement");
        groupName="Attacks";
    }else if(k==="air_bomb" || k==="air_rocket_attack" || k==="air_begin_bombing"){
        const kind=p.kind||battle?.target_kind,site=p.target||battle?.target;
        title=(k==="air_begin_bombing"?"Resolve raid":k==="air_bomb"?"Bomb":"Launch rocket")+" · "+
            (kind==="facility"||kind==="construction"?fmt(site):pretty(kind)+" in "+fmt(site||end));
        if(type)detail.push(what(meta,type));
        if(path.length)detail.push(fmt(path));
        else if(battle)detail.push(fmt(battle.zone));
    }else if(k==="air_land" || k==="air_land_noncombat" || k==="naval_carrier_land"){
        title="Land "+what(meta,type)+(state.units[p.destination]?" aboard ":" in ")+fmt(p.destination);
        detail.push("From "+fmt(start));
        if(k==="naval_carrier_land")detail.push("After carrier loss");
    }else if(["air_load","air_unload","air_allied_load","air_allied_unload"].includes(k)){
        const unload=k.endsWith("unload");
        title=(unload?"Unload ":"Load ")+what(meta,state.units[p.cargo]?.type);
        detail.push((unload?"From ":"Aboard ")+fmt(p.unit));
        if(k.includes("allied"))detail.push("Transport provided by "+fmt(subject.owner));
    }else if(k==="naval_load"){
        title="Load "+what(meta,type)+" from "+fmt(start);
        detail.push("Aboard "+fmt(p.transport));
        const ship=state.units[p.transport];
        if(ship?.cargo?.length)detail.push("Carrying "+ship.cargo.map(id=>what(meta,state.units[id]?.type)).join(", "));
    }else if(k==="naval_enter_port"){
        title="Dock "+what(meta,type)+" in "+fmt(fac.zone);
        detail.push("From "+fmt(start),fmt(p.facility));
        if(subject?.cargo?.length)detail.push(p.unload?"Unload cargo":"Keep cargo on board");
    }else if(k==="naval_evacuate_port" || k==="naval_decline_evacuation" || k==="naval_finish_evacuation"){
        title=p.unit?"Evacuate "+what(meta,type)+" to "+fmt(p.sea):
            k==="naval_decline_evacuation"?"Stay in port":"Finish selecting ships";
        detail.push(fmt(p.facility),(p.moved+p.selected.length)+" of 3 ships selected");
    }else if(k==="naval_declare_assault"){
        title="Land "+what(meta,state.units[p.cargo]?.type)+" in "+fmt(p.zone);
        detail.push("From "+fmt(p.transport));
    }else if(k==="land_pair_artillery" || k==="land_pair_blitz"){
        title=(p.artillery?"Support ":"Blitz with ")+what(meta,state.units[p.companion||p.unit]?.type);
        detail.push(fmt(p.artillery||p.armor));
    }else if(k==="land_retreat_unit" || k==="naval_retreat_unit" || k==="naval_unload"){
        title=(k==="naval_unload"?"Unload ":"Retreat with ")+what(meta,type)+" to "+fmt(p.zone);
        detail.push(p.transport?fmt(p.transport):fmt(start));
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
        if(p.screened_by)detail.push("Wait for "+power(meta,p.screened_by)+" to clear the sea before landing");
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
    }else if(k==="economy_lease_declare" || k==="economy_lease_deliver"){
        title=(p.zone?"Deliver ":"Offer ")+what(meta,project?.type)+" to "+fmt(p.recipient);
        if(p.factory)detail.push("From "+fmt(p.factory));
        if(p.zone)detail.push(p.port?"In port at "+fmt(p.port):fmt(p.zone)+(p.sea?" · deploy at sea in "+fmt(p.sea):""));
    }else if((k==="economy_place" || k==="economy_lease_place") && p.target){
        title="Upgrade "+fmt(p.target);
        if(k==="economy_lease_place")detail.push("Lend-lease");
        else if(project)detail.push("To "+what(meta,project.type));
    }else if((k==="economy_place" || k==="economy_lease_place" || k==="world_place_in_britain") && project){
        title="Place "+what(meta,project.type)+(p.in_port?" in port at ":" in ")+fmt(p.zone);
        const borders=p.border?[p.border,p.border2].filter(Boolean):project.borders;
        if(borders)detail.push((project.type==="railroad"?"To ":"Facing ")+borders.map(fmt).join(" and "));
        if(k==="economy_lease_place")detail.push("Lend-lease");
        if(fac)detail.push(fmt(p.facility));
        if(a.capacity!=null)detail.push(a.capacity+" production slot"+(a.capacity===1?"":"s")+" left");
    }else if(k==="naval_force_add" || k==="naval_force_remove"){
        title=(k==="naval_force_add"?"Add ":"Remove ")+what(meta,type);
        detail.push(power(meta,subject.owner),fmt(start),"Move "+subject.move);
        if(subject.cargo?.length)detail.push("Carrying "+subject.cargo.map(fmt).join(", "));
    }else if(k==="economy_advance"){
        if(project){
            title="Advance "+what(meta,project.type);
            if(project.site)detail.push(fmt(project.site)+(project.borders?.length?" · "+project.borders.map(fmt).join(" and "):""));
            detail.push("Step "+project.position+" → "+(project.position-1));cost=project.remaining[0]+" IPP";
        }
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
                detail.push(fmt(p.facility));continue;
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
    const route=path.length?path:[start,p.zone,p.border,p.border2,...(project?.borders||[]),end].filter((z,i,arr)=>meta.zones[z]&&arr.indexOf(z)===i);
    const note=[...new Set(detail)].join(" · ");
    return {action:a,title,note,cost,group:groupName,label,route,start,end,related,type,
        query:[title,note,label,groupName,diplomaticActions[k],k==="politics_declare_war"?"declaration of war":"",
            ...Array.from(related).map(fmt)].join(" ").toLowerCase()};
}

export function summarize(meta,state,entry){
    if(researchOrder(entry.action)){
        const die=entry.events?.find(r=>r.technology);
        return power(meta,entry.action.nation)+" · "+what(meta,entry.action.params.technology)+
            (die?" · Stage "+die.stage:"");
    }
    if(entry.caption)return entry.caption;
    const a=entry.action;
    const {label,title,note}=describe(meta,state,a);
    return label+" · "+(a.kind==="economy_purchase"?"Buy ":"")+title+(note?" · "+note:"");
}
