import {currentRate,observeRelativeRace} from './relative-rate.mjs'
/**
 * Race a late video job without crossing two interframe reference chains.
 * The second encoder is on another VM and always starts with an IDR. Both
 * contenders receive identical cameras, geometry, sample density and CRF.
 * Depth one means no successor can have started against the losing picture.
 * A winning VM keeps the next delta unless the scheduler moves the cut.
 */
import {performance} from 'node:perf_hooks'
import {activeStrip,parts} from './share.mjs'

const now=()=>performance.now()
const clip=(n,a,b)=>Math.max(a,Math.min(b,n))
const busy=new WeakMap()
// regionRescue.forecast {ratio:1.5,plus:200,over:5000,top:14000} (absent: as before). A strip that honestly needs 7 s is not late after 600 ms: a second machine is only asked when the
// strip is clearly later than its own forecast: its cost per pixel so far x its size / the speed of its machine, behind whatever that machine still has to do.
// Never earlier than the fixed times, at most "over" ms beyond the forecast, always before the 15 s clock. Without a forecast the fixed times hold.
const through=new WeakMap(),due=new WeakMap()                  // machine: when it finished its last strip, when it should be through with those it has
const pace=(n,cfg)=>currentRate(n,cfg??{},now())*n.cores**(cfg?.elasticPower??.92),pixels=items=>items.reduce((a,{cut})=>a+(cut.w||1920)*cut.h,0)
function lateAt(f,cfg,home,items,start){
  const known=items.map(({s})=>s.perPixel).filter(x=>x>0);if(known.length<items.length)return {late:0,want:0}
  const want=Math.max(...known)*pixels(items)/pace(home,cfg),ahead=home.jobs.size?Math.max(0,(due.get(home)??0)-start):0
  return {want,late:Math.min(f.top,ahead+want+Math.min(f.over,want*(f.ratio-1)+f.plus),f.hard)}
}
function learnCost(cfg,node,items,ms){
  const x=ms*pace(node,cfg)/pixels(items);if(!(x>0&&Number.isFinite(x)))return
  for(const {s} of items)s.perPixel=s.perPixel>0?s.perPixel+.5*(Math.min(x,2.5*s.perPixel)-s.perPixel):x
}


// A worker can finish its part of this camera just in time for the next
// one. Duplicating a costly sibling there can hold up that next camera.
// Track the outcome for the lifetime of this pilot's region assignment.
const races=new WeakMap()
function history(r){
  if(!races.has(r))races.set(r,{cost:[],at:0,loss:0,credit:0})
  return races.get(r)
}
function recordCost(items,result,backup,finished,issuedAt,start){
  const at=now(),seen=new Set()
  for(const {r,s,c} of items){
    if(c.tiles!==r||!r.live)continue
    const h=history(r)
    if(!finished){
      const worker=Math.max(1,result.stat.ms)
      const prev=h.cost[s.index]
      // Worker service excludes the wait behind any prior command.
      h.cost[s.index]=prev==null?worker:prev+.56*(worker-prev)
    }
    if(!backup||seen.has(r))continue
    seen.add(r)
    const decay=Math.exp(-Math.max(0,at-h.at)/1400)
    h.loss=decay*h.loss+(finished?Math.min(220,at-issuedAt):0)
    h.credit=decay*h.credit+(finished?0:Math.min(95,at-start)*.75)
    h.at=at
  }
}
function workloadWait(items,pool,budget,opt,t,start,current){
  let estimate=0,demand=0,debt=0,allBusy=false
  for(const {r,s} of items){
    const h=history(r),typical=s.typical||0
    estimate=Math.max(estimate,h.cost[s.index]??typical,.68*typical)
    demand=Math.max(demand,r.demand?.pressure||0)
    allBusy||=!r.demand||r.demand.active>=pool.length
    debt=Math.max(debt,(h.loss-h.credit)*Math.exp(-Math.max(0,t-h.at)/1400))
  }
  const hot=allBusy&&(demand>2||current>=35||estimate>=31)
  const wait=(hot?1:.4)*Math.max(55,2.1*estimate+10,1.8*current+9)+Math.min(122,debt*.7)
  const gate=hot&&budget.used>=opt.max?300:Math.min(300,wait)
  return Math.ceil(gate-(t-start))
}

