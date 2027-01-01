import { createHash, randomBytes, timingSafeEqual } from "node:crypto";
import { chmodSync, linkSync, mkdirSync, mkdtempSync, readFileSync, rmSync } from "node:fs";
import { DatabaseSync } from "node:sqlite";
import { join } from "node:path";
import { deflateSync, inflateSync } from "node:zlib";
import { Engine, powerFor, seatFor, setup, root } from "./engine.mjs";
import { outlines } from "./geometry.mjs";
import { allowedSpot, minPin } from "./public/placement.js";
import { afterOrder, stacksIn } from "./public/stacks.js";
import { outcomes } from "./history.mjs";
import { changes, combatChanges } from "./public/updates.js";
import { quantityLimit, stackKey, summarize } from "./public/orders.js";
import { movementPhase, movement } from "./public/movement.js";
import { canEdit, editableOrders, editMoves, addMove, commandFor, fleetOrders, replayMoves, resolveMove, restorePins } from "./moves.mjs";

const read = path=>JSON.parse(readFileSync(join(root, "game_content",path)));
const settingCount=Object.keys(read("scenarios/world_1936/rulings.json")).length + setup.islands_pending_ruling.length;
const catalog = path=>read("catalog/gw36_v43/"+path+".json");
const keyed = items=>Object.fromEntries(items.map(item=>[item.id,item]));
const map=read("maps/gw36_manual_map.json");
const actionMeta = {
    participants:setup.participants,zones:map.nodes,
    accesses:Object.fromEntries(Object.entries(map.facilities).map(([id,v])=>[id,v.sea_accesses])),
    units:keyed([...catalog("land_air").units,...catalog("naval").units]),
    facilities:keyed(catalog("facilities").facilities),tech:keyed(catalog("technologies").technologies),
};

const token = () => randomBytes(32).toString("base64url");
const hash = value => createHash("sha256").update(value).digest();
const seed = () => randomBytes(8).readBigUInt64BE().toString();
// Only the loopback hotseat server can supply this capability. It cannot
// be sent in an HTTP header or confused with a player or host token.
export const HOTSEAT = Symbol("local hotseat");
const pack = value => deflateSync(JSON.stringify(value), {level: 2});
const unpack = data => JSON.parse(inflateSync(data));
export class RoomError extends Error {
    constructor(status, message) { super(message); this.status = status; }
}
const requireThat = (ok, status, message) => {
    if (!ok) throw new RoomError(status, message);
};

export function distribution(count) {
    // Two seats are a house arrangement. The printed chart begins at three.
    if (count === 2) return Object.fromEntries(Object.entries(setup.seats[3]).map(([k, n]) => [k, n === 1 ? 1 : 2]));
    requireThat(Number.isInteger(count) && count >= 3 && count <= 9, 400, "Choose between two and nine seats.");
    const result={...setup.seats[Math.min(count,6)]};
    // RB §2.1 suggests these additional seats after the six-player chart.
    for (const [i,id] of ["ccp","kmt","france"].entries()) if(count>=7+i)result[id]=7+i;
    return result;
}

function assignments(count, custom) {
    const seats = distribution(count);
    if (custom === undefined) return seats;
    requireThat(custom && typeof custom === "object" && !Array.isArray(custom) &&
        Object.keys(custom).length === Object.keys(seats).length, 400, "Missing nations.");
    for (const nation of Object.keys(seats)) {
        requireThat(Number.isInteger(custom[nation]) && custom[nation] >= 1 && custom[nation] <= count, 400, "Invalid player number.");
        seats[nation] = custom[nation];
    }
    requireThat(new Set(Object.values(seats)).size === count, 400, "Assign at least one nation to each seat.");
    requireThat(seats.fec === seats.anzac && seats.anzac === seats.great_britain, 400, "The Commonwealth shares a seat.");
    return seats;
}

function publicAction(action) {
    const {kind, nation, params, type, fromType, cost, interrupt} = action;
    return {kind, nation, params, type, fromType, cost, interrupt, stack:action.stack, capacity:action.capacity, rail:action.rail};
}

// Advance only forced combat choices. An interrupt, a second option or a
// phase boundary always leaves control with the players.
const forcedCombat=new Set(["land_take_casualty","naval_take_casualty","naval_shore_casualty",
    "air_choose_casualty","land_pair_artillery","land_progress_battle","naval_progress_battle",
    "naval_finish_battle","air_progress_mission","naval_finish_shore_selection"]);

