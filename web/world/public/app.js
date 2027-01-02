import {Board, battleWindow, rollWindow, prepareDice, ownerColor, colors} from "./board.js";
import {pieceIcon,nationInk,pieceLabel,shipCode} from "./pieces.js";
import {stacksIn,stackPoint} from "./stacks.js";
import {applyUpdate,battleReport,scored,shotResult,rollName,rollRows,rollsSince} from "./updates.js";
import {phases,shortPhases,pretty,railName,treatyName,victoryLabel,verb,power,what,zoneName,facilityName,facing,landBattleNotice,
    dateLabel,hints,describe,summarize,quantityLimit,researchOrder,productionGroups,orderRows,isSiteOrder,diplomacyGroups,
    constructionSites,constructionLocation,facilityFamily,paymentMethod,purchaseOptions,purchasePrice,repairLocation} from "./orders.js";

const $=id=>document.getElementById(id);
const hotseat=Symbol("local hotseat");
const el=(tag,cls,...children)=>{
    const item=document.createElement(tag);
    if (cls)item.className=cls;
    item.append(...children.filter(x=>x!==null && x!==undefined));return item;
};
const text=(v,cls)=>el("span",cls,v);
const small=v=>el("small","",v);
const line=(label,data)=>el("div","row",text(label),el("strong","",String(data)));
function button(label,fn,cls=""){
    const item=el("button",cls,label);item.type="button";
    item.onclick=async ev=>{
        try{await fn(ev);}catch(e){notify(e.message,true);}
    };return item;
}
const empty=(node,...children)=>node.replaceChildren(...children.filter(Boolean));
const header=(tag,title,body)=>[text(tag,"tag"),el("h1","",title),el("p","intro",body)];
const marker=(color,cls="side")=>{const m=el("i",cls);m.style.setProperty("--c",color);return m;};
const select=(options,value,change,aria)=>{
    const control=el("select");control.setAttribute("aria-label",aria);
    for(const [k,v] of Object.entries(options))control.add(new Option(v,k));
    control.value=value;control.onchange=()=>change(control.value);
    return control;
};
const label=(title,field)=>el("label","field",text(title),field);
const details=(title,...nodes)=>el("details","",el("summary","",title),...nodes);
let info,key,host=false,meta,record,snap,board,selected=null,tab="Orders",query="",category="",payer="",
    orders=[],roster=[],pending=false,epoch=-1,online=true,lobby,loginName,seatFilter=null;
let toastId,polling=false,logMode="all",logVersion=0,railExpanded=false;
let shownRolls=null,rollPreview=null,previewTimer,waitingRolls=[],lastRoll=null;
// The selection is unsent. It follows the technology across filters and
// purchases, never the menu index from an earlier position.
const researchPicks=new Set();
let researchNation="",rollingResearch=false;
const openSection={production:"",facility:"Factories",diplomacy:""};
let building=null;
let movement=null;
const productionMenu=()=>snap.phase==="production" && !snap.terminal && !snap.prompt && record.seat===record.actingSeat;
const nationName=id=>power(meta,id);
const zone=id=>zoneName(meta,id);
const piece=id=>what(meta,id);
const who=seat=>roster.find(p=>p.id===seat)?.name || "Seat "+seat;
const stateKey=()=> "world."+info.room+".seat";
const adminKey=()=> "world."+info.room+".admin";

// A private browser may block either store. A claimed seat remains usable
// in the current tab while it is connected.
function storage(store,name,value){
    try {
        if(value===undefined)return window[store].getItem(name);
        if(value===null)window[store].removeItem(name);
        else window[store].setItem(name,value);
        return true;
    } catch {return null;}
}
const remembered=()=>storage("sessionStorage",stateKey()) || storage("localStorage",stateKey());
function forget(){
    combat?.hide(false);engagement=null;dismissed=null;
    clearRolls();hidePreview();waitingRolls=[];lastRoll=null;
    movement?.clear();
    building=null;openSection.production=openSection.diplomacy="";
    if(host)storage("sessionStorage",adminKey(),null);
    else for(const store of ["sessionStorage","localStorage"])
        if(storage(store,stateKey())===key)storage(store,stateKey(),null);
    key=null;host=false;record=null;snap=null;orders=[];lobby=null;
}
function notify(message,error=false) {
    const box=$("toast");
    clearTimeout(toastId);box.hidden=false;box.textContent=message;box.className=error?"error":"";
    toastId=setTimeout(()=>box.hidden=true,error?7200:2900);
}
function closeDialog(){ clearRolls();$("dialog").close();board?.preview([]); }
function dialog(...children) {
    clearRolls();
    delete $("dialog").dataset.reference;
    empty($("dialogBody"),...children);
    if (!$("dialog").open)$("dialog").showModal();
    $("dialog").scrollTop=0;
}
function clearRolls(){
    if(!shownRolls)return;
    shownRolls.stop();shownRolls.root.remove();shownRolls=null;
    $("dialog").classList.remove("showRolls");
    $("dialog").removeAttribute("aria-labelledby");
}
function hidePreview(){
    clearTimeout(previewTimer);
    rollPreview?.stop();rollPreview?.root.remove();rollPreview=null;
}
function showRolls(rolls,{history,caption,error,passive=false}={}){
    if(!rolls.length)return;
    const entry=record.recent.find(row=>row.events.includes(rolls[0]));
    if(passive && $("dialog").open){
        waitingRolls.push(...rolls);
        return;
    }
    if(passive && rollPreview && rolls.every(r=>r.technology && r.nation===rolls[0].nation) &&
        rollPreview.rolls.every(r=>r.technology && r.nation===rolls[0].nation))
        rolls=[...rollPreview.rolls,...rolls];
    hidePreview();
    const saved=history?(rolls.every(r=>r.technology)?nationName(rolls[0].nation)+" · ":"")+
        dateLabel(history.date)+" · Log #"+history.revision:"";
    const phase=entry?.phase||snap.phase;
    const label=caption || saved || (rolls.every(r=>r.technology)?nationName(rolls[0].nation):
        dateLabel(entry?.date||snap.date))+" · "+phases[phase];
    const recruit=!history && snap.prompt==="recruitment_choice" && record.actingSeat===record.seat &&
        rolls.some(r=>r.purpose==="recruitment_roll" && r.nation===snap.actor);
    const done=()=>{
        closeDialog();
        if(recruit)showOrders();
        else if(engagement && !engagement.preview && engagement.id!==dismissed && !combat?.open())showBattle();
    };
    const footer=passive?button("Review",()=>showRolls(rolls,{caption:label}),"reviewRolls"):
        button(recruit?"Choose benefit":"Done",done,"primary");
    const view=rollWindow({meta,el,button,text,small},rolls,
        {caption:label,footer,error,close:passive?hidePreview:done,passive});
    if(passive){
        // A remote throw should never steal focus from a player reading
        // a reference, measuring a move, or preparing an interruption.
        rollPreview={...view,rolls};
        view.root.classList.add("rollPreview");
        view.root.setAttribute("role","region");
        view.root.setAttribute("aria-labelledby","rollPreviewTitle");
        $("map").append(view.root);
        previewTimer=setTimeout(hidePreview,8000);
    }else{
        $("toast").hidden=true;
        dialog(view.root);
        shownRolls=view;
        const modal=$("dialog");
        modal.classList.add("showRolls");modal.setAttribute("aria-labelledby","rollTitle");
    }
    view.play(!passive);
}
function explain(title,...content){
    dialog(el("div","spread",el("h2","",title),button("×",closeDialog,"icon")),...content);
}
async function api(path,data,auth=key,blob=false){
    const credentials=auth===hotseat?{"X-World-Hotseat":"1"}:auth?{Authorization:"Bearer "+auth}:{};
    const response=await fetch("/api/"+path,{method:data?"POST":"GET",cache:"no-store",
        headers:{...credentials,...(data?{"Content-Type":"application/json"}:{})},
        body:data?JSON.stringify(data):undefined,signal:AbortSignal.timeout(blob?120000:70000)});
    if(blob&&response.ok)return response.blob();
    const result=await response.json();
    if(!response.ok){const error=new Error(result.error || "Request refused");error.status=response.status;throw error;}
    return result;
}

async function openSeat(){
    try {await openTable();}
    catch(e){
        if(e.status===401){
            forget();
            return login("","Seat expired. Request a new link.");
        }
        $("game").hidden=true;
        $("welcome").hidden=false;
        const retry=button("Reconnect",()=>{retry.disabled=true;return openSeat();},"primary");
        empty($("welcomeBody"),...header("World table · "+info.room,"Seat saved",
            "The board didn’t load. Reconnect with this seat when the host is available."),retry);
    }
}

function login(invite="",message="") {
    $("welcome").hidden=false;$("game").hidden=true;
    const field=el("input");field.type="text";field.autocomplete="off";field.placeholder="Paste your invitation";field.value=invite;
    const name=el("input");name.autocomplete="nickname";name.maxLength=36;name.required=true;name.placeholder="Your name";
    const status=el("p","muted",message);
    const enter=el("button","primary","Join table");enter.type="submit";
    const saved=invite && remembered();
    const form=el("form","",label("Player name",name),invite?null:label("Invitation link",field),status,enter);
    empty($("welcomeBody"),...header("July 1936 · "+info.room,invite?"Take your seat":"Join a world game",
        invite?"Enter your name to claim this invitation.":"Ask the host for your personal seat link."),form,
        saved?button("Resume saved seat",async ev=>{
            ev.currentTarget.disabled=true;enter.disabled=true;
            key=saved;
            try{
                meta=await api("meta");
            }catch(e){
                if(e.status===401){
                    forget();
                    return login(invite,"That saved seat has expired. Claim your new invitation below.");
                }
                key=null;
                return login(invite,"The room is unavailable. Try again when the host reconnects.");
            }
            storage("sessionStorage",adminKey(),null);
            history.replaceState(null,"",location.pathname);
            await openSeat();
        }):null);
    form.onsubmit=async ev=>{
        ev.preventDefault();enter.disabled=true;
        const resume=$("welcomeBody").querySelector("button[type=button]");
        if(resume)resume.disabled=true;
        try {
            const value=field.value.trim().split("#").pop();
            const token=new URLSearchParams(value).get("join")||value;
            const joined=await api("claim",{name:name.value,invite:token},"");
            key=joined.key;
            history.replaceState(null,"",location.pathname);
            storage("sessionStorage",adminKey(),null);
            const tabSaved=storage("sessionStorage",stateKey(),key);
            if(!storage("localStorage",stateKey(),key))
                notify(tabSaved?"Keep this tab open. Closing it will require a new invitation.":
                    "This browser blocks storage. Keep this tab open without reloading.",true);
        } catch(e){
            status.textContent=e.message;enter.disabled=false;
            if(resume)resume.disabled=false;
            return;
        }
        await openSeat();
    };
    name.focus();
}

function ruleNote(item,locate=false){
    if(!item.note)return small(item.source);
    const {status,question,body,related}=item.note;
    const heading=item.follow_up?[item.source,status,related+" open"]:[item.source,related,status];
    const note=details(heading.filter(Boolean).join(" · "),el("p","",el("b","",question)),
        ...body.split("\n\n").map(p=>el("p","",p)));
    if(locate && item.note.zones)
        note.append(el("div","tokens",...item.note.zones.map(z=>button(zone(z),()=>{
            closeDialog();
            inspect(z);
        }))));
    note.className="ruleNote";
    return note;
}

function rulingSearch(rows,sections=[]){
    const search=el("input");
    search.type="search";
    search.placeholder="Topic, question or RCL number";
    search.setAttribute("aria-label","Filter table rulings");
    search.onkeydown=e=>{if(e.key==="Enter")e.preventDefault();};
    const status=el("small");
    status.setAttribute("role","status");
    const open=new Set();
    let filtering=false;
    search.oninput=()=>{
        const q=search.value.toLowerCase().trim();
        if(q && !filtering)for(const section of sections)if(section.open)open.add(section);
        filtering=!!q;
        for(const row of rows)row.hidden=!row.textContent.toLowerCase().includes(q);
        for(const section of sections){
            section.hidden=filtering && !rows.some(row=>!row.hidden && section.contains(row));
            section.open=filtering?!section.hidden:open.has(section);
        }
        if(!q)open.clear();
        const count=rows.filter(row=>!row.hidden).length;
        status.textContent=!q?"":count?count+(count===1?" match":" matches"):"No matching rulings.";
    };
    return [search,status];
}

function newGame(l) {
    const settings=Object.fromEntries(Object.entries(meta.rulings).map(([k,v])=>[k,v.default]));
    let slots={},count=3;
    const mapping=el("div","fields");
    const setupSeats=()=>{
        slots={...l.assignments[count]};
        const options=Object.fromEntries(Array.from({length:count},(_,i)=>[i+1,"Seat "+(i+1)]));
        const group=Object.keys(slots).filter(k=>k!=="anzac" && k!=="fec");
        empty(mapping,...group.map(k=>{
            const title=k==="great_britain"?"British Commonwealth":nationName(k);
            return label(title,select(options,slots[k],v=>{
                slots[k]=+v;if(k==="great_britain")slots.fec=slots.anzac=+v;
            },title));
        }));
    };
    const seats=select({2:"2 · Axis vs Allies and Comintern",3:"3 · One seat per alliance",
        4:"4 · Separate Japanese player",5:"5 · USA and KMT together",6:"6 · Separate Italian player",
        7:"7 · Separate CCP player",8:"8 · Separate KMT and CCP players",9:"9 · One player per national turn"},3,
        n=>{count=+n;setupSeats();},"Players");
    setupSeats();
    const ruling=(k,title,cases,def=settings[k])=>label(title,select(cases,def,v=>{
        if (v==="same")delete settings[k];else settings[k]=v;
    },title));
    const groups=new Map();
    for(const [id,item] of Object.entries(meta.rulings)){
        if(!groups.has(item.group))groups.set(item.group,[]);
        const control=item.group==="Map"?ruling(id,item.label,item.options):
            el("fieldset","choices",el("legend","",item.label),...Object.entries(item.options).map(([value,title])=>{
                const radio=el("input");
                radio.type="radio";radio.name=id;radio.value=value;radio.checked=settings[id]===value;
                radio.onchange=()=>{if(radio.checked)settings[id]=value;};
                return el("label","",radio,text(title));
            }));
        groups.get(item.group).push(el("div","ruling",control,ruleNote(item)));
    }
    const quick=el("input");quick.type="checkbox";
    const start=el("button","primary","Create table and invitations");
    const together=el("input");together.type="checkbox";
    const seatCount=label("Players",seats);
    const assign=details("Assign nations",el("p","muted","The three Commonwealth treasuries share a player. The two-seat layout is a house arrangement."),mapping);
    const intro=el("p","intro");
    const updateMode=()=>{
        const single=together.checked;
        seatCount.hidden=assign.hidden=single;
        start.textContent=single?"Play hotseat":"Create table and invitations";
        intro.textContent=single?"You control all three alliances. The board switches sides for each decision.":
            "Set the players and table rulings. Each player will receive a separate invitation.";
    };
    together.onchange=updateMode;
    updateMode();
    const error=el("small","muted");
    const sections=Array.from(groups,([group,rows])=>group==="Map"?null:details(group,el("div","fields",...rows))).filter(Boolean);
    const choices=details("Other table choices",el("p","muted","These apply only to this game."),...sections);
    const islandRows=l.islands.map(z=>ruling(z,zone(z),{same:"Use group choice",great_britain:"Great Britain",fec:"Far East Command"},"same"));
    const islands=details("Individual island assignments",el("div","fields",...islandRows));
    const [search,status]=rulingSearch([...groups.values()].flat().concat(islandRows),[islands,choices,...sections]);
    const form=el("form","",
        l.canHotseat?el("label","quickCombat",together,"Hotseat · Play all sides in one tab"):null,
        seatCount,assign,
        el("div","rulingSearch",label("Table rulings",search),status),
        el("div","fields",...groups.get("Map")),
        islands,choices,
        el("div","",el("label","quickCombat",quick,"Resolve forced combat steps automatically"),
            small("Includes casualties with just one legal target. Stops for any choice or interruption. All rolls stay in the log.")),
        start,error);
    form.onsubmit=async ev=>{
        ev.preventDefault();start.disabled=true;error.textContent="Loading the full world…";
        try{
            const mode=together.checked?{hotseat:true,count:3}:{count,seats:slots};
            lobby=await api("start",{...mode,settings,quickCombat:quick.checked});
            if(lobby.config.hotseat){
                storage("sessionStorage",adminKey(),null);
                location.reload();
            }else showLobby();
        }catch(e){error.textContent=e.message;start.disabled=false;}
    };
    empty($("welcomeBody"),text("Host · "+info.room,"tag"),el("h1","","July 1936"),intro,form);
}

