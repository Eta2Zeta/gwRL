import {zoneAt} from "./outlines.js";
import {areasFor,arrangeForces,arrangeSites,allowedSpot,facilityScale,radiusRatio} from "./placement.js";
import {paintCounter,paintFacility,countersFor} from "./counters.js";
import {nationCode,nationInk,pieceIcon,pieceLabel} from "./pieces.js";
import {power,pretty,what,zoneName} from "./orders.js";
import {rollName,rollRows} from "./updates.js";

// Hit testing, counter placement and saved locations share the original board
// coordinate system. A route always uses the engine's actual path.
const byId = id => document.getElementById(id);
const clamp = (v,min,max) => Math.max(min,Math.min(max,v));
const WIDTH = 9900, HEIGHT = 4888,MAX_SCALE=6;
export const colors = {axis:"#ec9677",allies:"#81baff",comintern:"#f1c151",neutral:"#d3d5c3"};
export const ownerColor = (state,id) => colors[state.nations[id]?.side] || colors.neutral;
const wrapped = x => ((x%WIDTH)+WIDTH)%WIDTH;

export class Board {
    constructor(meta,pick,arrange,notify) {
        this.meta=meta;
        this.canvas=byId("board");
        this.ctx=this.canvas.getContext("2d");
        this.zones=Object.entries(meta.zones);
        this.areas=areasFor(meta);
        for(const area of this.areas.values()){
            area.path=new Path2D();
            for(const p of area.rings) {
                area.path.moveTo(p[0],p[1]);
                for(let i=2;i<p.length;i+=2)area.path.lineTo(p[i],p[i+1]);
                area.path.closePath();
            }
        }
        this.arrange=arrange;this.notify=notify;
        this.counters=[];this.sites=[];this.highlight=new Set();this.placing=null;
        this.cx=3050;this.cy=1390;this.scale=.34;
        this.pick=pick;this.select=null;this.pointer=new Map();
        this.options={pieces:true,facilities:true,names:false,neighbors:true,borders:false,rail:false,rivers:false,convoys:false,art:true};
        this.hover=null;this.route=[];this.frame=0;this.targets=new Map();
        this.bind();
        this.resize();
        this.observer=new ResizeObserver(()=>this.resize());
        this.observer.observe(this.canvas);
    }

    async artwork(blob) {
        const image=new Image();
        const src=URL.createObjectURL(blob);
        try {
            image.src=src;
            await image.decode();
            this.image=image;
            this.draw();
        } finally {URL.revokeObjectURL(src);}
    }

    update(snapshot,myPowers,layout,revision) {
        if(snapshot!==this.state){
            this.cancelDrag();
            this.placing=null;
        }
        this.state=snapshot;this.myPowers=myPowers;
        this.revision=revision;
        this.war=new Set(Object.values(snapshot.battles).filter(b=>!b.plan).map(b=>b.zone));
        this.contested=snapshot.battles[snapshot.decisionBattle]?.zone;
        this.setLayout(layout);
    }

    setLayout(layout){
        if(this.layout && layout.version<this.layout.version)return;
        const repositioned=this.layout && layout.version!==this.layout.version;
        if(repositioned)this.cancelBox();
        if((this.drag||this.placing) && this.layout.version!==layout.version){
            this.cancelDrag();
            this.placing=null;
            this.notify("The layout changed. Drag again to arrange this stack.");
        }
        this.layout=layout;
        this.canvas.dataset.layout=String(layout.version);
        this.places=arrangeForces(this.areas,this.state,layout);
        this.facilities=arrangeSites(this.areas,this.state,this.meta.symbols,this.places);
        this.unitsDirty=true;
        if(repositioned)this.clearHover();
        this.draw();
    }

