/**
 * On-demand history for the two-camera lab display. No compressed video,
 * controls, callsigns or player coordinates enter this ring. These are CPU
 * completion events, separate from the QA browser's presentation records.
 */
export function duetFeed(){
  const states=new WeakMap()
  let observedUntil=-1,serial=0
  function observe(c,v,time){
    if(time>=observedUntil||!v.strips?.length)return
    c=c.owner||c
    let s=states.get(c)
    if(!s){s={seat:++serial,open:new Map(),events:[]};states.set(c,s)}
    let data=s.open.get(v.frame)
    if(!data){
      data={batch:v.batch,cuts:[],slots:new Set(),ms:0,run:v.shard?.run,at:v.t}
      s.open.set(v.frame,data)
      if(s.open.size>8)s.open.delete(s.open.keys().next().value)
    }
    const index=v.shard?.index||0
    if(v.batch!==data.batch||v.t!==data.at||v.shard?.run!==data.run||data.slots.has(index))return
    data.slots.add(index)
    for(const strip of v.strips){
      const worker=v.workers?.find(w=>w.id===strip.worker)
      const peers=worker?.players?.filter(p=>p.id!==v.me).length||0
      const cut=[strip.y,strip.h,strip.worker,peers,v.shard?.queued??-1,strip.rescuedFrom??0]
      if(strip.w!=null)cut.push(strip.x??0,strip.w)
      data.cuts.push(cut)
    }
    data.ms=Math.max(data.ms,v.ms||0)
    if(data.slots.size<(v.shard?.count||1))return
    s.open.delete(v.frame)
    const width=v.w??1920
    data.cuts.sort((a,b)=>a[0]-b[0]||(a[6]??0)-(b[6]??0))
    let total=0
    // Equal area alone could accept a gap offset by an overlapping region.
    // The pairwise check runs only while the live map is open.
    for(let i=0;i<data.cuts.length;i++){
      const [y,h,,,,,x=0,w=width]=data.cuts[i]
      if(![x,y,w,h].every(Number.isInteger)||x<0||y<0||w<=0||h<=0||x+w>width||y+h>v.h)return
      for(let j=0;j<i;j++){
        const [py,ph,,,,,px=0,pw=width]=data.cuts[j]
        if(py+ph>y&&px+pw>x&&x+w>px)return
      }
      total+=w*h
    }
    if(total!==width*v.h)return
    // Completion, source camera, command batch, elapsed CPU + return path,
    // visible spans. Relative monotonic times use the server clock.
    s.events.push([Math.round(time*10)/10,Math.round(v.t*10000)/10,v.batch,data.ms,data.cuts])
    if(s.events.length>128)s.events.shift()
  }
  function read(clients,time,after){
    observedUntil=time+2200
    const since=Number.isFinite(after)&&after<time?Math.max(time-1700,after):time-1700
    const lanes=clients.slice(0,2).map(c=>{
      const s=states.get(c)
      return {seat:s?.seat||0,events:s?.events.filter(v=>v[0]>since)||[]}
    })
    return {now:Math.floor(time*10)/10,count:clients.length,lanes}
  }
  return {observe,read}
}
