import {nationCode,nationInk,paintPiece,shipCode} from "./pieces.js";
import {detailScale,radiusRatio,shipRadiusRatio,shipWidth,stackWidth,totalWidth} from "./placement.js";

const paper="#fffaf0", border="#102833";
function base(c,x,y,w,h,fill,rim,r=4,weight=1.4){
    c.beginPath();c.roundRect(x-w/2,y-h/2,w,h,Math.min(w/3,r));
    c.fillStyle=fill;c.fill();
    if(rim){c.strokeStyle=rim;c.lineWidth=weight;c.stroke();}
}

function number(c,x,y,w,n,color) {
    c.font="750 "+(w>=13?13:11)+"px system-ui";
    c.fillStyle=color;
    c.fillText(String(n),x,y,w);
}

export function paintCounter(c,token,active=false) {
    const {x,y,w,h,stack,zone,own,code}=token;
    const u=stack.u,n=stack.ids.length;
    const smallShip=code && w<39;
    const ink=nationInk(u.owner);
    const outline=active?"#fff1a0":own?"#f5c664":border;
    const rim=active?2.6:own?1.8:1.25;
    c.save();
    c.textAlign="center";c.textBaseline="middle";
    c.shadowColor="#06142278";c.shadowBlur=3;c.shadowOffsetY=2;
    if(token.compact) {
        const owners=[...new Set(zone.stacks.map(s=>s.u.owner))];
        base(c,x,y,w,h,owners.length>1?border:ink,outline,6,rim);
        c.shadowColor="transparent";
        if(w>=16)number(c,x,y,w-3,zone.total,paper);
        if(w>=22 && zone.stacks.length>1){
            const width=w*.62/owners.length;
            owners.forEach((id,i)=>{
                c.fillStyle=owners.length>1?nationInk(id):"#fffae2";
                c.fillRect(x-w*.31+i*width,y+h/2-3,width,2);
            });
        }
    } else {
        const band=code?Math.min(18,Math.max(11,w*.30)):Math.max(w>=35?14:10,n>=10?15:0);
        const marked=u.aboard || u.port || u.cargo?.length || u.submerged || u.escort || u.patrol || u.raider;
        base(c,x,y,w,h,paper,outline,5,rim);
        c.shadowColor="transparent";
        if(code){
            const label=Math.min(14,Math.max(9,h*.36)),left=w-band;
            paintPiece(c,u.type,u.owner,x-band/2,y-label/2,left-2,paper,h-label);
            // Keep the ship type clear of the status badge in the lower left.
            const inset=marked?(smallShip?5:10):0;
            c.fillStyle=border;c.font="800 "+Math.round(label*.92)+"px system-ui";
            c.fillText(code,x+(inset-band)/2,y+(h-label)/2-.5,left-inset-2);
        }else paintPiece(c,u.type,u.owner,x-band*.47,y,w-band-1,paper);
        c.beginPath();c.roundRect(x+w/2-band,y-h/2+.6,band-.6,h-1.2,[0,4,4,0]);
        c.fillStyle=ink;c.fill();
        const right=x+(w-band)*.5-.4;
        const showNation=code || w>=36;
        if(showNation){
            c.font="700 "+Math.min(8.5,h*.38)+"px system-ui";c.fillStyle=paper;
            c.fillText(nationCode(u.owner),right,y-h*.24,band-1);
        }
        number(c,right,y+(showNation?h*.21:0),band-1,n,paper);
        if(marked){
            const accent=u.aboard?"↑":u.port?"⚓︎":u.submerged?"↓":u.escort?"E":u.raider?"R":u.patrol?"P":"+";
            const bx=x-w/2+(smallShip?1:4),by=y+h/2-(smallShip?2:5),size=smallShip?9:11;
            base(c,bx,by,size,size,"#073b4f",paper,3,1);
            c.fillStyle=paper;c.font="bold "+(size-2)+"px system-ui";c.fillText(accent,bx,by+.5,size-2);
        }
    }
    if(token.more) {
        base(c,x-w/2+10,y-h/2+6,20,14,"#113c47",paper,4,1);
        number(c,x-w/2+10,y-h/2+6,16,"+"+token.more,paper);
    }
    if(token.damage && w>=16) {
        const offset=smallShip?2:6,size=smallShip?10:13;
        const cx=x-w/2+offset,cy=y-h/2+offset;
        base(c,cx,cy,size,size,"#b23121",paper,6,1.1);
        c.font="bold "+(size-3)+"px system-ui";c.fillStyle="white";c.fillText("!"+(token.damage>1?token.damage:""),cx,cy,size-2);
    }
    c.restore();
}

export function countersFor(zone,scale) {
    const size=zone.radius*scale/radiusRatio;
    const detailed=size>=26 && scale>=detailScale;
    if(detailed){
        const hidden=zone.stacks.length-zone.spots.length;
        return zone.spots.map((p,i)=>{
            const code=shipCode(p.stack.u.type);
            const w=code?Math.min(scale>=1?66:shipWidth,p.radius*scale/shipRadiusRatio):
                Math.min(scale>=1?54:stackWidth,p.radius*scale/radiusRatio);
            return {...p,zone,code,w,h:w*(code ? .60 : .74),more:i===0?hidden:0,damage:p.stack.u.damage||0};
        });
    }
    const p=zone.compact;
    const w=Math.min(scale<.14?7:scale<.27?18:totalWidth,p.radius*scale/radiusRatio);
    return [{...p,zone,stack:zone.stacks[0],compact:true,w,h:w*.8,
        damage:Math.max(...zone.stacks.map(s=>s.u.damage||0))}];
}

export function paintFacility(c,x,y,w,f,owner){
    c.save();
    base(c,x,y,w,w,"#f8f2df",f.damage?"#d14320":"#493e36",3,f.damage?2:1.2);
    paintPiece(c,f.type,owner,x,y,w-2,"#f8f2df");
    if(f.damage){
        c.strokeStyle="#bb3626";c.lineWidth=2;c.beginPath();
        c.moveTo(x-w*.39,y+w*.4);c.lineTo(x+w*.39,y-w*.4);c.stroke();
    }
    c.restore();
}