    get minScale() { return Math.min(this.w/WIDTH,this.h/HEIGHT); }
    resize() {
        this.cancelBox();
        const rect=this.canvas.getBoundingClientRect();
        this.w=rect.width;this.h=rect.height;
        this.ratio=Math.min(window.devicePixelRatio||1,2);
        this.canvas.width=this.w*this.ratio;this.canvas.height=this.h*this.ratio;
        if(!this.w || !this.h) return;
        this.scale=clamp(this.scale,this.minScale,MAX_SCALE);
        this.constrain();
        this.draw();
    }
    constrain() {
        this.cancelBox();
        this.unitsDirty=true;
        this.cx=wrapped(this.cx);
        const dh=this.h/(2*this.scale);
        this.cy=dh*2>=HEIGHT ? HEIGHT/2 : clamp(this.cy,dh*.62,HEIGHT-dh*.62);
    }
    center(z,zoom=true) {
        const target=this.meta.zones[z];
        if(!target?.pos)return;
        [this.cx,this.cy]=target.pos;
        if(zoom)this.scale=Math.max(this.scale,Math.min(.67,Math.max(.52,this.w/1400)));
        this.constrain();this.draw();
    }
    closeUp(id,unit) {
        this.center(id);
        const place=this.places.get(id);
        const spot=unit && place?.spots.find(p=>p.stack.ids.includes(unit));
        if(spot){this.cx=spot.x;this.cy=spot.y;}
        else if(place?.spots.length) {
            const xs=place.spots.map(p=>p.x),ys=place.spots.map(p=>p.y);
            this.cx=(Math.min(...xs)+Math.max(...xs))/2;
            this.cy=(Math.min(...ys)+Math.max(...ys))/2;
        }
        this.scale=Math.min(MAX_SCALE,Math.max(this.scale,1.25,37*radiusRatio/(place?.radius||34)));
        if(this.w<=760)this.cy-=13/this.scale;
        this.options.pieces=true;
        byId("layer-pieces").checked=true;
        this.constrain();this.draw();
    }
    placeStack(id,unit){
        this.closeUp(id,unit);
        const p=this.places.get(id).spots.find(p=>p.stack.ids.includes(unit))||this.places.get(id).compact;
        this.placing={id,unit,revision:this.revision,version:this.layout.version,x:p.x,y:p.y};
        this.draw();
    }
    finishPlacement([x,y]){
        const {id,unit,revision,version}=this.placing;
        this.placing=null;
        this.draw();
        if(!allowedSpot(this.areas.get(id).rings,x,y))return this.notify("Placement cancelled.");
        this.arrange({unit,zone:id,x,y,revision,version});
    }
    active() {
        const who=this.state.actor,home=this.state.nations[who]?.capital;
        const first=Object.keys(this.state.land).find(z=>this.state.land[z].owner===who);
        this.center(this.contested || home || first || Object.values(this.state.units).find(u=>u.owner===who)?.zone,true);
    }
    zoom(factor,x=this.w/2,y=this.h/2) {
        const next=clamp(this.scale*factor,this.minScale,MAX_SCALE);
        this.cx+=(x-this.w/2)*(1/this.scale-1/next);
        this.cy+=(y-this.h/2)*(1/this.scale-1/next);
        this.scale=next;this.constrain();this.draw();
    }
    focus(z) {this.cancelBox();this.select=z;this.placing=null;this.draw();}
    emphasize(ids) {this.highlight=new Set(ids||[]);this.draw();}
    preview(route) {this.route=route || [];this.draw();}
    destinations(targets,building=false) {
        this.targets=targets;this.building=building;
        this.draw();
    }
    screen(id,reference=this.w/2) {
        return this.project(...this.meta.zones[id].pos,reference);
    }
    project(x,y,reference=this.w/2) {
        let px=(x-this.cx)*this.scale+this.w/2;
        px+=Math.round((reference-px)/(WIDTH*this.scale))*WIDTH*this.scale;
        return [px,(y-this.cy)*this.scale+this.h/2];
    }
    boardPoint(x,y) {
        return [wrapped(this.cx+(x-this.w/2)/this.scale),this.cy+(y-this.h/2)/this.scale];
    }
    hit(x,y) {
        const point=this.boardPoint(x,y);
        // A port button may sit offshore. Position uses the underlying tile
        // and the same rounded coordinates and margin as a saved pin.
        if(this.placing){
            const {id}=this.placing;
            return {id:allowedSpot(this.areas.get(id).rings,...point.map(Math.round))?id:null};
        }
        this.projectUnits();
        const counter=this.counters.find(p=>Math.abs(p.x-x)<=p.w/2 && Math.abs(p.y-y)<=p.h/2);
        const site=!counter && this.sites.find(p=>Math.max(Math.abs(p.x-x),Math.abs(p.y-y))<=p.w/2);
        const inside=zoneAt(this.areas,...point);
        const id=this.targets.has(inside)?inside:counter?.id || site?.f.zone || inside;
        return {id,counter,site};
    }
    draw() {
        if (!this.frame) this.frame=requestAnimationFrame(()=>{
            this.frame=0;this.paint();
        });
    }
    line(ids,color,weight,dash=[],arrow=false) {
        if (ids.length<2 || ids.some(z=>!this.meta.zones[z])) return;
        const c=this.ctx,period=WIDTH*this.scale;
        let last=this.screen(ids[0])[0];
        const points=ids.map(z=>{
            const p=this.screen(z,last);last=p[0];return p;
        });
        const xs=points.map(p=>p[0]);
        const min=Math.min(...xs),max=Math.max(...xs);
        for(let dx=Math.ceil(-max/period)*period;dx+min<=this.w;dx+=period) {
            c.save();c.translate(dx,0);c.lineJoin="round";c.lineCap="round";
            c.beginPath();
            for (const p of points)c.lineTo(...p);
            c.setLineDash(dash);
            if(arrow){c.strokeStyle="#102735d6";c.lineWidth=weight+4;c.stroke();}
            c.strokeStyle=color;c.lineWidth=weight;c.stroke();
            if(arrow){
                const [x,y]=points.at(-1),[px,py]=points.at(-2);
                c.translate(x,y);c.rotate(Math.atan2(y-py,x-px));c.translate(-17,0);
                c.beginPath();c.moveTo(0,0);c.lineTo(-13,-7);c.lineTo(-13,7);c.closePath();
                c.fillStyle=color;c.fill();
            }
            c.restore();
        }
    }
    paintTiles(c,art,period,left,top) {
        const s=this.scale;
        for(let dx=left-Math.ceil(left/period)*period;dx<this.w;dx+=period){
            c.save();c.translate(dx,top);c.scale(s,s);c.lineJoin="round";
            for(const [id,a] of this.areas){
                if(dx+a.right*s<0||dx+a.left*s>this.w||top+a.bottom*s<0||top+a.top*s>this.h)continue;
                const land=this.state.land[id],occupied=land&&land.owner!==this.meta.zones[id].owner;
                const base=land?nationInk(land.owner):"#347799";
                if(!art){
                    c.fillStyle=land?"#f8efd7":"#12425b";
                    c.fill(a.path,"evenodd");
                    c.fillStyle=land?base+"61":"#4587a333";
                    c.fill(a.path,"evenodd");
                }
                if(!art || this.options.borders || occupied){
                    c.lineWidth=(occupied?2.8:1)/s;
                    c.strokeStyle=occupied?base:art?"#fffce977":"#08253288";
                    c.stroke(a.path);
                }
            }
            const mark=(id,ink,shade,weight)=>{
                const a=this.areas.get(id);
                c.fillStyle=shade;c.fill(a.path,"evenodd");
                c.lineWidth=(weight+1.9)/s;c.strokeStyle="#071c288c";c.stroke(a.path);
                c.lineWidth=weight/s;c.strokeStyle=ink;c.stroke(a.path);
            };
            for(const id of this.war)mark(id,"#ff855a","#ee5c363d",2.1);
            if(!this.box?.ids)for(const id of this.targets.keys())mark(id,"#59ffd6","#30edab50",2.3);
            if(this.hover && this.hover!==this.select)mark(this.hover,"#fffbe6","#fbfbea26",1.45);
            if(this.select)mark(this.select,"#ffe595","#f8cc5a32",2.6);
            if(this.drag?.active){
                const {token,valid,drop}=this.drag;
                mark(token.id,valid?"#87ffea":"#ff8c64","#3acbb331",2.4);
                if(drop && drop!==token.id)mark(drop,valid?"#fff1a0":"#ff896f",valid?"#ffe5954d":"#ee5c3633",3);
            }
            if(this.placing)mark(this.placing.id,"#87ffea","#3acbb331",2.4);
            c.restore();
        }
    }

