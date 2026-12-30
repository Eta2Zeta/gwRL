// The host and players test the same board coordinates. A territory can have
// detached islands and holes (for example a sea around an island group).
export function contains(rings,x,y) {
    let inside=false;
    for(const p of rings) {
        for(let j=p.length-2,i=0;i<p.length;j=i,i+=2) {
            const ax=p[j],ay=p[j+1],bx=p[i],by=p[i+1];
            if((ay>y)!==(by>y) && x<ax+(y-ay)*(bx-ax)/(by-ay)) inside=!inside;
        }
    }
    return inside;
}

export function clearance(rings,x,y) {
    let best=Infinity;
    for(const p of rings) {
        for(let j=p.length-2,i=0;i<p.length;j=i,i+=2) {
            const a=x-p[j],b=y-p[j+1],u=p[i]-p[j],v=p[i+1]-p[j+1];
            const t=Math.max(0,Math.min(1,(a*u+b*v)/(u*u+v*v)));
            best=Math.min(best,(a-t*u)**2+(b-t*v)**2);
        }
    }
    return Math.sqrt(best);
}

export function bounds(rings) {
    let left=Infinity,top=Infinity,right=-Infinity,bottom=-Infinity;
    for(const p of rings)for(let i=0;i<p.length;i+=2){
        left=Math.min(left,p[i]);right=Math.max(right,p[i]);
        top=Math.min(top,p[i+1]);bottom=Math.max(bottom,p[i+1]);
    }
    return {left,top,right,bottom};
}

export function zoneAt(areas,x,y) {
    for(const [id,{left,top,right,bottom,rings}] of areas)
        if(x>=left && x<right && y>=top && y<bottom && contains(rings,x,y))return id;
    return null;
}
