/** Allocate whole JPEG MCU rows. Repartitioning must never change a pixel. */
export function history(){
  return {rates:new Map(),costs:new Map()}
}
const clamp=(x,a,b)=>Math.max(a,Math.min(x,b))
export function learn(state,tiles,views,stats){
  for(const node of stats){
    const prev=state.rates.get(node.id)
    const total=node.players.reduce((s,p)=>s+p.rows,0)
    const rate=total/Math.max(.01,node.ms)
    const delay=Math.max(0,node.rtt-node.ms)
    const alpha=prev?.samples>=4?.14:.45
    state.rates.set(node.id,prev?{
      speed:prev.speed*(1-alpha)+rate*alpha,
      floor:Math.min(prev.floor+.015,delay),
      samples:prev.samples+1
    }:{speed:rate,floor:delay,samples:1})
  }
  for(const [index,v] of views.entries()){
    const n=Math.ceil(v.h/16)
    let costs=state.costs.get(v.me)
    if(!costs||costs.length!==n)costs=new Float64Array(n).fill(1)
    const sum=tiles[index].reduce((s,t)=>s+t.ms+t.encode,0)
    for(const t of tiles[index]){
      const cost=clamp((t.ms+t.encode)*v.h/(Math.max(sum,.01)*t.h),.12,6)
      const top=t.y>>4,bot=Math.ceil((t.y+t.h)/16)
      for(let j=top;j<bot;j++)costs[j]=.5*costs[j]+.5*cost
    }
    state.costs.set(v.me,costs)
    if(state.costs.size>48)state.costs.delete(state.costs.keys().next().value)
  }
}
export function partition(views,workers,cfg){
  const n=workers.length
  const slots=workers.map(()=>[])
  const groups=Array.from(views,()=>[])
  const h=views[0].h
  const blocks=Math.ceil(h/16)
  const scheme=cfg.scheme||'cycle'
  const state=cfg.history
  const adaptive=state&&['learn','predict','queue'].includes(scheme)
  const weights=workers.map(w=>w.cores)
  if(adaptive&&workers.every(w=>state.rates.has(w.id))){
    const mean=workers.reduce((s,w)=>s+state.rates.get(w.id).speed,0)/weights.reduce((a,b)=>a+b,0)
    const base=Math.min(...workers.map(w=>state.rates.get(w.id).floor))
    for(const [i,w] of workers.entries()){
      const {speed,floor}=state.rates.get(w.id)
      const wait=scheme==='queue'?(floor-base)/Math.max(4,h*views.length/(n*mean*w.cores)):0
      weights[i]=w.cores*clamp(.65+.35*speed/(mean*w.cores)-wait,.40,1.65)
    }
  }
  const total=weights.reduce((s,c)=>s+c,0)
  const put=(view,k,first,last)=>{
    if(first>=last)return
    const y=first*16
    const tile={view,y,h:Math.min(last*16,h)-y,worker:workers[k].id}
    slots[k].push(tile)
    groups[view].push(tile)
  }
  if(scheme==='bundled'){
    // Partition a single scan over the concatenated players. A worker may
    // cover the tail of one camera and the head of the next.
    const all=blocks*views.length
    let pos=0,weight=0
    for(let i=0;i<n*cfg.bands;i++){
      const k=i%n
      weight+=weights[k]
      const end=Math.round(all*weight/(total*cfg.bands))
      while(pos<end){
        const view=Math.floor(pos/blocks)
        const next=Math.min(end,(view+1)*blocks)
        put(view,k,pos%blocks,next-view*blocks)
        pos=next
      }
    }
  }else if(scheme==='steal'){
    // Deterministic greedy bin packing by last-frame compute demand.
    const bins=Array.from({length:n},()=>0)
    const work=[]
    const count=Math.min(blocks,n*cfg.bands)
    for(const [view,v] of views.entries()){
      const estimates=state?.costs.get(v.me)
      for(let b=0;b<count;b++){
        const a=Math.round(b*blocks/count),z=Math.round((b+1)*blocks/count)
        let cost=0
        for(let r=a;r<z;r++)cost+=estimates?.[r]??1
        work.push({view,a,z,cost})
      }
    }
    work.sort((a,b)=>b.cost-a.cost)
    for(const {view,a,z,cost} of work){
      let k=0
      for(let j=1;j<n;j++)
        if((bins[j]+cost)/weights[j]<(bins[k]+cost)/weights[k])k=j
      put(view,k,a,z)
      bins[k]+=cost
    }
    for(const group of groups)group.sort((a,b)=>a.y-b.y)
  }else{
    for(let view=0;view<views.length;++view){
      const cost=adaptive&&scheme!=='learn'?state.costs.get(views[view].me):null
      const cumulative=new Float64Array(blocks+1)
      for(let i=0;i<blocks;i++)cumulative[i+1]=cumulative[i]+(cost?.[i]??1)
      let start=0, weight=0
      for(let i=0;i<n*cfg.bands;++i){
        const k=(i+(scheme==='fixed'?0:view))%n
        weight+=weights[k]
        const target=cumulative[blocks]*weight/(total*cfg.bands)
        let end=start
        while(end<blocks&&(cumulative[end]+cumulative[end+1])*.5<=target)end++
        put(view,k,start,end)
        start=end
      }
    }
  }
  return {slots,groups}
}