    // Repeat objects in the next world copy at the horizontal seam.
    copies([bx,by],visit) {
        const [px,y]=this.project(bx,by,-36),period=WIDTH*this.scale;
        if(y< -44 || y>this.h+44)return;
        for(let x=px<-36?px+period:px;x<=this.w+40;x+=period)visit(x,y);
    }
    // A click can arrive after a search or pan, before the next animation
    // frame. Use the same projection for picking and drawing.
    projectUnits(){
        if(!this.unitsDirty)return;
        this.unitsDirty=false;
        this.counters=[];this.sites=[];
        if(this.options.facilities && this.scale>=facilityScale){
            for(const {f,id,center,printed,radius}of this.facilities){
                const w=printed?clamp(this.scale*30,12,37):Math.min(29,this.scale*Math.min(31,radius*1.3));
                if(w<13)continue;
                this.copies(center,(x,y)=>this.sites.push({x,y,w,f,id,printed}));
            }
        }
        if(!this.options.pieces)return;
        for(const [id,zone]of this.places) {
            for(const spot of countersFor(zone,this.scale)){
                this.copies([spot.x,spot.y],(x,y)=>{
                    const own=spot.compact?zone.stacks.some(t=>this.myPowers.has(t.u.owner)):
                        this.myPowers.has(spot.stack.u.owner);
                    this.counters.push({...spot,id,x,y,own});
                });
            }
        }
    }
    paintUnits(c,art){
        this.projectUnits();
        for(const {f,x,y,w,printed} of this.sites){
            if(!art || !printed || f.damage || this.scale>=1.2)
                paintFacility(c,x,y,w,f,this.state.land[f.zone]?.owner);
        }
        const highlighted=this.box?.ids??this.highlight;
        for(const token of this.counters){
            if(this.drag?.active && token.stack===this.drag.token.stack)c.globalAlpha=.28;
            const selected=token.compact?token.zone.stacks.some(s=>s.ids.some(k=>highlighted.has(k))):
                token.stack.ids.some(k=>highlighted.has(k));
            paintCounter(c,token,selected);
            if((this.box?.ids || this.movement?.size) && selected && token.w>=17){
                c.save();
                c.translate(token.x+token.w/2,token.y-token.h/2);
                c.beginPath();c.arc(0,0,7,0,Math.PI*2);
                c.fillStyle="#146b58";c.fill();
                c.strokeStyle="#fffef0";c.lineWidth=1.7;c.stroke();
                c.beginPath();c.moveTo(-3,0);c.lineTo(-1,2);c.lineTo(3,-2.5);c.stroke();
                c.restore();
            }
            c.globalAlpha=1;
        }
        if(this.drag?.active){
            const {token,x,y}=this.drag;
            paintCounter(c,{...token,x,y},true);
        }
    }
    paint() {
        if (!this.w || !this.h || !this.state)return;
        const c=this.ctx,s=this.scale,drawArt=this.image&&this.options.art;
        const banner=byId("placing");
        banner.hidden=!this.placing;
        if(this.placing)banner.textContent="Select a spot in "+this.meta.zones[this.placing.id].name+". Tap outside or press Esc to cancel.";
        const period=WIDTH*s;
        c.setTransform(this.ratio,0,0,this.ratio,0,0);
        c.fillStyle="#163b4d";c.fillRect(0,0,this.w,this.h);
        const left=this.w/2-this.cx*s,top=this.h/2-this.cy*s;
        c.save();
        if(drawArt) {
            c.globalAlpha=.91;
            for(let x=left-Math.ceil(left/period)*period;x<this.w;x+=period)
                c.drawImage(this.image,x,top,period,HEIGHT*s);
            c.globalAlpha=1;
            c.fillStyle="#0d233126";c.fillRect(0,top,this.w,HEIGHT*s);
        }
        this.paintTiles(c,drawArt,period,left,top);
        const near = this.select ? this.meta.zones[this.select].neighbors : [];
        if (this.options.rail) for(const ends of Object.values(this.state.railroads)) {
            this.line(Object.keys(ends),Object.values(ends).some(Boolean)?"#e86e45":"#fff5d5",2.5,[5,3]);
        }
        if(this.options.rivers)for(const [id,z] of this.zones)
            for(const [to,,,river]of z.neighbors)if(river && id<to)this.line([id,to],"#8ae5f9",3);
        if(this.options.convoys) for(const r of this.meta.convoys)
            this.line([r.endpoints[0],...r.zones,r.endpoints[1]],"#ffe59e",2,[6,5]);
        if (this.options.neighbors && !this.building && !this.movement?.size && !this.drag?.active && !this.box?.ids) for (const [to,passable] of near)
            this.line([this.select,to],passable?"#fff9bfca":"#f38b76",1.8,passable?[]:[3,6]);
        const visual=this.route.filter(z=>this.meta.zones[z]);
        // A two-coast facility faces each sea from its land zone. A line
        // between the seas would imply an unrelated movement route.
        if(this.drag?.active && this.drag.drop && this.drag.valid && this.drag.drop!==this.drag.token.id){
            this.line([this.drag.token.id,this.drag.drop],"#ffdf83",3,[],true);
        }else if(this.building){
            for(const adjacent of visual.slice(1))this.line([visual[0],adjacent],"#ffda76",4);
        }else if (visual.length>1)this.line(visual,"#ffda76",4,[],true);
        this.paintUnits(c,drawArt);
        const labels=[];
        for(const [id,z]of this.zones) {
            const primary=id===this.select || id===this.hover || visual.includes(id) || id===this.contested;
            const target=!this.box?.ids && this.targets.has(id),major=z.victory;
            if(!primary && !target && !((this.options.names||!drawArt)&&(s>.29||major)))continue;
            this.copies(z.pos,(x,y)=>labels.push({x,y,name:z.name,primary,target,major}));
        }
        labels.sort((a,b)=>Number(b.primary)-Number(a.primary)||Number(b.target)-Number(a.target)||Number(b.major)-Number(a.major));
        c.font="600 11px system-ui";c.textBaseline="middle";c.textAlign="center";
        const drawn=[];
        for(const {x,y,name,primary,target} of labels) {
            const w=c.measureText(name).width+10;
            const offsets=drawArt?[30,-27,52,-52,0]:[0,24,-24,48,-48];
            const dy=offsets.find(i=>!drawn.some(a=>Math.abs(x-a.x)<(w+a.w)/2+3 && Math.abs(y+i-a.y)<19) &&
                !this.counters.some(t=>Math.abs(x-t.x)<(w+t.w)/2+1&&Math.abs(y+i-t.y)<t.h/2+10) &&
                !this.sites.some(t=>Math.abs(x-t.x)<(w+t.w)/2+1&&Math.abs(y+i-t.y)<t.w/2+10));
            if(dy===undefined)continue;
            const ty=y+dy;
            c.fillStyle=primary?"#fff0bc":target?"#0c4a44":"#0f2836ec";c.beginPath();c.roundRect(x-w/2,ty-9,w,18,4);c.fill();
            c.fillStyle=primary?"#15303a":"#fffdf2";c.fillText(name,x,ty);drawn.push({x,y:ty,w});
        }
        if(this.placing){
            const {x,y,id}=this.placing;
            const [px,py]=this.project(x,y);
            c.beginPath();c.arc(px,py,11,0,Math.PI*2);
            c.strokeStyle="#102834";c.lineWidth=5;c.stroke();
            c.strokeStyle=allowedSpot(this.areas.get(id).rings,x,y)?"#e5ff96":"#ff6d45";
            c.lineWidth=3;c.stroke();
        }
        if(this.box?.ids){
            const {left,top,right,bottom}=this.box;
            c.beginPath();c.rect(left,top,right-left,bottom-top);
            c.fillStyle="#5bffca20";c.fill();
            c.lineWidth=4;c.strokeStyle="#092f3bcb";c.stroke();
            c.lineWidth=2;c.strokeStyle="#87ffea";c.stroke();
        }
        c.restore();
    }
    // Use the projected centers, including user positions and copies on
    // either side of the map seam. Preview locally until the button lifts.
    updateBox(x,y){
        const b=this.box;
        if(!b.ids && Math.hypot(x-b.x,y-b.y)<=5)return;
        x=clamp(x,0,this.w);y=clamp(y,0,this.h);
        b.left=Math.min(b.x,x);b.right=Math.max(b.x,x);
        b.top=Math.min(b.y,y);b.bottom=Math.max(b.y,y);
        this.projectUnits();
        const inside=this.counters.filter(p=>p.x>=b.left && p.x<=b.right && p.y>=b.top && p.y<=b.bottom);
        b.ids=this.movement.boxUnits(inside,b.add);
        const n=b.ids.size;
        this.tip(x,y,[n+" unit"+(n===1?"":"s")+" selected"]);
        this.draw();
    }
    cancelBox(){
        if(!this.box)return;
        const {pointerId}=this.box;
        this.box=null;
        if(this.canvas.hasPointerCapture(pointerId))this.canvas.releasePointerCapture(pointerId);
        this.clearHover();
    }
    cancelDrag(){
        this.cancelBox();
        if(this.drag?.active)this.movement?.endDrag();
        this.drag=null;
        this.canvas.style.cursor="";
        byId("hover").hidden=true;
    }
    tip(x,y,lines) {
        const hover=byId("hover");
        hover.textContent=lines.filter(Boolean).join("\n");
        hover.hidden=false;
        const w=hover.offsetWidth,h=hover.offsetHeight;
        // Keep the count outside the box when there is room, including
        // when selecting from bottom right to top left.
        const left=this.box && x<this.box.x?x-w-14:x+14;
        const above=this.box?y<this.box.y:y>h+20;
        hover.style.left=clamp(left,3,this.w-w-5)+"px";
        hover.style.top=clamp(above?y-h-13:y+16,3,this.h-h-3)+"px";
    }
    hoverInfo(x,y,{id,counter,site}) {
        this.hover=id;
        if(this.placing){
            this.canvas.style.cursor=this.placing.id===id?"crosshair":"not-allowed";
            this.tip(x,y,[this.placing.id===id?"Place this stack":"Cancel placement"]);
            this.draw();
            return;
        }
        const area=this.state.land[id],where=this.places.get(id),n=this.targets.get(id);
        const nation=key=>this.meta.participants[key]?.name||"Unoccupied";
        const show=s=>s.ids.length+" × "+pieceLabel(s.u.type,this.meta.units[s.u.type].name)+
            " · "+nation(s.u.owner)+" ("+nationCode(s.u.owner)+")"+
            (s.u.damage?" · "+s.u.damage+" damage":"")+(s.u.port?" · In port":s.u.aboard?" · Aboard":"");
        const stack=counter&&!counter.compact?counter.stack:null;
        const force=stack?[show(stack)]:where?.stacks.slice(0,6).map(show)||[];
        const moving=this.movement?.hint(id,counter);
        this.canvas.style.cursor=this.building?(n?"pointer":"default"):moving&&n?"pointer":
            counter?.own&&stack&&!this.state.terminal?"grab":"pointer";
        this.tip(x,y,[this.meta.zones[id].name+(area?" · "+nation(area.owner)+" · "+area.value+" IPP":""),
            site?this.meta.facilities[site.f.type].name+(site.f.damage?" · Damage "+site.f.damage:""):"",
            ...force,!stack&&where?.stacks.length>6?"+"+(where.stacks.length-6)+" more stacks":"",
            counter?.more?"See Zone for "+counter.more+" additional stacks":"",
            this.building?(n?"Select "+this.meta.zones[id].name:""):moving || (n?n+" matching order"+(n===1?"":"s"):counter?.compact?"Zoom in for pieces":
                stack && counter.own&&!this.state.terminal?"Drag to arrange within this tile":"")]);
        this.draw();
    }
    bind() {
        const el=this.canvas,hover=byId("hover");
        const position=e=>{
            const r=el.getBoundingClientRect();return [e.clientX-r.left,e.clientY-r.top];
        };
        const clear=()=>{hover.hidden=true;this.hover=null;el.style.cursor="";this.draw();};
        this.clearHover=clear;
        const pointer=this.pointer;
        const canBox=()=>this.movement?.enabled && !this.placing && !this.building;
        // Browsers can fire contextmenu on either press or release. Only
        // pointerup decides whether this was a single click or a box.
        el.addEventListener("contextmenu",e=>{if(canBox())e.preventDefault();});
        el.addEventListener("pointerdown",e=>{
            if(!this.state || this.box)return;
            if(canBox() && (e.button===2 || (e.button===0 && e.ctrlKey))){
                if(pointer.size)return;
                e.preventDefault();clear();
                el.focus({preventScroll:true});
                el.setPointerCapture(e.pointerId);
                const [x,y]=position(e);
                this.box={pointerId:e.pointerId,x,y,add:e.shiftKey};
                el.style.cursor="crosshair";
                return;
            }
            if(e.button!==0)return;
            clear();el.setPointerCapture(e.pointerId);
            const [x,y]=position(e);
            pointer.set(e.pointerId,[x,y]);this.start=[x,y];
            this.moved=pointer.size>1;
            const {counter}=this.hit(x,y);
            if(this.moved)this.cancelDrag();
            else if(!this.placing && !this.building && counter?.own && !this.state.terminal &&
                (!counter.compact || this.movement?.draggable(counter)))
                this.drag={token:counter,version:this.layout.version,revision:this.revision};
        });
        el.addEventListener("pointermove",e=>{
            if (!this.state) return;
            const [x,y]=position(e);
            if(this.box){
                if(e.pointerId===this.box.pointerId)this.updateBox(x,y);
                return;
            }
            if (!pointer.has(e.pointerId)) {
                if(pointer.size)return;
                const hit=this.hit(x,y);
                if((!hit.id && !this.placing) || e.pointerType==="touch")return clear();
                return this.hoverInfo(x,y,hit);
            }
            if(pointer.size>=2){
                const [[a,b],[u,v]]=[...pointer.values()];
                const before=Math.hypot(a-u,b-v);pointer.set(e.pointerId,[x,y]);
                const [[i,j],[k,l]]=[...pointer.values()];
                if(before>1)this.zoom(Math.hypot(i-k,j-l)/before,(i+k)/2,(j+l)/2);
                return;
            }
            const [px,py]=pointer.get(e.pointerId);
            if(Math.hypot(x-this.start[0],y-this.start[1])>5)this.moved=true;
            if(this.moved && this.drag) {
                const d=this.drag;
                if(!d.active)d.group=this.movement?.startDrag(d.token);
                d.active=true;d.x=x;d.y=y;
                const point=this.boardPoint(x,y);
                d.drop=x>=0 && x<this.w && y>=0 && y<this.h?zoneAt(this.areas,...point):null;
                const local=d.drop===d.token.id;
                const outcome=!local && d.drop && d.group?this.movement.dragHint(d.group,d.drop):null;
                d.valid=local?!d.token.compact && allowedSpot(this.areas.get(d.token.id).rings,...point.map(Math.round)):
                    !!outcome?.valid;
                el.style.cursor=d.valid?"grabbing":"not-allowed";
                this.tip(x,y,[outcome?.text || (d.valid?"Arrange in "+this.meta.zones[d.token.id].name:
                    d.group?"Drop in a highlighted zone":"Keep the stack inside its tile")]);
            } else if(this.moved){
                this.cx-=(x-px)/this.scale;this.cy-=(y-py)/this.scale;this.constrain();
            }
            pointer.set(e.pointerId,[x,y]);this.draw();
        });
        el.addEventListener("pointerup",e=>{
            if(this.box?.pointerId===e.pointerId){
                if(!canBox())return this.cancelBox();
                this.updateBox(...position(e));
                const {ids,x,y}=this.box;
                this.cancelBox();
                if(ids)return this.movement.choose(ids);
                return this.movement.toggleCounter(this.hit(x,y).counter);
            }
            if(!pointer.delete(e.pointerId))return;
            const [x,y]=position(e),d=this.drag;
            this.cancelDrag();clear();
            if(d?.active){
                if(x<0||y<0||x>=this.w||y>=this.h)return;
                const point=this.boardPoint(x,y),target=zoneAt(this.areas,...point);
                if(target && target!==d.token.id && d.group)
                    return this.movement.drop(d.group,target);
                if(d.token.compact)return;
                const [bx,by]=point.map(Math.round);
                if(!allowedSpot(this.areas.get(d.token.id).rings,bx,by))
                    return this.notify("The stack stayed in place. Select an order to move between tiles.");
                this.arrange({unit:d.token.stack.ids[0],zone:d.token.id,x:bx,y:by,revision:d.revision,version:d.version});
            } else if(!this.moved){
                if(this.placing){
                    return this.finishPlacement(this.boardPoint(x,y).map(Math.round));
                }
                const {id,counter,site}=this.hit(x,y);
                if(!id)return;
                if(this.movement?.enabled && e.shiftKey && counter)return this.movement.toggleCounter(counter);
                if(this.movement?.size && this.movement.pick(id,counter))return;
                if(counter?.compact&&!this.building&&!this.targets.has(id))this.closeUp(id);
                this.pick(id,counter&&!counter.compact&&!counter.more?counter.stack:null,site?.id);
            }
        });
        el.addEventListener("pointercancel",e=>{pointer.delete(e.pointerId);this.moved=true;this.cancelDrag();clear();});
        el.addEventListener("lostpointercapture",e=>{if(this.box?.pointerId===e.pointerId)this.cancelBox();});
        el.addEventListener("blur",()=>this.cancelBox());
        window.addEventListener("blur",()=>this.cancelBox());
        el.addEventListener("pointerleave",()=>{if(!pointer.size&&!this.box)clear();});
        el.addEventListener("wheel",e=>{e.preventDefault();if(!pointer.size&&!this.box)this.zoom(Math.exp(-e.deltaY*.0018),...position(e));},{passive:false});
        el.addEventListener("keydown",e=>{
            if(e.key==="Escape"){
                if(this.box || this.drag || this.placing)e.stopPropagation();
                this.moved=true;this.placing=null;this.cancelDrag();clear();return;
            }
            if (["-","+","="].includes(e.key))this.zoom(e.key==="-"?.76:1.31);
            const [x,y]=({ArrowLeft:[-1,0],ArrowRight:[1,0],ArrowUp:[0,-1],ArrowDown:[0,1]})[e.key]||[0,0];
            if(this.placing){
                const cursor=this.placing;
                if(e.key==="Enter"){e.preventDefault();this.finishPlacement([cursor.x,cursor.y]);return;}
                if(x||y){
                    e.preventDefault();
                    const step=e.shiftKey?1:Math.max(1,Math.round(8/this.scale));
                    cursor.x+=x*step;cursor.y+=y*step;
                    this.draw();
                }
            }else if(x||y){
                e.preventDefault();this.cx+=x*70/this.scale;this.cy+=y*70/this.scale;this.constrain();this.draw();
            }
        });
        for (const control of document.querySelectorAll("[data-view]"))control.onclick=()=>{
            const mode=control.dataset.view;
            if(mode==="world"||mode==="turn")this.placing=null;
            if(mode==="world"){this.scale=this.minScale;this.cx=WIDTH/2;this.cy=HEIGHT/2;this.constrain();this.draw();}
            else if(mode==="turn")this.active();
            else if(mode==="layers")byId("layers").hidden=!byId("layers").hidden;
            else this.zoom(mode==="plus"?1.32:.76);
        };
        for(const [key,name] of Object.entries({pieces:"Unit stacks",facilities:"Facility markers",borders:"Tile outlines",names:"Zone names",neighbors:"Selected borders",
            rail:"Railways",rivers:"River routes",convoys:"Convoy lines",art:"Board artwork"})){
            const label=document.createElement("label"),input=document.createElement("input");input.type="checkbox";
            input.id="layer-"+key;
            input.checked=this.options[key];
            input.onchange=()=>{
                this.cancelBox();
                this.options[key]=input.checked;
                if(key==="pieces" || key==="facilities")this.unitsDirty=true;
                this.draw();
            };
            label.append(input,name);byId("layers").append(label);
        }
    }
}

