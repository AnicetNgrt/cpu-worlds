// Optional, synchronous pass on the same captured cameras. Use each
// available seat in a viewer's existing lease before assigning it twice.
import {currentRate} from './relative-rate.mjs'
import {supplyRatio} from './supply.mjs'

export function uniqueCities(jobs,cfg,now){
  const cameras=new Map()
  for(const [home,items] of jobs)for(const x of items){
    if(!x.city||x.r.count!==12&&!(cfg.cityHomes&&x.r.count===24)||!x.allowed?.length)continue
    if(!cameras.has(x.r))cameras.set(x.r,new Map())
    const roles=cameras.get(x.r)
    if(!roles.has(home))roles.set(home,[])
    roles.get(home).push(x)
  }
  for(const [r,roles] of cameras){
    // currentRate also validates static rates against the current socket.
    const speed=n=>Math.max(.1,(n.cores||1)**(cfg.elasticPower??.92)*
      currentRate(n,cfg,now)*supplyRatio(n,cfg,now))
    const weight=x=>r.demand?.work?.[x.s.index]||x.s.typical||1
    for(;;){
      let pick
      for(const [home,a] of roles){
        if(a.length<2)continue
        const work=a.reduce((s,x)=>s+weight(x),0)/speed(home)
        for(const x of a)for(const n of x.allowed){
          if(roles.has(n)||n.syncing||n.sock.destroyed||!n.windows)continue
          // Older work can still be draining. Prefer an idle carrier,
          // then relieve the most expensive queue and retain references.
          const score=work*(x.reset?1.08:1)*(x.s.handoff?.winner===home ? .9 : 1)
          const queue=n.jobs.size+(jobs.get(n)?.length??0)
          if(cfg.cityUnique==='bounded'&&queue){
            const first=n.jobs.values().next().value
            // A cold opening or stalled predecessor can occupy a whole
            // additional watchdog. Limit the optional busy-host exception
            // to a single, warm, recent command.
            if(queue!==1||!first||first.first||first.deferred||n.cityPending||
              n.skipUntil>now||!(now-first.start<Math.max(30,Math.min(300,r.demand?.cpu||0))))continue
          }
          if(!pick||queue<pick.queue||queue===pick.queue&&
            (score>pick.score||score===pick.score&&speed(n)>speed(pick.n)))
            pick={home,x,n,score,queue}
        }
      }
      if(!pick)break
      const {home,x,n}=pick
      const old=jobs.get(home),a=roles.get(home)
      old.splice(old.indexOf(x),1)
      a.splice(a.indexOf(x),1)
      if(x.s.node===home&&!x.s.handoff)x.s.node=n
      x.reset=true
      if(!jobs.has(n))jobs.set(n,[])
      jobs.get(n).push(x)
      roles.set(n,[x])
    }
  }
}