export class Room {
    constructor(folder, name = "world") {
        requireThat(typeof name==="string" && /^[a-zA-Z0-9_-]{1,48}$/.test(name), 400, "Use a short save name with letters, digits, dashes or underscores.");
        mkdirSync(folder, {recursive: true, mode: 0o700});
        this.name = name;
        this.folder = folder;
        this.file = join(folder,name+".sqlite");
        this.db=new DatabaseSync(this.file);
        try {
            if (process.platform!=="win32") chmodSync(this.file,0o600);
            // One process owns the engine and the seat cache for this file.
            this.db.exec(`
                PRAGMA locking_mode=EXCLUSIVE;
                PRAGMA journal_mode=WAL;
                PRAGMA synchronous=FULL;
                BEGIN EXCLUSIVE;
                CREATE TABLE IF NOT EXISTS game(id INTEGER PRIMARY KEY CHECK(id=1), config TEXT NOT NULL, position BLOB NOT NULL,
                                                revision INTEGER NOT NULL, key TEXT NOT NULL);
                CREATE TABLE IF NOT EXISTS journal(revision INTEGER PRIMARY KEY, entry TEXT NOT NULL);
                CREATE TABLE IF NOT EXISTS seats(id INTEGER PRIMARY KEY, invite TEXT, session BLOB, name TEXT);
                CREATE TABLE IF NOT EXISTS turns(revision INTEGER PRIMARY KEY, date INTEGER NOT NULL,
                    turn TEXT NOT NULL, phase TEXT NOT NULL, position BLOB NOT NULL, key TEXT NOT NULL);
                CREATE TABLE IF NOT EXISTS layouts(revision INTEGER PRIMARY KEY, version INTEGER NOT NULL, points TEXT NOT NULL);
                CREATE TABLE IF NOT EXISTS movement(id INTEGER PRIMARY KEY CHECK(id=1), position BLOB NOT NULL, orders TEXT NOT NULL);
                COMMIT;
            `);
        } catch (error) {
            this.db.close();
            if (error.errcode===5 || error.errcode===6)
                throw new RoomError(409,"This room is already open. Stop the other host before resuming.");
            throw error;
        }
        this.engine = null;
        this.revision = 0;
        this.layout = {version:0,points:{}};
        this.moves = null;
        this.present = new Map();
        this.pending = Promise.resolve();
        this.queued = 0;
        this.hostKey = token();
        this.cached = new Map();
    }

    async init() {
        const row = this.db.prepare("SELECT * FROM game").get();
        if (row) {
            this.config = JSON.parse(row.config);
            this.revision = row.revision;
            await this.recover();
        }
    }

    async recover() {
        this.engine?.close();
        this.engine = new Engine();
        const row = this.db.prepare("SELECT * FROM game").get();
        if (!row) return;
        const fresh = await this.engine.request({op:"open", settings: this.config.settings, seats:this.config.seats, seed: seed()});
        requireThat(fresh.definition === this.config.definition, 409, "Game sources changed. Resume using the saved version.");
        this.config.settings=fresh.table;
        const result = await this.engine.request({op:"restore", save: unpack(row.position)});
        requireThat(result.snapshot.key === row.key, 409, "Saved position mismatch.");
        const saved=result.snapshot.world.player_seats;
        requireThat(!saved || Object.entries(this.config.seats).every(([id,seat])=>saved[id]===seat),
            409,"Saved seat assignments changed.");
        this.revision = row.revision;
        const movement=this.db.prepare("SELECT orders FROM movement").get();
        this.moves=movement?JSON.parse(movement.orders):null;
        const layout=this.db.prepare("SELECT version,points FROM layouts ORDER BY revision DESC LIMIT 1").get();
        this.layout=layout?{version:layout.version,points:JSON.parse(layout.points)}:{version:0,points:{}};
        this.publish(result);
    }

    publish(result) {
        this.previous=null;
        this.position = result;
        this.cached.clear();
        this.offers = new Map();
        if (!result.snapshot.terminal) for (const [index, a] of result.actions.entries()) {
            const seat = seatFor(result.snapshot, a, this.config.seats);
            if (!this.offers.has(seat)) this.offers.set(seat, new Map());
            this.offers.get(seat).set(index,a);
        }
    }