// Blender rendered a throw for every D6 and D12 face. Each WebP contains
// eight frames per row. The small sheet of resting faces also works alone.
let diceUrls,faces,motion;
const loading=new Map();
function loadSheet(key){
    if(!diceUrls?.[key])return Promise.resolve(null);
    if(!loading.has(key)){
        const image=new Image();
        image.decoding="async";
        image.src=diceUrls[key];
        const ready=image.decode().then(()=>image,()=>{loading.delete(key);return null;});
        loading.set(key,ready);
    }
    return loading.get(key);
}
export function prepareDice(urls){
    if(!urls || diceUrls)return;
    diceUrls=urls;
    loadSheet("faces").then(sheet=>faces=sheet);
    if(!matchMedia("(prefers-reduced-motion: reduce)").matches)loadMotion();
}
function loadMotion(){
    if(!diceUrls?.motion)return null;
    return motion??=fetch(diceUrls.motion).then(r=>r.ok?r.json():null).catch(()=>null)
        .then(data=>{if(!data)motion=null;return data;});
}
const keyFor=d=>d.sides+"-"+d.faces.at(-1);
function dieStage(el,canvas){
    const stage=el("span","dieStage",el("span","contactShadow"),canvas);
    stage.setAttribute("aria-hidden","true");
    return stage;
}