export function rescuePolicy(cfg,who){
  // regionRescue.others: the rule while polygons stand back for several players (share.mjs parts())
  const on=parts(who,cfg.shareRows),opt=cfg.regionRescue?.others&&!on?{...cfg.regionRescue,...cfg.regionRescue.others}:cfg.regionRescue
  if(!opt||cfg.regionDepth!==1||typeof opt!=='object')return null
  const after=clip(opt.after??24,1,1000)
  return {
    workload:opt.workload===true,
    after,ceiling:Math.max(after,clip(opt.ceiling??92,1,1000)),
    ratio:clip(opt.ratio??1.35,0,10),margin:clip(opt.margin??6,0,200),
    hold:clip(opt.hold??150,0,2000),window:clip(opt.window??120,1,1000),
    max:clip(opt.max??1,0,8),quorum:clip(opt.quorum??0,0,1),
    sibling:clip(opt.sibling??0,0,8),slack:clip(opt.slack??0,0,100),
    collapse:opt.collapse?clip(opt.collapse,80,1200):0,
    backoff:opt.backoff?clip(opt.backoff,150,2400):0,
    ...(opt.again?{again:{every:clip(opt.again.every??20,5,1000),third:clip(opt.again.third??1500,200,10000),most:clip(opt.again.most??3,1,6),until:clip(opt.again.until??14000,2000,60000),queue:clip(opt.again.queue??500,0,10000),from:clip(opt.again.from??1200,0,10000)}}:null),
    ...(opt.forecast?{forecast:{ratio:clip(opt.forecast.ratio??1.5,1,4),plus:clip(opt.forecast.plus??200,0,5000),over:clip(opt.forecast.over??5000,100,14000),top:clip(opt.forecast.top??14000,1000,14500),hard:opt.forecast.hard??Infinity}}:null)
  }
}
function counter(r){
  return r.rescue??={started:0,wins:0,carried:0,rejoined:0,late:0,skipped:0,
    errors:0,contested:0,spareRows:0}
}
function forPilots(items,record){
  for(const r of new Set(items.map(x=>x.r)))record(counter(r))
}
// Elastic placement is still the target. A temporary handoff is kept
// separately so that changing a quota cannot silently reuse the wrong DPB.
// A strip does not go home to a machine that still has an order: it would wait there behind it, for seconds if that machine hangs, and stand until the next rescue.
const ALONE=150,LOST=450      // milliseconds since the last reply before a last copy, then a state check
const AWAY=10000      // this long away and home still not free: the machine that has the strip keeps it, so that the layout of the picture can go on
function spare(r,s,pool,at){      // a free machine that no other strip of this picture is on or belongs to
  const l=pool.filter(n=>n!==s.node&&n.aside===undefined&&!n.syncing&&!n.sock.destroyed&&!n.jobs.size&&!(n.skipUntil>at)&&!others(r,s,n))
  return l.find(n=>!n.partNow&&!n.partNext&&!(at-n.lateAt<30000))??l[0]
}
// A full team may have no spare. The same worker can encode multiple
// distinct streams when it is already assigned another cut in this layout.
function relief(r,s,pool,at,missing){
  const fresh=spare(r,s,pool,at)
  if(fresh&&fresh!==missing)return fresh
  let best,least=Infinity
  for(const n of pool){
    if(n===missing||n===s.node||n.aside!==undefined||n.syncing||n.sock.destroyed||n.jobs.size||n.skipUntil>at)continue
    let count=0
    for(const p of r.parts)if(p!==s&&(p.handoff?.winner??p.node)===n)count++
    if(count<least){best=n;least=count}
  }
  return best
}
const hangs=(n,at)=>[...n.jobs.values()].some(j=>at-(j.begun??j.start)>1000)
const others=(r,s,n)=>r.parts.some(p=>p!==s&&(p.node===n||p.on===n||p.handoff?.winner===n))
export function chooseRegionOwner(r,s,pool,policy,at){
  const w=s.hung;s.hung=null
  if(policy&&w&&at<w.until&&w.node.jobs.size){
    const missing=w.node
    if(s.handoff?.winner===missing){s.handoff=null;s.away=null}
    if(s.node===missing){
      const n=relief(r,s,pool,at,missing)
      if(n){s.handoff={home:s.node,winner:n,until:w.until};return n}
      s.hung=w
    }
  }
  const h=s.handoff
  if(!h){s.away=null;return s.node}
  if(policy&&h.home===s.node){
    if(s.away?.home!==h.home)s.away={home:h.home,at}
    const stuck=h.home.jobs.size>0&&!h.home.sock.destroyed
    let n=pool.includes(h.winner)&&!h.winner.syncing&&!h.winner.sock.destroyed?h.winner:null
    if(!n&&stuck&&(n=spare(r,s,pool,at)))h.winner=n      // the substitute is gone and home still hangs: another free one
    if(n&&(at<h.until||stuck)){
      const long=at>=h.until&&at-s.away.at>=AWAY,k=long?others(r,s,n)?spare(r,s,pool,at):n:null
      if(k){s.node=k;s.handoff=s.away=null;if(r.demand)r.demand.moves++;counter(r).settled=(counter(r).settled??0)+1;return k}
      if(!long||hangs(h.home,at)){counter(r).carried++;return n}      // nobody free to own it: home only if home works through its orders
    }
  }
  s.handoff=s.away=null
  counter(r).rejoined++
  return s.node
}
function alternate(pool,home,opt,now,emergency=false,tail,eligible){
  const ready=pool.filter(n=>n!==home&&n.aside===undefined&&!n.syncing&&!n.sock.destroyed&&!n.jobs.size&&
      !(n.skipUntil>now)&&!(busy.get(n)>now)&&(!eligible||eligible(n)))
  if(!ready.length||!emergency&&ready.length<Math.ceil((pool.length-1)*opt.quorum))return null
  const cost=n=>tail?tail.cost(n,now):20/n.cores+Math.min(n.delay||0,30)
  // An empty strip queue does not mean the worker has finished its helpers.
  // Leave them alone whenever a compatible idle worker is available.
  const idle=ready.filter(n=>!n.partNow?.units?.size&&!n.partNext?.units?.length&&!n.help)
  return (idle.length?idle:ready).reduce((best,n)=>cost(n)<cost(best)?n:best)
}