    exclusive(task) {
        requireThat(this.queued < 8, 429, "Room is busy. Try again.");
        this.queued++;
        const running = this.pending.then(task).finally(() => this.queued--);
        this.pending = running.catch(() => {});
        return running;
    }

    commit(task) {
        this.db.exec("BEGIN IMMEDIATE");
        try { task(); this.db.exec("COMMIT"); }
        catch (error) { this.db.exec("ROLLBACK"); throw error; }
    }

    async start({count, settings = {}, seats, quickCombat=false}, mode=null) {
        requireThat(!this.config, 409, "This save already contains a game.");
        requireThat(settings && !Array.isArray(settings) && typeof settings === "object" &&
            Object.keys(settings).length <= settingCount && Object.values(settings).every(v => typeof v==="string" && v.length < 60),
            400, "Invalid table settings.");
        requireThat(typeof quickCombat==="boolean",400,"Invalid combat preference.");
        const hotseat=mode===HOTSEAT;
        if(hotseat)requireThat(count===3 && seats===undefined,400,"Hotseat uses one seat per alliance.");
        const selected = assignments(count, seats);
        const worker = new Engine();
        try {
            const position = await worker.request({op:"open", settings, seats:selected, seed: seed()});
            const config = {seats: selected, count, settings: position.table, definition: position.definition, quickCombat};
            if(hotseat)config.hotseat=true;
            const encoded = pack(await worker.request({op:"save"}));
            this.commit(() => {
                this.db.prepare("INSERT INTO game VALUES (1,?,?,?,?)")
                    .run(JSON.stringify(config), encoded, 1, position.snapshot.key);
                this.newSeats(config);
                this.saveTurn(1,position.snapshot,encoded);
            });
            this.engine=worker;
            this.config=config;
            this.revision=1;
            this.publish(position);
            return this.lobby();
        } catch (error) {
            worker.close();
            if (error.message.startsWith("Unknown table choice:"))
                throw new RoomError(400,"Invalid table choice.");
            throw error;
        }
    }

    newSeats({count,hotseat,seats}) {
        if(hotseat){
            const add=this.db.prepare("INSERT INTO seats(id, name) VALUES (?,?)");
            add.run(seats.germany,"Axis");
            add.run(seats.ussr,"Comintern");
            add.run(seats.great_britain,"Allies");
            return;
        }
        const add=this.db.prepare("INSERT INTO seats(id, invite) VALUES (?,?)");
        for (let i=1;i<=count;i++) add.run(i, token());
    }

    saveTurn(revision,snapshot,encoded) {
        const {date,turn,phase,key}=snapshot;
        this.db.prepare("INSERT INTO turns VALUES(?,?,?,?,?,?)").run(revision,date,turn,phase,encoded,key);
    }

    // At most one layout per order number. Changes never consume a game
    // revision, close someone's order preview, or advance the engine.
    saveLayout(revision,layout) {
        this.db.prepare("INSERT OR REPLACE INTO layouts VALUES(?,?,?)")
            .run(revision,layout.version,JSON.stringify(layout.points));
    }

    arrange(auth,{revision,version,unit,zone,x,y,reset=false}) {
        const seat=this.authenticate(auth);
        requireThat(seat!==null,401,"Session expired.");
        requireThat(this.position && !this.position.snapshot.terminal,409,"This game is not in progress.");
        requireThat(version===this.layout.version,409,"The arrangement changed. Try again.");
        const points=reset?{}:{...this.layout.points};
        if(reset) {
            requireThat(reset===true && (seat===0 || seat===HOTSEAT),403,"Only the host can reset the layout.");
        } else {
            requireThat(seat!==0,403,"Use a player seat to arrange units.");
            const {snapshot}=this.position;
            requireThat(revision===this.revision,409,"The position changed. Try again.");
            requireThat(typeof unit==="string" && Object.hasOwn(snapshot.units,unit),400,"Choose a unit.");
            const u=snapshot.units[unit];
            const owner=this.config.seats[powerFor(snapshot,u.owner)];
            requireThat(owner && (seat===HOTSEAT || owner===seat),403,"This force belongs to another player.");
            requireThat(zone===u.zone,409,"The stack changed zones.");
            const stack=Array.from(stacksIn(snapshot,zone).values()).find(s=>s.ids.includes(unit));
            if(x===null && y===null) {
                for(const id of stack.ids)delete points[id];
            } else {
                requireThat(allowedSpot(outlines.zones[zone],x,y),400,"Keep the piece inside its tile.");
                for(const [id,[px,py]] of Object.entries(points))
                    requireThat(stack.ids.includes(id) || snapshot.units[id].zone!==zone ||
                        Math.hypot(px-x,py-y)>=minPin*2,409,"That spot is taken. Try another.");
                for(const id of stack.ids)points[id]=[x,y];
            }
        }
        const next={version:version+1,points};
        const moves=reset && this.moves?{...this.moves,orders:this.moves.orders.map(({pins,...o})=>o)}:this.moves;
        this.commit(()=>{
            this.saveLayout(this.revision,next);
            if(moves!==this.moves)this.db.prepare("UPDATE movement SET orders=? WHERE id=1").run(JSON.stringify(moves));
        });
        this.moves=moves;
        this.layout=next;
        this.cached.clear();
        return next;
    }