function showLobby(){
    if(!lobby.config) return newGame(lobby);
    empty($("welcomeBody"),...header("Host · "+info.room,"Invite players","Send each player their own link. Keep this host page private."),
    );
    const address=el("p","note");address.id="address";
    const players=el("div");players.id="players";
    const fallback=el("div");fallback.id="copyLink";
    $("welcomeBody").append(address,players,fallback,el("div","spread lobbyActions",button("Watch board",()=>openTable(),"primary"),
        button("Save a copy",saveCopy),
        button("Reset piece layout",resetLayout),
        button("Table rulings",()=>explain("Table rulings",settingsView(lobby.config)))));
    updateLobby();
    poll();
}

function resetLayout(){
    const version=info.hotseat?record.layout.version:lobby.layoutVersion;
    dialog(el("h2","","Reset the shared layout?"),
        el("p","","This restores automatic placement for every seat. Units stay in their tiles and the turn continues."),
        el("div","dialogActions",button("Cancel",closeDialog),button("Reset layout",async()=>{
            const layout=await api("layout",{reset:true,version});
            if(info.hotseat)takeLayout(layout);
            closeDialog();
            notify("Automatic arrangement restored.");
        },"primary")));
}

function takeLayout(layout){
    if(!layout || !record || layout.version<=record.layout.version)return;
    record.layout=layout;
    board.setLayout(layout);
    if(tab==="Zone" && selected)updatePlacementButtons();
}

async function arrange(command){
    try {
        const result=await api("layout",command);
        if(command.revision===record?.revision){
            takeLayout(result);
            if(command.x!==null && board.places.get(command.zone)?.radius*board.scale<18)
                board.closeUp(command.zone,command.unit);
        }
        notify(command.x===null?"Automatic position restored.":"Stack arranged for everyone.");
    } catch(e){
        notify(e.message,true);
        if(e.status===409)epoch=-1;
    }
}

async function saveCopy() {
    const saves=await api("saves");
    const choices=el("select");
    for(const {revision,date,turn,phase,current} of saves){
        const where=(current?"Current · ":"")+dateLabel(date)+" · "+nationName(turn)+" · "+phases[phase];
        choices.add(new Option("#"+revision+" · "+where,String(revision)));
    }
    const name=el("input");name.required=true;name.maxLength=48;
    name.placeholder="New room name";name.autocomplete="off";
    const error=el("p","error");
    const save=button("Save copy",async()=>{
        save.disabled=true;
        try {
            const data=await api("copy",{name:name.value.trim(),revision:Number(choices.value)});
            explain("Copy saved",el("p","","Open ",el("strong","",data.name),
                " in the launcher to continue from #"+data.revision+"."+(info.hotseat?"":" Send new invitations from that room.")),
                el("p","muted","This table is still running."),button("Done",closeDialog,"primary"));
        } catch(e){error.textContent=e.message;save.disabled=false;}
    },"primary");
    explain("Save a copy",el("p","","Copy this position or the start of a turn to another room. The original keeps running."+
        (info.hotseat?"":" Only the new room gets fresh links.")),
        el("div","saveFields",label("Position",choices),label("Room name",name)),error,
        el("div","dialogActions",button("Cancel",closeDialog),save));
}

async function copy(value,container) {
    try {await navigator.clipboard.writeText(value);notify("Link copied.");}
    catch {
        const field=el("input","copy");field.value=value;field.readOnly=true;
        empty(container,small("Select and copy this private link"),field);field.focus();field.select();
    }
}

function updateLobby(){
    if (!$("players")) return;
    const {players,config,external,local,network}=lobby;
    const remote=network!=="local";
    $("address").textContent=external?"Player address · "+external:
        network==="starting"?"Testing the internet link… Remote invitations will unlock when the room responds.":
        network==="offline"?"Internet link unavailable. Reconnect, then replace any links sent for the previous address. ":
        "Local play only. Relaunch this room in online mode to invite other computers.";
    if(network==="offline")$("address").append(button("Reconnect",async e=>{
        const retry=e.currentTarget;retry.disabled=true;
        try{lobby=await api("reconnect",{});updateLobby();}
        finally{retry.disabled=false;}
    }));
    empty($("copyLink"));
    empty($("players"),...players.map(p=>{
        const countries=Object.keys(config.seats).filter(k=>config.seats[k]===p.id);
        const intro=el("div","grow",el("h3","",p.name||"Seat "+p.id),
            small(countries.map(nationName).join(", ")));
        const row=el("div","lobbySeat",text(p.id,"number"),intro);
        if(p.invite) {
            const link=(external||local)+"/#join="+p.invite;
            const localLink=local+"/#join="+p.invite;
            const own=el("a","","Join here");own.href=localLink;own.target="_blank";own.rel="noopener";
            const copyInvite=button(remote?"Copy invite":"Copy local link",()=>copy(link,$("copyLink")));
            copyInvite.disabled=remote&&!external;
            row.append(own,copyInvite);
        } else {
            row.append(text(p.online?"Online":"Away",p.online?"online":"muted"),
                button("Replace link",()=>dialog(el("h2","","Replace seat "+p.id+"?"),
                    el("p","",p.name+" will lose access. Their nations and moves stay in the game."),
                    el("div","dialogActions",button("Cancel",closeDialog),
                    button("Replace link",async()=>{
                        lobby=await api("rotate",{id:p.id});closeDialog();updateLobby();
                    },"danger")))));
        }
        return row;
    }));
}
function savedRuling(id,item,settings,locate,place){
    if(id==="islands" && place && meta.islands.includes(place))
        return el("div","ruling",line(zone(place)+" at setup",nationName(settings[place])),ruleNote(item,locate));
    if(id==="island_rail" && ["land_haiti","land_dominican_republic"].includes(place))
        return el("div","ruling",line("Hispaniola rail","North America"),ruleNote(item,locate));
    return el("div","ruling",line(item.label,item.options[settings[id]]??"—"),ruleNote(item,locate));
}

function settingsView(config){
    const s=config.settings;
    const rows=[line("Forced combat steps",config.quickCombat?"Automatic":"Manual"),
        ...Object.entries(meta.rulings).flatMap(([id,item])=>[
            savedRuling(id,item,s,!!board && $("welcome").hidden),
            ...(id==="islands"?meta.islands.map(z=>line(zone(z),nationName(s[z]))):[])])];
    return el("div","tableRules",...rulingSearch(rows),...rows);
}
async function poll(){
    if(polling)return;
    polling=true;
    while(key) {
        try {
            const lobbyOpen=host && !$("welcome").hidden && $("players");
            const revision=lobbyOpen?lobby.revision:record?.revision??-1;
            const version=lobbyOpen?lobby.layoutVersion:record?.layout.version;
            const update=await api("status?revision="+revision+"&epoch="+epoch+"&layout="+version);
            epoch=update.epoch;
            const changedPlayers=JSON.stringify(roster)!==JSON.stringify(update.players);
            roster=update.players;
            if(host && record && update.network && update.network!==lobby.network){
                lobby.network=update.network;
                if(update.network==="offline")notify("Remote link closed. Reconnect in Manage invitations.",true);
            }
            if(host && !$("welcome").hidden && $("players")){
                const before=JSON.stringify(lobby);
                lobby=await api("lobby");
                if(before!==JSON.stringify(lobby))updateLobby();
            } else if(record && update.revision!==record.revision && !pending)await refresh();
            else if(record && changedPlayers && !pending && !$("dialog").open) {
                const before=$("pane").scrollTop;
                render();$("pane").scrollTop=before;
            }
            if(record && update.revision===record.revision)takeLayout(update.layout);
            if(pending && record && update.revision!==record.revision)
                await new Promise(r=>setTimeout(r,170));
            online=true;
            if(record)renderTicker();
        } catch(e) {
            if(e.status===401){
                const expired=host?"Reopen the host page from the launcher.":"Your previous link is inactive. Request a new invitation.";
                forget();
                closeDialog();login("",expired);break;
            }
            online=false;
            if(record)renderTicker();
            await new Promise(r=>setTimeout(r,2400));
        }
    }
    polling=false;
}

async function openTable(){
    if (!meta)meta=await api("meta");
    $("game").hidden=false;$("welcome").hidden=true;
    if (!board) {
        prepareDice(info.dice);
        board=new Board(meta,pickZone,arrange,notify);
        controls();
    }
    // Existing invitation servers may still be running the previous
    // host protocol. Their regular order lists continue to work.
    if(info.boardMoves && !movement){
        const {movementControls}=await import("./maneuvers.js");
        movement=movementControls({meta,board,current:()=>record,busy:()=>pending,send:submitMove,api,
            open:openMovement,closeDialog,dialog,notify,el,button,small,text,select,empty,$});
        board.movement=movement;
    }
    await refresh(true);
    if(meta.board && !board.image)api("board",null,key,true).then(blob=>board.artwork(blob))
        .catch(()=>notify("Using the zone diagram. Artwork unavailable."));
    poll();
}

async function refresh(first=false,reply=null,batch=null) {
    const auth=key;
    const base=!first && record?"?since="+record.revision+"&position="+encodeURIComponent(record.snapshot.key):"";
    const message=reply||await api("state"+base);
    if(!key || key!==auth || (record && record.revision>message.revision))return;
    const data=applyUpdate(record,message)||await api("state");
    if(!key || key!==auth || (record && record.revision>data.revision))return;
    // A big move may have more orders than the short journal in the
    // snapshot. Retrieve only missing rolls before discarding the old view.
    const earlier=[];
    const recentRoll=data.recent.find(row=>row.events.length);
    if(data.recent.length && (first?!recentRoll:record)){
        const from=first?1:record.revision;
        let cursor=data.recent.at(-1).revision;
        while(cursor>from+1){
            const rows=await api("journal?mode=rolls&before="+cursor);
            earlier.push(...rows.filter(row=>row.revision>from));
            if(first || rows.length<200 || rows.at(-1).revision>=cursor)break;
            cursor=rows.at(-1).revision;
        }
        if(!key || key!==auth || (!first && !record) || record?.revision>data.revision)return;
    }
    const prior=record,previous=snap,wasCurrent=record?.actingSeat;
    if(first){waitingRolls=[];hidePreview();lastRoll=null;}
    lastRoll=recentRoll||earlier[0]||lastRoll;
    if(building && (first || data.revision!==building.revision)){
        building=null;board.focus(selected);
    }
    const researchChanged=record?.offers.some(a=>a.kind==="economy_finish_research") &&
        !data.offers.some(a=>a.kind==="economy_finish_research");
    if(record && data.revision!==record.revision && $("dialog").open &&
        (!$("dialog").dataset.reference || data.actingSeat===data.seat || data.snapshot.terminal)) {
        const reading=!!shownRolls;
        closeDialog();if(!reading)notify("The position changed. Review the latest orders.");
    }
    if(record && record.layout.version>data.layout.version)data.layout=record.layout;
    record=data;snap=data.snapshot;
    if(first||!previous)roster=data.players;
    loginName=info.hotseat?"Hotseat":host?"Host":who(record.seat);
    board.update(snap,new Set(data.powers),data.layout,data.revision);
    if(first || !previous)board.active();
    const handoff=previous&&(previous.turn!==snap.turn || previous.date!==snap.date);
    const responderChanged=info.hotseat && previous && previous.actor!==snap.actor;
    if (seatFilter) {
        seatFilter=seatFilter.filter(id=>snap.units[id]?.zone===selected);
        if (!seatFilter.length) seatFilter=null;
    }
    if(first || handoff || responderChanged || researchChanged || previous?.phase!==snap.phase || previous?.prompt!==snap.prompt || wasCurrent!==record.actingSeat){
        openSection.production=openSection.diplomacy="";openSection.facility="Factories";
        category="";payer="";query="";seatFilter=null;
        if(first||handoff||responderChanged||snap.prompt||snap.terminal||previous?.phase!==snap.phase){selected=null;board.focus(null);}
        if(handoff && record.actingSeat===record.seat)board.active();
        if (record.actingSeat===record.seat || snap.prompt || first)tab=record.seat?"Orders":"Nations";
        if (snap.terminal)tab="Score";
        $("pane").scrollTop=0;
    }
    orders=visibleOffers(record.offers).map(a=>describe(meta,snap,a));
    movement?.update();
    // A surviving Commonwealth member may be acting for a surrendered Britain.
    const previousNation=researchNation;
    researchNation=orders.find(o=>researchOrder(o.action))?.action.nation||"";
    if(first || handoff || responderChanged || snap.phase!=="production" || snap.prompt ||
        snap.terminal || record.actingSeat!==record.seat || previousNation!==researchNation || rollingResearch)researchPicks.clear();
    else if(researchPicks.size) {
        const left=rollsLeft(researchNation);
        const eligible=new Set(orders.filter(o=>researchOrder(o.action)&&o.action.nation===researchNation)
            .map(o=>o.action.params.technology));
        for(const id of researchPicks)if(!eligible.has(id))researchPicks.delete(id);
        if(researchPicks.size>left)researchPicks.clear();
    }
    const focus=decisionZone();
    if (focus && (first || responderChanged || snap.prompt!==previous?.prompt || snap.decisionBattle!==previous?.decisionBattle ||
        record.actingSeat!==wasCurrent)) board.center(focus);
    else if(responderChanged && !handoff && !focus && !snap.terminal)board.active();
    updateBattle(prior,first);
    render();
    if(!first && prior && data.revision>prior.revision){
        const covered=combat?.open()?engagement?.newRolls:[];
        const rolls=rollsSince(prior,earlier.length?{...data,recent:[...data.recent,...earlier]}:data,covered);
        if(batch)batch.push(...rolls);
        else if(rolls.length){
            const own=info.hotseat || !!reply || record.actingSeat===record.seat || snap.terminal;
            // A capture can start a political roll in the same order as
            // combat. Let the battle dice finish first, then show the rest.
            if(combat?.open())combat.afterPlayback(()=>showRolls(rolls));
            else showRolls(rolls,{passive:!own || $("dialog").open});
        }
    }
}


function decisionZone() {
    const battle=snap.battles[snap.decisionBattle];
    if(battle && !battle.plan)return battle.zone;
    if(snap.trackRequest)return snap.trackRequest.border;
    if(!snap.prompt || !orders.length)return null;
    const only=new Set(orders.map(o=>o.action.params.sea||o.start||o.end));
    const first=only.values().next().value;
    if(only.size===1 && meta.zones[first])return first;
    return battle?.zone;
}

const decisions={
    land_casualty:"Choose a casualty",naval_casualty:"Choose a ship or aircraft",
    land_casualty_consent:"Agree to the casualty?",naval_casualty_consent:"Agree to the casualty?",
    recruitment_choice:"Choose a recruitment benefit",
    air_casualty:"Choose an aircraft",land_retreat_or_continue:"Continue or retreat?",
    land_retreat_destination:"Choose a retreat destination",
    air_landing:"Land aircraft",air_scramble:"Scramble aircraft?",air_ground_or_defend:"Commit aircraft?",
    land_port_crew:"Defend with the ship’s crew?",naval_evacuation_flight:"Divert aircraft?",
    naval_port_evacuation:"Evacuate the port?",naval_shore_selection:"Select bombardment ships",
    world_objective_award:"Place an objective bonus",world_rail_access:"Allow strategic rail movement?",
    naval_movement_reaction:"Intercept the fleet?",
    naval_submarine_participation:"Join the battle?",naval_carrier_landing:"Find a landing spot",
    naval_force_selection:"Plot a fleet move",naval_screening_force:"Choose a screening force",
    naval_entry_intent:"Declare war on entry?",naval_entry_response:"React to fleet entry",
    naval_screening_continuation:"Continue sailing?",politics_declaration_priority:"Declare first?",
    world_treaty_response:"Respond to a treaty",world_canal_permission:"Allow passage?",
    economy_rail_permission:"Approve a railroad?",world_winter_war:"Make peace with Finland?",
    politics_evolution:"Choose a capital",politics_chinese_liberation:"Who keeps this territory?",
    naval_retreat_or_continue:"Continue or retreat?",naval_scramble:"Scramble ships?",
    land_artillery_pairing:"Assign artillery support",land_blitz_pairing:"Choose blitz pairs",
    world_game_end_choice:"Roll for victory?",world_technology_bonus:"Advance a technology",
    world_home_fleet:"Place the captured ship",world_vichy_fleet:"Place a Vichy ship",
    world_allied_exit:"Withdraw from French territory",world_axis_exit:"Withdraw from Vichy",
    world_resistance:"Place resistance militia",world_relocation:"Choose a capital",
    world_controller:"Transfer control",world_transfer_minor:"Assign a new controller",world_leave_port:"Leave port",
};

