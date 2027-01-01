import {silhouettes} from "./silhouettes.js";

// The nation stays recognizable even if its alliance changes. Short labels on
// the pieces also distinguish similar inks and members of the Commonwealth.
const palette={
    germany:["DE","#384d5d"],italy:["IT","#277558"],japan:["JP","#b64f14"],
    great_britain:["GB","#934536"],fec:["FE","#754578"],anzac:["AZ","#197781"],
    france:["FR","#215ca0"],free_france:["FF","#1d75b8"],vichy:["VF","#605690"],
    usa:["US","#496c32"],kmt:["KM","#35669a"],ussr:["SU","#ae2726"],ccp:["CC","#8a193e"],
    abyssinia:["AB","#376d69"],afghanistan:["AF","#43597b"],albania:["AL","#703039"],
    argentina:["AR","#327493"],austria:["AT","#906023"],belgium:["BE","#89551c"],
    bolivia:["BO","#854525"],brazil:["BR","#53732c"],bulgaria:["BG","#965627"],
    central_america:["CA","#76567e"],chile:["CL","#765947"],colombia:["CO","#3e7481"],
    cuba:["CU","#63682c"],czechoslovakia:["CS","#76501a"],dadao:["DA","#995317"],
    denmark:["DK","#993941"],dominican_republic:["DO","#75303f"],ecuador:["EC","#94445a"],
    estonia:["EE","#2a7971"],finland:["FI","#316898"],greece:["GR","#205c82"],
    haiti:["HT","#603f38"],hungary:["HU","#91574b"],iran:["IR","#895d43"],iraq:["IQ","#9a491e"],
    ireland:["IE","#438034"],latvia:["LV","#14757b"],liberia:["LR","#924732"],
    lithuania:["LT","#866141"],mexico:["MX","#8c661d"],mongolia:["MN","#725638"],
    nepal:["NP","#226588"],netherlands:["NL","#a7521c"],norway:["NO","#1f657c"],
    oman:["OM","#78612b"],paraguay:["PY","#874866"],peru:["PE","#42638c"],
    poland:["PL","#964353"],portugal:["PT","#945552"],romania:["RO","#886019"],
    saudi_arabia:["SA","#537140"],siam:["TH","#94633b"],
    spanish_nationalists:["SN","#254973"],spanish_republicans:["SR","#9b4922"],
    sweden:["SE","#336998"],switzerland:["CH","#a03331"],tannu_tuva:["TT","#156747"],
    turkey:["TR","#246139"],uruguay:["UY","#446f89"],venezuela:["VE","#80622a"],
    warlord_beiping_hopeh:["ZH","#725075"],warlord_kwangtung_hainan:["GX","#305f4a"],
    warlord_sikang:["SK","#676232"],warlord_sinkiang:["SI","#855a23"],
    warlord_suiyuan:["MJ","#197477"],warlord_tibet:["TB","#864e80"],
    warlord_tsinghai:["MA","#33718a"],warlord_yunnan:["YN","#324d73"],
    yemen:["YE","#79622c"],yugoslavia:["YU","#735280"],
};
export const nationCode=id=>palette[id]?.[0]||"";
export const nationInk=id=>palette[id]?.[1]||"#3c555c";

// Use US Navy hull symbols where they fit, with distinct labels for game
// variants such as heavy battleships and advanced submarines.
const ships=new Map([
    ["torpedo_boat_destroyer","TBD"],["destroyer","DD"],["coastal_defense_ship","CDS"],
    ["light_cruiser","CL"],["heavy_cruiser","CA"],["battlecruiser","CC"],
    ["battleship","BB"],["heavy_battleship","HBB"],
    ["light_carrier","CVL"],["fleet_carrier","CV"],["heavy_fleet_carrier","CVB"],
    ["coastal_submarine","SSC"],["submarine","SS"],["advanced_submarine","SSA"],
    ["naval_transport","AP"],["attack_naval_transport","APA"],
]);
export const shipCode=type=>ships.get(type)||"";
export const pieceLabel=(type,name)=>ships.has(type)?name+" ("+shipCode(type)+")":name;

