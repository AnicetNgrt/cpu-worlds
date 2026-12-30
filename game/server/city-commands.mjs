// Optional safeguards for actual installed sites. Coordinates use the same
// rotating body chart and projected reach as the native city renderer.
import {here} from './interplanetary.mjs'
const hot=new WeakMap()
export function cityAt(v,r,cfg){
  if(!Array.isArray(cfg.cityCommands)||!cfg.civ||cfg.renderOptions?.CIV!==1||
      !Array.isArray(cfg.cities)||!r.live||r.banks||r.ports||r.guard||r.flex||
      cfg.regionDepth!==1||cfg.regionLead||![12,24].includes(r.count))return
  let choice,approach,best=Infinity
  for(const s of cfg.cityCommands){
    if(!s||!cfg.cities.includes(s.id)||!Number.isInteger(s.body)||s.body<0||
       !here(v,s.body)||!Array.isArray(s.center)||s.center.length!==3||!s.center.every(Number.isFinite))continue
    const o=v.bodies?.[s.body]?.pos
    if(!o||!v.pos||!(v.tanHalf>0))continue
    const d=Math.hypot(...s.center.map((m,i)=>(v.pos[i]-o[i])*1e6-m))
    const rank=Math.max(0,d-(s.half??1500))
    const reach=s.reach??cfg.renderOptions.CIV_REACH??60000
    if(rank<best&&Number.isFinite(reach)&&reach>0&&d*Math.fround(v.tanHalf)/.55<=reach){
      best=rank;choice=s.id
    }
    // A ship approach can begin outside the geometry radius. Do not spend
    // the actual site's first-use allowance on a distant approach.
    if(Array.isArray(s.arrival)&&s.arrival.length===3&&
       Math.hypot(...s.arrival.map((m,i)=>(v.pos[i]-o[i])*1e6-m))<=8000)approach=s.id+'/approach'
  }
  return choice??approach
}
export const warmed=(n,site)=>!!hot.get(n)?.has(site)
export function warm(n,site){
  if(!hot.has(n))hot.set(n,new Set())
  hot.get(n).add(site)
}
// Keep the actual writes synchronous. In particular a queued command may
// never jump ahead of a world update or a preceding AVC reference.
function watch(n,job){
  if(job.patient){
    // cfg.patientJobs. The clock runs only while the worker is at this job. A slow
    // picture is not a dead machine: that shows in its closed connection or keepalive.
    // A whole 1080p picture on one worker takes 5 to 30 s in the towns.
    job.begun=performance.now()
    clearTimeout(job.deadline)
    job.deadline=setTimeout(()=>{
      job.cityWitness?.('timeout')
      n.sock.destroy()
    },wholePicture(job)?45000:15000)
    return
  }
  const cold=job.city&&!warmed(n,job.city)
  let ms=cold?8000:3000
  if(job.deferred){
    clearTimeout(job.deadline)
    ms=Math.max(1,Math.min(ms,9000-(performance.now()-job.start)))
  }
  job.deadline=setTimeout(()=>{job.cityWitness?.('timeout');n.sock.destroy()},ms)
}
const wholePicture=job=>!!job.tiles?.some(q=>!q.w&&q.h>=1080)
// One line for every job that was lost or took over 3 s: when it was sent, how long it waited, how long the worker was at it.
export function noteJob(n,job,event){
  if(!job.patient)return
  const at=performance.now(),begun=job.begun??at,run=at-begun
  if(event==='done'&&run<3000)return
  console.warn('Job',event,'worker',n.id,'sent',new Date(Date.now()-(at-job.start)).toISOString(),
    'waited',Math.round(begun-job.start),'ms, ran',Math.round(run),'ms',wholePicture(job)?'whole picture':'strips')
}
export function started(n,job){
  const behind=job.patient?n.jobs.size>0:n.jobs.size&&(job.city||[...n.jobs.values()].some(q=>q.city||q.deferred))
  if(behind){
    job.deferred=true
    // An absolute bound also applies if more commands arrive meanwhile.
    if(!job.patient)job.deadline=setTimeout(()=>{job.cityWitness?.('timeout');n.sock.destroy()},9000)
  }
  else watch(n,job)
  if(job.city&&!warmed(n,job.city)){
    job.first=true
    n.cityPending=(n.cityPending||0)+1
  }
}
export function finished(n,job){
  if(job.first){
    n.cityPending--
    warm(n,job.city)
  }
  // Only a predecessor's valid final reply can release this watch. A
  // partial or duplicate reply does not earn another timeout.
  const next=n.jobs.values().next().value
  if(next?.deferred){
    watch(n,next)
    next.deferred=false
  }
}
// Leave ordinary work in place. If several new pilots nominate the same
// hosts, spread their city cuts across idle members of each admitted team.
// Only a fresh IDR may start a slot on a different physical worker.
export function spreadCities(jobs,cfg,now){
  const moved=[]
  for(const [home,all] of jobs){
    const keep=[]
    for(const x of all){
      if(!x.city){keep.push(x);continue}
      moved.push([home,x])
    }
    if(keep.length)jobs.set(home,keep)
    else jobs.delete(home)
  }
  if(cfg?.cityHomes)return keepHomes(jobs,moved,cfg.cityHomes,now,cfg.cityHomesKey??.3)
  const load=n=>n.jobs.size+(jobs.get(n)?.length??0)
  for(const [home,x] of moved){
    let target=home
    if(load(home))for(const n of x.allowed){
      if(n.syncing||n.sock.destroyed||!n.windows)continue
      if(load(n)<load(target))target=n
      if(!load(target))break
    }
    if(target!==home){
      x.reset=true
      if(x.s.node===home&&!x.s.handoff)x.s.node=target
    }
    if(!jobs.has(target))jobs.set(target,[])
    jobs.get(target).push(x)
  }
}
// cfg.cityHomes: 'wait', 'join' or 'limit'; absent: the way above. There one machine still busy with an old order sends its piece to the next free one, mostly
// the home of a piece that has not had its turn yet, which then has to move as well, and so on to the last one: a key picture for each of them.
// Here every piece whose home is free stays, and only a machine that is nobody's home may be taken for good. Without one, 'wait' leaves the piece
// at its busy home; 'join' gives it for this one picture to the machine that will be through first, behind that one's own piece.
// 'limit' waits as long as that is shorter than the machine that is through first plus what a key picture costs there, cfg.cityHomesKey as a share of a
// piece's usual time.
function keepHomes(jobs,moved,way,now,key){
  const limit=way==='limit',join=limit||way==='join'
  const usable=n=>!n.syncing&&!n.sock.destroyed&&n.windows,placed=n=>jobs.get(n)?.length??0,free=n=>!n.jobs.size&&!placed(n)
  const homes=new Set(moved.flatMap(([home,x])=>[home,x.s.node])),rest=[]
  const put=(n,x)=>{if(!jobs.has(n))jobs.set(n,[]);jobs.get(n).push(x)}
  const own=([home,x])=>x.s.node===home&&!x.s.handoff
  // The owner first: a guest that won a race there does not push it away.
  for(const one of [...moved.filter(own),...moved.filter(m=>!own(m))])free(one[0])?put(...one):rest.push(one)
  const usual=x=>x.s.typical||x.r.demand?.cpu||100
  // What is left of the old orders, by the usual time of a piece (one that is late already: a quarter of it), and the pieces placed now.
  const through=(n,x)=>{
    let ms=n.delay||0
    let first=true
    for(const job of n.jobs.values()){
      // Only the first order is being drawn; the time of those behind it has not begun, however long ago they were sent.
      ms+=limit&&!first?usual(x):Math.max(usual(x)/4,usual(x)-(now-(limit&&job.begun||job.start)))
      first=false
    }
    for(const q of jobs.get(n)??[])ms+=usual(q)
    return ms
  }
  for(const [home,x] of rest){
    const own=x.s.node
    if(own!==home&&free(own)&&usable(own)&&x.allowed.includes(own)){
      x.s.handoff=null;x.reset=true;put(own,x);continue            // a guest goes back to its own machine
    }
    let target=x.allowed.find(n=>free(n)&&!homes.has(n)&&usable(n)),keep=true
    if(!target){
      target=home
      if(join){
        let best=through(home,x)-usual(x)*(limit?key:.08)-2                     // leaving costs a key picture
        for(const n of x.allowed)if(n!==home&&usable(n)){const t=through(n,x);if(t<best){best=t;target=n}}
        keep=!home.jobs.size
      }else if(placed(home)>1)for(const n of x.allowed)if(usable(n)&&placed(n)<placed(target))target=n      // several players: even numbers, as above
    }
    if(target!==home){
      x.reset=true
      if(keep&&own===home&&!x.s.handoff)x.s.node=target
    }
    put(target,x)
  }
}
