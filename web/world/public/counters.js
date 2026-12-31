import {nationCode,nationInk,paintPiece} from "./pieces.js";
import {detailScale,radiusRatio,stackWidth,totalWidth} from "./placement.js";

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
    const {x,y,w,stack,zone,own}=token;
    const u=stack.u,n=stack.ids.length;
    const ink=nationInk(u.owner);
    const outline=active?"#fff1a0":own?"#f5c664":border;
    const rim=active?2.6:own?1.8:1.25;
    c.save();
    c.textAlign="center";c.textBaseline="middle";
    c.shadowColor="#06142278";c.shadowBlur=3;c.shadowOffsetY=2;
    if(token.compact) {
        const h=w*.8;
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
        const h=w*.74,band=Math.max(w>=35?14:10,n>=10?15:0);
        base(c,x,y,w,h,paper,outline,5,rim);
        c.shadowColor="transparent";
        paintPiece(c,u.type,u.owner,x-band*.47,y,w-band-1,paper);
        c.beginPath();c.roundRect(x+w/2-band,y-h/2+.6,band-.6,h-1.2,[0,4,4,0]);
        c.fillStyle=ink;c.fill();
        const right=x+(w-band)*.5-.4;
        if(w>=36){
            c.font="700 8.5px system-ui";c.fillStyle=paper;
            c.fillText(nationCode(u.owner),right,y-h*.24,band-1);
        }
        number(c,right,y+(w>=36?h*.21:0),band-1,n,paper);
        if(u.aboard || u.port || u.cargo?.length || u.submerged || u.escort || u.patrol || u.raider){
            const accent=u.aboard?"↑":u.port?"⚓︎":u.submerged?"↓":u.escort?"E":u.raider?"R":u.patrol?"P":"+";
            base(c,x-w/2+4,y+h/2-5,11,11,"#073b4f",paper,3,1);
            c.fillStyle=paper;c.font="bold 9px system-ui";c.fillText(accent,x-w/2+4,y+h/2-4.5,9);
        }
    }
    if(token.more) {
        base(c,x-w/2+10,y-w*.37+6,20,14,"#113c47",paper,4,1);
        number(c,x-w/2+10,y-w*.37+6,16,"+"+token.more,paper);
    }
    if(token.damage && w>=16) {
        const cx=x-w/2+6,cy=y-w*.37+6;
        base(c,cx,cy,13,13,"#b23121",paper,6,1.1);
        c.font="bold 10px system-ui";c.fillStyle="white";c.fillText("!"+(token.damage>1?token.damage:""),cx,cy,11);
    }
    c.restore();
}

export function countersFor(zone,scale) {
    const size=zone.radius*scale/radiusRatio;
    const detailed=size>=26 && scale>=detailScale;
    if(detailed){
        const hidden=zone.stacks.length-zone.spots.length;
        return zone.spots.map((p,i)=>({...p,zone,
            more:i===0?hidden:0,
            w:Math.min(scale>=1?54:stackWidth,p.radius*scale/radiusRatio),
            damage:p.stack.u.damage||0}));
    }
    const p=zone.compact;
    return [{...p,zone,stack:zone.stacks[0],compact:true,
        damage:Math.max(...zone.stacks.map(s=>s.u.damage||0)),
        w:Math.min(scale<.14?7:scale<.27?18:totalWidth,p.radius*scale/radiusRatio)}];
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