const cache=new Map();
export function paintPiece(ctx,type,nation,x,y,width,paper="#fffcf5",height=width*50/72) {
    if(!cache.has(type)){
        const {ink,cut}=silhouettes[type];
        // Fill component paths individually. Intersecting parts may be wound
        // either way, e.g. the hub and the carriage of a gun.
        const paths=d=>d.split(/(?=M)/).filter(Boolean).map(s=>new Path2D(s));
        cache.set(type,[paths(ink),paths(cut)]);
    }
    const [parts,relief]=cache.get(type);
    ctx.save();
    ctx.translate(x,y);
    ctx.scale(width/72,height/50);
    ctx.translate(-36,-25);
    ctx.fillStyle=nationInk(nation);
    for(const p of parts)ctx.fill(p);
    ctx.fillStyle=paper;
    for(const p of relief)ctx.fill(p);
    ctx.restore();
}

// A DOM icon is always paired with its readable name and quantity.
export function pieceIcon(type,nation) {
    if(!Object.hasOwn(silhouettes,type))return null;
    const canvas=document.createElement("canvas");
    canvas.className="pieceIcon";
    canvas.dataset.piece=type;
    const code=shipCode(type);
    if(code)canvas.dataset.ship=code;
    canvas.width=code?180:144;canvas.height=100;
    canvas.setAttribute("aria-hidden","true");
    paintPiece(canvas.getContext("2d"),type,nation,canvas.width/2,50,canvas.width,"#fffcf5",canvas.height);
    return canvas;
}

// The cube and dodecahedron have permanent face markings. Orient the
// numbered solid to the saved face first, then tumble it back from rest.
const dot=([x,y,z],[a,b,c])=>x*a+y*b+z*c;
const cross=([x,y,z],[a,b,c])=>[y*c-z*b,z*a-x*c,x*b-y*a];
const unit=v=>{const length=Math.hypot(...v);return v.map(x=>x/length);};
const sum=(a,b)=>a.map((v,i)=>v+b[i]);
const scaled=(v,k)=>v.map(x=>x*k);
const mix=(a,b,t)=>a.map((v,i)=>v+(b[i]-v)*t);
const clamp=t=>Math.min(1,Math.max(0,t));
const smooth=t=>clamp(t)**2*(3-2*clamp(t));

function dieShape(sides){
    const cube=sides===6;
    const normals=[[0,0,1],[0,0,-1]];
    if(cube)normals.push([1,0,0],[-1,0,0],[0,1,0],[0,-1,0]);
    else for(let i=0;i<10;i++){
        const a=i*Math.PI/5+Math.PI/2;
        normals.push(unit([2*Math.cos(a),2*Math.sin(a),i%2?-1:1]));
    }
    // Opposite faces add to seven or thirteen. Three intersecting face
    // planes determine each corner. Store a local frame for the engraving.
    const labels=cube?[1,6,3,4,2,5]:[1,12,2,5,10,9,7,11,8,3,4,6];
    return normals.map((n,index)=>{
        const x=unit(cross(Math.abs(n[1])>.9?[0,0,1]:[0,1,0],n)),y=cross(n,x);
        const angle=v=>Math.atan2(dot(v,y),dot(v,x));
        const adjacent=normals.filter(p=>Math.abs(dot(p,n)-(cube?0:1/Math.sqrt(5)))<1e-6)
            .sort((a,b)=>angle(a)-angle(b));
        const corners=adjacent.map((p,i)=>unit(sum(n,sum(p,adjacent[(i+1)%adjacent.length]))));
        const center=scaled(n,dot(n,corners[0]));
        // A pentagon points up. On a cube an edge runs across the top.
        const top=unit(sum(corners[0],scaled(center,-1)));
        const down=cube?y:scaled(top,-1);
        const edges=corners.map((p,i)=>unit(sum(p,corners[(i+1)%corners.length])));
        return {n,center,right:cross(down,n),down,corners,edges,label:labels[index]};
    });
}
const solids={6:dieShape(6),12:dieShape(12)};