function battleNotice(b){
    if(!b)return null;
    const offers=b.forced_retreat==null && b.stage==="retreat"?
        record.offers.filter(o=>snap.battles[o.params.battle]===b):[];
    return landBattleNotice(meta,b,offers);
}
function decisionTitle(prompt,notice){
    if(prompt==="land_retreat_or_continue" && notice?.forced)return "Retreat required";
    return decisions[prompt] || (prompt?pretty(prompt.replace(/^world_/,"")):"");
}
function decisionHint(prompt,rule) {
    if(prompt==="land_retreat_or_continue" && rule?.forced)
        return retreatSteps(snap.battles[snap.decisionBattle])||rule.reason;
    if (prompt.endsWith("_casualty_consent"))return "A dispute triggers a roll. The highest roller chooses the casualty.";
    if (prompt.endsWith("_casualty")) return orders.some(o=>o.action.params.targeted)?
        "Target selection. Choose which enemy unit takes the hit.":"Choose which unit takes this hit.";
    return ({
        land_retreat_destination:"Choose a friendly zone that an attacker entered from.",
        world_rail_access:"Permission applies to movement through your territory for this turn. You can grant it later even if you decline now.",
        world_objective_award:"Choose where to put the new pieces. Each bonus can be taken once.",
        naval_force_selection:"Add ships, then choose a route. You can still cancel.",
        naval_screening_force:"Only the selected ships fight. The rest wait for the sea to clear.",
        land_port_crew:"A lost militia leaves the ship in port until its crew is replaced.",
        naval_evacuation_flight:"Each aircraft can fight only one of these battles.",
        air_landing:"Choose a landing within your remaining range.",
        politics_declaration_priority:snap.declaration?
            nationName(snap.declaration.from)+" proposes war on "+nationName(snap.declaration.target)+". Declare first or pass.":
            "Declare war first or pass priority to the next nation.",
        economy_rail_permission:"The requesting nation pays for this railroad. Permission applies to construction only.",
    })[prompt] || "Select an order to review it before confirming.";
}
function orderIcon(a){
    const p=a.params;
    if(a.kind==="recruitment_roll" || a.kind==="recruitment_place_infantry")
        return pieceIcon(p.beneficiary==="vichy"?"foreign_legion":"infantry",p.beneficiary);
    if(a.kind==="recruitment_place_militia")return pieceIcon("militia",p.beneficiary);
    if(p.technology) {
        const [unlocked]=meta.tech[p.technology]?.unlocks||[];
        return pieceIcon(unlocked,a.nation);
    }
    const u=snap.units[p.unit]||snap.units[p.cargo]||snap.units[p.transport];
    const type=a.type||p.type||u?.type||snap.construction[p.project]?.type||snap.facilities[p.facility]?.type;
    return pieceIcon(type,u?.owner||a.nation);
}
function forces(label,ids) {
    const totals=new Map();
    const mixed=new Set(ids.map(id=>snap.units[id]?.owner).filter(Boolean)).size>1;
    for(const id of ids) {
        const u=snap.units[id];
        if(!u)continue;
        const name=(mixed?nationName(u.owner)+" ":"")+pieceLabel(u.type,piece(u.type))+(u.damage?" (damaged)":"");
        if(!totals.has(name))totals.set(name,{u,n:0});
        totals.get(name).n++;
    }
    const list=el("small","forces",label+" · ");
    if(!totals.size)list.append("None");
    for(const [name,{u,n}] of totals)
        list.append(el("span","force",pieceIcon(u.type,u.owner),(n>1?n+" × ":"")+name));
    return list;
}
// A battle can pause between decisions without a decisionBattle. Restore the
// window from the actual engagement, not the set of declared attacks.
const openings=new Set(["land_begin_battle","naval_begin_battle","air_begin_bombing","naval_begin_assault"]);
const advances=new Set([...openings,"land_progress_battle","naval_progress_battle",
    "naval_finish_battle","air_progress_mission","air_resume_bombing"]);
let combat=null,engagement=null,dismissed=null;

function closeBattle(){
    // Closing a preview does not mute the engagement once it actually starts.
    dismissed=engagement?.preview?null:engagement?.id;
    combat?.hide();
}
function showBattle(animate=false){
    if(!engagement || $("dialog").open)return;
    if(!combat)combat=battleWindow({meta,el,button,text,small,empty,
        onClose:closeBattle,onMap:id=>{closeBattle();inspect(id);}});
    dismissed=null;
    combat.update(engagement,battleChoices,animate,battleNotice(engagement.battle));
}
function updateBattle(previous,first){
    const prior=first?null:engagement;
    engagement=battleReport(prior,first?null:previous,record);
    // A manual close-out has already shown the result. A complete engagement
    // in a single automatic batch still needs its final screen.
    if(engagement?.ended && prior?.id===engagement.id && !engagement.newRolls.length &&
        ["finished","naval_complete"].includes(prior.battle.stage))engagement=null;
    if(!engagement){
        dismissed=null;combat?.hide();
    }else if(engagement.id!==dismissed && (prior!==engagement || !combat?.open())){
        showBattle(!first);
    }
}
function battleChoices(ranks,notice){
    const {id,battle:b,revision,ended}=engagement;
    const action=el("div","battleAction");
    if(ended || snap.terminal){
        const outcome=snap.land[b.zone]?.owner;
        const next=orders.find(o=>o.action.kind==="land_begin_battle" && snap.battles[o.action.params.battle]?.zone===b.zone);
        const change=b.raid && engagement.effects[0];
        const label=change || (outcome?zone(b.zone)+" · "+nationName(outcome):"Combat has ended");
        const follow=b.invasion && next && record.actingSeat===record.seat;
        action.append(el("b","",label),follow?button("Review land battle",()=>confirmOrder(next),"primary"):
            button("Done",closeBattle,"primary"));
        return action;
    }
    const mine=record.seat===record.actingSeat;
    const choices=orders.filter(o=>!o.action.interrupt && (o.action.params.battle===id ||
        (snap.decisionBattle===id && !o.action.params.battle)));
    const prompt=decisionTitle(snap.prompt,notice);
    if(!mine || !choices.length){
        const title=mine?"View the next orders":who(record.actingSeat)+" is deciding for "+nationName(snap.actor);
        action.append(el("div","grow",el("b","",title),prompt?small(prompt):null),
            button("View orders",()=>{closeBattle();showOrders();}));
        return action;
    }
    const owner=nationName(choices[0].action.nation);
    const losing=choices.every(o=>o.action.kind.endsWith("_casualty"));
    const ready=["finished","naval_complete"].includes(b.stage);
    const retreating=b.stage==="retreat_air" && !snap.prompt;
    const heading=el("div","battleQuestion",
        text((engagement.preview || ready || retreating?"National turn · "+nationName(snap.turn):
            (info.hotseat?"Playing as":"Your decision")+" · "+owner),"battleKicker"),
        el("b","",choices.some(o=>o.action.params.targeted)?"Choose one enemy unit":
            losing?"Assign one hit":prompt || (ready?"Battle resolved":retreating?"Retreat in progress":
                engagement.preview?"Ready to begin":"Continue combat")));
    if(notice?.forced && b.stage==="retreat"){
        const next=retreatSteps(b);
        if(next)heading.append(small(next));
    }
    const menu=el("div","battleOptions");
    action.append(heading,menu);
    const rows=orderRows(snap,choices);
    const eligible=new Map();
    const selectRow=(group)=>{
        if(pending || revision!==record.revision || !action.contains(menu))return;
        const o=group[0],a=o.action;
        if(advances.has(a.kind))return submit(o,revision,menu,1);
        // Keep declarations, payments and any special order review in the
        // regular dialog. A battle may be interrupted by other decisions.
        if(previewOrders.has(a.kind) || o.cost || quantityLimit(snap,a,group.length)>1)
            return confirmOrder(o,group);
        let chosen=o;
        const target=a.params.companion||a.params.unit;
        const detail=a.kind==="land_retreat_begin" && notice?.forced?retreatSteps(b):o.note;
        const note=el("div","battleChoiceName",el("b","",o.title),detail?small(detail):null);
        const review=el("div","battleReview",orderIcon(a),note);
        if(group.length>1){
            const names=Object.fromEntries(group.map(({action:{params:p}},i)=>{
                const u=snap.units[p.unit||p.companion];
                const info=u?[u.damage?"Damage "+u.damage:"",u.aboard?"Aboard "+piece(snap.units[u.aboard]?.type):"",
                    u.cargo?.length?"Carrying "+u.cargo.map(id=>piece(snap.units[id]?.type)).join(", "):"",
                    "Move "+u.move].filter(Boolean).join(" · "):"";
                return [i,"Piece "+(i+1)+" of "+group.length+(info?" · "+info:"")];
            }));
            review.append(select(names,0,i=>{
                chosen=group[Number(i)];
                highlight(chosen.action.params.companion||chosen.action.params.unit);
            },"Choose a piece"));
        }
        const back=button("Back",()=>{
            empty(action,heading,menu);highlight();menu.querySelector("button")?.focus({preventScroll:true});
        });
        const ok=button(losing?"Confirm one hit":"Confirm",()=>submit(chosen,revision,ok,1),"primary");
        highlight(target);
        empty(action,review,el("div","battleConfirm",back,ok));
        ok.focus({preventScroll:true});
    };
    const highlight=id=>{for(const row of ranks.values())row.classList.toggle("marked",!!id && ranks.get(id)===row);};
    for(const group of rows){
        const o=group[0],a=o.action;
        const title=ready && advances.has(a.kind)?"Finish battle":o.title;
        const item=button("",()=>selectRow(group),rows.length===1?"primary":"");
        item.dataset.battleOrder=a.kind;
        const unit=a.params.companion||a.params.unit;
        const u=snap.units[unit];
        const note=o.note!==zone(b.zone) && o.note!==owner+" · "+zone(b.zone)?o.note:"";
        const detail=group.length>1?(losing?"Choose 1 of ":"Choose from ")+group.length:note;
        empty(item,u?pieceIcon(u.type,u.owner):orderIcon(a),
            el("span","battleChoiceName",title,detail?small(detail):null));
        item.onfocus=item.onmouseenter=()=>highlight(unit);
        item.onblur=item.onmouseleave=()=>highlight();
        menu.append(item);
        if(a.kind.endsWith("_casualty") || a.kind==="land_pair_artillery"){
            for(const {action:{params:p}} of group){
                const row=ranks.get(p.companion||p.unit);
                if(row)eligible.set(row,eligible.has(row) && eligible.get(row)!==group?null:group);
            }
        }
    }
    for(const [row,group] of eligible)if(group){
        row.tabIndex=0;row.setAttribute("role","button");
        row.setAttribute("aria-label",group[0].title);
        row.classList.add("eligible");
        row.onclick=()=>selectRow(group);
        row.onkeydown=e=>{if(e.key==="Enter"||e.key===" "){e.preventDefault();row.click();}};
    }
    return action;
}

function retreatSteps(b){
    const units=b.attackers.filter(id=>!b.retreated_units?.includes(id)).map(id=>snap.units[id]).filter(Boolean);
    const aircraft=units.filter(u=>meta.units[u.type]?.classes.includes("aircraft"));
    const land=units.filter(u=>meta.units[u.type]?.classes.includes("land") && u.type!=="strategic_rocket");
    const mobile=land.filter(u=>!u.commitments?.some(k=>k==="airborne_assault" || k==="amphibious_assault"));
    const origins=b.retreatOrigins?.map(zone).filter(Boolean);
    const steps=[];
    if(mobile.length && origins?.length!==0){
        const target=origins?.length && origins.length<=3?new Intl.ListFormat("en",{type:"disjunction"}).format(origins):
            "a friendly zone the attack came from";
        const force=mobile.length===1 && ["artillery","infantry","cavalry","militia"].includes(mobile[0].type)?
            piece(mobile[0].type).toLowerCase():mobile.length===1?"ground unit":"ground units";
        steps.push("Move your "+force+" to "+target);
    }
    if(aircraft.length){
        const plane=aircraft.length===1 && aircraft[0].type==="fighter"?"fighter":"aircraft";
        steps.push((steps.length?"land":"Land")+" your "+plane);
    }
    const loss=land.length>mobile.length || (land.length && origins?.length===0);
    return [steps.length?steps.join(", then ")+".":"",loss?"Ground units unable to retreat are eliminated.":""].filter(Boolean).join(" ");
}

function combatSummary(b) {
    const who=b.invasion ? b.cargo : b.attackers;
    const dead=new Set([...(b.pending_dead||[]),...(b.naval_pending_dead||[]),...(b.air_pending_dead||[]),
        ...(b.airborne_return_fire||[]),...(b.retreated_units||[])]);
    const present=id=>!dead.has(id) && !b.naval_excluded?.[id] && !b.grounded?.[id];
    const notice=battleNotice(b);
    const title=[zone(b.zone),notice?.city?"City":null,notice?.count||(b.round?"Round "+b.round:null),b.surprise?"Surprise attack":null,
        b.landing?"Landing":null,b.airborne?"Airborne":null,b.attrition?"Attrition":null,
        b.context==="port_attack"?"Port attack":null].filter(Boolean).join(" · ");
    const box=el("div","battleBox",el("div","spread",el("b","",title),
        button("Locate",()=>{if($("dialog").open)closeDialog();board.center(b.zone);},"quiet")));
    if(notice?.reason)box.append(small(notice.reason+" "+notice.source));
    if(b.plan) {
        const screening=b.screening || [];
        const ships=b.fleet || b.selected || b.attackers;
        box.append(forces(screening.length?"Screening":"Selected",screening.length?screening:ships));
        if(screening.length)box.append(forces("Continuing",ships.filter(id=>!screening.includes(id))));
        if(b.reaction_units && snap.prompt==="naval_movement_reaction")
            box.append(forces("Responding",b.reaction_units));
        if(b.path)box.append(small(b.path.map(zone).join(" → ")));
        return box;
    }
    for (const [label,ids] of [["Attack",who],["Defense",b.defenders]]) {
        const list=ids?.filter(present)||[];
        if(list.length)box.append(forces(label,list));
    }
    if(b.amphibious_waiting?.length)box.append(forces("Aboard",b.amphibious_waiting));
    if(b.waiting?.length)box.append(forces("Waiting for the screen",b.waiting));
    const id=snap.decisionBattle;
    if(id && snap.battles[id]===b) {
        const rolls=record.recent.flatMap(entry=>entry.events).filter(r=>r.battle===id &&
            (r.fire || r.contestants) && r.round===b.round);
        if(rolls.length){
            const dice=details(b.round?"Round "+b.round+" rolls":"Battle rolls");
            for(const r of rolls){
                dice.append(el("b","fireHead",rollLabel(r)));
                r.fire?.forEach((shot,i)=>dice.append(firingLine(shot,r.values[i])));
            }
            box.append(dice);
        }
    }
    return box;
}

// Single-stack and prompted orders respect the list filters. A group
// selected directly on the board uses the full legal movement menu.
const routed=new Set(["movement_route","air_fly","air_support","air_ground_attack","air_assault",
    "air_land","air_land_noncombat","air_bomb","air_start_patrol","air_blitz","naval_declare_assault",
    "air_artillery_city_bomb","land_declare_attrition",
    "naval_route","naval_air_attack","naval_port_attack","naval_carrier_land","naval_unload","air_unload",
    "naval_retreat_unit","land_retreat_unit","world_special_sailing","world_border_clash","world_annex"]);
let destinationOrders=new Map();
function markDestinations(list) {
    destinationOrders=new Map();
    if (seatFilter||snap.prompt==="naval_force_selection" || snap.prompt==="air_landing")
        for(const o of list){
            const z=meta.zones[o.end]?o.end:snap.units[o.end]?.zone;
            if(!routed.has(o.action.kind)||!z||z===o.start)continue;
            if(!destinationOrders.has(z))destinationOrders.set(z,[]);
            destinationOrders.get(z).push(o);
        }
    board.destinations(new Map(Array.from(destinationOrders,([z,rows])=>[z,rows.length])));
    const hint=$("targetHint");
    if(hint)hint.textContent=destinationOrders.size?"Select a green destination or choose an order.":"";
}
function pickZone(id,stack,site) {
    if(building){
        if($("gameBody").classList.contains("bigMap"))toggleMap();
        if(!building.targets.has(id))return notify("Choose a highlighted zone or use the list.");
        return chooseSite(id);
    }
    const list=destinationOrders.get(id);
    if(!list || tab!=="Orders"){
        if(stack && orders.some(o=>Object.values(o.action.params).flat().some(u=>stack.ids.includes(u)))){
            if($("gameBody").classList.contains("bigMap"))toggleMap();
            return showOrders(id,stack.ids);
        }
        inspect(id,false);
        if(stack || site){
            const row=Array.from($("pane").querySelectorAll(".stack")).find(r=>
                stack?r.dataset.first===stack.ids[0]:r.dataset.facility===site);
            row?.classList.add("picked");
            row?.scrollIntoView({block:"nearest"});
            if(stack)board.emphasize(stack.ids);
        }
        return;
    }
    if(pending)return;
    if(movement?.enabled && seatFilter && movement.quickPick(id,seatFilter,list))return;
    const rows=orderRows(snap,list);
    if (rows.length===1)return confirmOrder(rows[0][0],rows[0]);
    const buttons=rows.map(matches=>{
        const o=matches[0];
        const choice=button("",()=>confirmOrder(o,matches),"order");
        empty(choice,orderIcon(o.action),el("span","grow",o.title,small(o.note)),matches.length>1?text("×"+matches.length,"badge"):null);
        choice.onmouseenter=choice.onfocus=()=>board.preview(o.route);
        return choice;
    });
    explain("Orders to "+zone(id),el("div","routeChoice",...buttons));
}
function inspect(id,move=true) {
    if(!meta.zones[id])return;
    movement?.clear();
    building=null;
    selected=id;board.focus(id);board.preview([]);
    if(move)board.center(id);
    if ($("gameBody").classList.contains("bigMap"))toggleMap();
    $("layers").hidden=true;$("matches").hidden=true;
    query="";category="";payer="";
    tab="Zone";seatFilter=null;$("pane").scrollTop=0;render();
}
function showOrders(id="",stack=null) {
    movement?.clear();
    building=null;
    selected=id||null;board.focus(selected);
    category="";query="";payer="";seatFilter=stack;tab="Orders";render();
    $("pane").scrollTop=0;
}
function openMovement(){
    if($("gameBody").classList.contains("bigMap"))toggleMap();
    selected=null;seatFilter=null;query="";category="";payer="";tab="Orders";
    board.focus(null);board.clearHover();board.preview([]);
    render();$("pane").scrollTop=0;
}