function drawFrame(canvas,sheet,cols,i){
    const ctx=canvas.getContext("2d"),size=sheet.naturalWidth/cols;
    ctx.clearRect(0,0,canvas.width,canvas.height);
    ctx.drawImage(sheet,i%cols*size,Math.floor(i/cols)*size,size,size,0,0,canvas.width,canvas.height);
}

function land({canvas,die,box}){
    box.dataset.value=die.value;
    box.classList.remove("queued","tossing");
    canvas.style.transform="";
    canvas.style.opacity="";
    const shadow=canvas.previousElementSibling;
    shadow.style.transform="";
    shadow.style.opacity="";
    const face=die.faces.at(-1);
    const index=face-1+(die.sides===12?6:0)+(die.hit?18:0);
    if(faces)drawFrame(canvas,faces,6,index);
    else{
        // Older running hosts and unavailable artwork must never block a decision.
        const ctx=canvas.getContext("2d"),size=canvas.width;
        ctx.clearRect(0,0,size,size);
        ctx.fillStyle=die.hit?"#ffd784":"#fffbed";
        ctx.font="bold "+size*.51+"px system-ui";
        ctx.textAlign="center";ctx.textBaseline="middle";
        ctx.fillText(face,size/2,size/2);
        if(diceUrls)loadSheet("faces").then(sheet=>{
            if(!sheet)return;
            faces=sheet;
            if(box.dataset.value!==undefined)drawFrame(canvas,sheet,6,index);
        });
    }
}

// Fit the recorded travel to the free space on this line. Stagger the
// farthest die first so a second one can follow it across the tray.
function launch(cells){
    const rows=new Map();
    for(const cell of cells){
        const group=cell.box.parentElement;
        const rect=cell.canvas.getBoundingClientRect(),tray=group.getBoundingClientRect();
        const size=Math.max(1,rect.width),key=Math.round(rect.top);
        if(!rows.has(group))rows.set(group,new Map());
        const lines=rows.get(group);
        if(!lines.has(key)){
            const top=group.closest(".volley")?.getBoundingClientRect().top??tray.top;
            const above=lines.size?2:rect.top-Math.max(top,tray.top-7);
            lines.set(key,{left:(rect.left-tray.left)/size,above:above/size,cells:[]});
        }
        lines.get(key).cells.push(cell);
    }
    for(const lines of rows.values())for(const {left,above,cells:line} of lines.values()){
        for(const [i,c] of line.entries()){
            // The corners of a tumbling cube project further than its
            // face at rest. Reserve that space on the leading edges.
            const margin=c.die.sides===6 ? .13 : .012;
            c.run=clamp(left-margin,0,line.length>1?1.18:1.9);
            const highest=Math.max(...c.frames.map(p=>-p[1]));
            c.vertical=clamp((above-margin)*1000/Math.max(1,highest),.06,1);
            c.delay+=Math.min(240,(line.length-i-1)*74);
        }
    }
}

// Only blit the recorded image and place its shadow. Browser frames can
// be skipped on a busy device without slowing the throw.
function display(cell,index){
    if(cell.last===index)return;
    cell.last=index;
    const {canvas,sheet,frames,run,vertical}=cell;
    if(cell.box.classList.contains("queued")){
        cell.box.classList.remove("queued");cell.box.classList.add("tossing");
    }
    const [dx,dy,shadowY,scale,shadowScale,alpha]=frames[index];
    const x=dx*run/10;
    const top=Math.min(6,dy*vertical/10);
    const fade=Math.min(1,(index+1)/4);
    drawFrame(canvas,sheet,8,index);
    canvas.style.transform="translate("+x+"%,"+top+"%) scale("+scale/1000+")";
    canvas.style.opacity=fade;
    const shadow=canvas.previousElementSibling;
    shadow.style.transform="translate("+x+"%,"+shadowY*vertical/10+"%) scale("+shadowScale/1000+")";
    shadow.style.opacity=fade*alpha/1000;
}

