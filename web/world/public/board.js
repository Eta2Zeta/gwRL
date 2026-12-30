// Board coordinates are display anchors. A route always uses the engine's actual path.
const byId = id => document.getElementById(id);
const clamp = (v,min,max) => Math.max(min,Math.min(max,v));
const WIDTH = 9900, HEIGHT = 4888;
export const colors = {axis:"#ec9677",allies:"#81baff",comintern:"#f1c151",neutral:"#d3d5c3"};
export const ownerColor = (state,id) => colors[state.nations[id]?.side] || colors.neutral;
const wrapped = x => ((x%WIDTH)+WIDTH)%WIDTH;

export class Board {
    constructor(meta,pick) {
        this.meta=meta;
        this.canvas=byId("board");
        this.ctx=this.canvas.getContext("2d");
        this.zones=Object.entries(meta.zones);
        this.cx=3050;this.cy=1390;this.scale=.34;
        this.pick=pick;this.select=null;this.pointer=new Map();
        this.options={pieces:true,names:false,neighbors:true,rail:false,rivers:false,convoys:false,art:true};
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

    update(snapshot,myPowers) {
        this.state=snapshot;this.myPowers=myPowers;
        this.totals=new Map();
        this.war=new Set(Object.values(snapshot.battles).filter(b=>!b.plan).map(b=>b.zone));
        this.contested=snapshot.battles[snapshot.decisionBattle]?.zone;
        for (const unit of Object.values(snapshot.units)) {
            const place=this.totals.get(unit.zone) || {};
            place[unit.owner]=(place[unit.owner]||0)+1;
            this.totals.set(unit.zone,place);
        }
        this.draw();
    }

    get minScale() { return Math.min(this.w/WIDTH,this.h/HEIGHT); }
    resize() {
        const rect=this.canvas.getBoundingClientRect();
        this.w=rect.width;this.h=rect.height;
        this.ratio=Math.min(window.devicePixelRatio||1,2);
        this.canvas.width=this.w*this.ratio;this.canvas.height=this.h*this.ratio;
        if(!this.w || !this.h) return;
        this.scale=clamp(this.scale,this.minScale,2.1);
        this.constrain();
        this.draw();
    }
    constrain() {
        this.cx=wrapped(this.cx);
        const dh=this.h/(2*this.scale);
        this.cy=dh*2>=HEIGHT ? HEIGHT/2 : clamp(this.cy,dh*.62,HEIGHT-dh*.62);
    }
    center(z,zoom=true) {
        const target=this.meta.zones[z];
        if(!target?.pos)return;
        [this.cx,this.cy]=target.pos;
        if(zoom) this.scale=Math.max(this.scale,Math.min(.67,this.w/1400));
        this.constrain();this.draw();
    }
    active() {
        const who=this.state.actor,home=this.state.nations[who]?.capital;
        const first=Object.keys(this.state.land).find(z=>this.state.land[z].owner===who);
        this.center(this.contested || home || first || Object.values(this.state.units).find(u=>u.owner===who)?.zone,true);
    }
    zoom(factor,x=this.w/2,y=this.h/2) {
        const next=clamp(this.scale*factor,this.minScale,2.1);
        this.cx+=(x-this.w/2)*(1/this.scale-1/next);
        this.cy+=(y-this.h/2)*(1/this.scale-1/next);
        this.scale=next;this.constrain();this.draw();
    }
    focus(z) {this.select=z;this.draw();}
    preview(route) {this.route=route || [];this.draw();}
    destinations(targets) {this.targets=targets;this.draw();}
    screen(id,reference=this.w/2) {
        const [x,y]=this.meta.zones[id].pos;
        let px=(x-this.cx)*this.scale+this.w/2;
        px+=Math.round((reference-px)/(WIDTH*this.scale))*WIDTH*this.scale;
        return [px,(y-this.cy)*this.scale+this.h/2];
    }
    near(x,y,limit=27) {
        let key=null;
        for(const [id]of this.zones) {
            const [px,py]=this.screen(id,x);
            const distance=Math.hypot(px-x,py-y);
            if(distance<limit) {key=id;limit=distance;}
        }
        return key;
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
    paint() {
        if (!this.w || !this.h || !this.state)return;
        const c=this.ctx,s=this.scale,drawArt=this.image&&this.options.art;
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
        } else {
            for(const [id,z]of this.zones) {
                const land=!!this.state.land[id];
                for(const [to,open]of z.neighbors)if(to>id && land===!!this.state.land[to]) {
                    this.line([id,to], land ? "#90a9987a":"#7296af45",land?clamp(40*s,2,49):1,open?[]:[2,6]);
                }
            }
        }
        const near = this.select ? this.meta.zones[this.select].neighbors : [];
        if (this.options.rail) for(const ends of Object.values(this.state.railroads)) {
            this.line(Object.keys(ends),Object.values(ends).some(Boolean)?"#e86e45":"#fff5d5",2.5,[5,3]);
        }
        if(this.options.rivers)for(const [id,z] of this.zones)
            for(const [to,,,river]of z.neighbors)if(river && id<to)this.line([id,to],"#8ae5f9",3);
        if(this.options.convoys) for(const r of this.meta.convoys)
            this.line([r.endpoints[0],...r.zones,r.endpoints[1]],"#ffe59e",2,[6,5]);
        if (this.options.neighbors) for (const [to,passable] of near)
            this.line([this.select,to],passable?"#fff9bfca":"#f38b76",1.8,passable?[]:[3,6]);
        const visual=this.route.filter(z=>this.meta.zones[z]);
        if (visual.length>1)this.line(visual,"#ffda76",4,[],true);
        const linked=new Set(this.options.neighbors?near.map(v=>v[0]):[]);
        const labels=[],destinations=[];
        for (const [id,z]of this.zones) {
            const [px,y]=this.screen(id);
            if (y< -40 || y>this.h+42)continue;
            for(let x=px-Math.floor((px+62)/period)*period;x<this.w+65;x+=period){
                const region=this.state.land[id], force=this.totals.get(id);
                const count=force?Object.values(force).reduce((a,b)=>a+b,0):0;
                const selected=this.select===id, pointed=this.hover===id, alert=this.war.has(id);
                const arrow=visual.includes(id),target=this.targets.has(id);
                const nearBy=linked.has(id);
                const color=ownerColor(this.state,region?.owner || (force&&Object.keys(force)[0]));
                const occupied=region && region.owner!==z.owner;
                const major=region && this.meta.zones[id].victory;
                const unit=this.options.pieces && count>0;
                const own=unit && Object.keys(force).some(o=>this.myPowers.has(o));
                const dot=s<.15;
                const r=(dot?3:unit?clamp(17*s+5.5,8,15):region?4:3);
                if (selected || pointed || alert || arrow || nearBy || occupied || (!drawArt&&major)){
                    c.lineWidth=selected||alert?3:1.5;
                    c.strokeStyle=selected?"#fff3a7":alert?"#ff7554":arrow?"#ffdc76":occupied?color:"#fffce1d0";
                    c.beginPath();c.arc(x,y,r+(selected?6:3),0,2*Math.PI);c.stroke();
                }
                if(!drawArt || unit || selected || pointed || arrow || nearBy || alert || occupied){
                    c.beginPath();c.arc(x,y,r,0,2*Math.PI);
                    c.fillStyle=unit?"#0e242f":region?color:"#38657d";c.fill();
                    c.strokeStyle=own?"#fff8cd":unit?color:"#c9e1d7d6";c.lineWidth=own?2.6:unit?1.8:1;c.stroke();
                    if(!dot && unit){
                        c.fillStyle="#fffbf1";c.font="bold "+clamp(r+1,10,13)+"px system-ui";
                        c.textAlign="center";c.textBaseline="middle";c.fillText(String(count),x,y);
                        if (force && Object.keys(force).length>1) {
                            c.fillStyle="#f4bb58";c.fillRect(x+r-3,y-r-2,5,5);
                        }
                    }
                }
                if(target)destinations.push({x,y,r:r+(dot?3:5)});
                const focus=id===this.contested;
                if (selected || pointed || arrow || focus || (target&&!dot) || (!dot && (this.options.names || !drawArt) && (s>.29 || major || own)))
                    labels.push({x,y:y+r+(target?17:12),name:z.name,primary:selected||pointed||arrow||focus,target,major});
            }
        }
        for(const {x,y,r} of destinations){
            c.beginPath();c.arc(x,y,r,0,2*Math.PI);
            c.strokeStyle="#102935db";c.lineWidth=5;c.stroke();
            c.strokeStyle="#65f1cf";c.lineWidth=2.5;c.stroke();
        }
        // Primary labels win collisions. Overlays never change a click target.
        labels.sort((a,b)=>Number(b.primary)-Number(a.primary)||Number(b.target)-Number(a.target)||Number(b.major)-Number(a.major));
        c.font="600 11px system-ui";c.textBaseline="middle";c.textAlign="center";
        const drawn=[];
        for (const {x,y,name,primary,target} of labels) {
            const w=c.measureText(name).width+10;
            if (!primary && (drawn.some(a=>Math.abs(x-a.x)<(w+a.w)/2+3 && Math.abs(y-a.y)<19) ||
                destinations.some(d=>Math.abs(x-d.x)<d.r+w/2 && Math.abs(y-d.y)<d.r+9))) continue;
            c.fillStyle=primary?"#fff0bc":target?"#0c4a44":"#0f2836e8";c.beginPath();c.roundRect(x-w/2,y-9,w,18,4);c.fill();
            c.fillStyle=primary?"#15303a":"#fffdf2";c.fillText(name,x,y);drawn.push({x,y,w});
        }
        c.restore();
    }
    bind() {
        const el=this.canvas,hover=byId("hover");
        const position=e=>{
            const r=el.getBoundingClientRect();return [e.clientX-r.left,e.clientY-r.top];
        };
        const clear=()=>{hover.hidden=true;this.hover=null;this.draw();};
        const pointer=this.pointer;
        el.addEventListener("pointerdown",e=>{
            clear();el.setPointerCapture(e.pointerId);
            pointer.set(e.pointerId,position(e));this.start=position(e);
            this.moved=pointer.size>1;
        });
        el.addEventListener("pointermove",e=>{
            if (!this.state) return;
            const [x,y]=position(e);
            if (!pointer.has(e.pointerId)) {
                const id=this.near(x,y);
                if (!id || e.pointerType==="touch")return clear();
                this.hover=id;
                const now=this.state.land[id],totals=this.totals.get(id),n=this.targets.get(id);
                const nation=key=>this.meta.participants[key]?.name||"Unoccupied";
                const forces=totals?Object.entries(totals).map(([key,count])=>nation(key)+" × "+count).join(", "):"";
                hover.textContent=[this.meta.zones[id].name+(now?" · "+nation(now.owner)+" · "+now.value+" IPP":""),
                    forces,n?n+" matching order"+(n===1?"":"s"):""].filter(Boolean).join("\n");
                hover.hidden=false;hover.style.left=clamp(x+14,3,this.w-hover.offsetWidth-5)+"px";
                hover.style.top=clamp(y>hover.offsetHeight+20?y-hover.offsetHeight-13:y+16,3,this.h-hover.offsetHeight-3)+"px";
                this.draw();return;
            }
            if (pointer.size===2) {
                const [[a,b],[u,v]]=[...pointer.values()];
                const before=Math.hypot(a-u,b-v);pointer.set(e.pointerId,[x,y]);
                const [[i,j],[k,l]]=[...pointer.values()];
                if(before>1)this.zoom(Math.hypot(i-k,j-l)/before,(i+k)/2,(j+l)/2);
                return;
            }
            const [px,py]=pointer.get(e.pointerId);
            if(Math.hypot(x-this.start[0],y-this.start[1])>4)this.moved=true;
            if(this.moved){this.cx-=(x-px)/this.scale;this.cy-=(y-py)/this.scale;this.constrain();}
            pointer.set(e.pointerId,[x,y]);this.draw();
        });
        el.addEventListener("pointerup",e=>{
            pointer.delete(e.pointerId);
            if(!this.moved){
                const [x,y]=position(e);const id=this.near(x,y,Math.max(22,38*this.scale));
                if(id){clear();this.pick(id);}
                else this.zoom(1.55,x,y);
            }
        });
        el.addEventListener("pointercancel",e=>pointer.delete(e.pointerId));
        el.addEventListener("pointerleave",clear);
        el.addEventListener("wheel",e=>{e.preventDefault();this.zoom(Math.exp(-e.deltaY*.0018),...position(e));},{passive:false});
        el.addEventListener("keydown",e=>{
            if (["-","+","="].includes(e.key))this.zoom(e.key==="-"?.76:1.31);
            const [x,y]=({ArrowLeft:[-1,0],ArrowRight:[1,0],ArrowUp:[0,-1],ArrowDown:[0,1]})[e.key]||[0,0];
            if(x||y){e.preventDefault();this.cx+=x*70/this.scale;this.cy+=y*70/this.scale;this.constrain();this.draw();}
        });
        for (const control of document.querySelectorAll("[data-view]"))control.onclick=()=>{
            const mode=control.dataset.view;
            if(mode==="world"){this.scale=this.minScale;this.cx=WIDTH/2;this.cy=HEIGHT/2;this.draw();}
            else if(mode==="turn")this.active();
            else if(mode==="layers")byId("layers").hidden=!byId("layers").hidden;
            else this.zoom(mode==="plus"?1.32:.76);
        };
        for(const [key,name] of Object.entries({pieces:"Unit stacks",names:"Zone names",neighbors:"Selected borders",
            rail:"Railways",rivers:"River routes",convoys:"Convoy lines",art:"Board artwork"})){
            const label=document.createElement("label"),input=document.createElement("input");input.type="checkbox";
            input.checked=this.options[key];input.onchange=()=>{this.options[key]=input.checked;this.draw();};
            label.append(input,name);byId("layers").append(label);
        }
    }
}