async function submitMove(command){
    if(pending || !movement.enabled)return;
    const revision=record.revision;
    pending=true;
    try{
        const result=await api("order",{revision,position:snap.key,...command});
        if(result.revision!==revision){
            selected=null;seatFilter=null;board.focus(null);
            await refresh(false,result.update);
        }
        online=true;
        return result;
    }catch(e){
        notify(e.message,true);
        try{await refresh();}catch{online=false;}
    }finally{pending=false;}
}
function renderTicker() {
    const latest=record.recent[0];
    const ticker=$("ticker");
    if(!ticker.children.length)empty(ticker,text(""),
        button("Last roll",()=>showRolls(lastRoll.events,{history:lastRoll}),"lastRoll"),text(""));
    const [summary,last,status]=ticker.children;
    summary.textContent=latest?"#"+latest.revision+"   "+summarize(meta,snap,latest):"July 1936 · Germany opens the game";
    last.hidden=!lastRoll;
    if(lastRoll)last.title=[...new Set(lastRoll.events.map(rollName))].join(" · ");
    status.className="tag"+(online?"":" off");
    status.textContent=online?"●  Connected · "+record.revision:"Reconnecting…";
}
function updateTab(next){
    movement?.clear();
    if(building){building=null;board.focus(selected);}
    board.placing=null;
    tab=next;query="";category="";payer="";seatFilter=null;
    if (next==="Orders"&&snap.prompt) {selected=null;board.focus(null);}
    board.preview([]);
    render();$("pane").scrollTop=0;
}
function render() {
    board.emphasize(seatFilter);
    $("gameBody").classList.toggle("buying",tab==="Orders" && productionMenu());
    const mine=record.actingSeat===record.seat, yourTurn=mine&&!snap.terminal;
    const title=snap.terminal?victoryLabel(snap.score.winner):info.hotseat?"Hotseat · "+nationName(snap.actor):
        (yourTurn?"Your move · ":"")+nationName(snap.turn);
    document.title=title+" · "+dateLabel(snap.date)+" · World";
    $("round").textContent="Round "+snap.round;$("date").textContent=dateLabel(snap.date);
    empty($("active"),marker(nationInk(snap.turn),"marker"),
        el("div","grow",small(snap.terminal?"Final position":"National turn"),el("strong","",nationName(snap.turn))));
    empty($("scores"),...["axis","allies","comintern"].map(side=>{
        const b=button("",()=>updateTab("Score"));
        empty(b,marker(colors[side]),text(pretty(side),"longTitle"),
            text(({axis:"Ax",allies:"Al",comintern:"Co"})[side],"shortTitle"),el("b","",snap.score.totals[side]));
        b.setAttribute("aria-label",pretty(side)+" "+snap.score.totals[side]+" points");return b;
    }));
    $("people").textContent=loginName;
    if(info.hotseat)$("people").title="Hotseat controls and table rulings";
    empty($("phases"),...Object.entries(phases).map(([id,title],i)=>{
        const item=el("div","phase"+(snap.phase===id?" now":""),el("i","",String(i+1)),
            text(title,"longTitle"),text(shortPhases[i],"shortTitle"));
        return item;
    }));
    const currentFight=snap.battles[snap.decisionBattle],rule=battleNotice(currentFight);
    const head=snap.terminal?victoryLabel(snap.score.winner):snap.prompt?
        decisionTitle(snap.prompt,rule):phases[snap.phase];
    const extra=snap.turn==="germany" && snap.world.blitzkrieg===snap.round ?
        " · Blitzkrieg "+(snap.world.sequence_two===snap.round?"2":"1")+"/2":"";
    const status=snap.terminal?"Game over":(info.hotseat?"Playing as":yourTurn?"Your decision":who(record.actingSeat)+" to act")+" · "+nationName(snap.actor)+extra;
    const instruction=movement?.size?"Choose a green zone. Units that can’t reach it stay behind.":
        movement?.enabled?"Hold the right mouse button and drag a box to select units. Left-drag a stack to move it.":
        building?"Review the location and cost before confirming.":snap.terminal?"Final scores are recorded.":snap.prompt?
        (yourTurn?decisionHint(snap.prompt,rule):"Waiting for "+who(record.actingSeat)+"."):
        yourTurn?hints[snap.phase]:host?"You are watching the game.":"You can inspect the board and make eligible interruptions.";
    empty($("panelHeading"),text(status,"tag"),el("h2","",head),el("p","",instruction));
    if(engagement && !engagement.preview)
        $("panelHeading").append(button("Battle board · "+zone(engagement.battle.zone),()=>showBattle(),"battleOpen"));
    const tabs=["Orders","Zone","Nations","Score","Log"];
    empty($("tabs"),...tabs.map(name=>{
        const b=button(name,()=>updateTab(name),tab===name?"now":"");
        b.setAttribute("aria-pressed",String(name===tab));return b;
    }));
    const selection=$("selection");
    empty(selection);
    if(tab!=="Orders")markDestinations([]);
    if(tab==="Orders" && selected && !building) {
        const unit=seatFilter?.map(id=>snap.units[id]).find(Boolean);
        const hint=text("","targetHint");hint.id="targetHint";
        empty(selection,el("div","spread",el("span","",unit?piece(unit.type)+" · "+zone(selected):"Near "+zone(selected),hint),
            button("All zones ×",()=>showOrders())));
    }
    const notice=$("turnNotice");
    const activeCountry=snap.nations[snap.actor];
    if(snap.terminal)empty(notice,text(victoryLabel(snap.score.winner)));
    else if(activeCountry?.cash!=null)empty(notice,marker(nationInk(snap.actor)),el("b","",nationName(snap.actor)),
       text(activeCountry.cash+" IPP  ·  "+activeCountry.income+" income"));
    else empty(notice,text(status));
    empty($("filters"));board.preview([]);
    if(tab==="Orders" && !building && !movement?.size)orderFilters();
    renderPane();
    renderFooter();
    if(snap.prompt && yourTurn && tab==="Orders")$("pane").scrollTop=0;
    renderTicker();
}

function renderFooter(){
    const mine=record.actingSeat===record.seat;
    const phaseAction=orders.find(o=>o.action.kind==="end_phase");
    const research=orders.filter(o=>o.action.kind==="economy_finish_research");
    const footer=$("phaseActions");
    footer.classList.toggle("researchActions",researchPicks.size>0);
    if (host)empty(footer,button("Manage invitations",async()=>{
        lobby=await api("lobby");$("game").hidden=true;$("welcome").hidden=false;record=null;snap=null;showLobby();
    },"primary"));
    else if(snap.terminal)empty(footer,text("Game complete"),button("Final score",()=>updateTab("Score"),"primary"));
    else if(!mine)empty(footer,small("Waiting for "+who(record.actingSeat)),
        orders.length?button(orders.length+" interrupts",()=>showOrders()):null);
    else if(building)empty(footer,text(building.first.label+" · "+snap.nations[building.first.action.nation].cash+" IPP"),
        button("Cancel build",backToCatalog));
    else if(movement?.size)empty(footer,small("Choose a destination on the map or in the list."));
    else if(rollingResearch)empty(footer,text("Rolling research dice…"));
    else if(researchPicks.size){
        const picks=Array.from(researchPicks);
        const limit=rollsLeft(researchNation),revision=record.revision;
        const clear=button("Clear",()=>{researchPicks.clear();updateResearch();},"quiet");
        const roll=button("Roll "+picks.length+" "+(picks.length===1?"die":"dice"),
            ()=>rollResearch(picks,revision),"primary");
        const count=text(picks.length+" of "+limit+" selected");
        count.setAttribute("role","status");
        empty(footer,count,clear,roll);
    }else if (phaseAction||research.length) {
        const next=phaseAction||research.find(o=>o.action.nation===payer)||research[0];
        const id=next.action.nation;
        const title=phaseAction ? (snap.phase==="place_units"?"End turn":"End phase"):
            "Skip research"+(research.length>1||id!==snap.turn?" · "+nationName(id):"");
        empty(footer,text((snap.nations[id]?.cash??"—")+" IPP"),button(title,()=>confirmOrder(next),"primary"));
    }else empty(footer,small(snap.prompt?"Decision required":"Complete required orders first"),
        button("View orders",()=>showOrders()));
}

// An already running host can still offer the earlier per-factory menu.
// Keep its original indices and prefer the bonus die when it is available.
function visibleOffers(offers){
    const choices=new Map(),list=[];
    for(const a of offers){
        if(!researchOrder(a)){list.push(a);continue;}
        const id=a.nation+":"+a.params.technology;
        if(!choices.has(id)){choices.set(id,list.length);list.push(a);}
        else if(a.kind==="world_research")list[choices.get(id)]=a;
    }
    return list;
}

function rollsLeft(nation){
    const bonus=nation===snap.turn && orders.some(o=>o.action.kind==="world_research")?snap.world.extra_research:0;
    const left=(snap.nations[nation].research||0)+(bonus||0);
    return Math.min(left,orders.filter(o=>researchOrder(o.action)&&o.action.nation===nation).length);
}

function updateResearch(){
    const full=researchPicks.size>=rollsLeft(researchNation);
    for(const row of $("pane").querySelectorAll(".technologyChoice")){
        const on=researchPicks.has(row.dataset.technology);
        row.setAttribute("aria-pressed",String(on));
        row.disabled=rollingResearch || (!on && full);
    }
    renderFooter();
}

function researchChoice(o){
    const id=o.action.params.technology;
    const toggle=button("",()=>{
        if(pending)return;
        if(!researchPicks.delete(id))researchPicks.add(id);
        updateResearch();
    },"order technologyChoice");
    toggle.dataset.technology=id;
    toggle.dataset.order=o.action.kind;
    toggle.setAttribute("aria-pressed",String(researchPicks.has(id)));
    toggle.disabled=rollingResearch;
    const check=el("i","check","✓");
    check.setAttribute("aria-hidden","true");
    empty(toggle,check,orderIcon(o.action),el("span","grow",el("b","",o.title),small(o.note)),text(o.cost,"cost"));
    const info=button("i",()=>explain(o.title,technologyInfo(id,o.action.nation),line("Roll needed",o.cost),
        el("div","dialogActions",button("Done",closeDialog,"primary"))),"technologyInfo");
    info.setAttribute("aria-label","About "+o.title);
    info.title=meta.tech[id].summary;
    return el("div","technologyRow",toggle,info);
}

// One confirmation, one ordinary saved order per die. Never reuse a menu
// index across rolls or retry a failed request that may have already rolled.
async function rollResearch(picks,revision){
    if(pending || !picks.length || revision!==record.revision)return;
    const {turn,date}=snap,nation=researchNation;
    const results=[];
    let error="";
    pending=rollingResearch=true;
    updateResearch();
    try {
        for(const id of picks){
            if(record.revision!==revision || snap.turn!==turn || snap.date!==date ||
                snap.terminal || snap.prompt || snap.phase!=="production" || record.seat!==record.actingSeat)
                throw new Error("The position changed. Review the remaining choices.");
            const current=orders.find(o=>researchOrder(o.action) && o.action.nation===nation &&
                o.action.params.technology===id);
            if(!current)throw new Error(piece(id)+" is no longer available.");
            const result=await api("order",{revision,index:current.action.index,position:snap.key});
            revision=result.revision;
            await refresh(false,result.update,results);
            if(result.events.length!==1 || result.events[0].technology!==id)
                throw new Error("Another event interrupted research.");
        }
        online=true;
    } catch(e) {
        error=e.message+" Check the log before rolling again.";
        try {await refresh(false,null,results);}catch{online=false;}
    } finally {
        pending=rollingResearch=false;
        researchPicks.clear();
        if(record){
            query="";category="";payer="";render();$("pane").scrollTop=0;
        }
    }
    if(!record)return;
    if(!results.length)return notify(error,true);
    showRolls(results,{caption:nationName(nation)+" · Production",error});
}

function productionOrder(a,b){
    const rank=name=>{
        const index=productionGroups.indexOf(name);
        return index>=0?index:productionGroups.length+Number(name.includes("interrupt"));
    };
    return rank(a)-rank(b);
}

const categoryIcons={"Land units":"infantry","Aircraft & rockets":"fighter",Ships:"battleship",
    Facilities:"major_factory",Upgrades:"motorized_infantry",Construction:"major_shipyard",
    Repairs:"major_dockyard","Lend-lease":"naval_transport"};

function orderSection(heading,rows,box,expanded,kind="production"){
    const group=el("details",kind+"Group");
    const icon=kind==="production"?pieceIcon(categoryIcons[heading],snap.actor):null;
    const title=el("summary","",icon,text(heading,"grow"));
    title.setAttribute("aria-label",heading);
    const rolls=heading==="Research" && researchNation?rollsLeft(researchNation):null;
    const count=rolls===null?rows.length:rolls+" research roll"+(rolls===1?"":"s")+" left";
    if(kind==="diplomacy" && rows[0][0].action.interrupt)
        title.title="Available during another player’s turn.";
    title.append(text(count,rolls===null?"groupCount":"rollCount"));
    const description=rolls===null?count+(count===1?" choice":" choices"):count;
    title.setAttribute("aria-description",title.title?description+". "+title.title:description);
    group.append(title,box);
    group.dataset.group=heading;
    group.open=expanded || openSection[kind]===heading;
    // Searching opens all matches. In the full menu only the current
    // category expands, so the next choice stays within easy reach.
    if(expanded)return group;
    group.name=kind;
    // A filter can rebuild the list before the browser dispatches the
    // deferred toggle event. Remember the selection on activation.
    title.onclick=()=>{openSection[kind]=group.open?"":heading;};
    group.ontoggle=()=>{
        // Factories starts open inside a closed Facilities section. Its
        // initial toggle must not scroll the first purchases out of view.
        if(!group.isConnected || !group.open || group.closest("details:not([open])"))return;
        const pane=$("pane");
        const rect=group.getBoundingClientRect(),view=pane.getBoundingClientRect();
        const parent=kind==="production"?null:group.parentElement.closest(".productionGroup");
        const sticky=parent?.firstElementChild;
        const inset=sticky && getComputedStyle(sticky).position==="sticky"?sticky.offsetHeight:0;
        if(rect.height && (rect.bottom>view.bottom || rect.top<view.top+inset)){
            // Keep the other headings in reach if the first choice fits too.
            const start=parent?.getBoundingClientRect().top;
            const first=box.querySelector("button");
            const fits=first && first.getBoundingClientRect().bottom-start<=view.height;
            const top=parent && fits?start:rect.top-inset;
            pane.scrollTop+=top-view.top;
        }
    };
    return group;
}

function facilityList(box,rows){
    const groups=new Map();
    for(const matches of rows){
        const name=facilityFamily(matches[0].type);
        if(!groups.has(name))groups.set(name,[]);
        groups.get(name).push(matches);
    }
    for(const [name,items] of groups){
        const choices=el("div","facilityList",...items.map(facilityChoice));
        const expanded=!!query.trim() || groups.size===1;
        box.append(orderSection(name,items,choices,expanded,"facility"));
    }
}

function facilityChoice(matches){
    const first=matches[0],{action:a}=first;
    const sites=constructionSites(matches);
    const price=purchasePrice(matches);
    const subtitle=(snap.turn==="great_britain" || a.nation!==snap.turn?first.label+" · ":"")+
        (sites.size===1?zone(a.params.zone):sites.size+" locations");
    const item=button("",()=>{
        if(pending)return;
        building={revision:record.revision,first,sites,price,location:"",filter:"",scroll:$("pane").scrollTop};
        render();$("pane").scrollTop=0;
        $("filters").querySelector("button")?.focus({preventScroll:true});
    },"order facilityChoice");
    item.dataset.build=a.type;item.dataset.nation=a.nation;
    empty(item,orderIcon(a),el("span","grow",el("b","",piece(a.type)),small(subtitle)),
        text(price,"cost"),text("›","next"));
    return item;
}

function backToCatalog(){
    const {first,scroll}=building;
    building=null;
    board.focus(selected);
    render();
    $("pane").scrollTop=scroll;
    const item=Array.from($("pane").querySelectorAll(".facilityChoice")).find(btn=>
        btn.dataset.build===first.type && btn.dataset.nation===first.action.nation);
    item?.focus({preventScroll:true});
}