    saves() {
        requireThat(this.position,409,"Start a game first.");
        const {date,turn,phase}=this.position.snapshot;
        return [{revision:this.revision,date,turn,phase,current:true},
            ...this.db.prepare("SELECT revision,date,turn,phase FROM turns WHERE revision<? ORDER BY revision DESC")
                .all(this.revision)];
    }

    async copy({name,revision}) {
        requireThat(this.position && Number.isSafeInteger(revision) && revision>0,400,"Choose a saved position.");
        const game=this.db.prepare("SELECT * FROM game").get();
        const selected=revision===game.revision?game:
            this.db.prepare("SELECT * FROM turns WHERE revision=?").get(revision);
        requireThat(selected,409,"That position is no longer current. Reopen the list of saves.");
        requireThat(typeof name==="string" && name.length>0,400,"Name the new room.");
        const staging=mkdtempSync(join(this.folder,".copy-"));
        try {
            const copy=new Room(staging,name);
            try {
                copy.commit(()=>{
                    copy.db.prepare("INSERT INTO game VALUES(1,?,?,?,?)").run(game.config,selected.position,revision,selected.key);
                    const order=copy.db.prepare("INSERT INTO journal VALUES(?,?)");
                    for (const row of this.db.prepare("SELECT * FROM journal WHERE revision<=?").iterate(revision))
                        order.run(row.revision,row.entry);
                    for (const row of this.db.prepare("SELECT * FROM turns WHERE revision<=?").iterate(revision))
                        copy.saveTurn(row.revision,row,row.position);
                    const layout=copy.db.prepare("INSERT INTO layouts VALUES(?,?,?)");
                    for (const row of this.db.prepare("SELECT * FROM layouts WHERE revision<=?").iterate(revision))
                        layout.run(row.revision,row.version,row.points);
                    if(revision===game.revision && this.moves){
                        const moves=this.db.prepare("SELECT * FROM movement").get();
                        copy.db.prepare("INSERT INTO movement VALUES(1,?,?)").run(moves.position,moves.orders);
                    }
                    copy.newSeats(this.config);
                });
                copy.db.exec("PRAGMA wal_checkpoint(TRUNCATE)");
            } finally { await copy.close(); }
            // Publish the complete file in one step, never replacing an existing room.
            try { linkSync(copy.file,join(this.folder,name+".sqlite")); }
            catch (e) {
                if (e.code==="EEXIST") throw new RoomError(409,"This name is taken. Choose a new room name.");
                throw e;
            }
            return {name,revision};
        } finally { rmSync(staging,{recursive:true,force:true}); }
    }

    authenticate(secret) {
        if(secret===HOTSEAT && this.config?.hotseat)return HOTSEAT;
        if (typeof secret !== "string" || secret.length !== 43) return null;
        const digest=hash(secret);
        if (timingSafeEqual(hash(this.hostKey), digest)) return 0;
        const row=this.db.prepare("SELECT id FROM seats WHERE session=?").get(digest);
        if (!row) return null;
        this.present.set(row.id, Date.now());
        return row.id;
    }

    claim({invite, name}) {
        requireThat(this.config && !this.config.hotseat && typeof invite==="string" && invite.length===43, 403, "Invalid invitation.");
        requireThat(typeof name==="string" && name.trim().length>0 && name.length<=36 && !/[\u0000-\u001f\u007f]/u.test(name),
            400, "Enter a name of at most 36 characters.");
        const key=token();
        const seat=this.db.prepare("UPDATE seats SET invite=NULL, session=?, name=? WHERE invite=? AND session IS NULL RETURNING id")
            .get(hash(key),name.trim(),invite);
        requireThat(seat,403,"Invitation expired or already used. Ask the host for a new link.");
        this.present.set(seat.id,Date.now());
        this.cached.clear();
        return {key,seat:seat.id};
    }

