// Most zones, pieces and projects are identical across orders. Replace
// changed rows in full so removing a flag also removes it on the client.
const collections=new Set(["units","facilities","railroads","nations","land","construction","battles","world"]);
const different=(a,b)=>JSON.stringify(a)!==JSON.stringify(b);

export function changes(before,after) {
    const rows={},fields={};
    const removed=Object.keys(before).filter(k=>!Object.hasOwn(after,k));
    for(const [k,value] of Object.entries(after)){
        if(!collections.has(k)){
            if(different(before[k],value))fields[k]=value;
            continue;
        }
        const old=before[k];
        const deleted=Object.keys(old).filter(id=>!Object.hasOwn(value,id));
        const changed=Object.entries(value).filter(([id,v])=>different(old[id],v));
        if(changed.length || deleted.length)rows[k]={deleted,changed};
    }
    return {fields,removed,rows};
}

// A full reply also covers reconnects, skipped orders and host restarts.
export function applyUpdate(previous,message){
    if(message.snapshot)return message;
    const {base,patch,recent,...view}=message;
    if(!previous || previous.seat!==view.seat || previous.room!==view.room ||
        previous.revision!==base.revision || previous.snapshot.key!==base.key)return null;
    const snapshot={...previous.snapshot,...patch.fields};
    for(const key of patch.removed)delete snapshot[key];
    for(const [key,{deleted,changed}] of Object.entries(patch.rows)){
        const rows={...snapshot[key],...Object.fromEntries(changed)};
        for(const id of deleted)delete rows[id];
        snapshot[key]=rows;
    }
    return {...view,config:previous.config,snapshot,recent:[...recent,...previous.recent].slice(0,65)};
}