function backFromSite(){
    if(!building.location)return backToCatalog();
    const previous=building.location;
    building.location="";
    renderSites();
    $("pane").scrollTop=building.listScroll;
    $("pane").querySelector('[data-site="'+previous+'"]')?.focus({preventScroll:true});
}

function chooseSite(id){
    if(pending || !building || building.revision!==record.revision)return;
    const choices=building.targets.get(id);
    if(!choices)return;
    if(building.location){
        // Clicking a sea selects its individual access. A facility with
        // two accesses is always an explicit choice in the list.
        const single=purchaseOptions(choices.filter(o=>!o.action.params.border2));
        if(single.length===1)return confirmOrder(single[0][0],single[0]);
        return notify("Choose a sea access option from the list.");
    }
    const options=purchaseOptions(choices);
    if(options.length===1){
        board.center(id);
        return confirmOrder(options[0][0],options[0]);
    }
    building.listScroll=$("pane").scrollTop;
    building.location=id;
    board.center(id);
    renderSites();$("pane").scrollTop=0;
    $("filters").querySelector("button").focus({preventScroll:true});
}

function renderSites(){
    const {first,sites,location,filter}=building;
    const {action:a}=first;
    const pane=$("pane"),name=piece(a.type);
    const back=button(location?"‹ Locations":"‹ Facilities",backFromSite,"quiet");
    const heading=el("div","buildHeading",back,orderIcon(a),el("b","grow",name),
        location?null:text(building.price,"cost"));
    const search=el("input");
    search.type="search";search.placeholder="Find a location";search.value=filter;
    search.setAttribute("aria-label","Filter building locations");
    empty($("filters"),heading,!location && sites.size>6?search:null);
    const show=()=>{
        const targets=new Map();
        building.targets=targets;
        empty(pane);
        board.focus(location||null);board.preview([]);
        const rows=[];
        if(!location){
            const sorted=[...sites].sort(([x],[y])=>zone(x).localeCompare(zone(y)));
            for(const [id,choices] of sorted){
                if(!zone(id).toLowerCase().includes(building.filter.trim().toLowerCase()))continue;
                targets.set(id,choices);
                const row=button("",()=>chooseSite(id),"order buildSite");
                row.dataset.site=id;
                const note=siteSummary(choices);
                empty(row,marker(nationInk(snap.land[id]?.owner)),el("span","grow",el("b","",zone(id)),note?small(note):null),
                    text("›","next"));
                row.onmouseenter=row.onfocus=()=>board.preview([id]);
                row.onmouseleave=row.onblur=()=>board.preview([]);
                rows.push(row);
            }
            pane.append(el("p","sitePrompt","Choose a location here or a green zone on the map."));
            if(!rows.length)pane.append(small("No matching location."));
        }else{
            const choices=sites.get(location);
            const instruction=a.type==="railroad"?"Choose the other end of the track.":
                a.type==="fortification"?"Choose the border to defend.":
                a.type==="coastal_artillery"?"Choose the sea zone to defend.":"Choose sea access.";
            pane.append(el("div","sitePrompt",el("b","",zone(location)),small(instruction)));
            for(const options of purchaseOptions(choices)){
                const o=options[0];
                const p=o.action.params;
                for(const id of [p.border,p.border2].filter(Boolean)){
                    if(!targets.has(id))targets.set(id,[]);
                    targets.get(id).push(...options);
                }
                const row=button("",()=>confirmOrder(o,options),"order buildFacing");
                const method=options.length>1?"Choose payment plan":paymentMethod(p.price);
                empty(row,el("span","grow",el("b","",facingName(o)),method?small(method):null),text(purchasePrice(options),"cost"));
                row.onmouseenter=row.onfocus=()=>board.preview(o.route);
                row.onmouseleave=row.onblur=()=>board.preview([]);
                rows.push(row);
            }
        }
        pane.append(...rows);
        board.destinations(new Map(Array.from(targets,([id,choices])=>[id,choices.length])),true);
    };
    search.oninput=()=>{building.filter=search.value;show();pane.scrollTop=0;};
    show();
}

function siteSummary(choices){
    if(choices.length===1)return facingName(choices[0]);
    const borders=new Set(choices.map(o=>[o.action.params.border,o.action.params.border2].filter(Boolean).join("/")));
    if(borders.size===1)return [facingName(choices[0]),choices.length+" payment plans"].filter(Boolean).join(" · ");
    const type=choices[0].type;
    const label=type==="fortification"?"borders":type==="railroad"?"connections":"sea access options";
    return borders.size+" "+label;
}

function facingName(o){
    const {kind,params:p}=o.action;
    const borders=[p.border,p.border2].filter(Boolean).map(zone).join(" and ");
    if(!borders)return "";
    if(kind==="economy_request_rail")return "Request track to "+borders;
    if(o.type==="railroad")return "Track to "+borders;
    return (["fortification","coastal_artillery"].includes(o.type)?"Facing ":"Access to ")+borders;
}

function repairChoice(matches){
    const o=matches[0],a=o.action;
    const row=button("",()=>confirmOrder(o,matches),"order");
    row.dataset.order=a.kind;
    const note=[a.nation!==snap.turn?o.label:"",repairLocation(meta,snap,a.params)].filter(Boolean).join(" · ");
    const amounts=matches.map(o=>o.action.params.damage);
    empty(row,orderIcon(a),el("span","grow",el("b","",o.title),note?small(note):null),
        text(Math.min(...amounts)+"–"+Math.max(...amounts)+" damage","badge"));
    return row;
}

function orderFilters(){
    const available=orders.filter(v=>v.action.kind!=="end_phase" && v.action.kind!=="economy_finish_research");
    const groups={},countries={};
    const menu=productionMenu()?orderRows(snap,available,true).map(row=>row[0]):available;
    for(const o of menu) {
        groups[o.group]=(groups[o.group]||0)+1;
        countries[o.action.nation]=o.label;
    }
    if(!(category in groups))category="";
    if(!(payer in countries))payer="";
    if(available.length<=6&&!selected&&!query&&!category&&!payer)return;
    const search=el("input");search.type="search";search.placeholder="Find orders, units or places";search.value=query;
    search.setAttribute("aria-label","Filter orders");
    search.oninput=()=>{query=search.value;renderOrders();$("pane").scrollTop=0;};
    const names=Object.keys(groups);
    if(productionMenu())names.sort(productionOrder);
    const groupChoices=Object.fromEntries(names.map(k=>[k,k+" ("+groups[k]+")"]));
    const row=el("div","flex",
        select({"":"All orders",...groupChoices},category,v=>{category=v;renderOrders();$("pane").scrollTop=0;},"Order category"),
        Object.keys(countries).length>1?select({"":"All nations",...countries},payer,v=>{payer=v;renderOrders();$("pane").scrollTop=0;},"Order nation"):null);
    empty($("filters"),row,search);
}
const tasks={
    place:"Place completed purchases and upgrades.",
    aid:"Finish the available lend-lease deliveries.",
    captures:"Roll for ships in captured ports.",
    expedition:"Send the expedition.",
    battles:"Resolve the remaining battles.",
    convoys:"Resolve the remaining convoy raids.",
    screen:"Finish the flight after screening.",
    withdraw:"Leave the transferred territory.",
    militia:"Unload militia in their home country.",
    flight:"Land the aircraft or complete its mission.",
    deck:"Find room for all aircraft. A carrier may need to move.",
    patrol:"Move a carrier so all patrol aircraft can land.",
};
function phaseIssues(){
    const issues=snap.required?.filter(w=>tasks[w.reason])||[];
    if (!issues.length || snap.prompt || record.actingSeat!==record.seat)return null;
    const box=el("div","obligations",el("b","","Before ending this phase"));
    for(const key of new Set(issues.map(i=>i.reason))){
        const rows=issues.filter(w=>w.reason===key && w.unit);
        const groups=new Map();
        for(const r of rows){
            const u=snap.units[r.unit];
            const title=piece(u.type)+" · "+zone(u.zone);
            if(!groups.has(title))groups.set(title,[]);
            groups.get(title).push(r.unit);
        }
        box.append(el("p","",tasks[key]));
        for (const [name,ids] of groups){
            const k=snap.units[ids[0]].zone;
            box.append(button((ids.length>1?ids.length+" × ":"")+name,()=>{board.center(k);inspect(k,false);},"quiet"));
        }
    }
    return box;
}
const orderTitle=o=>o.action.kind==="economy_purchase" || o.action.kind==="economy_advance"?
    pieceLabel(o.type,o.title):o.title;

function orderButton(matches,catalog){
    const o=matches[0],a=o.action;
    if(catalog && isSiteOrder(a))return facilityChoice(matches);
    if(catalog && a.kind==="economy_repair" && matches.length>1)return repairChoice(matches);
    const order=button("",()=>confirmOrder(o,matches),"order");
    order.dataset.order=a.kind;
    const plans=catalog && a.kind==="economy_purchase" && matches.length>1;
    const includeName=(a.nation!==snap.turn||a.interrupt||catalog && snap.turn==="great_britain") && !o.note.startsWith(o.label+" · ");
    const detail=plans?"Choose payment plan":o.note;
    const note=(includeName?o.label+(detail?" · ":""):"")+detail;
    empty(order,orderIcon(a),el("span","grow",el("b","",orderTitle(o)),note?small(note):null),
        !plans&&matches.length>1?text("×"+matches.length,"badge"):null,o.cost?text(plans?purchasePrice(matches):o.cost,"cost"):null);
    order.onmouseenter=order.onfocus=()=>board.preview(o.route);
    order.onmouseleave=order.onblur=()=>board.preview([]);
    return order;
}

function diplomacyList(box,rows){
    for(const [name,items] of diplomacyGroups(rows)){
        const choices=el("div","diplomacyOrders");
        const nations=new Map();
        for(const matches of items){
            const o=matches[0],a=o.action;
            if(a.kind==="politics_declare_war"){
                // Several nations may declare on the same target in hotseat.
                // Each button keeps the original declaring nation's order.
                if(!nations.has(a.nation)){
                    const targets=el("div","warTargets");
                    const country=el("div","warNation",marker(nationInk(a.nation)),o.label);
                    const group=el("section","declarations",country,targets);
                    group.setAttribute("aria-label",o.label);
                    choices.append(group);
                    nations.set(a.nation,targets);
                }
                const choice=button(nationName(a.params.target),()=>confirmOrder(o,matches),"warTarget");
                choice.dataset.order=a.kind;
                choice.dataset.nation=a.nation;
                choice.dataset.target=a.params.target;
                choice.setAttribute("aria-label",o.label+" · "+o.title);
                choice.title=o.label+" · "+o.title;
                nations.get(a.nation).append(choice);
            }else if(a.kind==="world_offer_pact"){
                const choice=button("",()=>confirmOrder(o,matches),"order");
                choice.dataset.order=a.kind;
                const to=nationName(a.params.to),treaty=treatyName(a.params.treaty);
                choice.setAttribute("aria-label",o.label+" · Offer "+treaty+" to "+to);
                empty(choice,marker(nationInk(a.nation)),el("span","grow",
                    el("b","",o.label+" → "+to),small(treaty)));
                choices.append(choice);
            }else choices.append(orderButton(matches,false));
        }
        const term=query.trim().toLowerCase();
        const expanded=!!(payer || selected || term && term!=="diplomacy");
        box.append(orderSection(name,items,choices,expanded,"diplomacy"));
    }
}

function renderOrders(){
    const pane=$("pane");
    if(building)return renderSites();
    if(movement?.size)return movement.panel();
    const catalog=productionMenu();
    const term=query.trim().toLowerCase();
    const visible=orders.filter(order=>{
        const a=order.action;
        if (a.kind==="end_phase" || a.kind==="economy_finish_research")return false;
        if (category&&order.group!==category)return false;
        if (payer&&a.nation!==payer)return false;
        if (selected&&!order.related.has(selected))return false;
        if (seatFilter && !Object.values(a.params).flat().some(id=>seatFilter.includes(id))) return false;
        return !term || order.query.includes(term) || shipCode(order.type).toLowerCase()===term ||
            (isSiteOrder(a) && facilityFamily(a.type).toLowerCase().includes(term));
    });
    markDestinations(visible);
    empty(pane);
    if(!query && !category && !payer && !seatFilter)movement?.history(pane,selected);
    const b=snap.battles[snap.decisionBattle];
    if(b)pane.append(combatSummary(b));
    const required=phaseIssues();
    if(required)pane.append(required);
    if(researchNation && !snap.prompt && record.actingSeat===record.seat && !visible.some(o=>researchOrder(o.action))){
        const count=rollsLeft(researchNation);
        const name=snap.turn==="great_britain"?"Commonwealth · ":"";
        const message=button("Show technologies",()=>{openSection.production="Research";showOrders();},"quiet");
        pane.append(el("div","researchCount",el("b","",name+count+" research roll"+(count===1?"":"s")+" left"),message));
    }
    if (snap.remaining && !snap.prompt && record.actingSeat===record.seat) {
        const {rail,naval}=snap.remaining;
        const capacity=details("Strategic moves left · "+naval+" naval",
            ...Object.entries(rail).map(([id,left])=>line(railName(id),left)),
            small("Rail and river moves use one place in every region crossed. A major factory uses two. A ship and each passenger count separately."));
        capacity.className="allowances";
        capacity.open=railExpanded;
        capacity.ontoggle=()=>{if(capacity.isConnected)railExpanded=capacity.open;};
        pane.append(capacity);
    }
    const due=Object.keys(snap.world).filter(key=>key.startsWith("landing_due:"));
    if (due.length && snap.actor==="japan" && snap.phase==="combat_movement")
        pane.append(el("div","note","Declare the surprise landing first · "+[...new Set(due.map(id=>zone(snap.world[id])))].join(", ")));
    if (!visible.length){
        pane.append(el("div","box",el("h3","","No matching orders"),
            el("p","muted",selected||query||category||payer?"Clear the filters to see every option.":record.actingSeat!==record.seat?
            "Other players are deciding. The board, nations and journal remain available.":"Advance the phase when ready."),
            selected||query||category||payer?button("Reset filters",()=>showOrders()):null));
        return;
    }
    const grouped=new Map();
    for (const item of visible) {
        const heading=item.group+(item.action.interrupt && item.group!=="Diplomacy"?" · interrupt":"");
        if(!grouped.has(heading))grouped.set(heading,[]);
        grouped.get(heading).push(item);
    }
    const interruptOnly=heading=>grouped.get(heading).every(o=>o.action.interrupt);
    const headings=Array.from(grouped.keys()).sort(catalog?productionOrder:
        (a,b)=>Number(interruptOnly(a))-Number(interruptOnly(b)));
    for(const heading of headings) {
        const list=grouped.get(heading);
        const rows=orderRows(snap,list,catalog);
        const box=el("section","orderGroup");
        if(catalog){
            const expanded=!!(query.trim() || category || selected || headings.length===1 || (payer && heading==="Diplomacy"));
            const group=orderSection(heading,rows,box,expanded);
            pane.append(group);
        }else{
            box.append(el("h3","",heading+" · "+list.length));
            pane.append(box);
        }
        if(heading==="Diplomacy" && !snap.prompt){
            diplomacyList(box,rows);
            continue;
        }
        if(list.every(o=>researchOrder(o.action))){
            box.append(...list.map(researchChoice));
            continue;
        }
        if(catalog && list.every(o=>isSiteOrder(o.action))){
            facilityList(box,rows);
            continue;
        }
        let rendered=0;
        const more=()=>{
            const chunk=rows.slice(rendered,rendered+60);
            for(const matches of chunk)box.append(orderButton(matches,catalog));
            rendered+=chunk.length;
            if(rendered<rows.length)box.append(button("Show "+Math.min(60,rows.length-rendered)+" more",ev=>{
                ev.currentTarget.remove();more();
            },"quiet"));
        };
        more();
    }
    if(researchPicks.size)updateResearch();
}

function technologyInfo(id,nation){
    const tech=meta.tech[id];
    const unlocked=tech.unlocks.filter(u=>!nation || !meta.units[u].owners||meta.units[u].owners.includes(nation));
    const level=snap.nations[nation]?.technology[id]||0;
    const detail=el("div","reference",el("p","",tech.summary));
    if(unlocked.length)detail.append(line("Unlocks",unlocked.map(u=>piece(u)+(!nation && meta.units[u].owners?
        " ("+meta.units[u].owners.map(nationName).join(", ")+")":"")).join(", ")));
    if(nation)detail.append(line("Progress",level===4?"Complete":level+" / 4"));
    detail.append(
        small("Rulebook §8.2.1 p"+tech.page+" · Stage III from "+dateLabel(Number(tech.from.replace("-","")))));
    return detail;
}
function unitClasses(unit){
    const groups=unit?.classes||[];
    if(groups.includes("naval") && !groups.includes("naval_transport"))return [...groups,"warship"];
    return groups;
}
function shipClass(unit) {
    const groups=unitClasses(unit);
    if(groups.includes("surface_warship"))return "Surface Warship";
    if(groups.includes("warship"))return "Warship";
    if(groups.includes("surface_ship"))return "Surface Ship";
    return "";
}