// Angles and lift are independent of frame rate. Between contacts the
// die is in free flight. Each bounce loses both height and angular speed.
export function diePose(t,index=0,direction=1){
    // Incommensurate steps vary the angle and timing across a handful of dice.
    const a=(index*.618033989+.27)%1,b=(index*.414213562+.69)%1;
    const impact=.37+.055*a,second=impact+.224,third=second+.122;
    const arc=(start,end)=>Math.max(0,(t-start)*(end-t));
    const lift=20*(arc(-.055,impact)+arc(impact,second)+arc(second,third));
    const flight=Math.max(0,impact-t),hop=Math.max(0,second-Math.max(impact,t));
    const tip=Math.max(0,third-Math.max(second,t));
    const rest=clamp((t-third)/(1-third));
    // The last contact rocks back over the edge, then damps to zero.
    const rock=-.24*Math.sin(rest*Math.PI*3)*(1-rest)**2;
    const angle=(13+5*b)*flight+(7.5+2*a)*hop+4.6*tip+rock;
    const spin=angle*(.23+.29*a)+(1-rest)**2*.23*Math.sin(6*t);
    const travel=(flight*1.95+hop*1.13+tip*.64)/(impact*1.95+.224*1.13+.122*.64);
    return {angle,spin:direction*spin+(a-.5)*.17,axis:unit([.4+.55*a,-direction*(.65+.45*b),.48*(b-.5)]),
        travel,lift,rock,rest};
}

function rotateAbout([x,y,z],angle){
    const c=Math.cos(angle),s=Math.sin(angle),d=1-c;
    return ([u,v,w])=>{
        const k=(x*u+y*v+z*w)*d;
        return [c*u+x*k+s*(y*w-z*v),c*v+y*k+s*(z*u-x*w),c*w+z*k+s*(x*v-y*u)];
    };
}

function color(rgb){
    return "rgb("+rgb.map(v=>Math.round(v)).join(",")+")";
}
function polygon(c,points,radius){
    // Tangent arcs trim the sharp points of the projected face.
    const last=points.at(-1),first=points[0];
    c.beginPath();
    c.moveTo((last[0]+first[0])/2,(last[1]+first[1])/2);
    for(let i=0;i<points.length;i++){
        const a=points[i],b=points[(i+1)%points.length];
        c.arcTo(a[0],a[1],b[0],b[1],radius);
    }
    c.closePath();
}
const pips=[[],[4],[0,8],[0,4,8],[0,2,6,8],[0,2,4,6,8],[0,2,3,5,6,8]];
function engraving(c,sides,value,gold){
    const ink=color(mix([16,41,53],[75,39,11],gold));
    if(sides===6){
        for(const i of pips[value]){
            const x=(i%3-1)*15,y=(Math.floor(i/3)-1)*15;
            c.beginPath();c.arc(x,y+.85,5.1,0,Math.PI*2);c.fillStyle="#ffffffb5";c.fill();
            c.beginPath();c.arc(x,y,5.05,0,Math.PI*2);
            c.fillStyle=ink;c.fill();
        }
    }else{
        c.font="800 29px system-ui, sans-serif";
        c.textAlign="center";c.textBaseline="alphabetic";
        const line=value===6 || value===9;
        const baseline=line?8.5:10.4;
        c.fillStyle="#ffffffad";
        c.fillText(value,0,baseline+.96,30);
        c.fillStyle=ink;
        c.fillText(value,0,baseline,30);
        if(line)c.fillRect(-5.7,10.5,11.4,1.6);
    }
}