    rotate(id) {
        requireThat(!this.config?.hotseat,403,"Hotseat has no invitations.");
        requireThat(Number.isInteger(id),400,"Unknown seat.");
        const result=this.db.prepare("UPDATE seats SET name=NULL, session=NULL, invite=? WHERE id=?").run(token(),id);
        requireThat(result.changes===1,400,"Unknown seat.");
        this.present.delete(id);
        this.cached.clear();
        return this.lobby();
    }

    roster(admin=false) {
        return this.db.prepare("SELECT id,name,invite FROM seats ORDER BY id").all().map(row => ({
            id: row.id, name: row.name, online: this.config?.hotseat || Date.now()-(this.present.get(row.id) || 0)<20000,
            ...(admin ? {invite:row.invite} : {}),
        }));
    }

    lobby() {
        return {room:this.name,config:this.config || null,revision:this.revision,layoutVersion:this.layout.version,players:this.roster(true),
                assignments:Object.fromEntries(Array.from({length:8},(_,i)=>[i+2,distribution(i+2)])),
                islands:setup.islands_pending_ruling};
    }

    state(seat) {
        requireThat(this.position,409,"Game has not started.");
        if (this.cached.has(seat)) return this.cached.get(seat);
        const {snapshot} = this.position;
        const together=seat===HOTSEAT;
        requireThat(!together || this.config.hotseat,403,"This room uses player invitations.");
        const actingSeat=snapshot.terminal?null:seatFor(snapshot,null,this.config.seats);
        const menu=together && !snapshot.terminal?this.position.actions.entries():this.offers.get(seat)||[];
        const offers = Array.from(menu, ([i,a])=>({index:i,...publicAction(a)}));
        const recent = this.db.prepare("SELECT entry FROM journal ORDER BY revision DESC LIMIT 65").all()
            .map(row=>JSON.parse(row.entry));
        // In hotseat the client follows the current decision. The engine
        // keeps the separate seats for consent, disputes and the journal.
        const body={room:this.name,seat:together?actingSeat:seat,revision:this.revision,players:this.roster(),config:this.config,
            actingSeat,
            powers:seat?Object.keys(snapshot.nations).filter(id=>{
                const owner=this.config.seats[powerFor(snapshot,id)];
                return together?!!owner:owner===seat;
            }):[],
            layout:this.layout,snapshot,offers,recent,movement:editableOrders(this.moves,together?actingSeat:seat)};
        this.cached.set(seat,body);
        return body;
    }

    update(seat,revision,key) {
        const view=this.state(seat);
        const from=this.previous;
        if(!from || from.revision!==revision || from.snapshot.key!==key)return view;
        if(seat===HOTSEAT && (view.snapshot.terminal || seatFor(from.snapshot,null,this.config.seats)!==view.seat))return view;
        from.patch??=changes(from.snapshot,view.snapshot);
        const {config,snapshot,recent,...player}=view;
        // Never derive orders from a previous seat or a client-supplied list.
        return {...player,base:{revision,key},patch:from.patch,recent:recent.filter(r=>r.revision>revision)};
    }

    async select(auth,params) {
        const previous={revision:this.revision,snapshot:this.position?.snapshot};
        const result=params.moves!==undefined?await this.move(auth,params):
            params.edit!==undefined?await this.edit(auth,params):await this.play(auth,params);
        this.previous=previous;
        return result;
    }

    movementSeat(auth,{revision,position}){
        requireThat(this.position && !this.position.snapshot.terminal,409,"This game is not in progress.");
        const {snapshot}=this.position;
        const user=this.authenticate(auth),seat=seatFor(snapshot,null,this.config.seats);
        requireThat(user===HOTSEAT || user===seat,403,"Only the moving player can change these orders.");
        requireThat(revision===this.revision && position===snapshot.key,409,"The position has changed. Review the latest orders.");
        requireThat(movementPhase(snapshot) && !snapshot.terminal && !snapshot.prompt,409,"Finish the current decision first.");
        return seat;
    }

