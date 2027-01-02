import { createServer } from "node:http";
import { resolve4, resolve6 } from "node:dns/promises";
import { createHash, randomUUID } from "node:crypto";
import { existsSync, readFileSync, createReadStream, statSync } from "node:fs";
import { join, resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { gzipSync } from "node:zlib";
import { spawn } from "node:child_process";
import { parseArgs } from "node:util";
import { HOTSEAT, Room, RoomError } from "./room.mjs";
import { outlines, symbols } from "./geometry.mjs";
import { root, scenario, setup, engineFile } from "./engine.mjs";

const publicDir = fileURLToPath(new URL("./public/", import.meta.url));
const files = new Map([
    ["/","index.html"], ["/index.html","index.html"], ["/app.js","app.js"],
    ["/style.css","style.css"], ["/board.js","board.js"], ["/orders.js","orders.js"], ["/updates.js","updates.js"],
    ["/pieces.js","pieces.js"], ["/silhouettes.js","silhouettes.js"],
    ["/outlines.js","outlines.js"], ["/stacks.js","stacks.js"],
    ["/placement.js","placement.js"], ["/counters.js","counters.js"],
    ["/movement.js","movement.js"], ["/maneuvers.js","maneuvers.js"],
]);
const types = {html:"text/html", js:"text/javascript", css:"text/css"};
// Only these public, pre-rendered clips are cacheable. A new render gets a
// new URL, including when the same port is reused for another saved game.
const diceFiles=new Map(),diceUrls={};
function addDiceFile(name,extension="webp"){
    const file=name+"."+extension;
    const path=join(publicDir,"dice",file);
    if(!existsSync(path))return;
    const bytes=readFileSync(path);
    const version=createHash("sha256").update(bytes).digest("hex").slice(0,16);
    const url="/dice/"+version+"/"+file;
    diceFiles.set(url,{bytes,type:extension==="json"?"application/json":"image/webp"});
    diceUrls[name]=url;
}
addDiceFile("motion","json");
addDiceFile("faces");
for(const sides of [6,12])for(let face=1;face<=sides;face++)addDiceFile(sides+"-"+face);
const auth = req => (req.headers.authorization || "").replace(/^Bearer /,"");
const read = file => JSON.parse(readFileSync(file,"utf8"));
const defaultFolder = join(root,"output/world");
const allowedMethods = new Set(["GET","POST"]);
const namedOrigin = s => {
    const url = new URL(s);
    if (url.protocol!=="https:" || url.username || url.password || url.pathname!=="/" || url.search || url.hash)
        throw new RoomError(400,"Public origin must be an HTTPS origin without a path.");
    return url.origin;
};

// Reuse the same questions and short answers as the annotated rules reader.
function tableChoices(content) {
    const rules=join(content,"rules");
    const register=readFileSync(join(rules,"clarifications.md"),"utf8");
    const notes=new Map(read(join(rules,"html/annotations.json")).annotations.map(a=>[a.id,a]));
    const entries=new Map();
    for(const [,id,status,question] of register.matchAll(/^\| \[(RCL-\d+)\]\(#[^)]+\) \| ([^|]+) \| ([^|]+) \|/gm)){
        const {body,map_views}=notes.get(id);
        const zones=map_views?[...new Set(Object.values(map_views).flat())]:undefined;
        entries.set(id,{status,question,body,zones});
    }
    const drafts=readFileSync(join(root,"docs/questions.md"),"utf8").replaceAll("\r\n","\n");
    for(const [,qid,issue] of drafts.matchAll(/^- \[(Q-\d+) \/ (RCL-\d+)\]\([^)]+\) — /gm))
        entries.get(issue).related=qid;
    for(const [,id,issue,topic,body] of drafts.matchAll(/^- \[(Q-\d+) · (RCL-\d+)\]\([^)]+\) — (.+)\n\n((?:  .+\n)+)/gm))
        entries.set(id,{status:"Open",related:issue,question:topic,body:body.trim().replaceAll(/\s+/g," "),
            zones:entries.get(issue).zones});
    const choices=read(join(scenario,"rulings.json"));
    for(const item of Object.values(choices)){
        const [id]=item.source.match(/RCL-\d+|^Q-\d+$/) || [];
        if(!id)continue;
        const note=entries.get(id);
        if(!note?.body)throw new Error("Missing rules reader entry for "+id);
        if(item.follow_up){
            const extra=entries.get(item.follow_up);
            if(!extra || extra.related!==id)throw new Error("Missing follow-up for "+id);
            item.note={...note,related:item.follow_up,body:note.body+"\n\n"+extra.body};
        }else item.note=note;
    }
    return choices;
}

function publicMetadata() {
    const content = join(root, "game_content");
    const map = read(join(content,"maps/gw36_manual_map.json"));
    const anchors = read(join(scenario,"positions.json")).positions;
    const catalog = file=>read(join(content,"catalog/gw36_v43",file+".json"));
    const units = [...catalog("land_air").units,...catalog("naval").units];
    const benefits=read(join(scenario,"technologies.json"));
    const page=item=>item.source_refs.find(r=>r.source_id==="rulebook")?.pdf_page;
    const extra=read(join(scenario,"charts.json")).extra_units;
    const price = k => k.purchase_costs;
    return {
        outlines,symbols:symbols(map),
        participants:setup.participants, turns:setup.turn_order, islands:setup.islands_pending_ruling,
        monroe:setup.monroe_seas,rulings:tableChoices(content),
        objectives:read(join(scenario,"objectives.json")),nations:read(join(scenario,"nations.json")),
        seats:setup.seats, mapOwners:setup.map_owners,
        zones:Object.fromEntries(Object.entries(map.nodes).map(([key,node])=>[key,{
            name:node.name,terrain:node.terrain,city:node.is_city,victory:node.is_victory_city,
            owner:setup.map_owners[node.original_owner] || "", pos:anchors[key],
            neighbors:node.neighbors.map(e=>[e.neighbor_id,e.passable,e.railway_connection,e.has_river,
                e.river_crossing,e.border_terrain,e.narrow_crossings,e.canal_or_strait,e.gauge_change,
                e.amphibious_assault_allowed!==false]),
        }])),
        units:Object.fromEntries(units.map(u=>[u.id,{name:u.name,classes:u.classes,cost:price(u),stats:u.states,
            hits:u.max_hits,owners:extra[u.id]?.nations,page:page(u),
            modes:u.modes.map(m=>({id:m.id,target:m.threshold,dice:m.dice,sides:m.die_sides,
                range:m.parameters.range,requires:m.requires_technology}))}])),
        facilities:Object.fromEntries(catalog("facilities").facilities.map(f=>[f.id,
            {name:f.name,cost:price(f),capacity:f.production_capacity,repairs:f.repair_capacity,
             damage:f.max_damage,page:page(f)}])),
        tech:Object.fromEntries(catalog("technologies").technologies.map(t=>[t.id,{name:t.name,thresholds:t.thresholds,
            summary:benefits[t.id],unlocks:t.unlocks,from:t.stage_iii_from,
            page:Math.min(...t.rules.filter(r=>!r.id.startsWith("research_")&&r.id!=="technology_lend_lease_restriction")
                .flatMap(r=>r.source_refs.filter(x=>x.source_id==="rulebook").map(x=>x.pdf_page)))}])),
        accesses:Object.fromEntries(Object.entries(map.facilities).map(([id,v])=>[id,v.sea_accesses])),
        convoys:map.convoy_lines.map(r=>({id:r.id,name:r.printed_name,owner:r.beneficiary_nation_id,
            zones:r.sea_zone_ids,cap:r.maximum_ipp_loss,endpoints:r.endpoints.map(e=>e.node_id)})),
        routes:map.exceptional_routes, crossings:map.narrow_crossings,
        regions:map.rail_geography.memberships,
    };
}

function fail(status, message) { throw new RoomError(status,message); }

async function body(req) {
    if (req.headers["content-type"]?.split(";")[0]!=="application/json" || req.headers["content-encoding"])
        fail(415,"Expected JSON.");
    let size=0;
    const chunks=[];
    for await (const chunk of req) {
        size+=chunk.length;
        if (size>8192) fail(413,"Request too large.");
        chunks.push(chunk);
    }
    let value;
    try { value=JSON.parse(Buffer.concat(chunks).toString("utf8")); }
    catch { fail(400,"Invalid JSON."); }
    if (!value || Array.isArray(value) || typeof value!=="object") fail(400,"Expected an object.");
    return value;
}

function headers(res) {
    res.setHeader("Content-Security-Policy", "default-src 'self'; img-src 'self' data: blob:; style-src 'self' 'unsafe-inline'; object-src 'none'; base-uri 'none'; frame-ancestors 'none'; form-action 'self'");
    res.setHeader("X-Content-Type-Options","nosniff");
    res.setHeader("Referrer-Policy","no-referrer");
    res.setHeader("X-Frame-Options","DENY");
    res.setHeader("Cross-Origin-Resource-Policy","same-origin");
    res.setHeader("Cache-Control","no-store");
}
const compressed = new WeakMap();
function send(req,res,contents,type="application/json",code=200) {
    if (res.destroyed || res.writableEnded) return;
    let bytes;
    if (typeof contents==="object" && !Buffer.isBuffer(contents)) {
        const useGzip=/\bgzip\b/.test(req.headers["accept-encoding"] || "");
        if (useGzip && compressed.has(contents)) bytes=compressed.get(contents);
        else {
            bytes=Buffer.from(JSON.stringify(contents));
            if (useGzip) {
                bytes=gzipSync(bytes,{level:2});
                compressed.set(contents,bytes);
            }
        }
        if (useGzip) res.setHeader("Content-Encoding","gzip");
    } else bytes=Buffer.from(contents);
    res.writeHead(code,{"Content-Type":type+"; charset=utf-8","Content-Length":bytes.length});
    res.end(bytes);
}

// A lookup before publication can leave macOS caching the missing hostname
// long after DNS has it. Check the configured resolver before the first fetch.
async function probeTunnel(address,options) {
    const {hostname}=new URL(address);
    await Promise.any([resolve4(hostname),resolve6(hostname)]);
    return fetch(address,options);
}

export async function serve({folder=defaultFolder,hotseat=false,name=hotseat?"hotseat":"world",
    port=hotseat?8342:8341,publicOrigin="",tunnel=false,
    connector="cloudflared",probeLink=probeTunnel,announcementTimeoutMs=60000}={}) {
    if (!engineFile) throw new Error("Build world_engine before starting a room.");
    if (tunnel && publicOrigin) throw new RoomError(400,"Choose one public address.");
    const localOnly=!tunnel && !publicOrigin;
    const requireLocal=()=>{if(!localOnly)throw new RoomError(400,"Hotseat is local only.");};
    if(hotseat)requireLocal();
    let external=publicOrigin?namedOrigin(publicOrigin):"";
    let network=tunnel?"starting":external?"online":"local";
    const room=new Room(folder,name);
    try {
        await room.init();
        if(room.config?.hotseat)requireLocal();
        if(hotseat && room.config && !room.config.hotseat)
            throw new RoomError(409,"This room uses player invitations. Choose a different hotseat name.");
        if(hotseat && !room.config)await room.start({count:3},HOTSEAT);
        hotseat=!!room.config?.hotseat;
    } catch (error) { await room.close(); throw error; }
    const board = ["output/world/board.webp","game_content/maps/gw36map_full.png"]
        .map(p=>join(root,p)).find(existsSync);
    const maps=publicMetadata();
    maps.board=Boolean(board);
    let local="",tunnelProcess,announced="",health,stopping=false;
    const invitations=data=>({...data,external,local,network,canHotseat:localOnly});
    const limits=new Map(),waiting=new Set();
    let epoch=0;
    const changed=()=>{epoch++;for (const wake of [...waiting]) wake();};
    const localHosts=new Set();

    async function api(req,res) {
        headers(res);
        const host=req.headers.host || "";
        const origin=req.headers.origin;
        const trusted=localHosts.has(host);
        const probe=req.method==="GET" && req.url==="/api/health" && announced && "https://"+host===announced;
        if (!trusted && !probe && (!external || "https://"+host!==external)) fail(421,"Unexpected host.");
        const remote=!trusted || req.headers["x-forwarded-for"]!==undefined || req.headers["cf-ray"]!==undefined ||
            req.headers["x-forwarded-host"]!==undefined || req.headers["forwarded"]!==undefined;
        if(hotseat && remote)fail(403,"Hotseat is local only.");
        if (!allowedMethods.has(req.method)) fail(405,"Method not allowed.");
        if (origin && origin!==(trusted?"http://"+host:external)) fail(403,"Invalid origin.");
        if (req.headers["sec-fetch-site"]==="cross-site" && (req.method!=="GET" || req.url.startsWith("/api/")))
            fail(403,"Cross-site request.");
        const url=new URL(req.url,"http://local");
        const path=url.pathname;
        const get=req.method==="GET";
        const reply=data=>send(req,res,data);
        if (get && files.has(path)) {
            const file=files.get(path);
            return send(req,res,readFileSync(join(publicDir,file)),types[file.split(".").pop()]);
        }
        if(get && diceFiles.has(path)){
            const {bytes,type}=diceFiles.get(path);
            res.writeHead(200,{"Content-Type":type,"Content-Length":bytes.length,
                "Cache-Control":"public, max-age=31536000, immutable"});
            return res.end(bytes);
        }
        if (probe) return reply({health});
        if (path==="/api/info" && get) return reply({room:name,started:Boolean(room.config),hostAvailable:!remote,hotseat,boardMoves:true,dice:diceUrls});
        if (path==="/api/claim" && !get) {
            const address=trusted?"localhost":(req.headers["cf-connecting-ip"]||req.socket.remoteAddress);
            const params=await body(req);
            const now=Date.now();
            if (limits.size>=500) for (const [addr,r] of limits) if (r.until<=now) limits.delete(addr);
            const current=limits.get(address);
            if ((!current && limits.size>=500) || (current && current.until>now && current.attempts>=12))
                fail(429,"Too many attempts. Wait a minute.");
            try {
                const result=room.claim(params);
                changed();
                return reply(result);
            } catch (error) {
                if (!current || current.until<=now) limits.set(address,{until:now+60000,attempts:1});
                else current.attempts++;
                throw error;
            }
        }
        // Only an explicitly local table accepts this same-origin request.
        // Multiplayer authentication never treats a request as multiple seats.
        const credential=hotseat && req.headers["x-world-hotseat"]==="1"?HOTSEAT:auth(req);
        const seat=room.authenticate(credential);
        if (seat===null || (seat===0 && remote)) fail(401,"Open your invitation from the host.");
        if (get && path==="/api/meta") return reply(maps);
        if (get && path==="/api/board") {
            if(!board) fail(404,"No local artwork.");
            const mime=board.endsWith(".png")?"image/png":"image/webp";
            res.writeHead(200,{"Content-Type":mime,"Content-Length":statSync(board).size});
            const stream=createReadStream(board);
            stream.on("error",()=>res.destroy());res.on("close",()=>stream.destroy());
            return stream.pipe(res);
        }
        if (get && path==="/api/status") {
            if (Number(url.searchParams.get("revision"))===room.revision &&
                Number(url.searchParams.get("epoch"))===epoch && waiting.size<40) {
                await new Promise(resolve=>{
                    const done=()=>{clearTimeout(timer);waiting.delete(done);res.off("close",done);resolve();};
                    const timer=setTimeout(done,7500);
                    waiting.add(done);res.on("close",done);
                });
            }
            if (seat!==room.authenticate(credential)) fail(401,"Seat no longer available.");
            const previous=Number(url.searchParams.get("layout"));
            return reply({revision:room.revision,epoch,players:room.roster(),network:seat===0?network:undefined,
                layout:previous!==room.layout.version?room.layout:undefined});
        }
        if (!get && path==="/api/layout") {
            const params=await body(req);
            const layout=await room.exclusive(()=>room.arrange(credential,params));
            changed();
            return reply(layout);
        }
        if (get && path==="/api/state")
            return reply(room.update(seat,Number(url.searchParams.get("since")),url.searchParams.get("position")));
        if (get && path==="/api/journal") {
            const before=Number(url.searchParams.get("before")||Number.MAX_SAFE_INTEGER);
            if(!Number.isSafeInteger(before)||before<=0) fail(400,"Bad journal cursor.");
            return reply(room.journal(before,url.searchParams.get("mode")||"all"));
        }
        if (!get && (path==="/api/supply" || path==="/api/declarations")) {
            const params=await body(req);
            const op=path==="/api/supply"?"supply":"declarations";
            return reply(await room.exclusive(()=>room.inspect(credential,op,params)));
        }
        if (!get && path==="/api/preview") {
            const params=await body(req);
            return reply(await room.exclusive(()=>room.preview(credential,params)));
        }
        if (!get && path==="/api/fleet") {
            const params=await body(req);
            return reply(await room.exclusive(async()=>{
                const routes=await room.fleet(credential,params);
                return routes.map(({kind,nation,params},route)=>({kind,nation,params,route}));
            }));
        }
        if (!get && path==="/api/order") {
            if (seat===0) fail(403,"Use a player seat for orders.");
            const command=await body(req);
            const result=await room.exclusive(async()=>{
                const result=await room.select(credential,command);
                if(typeof command.position==="string")
                    result.update=room.update(seat,command.revision,command.position);
                return result;
            });
            changed();
            return reply(result);
        }
        if (seat!==0 && seat!==HOTSEAT) fail(403,"Only the local host can manage the room.");
        if (get && path==="/api/saves") return reply(room.saves());
        if (!get && path==="/api/copy") {
            const params=await body(req);
            return reply(await room.exclusive(()=>room.copy(params)));
        }
        if (hotseat) fail(403,"Hotseat does not use invitations.");
        if (get && path==="/api/lobby") return reply(invitations(room.lobby()));
        if (!get && path==="/api/reconnect") {
            await body(req);
            if (!tunnel || network!=="offline" || stopping) fail(409,"No disconnected tunnel.");
            connect();
            return reply(invitations(room.lobby()));
        }
        if (!get && path==="/api/start") {
            const params=await body(req);
            const together=params.hotseat===true;
            if(together)requireLocal();
            const result=await room.exclusive(async()=>{
                const created=await room.start(params,together?HOTSEAT:null);
                hotseat=together;
                return created;
            });
            changed();
            return reply(invitations(result));
        }
        if (!get && path==="/api/rotate") {
            const {id}=await body(req);
            const result=await room.exclusive(()=>room.rotate(id));
            changed();
            return reply(invitations(result));
        }
        fail(404,"Not found.");
    }

    const server=createServer({requestTimeout:15000,headersTimeout:10000,keepAliveTimeout:6000,
                               maxHeaderSize:8192},(req,res)=>{
        api(req,res).catch(err=>{
            if(res.headersSent) {res.destroy();return;}
            const status=err.status||500;
            if (!err.status) console.error("Room error:",err.message);
            send(req,res,{error:err.status?err.message:"The request could not be completed."},"application/json",status);
        });
    });
    server.maxConnections=96;
    try {
        await new Promise((resolve,reject)=>{
            server.once("error",reject);server.listen(port,"127.0.0.1",resolve);
        });
    } catch(error) {await room.close();throw error;}
    const bound=server.address().port;
    local="http://127.0.0.1:"+bound;
    localHosts.add("127.0.0.1:"+bound);localHosts.add("localhost:"+bound);
    function connect() {
        // A Quick Tunnel must not pick up a named tunnel's ~/.cloudflared
        // configuration or credentials from the host's login environment.
        const env={...process.env,HOME:resolve(folder)};
        for(const name of Object.keys(env))if(name.startsWith("TUNNEL_"))delete env[name];
        const child=spawn(connector,["tunnel","--no-autoupdate","--url",local],{env,stdio:["ignore","ignore","pipe"]});
        tunnelProcess=child;
        if(network!=="starting"){network="starting";changed();}
        health=randomUUID();
        let diagnostic="",retry,delay=1500;
        const unavailable=()=>{
            clearTimeout(retry);
            clearTimeout(deadline);
            if(stopping || tunnelProcess!==child)return;
            external=announced="";
            network="offline";
            tunnelProcess=undefined;
            changed();
            console.log("Remote invitations unavailable. Local saves are intact.");
        };
        // Only time out a missing announcement. Restarting an active tunnel
        // changes the hostname and restarts DNS propagation.
        const deadline=setTimeout(()=>{unavailable();child.kill();},announcementTimeoutMs);
        deadline.unref();
        async function check(){
            let ok=false;
            try {
                // This public, single-purpose probe carries no seat or host credential.
                const res=await probeLink(announced+"/api/health",{redirect:"error",signal:AbortSignal.timeout(5000)});
                ok=res.ok && (await res.json()).health===health;
                if (!res.ok) await res.body?.cancel();
            } catch { /* DNS or the relay may still be starting. */ }
            if(stopping || tunnelProcess!==child)return;
            if(!ok) {
                retry=setTimeout(check,delay).unref();
                delay=Math.min(delay*2,10000);
                return;
            }
            external=announced;
            network="online";
            console.log("Player address",external);
            changed();
        }
        child.stderr.on("data",chunk=>{
            if(stopping || tunnelProcess!==child || announced)return;
            diagnostic=(diagnostic+chunk.toString()).slice(-4000);
            const address=diagnostic.match(/https:\/\/[a-z0-9-]+\.trycloudflare\.com\b/i);
            if(!address)return;
            clearTimeout(deadline);
            announced=namedOrigin(address[0]);
            check();
        });
        child.once("error",unavailable);
        child.once("exit",unavailable);
    }
    if(tunnel)connect();
    return {server,room,local,adminURL:hotseat?local+"/":local+"/#host="+room.hostKey,close:async()=>{
        stopping=true;
        tunnelProcess?.kill();
        for (const wake of [...waiting]) wake();
        server.closeAllConnections();
        await new Promise(resolve=>server.close(resolve));
        await room.close();
    }};
}

if (process.argv[1] && import.meta.url===pathToFileURL(resolve(process.argv[1])).href) {
    const {values}=parseArgs({options:{room:{type:"string"},port:{type:"string"},hotseat:{type:"boolean"},
        origin:{type:"string"},online:{type:"boolean"},open:{type:"boolean"}}});
    if (values.online && values.origin) throw new Error("Choose --online or --origin.");
    const app=await serve({name:values.room,hotseat:values.hotseat,port:values.port===undefined?undefined:Number(values.port),
        publicOrigin:values.origin,tunnel:values.online});
    console.log(app.room.config?.hotseat?"Play all sides locally":"Local host controls (private)",app.adminURL);
    if (values.open && process.platform==="darwin") spawn("open",[app.adminURL],{stdio:"ignore"});
    let stopping=false;
    const stop=async()=>{if(stopping)return;stopping=true;await app.close();};
    process.on("SIGINT",stop);process.on("SIGTERM",stop);
}