const light=unit([-.43,-.68,.77]),half=unit(sum(light,[0,0,1]));
function paintDie(c,face,sides,gold,pose){
    const shape=solids[sides],up=shape.find(f=>f.label===face);
    const cube=sides===6;
    const tumble=rotateAbout(pose.axis,pose.angle);
    const twist=rotateAbout([0,0,1],pose.spin+(cube?-.095:0));
    const view=rotateAbout(unit([1,.58,0]),cube ? .35 : .095);
    // Compose the axes once per frame, then project the faces and edges.
    const [x,y,z]=[0,1,2].map(i=>view(twist(tumble([up.right[i],up.down[i],up.n[i]]))));
    const rotate=([u,v,w])=>[u*x[0]+v*y[0]+w*z[0],u*x[1]+v*y[1]+w*z[1],u*x[2]+v*y[2]+w*z[2]];
    const radius=cube?52-5*clamp(pose.angle/1.15):43;
    const project=([x,y,z])=>{
        const r=radius/(1-z*.125);
        return [x*r,y*r];
    };
    for(const f of shape){
        const axis=rotate(f.n);
        // Perspective changes the silhouette slightly at grazing angles.
        const depth=axis[2]-.125*dot(f.n,f.center);
        if(depth<=0)continue;
        const center=rotate(f.center),points=f.corners.map(v=>project(rotate(v)));
        const middle=project(center);
        const inset=points.map(p=>mix(p,middle,cube ? .095 : .085));
        const diffuse=clamp(.15+.79*dot(axis,light)+.18*axis[2]);
        const sheen=clamp(dot(axis,half))**16;
        const ivory=mix([69,91,102],[255,251,234],diffuse);
        const brass=mix([132,64,18],[255,211,96],diffuse);
        const base=mix(mix(ivory,brass,gold),[255,255,241],.25*sheen);
        const r=cube?32:24;
        const g=c.createLinearGradient(middle[0]-r*.5,middle[1]-r,middle[0]+r*.5,middle[1]+r);
        g.addColorStop(0,color(mix(base,[255,255,249],.21+sheen*.24)));
        g.addColorStop(.52,color(base));
        g.addColorStop(1,color(mix(base,[34,38,41],.16)));
        polygon(c,points,Math.min(1,depth*3)*(cube?5.2:2.05));
        c.lineJoin="round";c.lineWidth=1.15;c.strokeStyle=color(scaled(base,.73));c.stroke();
        c.fillStyle=g;c.fill();
        c.save();c.clip();
        // The chamfer catches the overhead light independently of the flat face.
        for(let i=0;i<points.length;i++){
            const j=(i+1)%points.length;
            const bevel=rotate(f.edges[i]);
            const spec=clamp(dot(bevel,half))**20;
            const brightness=.5+.45*dot(bevel,light);
            c.fillStyle=color(mix(mix([31,32,27],base,brightness),[255,255,243],.1+spec*.89));
            c.beginPath();
            for(const point of [points[i],points[j],inset[j],inset[i]])c.lineTo(...point);
            c.closePath();c.fill();
        }
        c.restore();
        polygon(c,inset,Math.min(1,depth*3)*(cube?4.3:1.75));
        c.fillStyle=g;c.fill();c.strokeStyle="#fffce686";c.lineWidth=.55;c.stroke();
        if(depth<.1)continue;
        // Project the local tangent axes at the centre of this face.
        const tangent=v=>{
            const a=rotate(v),h=1-center[2]*.125;
            return [0,1].map(i=>(a[i]+center[i]*.125*a[2]/h)/h);
        };
        const [xx,xy]=tangent(f.right),[yx,yy]=tangent(f.down);
        c.save();c.clip();
        c.transform(xx,xy,yx,yy,...middle);
        const sideInk=.69-.42*smooth(pose.rest*2);
        c.globalAlpha*=smooth((depth-.1)/.27)*(sideInk+(1-sideInk)*smooth((depth-.48)/.3));
        engraving(c,sides,f.label,gold);
        c.restore();
    }
}

export function drawDie(canvas,face,sides,hit,progress=1,index=0,direction=1){
    const c=canvas.getContext("2d"),pose=diePose(progress,index+face*13,direction);
    const gold=hit?smooth(pose.rest/.83):0;
    c.clearRect(0,0,canvas.width,canvas.height);
    c.save();
    c.scale(canvas.width/100,canvas.height/100);
    c.translate(50,49);
    const scale=1-.23*pose.travel+.035*pose.lift;
    c.scale(scale,scale);
    paintDie(c,face,sides,gold,pose);
    c.restore();
    return pose;
}