    async fleet(auth,params){
        const seat=this.movementSeat(auth,params);
        const {indices}=params;
        requireThat(Array.isArray(indices) && indices.length && indices.length<=128 &&
            new Set(indices).size===indices.length,400,"Choose ships in one sea zone.");
        const units=indices.map(index=>{
            const {action,seat:owner}=this.choice(auth,{...params,index});
            requireThat(owner===seat && !action.interrupt && action.kind==="naval_start_move",403,"Only movable ships can sail.");
            return action.params.unit;
        });
        if(this.engine.dead)await this.recover();
        let routes;
        try {routes=await fleetOrders(this.engine,this.position.snapshot,units);}
        catch {throw new RoomError(422,"These ships cannot sail as one fleet.");}
        return routes.filter(a=>seatFor(this.position.snapshot,a,this.config.seats)===seat);
    }

    async move(auth,params){
        const seat=this.movementSeat(auth,params);
        const {moves,confirmed}=params,start=this.position.snapshot;
        requireThat(Array.isArray(moves) && moves.length>=1 && moves.length<=256,400,"Choose units to move.");
        if(this.engine.dead)await this.recover();
        const batch=this.revision+1,queue=[],chosen=new Set();
        for(const item of moves){
            let action;
            if(Number.isSafeInteger(item)){
                const choice=this.choice(auth,{...params,index:item});
                requireThat(choice.seat===seat,403,"These units belong to a different player.");
                action=choice.action;
            }else{
                requireThat(Number.isSafeInteger(item?.route),400,"Choose a legal route.");
                const routes=await this.fleet(auth,{...params,indices:item.indices});
                action=routes[item.route];
            }
            const leg=action && movement(start,action);
            requireThat(leg && leg.to===params.zone && !leg.units.some(id=>chosen.has(id)),400,"Choose one route per unit to the same destination.");
            for(const id of leg.units)chosen.add(id);
            queue.push({action,...leg});
        }
        const moved=[],skipped=[],events=[];
        let review=null;
        for(const [i,leg] of queue.entries()){
            const now=this.position.snapshot;
            if(now.prompt || now.terminal || now.phase!==start.phase || now.turn!==start.turn ||
                now.date!==start.date || now.actor!==start.actor)break;
            const action=i===0?leg.action:await resolveMove(this.engine,this.position,leg.action,leg.units,this.config.seats,seat);
            if(!action){skipped.push(...leg.units);continue;}
            // A confirmation covers the first order only. Follow-up
            // attacks still require a new preview against the latest state.
            const impact=await this.engine.request(commandFor(now,action,"preview"));
            const consequences=impact.wars.length || impact.payments.length || impact.rolls.length ||
                impact.rollPending || impact.decision;
            if(consequences && (i!==0 || confirmed!==true)){
                review={impact,units:leg.units};
                break;
            }
            const result=await this.record(seat,action,false,batch);
            moved.push(...leg.units);
            events.push(...result.events);
            // A declared land attack can also roll income. Preserve
            // that result and recheck the other requested attackers.
            // A separate decision or combat roll always stops the group.
            const declaration=impact.wars.length && action.kind==="movement_route" &&
                result.events.every(e=>e.purpose==="world_income");
            if(!this.moves && !declaration)break;
        }
        return {revision:this.revision,events,moved,skipped,review};
    }

    async edit(auth,params){
        const seat=this.movementSeat(auth,params);
        const before=this.position.snapshot;
        const edits=params.edit;
        requireThat(this.moves?.seat===seat && edits && typeof edits==="object",409,"There are no editable moves here.");
        const moves=editMoves(this.moves,edits);
        requireThat(moves,400,"Choose a move from the current phase.");
        const changed=edits.redo?this.moves.redo.at(-1):moves.redo.at(-1);
        const ids=new Set(changed.map(key=>Number(key.split("/")[0])));
        const zones=[...new Set(moves.orders.filter(o=>ids.has(o.id)).map(o=>o.to))];
        const names=zones.map(key=>actionMeta.zones[key].name).join(", ");
        const entry={revision:this.revision+1,seat,date:before.date,phase:before.phase,at:new Date().toISOString(),
            name:this.roster().find(p=>p.id===seat).name,automatic:false,events:[],
            action:{kind:edits.redo?"redo_move":"cancel_move",nation:before.turn,params:{orders:[...ids],zones,units:changed.map(key=>key.slice(key.indexOf("/")+1))}},
            caption:(edits.redo?"Restored":"Cancelled")+" movement to "+names+" · "+changed.length+" unit"+(changed.length===1?"":"s")};
        try {
            if(this.engine.dead)await this.recover();
            const row=this.db.prepare("SELECT position FROM movement").get();
            const next=await replayMoves(this.engine,unpack(row.position),moves,this.config.seats);
            await this.storePosition(before,next,entry,moves);
            return {revision:this.revision,events:[],caption:entry.caption};
        } catch {
            await this.recover();
            throw new RoomError(409,"Another order depends on that move. Cancel the later move first.");
        }
    }

