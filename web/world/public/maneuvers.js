import {movementPhase,targetsFor,reachable,moveChoices,selectedMoves,movement} from "./movement.js";
import {stacksIn} from "./stacks.js";
import {describe,what,zoneName,power} from "./orders.js";
import {pieceIcon} from "./pieces.js";

const count=n=>n+" unit"+(n===1?"":"s");

// The selection is private to the browser. Only a destination submits
// orders. The host returns the current phase's reversible moves separately.
export function movementControls({meta,board,current,busy,send,api,open,closeDialog,dialog,notify,
    el,button,small,text,select,empty,$}){
    const zone=id=>zoneName(meta,id);
    const nation=id=>power(meta,id);
    const piece=id=>what(meta,id);
    const state=()=>current().snapshot;
    const icon=u=>pieceIcon(u.type,u.owner);
    const selected=new Set();
    let targets=new Map(),starts=new Map(),fleets=new Map(),positions=new Map(),returns=new Map();
    let plan=null,focus=null,revision,filter="",dragging=null;
    const enabled=()=>{
        const record=current();
        return !!record && !record.snapshot.terminal && !record.snapshot.prompt &&
            record.seat===record.actingSeat && movementPhase(record.snapshot);
    };
    const moves=()=>current().movement?.moves||[];
    const active=id=>targets.has(id) || starts.has(id);
    const canSelect=id=>active(id)||returns.has(id);
    const hasOrders=stack=>stack.ids.some(canSelect);
    const attack=()=>state().phase==="combat_movement";
    const moveText=(zoneId,n)=>count(n)+" can reach "+zone(zoneId);
    const nameOf=(u,n=1)=>n===1?({fighter:"Fighter",medium_bomber:"Medium Bomber",tactical_bomber:"Tactical Bomber",
        strategic_bomber:"Strategic Bomber",seaplane:"Seaplane",air_transport:"Air Transport"})[u.type]||piece(u.type):piece(u.type);
    function clear(){
        plan=null;focus=null;filter="";selected.clear();dragging=null;
    }
    function update(){
        if(revision===current().revision)return;
        revision=current().revision;clear();
        starts=new Map();fleets=new Map();targets=new Map();returns=new Map();positions=new Map();
        if(!enabled())return;
        const {offers,snapshot}=current();
        targets=targetsFor(snapshot,offers);
        for(const a of offers)if(a.kind==="naval_start_move" && !a.interrupt)starts.set(a.params.unit,a.index);
        for(const stack of stacksIn(snapshot).values())for(const id of stack.ids)positions.set(id,stack);
        for(const order of moves())for(const id of order.units)
            if(snapshot.units[id]?.zone===order.to)returns.set(id,order);
    }

    // A fleet needs actual naval movement menus. Query on a copy. Never
    // issue a fleet-start order to see where a ship might sail.
    async function fleet(ids){
        const indices=ids.map(id=>starts.get(id));
        const key=indices.join(",");
        if(!fleets.has(key)){
            const cache=fleets;
            const request=api("fleet",{revision,position:state().key,indices}).then(rows=>
                rows.map(a=>({...a,indices})));
            cache.set(key,request);
            request.catch(()=>cache.delete(key));
        }
        return fleets.get(key);
    }
    function makePlan(ids){
        const groups=new Map();
        for(const id of ids)if(starts.has(id)){
            const u=state().units[id],key=u.zone+" "+u.owner;
            if(!groups.has(key))groups.set(key,[]);
            groups.get(key).push(id);
        }
        const byUnit=new Map(ids.map(id=>[id,new Map(targets.get(id))]));
        const p={ids,byUnit,revision,counts:reachable(byUnit,ids),back:new Map(),groups:[...groups.values()]};
        for(const id of ids){
            const order=returns.get(id);
            if(!order)continue;
            if(!p.back.has(order.from))p.back.set(order.from,[]);
            p.back.get(order.from).push(id);
        }
        const routesForShips=async()=>{
            for(const ships of p.groups){
                if(p.revision!==revision)return;
                // Count individual ships at each destination. A slower
                // ship must not hide a sea its faster companion can reach.
                for(const id of ships){
                    if(p.revision!==revision)return;
                    const routes=await fleet([id]);
                    if(p.revision!==revision)return;
                    const single=targetsFor(state(),routes).get(id);
                    for(const [z,options] of single||[]){
                        const local=byUnit.get(id);
                        local.set(z,[...(local.get(z)||[]),...options]);
                    }
                }
            }
            p.counts=reachable(byUnit,ids);
        };
        if(p.groups.length){
            p.pending=routesForShips().catch(e=>{p.problem=e.message;}).then(()=>{
                p.pending=null;
                if(p.revision!==revision)return;
                if(dragging===p)paint(p);
                else if(plan===p && !dragging){
                    paint(p);drawTargets();
                }
            });
        }
        return p;
    }
    function paint(p){
        const marks=new Map(p.counts);
        for(const [z,ids] of p.back)if(!marks.has(z))marks.set(z,ids.length);
        board.destinations(marks);
        board.emphasize(p.ids);
    }
    function choose(ids){
        if(busy() || !enabled())return;
        selected.clear();filter="";
        for(const id of ids)if(canSelect(id))selected.add(id);
        plan=selected.size?makePlan([...selected]):null;
        focus=null;
        open();
    }
    function toggle(ids){
        if(!enabled() || busy())return;
        const valid=ids.filter(canSelect);
        if(!valid.length)return notify("No movement order is available for this stack.");
        const remove=valid.some(id=>selected.has(id));
        const next=new Set(selected);
        for(const id of valid)if(remove)next.delete(id);else next.add(id);
        choose([...next]);
    }
    function counterIds(counter){
        if(!counter)return [];
        if(counter.compact)return counter.zone.stacks.flatMap(s=>s.ids);
        return counter.stack.ids;
    }
    // A zoomed-out total can include both sides. Check each unit against
    // the same movement and return orders used for individual clicks.
    function boxUnits(counters,add){
        const ids=new Set(add?selected:[]);
        for(const counter of counters)
            for(const id of counterIds(counter))if(canSelect(id))ids.add(id);
        return ids;
    }
    function toggleCounter(counter){
        if(!counter){
            if(selected.size)choose([]);
            return;
        }
        const ids=counterIds(counter);
        if(!ids.some(canSelect))return notify("No movement order is available for this stack.");
        toggle(ids);
    }
    function hint(id,counter){
        if(!enabled())return "";
        if(plan && board.targets.has(id))return dragHint(plan,id).text;
        const ids=counterIds(counter);
        if(ids.some(id=>selected.has(id)))return "Selected · Right-click to remove";
        if(ids.some(canSelect))return ids.some(id=>returns.has(id))?
            "Drag back to return · Right-click to select":"Right-click to select · Drag to move";
        return "";
    }
    function startDrag(counter){
        if(!enabled() || busy())return null;
        const ids=counterIds(counter);
        if(!ids.some(canSelect))return null;
        const p=ids.some(id=>selected.has(id))?plan:makePlan(ids.filter(canSelect));
        p.previousTargets=board.targets;
        p.previousHighlight=board.highlight;
        dragging=p;
        paint(p);
        return p;
    }
    function endDrag(){
        if(!dragging)return;
        const p=dragging;dragging=null;
        if(plan)paint(plan);
        else{
            board.destinations(p.previousTargets||new Map());
            board.emphasize(p.previousHighlight);
        }
    }
    function dragHint(p,target){
        const back=p.back.get(target),n=p.counts.get(target)||0;
        if(back)return {valid:true,text:"Return "+count(back.length)+" to "+zone(target)};
        if(n)return {valid:true,text:moveText(target,n)+(n<p.ids.length?" · "+(p.ids.length-n)+" stay behind":"")};
        if(p.pending)return {valid:true,text:"Checking sea routes to "+zone(target)+"…"};
        return {valid:false,text:"Cannot reach "+zone(target)};
    }
    function pick(id,counter){
        if(!plan || busy())return true;
        if(plan.back.has(id)||plan.counts.has(id) || plan.pending&&!counterIds(counter).some(canSelect))drop(plan,id);
        else if(counterIds(counter).some(canSelect))toggleCounter(counter);
        else drop(plan,id);
        return true;
    }
    function quickPick(id,ids,list){
        // A single left-click still exposes special orders such as
        // annexation. Respect any route filters in that order list.
        const actions=list.map(o=>o.action);
        if(!actions.every(a=>movement(state(),a)))return false;
        const byUnit=targetsFor(state(),actions);
        const p={ids,byUnit,counts:reachable(byUnit,ids),back:new Map(),groups:[],revision};
        drop(p,id);return true;
    }
    function backTo(p,z){
        const byOrder=new Map();
        for(const id of p.back.get(z)){
            const order=returns.get(id);
            if(!byOrder.has(order.id))byOrder.set(order.id,{id:order.id,units:[]});
            const selection=byOrder.get(order.id);
            if(order.kind==="naval_route")selection.units.push(id);
            else selection.units=order.units;
        }
        return edit({remove:[...byOrder.values()]});
    }
    async function drop(p,z){
        if(busy() || !enabled() || revision!==p.revision)return;
        if(p.back.has(z))return backTo(p,z);
        const existing=plan;
        try{
            if(p.pending)await p.pending;
            if(existing!==plan || revision!==p.revision || busy())return;
            const byUnit=new Map(p.byUnit);
            for(const fleetIds of p.groups){
                const ships=fleetIds.filter(id=>byUnit.get(id)?.get(z)?.some(a=>a.kind==="naval_route"));
                if(ships.length<2)continue;
                const combined=(await fleet(ships)).filter(a=>a.params.request.path.at(-1)===z);
                if(!combined.length)return notify("No common sea route. Select a smaller fleet.",true);
                for(const id of ships)byUnit.set(id,new Map([[z,combined]]));
            }
            if(existing!==plan || revision!==p.revision || busy())return;
            const groups=moveChoices(state(),byUnit,p.ids,z);
            if(!groups.length)return notify(p.problem||"None of these units can reach "+zone(z)+".");
            const staying=p.ids.length-groups.reduce((n,g)=>n+g.ids.length,0);
            if(groups.some(g=>g.options.length>1))return chooseRoute(z,groups,staying);
            await apply(z,selectedMoves(groups),staying);
        } catch(e){notify(e.message,true);}
    }
    function chooseRoute(z,groups,staying){
        const fields=new Map(),rows=[];
        for(const g of groups){
            const u=state().units[g.ids[0]],options=g.options;
            const fleet=options[0].indices;
            if(fleet && fields.has(options[0])){
                fields.get(options[0]).push(g);
                continue;
            }
            const shared=[g];
            if(fleet)fields.set(options[0],shared);
            const name=fleet?"Fleet of "+fleet.length: g.ids.length+" × "+nameOf(u,g.ids.length);
            const label=el("span","grow",el("b","",name),small(zone(u.zone)));
            const optionText=a=>{
                const o=describe(meta,state(),a);
                return o.title+(o.note?" · "+o.note:"");
            };
            const detail=small(optionText(options[0]));
            const field=options.length===1?null:select(
                Object.fromEntries(options.map((a,i)=>[i,optionText(a)])),g.choice,i=>{
                    for(const group of shared)group.choice=Number(i);
                    const a=options[g.choice];
                    detail.textContent=optionText(a);
                    board.preview(describe(meta,state(),a).route);
                },"Order for "+(fleet?"fleet":piece(u.type)));
            rows.push(el("div","moveOption",el("div","flex",icon(u),label),field,detail));
        }
        const commit=button("Send units",()=>{closeDialog();return apply(z,selectedMoves(groups),staying);},"primary");
        dialog(text("Movement","tag"),el("h2","","Orders to "+zone(z)),...rows,
            staying?small(count(staying)+" will stay behind."):null,
            el("div","dialogActions",button("Cancel",closeDialog),commit));
    }
    async function apply(z,orders,staying,confirmed=false){
        const first=orders[0],offered=orders.map(a=>a.indices?{indices:a.indices,route:a.route}:a.index);
        const total=orders.reduce((n,a)=>n+movement(state(),a).units.length,0);
        const result=await send({moves:offered,zone:z,confirmed});
        if(!result)return;
        if(result.review && !result.moved.length){
            const {impact}=result.review,war=impact.wars.length>0;
            const body=[];
            for(const w of impact.wars)body.push(el("p","",nation(w.nation)+" will be at war with "+w.enemies.map(nation).join(", ")+"."));
            for(const r of impact.rolls)body.push(el("p","",nation(r.nation)+" rolls "+r.dice+"D"+r.sides+" for income."));
            for(const r of impact.payments){
                const signed=v=>(v>0?"+":"")+v;
                const changes=[r.cash?"Treasury "+signed(r.cash):"",r.production?"Production "+signed(r.production):""];
                body.push(el("p","",nation(r.nation)+" · "+changes.filter(Boolean).join(" · ")+" IPP"));
            }
            if(impact.decision)body.push(el("p","",nation(impact.responder)+" must respond."));
            if(!body.length)body.push(el("p","","This order triggers a roll."));
            body.push(small("This commits preceding moves. You can’t undo a declaration, roll or another player’s decision."));
            const description=describe(meta,state(),first);
            const selectedUnits=total>1?el("p","",count(total)+" ordered to "+zone(z)+
                ". Each move is rechecked. A new decision stops the group."):null;
            dialog(text("Movement","tag"),el("h2","flex",icon(state().units[result.review.units[0]]),description.title),
                el("p","",description.note),selectedUnits,el("div","note preview"+(war?" war":""),...body),
                el("div","dialogActions",button("Cancel",closeDialog),button(war?"Confirm war":"Confirm",()=>{
                    closeDialog();return apply(z,orders,staying,true);
                },war?"danger":"primary")));
            return;
        }
        const sent=result.moved.length;
        const left=staying+total-sent;
        const detail=result.review?"Another decision is required.":result.events.length?"See rolls in Log.":"";
        if(result.moved.length && enabled())focus=z;
        if(enabled())open();
        notify([sent?count(sent)+" sent to "+zone(z):"No units moved.",left?left+" stayed behind":"",detail].filter(Boolean).join(" · "));
    }
    async function edit(change){
        if(!enabled() || busy())return;
        const result=await send({edit:change});
        if(!result)return;
        open();
        notify(result.caption);
    }
    function cancel(group){
        return edit({remove:group.map(o=>({id:o.id}))});
    }
    function shortcut(redo=false){
        if(!enabled() || busy())return false;
        if(redo){
            if(!current().movement?.redo)return false;
            edit({redo:true});
        }else{
            const items=moves();
            if(!items.length)return false;
            cancel(items.filter(m=>m.batch===items.at(-1).batch));
        }
        return true;
    }
    function drawTargets(){
        const box=$("moveTargets");
        if(!box || !plan)return;
        const p=plan;
        const match=id=>zone(id).toLowerCase().includes(filter.trim().toLowerCase());
        const rows=[...p.counts].filter(([id])=>match(id) && !p.back.has(id))
            .sort(([x,a],[y,b])=>b-a||zone(x).localeCompare(zone(y),undefined,{numeric:true}));
        const row=(id,n,back=false)=>{
            const b=button("",()=>drop(p,id),"order moveTarget"+(back?" returnMove":""));
            b.dataset.destination=id;
            const info=back?"Return "+count(n):n===p.ids.length?(n===1?"1 unit":"All "+n+" can reach"):n+" of "+p.ids.length+" can reach";
            empty(b,el("b","grow",zone(id)),text(info,"reach"),text("›","next"));
            b.onmouseenter=b.onfocus=()=>{
                const a=p.ids.map(unit=>p.byUnit.get(unit)?.get(id)?.[0]).find(Boolean);
                board.preview(a?describe(meta,state(),a).route:[]);
            };
            b.onmouseleave=b.onblur=()=>board.preview([]);
            return b;
        };
        const undo=[...p.back].filter(([id])=>match(id)).map(([id,ids])=>row(id,ids.length,true));
        empty(box,...undo,...rows.map(([z,n])=>row(z,n)),p.pending?small("Checking sailing routes…"):
            p.problem?small(p.problem):!rows.length && !undo.length?small("No matching destinations."):null);
    }
    function addUnits(){
        const all=[...new Set(positions.values())].filter(c=>c.ids.some(id=>canSelect(id) && !selected.has(id)));
        const currentZones=new Set([...selected].map(id=>state().units[id].zone));
        all.sort((a,b)=>Number(currentZones.has(b.u.zone))-Number(currentZones.has(a.u.zone))
            ||zone(a.u.zone).localeCompare(zone(b.u.zone))||piece(a.u.type).localeCompare(piece(b.u.type)));
        const search=el("input","destinationSearch");
        search.type="search";search.placeholder="Find a stack or zone";
        search.setAttribute("aria-label",search.placeholder);
        const list=el("div","extraUnits"),extra=new Set();
        const add=button("Add to selection",()=>{closeDialog();choose([...selected,...extra]);},"primary");
        add.disabled=true;
        const show=()=>{
            const query=search.value.trim().toLowerCase(),rows=[];
            for(const {u,ids} of all){
                const units=ids.filter(id=>canSelect(id) && !selected.has(id));
                const name=units.length+" × "+nameOf(u,units.length),where=nation(u.owner)+" · "+zone(u.zone);
                if(!(name+" "+where).toLowerCase().includes(query))continue;
                const input=el("input");input.type="checkbox";input.checked=extra.has(units[0]);
                input.onchange=()=>{
                    for(const id of units)if(input.checked)extra.add(id);else extra.delete(id);
                    add.disabled=!extra.size;
                    add.textContent=extra.size?"Add "+count(extra.size):"Add to selection";
                };
                rows.push(el("label","moveUnit",input,icon(u),el("span","grow",el("b","",name),small(where))));
            }
            empty(list,...(rows.length?rows:[small("No other stacks match.")]));
        };
        search.oninput=show;show();
        dialog(el("h2","","Add units"),search,list,el("div","dialogActions",button("Cancel",closeDialog),add));
    }
    function panel(){
        const pane=$("pane");
        const clear=button("Clear",()=>choose([]),"quiet");
        empty($("selection"),el("div","flex",el("b","grow",count(selected.size)+" selected"),
            button("Add units",addUnits,"addUnits"),clear));
        const stacks=[...new Set([...selected].map(id=>positions.get(id)))];
        const rows=stacks.map(stack=>{
            const u=stack.u,ids=stack.ids.filter(canSelect);
            const picked=ids.filter(id=>selected.has(id));
            const amount=ids.length<2?null:select(Object.fromEntries(ids.map((_,i)=>[i+1,(i+1)+" of "+ids.length])),picked.length,v=>{
                const next=[...selected].filter(id=>!ids.includes(id));
                choose([...next,...ids.slice(0,Number(v))]);
            },"Selected "+piece(u.type)+" from "+zone(u.zone));
            const remove=button("×",()=>toggle(ids),"removeMove");
            remove.setAttribute("aria-label","Deselect "+piece(u.type)+" from "+zone(u.zone));
            const row=el("div","moveUnit",icon(u),el("span","grow",el("b","",picked.length+" × "+nameOf(u,picked.length)),
                small(nation(u.owner)+" · "+zone(u.zone))),amount,remove);
            row.onmouseenter=()=>board.emphasize(picked);
            row.onmouseleave=()=>board.emphasize(selected);
            return row;
        });
        const results=el("div");
        results.id="moveTargets";
        const search=el("input","destinationSearch");
        search.type="search";search.placeholder="Find a destination";search.value=filter;
        search.setAttribute("aria-label","Find a destination");
        search.oninput=()=>{filter=search.value;drawTargets();};
        const list=el("div","moveUnits",...rows);
        empty(pane,list,el("h3","","Destinations"),plan.counts.size>6 || plan.groups.length?search:null,results);
        paint(plan);drawTargets();
    }
    function history(pane,zoneId){
        const h=current().movement;
        if(!enabled() || !h || selected.size)return;
        const items=h.moves.filter(o=>!zoneId || o.to===zoneId || o.from===zoneId);
        if(!items.length && (!h.redo||zoneId))return;
        const box=el("div","moveHistory");
        const title=el("b","grow",attack()?"Combat moves":"Moves this phase");
        const undo=button("Undo",()=>shortcut(),"quiet");
        const redo=button("Redo",()=>shortcut(true),"quiet");
        if(!zoneId)box.append(el("div","flex moveHeading",title,items.length?undo:null,h.redo?redo:null));
        const groups=new Map();
        for(const o of h.moves){
            if(zoneId && !items.some(item=>item.to===o.to))continue;
            if(!groups.has(o.to))groups.set(o.to,[]);
            groups.get(o.to).push(o);
        }
        const priority=focus||items.at(-1)?.to;
        for(const [to,orders] of [...groups].sort(([x],[y])=>Number(y===priority)-Number(x===priority))){
            const battles=Object.values(state().battles).filter(b=>b.zone===to && !b.plan && !b.cancelled);
            const editable=new Set(orders.flatMap(o=>o.units));
            const committed=battles.some(b=>b.attackers.some(id=>!editable.has(id)));
            const list=el("div","moveList");
            const center=button(zone(to),()=>board.center(to),"quiet");
            const all=button(!battles.length?"Cancel moves":committed?"Recall reinforcements":"Cancel attack",()=>cancel(orders),"quiet");
            const head=el("div","spread movePlace",center,all);
            list.append(head);
            if(committed)list.append(el("p","lockedMove","Earlier attackers are committed. Only the units below can return."));
            const forces=el("div","moveForces");
            for(const o of orders){
                const fleet=o.kind==="naval_route";
                for(const id of fleet?o.units:[o.units[0]]){
                    const u=state().units[id];
                    const remove=button("×",()=>edit({remove:[{id:o.id,units:fleet?[id]:o.units}]}),"removeMove");
                    remove.setAttribute("aria-label","Return "+nameOf(u)+" to "+zone(o.from));
                    const passenger=o.units.length>1 && !fleet?" + "+piece(state().units[o.units[1]].type):"";
                    const leg=el("div","moveUnit",icon(u),el("span","grow",el("b","",nameOf(u)+passenger),small("From "+zone(o.from))),remove);
                    leg.onmouseenter=()=>{board.emphasize([id]);board.preview(o.path||[o.from,to]);};
                    leg.onmouseleave=()=>{board.emphasize([]);board.preview([]);};
                    forces.append(leg);
                }
            }
            if((groups.size>1 && to!==priority) || editable.size>6){
                const fold=el("details","moveFold",el("summary","",count(editable.size)),forces);
                fold.open=to===priority;
                list.append(fold);
            }else list.append(forces);
            box.append(list);
        }
        pane.append(box);
    }
    return {get enabled(){return enabled();},get size(){return selected.size;},
        update,clear,panel,history,shortcut,hasOrders,choose,toggle,toggleCounter,boxUnits,hint,pick,quickPick,drop,dragHint,endDrag,startDrag,
        draggable:counter=>enabled() && (counter.zone.stacks.length===1 && hasOrders(counter.stack) ||
            counterIds(counter).some(id=>selected.has(id)))};
}