function buildInfo(type){
    const u=meta.units[type],f=meta.facilities[type];
    if(!u&&!f)return null;
    const info=el("div","reference");
    if(u){
        const base=u.stats[0];
        const data=[["Attack",base.attack??"–"],["Defense",base.defense??"–"],
            ["Move",type==="militia"?"0–1":base.movement],["Hits",u.hits]];
        info.append(el("div","attributes",...data.map(([k,v])=>el("div","",small(k),el("strong","",v)))));
        const groups=unitClasses(u);
        const display=groups.filter(c=>!["naval","surface_ship","surface_warship","warship"].includes(c));
        info.append(line("Class",[shipClass(u),...display.map(pretty)].filter(Boolean).join(" · ")));
        if(base.cargo_capacity)info.append(line("Cargo space",base.cargo_capacity));
        if(base.carrier_capacity)info.append(line("Deck space",base.carrier_capacity));
        if(groups.includes("naval_transport"))
            info.append(small("The glossary excludes transports from Warships. They cannot escort or count toward a blockade (pp7–8, 59–60)."));
        for(const m of u.modes){
            if(m.id==="maritime_air_patrol")info.append(line("Patrol range",m.range));
            if(["target_selection","interception","attrition_attack","shore_bombardment"].includes(m.id))
                info.append(line(pretty(m.id),"≤ "+m.target+" / "+m.sides));
            if(m.id.startsWith("strategic_bombing"))info.append(line(pretty(m.id),m.dice+"D"+m.sides));
            if(m.id==="carpet_bombing")info.append(line("Carpet bombing",m.dice+"D"+m.sides+" at "+m.target));
            if(m.requires?.length && m.id==="carpet_bombing")info.append(small("Requires "+m.requires.map(piece).join(", ")));
        }
        if(u.owners?.length)info.append(line("Built by",u.owners.map(nationName).join(", ")));
        if(!u.cost.length)info.append(line("Purchase","Setup only"));
    } else {
        if(f.capacity)info.append(line("Production slots",f.capacity));
        if(f.repairs)info.append(line("Repair slots",f.repairs));
        if(f.damage)info.append(line("Maximum damage",f.damage));
    }
    const source=u||f;
    info.append(small("Base values"+(source.page?" · Rulebook p"+source.page:"")+" · National rules and technology may apply"));
    return info;
}
function referenceBook(){
    const tabs=[["Technology",meta.tech],["Units",meta.units],["Facilities",meta.facilities]];
    const body=el("div","referenceList");
    const search=el("input");search.type="search";search.placeholder="Name, class or ship code";
    search.setAttribute("aria-label","Search reference");
    const repaint=()=>{
        const q=search.value.trim().toLowerCase();
        const code=q.toUpperCase();
        const ship=code && Object.keys(meta.units).find(id=>shipCode(id)===code);
        const category=/^(warship|surface ship|surface warship|capital ship)s?$/.exec(q)?.[1].replace(" ","_");
        empty(body);
        for(const [name,items] of tabs){
            const rows=Object.entries(items).filter(([id,x])=>{
                if(ship)return id===ship;
                const classes=unitClasses(x);
                if(category)return classes.includes(category);
                return [id,x.name,x.summary,...classes].filter(Boolean).join(" ").toLowerCase()
                    .replaceAll("_"," ").includes(q.replaceAll("armour","armor"));
            });
            if(!rows.length)continue;
            body.append(el("h3","",name));
            for(const [id,x]of rows){
                const price=x.thresholds?(snap.highResearch?"≥ ":"≤ ")+x.thresholds[0]+" / 12":
                    id==="railroad"?"2 or 4 IPP":x.cost.length?x.cost.join(" / ")+" IPP":"";
                const label=el("span","referenceName",pieceLabel(id,x.name),price?text(price,"referenceCost"):null);
                const info=x.thresholds?technologyInfo(id):buildInfo(id);
                const item=details(label,info);
                if(!x.thresholds)item.firstChild.prepend(pieceIcon(id,x.owners?.[0]));
                body.append(item);
            }
        }
        if(!body.childElementCount)body.append(small("No matching entries"));
    };
    search.oninput=repaint;
    repaint();
    explain("Reference",label("Search reference",search),body);
    $("dialog").dataset.reference="true";
    search.focus();
}

// A preview is a single engine action on a copy, stopped before the first
// die roll or response. Other players can still change the position.
const previewOrders=new Set(["politics_declare_war","politics_priority_declare","politics_priority_decline",
    "naval_entry_declare","naval_entry_defender_declare","naval_entry_peaceful","world_annex",
    "world_break_pact","air_assault","air_bomb","air_rocket_attack","air_artillery_city_bomb","air_blitz",
    "air_ground_attack","naval_declare_assault","naval_route","naval_port_attack","land_declare_attrition",
    "world_special_sailing","world_accept_pact","world_vichy_income","world_moscow_treaty",
    "recruitment_roll","influence_roll","world_anti_diplomacy","world_diplomacy","world_resolve_convoy",
    "world_coastal_fire","naval_roll_capture","world_try_game_end"]);
async function showConsequences(order,revision,box,ok) {
    const {index}=order.action;
    box.dataset.index=index;
    ok.disabled=true;
    empty(box,small("Checking immediate effects…"));
    const current=()=>$("dialog").open && box.isConnected && box.dataset.index===String(index) && revision===record?.revision;
    try {
        const result=await api("preview",{revision,index,position:snap.key});
        if(!current())return;
        const {wars,payments,rolls,responder,decision}=result;
        const signed=n=>(n>0?"+":"")+n;
        const rows=[];
        if(wars.length){
            rows.push(el("b","","War begins on confirmation"));
            for(const w of wars)rows.push(line(nationName(w.nation),"vs "+w.enemies.map(nationName).join(", ")));
        }
        for(const {nation,cash,production} of payments){
            const values=[cash?"Treasury "+signed(cash):"",production?"Production "+signed(production):""].filter(Boolean);
            rows.push(line(nationName(nation),values.join(" · ")+" IPP"));
        }
        for(const roll of rolls)rows.push(line(nationName(roll.nation)+" income",roll.dice+"D"+roll.sides));
        if(result.attempt){
            const {threshold,spend,territories}=result.attempt;
            const target=spend==null?Math.min(threshold,12):Math.min(threshold+spend,11);
            rows.push(line("Success on a D12",(target===1?"1":"1–"+target)+" · "+Math.round(target/12*100)+"%"));
            if(spend!=null)rows.push(small("Base "+threshold+" + "+spend+" IPP"));
            if(territories?.length)rows.push(small(territories.map(zone).join(", ")));
        }
        const next=result.throw;
        if(next){
            const size=next.count+"D"+next.sides;
            if(order.action.kind==="world_try_game_end")
                rows.push(line("Game ends on "+snap.score.threshold+" or less",size+" − "+snap.score.lost_capitals));
            else if(order.action.kind==="naval_roll_capture")rows.push(line("Capture on 10 or more",size));
            else if(order.action.kind==="world_resolve_convoy")rows.push(line("One pair per raider",size));
        }
        if(decision==="politics_declaration_priority")
            rows.push(el("p","",nationName(responder)+" gets a chance to declare first. The war is still pending."));
        if(rows.length) {
            box.className="note preview"+(wars.length?" war":"");
            if(wars.length || rolls.length || payments.length && !result.attempt)
                rows.push(small("Dice and responses follow confirmation."));
        } else box.className="";
        empty(box,...rows);
        ok.classList.toggle("danger",wars.length>0||ok.dataset.danger==="true");
        ok.classList.toggle("primary",!ok.classList.contains("danger"));
        ok.textContent=wars.length?"Confirm war":result.attempt?"Roll D12":
            next?"Roll "+(next.count===1?"":next.count)+"D"+next.sides:"Confirm";
        ok.disabled=false;
    } catch(e) {
        if(!current())return;
        box.className="note preview";
        empty(box,text(e.message),button("Retry",()=>showConsequences(order,revision,box,ok)));
        if(e.status===409)try{await refresh();}catch{/* The status poll will retry. */}
    }
}

function confirmOrder(order,all=[order]) {
    if(pending)return;
    const {action:a}=order;
    const fight=a.params.battle;
    if(openings.has(a.kind) && snap.battles[fight] && !snap.battles[fight].cancelled){
        if($("dialog").open)closeDialog();
        engagement=battleReport(null,null,record,fight);
        showBattle();
        return;
    }
    board.preview(order.route);
    const phase=a.kind==="end_phase";
    const skip=a.kind==="economy_finish_research";
    const title=skip?"Skip the remaining research?":phase?
        (snap.phase==="place_units"?"End "+nationName(snap.turn)+"’s turn?":"End "+phases[snap.phase].toLowerCase()+"?"):orderTitle(order);
    const declaration=["politics_declare_war","naval_entry_declare","naval_entry_defender_declare",
        "politics_priority_declare"].includes(a.kind);
    const irreversible=phase||skip||declaration||a.kind.includes("break_pact")||
        a.kind.startsWith("world_scorch")||a.kind==="world_blitzkrieg"||a.kind==="world_barbarossa"||
        a.kind==="world_form_condor"||a.kind==="world_form_dak";
    const repairing=a.kind==="economy_repair",repair=repairing && all.length>1;
    const consent=a.kind==="economy_request_rail";
    const plans=(a.kind==="economy_purchase" || consent) && a.params.price && all.length>1;
    const note=phase?(snap.phase==="place_units"?"The engine will collect income and pass control.":
        "You won’t be able to return to this phase."):repair?repairLocation(meta,snap,a.params):
        plans?constructionLocation(meta,a.type,a.params):order.note;
    let chosen=order,quantity=1;
    const limit=quantityLimit(snap,a,all.length);
    const parts=[text(order.label+" · "+phases[snap.phase],"tag"),el("h2","flex",orderIcon(a),title)];
    if(note)parts.push(el("p","",note));
    if(a.params.technology && meta.tech[a.params.technology])
        parts.push(technologyInfo(a.params.technology,a.nation));
    if(a.type && a.kind==="economy_purchase")parts.push(buildInfo(a.type));
    if(consent)parts.push(el("p","note",nationName(snap.land[a.params.border].owner)+
        " must agree before "+order.label+(a.params.project?" places":" pays for")+" this railroad."));
    if(repairing)parts.push(el("p","muted","Repairs finish at the end of Place units."));
    const currentBattle=snap.battles[a.params.battle];
    if(a.kind==="land_retreat_begin"){
        const rule=battleNotice(currentBattle);
        if(rule?.forced)parts.push(el("p","note",rule.reason," ",retreatSteps(currentBattle)));
    }
    if (currentBattle && !snap.prompt) parts.push(combatSummary(currentBattle));
    const price=el("div");
    const total=()=>{
        if(!chosen.cost)return;
        const due=repairing?[chosen.action.params.damage]:a.type && chosen.action.cost?.map(cost=>cost*quantity);
        empty(price,line(due?"Payment"+(due.length>1?" schedule":""):chosen.cost.includes("IPP")?"Price":"Roll needed",due?due.join(" / ")+" IPP":chosen.cost),
            due?line(consent?"Treasury if approved":"Treasury after payment",String(snap.nations[a.nation].cash-due[0])+" IPP"):null);
    };
    const amounts=el("div","amounts");
    const chooseQuantity=()=>{
        const max=quantityLimit(snap,chosen.action,all.length);
        quantity=Math.min(quantity,max);
        const options=Object.fromEntries(Array.from({length:max},(_,i)=>[i+1,String(i+1)]));
        empty(amounts,max>1?label("Quantity",select(options,quantity,value=>{quantity=Number(value);total();},"Quantity")):null,
            max>1?small("Stops at the first roll, new decision, declaration or limit. Each order is saved."):null);
    };
    if(plans){
        const options=Object.fromEntries(all.map((o,i)=>[i,paymentMethod(o.action.params.price)+" · "+o.cost]));
        parts.push(label("Payment plan",select(options,0,i=>{
            chosen=all[+i];chooseQuantity();total();
        },"Payment plan")));
    }
    if(limit>1 || plans){chooseQuantity();parts.push(amounts);}
    if(order.cost){total();parts.push(price);}
    if(["movement_route","naval_declare_assault","air_assault"].includes(a.kind)) {
        const target=meta.zones[order.end];
        const from=order.route.at(-2);
        const crossing=meta.zones[from]?.neighbors.find(n=>n[0]===order.end);
        if(target && crossing)parts.push(line("Approach",[pretty(crossing[5]),crossing[4]?"River":""].filter(Boolean).join(" · ")));
    }
    const preview=previewOrders.has(a.kind) || (a.kind==="movement_route" && a.params.combat)?el("div"):null;
    if (skip){
        const remaining=rollsLeft(a.nation);
        parts.push(el("p","muted",remaining?"You will give up "+remaining+" unused research roll"+(remaining===1?"":"s")+
            " for "+nationName(a.nation)+" this turn.":"All research rolls are used."));
    }
    if (phase && snap.phase==="production" && orders.some(o=>o.action.kind==="world_research"))
        parts.push(el("div","note","Unused bonus research will be lost at the end of Production."));
    if (phase && orders.some(o=>["world_place_award","world_place_in_britain","world_brigade","world_call_to_arms"].includes(o.action.kind)))
        parts.push(el("div","note","Optional bonus pieces can still be placed."));
    if(repair){
        const choices=Object.fromEntries(all.map(({action,cost},i)=>[i,action.params.damage+" damage · "+(cost||"Free")]));
        parts.push(label("Repair amount",select(choices,0,i=>{
            chosen=all[+i];total();
        },"Repair amount")));
    }else if (!plans && all.length>1 && limit===1){
        const options=Object.fromEntries(all.map((o,i)=>{
            const id=o.action.params.unit||o.action.params.project||o.action.params.facility;
            const item=snap.units[id];
            const facts=item?["Move "+item.move,item.damage?"damage "+item.damage:null,item.cargo?.length?"carrying "+item.cargo.length:null].filter(Boolean):[];
            return [i,"Option "+(i+1)+" · "+(facts.join(", ")||String(id||"").split("_").slice(-2).join(" "))];
        }));
        parts.push(label("Choose one",select(options,0,i=>{
            chosen=all[+i];
            if(preview)showConsequences(chosen,revision,preview,ok);
        },"Choose a piece")));
    }
    const revision=record.revision;
    const ok=button(skip?"Skip research":consent?"Request permission":phase?"End "+(snap.phase==="place_units"?"turn":"phase"):"Confirm",()=>submit(chosen,revision,ok,quantity),
        irreversible?"danger":"primary");
    ok.dataset.danger=String(irreversible);
    parts.push(preview,el("div","dialogActions",button("Cancel",closeDialog),ok));
    dialog(...parts);
    if(preview)showConsequences(chosen,revision,preview,ok);
}
async function submit(order,revision,control,quantity) {
    if(pending || revision!==record.revision)return;
    pending=true;control.disabled=true;
    const inBattle=combat?.open();
    if(inBattle)control.inert=true;
    try {
        const result=await api("order",{revision,index:order.action.index,quantity,position:snap.key});
        online=true;
        closeDialog();
        await refresh(false,result.update);
        const status=(quantity>1?result.completed+" of "+quantity+" orders recorded. ":"")+
            (result.automatic?result.automatic+" automatic combat step"+(result.automatic===1?"":"s")+". ":"");
        if(result.stopped){if(combat?.open())closeBattle();notify(status+result.stopped,true);}
        else if(combat?.open() || shownRolls)$("toast").hidden=true;
        else notify(status||"Order recorded.");
    } catch(e) {
        closeDialog();if(inBattle)closeBattle();notify(e.message,true);
        try {await refresh();}catch{}
    } finally {pending=false;control.disabled=false;control.inert=false;}
}


function supplyPanel(k,stacks) {
    const available=Object.keys(snap.nations).filter(n=>!snap.nations[n].surrendered && !snap.nations[n].incorporated && !snap.nations[n].eliminated);
    const first=[snap.land[k]?.owner,...Array.from(stacks.values(),s=>s.u.owner),snap.turn].find(n=>available.includes(n));
    const options=Object.fromEntries(available.sort((a,b)=>nationName(a).localeCompare(nationName(b))).map(n=>[n,nationName(n)]));
    const output=el("div","supplyResult");
    const chooser=select(options,first||available[0],()=>trace(),"Supply nation");
    const panel=details("Trace supply",label("Supply for",chooser),output);
    let version=0;
    const trace=async()=>{
        const nation=chooser.value,seq=++version;
        empty(output,small("Checking supply…"));
        board.preview([]);
        try {
            const info=await api("supply",{revision:record.revision,nation,zone:k});
            if(!panel.isConnected || !panel.open || seq!==version)return;
            const status=info.blocked?"Blockaded":info.cut?"Supply interdicted":
                info.connected?(info.home?"Supplied at home":"Supply path found"):"No supply path";
            const path=info.path;
            const result=el("b",info.connected&&!info.cut?"online":"",status);
            const hint=info.connected?"One path from home before any new interdiction. Aid and placement have their own requirements.":
                info.held===false?"This nation has not held this zone or had friendly control here since turn start.":
                "Check rail damage, river access, friendly ports, blockades and range.";
            const jumps=el("div","tokens",...path.map((id,i)=>
                button((i+1)+" · "+zone(id),()=>{board.center(id);board.preview(path);})
            ));
            const ports=info.ports.filter(id=>snap.facilities[id]);
            empty(output,result,info.region?line("Rail region",info.region==="none"?"No strategic rail":railName(info.region)):null,
                path.length>1?jumps:null,
                ports.length?small("Via "+ports.map(id=>facilityName(meta,id,snap.facilities[id])+" in "+zone(snap.facilities[id].zone)).join(", ")):null,
                small(hint));
            if(path.length>1)board.preview(path);
        }catch(e){if(seq===version)empty(output,small(e.message));}
    };
    panel.ontoggle=()=>{if(panel.open)trace();else if(panel.isConnected)board.preview([]);};
    panel.className="box supply";
    return panel;
}