function toss(cells,settle,done,skip){
    const reduced=matchMedia("(prefers-reduced-motion: reduce)");
    let frame,start,timer,cancelled=false;
    const interrupt=()=>{if(document.hidden || reduced.matches)skip();};
    function cancel(){
        cancelled=true;
        clearTimeout(timer);
        cancelAnimationFrame(frame);
        document.removeEventListener("visibilitychange",interrupt);
        reduced.removeEventListener("change",interrupt);
    }
    function animate(now){
        start??=now;
        let pending=false;
        for(const c of cells){
            if(c.box.dataset.value!==undefined)continue;
            const elapsed=now-start-c.delay;
            if(!c.sheet || !c.frames?.length || elapsed>=c.duration){settle(c);continue;}
            pending=true;
            if(elapsed>=0)display(c,Math.floor(elapsed*c.frames.length/c.duration));
        }
        if(pending)frame=requestAnimationFrame(animate);
        else {cancel();done();}
    }
    async function load(){
        const [positions,...sheets]=await Promise.all([loadMotion(),...cells.map(c=>loadSheet(keyFor(c.die)))]);
        if(cancelled)return;
        clearTimeout(timer);
        for(const [i,c] of cells.entries()){
            c.sheet=sheets[i];
            c.frames=positions?.[keyFor(c.die)];
            c.duration=Math.min(1160,Math.max(820,(c.frames?.length||0)*1000/60));
            c.last=-1;
            c.canvas.style.transform="";
        }
        const ready=cells.filter(c=>c.sheet && c.frames?.length);
        if(ready.length!==cells.length){skip();return;}
        launch(ready);
        frame=requestAnimationFrame(animate);
    }
    document.addEventListener("visibilitychange",interrupt);
    reduced.addEventListener("change",interrupt);
    // Do not keep the decision disabled behind a stalled asset request.
    timer=setTimeout(skip,375);
    load();
    return cancel;
}

// A result has no connection to the order endpoint. The same view works
// for a live throw, a group of research orders, or a replay from the log.
export function rollWindow({meta,el,button,text,small},rolls,{caption,footer,error,close,passive=false}){
    const names=[...new Set(rolls.map(rollName))],single=names.length===1;
    const title=single?(names[0]==="Research"?"Research results":names[0]):"Dice results";
    const reduced=matchMedia("(prefers-reduced-motion: reduce)");
    const root=el("div","rollWindow"),body=el("div","rollBody"),cells=[];
    const live=el("span","battleLive");live.setAttribute("role","status");
    const exit=button("×",close,"battleClose");
    exit.setAttribute("aria-label","Close dice results");
    const heading=el("h2","",title);heading.id=passive?"rollPreviewTitle":"rollTitle";
    const head=el("header","battleTitle",el("div","battlePlace",text(caption,"battleKicker"),heading),
        el("div","battleTools",exit));
    const skip=button("Skip animation",()=>finish(true),"skipDice");
    const replay=button("Replay dice",()=>play(true),"replayDice");
    const rows=rolls.flatMap((r,i)=>rollRows(meta,r).map(row=>({...row,r,i})));
    const solo=rows.length===1;
    root.classList.toggle("solo",solo);
    const spoken=[];
    for(const {r,i,title,target,result,dice,success} of rows){
        const group=el("div","resultDice"),label=el("div","rollInfo");
        const source=[!single?rollName(r):"",title!==power(meta,r.nation) && !r.fire && !r.contestants &&
            !r.shots && !r.interdiction && !(single && r.technology)?
            power(meta,r.nation):""].filter(Boolean).join(" · ");
        if(source)label.append(text(source,"rollSource"));
        const identity=el("div","rollIdentity");
        if(title===power(meta,r.nation) && nationCode(r.nation)){
            const mark=text(nationCode(r.nation),"armyMark");mark.style.backgroundColor=nationInk(r.nation);
            mark.setAttribute("aria-hidden","true");identity.append(mark);
        }
        identity.append(el("b","",title));label.append(identity);
        const add=r.purpose==="world_income" || r.purpose==="air_bomb_damage";
        const values=dice.map(d=>d.value).join(add?" + ":", ");
        const recorded=dice.some(d=>d.faces.length>1 || d.faces.at(-1)!==d.value)?
            dice.map(d=>d.faces.join(" → ")+(d.faces.at(-1)!==d.value?" → "+d.value:"")).join(", "):values;
        const calculated=r.purpose==="world_income" || r.raids || r.bonuses || r.purpose==="world_game_end";
        const detail=el("div","rollDetail",target?text(target,calculated?"rollChange":""):null);
        const number=text(recorded,"recordedValue");
        if(dice.length===1)number.classList.add("dice");
        const value=el("span","rollValue","Rolled ",number);
        detail.append(value);label.append(detail);
        if(r.purpose==="recruitment_roll" && r.threshold!=null && !passive){
            const track=el("div","recruitScale");
            track.setAttribute("aria-hidden","true");
            for(let n=1;n<=12;n++){
                const point=text(n,n<=r.threshold?"qualifies":"");
                if(n===dice[0].value)point.classList.add("rolled");
                track.append(point);
            }
            label.append(track);
        }
        const outcome=el("strong","rollOutcome",result);
        if(success!==undefined)outcome.classList.add(success?"positive":"negative");
        label.append(el("div","rollVerdict",outcome));
        if(r.territories?.length && !passive){
            const n=r.territories.length;
            label.append(el("details","rollPlaces",el("summary","",n+(n===1?" territory counts":" territories count")),
                small(r.territories.map(place=>zoneName(meta,place)).join(", "))));
        }
        const row=el("section","rollRow"+(r.technology?" researchResult":""),group,label);
        row.dataset.purpose=r.purpose;
        for(const d of dice){
            const die={...d,hit:!!success},box=el("div","rolledDie");
            box.dataset.sides=d.sides||"";
            const canvas=el("canvas","resultDie");canvas.width=canvas.height=solo?288:164;
            const draw=[6,12].includes(d.sides);
            if(draw)box.append(dieStage(el,canvas));
            else {box.append(text(d.faces.at(-1),"savedFace"));box.dataset.value=d.value;}
            if(d.label || dice.length===1)box.append(small(d.label || (d.sides?"D"+d.sides:"Saved die")));
            box.setAttribute("aria-hidden","true");
            group.append(box);
            if(draw)cells.push({box,canvas,die,wave:i});
        }
        if(dice.length>1 && dice[0].sides)group.dataset.size=dice.length+"D"+dice[0].sides;
        body.append(row);
        spoken.push([title,"Rolled "+recorded,target,result].filter(Boolean).join(". "));
    }
    if(error)body.append(el("p","rollError",error));
    const commands=el("footer","rollActions",skip,replay,footer);
    root.append(head,body,commands,live);
    let stop=null;
    function settle(cell){
        land(cell);
        const row=cell.box.closest(".rollRow");
        if(!row.querySelector(".queued,.tossing"))row.classList.add("landed");
    }
    function finish(focus=false){
        stop?.();stop=null;
        for(const cell of cells)if(cell.box.dataset.value===undefined)settle(cell);
        root.classList.remove("rolling");footer.inert=false;
        skip.hidden=true;replay.hidden=passive || !cells.length || reduced.matches;
        live.textContent=spoken.join(". ");
        if(focus)footer.focus({preventScroll:true});
    }
    function play(focus=false){
        if(reduced.matches || document.hidden || !cells.length){finish(focus);return;}
        root.classList.add("rolling");footer.inert=true;
        live.textContent="Rolling dice";body.scrollTop=0;
        replay.hidden=true;skip.hidden=passive;
        for(const row of body.children)row.classList.remove("landed");
        for(const cell of cells){
            cell.delay=Math.min(cell.wave*155,560);
            delete cell.box.dataset.value;cell.box.classList.add("queued");
        }
        if(focus)skip.focus({preventScroll:true});
        stop=toss(cells,settle,()=>finish(document.activeElement===skip),finish);
    }
    return {root,play,finish,stop:()=>stop?.(),rolling:()=>!!stop};
}