/**
 * One race per original worker command, including all of its pilots.
 * A rejected or superseded contender can never forward a stale packet.
 * The individual render call owns every strip buffer it writes.
 */
export function raceRegionJob({cfg,home,items,pool,wide,policy:opt,start,submit,budget,probe,tail,singleStream,matches=()=>true}){
  if(probe&&(!pool.includes(probe.node)||probe.node.jobs.size||probe.node.sock.destroyed||
      probe.node.syncing||busy.get(probe.node)>start||!matches(probe.node)))probe=null
  const predicted=Math.max(0,...items.map(({s})=>s.typical||0))*opt.ratio+opt.margin
  const {late,want}=opt.forecast?lateAt(opt.forecast,cfg,home,items,start):{late:0,want:0}
  const delay=Math.max(clip(predicted,opt.after,opt.ceiling),want>opt.ceiling?late:0)      // a strip whose forecast lies within the fixed limit keeps the fixed times: there they were never too short
  if(want){const at=now();due.set(home,Math.max(at,home.jobs.size?due.get(home)??0:0)+want)}
  const stop=start+delay+opt.window
  // During a simultaneous stall on many remote VMs the ordinary quorum
  // can never become ready. At a separate, much later deadline, let any
  // idle survivor finish one job. Each alternate must still be idle.
  // The polygons' rule has no collapse: a field whose machine falls silent was only drawn again if half of all others were idle within 600 ms, else after the 15 s clock. Past its forecast any idle machine may.
  const collapse=opt.collapse||(want?delay:0),escalation=collapse&&opt.max?start+Math.max(collapse,delay):Infinity
  const lastChance=Number.isFinite(escalation)?Math.max(stop,escalation+Math.max(900,want)):stop
  return new Promise((resolve,reject)=>{
    let alarm,asked=false,timer,finished=false,launched=false,error,advanced=false
    const active=()=>items.some(({c,r})=>c.tiles===r&&r.live&&!c.pause)
    const fail=err=>{
      finished=true
      clearTimeout(timer)
      clearTimeout(alarm)
      reject(err)
    }
    let firstNode,firstTaskMs
    // regionRescue.again: after the last chance the strip is not left to its first machine for good. It is looked at again every few ms and goes to the first machine of the whole pool
    // that is idle; one more after each further `third` ms. Whoever answers first is shown, every later answer is thrown away as before; an error only counts when nobody is drawing any more.
    // Nobody idle for `queue` ms (several players keep all machines busy): then the machine that will be free first, behind what it still has to do; never one that owes an answer for over 1.5 s.
    let homeOpen=true,open=0,looking=0;const tried=new Set([home])
    const soonest=(left,t)=>{
      let best=null,least=Infinity
      for(const n of left){if(n.aside!==undefined||n.syncing||n.skipUntil>t||busy.get(n)>t)continue
        let last=0,owes=false;for(const j of n.jobs.values()){last=Math.max(last,j.start??0);if(t-(j.start??t)>1500)owes=true}
        const wait=1e6*n.jobs.size-(t-last);if(!owes&&wait<least){least=wait;best=n}}
      return best
    }
    // Let pending pieces finish before a spare steals their helper.
    // Timeouts, an explicit failure, and a lost original always retain the old recovery path.
    const protectUntil=opt.again?start+Math.min(3000,opt.again.until-opt.again.queue-opt.again.third):start
    const stripAt=t=>open&&!error&&!probe&&t<protectUntil&&items.length===1&&singleStream!=null?
      activeStrip(home,items[0].v,singleStream):null
    const patience=p=>Math.max(250,1.5*(p.part.longestHelp||0))
    const delivering=(p,t)=>p&&t>=p.deliveredAt&&t-p.deliveredAt<patience(p)
    const sameView=(a,p)=>a&&!a.closed&&(a===p.part||a.who===p.who&&a.frame===p.frame)
    const helping=(n,p,t)=>{
      const h=n.partNow,next=n.partNext
      if(!(h?.units?.size&&sameView(h.part,p)||next?.units?.length&&sameView(next.part,p)))return false
      // An unfinished order alone is no sign of life. After a valid piece,
      // use the observed tile cost. The first piece gets a startup allowance.
      const last=h?.passedAt??h?.sent??next?.part?.at
      const grace=Math.max(h?.passedAt==null?800:250,1.5*(h?.part?.longestHelp||0))
      return Number.isFinite(last)&&t>=last&&t-last<grace
    }
    // Why a last copy did not go out at once, each reason once an order: World = no other machine holds this picture's state, Coming = a piece came in just now,
    // Helping = every one that could is still drawing pieces of this strip, Busy = none is free. Then Ordered and its wait since the last strip came in, and who was first: Won (the copy) or Own (the late original).
    let alone=null
    const why=(w,ms=0)=>{if(alone&&!alone.seen.has(w)){alone.seen.add(w);forPilots(items,k=>{k['alone'+w]=(k['alone'+w]||0)+1;if(ms)k.aloneMs=(k.aloneMs||0)+ms})}}
    const seek=()=>{
      clearTimeout(timer)
      if(finished)return
      const t=now(),left=(wide??pool).filter(n=>!tried.has(n)&&!n.sock.destroyed&&matches(n));if(!left.length)why('World')      // never the same machine twice: an order that fails everywhere ends after most+1 machines, as an error
      if(!open&&!left.length&&active()&&run!=null){
        const wait=250-(t-(none||=t))
        if(wait>0){timer=setTimeout(seek,Math.min(wait,opt.again.every));return}
        if(discardLost())return
      }else if(left.length)none=0
      if(!active()||t>start+opt.again.until||tried.size>opt.again.most||!open&&!left.length){if(!open)fail(error??Error('No machine left'));return}
      const p=stripAt(t)
      if(delivering(p,t)){
        why('Coming')
        timer=setTimeout(seek,Math.min(opt.again.every,Math.max(1,protectUntil-t)))
        return
      }
      const spare=p?left.filter(n=>!helping(n,p,t)):left
      looking||=t
      let node=alternate(spare,home,opt,t,true,null,items[0]?.windowSpare)
      if(!node&&t-looking>=opt.again.queue&&!items[0]?.windowSpare&&(node=soonest(spare,t)))forPilots(items,k=>k.behind=(k.behind||0)+1)
      if(!node&&left.length)why(spare.length?'Busy':'Helping')
      if(node){
        if(alone)why('Ordered',t-alone.last)
        looking=0
        launched=true
        forPilots(items,k=>{k.started++;k.again=(k.again||0)+1})
        for(const {r,cut} of items){counter(r).spareRows+=cut.h;counter(r).contested++}
        race(node,true)
      }
      if(!finished)timer=setTimeout(seek,node?opt.again.third:opt.again.every)
    }
    // The polygons' rule gives up as soon as the picture's one rescue is spent, long before a strip is really late: not before `from` ms, or every second strip would be drawn twice.
    const later=()=>{const wait=start+opt.again.from-now();if(open&&wait>0&&!finished)timer=setTimeout(seek,wait);else seek()}
    const race=(node,backup)=>{
      open++;tried.add(node)
      const issuedAt=now()
      // submit must enqueue synchronously, preserving camera order in
      // the worker's TLS command stream even on transient VM handoffs.
      let work
      try{work=submit(node,backup)}catch(err){work=Promise.reject(err)}
      Promise.resolve(work).then(result=>{
        if(backup&&result.tiles.some(t=>!t.key))throw Error('Missing rescue IDR')
        if(cfg?.relativeRate===true&&launched&&result.tiles.length===items.length&&
           !items.some(x=>x.edges||x.r.flex||x.cut.atlas)){
          // A complete, immutable worker command is the comparison unit.
          // Keep the losing contender's CPU evidence after forwarding.
          let ms=0
          for(const tile of result.tiles)ms+=tile.ms
          if(!firstNode){firstNode=node;firstTaskMs=ms}
          else{
            const at=now()
            if(at-start<=1500)observeRelativeRace(firstNode,node,firstTaskMs,ms,cfg,at)
          }
        }
        probe?.observe(node,result)
        if(launched&&!probe)tail?.observe?.(node,result)
        if(opt.forecast){const at=now();learnCost(cfg,node,items,at-Math.max(issuedAt,through.get(node)??0));through.set(node,at)}
        if(opt.workload&&!probe)recordCost(items,result,backup,finished,issuedAt,start)
        if(finished){forPilots(items,k=>k.late++);return}
        const time=now(),elapsed=time-issuedAt
        budget.latest=Math.max(time-start,budget.latest||0)
        finished=true
        clearTimeout(timer)
        if(alone?.seen.has('Ordered'))why(backup?'Won':'Own')
        clearTimeout(alarm)
        if(backup){
          busy.set(home,time+opt.hold)
          forPilots(items,k=>{
            k.wins++
            if(probe)k.probeWins=(k.probeWins||0)+1
            if(advanced)k.advancedWins=(k.advancedWins||0)+1
          })
        }
        for(const {s,c,r} of items){
          if(c.tiles!==r||!r.live)continue
          if(backup){
            let hold=opt.hold
            // A persistently slow path otherwise requires an expensive IDR
            // on every return to its original owner. Increase the lease only
            // when the same home lost a second race soon after returning.
            if(opt.backoff&&home===s.node){
              const prior=s.lastDefeat
              if(prior?.home===home&&time-prior.until<1150)
                hold=Math.max(hold,Math.min(opt.backoff,prior.hold*2+30))
              s.lastDefeat={home,until:time+hold,hold}
            }
            if(probe&&home===s.node&&s.waiting===1&&r.parts.every(p=>p===s||p.node!==node)){
              s.node=node
              r.demand.moves++
            }
            s.handoff=node===s.node?null:{home:s.node,winner:node,until:time+hold}
          }
          const sample=clip(elapsed,.5,opt.ceiling)
          // A single pathological delay must not raise the next deadline
          // enough to suppress subsequent repairs.
          s.typical=s.typical==null?sample:.8*s.typical+.2*Math.min(sample,s.typical*1.6+5)
        }
        result.contested=launched
        if(backup)result.rescueStart=Math.round((issuedAt-start)*100)/100
        resolve(result)
      }).catch(err=>{
        open--
        if(!backup)homeOpen=false
        if(finished)return
        forPilots(items,k=>k.errors++)
        if(err?.pictureState){
          // Never send the failed order back to the same worker. An
          // outstanding original can still finish using the frozen stamp.
          if(open)return
          clearTimeout(timer)
          const t=now()
          if(!active()||tried.size>(opt.again?.most??2))return fail(err)
          const left=(wide??pool).filter(n=>!tried.has(n)&&!n.sock.destroyed&&matches(n))
          const replacement=alternate(left,home,opt,t,true)||soonest(left,t)
          if(!replacement)return fail(err)
          launched=true
          forPilots(items,k=>{k.started++;k.again=(k.again||0)+1})
          for(const {r,cut} of items){counter(r).spareRows+=cut.h;counter(r).contested++}
          race(replacement,true)
          if(opt.again&&!finished)timer=setTimeout(seek,Math.max(1,opt.again.third))
          return
        }
        if(opt.again&&(launched||now()>lastChance)){error=err;if(!open)seek();return}
        if(error)return fail(err)
        error=err
        if(!launched){clearTimeout(timer);launch(true)}
      })
    }
    const run=opt.again&&singleStream!=null&&items.length===1&&!probe&&cfg.regionDepth===1&&!cfg.regionLead?items[0].r.run:null
    let none=0      // since when no machine is left that holds this picture's state
    const discardLost=()=>{
      const x=items[0],{c,r,s,v}=x
      // A worker lost the last copy of this exact world. Retire only
      // its incomplete picture. A later one still needs a clean key.
      if(run!=null&&c.tiles===r&&r.live&&!c.pause&&r.run===run&&
          v.frame===c.frame&&c.ack&&s.order===x&&s.waiting===1&&
          x.dispatchGeneration===r.renderGeneration&&
          r.parts.every(p=>!p.waiting||p.waiting===1&&p.order?.v===v)){
        r.gaveUp={run,frame:v.frame,t:v.t,generation:r.renderGeneration}
        forPilots(items,k=>{k.nobody=(k.nobody||0)+1;k.givenUp=(k.givenUp||0)+1})
        const lost=Error('No matching world after losing strip owner')
        lost.pictureState=true
        fail(lost);return true
      }
      return false
    }
    const launch=(urgent=false)=>{
      if(finished||launched)return
      const t=now()
      const emergency=t>=escalation
      const exhausted=budget.used>=opt.max||t>stop
      if(!urgent&&exhausted&&!emergency&&Number.isFinite(escalation)&&active()){
        timer=setTimeout(launch,Math.max(1,escalation-t))
        return
      }
      if(!active()||!urgent&&(t>lastChance||exhausted&&!emergency)){
        forPilots(items,k=>k.skipped++)
        if(opt.again)return later()
        if(urgent)fail(error)
        return
      }
      const p=!urgent&&!emergency?stripAt(t):null
      const eligible=p?n=>!helping(n,p,t):items[0]?.windowSpare
      // If the world changed, retain any outstanding original. Do not
      // let a faster but newer frame take the place of one of its strips.
      const node=delivering(p,t)?null:alternate(pool,home,opt,t,emergency||(urgent&&!open&&run!=null),tail,n=>matches(n)&&(!eligible||eligible(n)))
      const advance=!!(tail&&node&&!urgent&&!exhausted&&!emergency&&tail.early(node,t))
      if(!urgent&&!advance&&tail&&t<start+delay){
        timer=setTimeout(launch,Math.max(1,start+delay-t))
        return
      }
      if(!node){
        // The first machine is lost and no other one is at this picture's state: one that is only behind may still reach it, those past it never come back. After 250 ms the picture ends and the next one starts.
        if(urgent&&!open){
          if([...pool,...wide??[]].some(n=>n!==home&&!tried.has(n)&&!n.sock.destroyed&&matches(n)))none=0
          else if(t-(none||=t)>=250){
            if(discardLost())return
          }
        }
        if(t<lastChance&&active())timer=setTimeout(()=>launch(urgent),3)
        else if(opt.again){forPilots(items,k=>k.skipped++);later()}
        else if(urgent)fail(error)
        else forPilots(items,k=>k.skipped++)
        return
      }
      const latest=tail?.latest??budget.latest??0
      if(!urgent&&!advance&&!emergency&&opt.sibling&&latest){
        // All pilots entering deep clouds can slow down together. Finish
        // times from this very wave disambiguate that from a true outlier.
        // A spare must not take on a second expensive job immediately.
        const notBefore=start+Math.min(opt.ceiling,latest*opt.sibling+opt.slack)
        if(t<notBefore){
          timer=setTimeout(launch,Math.max(1,Math.min(notBefore,escalation)-t))
          return
        }
      }
      if(!urgent&&!advance&&opt.workload){
        const wait=workloadWait(items,pool,budget,opt,t,start,latest)
        if(wait>1&&t+wait<=lastChance){
          timer=setTimeout(launch,wait)
          return
        }
      }
      launched=true
      advanced=advance
      budget.used++
      if(advance)forPilots(items,k=>k.advanced=(k.advanced||0)+1)
      forPilots(items,k=>k.started++)
      if(emergency)forPilots(items,k=>k.emergency=(k.emergency||0)+1)
      for(const {r,cut} of items){
        counter(r).spareRows+=cut.h
        counter(r).contested++
      }
      race(node,true)
      if(opt.again&&!finished)timer=setTimeout(seek,Math.max(opt.again.third,lastChance-now()))
    }
    race(home,false)
    // When the world's other copies have advanced, retrying an old picture
    // cannot reconstruct it. Keep the last complete picture on screen.
    if(opt.again&&singleStream!=null&&items.length===1&&!probe&&cfg.regionDepth===1&&!cfg.regionLead){
      const x=items[0],{c,r,s,v}=x,run=r.run
      const watch=()=>{
        if(finished||!active()||r.run!==run||c.frame!==v.frame||!c.ack||s.order!==x||
            x.dispatchGeneration!==r.renderGeneration||s.waiting!==1)return
        const t=now()
        if(t>start+opt.again.until)return
        let last=start,out=0
        const came=[]
        for(const p of r.parts){
          if(p.waiting){
            if(p.waiting!==1||p.order?.v!==v)return
            out++
          }else{
            if(p.returnedAt>last)last=p.returnedAt
            if(p.order?.v===v&&p.returnedAt>start)came.push(p.returnedAt-start)
          }
        }
        // Silent: not one byte from the first owner for 1.2 s and for three
        // times what the middle strip of this very picture took. An owner held
        // by one long old piece answers sooner than a new picture would.
        came.sort((a,b)=>a-b)
        const usual=2*came.length>=r.count?came[came.length>>1]:Infinity
        const mute=homeOpen&&open===1&&home.shares&&
          t-Math.max(start,home.heard??0)>=Math.max(1200,3*usual,1.5*(home.partNow?.part?.longestHelp||0))
        const g=r.gaveUp,lost=g&&g.run===run&&g.frame===v.frame&&g.t===v.t&&g.generation===r.renderGeneration
        // A released picture is only touched for a silent owner.
        if(out<=2&&(lost||mute||(!x.shot?.released&&homeOpen&&open===1&&t-last>=ALONE))){
          const left=!lost&&(wide??pool).some(n=>!tried.has(n)&&!n.sock.destroyed&&matches(n))
          if(!lost){
            if(!alone){alone={last,seen:new Set()};forPilots(items,k=>k.alone=(k.alone||0)+1)}
            if(!left)why('World')
          }
          if(left){
            if(!asked){asked=true;alone.last=last;seek()}   // seek retains all existing proof and delivery guards
          }else if(lost||mute||t-last>=LOST){
            // A worker can own several cuts. Leave every cut on that
            // worker away from the stalled order, until it drains.
            const held={node:home,until:t+AWAY}
            for(const p of r.parts)if((p.handoff?.winner??p.node)===home)p.hung=held
            s.hung=held
            r.gaveUp={run,frame:v.frame,t:v.t,generation:r.renderGeneration}
            forPilots(items,k=>{k.givenUp=(k.givenUp||0)+1;if(mute)k.mute=(k.mute||0)+1})
            const err=Error('No matching world for the remaining strips')
            err.pictureState=true
            return fail(err)
          }
        }
        if(!finished)alarm=setTimeout(check,25)
      }
      const check=()=>{try{watch()}catch(err){fail(err)}}
      alarm=setTimeout(check,ALONE)
    }
    if(probe){
      launched=true
      forPilots(items,k=>{k.started++;k.probes=(k.probes||0)+1})
      for(const {r,cut} of items){counter(r).spareRows+=cut.h;counter(r).contested++}
      race(probe.node,true)
      if(opt.again&&!finished)timer=setTimeout(seek,Math.max(opt.again.third,lastChance-now()))
    }else timer=setTimeout(launch,Math.max(1,start+(tail?clip(tail.at,opt.after,delay):delay)-now()))
  })
}