function zonePane(){
    const pane=$("pane");
    if (!selected){
        empty(pane,el("div","box",el("p","","Select a stack or zone on the map. You can also search by name or sea number."),
            button("Find a zone",()=>$("find").focus())));
        return;
    }
    const k=selected,t=meta.zones[k],area=snap.land[k];
    const orderCount=orders.filter(o=>o.related.has(k)).length;
    const heading=el("div","box",el("div","spread",el("h2","zoneName",t.name),
        button("Centre",()=>board.center(k),"quiet")),
        text([area?nationName(area.owner):"Sea zone",area?area.value+" IPP":"",t.city?"City":"",t.victory?"Victory city":""].filter(Boolean).join(" · "),"tag"));
    if(area){
        heading.append(line("Terrain",pretty(t.terrain)),line("Original nation",nationName(record.config.settings[k]||t.owner)));
        if(area.damage||area.destroyed)heading.append(line("City",area.destroyed?"Destroyed":"Damage "+area.damage));
    }
    if(orderCount)heading.append(button("View "+orderCount+" orders",()=>showOrders(k),"primary"));
    empty(pane,heading);
    movement?.history(pane,k);
    const stacks=stacksIn(snap,k);
    if(stacks.size)heading.append(button("Zoom to pieces",()=>board.closeUp(k),"quiet"));
    pane.append(supplyPanel(k,stacks));
    const localRules=Object.entries(meta.rulings).filter(([,item])=>item.note?.zones?.includes(k));
    if(localRules.length){
        const panel=details("Table rulings for "+zone(k),...localRules.map(([id,item])=>
            savedRuling(id,item,record.config.settings,true,k)));
        panel.className="box supply";
        pane.append(panel);
    }
    if(stacks.size)pane.append(el("h3","","Forces"));
    if(stacks.size && board.places.get(k).spots.length<stacks.size)
        pane.append(el("p","muted","This tile is crowded. All stacks are listed here. Use Position to bring a stack onto the map."));
    for(const stack of stacks.values()){
        const {u,ids}=stack;
        const canAct=orders.some(o=>["unit","transport","cargo"].some(field=>ids.includes(o.action.params[field])));
        const row=button("",()=>canAct?showOrders(k,ids):board.closeUp(k,ids[0]),"stack");
        row.dataset.unit=u.type;
        row.dataset.first=ids[0];
        row.onmouseenter=row.onfocus=()=>board.emphasize(ids);
        row.onmouseleave=row.onblur=()=>board.emphasize(null);
        const port=snap.facilities[u.port];
        const detail=[nationName(u.owner),"Move "+u.move,"A "+(u.attack??"–")+" / D "+(u.defense??"–"),
            shipClass(meta.units[u.type]),
            u.skeleton?"Skeleton crew":"",snap.world["landing_due:"+ids[0]]?"Surprise landing required":"",
            u.escort?"Escort":"",u.raider?"Raider":"",u.patrol?"Maritime air patrol":"",u.submerged?"Submerged":"",
            snap.world["raid_order:"+ids[0]]?"Raiding convoy":"",
            snap.world["overlord_unit:"+ids[0]]?"Operation Overlord":"",
            u.damage?"Damage "+u.damage:"",u.aboard?"Aboard "+piece(snap.units[u.aboard]?.type):"",
            u.cargo?.length?"Carrying "+u.cargo.map(c=>piece(snap.units[c]?.type)).join(", "):"",
            port?"In port · "+facilityName(meta,u.port,port)+" "+facing(meta,u.port,port).map(zone).join(" / "):""].filter(Boolean).join(" · ");
        empty(row,pieceIcon(u.type,u.owner),el("span","grow",ids.length+" × "+pieceLabel(u.type,piece(u.type)),small(detail)),
            text(canAct?"Orders ›":"Locate","badge"));
        if(!snap.terminal && record.powers.includes(u.owner)){
            const slot=el("div","slot");
            const place=button("Position",()=>{
                board.placeStack(k,ids[0]);
                $("board").focus({preventScroll:true});
            },"setSlot");
            place.setAttribute("aria-label","Position "+piece(u.type));
            const reset=button("Auto-arrange "+piece(u.type),()=>arrange({
                revision:record.revision,version:record.layout.version,unit:ids[0],zone:k,x:null,y:null
            }),"autoSlot");
            reset.hidden=!stackPoint({ids},record.layout);
            const controls=el("div","stackActions");
            if(movement?.enabled && movement.hasOrders(stack)){
                const add=button("Select",()=>movement.toggle(ids),"setSlot selectStack");
                add.setAttribute("aria-label","Select "+piece(u.type)+" in "+zone(k));
                row.oncontextmenu=e=>{e.preventDefault();movement.toggle(ids);};
                controls.append(add);
            }
            controls.append(place);
            slot.append(row,controls,reset);pane.append(slot);
        } else {
            pane.append(row);
        }
    }
    if (snap.kamikaze.range[k])pane.append(el("div","note","Kamikaze range · "+snap.kamikaze.range[k]+
        " of 4 sea zones from Japan · "+snap.kamikaze.remaining+" available"));
    if (snap.world.overlord_target===k && snap.world.overlord_round===snap.round)
        pane.append(el("div","note","Operation Overlord · joint landing"));
    if (meta.monroe.includes(k))pane.append(el("div","note","Monroe Doctrine · Axis surface ships ending movement here trigger war with the USA."));
    const fs=Object.entries(snap.facilities).filter(([id,f])=>f.zone===k||(!area && facing(meta,id,f).includes(k)));
    if(fs.length)pane.append(el("h3","","Facilities"));
    for(const [id,f]of fs){
        const desc=[!area?zone(f.zone):"",...facing(meta,id,f).map(zone),f.damage?"Damage "+f.damage:""].filter(Boolean);
        const row=el("div","stack",pieceIcon(f.type,snap.land[f.zone]?.owner),
            el("span","grow",facilityName(meta,id,f),desc.length?small(desc.join(" · ")):null));
        row.dataset.facility=id;
        pane.append(row);
    }
    const convoys=meta.convoys.filter(r=>r.zones.includes(k)||r.endpoints.includes(k));
    if(convoys.length)pane.append(el("h3","","Convoys"));
    for(const r of convoys) {
        const row=button(r.name||pretty(r.id.replace(/^convoy_/,"")),()=>board.preview(r.zones),"order");
        const owner=r.owner==="britain"?"great_britain":r.owner;
        const closed=r.endpoints.some(z=>snap.land[z]&&snap.nations[owner].enemies.includes(snap.land[z].owner));
        const limit=r.cap===null?(record.config.settings.arctic==="bonus"?"Bonus only":"No printed cap"):
            (snap.world["convoy_loss:"+r.id]||0)+" of "+r.cap+" IPP lost";
        row.append(small(nationName(owner)+" · "+(closed?"Closed":limit)));pane.append(row);
    }
    const links=t.neighbors.map(([other,open,track,river,cross,terrain,narrow,canal,,landing])=>{
        const railId="rail_"+[k,other].sort().join("__"),rail=snap.railroads[railId];
        const damage=rail && Object.entries(rail).filter(([,n])=>n>0).map(([id,n])=>zone(id)+" "+n);
        const effects=[!open?(rail?"Rail only":"Impassable"):"",
            rail?(damage.length?"Damaged rail · "+damage.join(", "):"Rail"):track?"Rail destroyed":"",
            river?"River route":"",cross?"River crossing":"",narrow?"Narrow crossing · "+narrow:"",
            canal||"",snap.gaugeChanges.includes(railId)?"Gauge change":"",!landing?"No amphibious assault":"",
            !["normal","sea","coast"].includes(terrain)?pretty(terrain):""].filter(Boolean);
        const row=button("",()=>inspect(other),"order");
        empty(row,el("span","grow",zone(other),effects.length?small(effects.join(" · ")):null),text("›"));
        row.onmouseenter=()=>board.preview([k,other]);row.onmouseleave=()=>board.preview([]);
        return row;
    });
    pane.append(el("h3","","Connections · "+links.length),...links);
}

function updatePlacementButtons(){
    const stacks=stacksIn(snap,selected);
    const rows=new Map(Array.from($("pane").querySelectorAll(".slot"),el=>[el.firstChild.dataset.first,el]));
    for(const s of stacks.values()){
        const reset=rows.get(s.ids[0])?.querySelector(".autoSlot");
        if(reset)reset.hidden=!stackPoint(s,record.layout);
    }
}
// Each explanation comes from the same position as the displayed orders.
// Only an order already offered to this player can open a confirmation.
function nationalRules(k,country,links) {
    const guide=meta.nations[k];
    if(!guide)return [];
    const changes={
        "Below wartime income":"Reach "+country.full+" IPP in production.",
        "Soviet income below 19":"Reach 19 IPP in production.",
        "US income or Comintern condition missing":snap.nations.usa.production<63?"The USA must reach 63 IPP.":
            "The Comintern must meet an aggression or occupation condition.",
        "Axis condition missing":"This Axis power has not met a war, occupation, aid or interdiction condition.",
        "Target below full production":"The target must reach full production.",
        "Target has no presence in Chinese Home Country":"The target has no forces or land in Chinese Home Country.",
        "Use Chinese Truce termination":"Break the Chinese truce in combat.",
        "Non-aggression pact":"The Japanese–Soviet pact is in force."
    };
    const effects=el("div","abilities");
    for(const [name,rule] of Object.entries(guide.abilities))effects.append(el("p","",el("b","",name+". "),rule));
    if(k==="anzac"){
        const setting=meta.rulings.australia;
        effects.append(el("p","",el("b","","Rail. "),setting.options[record.config.settings.australia]+" · "+setting.source));
    }
    effects.append(el("p","",el("b","","Surrender. "),guide.surrender),small(guide.source));
    const rules=details("National rules",effects);
    if(country.surrendered || country.eliminated || snap.terminal)return [rules];
    const status=el("div","relations");
    const summary=details("War declarations and Home Country",status);
    let loaded=false;
    summary.ontoggle=async()=>{
        if(!summary.open || loaded || !summary.isConnected)return;
        const revision=record.revision;
        empty(status,small("Checking the current position…"));
        try{
            const response=await api("declarations",{revision,nation:k});
            if(!summary.isConnected || revision!==record?.revision)return;
            loaded=true;
            const active=Object.entries(response.targets).filter(([id])=>
                !country.enemies.includes(id) && country.side!==snap.nations[id].side);
            const fields=[];
            if(k==="vichy")fields.push(el("p","","Vichy cannot make an independent declaration."));
            else if(k==="anzac"||k==="fec")fields.push(el("p","","Britain handles Commonwealth declarations."));
            else {
                for(const [id,why] of active){
                    const offer=orders.find(o=>o.action.nation===k && o.action.params.target===id &&
                        ["politics_declare_war","politics_priority_declare"].includes(o.action.kind));
                    if (offer)fields.push(button(offer.title,()=>confirmOrder(offer),"order"));
                    else fields.push(line(nationName(id),why?(changes[why]||why):
                        snap.prompt?"Eligible after this decision":"Eligible"));
                }
                if(!active.length)fields.push(el("p","","No opposing major powers remain at peace with you."));
                fields.push(small("Minor powers require land combat movement. Rulebook §5.1 pp35–36."));
            }
            fields.push(el("h3","","Home Country"),response.home.length?links(response.home):small("No Home Country"));
            empty(status,...fields);
        }catch(e){if(summary.isConnected)empty(status,small(e.message));}
    };
    return [rules,summary];
}

function pacts(k) {
    const list=[];
    for(const [id,participants,terms] of [
        ["nonaggression",["japan","ussr"],"No attacks, clashes or aid to each other’s enemies. Either side can pay 5 IPP to withdraw."],
        ["molotov",["germany","ussr"],"No mutual attacks. Holding all original Polish land together enables trade. Either side may withdraw."],
        ["moscow",["ussr","finland"],"Finland stops recruiting and receiving aid. The USSR can pay 5 IPP to withdraw."],
        ["truce",["ccp","kmt"],"The two factions may share land and defend together. The truce ends when either becomes a major power."]
    ]){
        if(!participants.includes(k))continue;
        const active=id==="truce"?snap.truce:snap.world["pact:"+id];
        if(active)list.push(el("div","note",el("b","",treatyName(id)),small(terms+" Rulebook ch. 6.")));
        else if(snap.world["signed:"+id])list.push(line(treatyName(id),"Ended"));
    }
    return list;
}

function showPower(k){
    const country=snap.nations[k];
    if(!country)return;
    const held=Object.entries(snap.land).filter(([,r])=>r.owner===k).map(([z])=>z);
    const tech=Object.entries(country.technology);
    const award=k==="great_britain"?"calls_tech":k==="ussr"?"winter_tech":null;
    const units=Object.values(snap.units).filter(u=>u.owner===k);
    const orders=Object.entries(snap.construction).filter(([,r])=>r.owner===k);
    if(k==="germany") for(const [id,data] of Object.entries(snap.world))
        if(id.startsWith("expedition:"))orders.push([id,{...data,position:1,remaining:[],site:data.from,paid:0}]);
    const diplomatic=[];
    for (const [key,stage] of Object.entries(snap.world)) {
        if(!key.startsWith("diplomacy:") || !stage)continue;
        const [,source,target]=key.split(":");
        if (source===k || target===k) diplomatic.push(line(nationName(source===k?target:source),"Stage "+stage+" / 2"));
    }
    const links=zones=>el("div","tokens",...zones.map(z=>button(zone(z),()=>{closeDialog();inspect(z);})));
    const textList=list=>list.length?list.map(nationName).join(", "):"None";
    explain(nationName(k),
        el("div","tag",pretty(country.power)+(country.side?" · "+pretty(country.side):"")),
        line("Treasury",country.cash==null?"No account":country.cash+" IPP"),
        line("Income",country.income+" IPP"),
        country.full!=null && !country.surrendered?line("Production level",country.production+" / "+country.full+" IPP"):null,
        country.research!=null && snap.turn==="great_britain" && ["great_britain","fec","anzac"].includes(k)?
            line("Commonwealth research rolls left",["great_britain","fec","anzac"].reduce((n,id)=>n+(snap.nations[id]?.research||0),0)):
            country.research!=null?line("Research rolls left",country.research):null,
        award && snap.world["waiting:"+award] ?
            line("Technology advances held",snap.world[award]+" · July 1939 Production"):null,
        k==="japan"?line("Kamikaze",snap.kamikaze.remaining+" available · "+snap.kamikaze.spent+" of 6 used"):null,
        ...pacts(k),
        ...nationalRules(k,country,links),
        ...Object.entries(country.components).map(([part,n])=>line(pretty(part),n)),
        line("At war with",textList(country.enemies)),line("Aligned with",textList(country.friends)),
        country.controller && country.controller!==k?line("Controlled by",nationName(country.controller)):null,
        line("Forces",units.length+" units"),line("Territories",held.length),
        country.capital?button("Centre on "+zone(country.capital),()=>{closeDialog();inspect(country.capital);}):null,
        diplomatic.length?el("h3","","Diplomacy"):null,...diplomatic,
        tech.length?el("h3","","Technology"):null,
        ...tech.map(([key,n])=>line(piece(key),n===4?"Complete":n+" / 4")),
        orders.length?el("h3","","Construction"):null,
        ...orders.map(([id,r])=>line(piece(r.type)+(r.to?" → "+nationName(r.to):""),r.remaining.length?r.remaining.join(" / ")+" IPP":"Ready")),
        details("Territories",links(held)),
        ...snap.score.objectives.filter(o=>o.nation===k).map(objectiveButton));
}