// The combat window is a second view of the public board. The application
// supplies the current seat's legal orders and commits them through the same
// revision check as the sidebar. Playback never submits an order.
const results={
    attacker_wins:"Attacker wins",defender_wins:"Defender wins",mutual_destruction:"Both forces destroyed",
    retreated:"Attackers retreated",forced_retreat:"Forced retreat",stalemate:"Stalemate",one_round:"Engagement complete",
    attrition_complete:"Attrition complete",port_empty:"Port evacuated",cancelled:"Attack cancelled",
    clash_complete:"Border clash complete",
};
const fireNames={
    naval_shore_roll:"Shore fire",air_interception_roll:"Interception",air_bomb_damage:"Bomb damage",
    air_facility_aa:"Anti-aircraft fire",air_rocket_aa:"Rocket defense",naval_port_aa:"Port defense",
    naval_raider_discovery:"Raider search",naval_shore_dispute:"Casualty dispute",
    land_casualty_dispute:"Casualty dispute",naval_casualty_dispute:"Casualty dispute",
};
const phasesOfFire={first_strike:"First strike",naval_first_strike:"First strike",
    naval_air_superiority:"Air superiority",air_fire:"Air fire",city_airborne_aaa:"Air defense",
    attrition_fire:"Attrition",naval_attacker_fire:"Attack",naval_defender_fire:"Return fire",
    attacker_fire:"Attack",defender_fire:"Return fire"};
const countLabel=(n,name)=>n+" "+name+(n===1?"":"s");
const combatKind=b=>b.invasion?"Shore bombardment":b.raid?"Air raid":b.landing?"Amphibious assault":
    b.airborne?"Airborne assault":b.attrition?"Attrition attack":b.context==="port_attack"?"Port attack":
    b.zone.startsWith("sea_")?"Naval battle":"Land battle";