    async play(auth, params) {
        const result=await this.manual(auth,params);
        if (!this.config.quickCombat || result.stopped)return result;
        const start=result.revision;
        // The cap leaves a valid human-readable menu even for a large fleet.
        while(this.revision-start<64) {
            const {snapshot,actions}=this.position;
            if (snapshot.terminal || actions.length!==1 || actions[0].interrupt ||
                !forcedCombat.has(actions[0].kind))break;
            const next=actions[0];
            const seat=seatFor(snapshot,next,this.config.seats);
            try {
                const step=await this.record(seat,next,true);
                result.events.push(...step.events);
                result.revision=step.revision;
            } catch (error) {
                if (!(error instanceof RoomError) || error.status!==422)throw error;
                result.stopped="Automatic combat paused. Review the latest order.";
                break;
            }
        }
        if(this.revision>start)result.automatic=this.revision-start;
        return result;
    }

    choice(auth,{revision,index,position}) {
        let seat=this.authenticate(auth);
        requireThat(seat,403,"Sign in with a player invitation.");
        requireThat(revision===this.revision && (position===undefined || position===this.position.snapshot.key),
            409,"The position has changed. Review the latest turn.");
        // The engine numbers actions across all seats, including interrupts.
        // Resolve the issuing seat from this revision, never from the client.
        if(seat===HOTSEAT)seat=[...this.offers.keys()].find(id=>this.offers.get(id).has(index));
        const action=this.offers?.get(seat)?.get(index);
        requireThat(action,403,"No such action for this seat.");
        return {seat,action};
    }

    async inspect(auth,op,{revision,nation,zone}) {
        requireThat(this.authenticate(auth)!==null,401,"Session expired.");
        requireThat(this.position && revision===this.revision,409,"Position changed. Check the latest position.");
        const {snapshot}=this.position;
        const country=snapshot.nations[nation];
        requireThat(typeof nation==="string" && Object.hasOwn(snapshot.nations,nation) &&
            !country.surrendered && !country.incorporated && !country.eliminated,400,"Choose an active nation.");
        if(op==="supply")requireThat(typeof zone==="string" && Object.hasOwn(actionMeta.zones,zone),400,"Choose a zone.");
        else requireThat(op==="declarations",400,"Unknown question.");
        if (this.engine.dead)await this.recover();
        return this.engine.request({op,key:snapshot.key,nation,zone:op==="supply"?zone:undefined});
    }

    async preview(auth,params) {
        const {action}=this.choice(auth,params);
        if(this.engine.dead)await this.recover();
        try {
            return await this.engine.request({op:"preview",key:this.position.snapshot.key,id:action.id,
                interrupt:action.interrupt,nation:action.nation});
        } catch {
            throw new RoomError(422,"Preview unavailable. Review the latest position.");
        }
    }

    async manual(auth, {revision, index, quantity=1, position}) {
        const {seat,action}=this.choice(auth,{revision,index,position});
        const start=this.position.snapshot;
        requireThat(Number.isInteger(quantity) && quantity>0 && quantity<=64,400,"Invalid quantity.");
        if (quantity===1) return this.record(seat,action);
        const group=stackKey(start,action);
        const buy=action.kind==="economy_purchase";
        const queue=[action];
        if (group && !buy) for (const other of this.offers.get(seat).values()) {
            if (other!==action && other.kind===action.kind && stackKey(start,other)===group) queue.push(other);
        }
        requireThat(quantity<=quantityLimit(start,action,queue.length),400,"These orders cannot be combined.");
        // A repeat can only use another original piece, offered again by the
        // engine to the same player at the same price. Each order is durable.
        const wars=s=>JSON.stringify(Object.entries(s.nations).map(([id,n])=>[id,n.enemies]));
        const original=wars(start);
        let result;
        for (let i=0;i<quantity;i++) {
            const now=this.position.snapshot;
            if (i && (result.events.length || now.terminal || now.prompt!==start.prompt || now.actor!==start.actor ||
                now.turn!==start.turn || now.date!==start.date || now.phase!==start.phase || wars(now)!==original)) break;
            const expected=queue[buy?0:i];
            const next=i===0?action:Array.from(this.offers.get(seat)?.values()||[]).find(a=>
                a.id===expected.id && a.nation===expected.nation && stackKey(now,a)===group);
            if (!next) break;
            try { result=await this.record(seat,next,false,revision+1); }
            catch(error) {
                if (result && error instanceof RoomError && error.status===422)
                    return {...result,completed:i,stopped:"The next order was refused. See the log before continuing."};
                throw error;
            }
        }
        return {...result,completed:this.revision-revision};
    }