function nationsPane(){
    const pane=$("pane");empty(pane);
    const sorted=Object.entries(snap.nations).sort(([i,a],[j,b])=>Number(b.cash!=null)-Number(a.cash!=null)||nationName(i).localeCompare(nationName(j)));
    for(const team of ["axis","comintern","allies",""]){
        const group=sorted.filter(([,n])=>n.side===team&&!n.incorporated);
        pane.append(el("h3","",team?pretty(team):"Other nations"));
        for(const [k,n]of group){
            const row=button("",()=>showPower(k),"nation");
            const desc=n.eliminated?"Eliminated":n.surrendered?"Surrendered":n.controller && k!==n.controller?"Controlled by "+nationName(n.controller):
                [pretty(n.power),n.enemies.length?"At war with "+n.enemies.map(nationName).join(", "):"At peace"].join(" · ");
            empty(row,marker(nationInk(k)),el("span","grow",nationName(k),small(desc)),
                n.cash!=null?el("span","",n.cash+" IPP",small("+"+n.income+"/turn")):null);
            pane.append(row);
        }
    }
}

function showObjective(entry) {
    const {nation:n,title,eligible,qualified,points,possible,sites=[]}=entry;
    const data=meta.objectives[title];
    const spec={...data,...data[n]};
    const rule=spec.alternate;
    const textRule=rule && record.config.settings[rule.ruling]===rule.value?rule.requirement:spec.requirement;
    const status=snap.nations[n].surrendered?"Surrendered":eligible?
        (qualified?"Scoring now":"Condition unmet"):"Needs war with a major power";
    const content=[text(nationName(n)+" · "+points+" / "+possible+" VP","tag"),
        el("p","",textRule),line("Scoring",status)];
    if(qualified && !points)content.push(line("Conditions met",qualified+" of "+possible+" points"));
    if(entry.atWar!=null)content.push(line("At war with "+(n==="japan"?"an Allied":"an Axis")+" major",entry.atWar?"Yes":"No"));
    if(title==="Big Blue Fleet" || title==="Kidō Butai"){
        const fleet=snap.score.fleets;
        content.push(line("Japan",fleet.japan),n==="japan"?line("Allies",fleet.allies):line("USA",fleet.usa),
            small("Undamaged capital ships in Pacific waters and ports. Heavy carriers and heavy battleships count twice."));
    }
    if(title==="Triumph of Capitalism")content.push(
        line("USA + Great Britain",(snap.nations.usa.income+snap.nations.great_britain.income)+" IPP"),
        line("Twice Soviet income",(snap.nations.ussr.income*2)+" IPP"));
    if(entry.technologies)for(const id of entry.technologies){
        const stage=snap.nations[n].technology[id]||0;
        content.push(line(piece(id),stage===4?"Complete":stage+" / 4"));
    }
    if(entry.landValue!=null)content.push(line("Land value",entry.landValue+" / 13 IPP"),
        line("Current status",pretty(snap.nations[n].power)+" power"));
    if(entry.remaining!=null)content.push(line("KMT territories left",entry.remaining),
        line(snap.nations.kmt.surrendered?"CCP held land at surrender":"CCP holds land",entry.land?"Yes":"No"));
    if(title==="Spanish Civil War")content.push(line("Civil war",entry.winner?nationName(entry.winner)+" won":"Ongoing"),
        entry.lost?line("Madrid","Lost to the enemy"):null);
    if(title==="African Colonialism")content.push(line("Rail connection",qualified?"Open":"Incomplete"));
    content.push(el("div","objectiveBonus",el("b","","Bonus"),el("p","",spec.reward)));
    if(sites.length){
        const met=sites.filter(site=>site.met).length;
        const label=title==="One China"?"Remaining KMT territory":title==="Festung Europa"?"Garrisons now":
            title==="African Colonialism"?"Rail endpoints":title==="Spanish Civil War"?"Capital":"Territories now";
        content.push(el("h3","",label+(sites.length>1 && title!=="One China"?" · "+met+" / "+sites.length:"")));
        for (const {zone:z,met} of sites) {
            const owner=snap.land[z].owner;
            const row=button("",()=>{closeDialog();inspect(z);},"order");
            const label=title==="Festung Europa"?met?"Garrisoned":"No garrison":nationName(owner);
            empty(row,marker(ownerColor(snap,owner)),text(zone(z),"grow"),
                text(label,"badge"+(met?" met":"")),text("›"));
            content.push(row);
        }
    }
    content.push(small("Rulebook §3.3 p"+spec.page+(spec.reference?" · "+spec.reference:"")+
        (rule?" · "+meta.rulings[rule.ruling].source:"")));
    explain(title,...content);
}
function objectiveButton(entry) {
    const row=button("",()=>showObjective(entry),"order objective");
    const info=entry.qualified===entry.possible?"Conditions met":entry.qualified?"Partly met":null;
    empty(row,marker(ownerColor(snap,entry.nation)),el("span","grow",entry.title,
        small([nationName(entry.nation),info].filter(Boolean).join(" · "))),
        text(entry.points+" / "+entry.possible+" VP","badge"+(entry.points?" met":"")),text("›"));
    return row;
}

function scorePane(){
    const pane=$("pane"),v=snap.score;
    const banner=el("div","box",el("h2","",v.winner?victoryLabel(v.winner):v.sudden_death?"Sudden death":"Victory points"),
        el("p","muted","Only active nations at war with a major power can score. Bonuses can apply earlier."));
    for(const [k,n] of Object.entries(v.totals))banner.append(line(pretty(k),n+" VP"));
    const last=snap.world.end_roll;
    if (last)banner.append(line("Last game-end roll",last.face+" → "+last.modified+" (target ≤ "+last.target+")"));
    if(!snap.terminal)banner.append(small(v.threshold?"Current target ≤ "+v.threshold+" after subtracting "+v.lost_capitals+" lost capitals.":"Game-end rolls start in July 1944."));
    empty(pane,banner,el("h3","","Victory cities"));
    for(const c of v.cities){
        const row=button("",()=>inspect(c.zone),"order");
        const n=snap.land[c.zone].owner;
        empty(row,marker(ownerColor(snap,n)),el("span","grow",zone(c.zone),small(nationName(n))),text(c.destroyed?"Destroyed":c.points+" VP","badge"));
        pane.append(row);
    }
    pane.append(el("h3","","Strategic objectives"));
    for (const entry of v.objectives)pane.append(objectiveButton(entry));
}
function rollLabel(roll){
    if(roll.fire){
        const values=roll.values || roll.faces.map(f=>f.at(-1));
        const count=roll.fire.filter((shot,i)=>scored(shotResult(shot,values[i]))).length;
        const shooters=[...new Set(roll.fire.map(shot=>shot.nation))];
        return (shooters.length===1 && shooters[0]?nationName(shooters[0]):zone(roll.zone))+
            " · "+count+" "+(count===1?"hit":"hits")+" on "+roll.fire.length+(roll.fire.length===1?" die":" dice");
    }
    return rollRows(meta,roll).map(row=>[row.title,row.dice.map(d=>d.value).join(", "),row.result].join(" · ")).join(" / ");
}

function firingLine(shot,value){
    const result=shotResult(shot,value);
    const source=[shot.nation?nationName(shot.nation):null,shot.type?piece(shot.type):null].filter(Boolean).join(" · ");
    return el("div","shot",el("span","force",pieceIcon(shot.type,shot.nation),source),
        text(value+" vs "+shot.threshold,"dice"),text(result,scored(result)?"hit":"muted"));
}

function logPane(){
    const pane=$("pane");empty(pane);
    const version=++logVersion;
    const filters={all:"All orders",highlights:"Highlights",rolls:"Rolls"};
    const view=select(filters,logMode,v=>{logMode=v;pane.scrollTop=0;logPane();},"Log filter");
    empty($("filters"),view);
    const load=async(before,btn)=>{
        if(btn)btn.disabled=true;
        try {
            const rows=await api("journal?before="+before+"&mode="+logMode);
            if(version!==logVersion || tab!=="Log")return;
            btn?.remove();
            if(!rows.length)pane.append(small(btn?"Start of log.":"No "+filters[logMode].toLowerCase()+" yet."));
            add(rows,200);
        } catch(e){if(btn)btn.disabled=false;notify(e.message,true);}
    };
    const add=(rows,limit)=>{
        for(const r of rows){
            const box=el("div","event",small("#"+r.revision+" · "+dateLabel(r.date)+" · "+(r.automatic?"Automatic":r.name||who(r.seat))),el("p","",summarize(meta,snap,r)));
            box.classList.toggle("highlight",!!r.highlight);
            if(r.changes?.length){
                const results=r.changes.map(c=>c.zone?button(c.text,()=>inspect(c.zone),"location"):text(c.text));
                const extra=results.length>4?details((results.length-3)+" more changes",...results.splice(3)):null;
                box.append(el("div","outcomes",...results,extra));
            }
            for (const roll of r.events) {
                if(roll.fire){
                    box.append(el("b","fireHead",rollLabel(roll)));
                    roll.fire.forEach((shot,i)=>box.append(firingLine(shot,roll.values[i])));
                }else box.append(small(rollName(roll)+" · "+rollLabel(roll)));
            }
            if(r.events.length)box.append(button("Replay dice",()=>showRolls(r.events,{history:r}),"logDice"));
            const path=r.action.params.path || r.action.params.request?.path;
            if(path?.length)box.append(button("Show route",()=>{board.center(path[0]);board.preview(path);},"quiet"));
            pane.append(box);
        }
        if(rows.length===limit && rows.at(-1).revision>2)
            pane.append(button("Earlier orders",ev=>load(rows.at(-1).revision,ev.currentTarget)));
    };
    if(!record.recent.length)pane.append(el("p","muted","No orders yet."));
    else if(logMode==="all")add(record.recent,65);
    else load(record.revision+1);
}

function renderPane(){
    ({Orders:renderOrders,Zone:zonePane,Nations:nationsPane,Score:scorePane,Log:logPane})[tab]();
}
function toggleMap(){
    const full=$("gameBody").classList.toggle("bigMap");
    $("mapOrders").textContent=full?"Show panel":"Full map";
}
function controls(){
    $("dialog").addEventListener("close",()=>{
        if(!$("dialog").open){
            clearRolls();board.preview([]);
            if(record && waitingRolls.length)showRolls(waitingRolls.splice(0),{passive:true});
        }
    });
    $("dialog").addEventListener("keydown",e=>{
        if(e.key==="Escape" && shownRolls?.rolling()){e.preventDefault();shownRolls.finish(true);}
    });
    $("mapOrders").textContent="Full map";$("mapOrders").onclick=toggleMap;
    const find=$("find"),matches=$("matches");
    const search=()=>{
        const q=find.value.toLowerCase().trim();
        const zones=Object.keys(meta.zones).filter(z=>!q || (zone(z)+" "+z.replaceAll("_"," ")).toLowerCase().includes(q))
            .sort((a,b)=>Number(zone(b).toLowerCase().startsWith(q))-Number(zone(a).toLowerCase().startsWith(q))||
                zone(a).localeCompare(zone(b),undefined,{numeric:true})).slice(0,9);
        empty(matches,...zones.map(z=>button(zone(z),()=>{
            if(building || movement?.size){board.center(z);matches.hidden=true;}
            else inspect(z);
            find.value="";find.blur();
        })));
        if(!zones.length)matches.append(small("No matching zone"));
        matches.hidden=false;
    };
    find.oninput=search;find.onfocus=search;
    find.onkeydown=e=>{if(e.key==="Enter")matches.querySelector("button")?.click();
        if(e.key==="Escape"){e.stopPropagation();find.blur();matches.hidden=true;}};
    document.addEventListener("pointerdown",e=>{
        if(!e.target.closest(".finder"))matches.hidden=true;
        if(!e.target.closest("#layers,[data-view=layers]"))$("layers").hidden=true;
    });
    window.addEventListener("keydown",e=>{
        if(combat?.open())return;
        if(movement?.enabled && !$("dialog").open && !e.defaultPrevented && !e.repeat){
            if(e.key==="Escape" && movement.size){e.preventDefault();movement.choose([]);return;}
            if((e.metaKey||e.ctrlKey) && e.key.toLowerCase()==="z" &&
                !["INPUT","SELECT","TEXTAREA"].includes(e.target.tagName) && movement.shortcut(e.shiftKey)){
                e.preventDefault();return;
            }
        }
        if(e.key==="Escape" && building && !$("dialog").open){
            e.preventDefault();backFromSite();return;
        }
        if(e.key==="/"&&!$("dialog").open&&!["INPUT","SELECT","TEXTAREA"].includes(e.target.tagName)){
            e.preventDefault();find.focus();
        }
    });
    $("people").onclick=()=>{
        const seats=roster.map(p=>{
            const nations=Object.keys(record.config.seats).filter(k=>record.config.seats[k]===p.id);
            const status=info.hotseat?(p.id===record.actingSeat?nationName(snap.actor)+" to act":""):p.online?"Online":"Away";
            return el("div","stack",el("span","grow",who(p.id),small(nations.map(nationName).join(", "))),
                status?text(status,"badge"):null);
        });
        const rules=details("Table rulings",settingsView(record.config));
        if(info.hotseat)return explain("Hotseat",
            el("p","","You play all three alliances. Control switches automatically for turns and responses."),
            ...seats,rules,el("p","muted","Every order saves to the local room “"+info.room+"”."),
            el("div","spread wrap",button("Save a copy",saveCopy),snap.terminal?null:button("Reset piece layout",resetLayout)));
        explain("Players",...seats,rules,
            !host?el("p","muted","This browser remembers your seat. If you lose access, the host can replace your invitation."):null);
    };
    $("help").onclick=()=>explain("Playing a turn",
        button("Technology, units and facilities",referenceBook,"primary"),
        el("p","","Drag the map to pan. Scroll or pinch to zoom. Tap a total to see individual stacks. The colored strip shows the nation and count. Gold rims mark your forces. A red badge marks damage."),
        el("p","","The letters below a ship identify its type. BB means battleship and DD means destroyer. Look up a code in Technology, units and facilities."),
        el("p","","During either movement phase, hold the right mouse button and drag a box around your stacks. Release to select them. Hold Shift to add another box, or right-click a single stack to toggle it. Adjust the counts and click a green destination. Only units that can reach it go. On touchscreens, use Select in Zone, then Add units."),
        el("p","","A simple move happens immediately. Drag a unit back to its origin or use × beside its move. Cancel attack returns the attackers together. Undo and Redo work until a roll, declaration, response or the end of movement."),
        el("p","","Drag within the same tile to arrange a stack for everyone. Zone also offers Position, Auto-arrange, supply and borders. Click a stack for individual orders and route previews."),
        el("p","","In Production, open Land units, Aircraft & rockets or Ships to buy pieces. Under Facilities, choose a type, then a location from the list or a green zone on the map. Check the border or sea access and the cost before confirming."),
        el("p","","Open Research, select different technologies and press Roll to confirm them together. Use the i button for details. You can spend fewer rolls and choose the rest later in Production."),
        el("p","",info.hotseat?"You control every side. The header shows whose turn it is. Playing as shows who decides next. Open Hotseat to save a copy or check the rulings.":
            "Other players may get a response during your turn. The active nation stays in the header. The panel shows who decides next."),
        el("p","","In Orders, open Diplomacy, then Offer pact or Declare war. Choose a target under the nation declaring war. Review the consequences before confirming."),
        el("p","","Choose a battle in Orders. The battle board shows both forces. The target beside each die includes combat modifiers. Gold means a hit. Select a highlighted unit to assign one hit, then confirm."),
        el("p","","Recruitment, research and other rolls show the dice and their results. Choose Last roll, or open Log and select Replay dice for an earlier order. Replaying never rolls again."),
        el("p","","View map leaves the battle decision open. Use Battle board to return. "+
            (record.config.quickCombat?"The table resolves forced combat steps automatically. ":"")+
            "The host saves each accepted order and its dice in Log."),
        el("p","","Press / to find a zone. Use the arrow keys with the map focused to pan. Press Escape to dismiss a dialog."));
}

// A new invitation can be opened in a tab that already has this same page.
window.addEventListener("hashchange",()=>{
    const params=new URLSearchParams(location.hash.slice(1));
    if (params.has("join") || params.has("host")) location.reload();
});
async function boot(){
    const params=new URLSearchParams(location.hash.slice(1));
    const invite=params.get("join");
    const hostToken=params.get("host");
    info=await api("info",null,"");
    if(info.hotseat){
        if(location.hash)history.replaceState(null,"",location.pathname);
        key=hotseat;
        return openSeat();
    }
    if(hostToken && !info.hostAvailable) {
        history.replaceState(null,"",location.pathname);
        login("","Host controls are only available on the host computer.");return;
    }
    if(hostToken){
        storage("sessionStorage",adminKey(),hostToken);
        history.replaceState(null,"",location.pathname);
    }
    if(invite){login(invite);return;}
    key=hostToken || storage("sessionStorage",adminKey());
    host=!!key;
    if(host){
        try {lobby=await api("lobby");meta=await api("meta");showLobby();return;}
        catch(e){
            if(e.status!==401)throw e;
            forget();
            return login("","Use the new host link shown in the launcher.");
        }
    }
    key=remembered();
    if(!key||!info.started){login();return;}
    await openSeat();
}
boot().catch(e=>empty($("welcomeBody"),...header("World table","Unable to join",e.message),button("Try again",()=>location.reload())));