export function battleWindow({meta,el,button,text,small,empty,onMap,onClose}){
    const root=el("dialog","battleWindow");
    root.id="battleBoard";
    root.setAttribute("aria-labelledby","battleTitle");
    const heading=el("header","battleTitle"),rule=el("div","battleRule"),commands=el("footer","battleCommands");
    rule.id="battleRule";
    const flash=el("span","battleLive");
    flash.setAttribute("role","status");
    const trays=el("div","battleSides rollTrays");
    const deck=el("div","battleDeck"),replay=button("Replay dice",()=>play(volleys),"replayDice");
    const skip=button("Skip animation",skipPlayback,"skipDice");
    const select=el("select","roundPicker");
    select.setAttribute("aria-label","Show dice for round");
    const counts={},reel=el("div","battleReel",deck,trays);
    const sides=el("div","battleSides combatants"),counter=el("div","battleSides armies");
    const lower=el("div","battleBottom",commands,flash);
    const close=button("View map",()=>onMap(report.battle.zone),"battleMap");
    let report,round,volleys=[],cells=[],cancelToss=null,queue=[],onSettled;
    const reduced=matchMedia("(prefers-reduced-motion: reduce)");
    const who=id=>power(meta,id),piece=type=>pieceLabel(type,what(meta,type));
    const remarks=new Map(),effects=el("details","battleEffects");
    const field=el("div","battleField",sides,reel,counter,effects);
    root.append(heading,rule,field,lower);
    root.oncancel=event=>{event.preventDefault();onClose();};
    root.onkeydown=e=>{if(e.key==="Escape" && cancelToss){e.preventDefault();skipPlayback();}};
    select.onchange=()=>{queue=[];round=Number(select.value);showRound();field.scrollTop=0;select.focus();};
    function hide(reveal=true){
        cancelToss?.();cancelToss=null;queue=[];
        root.close();root.remove();
        if(reveal)flush();else onSettled=null;
    }
    function flush(){const callback=onSettled;onSettled=null;callback?.();}
    function afterPlayback(fn){if(cancelToss)onSettled=fn;else fn();}
    function skipPlayback(){
        if(queue.length){
            round=queue.at(-1);
            queue=[];showRound();
        }else finish();
        flush();
    }
    function head(notice){
        const b=report.battle;
        const title=el("h2","",zoneName(meta,b.zone));title.id="battleTitle";
        const kind=notice?.city && !b.landing && !b.airborne?"City battle":combatKind(b);
        const label=el("div","battlePlace",text(kind+(b.surprise?" · Surprise attack":""),"battleKicker"),title);
        const done=b.result?results[b.result]||pretty(b.result):report.ended?
            b.invasion?"Shore fire complete":b.raid?"Raid complete":"Battle complete":"";
        const status=done?text(done,"battleResult"):null;
        const count=b.raid || b.invasion?null:text(notice?.count||"Round "+report.round,"combatRound");
        const exit=button("×",onClose,"battleClose");
        exit.setAttribute("aria-label","Close battle board");
        empty(heading,label,count,status,el("div","battleTools",close,exit));
        rule.hidden=!notice?.reason;
        if(rule.hidden)root.removeAttribute("aria-describedby");
        else {
            root.setAttribute("aria-describedby","battleRule");
            rule.classList.toggle("required",!!notice.forced);
            empty(rule,text(notice.reason),notice.source?small(notice.source):null);
        }
    }
    function army(side){
        const nation=report.battle[side],attack=side==="attacker";
        const list=el("section","combatArmy battleRanks");
        list.dataset.side=side;
        list.setAttribute("aria-label",who(nation)+" forces");
        const rows=new Map();
        let active=0,lost=0;
        for(const [id,{unit:u,side:member,status}] of report.forces){
            if(member!==side)continue;
            const stat=attack?u.attack:u.defense;
            const label=status || (u.damage?"Damage "+u.damage:"");
            if(status==="Lost")lost++;
            if(!status || status==="Bombarding" || status==="On shore")active++;
            const key=[u.owner,u.type,stat,label].join("/");
            if(!rows.has(key))rows.set(key,{u,stat,label,status,ids:[]});
            rows.get(key).ids.push(id);
        }
        const name=el("div","combatName",text(attack?"Attacker":"Defender","battleKicker"),el("h3","",who(nation)));
        const badge=text(nationCode(nation),"armyMark");badge.style.backgroundColor=nationInk(nation);
        const aboard=report.battle.invasion && attack;
        if(aboard)active=[...report.forces.values()].filter(f=>f.side===side && f.status!=="Lost").length;
        const numbers=el("div","armyNumbers",el("b","",aboard?countLabel(active,"unit"):active+" active"),lost?small(lost+" lost"):null);
        sides.append(el("header","combatIdentity",badge,name,numbers));
        const labels=el("div","battleLabels",text("Forces"),text(attack?"Base attack":"Base defense"));
        list.append(labels);
        for(const {u,stat,label,status,ids} of [...rows.values()].sort((a,b)=>Number(!!a.status)-Number(!!b.status))){
            const note=[u.owner!==nation?who(u.owner):"",label].filter(Boolean).join(" · ");
            const row=el("div","battleRank",pieceIcon(u.type,u.owner),
                text("×"+ids.length,"battleQuantity"),el("span","rankName",piece(u.type),note?small(note):null),
                text(stat==null?"–":String(stat),"baseStat"));
            row.dataset.type=u.type;
            if(status)row.dataset.status=status;
            if(u.damage && !status)row.classList.add("damaged");
            if(ids.some(id=>report.changed.has(id)))row.classList.add("justChanged");
            for(const id of ids)remarks.set(id,row);
            list.append(row);
        }
        if(!rows.size)list.append(el("p","noRanks",report.battle.raid && !attack?"Target defenses":"No units engaged"));
        return list;
    }
    function showRound(){
        volleys=[...(report.rounds.get(round)?.values()||[])];
        const rounds=[...new Set([...report.rounds.keys(),report.round])].sort((a,b)=>b-a);
        empty(select,...rounds.map(r=>new Option("Round "+r,r)));
        select.value=round;
        cells=[];
        const sizes=[...new Set(volleys.flatMap(v=>v.dice.map(d=>"D"+d.sides)))];
        const label=el("div","battleDeckName",text(sizes.length?sizes.join(" / ")+" rolls":"Dice","battleKicker"),rounds.length>1?select:null);
        // Keep the last volley visible beside the new orders when the
        // engine has already advanced to a round with no rolls of its own.
        const latest=Math.max(...report.rounds.keys(),0);
        const past=round<latest;
        const current=button("Current round",()=>{round=report.round;showRound();select.focus();},"currentRound");
        empty(deck,label,el("div","playControls",past?current:null,skip,replay));
        root.classList.toggle("pastRound",past);
        if(!past && round!==report.round)label.prepend(text("Last rolls","lastRolls"));
        empty(trays);reel.hidden=!volleys.length && rounds.length===1;
        const shared=volleys.some(v=>v.dice.some(d=>!d.side));
        for(const side of shared?["attacker","defender","shared"]:["attacker","defender"]){
            const panel=el("div","rollTray");
            panel.dataset.side=side;
            const count=el("strong","hitTotal");
            counts[side]=count;
            panel.append(el("div","trayHead",text(side==="shared"?"Other rolls":side==="attacker"?"Attack":"Defense"),count));
            const groups=new Map();
            for(const volley of volleys){
                for(const die of volley.dice){
                    if((die.side||"shared")!==side)continue;
                    const {owner,type,threshold,bonus}=die;
                    const key=[volley.key,owner,type,threshold,bonus].join("/");
                    if(!groups.has(key))groups.set(key,{volley,owner,type,threshold,bonus,dice:[]});
                    groups.get(key).dice.push(die);
                }
            }
            const groupsView=el("div","volleyList");
            panel.append(groupsView);
            for(const {volley,owner,type,threshold,bonus,dice} of groups.values()){
                const {roll}=volley;
                const title=type && type!=="anti_aircraft_fire"?piece(type):fireNames[roll.purpose]||pretty(roll.purpose);
                const thresholdText=threshold===0?"Morale check":threshold===1?"Hit on 1":"Hit on "+threshold+" or less";
                const target=dice[0].bonusText || (threshold!=null?thresholdText:"D"+dice[0].sides);
                const origin=owner && (owner!==report.battle[side] || volley.roll.contestants)?who(owner)+" · ":"";
                const name=el("div","volleyName",el("b","",origin+title),small(target),
                    bonus?small("+"+bonus+" vs submarines"):null);
                if(phasesOfFire[roll.stage] && !["attacker_fire","defender_fire","naval_attacker_fire","naval_defender_fire"].includes(roll.stage))
                    name.prepend(text(phasesOfFire[roll.stage],"firePhase"));
                const group=el("div","thrownDice");
                for(const die of dice){
                    const canvas=el("canvas","battleDie"),result=el("span","dieOutcome");
                    canvas.width=canvas.height=144;
                    const box=el("div","dieBox",dieStage(el,canvas),result);
                    box.setAttribute("role","img");
                    box.dataset.sides=die.sides;
                    const raw=die.faces.at(-1);
                    const detail=die.faces.join(" → ")+(raw===die.value?"":" → "+die.value);
                    const source=[phasesOfFire[roll.stage],origin+title,target,volley.automatic?"Automatic":""].filter(Boolean).join(" · ");
                    box.title=source;
                    group.append(box);
                    cells.push({die,volley,box,canvas,result,source,side,detail});
                }
                groupsView.append(el("div","volley"+(dice.length>1?" multiple":""),name,group));
            }
            if(!groups.size)panel.append(el("p","noDice",volleys.length?"No dice for this side":"No rolls yet"));
            trays.append(panel);
        }
        finish();
    }
    function settle(cell){
        const {die,box,result,detail,volley,source}=cell;
        const face=die.faces.at(-1);
        land(cell);
        box.dataset.outcome=die.outcome;
        const changed=face!==die.value || die.faces.length>1;
        let label=die.outcome || die.searchResult;
        if(!label && volley.roll.contestants){
            const top=Math.max(...volley.dice.map(d=>d.value));
            label=die.value<top?"Low":volley.dice.filter(d=>d.value===top).length===1?"Chooses":"Tie";
        }
        label ||= volley.roll.purpose==="air_bomb_damage"?"Damage":"Rolled";
        result.textContent=(changed?detail+" · ":"")+label;
        box.title=source+" · "+detail+" · "+label;
        box.setAttribute("aria-label",box.title);
    }
    function finish(){
        cancelToss?.();cancelToss=null;
        for(const cell of cells)if(cell.box.dataset.value===undefined)settle(cell);
        const totals=[];
        for(const side of ["attacker","defender","shared"]){
            const group=cells.filter(c=>c.side===side);
            if(!counts[side])continue;
            const values=[];
            if(group.some(c=>c.die.outcome))values.push(countLabel(group.filter(c=>c.die.hit).length,"hit"));
            const bombs=group.filter(c=>c.volley.roll.purpose==="air_bomb_damage");
            if(bombs.length)values.push(bombs.reduce((n,c)=>n+c.die.value,0)+" damage rolled");
            counts[side].textContent=values.join(" · ");
            if(values.length)totals.push(pretty(side)+" "+counts[side].textContent);
        }
        skip.hidden=true;replay.hidden=!cells.length || reduced.matches;
        root.classList.remove("rolling");
        commands.inert=counter.inert=root.classList.contains("pastRound");select.disabled=false;
        flash.textContent=totals.join(". ");
    }
    function play(list){
        if(!list.length || reduced.matches || document.hidden)return;
        const selected=cells.filter(c=>list.includes(c.volley));
        if(!selected.length)return;
        const waves=[...new Set(list.map(v=>v.key))];
        const gap=Math.min(460,1850/Math.max(1,waves.length-1));
        root.classList.add("rolling");
        commands.inert=true;counter.inert=true;select.disabled=true;
        skip.hidden=false;replay.hidden=true;
        flash.textContent="Rolling dice";
        for(const c of selected){
            c.delay=waves.indexOf(c.volley.key)*gap;
            delete c.box.dataset.value;delete c.box.dataset.outcome;
            c.box.removeAttribute("aria-label");
            c.box.title=c.source;
            c.box.classList.add("queued");
        }
        cancelToss=toss(selected,settle,()=>{
            finish();
            if(queue.length)playNext();
            else flush();
        },skipPlayback);
    }
    function playNext(){
        round=queue.shift();showRound();field.scrollTop=0;
        play(report.newRolls.filter(v=>v.round===round));
    }
    function update(next,footer,animate,notice){
        if(cancelToss){finish();flush();}
        report=next;round=next.rounds.size?Math.max(...next.rounds.keys()):next.round;
        queue=animate && !reduced.matches && !document.hidden?[...new Set(next.newRolls.map(v=>v.round))]:[];
        remarks.clear();
        head(notice);empty(sides);empty(counter,army("attacker"),army("defender"));
        empty(commands,footer(remarks,notice));
        effects.open=false;
        effects.hidden=!report.effects.length;
        empty(effects,el("summary","","Battle changes"),...report.effects.map(s=>el("p","",s)));
        if(!root.open){
            document.body.append(root);
            root.showModal();
        }
        field.scrollTop=0;lower.scrollTop=0;
        if(queue.length)playNext();
        else showRound();
    }
    return {update,hide,afterPlayback,open:()=>root.open};
}
