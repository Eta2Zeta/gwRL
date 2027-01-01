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

// A cube for bombing and a dodecahedron for combat. Each corner lies where
// three neighboring faces meet. Face zero settles toward the player.
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
const cross=([x,y,z],[u,v,w])=>[y*w-z*v,z*u-x*w,x*v-y*u];
const normal=a=>a.map(x=>x/Math.hypot(...a));
function dieFaces(sides){
    const normals=[[0,0,1],[0,0,-1]];
    if(sides===6)normals.push([1,0,0],[-1,0,0],[0,1,0],[0,-1,0]);
    else for(let i=0;i<10;i++){
        const a=i*Math.PI/5+Math.PI/2;
        normals.push(normal([2*Math.cos(a),2*Math.sin(a),i%2?-1:1]));
    }
    return normals.map(n=>{
        const right=normal(cross(Math.abs(n[1])>.9?[0,0,1]:[0,1,0],n)),down=cross(n,right);
        const angle=p=>Math.atan2(dot(p,down),dot(p,right));
        const neighbors=normals.filter(p=>Math.abs(dot(p,n)-(sides===6?0:1/Math.sqrt(5)))<.001)
            .sort((p,q)=>angle(p)-angle(q));
        const corners=neighbors.map((p,i)=>normal(n.map((v,k)=>v+p[k]+neighbors[(i+1)%neighbors.length][k])));
        return {n,right,down,corners};
    });
}
const dice={6:dieFaces(6),12:dieFaces(12)};

// The face comes from the host. Rotation, bounce and lighting are visual
// only. Replaying or skipping the animation never samples a game die.
export function drawDie(canvas,face,sides,hit,progress=1,index=0){
    const c=canvas.getContext("2d"),done=progress>=1;
    const spin=(1-progress)**2,dir=index%2?-1:1;
    const a=spin*(8.6+index%3)+(sides===6 ? .24 : 0),b=spin*dir*6.8+(sides===6 ? -.21 : 0),d=spin*dir*4.9;
    const ca=Math.cos(a),sa=Math.sin(a),cb=Math.cos(b),sb=Math.sin(b),cd=Math.cos(d),sd=Math.sin(d);
    function rotate([x,y,z]){
        const v=y*ca-z*sa,w=y*sa+z*ca,u=x*cb+w*sb;
        return [u*cd-v*sd,v*cd+u*sd,w*cb-x*sb];
    }
    const bounce=progress<.65?Math.sin(Math.PI*progress/.65):.24*Math.sin(Math.PI*(progress-.65)/.35);
    const r=(sides===6?29-6*Math.min(1,spin*12):23)*(1-spin*.28);
    c.clearRect(0,0,canvas.width,canvas.height);
    c.save();
    c.scale(canvas.width/52,canvas.height/52);
    c.fillStyle="rgba(5,16,26,"+(.29-.19*bounce)+")";
    c.beginPath();c.ellipse(26,47,18-6*bounce,3,0,0,2*Math.PI);c.fill();
    c.translate(26+dir*spin*5,26-3*bounce);
    c.lineJoin="round";
    const faces=dice[sides].map((f,i)=>({...f,i,axis:rotate(f.n)}))
        .filter(f=>f.axis[2]>.001).sort((x,y)=>x.axis[2]-y.axis[2]);
    for(const {axis,right,down,corners,i} of faces){
        const points=corners.map(rotate),depth=axis[2];
        const light=Math.max(0,dot(axis,[-.34,-.58,.75]));
        c.beginPath();
        for(const [x,y]of points)c.lineTo(x*r,y*r);
        c.closePath();
        c.fillStyle=done && hit?"#cf8a32":"#8ba4ac";c.fill();
        c.fillStyle="rgba(8,28,37,"+(.47*(1-light))+")";c.fill();
        if(i===0 && done){
            const shade=c.createLinearGradient(0,-14,0,14);
            shade.addColorStop(0,hit?"#fff1ba":"#ffffff");
            shade.addColorStop(1,hit?"#ffcf67":"#d5e1df");
            c.fillStyle=shade;c.fill();
        }
        c.strokeStyle="rgba(255,255,255,.62)";c.lineWidth=1.3;c.stroke();
        if(done?i!==0:depth<.4)continue;
        const u=rotate(right),v=rotate(down),distance=dot(corners[0],dice[sides][i].n)*r;
        c.save();c.clip();
        c.transform(u[0],u[1],v[0],v[1],axis[0]*distance,axis[1]*distance);
        c.fillStyle=done?"#122e38":"#f6faf6";
        c.textAlign="center";c.textBaseline="middle";
        c.font="800 "+(done?17:14)+"px system-ui";
        c.fillText(String((face+i-1)%sides+1),0,.5,sides===6?30:21);
        c.restore();
    }
    c.restore();
}