    async record(seat,action,automatic=false,batch) {
        const before=this.position.snapshot,revision=this.revision;
        try {
            if (this.engine.dead) await this.recover();
            requireThat(before.key===this.position.snapshot.key,409,"The position has changed.");
            const next=await this.engine.request(commandFor(before,action,"select"));
            const entry={revision:revision+1,seat,date:before.date,phase:before.phase,
                         at:new Date().toISOString(),action:publicAction(action),events:next.events,
                         ...outcomes(actionMeta,before,next.snapshot),
                         name:automatic?null:this.roster().find(p=>p.id===seat).name,automatic};
            const combat=combatChanges(before,next.snapshot,action,next.events);
            if(combat)entry.combat=combat;
            entry.caption=summarize(actionMeta,before,entry);
            const moves=canEdit(before,next,action)?addMove(this.moves,before,entry,batch,this.layout):null;
            await this.storePosition(before,next,entry,moves);
            return {revision:this.revision,events:entry.events};
        } catch(e) {
            await this.recover();
            if (e instanceof RoomError) throw e;
            console.error("Order rejected in "+before.turn+" "+before.phase+":", e.message);
            throw new RoomError(422,"Order refused by the engine. The position did not change.");
        }
    }

    async storePosition(before,next,entry,moves){
        for(const action of next.actions)seatFor(next.snapshot,action,this.config.seats);
        const encoded=pack(await this.engine.request({op:"save"}));
        const revision=entry.revision;
        let layout=afterOrder(this.layout,before,next.snapshot);
        if(entry.action.kind==="cancel_move"){
            layout=restorePins(layout,next.snapshot,moves);
            if(layout!==this.layout)layout.version=this.layout.version+1;
        }
        this.commit(()=>{
            // The original save never leaves the host. Discard it on a
            // roll, a response, a declaration or the end of movement.
            if(!moves && this.moves)this.db.exec("DELETE FROM movement");
            if(moves && !this.moves)this.db.prepare("INSERT INTO movement SELECT 1,position,? FROM game WHERE id=1")
                .run(JSON.stringify(moves));
            if(moves && this.moves)this.db.prepare("UPDATE movement SET orders=? WHERE id=1").run(JSON.stringify(moves));
            const update=this.db.prepare("UPDATE game SET revision=?,position=?,key=? WHERE id=1 AND revision=? AND key=?")
                .run(revision,encoded,next.snapshot.key,revision-1,before.key);
            requireThat(update.changes===1,409,"Another order was committed first.");
            this.db.prepare("INSERT INTO journal VALUES(?,?)").run(revision,JSON.stringify(entry));
            if(layout!==this.layout)this.saveLayout(revision,layout);
            if(!next.snapshot.terminal && (next.snapshot.turn!==before.turn || next.snapshot.date!==before.date))
                this.saveTurn(revision,next.snapshot,encoded);
        });
        this.revision=revision;
        this.moves=moves;
        this.layout=layout;
        this.publish(next);
    }

    journal(before = Number.MAX_SAFE_INTEGER,mode="all") {
        const modes={all:"",highlights:"AND json_extract(entry,'$.highlight')=1",
            rolls:"AND json_array_length(entry,'$.events')>0"};
        requireThat(Object.hasOwn(modes,mode),400,"Choose a log filter.");
        return this.db.prepare("SELECT entry FROM journal WHERE revision < ? "+modes[mode]+" ORDER BY revision DESC LIMIT 200")
            .all(before).map(row=>JSON.parse(row.entry));
    }

    async close() {
        await this.pending;
        this.engine?.close();
        this.db.close();
    }
}
