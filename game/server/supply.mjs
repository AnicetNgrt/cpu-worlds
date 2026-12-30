// Wall-clock worker availability measured inside the virtual machine. This is
// independent of the number of rays and sockets. Use it as a bounded hint.
// A missing measurement is neutral (kernel has no steal accounting, expired
// readings, and mixed fleets during rollout must all continue to work).
const clip=(v,l,h)=>Math.max(l,Math.min(h,v))
export function account(node,raw,now){
  const level=raw>>>26
  if(level<63){
    const value=level/62
    let s=node.supply
    if(!s||now-s.at>2600)s=node.supply={at:now,mean:value,reads:0,loss:0}
    const alpha=clip(1-Math.exp(-(now-s.at)/650),.08,.72)
    s.at=now
    s.reads++
    s.mean+=alpha*(value-s.mean)
    s.loss=value
    s.drops=value>.12?(s.drops||0)+1:0
    s.good=value<.065?(s.good||0)+1:0
  }
  return raw&0x03ffffff
}
export function supplyRatio(node,cfg,time){
  const opt=cfg.cpuSupply,s=node.supply
  if(!opt?.slope||!s||s.reads<2)return 1
  // After cooling off, permit the worker back into the pool for a trial.
  const confidence=clip(1-(time-s.at-900)/4800,0,1)
  return clip(1-confidence*opt.slope*Math.max(0,s.mean-(opt.free??.025)),.2,1)
}
// cfg.owed {after: 1500, share: .5, least: 4}: a machine that has owed an answer for more than `after` ms gets no new strip while enough others are there: whatever it gets now waits behind the old
// orders, which cannot be taken back. It is back with the first picture after its old orders are answered. If too few are left, first those the brake below had set aside, then the least burdened.
const oldest=(n,t)=>{let a=0;for(const j of n.jobs.values())if(t-j.start>a)a=t-j.start;return a}
export const owes=(n,cfg,t)=>!!cfg?.owed&&n.jobs.size>0&&oldest(n,t)>(cfg.owed.after??1500)
export const owing={pictures:0,machines:0,filled:0}
export function selectSupply(pool,cfg,t){
  const kept=brake(pool,cfg,t),opt=cfg.owed
  if(!opt||pool.length<3||!kept.some(n=>owes(n,cfg,t)))return kept
  const out=kept.filter(n=>!owes(n,cfg,t)),floor=Math.min(pool.length,Math.max(2,opt.least??4,Math.ceil(kept.length*(opt.share??.5))))
  owing.pictures++;owing.machines+=kept.length-out.length
  if(out.length<floor){
    const rest=[...pool.filter(n=>!kept.includes(n)&&!owes(n,cfg,t)),...kept.filter(n=>owes(n,cfg,t)).sort((a,b)=>a.jobs.size-b.jobs.size||oldest(a,t)-oldest(b,t)||a.id-b.id)].slice(0,floor-out.length)
    owing.filled+=rest.length;out.push(...rest)
  }
  return pool.filter(n=>out.includes(n))      // the order of the pool as always
}
function brake(pool,cfg,t){
  const opt=cfg.cpuSupply
  if(!opt?.suspend||pool.length<3)return pool
  const kept=[],busy=[]
  for(const node of pool){
    const s=node.supply
    if(!s){kept.push(node);continue}
    // Avoid reinserting an old sample on every dispatch. A single delayed
    // window is not grounds to discard a healthy encoder's temporal chain.
    if(s.reviewed!==s.at){
      s.reviewed=s.at
      if(s.drops>=2&&s.mean>opt.suspend&&t-s.at<700)s.until=t+(opt.rest??5200)
      else if(s.good>=3)s.until=0
    }
    if(t<s.until)busy.push(node)
    else{kept.push(node);s.needed=false}
  }
  if(!busy.length)return pool
  const floor=Math.min(pool.length,Math.max(2,opt.minimum??0,Math.ceil(pool.length*(1-(opt.fraction??.25)))))
  if(kept.length<floor){
    busy.sort((u,v)=>u.supply.mean-v.supply.mean||u.id-v.id)
    const back=new Set(busy.slice(0,floor-kept.length));kept.push(...back)
    // needed: at rest by its own times, but kept in the pool, because only a part may rest at once. share.mjs gives it pieces too, from the speed its host leaves it; from then on its own times count.
    for(const n of busy){const on=back.has(n);if(on&&!n.supply.needed)n.partPace=Math.max(.3,Math.min(n.partPace??1,1-n.supply.mean));n.supply.needed=on}
  }else for(const n of busy)n.supply.needed=false
  return kept.length===pool.length?pool:kept
}
