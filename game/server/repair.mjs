/**
 * Optional, bounded, independent transport for slow compressed bands.
 * The normal path never waits for a peer or a client report. Store each
 * already-serialized packet briefly, then replay unchanged bytes over the
 * auxiliary transport if the browser confirms a hole in a reference chain.
 * Neither pixels nor codec state are joined at the gateway.
 */
import {performance} from 'node:perf_hooks'
const now=()=>performance.now()
const clip=(n,a,b)=>Math.max(a,Math.min(b,n))
const fresh=(_,index)=>({last:0,ack:0,queue:[],lost:0,index,path:index})

// Estimate the propagation floor and ordinary variation from individual
// packet write → browser receipt report. Both endpoints of this duration
// use the gateway clock. Worker runtime is deliberately outside it.
export function linkGate({grace,hold}){
  let base=null,noise=0,accepted=0,copies=0,success=.25,n=0
  const data={grace,hold,mode:'warm',useful:0,rtt:0}
  const observe=ms=>{
    if(!Number.isFinite(ms)||ms<0||ms>2000)return
    base=base===null?ms:Math.min(ms,base+.045)
    noise+=.055*(clip(ms-base,0,45)-noise)
    n++
  }
  const feedback=(good,total)=>{
    if(!Number.isSafeInteger(good)||!Number.isSafeInteger(total)||
      total<copies||good<accepted||good>total||good-accepted>total-copies)return false
    if(total!==copies){
      const m=total-copies
      success+=Math.min(.9,1-Math.exp(-m/14))*((good-accepted)/m-success)
      accepted=good;copies=total;data.useful=accepted
    }
    return true
  }
  const read=(pilot,t)=>{
    if(n<36)return data
    const client=t-pilot.statsAt<3200?pilot.client:null
    const skew=client?.link95??null
    const clean=noise<11&&(skew==null||skew<13)
    const waste=copies>=12&&success<.12
    const slow=copies>=4&&success>.40
    const busy=(client?.codec95||0)>22||noise>28
    const delay=slow?-6:waste?15:clean?9:busy?8:0
    data.mode=slow?'recovering':waste?'backoff':clean?'clear':busy?'busy':'normal'
    data.grace=clip(grace+delay,10,75)
    data.hold=Math.round(Math.min(hold,slow?hold:waste?6:clean?24:base*.95+15))
    data.rtt=Math.round(base)
    return data
  }
  return {observe,feedback,read}
}

// A hole in one path benefits from a copy. Multiple congested paths usually
// share the bottleneck, so every duplicate steals capacity from new cameras.
// Compare sibling receipt times against an empty-link floor in gateway time.
// Never infer congestion from a long render, which precedes the write.
export function drainGate(count,clock=now,limit=2){
  const delayed=new Float64Array(count).fill(-Infinity)
  let base=null,readings=0,until=-Infinity,drains=0,peak=0,noted=-Infinity
  const observe=(i,ms,t)=>{
    if(!Number.isFinite(ms)||ms<0||ms>2500)return
    base=base===null?ms:Math.min(ms,base+.008)
    if(++readings>=count*6&&ms-base>Math.max(42,.65*base))delayed[i]=t
  }
  const inspect=(parts,t)=>{
    if(readings<count*6)return
    const threshold=Math.max(42,.65*base)
    let late=0,seen=0,max=0
    for(let i=0;i<parts.length;i++){
      const e=parts[i].queue[0]
      const excess=e?t-e.time-base:0
      max=Math.max(max,excess)
      if(excess>threshold)late++
      if(t-delayed[i]<130||excess>threshold)seen++
    }
    // Two pending siblings, or independent late acknowledgements in quick
    // succession. A lone silent socket remains eligible for instant rescue.
    if(seen<2||!late&&t-noted<140)return
    if(t>=until)drains++
    if(late)peak=Math.round(Math.max(peak,max))
    noted=t
    until=t+(late>1?850:520)
  }
  return {observe,inspect,resume:()=>until,
    blocked:()=>clock()<until,
    allowance:()=>clock()<until?limit:clock()<until+340?3:Infinity,
    status:()=>({drains,peak,draining:clock()<until})}
}

// Route only when a pilot experiences real delivery pressure. Normal
// propagation creates unconfirmed bytes even on a completely healthy link.
// Exclude worker time, and require either delayed receipts on two physical
// paths or repeated skew in the browser's measurements. A short hold keeps
// the gate from switching on every packet.
export function steeringGate(count,settings={},record={}){
  const tolerance=clip(settings.tolerance??19,8,90)
  const hold=clip(settings.hysteresis??1650,120,8000)
  const last=new Float64Array(count).fill(-Infinity)
  let floor=Infinity,n=0,until=-Infinity,first=-Infinity,lastReport=-Infinity,priorSkew=false
  record.gate={checks:0,routing:0,episodes:0,active:false}
  const out=record.gate
  function enter(t){
    if(t>=until)out.episodes++
    until=t+hold
  }
  function observe(i,ms,t){
    if(i<0||i>=count||!Number.isFinite(ms)||ms<0||ms>2500)return
    floor=Math.min(floor+.018,ms)
    const limit=Math.max(tolerance,Math.min(42,.32*floor))
    if(++n<count*5||ms-floor<limit)return
    last[i]=t
    // A single late report can cover all channels. Confirm trouble with a
    // second spaced observation, even if the first affected several bands.
    for(let j=0;j<count;j++){
      if(j===i||t-last[j]>165)continue
      if(t-first>240)first=t
      else if(t-first>=18)enter(t)
      break
    }
  }
  function active(pilot,t){
    if(pilot.statsAt>lastReport&&t-pilot.statsAt<2400){
      const spread=pilot.client?.link95??0
      if(spread>=4*tolerance||priorSkew&&pilot.statsAt-lastReport<1850&&spread>=1.35*tolerance)enter(t)
      priorSkew=spread>=1.35*tolerance
      lastReport=pilot.statsAt
    }
    out.checks++
    out.active=t<until
    if(out.active)out.routing++
    return out.active
  }
  return {observe,active}
}

// Choose a transport for a *complete* encoded band. The number of bytes
// sent but unconfirmed on each path is visible past the HTTPS proxy. In
// contrast, WebSocket.bufferedAmount only covers the gateway's local queue.
// The spare remains reserved for exact packet repair. Logical AVC channels
// and all worker ownership stay fixed across these routing decisions.
export function bandRouter(parts,settings,record){
  const links=parts.map(()=>({pending:0,tag:-1,uses:0}))
  const minimum=clip(settings.minimum??8192,0,500000)
  const margin=clip(settings.margin??12288,0,500000)
  const overlap=clip(settings.overlap??.65,0,5)
  const select=(index,id,bytes)=>{
    if(bytes<minimum)return index
    const cost=i=>{
      const state=links[i],socket=parts[i].socket
      if(socket.readyState!==1||socket.bufferedAmount>450000)return Infinity
      const reuse=state.tag===id?state.uses:0
      if(reuse>=2)return Infinity
      return Math.max(state.pending,socket.bufferedAmount)+overlap*reuse*bytes
    }
    let best=index,score=cost(index)
    const threshold=score-Math.max(margin,.12*bytes)
    for(let i=0;i<links.length;i++){
      const value=cost(i)
      if(value<score&&value<threshold){score=value;best=i}
    }
    return best
  }
  const add=({route,wire,id})=>{
    const state=links[route]
    state.pending+=wire.length
    state.uses=state.tag===id?state.uses+1:1
    state.tag=id
    record.peakPath=Math.max(record.peakPath||0,state.pending)
  }
  const remove=({route,wire})=>{links[route].pending-=wire.length}
  return {select,add,remove}
}

// Several logical AVC tracks may share a single reliable socket. Keep
// their in-flight bytes together. A sibling that has already acknowledged
// a later write provides evidence of skew on the gateway's own clock.
// The receipt time itself includes propagation and receiver batching.
export function receiptRouter(r,settings,record,clock=now){
  const count=r.links.length
  const margin=clip(settings.tolerance??26,12,100)
  const perCamera=Math.max(1,Math.ceil(r.count/count/2))
  const lanes=r.links.map((link,index)=>({link,index,entries:new Set(),bytes:0,repairBytes:0,stamp:-Infinity,
    frame:-1,moved:0,late:-Infinity,confirmed:-Infinity}))
  let latest=-Infinity
  const first=lane=>lane.entries.values().next().value?.time??Infinity
  const balance=settings.balance===true&&settings.grouped===true
  let base=Infinity,until=-Infinity,direct=0,candidate=-Infinity
  // An isolated gap still gets ordinary immediate repair. With most of
  // the primary sockets late, all of them may have an older unconfirmed
  // write, leaving no clean sibling for the usual overtaking rule.
  function observe(lane,entry,t){
    const sample=t-entry.time
    if(sample<0||sample>5000)return
    lane.confirmed=t
    base=Math.min(base+.012,sample)
    if(++direct<count*5)return
    // On long paths the propagation time itself can move by most of a
    // round trip. One delayed cumulative report can cover every socket.
    // Require corroboration over time before treating it as congestion.
    const limit=base+Math.max(42,.55*base,Math.min(110,1.3*base))
    if(sample<limit)return
    lane.late=t
    let active=0
    for(const v of lanes)if(t-v.late<160||t-first(v)>limit)active++
    if(active<Math.max(3,Math.ceil(.75*count)))return
    if(t-candidate>310)candidate=t
    else if(t-candidate>=18)until=t+270
  }
  // Use the gateway's receipt ledger, which includes queued data behind
  // the proxy. Move only whole packets. The existing per-camera transfer
  // limit, ordered predecessor check and memory limits remain in force.
  function assign(home,index,id,bytes){
    const load=lane=>{
      const ws=lane.link.socket
      return ws?.readyState===1&&ws.bufferedAmount<=450000?
        Math.max(lane.bytes+lane.repairBytes,ws.bufferedAmount):Infinity
    }
    let best=index,cost=load(home)-Math.max(1024,bytes*.045)
    for(const lane of lanes){
      if(lane===home||lane.link.socket===home.link.socket||
          lane.frame===id&&lane.moved>=perCamera)continue
      const value=load(lane)
      if(value<cost){best=lane.index;cost=value}
    }
    record.pressureChecks=(record.pressureChecks||0)+1
    if(best!==index)record.balanced=(record.balanced||0)+1
    return best
  }
  // A shared queue is still progressing while direct receipts arrive.
  // Recheck on each report. A newly silent path gets an earlier retry
  // once its siblings have overtaken it. Never extend the same group's
  // deadline indefinitely, even under sustained congestion.
  function defer(group,start,t){
    if(t>=until)return 0
    const end=Math.min(start+1250,until)
    if(latest<start+Math.min(base,24))return end
    const at=Math.max(start,...group.map(e=>lanes[e.route%count].confirmed))
    return Math.min(end,at+clip(.7*(t-latest),110,450))
  }
  const add=entry=>{
    const lane=lanes[entry.route%count]
    lane.bytes+=entry.wire.length
    lane.entries.add(entry)
    if(entry.route!==entry.logical){
      lane.moved=entry.id===lane.frame?lane.moved+1:1
      lane.frame=entry.id
    }
    record.peakPath=Math.max(record.peakPath||0,lane.bytes+lane.repairBytes)
  }
  const remove=(entry,lost)=>{
    const lane=lanes[entry.route%count]
    if(!lane.entries.delete(entry))return
    lane.bytes-=entry.wire.length
    if(entry.peer!=null)lanes[entry.peer].repairBytes-=entry.wire.length
    // Eviction and successful duplicate delivery do not prove that the
    // original transport has resumed.
    if(lost||entry.sent)return
    lane.stamp=Math.max(lane.stamp,entry.time)
    latest=Math.max(latest,lane.stamp)
    if(balance)observe(lane,entry,clock())
  }
  const select=(index,id,bytes)=>{
    const home=lanes[index%count],start=first(home)
    if(balance&&!r.shelter&&bytes&&clock()<until)return assign(home,index,id,bytes)
    if(r.shelter||!bytes||latest-start<margin||clock()-latest>350)return index
    let best=index,score=Infinity
    for(const lane of lanes){
      const ws=lane.link.socket
      if(lane===home||ws===home.link.socket||ws?.readyState!==1||ws.bufferedAmount>450000||
         lane.stamp-start<margin||latest-first(lane)>=margin)continue
      const moves=lane.frame===id?lane.moved:0
      if(moves>=perCamera)continue
      const cost=Math.max(lane.bytes+lane.repairBytes,ws.bufferedAmount)+moves*bytes
      if(cost<score){score=cost;best=lane.index}
    }
    return best
  }
  // A later confirmed direct write identifies a sibling that was making
  // progress even when the spare and the primary share a blocked path.
  // Charge the copy there until the original entry is retired. A repaired
  // receipt never updates that sibling's direct delivery watermark.
  const backup=(group,bytes,burst,t)=>{
    const start=Math.min(...group.map(e=>e.time))
    if(latest-start<4||t-latest>350)return
    let best,score=Infinity
    for(const lane of lanes){
      const ws=lane.link.socket
      if(ws?.readyState!==1||lane.stamp-start<4||latest-first(lane)>=margin||
        group.some(e=>lanes[e.route%count].link.socket===ws))continue
      const cost=Math.max(lane.bytes+lane.repairBytes,ws.bufferedAmount)
      if(cost+bytes>burst||cost>=score)continue
      best=lane;score=cost
    }
    return best
  }
  // Charge only the part of the unconfirmed direct and repair volume
  // shared by several live paths. A single silent path can need a copy
  // while all the others still have room for another picture.
  function byteCeiling(cfg){
    if(settings.flight!==true||!balance||!cfg?.feedback?.mediaBudget||
        !r.live||r.ports||r.banks||r.refresh||r.shelter)return Infinity
    const t=clock(),p=r.pulse,b=p?.budget
    if(b?.cfg!==cfg||!Number.isFinite(base))return Infinity
    const active=b.until>t&&p.lag>=60&&b.byteCost>0&&b.period>0&&t-b.sample<=1500
    const burst=p.acks>=6&&Number.isSafeInteger(settings.flightBurst)&&settings.flightBurst>0?
      clip(settings.flightBurst,128000,1000000):0
    if(!active&&!burst)return Infinity
    let busy=0,late=0,total=0,largest=0,last=-Infinity,newest=-Infinity
    for(const lane of lanes){
      if(lane.bytes>0){
        const at=first(lane),age=t-at
        if(age>base+Math.max(44,base)&&age<1200)late++
        busy++
        newest=Math.max(newest,at)
      }
      const bytes=lane.bytes+lane.repairBytes
      largest=Math.max(largest,bytes)
      total+=bytes
      last=Math.max(last,lane.confirmed)
    }
    // Require recent evidence of delivery. Do not extend the ordinary
    // timeout when a path disappears or the browser stops reporting.
    if(busy<Math.ceil(.67*count)||t-last>250||t-newest>1200)return Infinity
    const common=(total-largest)*count/(count-1)
    // A key burst can fill the link before the first slow picture
    // returns. Require several independently delayed primary queues.
    if(burst&&late>=Math.ceil(.67*count)&&common>burst)return 1
    if(!active)return Infinity
    const elapsed=clip(t-last,0,b.period)
    const debt=common*b.byteCost-elapsed
    const lead=clip((p.cpu??16)*1.15,12,220)
    const target=.8*base+Math.max(55,lead,b.period)
    if(debt>1.6*target)return 1
    return debt>target?2:Infinity
  }
  // A camera can finish before the preceding one has even completed
  // a round trip. A brief lag on this path still needs its usual window.
  // Keep the byte and drain ceilings in force during real congestion.
  function allowOverlap(cfg){
    if(!cfg?.feedback?.mediaBudget||!r.live||r.banks||r.ports||r.shelter||
        !(base>48)||!Number.isFinite(base))return false
    const p=r.pulse,b=p?.budget
    return b?.cfg===cfg&&b.until>clock()&&p.base>62&&p.cpu<base&&p.lag<Math.min(85,.7*base)
  }
  return {select,add,remove,backup,defer,byteCeiling,allowOverlap}
}

export function makeRepair(c,r,policy,clock=now){
  if(!policy||typeof policy!=='object')return null
  const opt={
    grace:clip(policy.grace??17,2,500),hold:clip(policy.hold??140,0,1800),
    capacity:clip(policy.capacity??8,1,16),bytes:clip(policy.bytes??2e6,10000,8e6),
    burst:clip(policy.burst??450000,1000,1e6),max:clip(policy.max??1,1,r.count),
    rate:clip(policy.rate??.35,.01,1),reports:clip(policy.reports??8,4,50),
    migrate:policy.migrate===true,confirm:clip(policy.confirm??1,1,r.count-1)
  }
  const gate=policy.adaptive===true?linkGate(opt):null
  const drain=policy.drain===true?drainGate(r.count,clock,policy.drainCap===3?3:2):null
  const record={alarms:0,copies:0,bytes:0,original:0,lost:0,reports:0,busy:0,swaps:0,moved:0,restores:0}
  const parts=r.parts.map(fresh)
  const bySocket=policy.steer?.bySocket===true
  const steer=bySocket&&(!r.socketRouting||r.ports||r.banks&&!r.windowRepair||!r.links||
    r.links.length<3||r.links.length>=r.count)?null:policy.steer
  const grouped=bySocket&&steer?.grouped===true
  const quietMs=grouped&&Number.isFinite(steer.quietMs)?clip(steer.quietMs,0,180):0
  let floor=Infinity,quietUntil=-Infinity
  let router=null,steering=null
  let latest=0,used=0,seen=0,timer=0,deadline=Infinity,open=null,spare=-1,nextSwap=0
  let tokens=opt.burst
  const side={repair:true,index:-1,socket:null,pong:0,record,announce:{every:opt.reports},
    output,receive,close,path:index=>socketFor(parts[index].path),
    online:()=>side.socket===open&&open?.readyState===1}
  side.attach=(socket,ordered=false)=>{
    open=side.socket=socket
    if(relief||side.announce.bridge||r.windowRepair)side.ordered=ordered
    if(ordered&&side.announce.ordered&&steer&&!opt.migrate){
      router=bySocket?receiptRouter(r,steer,record,clock):bandRouter(r.parts,steer,record)
      if(!bySocket&&steer.adaptive===true)steering=steeringGate(r.count,steer,record)
      record.steer=true
    }
  }
  if(steer&&!opt.migrate)side.announce.ordered=true
  if(policy.bridge===true&&!opt.migrate&&(r.links||r.parts).length>1){
    Object.assign(side.announce,{bridge:true,ordered:true})
    // Legacy clients neither advertise the capability nor receive a swap.
    // Send only previously encoded, unacknowledged packets actually put on
    // this physical connection. No successor can overtake its predecessor
    // on the primed primary link. An incomplete cache requires a clean IDR.
    side.bridgePrefix=path=>{
      const n=(r.links||r.parts).length
      if(!valid()||!side.ordered||c.socket.readyState!==1||path<1||path>=n||
         (record.bridges||0)>=4||parts.some(p=>!p.ack||p.lost>p.ack||p.unguarded>p.ack))return false
      const packets=[]
      let bytes=c.socket.bufferedAmount
      for(const p of parts)for(const e of p.queue){
        if(e.route%n!==path)continue
        if((bytes+=e.wire.length)>Math.min(opt.burst,450000))return false
        packets.push(e)
      }
      if(bytes>Math.min(opt.burst,450000))return false
      try{
        for(const e of packets){
          c.socket.send(e.wire,{binary:true,compress:false})
          e.sent=true
          if(relief)e.bridged=true
          record.bridgePackets=(record.bridgePackets||0)+1
          record.bridgeBytes=(record.bridgeBytes||0)+e.wire.length
        }
      }catch{return false}
      record.bridges=(record.bridges||0)+1
      return true
    }
  }
  if(policy.refresh===true&&!opt.migrate&&!r.ports)
    Object.assign(side.announce,{refresh:true,ordered:true})
  if(gate)side.announce.feedback=true
  if(policy.coalesce===true)side.announce.coalesce=true
  if(policy.rearm===true)Object.assign(side.announce,{rearm:true,serial:0})
  if(drain)side.allowance=()=>side.online()?drain.allowance():Infinity
  if(grouped&&steer.balance===true&&steer.flight===true){
    side.byteCeiling=cfg=>valid()&&!c.needIDR&&!c.resetLane?
      router?.byteCeiling?.(cfg)??Infinity:Infinity
    if(steer.longCredit===true)side.allowOverlap=cfg=>valid()&&router?.allowOverlap?.(cfg)
  }
  // An individual wire can remain blocked after its healthy peers have
  // filled all camera credits. A 12% repair budget cannot keep resending
  // one of six equally busy regions indefinitely. Move just that chain
  // to the existing auxiliary route. Preserve its encoded predecessors.
  const relief=policy.relief&&!opt.migrate&&!steer&&!r.ports&&
    parts.length>1&&(r.links||r.parts).length===parts.length
  if(relief)Object.assign(side.announce,{ordered:true,relief:true})
  const reserveLimit=Math.min(450000,opt.burst)
  let reserve=reserveLimit,lease=null,trial=null,serial=0,willing=false,baseline=Infinity,retryAfter=0
  const verifyRoute=policy.relief?.prove!==false
  function moveChain(p,path,t){
    const channel=socketFor(path)
    if(!valid()||!channel||channel.readyState!==1||p.lost>p.ack||p.unguarded>p.ack)return false
    const toSide=path<0
    // A previous successful replay is already ordered on the auxiliary.
    // On return retain a complete prefix on the original connection.
    const wire=p.queue.filter(e=>toSide?(!e.sent||e.bridged):e.route!==path)
    const n=wire.reduce((sum,e)=>sum+e.wire.length,0)
    if(n>reserve||channel.bufferedAmount+n>reserveLimit)return false
    try{
      for(const entry of wire){
        channel.send(entry.wire,{binary:true,compress:false})
        reserve-=entry.wire.length
        record.copies++
        record.bytes+=entry.wire.length
        record.prefix=(record.prefix||0)+entry.wire.length
      }
    }catch{close();return false}
    for(const entry of p.queue){
      entry.sent=false
      entry.route=path
      delete entry.due
    }
    p.path=path
    p.until=0
    if(toSide){
      lease={p,at:t,next:t+560,good:0,last:0,stamp:0}
      record.detours=(record.detours||0)+1
      record.peakPrefix=Math.max(record.peakPrefix||0,n)
    }else{
      lease=null
      retryAfter=t+190
      record.rejoins=(record.rejoins||0)+1
    }
    return true
  }
  function probeReply(message,t){
    if(!relief||!side.online())return false
    if(message?.ready===1){
      willing=!!side.ordered
      return true
    }
    const a=message?.route
    if(!Array.isArray(a)||a.length!==3||!a.every(Number.isSafeInteger))return false
    if(trial&&a[0]===r.run&&a[1]===trial.p.index&&a[2]===trial.id){
      trial=null
      retryAfter=t+95
      record.cleared=(record.cleared||0)+1
      return true
    }
    if(!lease||a[0]!==r.run||a[1]!==lease.p.index||!a[2]||a[2]!==lease.last)return true
    lease.last=0
    const ms=t-lease.stamp
    lease.good=ms>=0&&ms<=Math.min(290,Math.max(100,baseline+58))?lease.good+1:0
    if(!r.shelter&&lease.good>=2&&t-lease.at>800)moveChain(lease.p,lease.p.index,t)
    return true
  }
  function seekRelief(t){
    if(!relief||!willing||!valid()||r.shelter)return
    const floor=Math.min(220,baseline)
    if(lease){
      const p=lease.p,e=p.queue[0]
      // If the auxiliary itself stalls, transfer the complete prefix back,
      // without waiting for the ordinary hold-down period.
      if(e&&e.id<=latest&&t-e.time>floor+360&&moveChain(p,p.index,t))return
      if(!lease)return
      if(t>=lease.next){
        const home=r.parts[p.index].socket
        if(lease.last)lease.good=0
        if(home?.readyState===1&&home.bufferedAmount<16384){
          const seq=++serial
          try{
            home.send(JSON.stringify({checkLane:[r.run,p.index,seq]}))
            lease.last=seq
            lease.stamp=t
            record.probes=(record.probes||0)+1
          }catch{lease.last=0}
        }
        lease.next=t+(t-lease.at<6000?330:1250)
      }
      arm(lease.next)
      return
    }
    if(trial){
      if(t<trial.until){arm(trial.until);return}
      const {p,frame}=trial
      trial=null
      // An acknowledgement may have come through the repair stream. The
      // independent marker would have followed a healthy direct payload.
      // Other lanes must still be receiving their own successors.
      if(p.last>frame&&p.path===p.index&&parts.every(q=>q===p||q.ack>=frame)&&moveChain(p,-1,t)){
        arm(lease.next)
        return
      }
      retryAfter=t+140
    }
    if(t<retryAfter){arm(retryAfter);return}
    const prefer=typeof policy.relief==='object'?policy.relief:{}
    const threshold=floor+clip(prefer.grace??(verifyRoute?64:84),32,220)
    for(const p of parts){
      const e=p.queue[0]
      if(!p.ack||!e||p.lost>p.ack||p.unguarded>p.ack||e.id>=latest)continue
      if(parts.filter(q=>q.ack>=e.id).length<parts.length-1)continue
      if(t<e.time+threshold){arm(e.time+threshold);continue}
      if(verifyRoute){
        const home=r.parts[p.index].socket
        if(home?.readyState!==1||home.bufferedAmount>reserveLimit)continue
        const id=++serial
        try{
          home.send(JSON.stringify({checkLane:[r.run,p.index,id]}))
          trial={p,id,frame:e.id,until:t+floor+clip(prefer.proofMs??112,65,260)}
          record.tests=(record.tests||0)+1
          arm(trial.until)
          return
        }catch{continue}
      }
      if(moveChain(p,-1,t)){arm(lease.next);return}
    }
  }
  function socketFor(path){return path<0?open:r.parts[path].socket}
  function close(){
    willing=false;lease=null;trial=null
    clearTimeout(timer)
    timer=0;deadline=Infinity;open=null;used=0
    for(const p of parts){
      // The spare can disappear without retiring any direct connection.
      // Replay every still-unconfirmed reference in order on its home path.
      // An evicted reference requires the next encoder output to be an IDR.
      if((p.path!==p.index||router&&(p.lost>p.ack||p.queue.some(e=>e.route!==p.index)))&&r.live&&c.tiles===r){
        const home=r.parts[p.index]
        if(p.lost>p.ack||home.socket.readyState!==1){
          home.reset=true
          if(r.windowRepair)side.restart=true
        }
        else{
          try{for(const e of p.queue)home.socket.send(e.wire,{binary:true,compress:false})}
          catch{home.reset=true;if(r.windowRepair)side.restart=true}
        }
        p.path=p.index
        record.restores++
      }
      if(relief||side.announce.bridge)p.unguarded=p.last
      p.queue.length=0
      p.until=0
    }
    router=steering=null
  }
  function valid(){
    return c.tiles===r&&r.live&&!c.pause&&side.online()&&(!r.windowRepair||side.ordered===true)
  }
  function replay(e,output=open,peer=null){
    if(e.sent||!valid())return false
    if(output.bufferedAmount>opt.burst||e.wire.length>tokens){record.busy++;return false}
    try{output.send(e.wire,{binary:true,compress:false})}
    catch{
      if(peer)return valid()&&open.bufferedAmount+e.wire.length<=opt.burst&&replay(e)
      close();return false
    }
    tokens-=e.wire.length
    e.sent=true
    record.copies++
    record.bytes+=e.wire.length
    if(peer){
      peer.repairBytes+=e.wire.length
      e.peer=peer.index
      record.peerCopies=(record.peerCopies||0)+1
      record.peakPath=Math.max(record.peakPath||0,peer.bytes+peer.repairBytes)
    }
    return true
  }
  function migrate(p,t){
    if(t<nextSwap)return
    const channel=socketFor(spare)
    if(!channel||channel.readyState!==1)return
    const bytes=p.queue.reduce((sum,e)=>sum+e.wire.length,0)
    if(bytes>tokens||channel.bufferedAmount+bytes>opt.burst){record.busy++;return}
    // Keep exactly one path per logical band. On a handoff, first replay
    // its unconfirmed prefix on an idle path. This makes the next delta a
    // valid successor even if the old transport never drains. A single
    // WebSocket preserves the order of the prefix and all following deltas.
    for(const e of p.queue){
      e.sent=false
      if(!replay(e,channel))return
    }
    const old=p.path
    p.path=spare
    spare=old
    nextSwap=t+opt.hold
    record.alarms++;record.swaps++
  }
  function discard(part,lost){
    const first=part.queue.shift()
    router?.remove(first,lost)
    used-=first.wire.length
    if(lost){part.lost=first.id;record.lost++}
  }
  function output(socket,index,header){
    const p=parts[index],id=header.frame
    if(!valid()){
      // The WebSocket may be CLOSING before its close event. Restore the
      // unresolved prefix before a new home-path delta can pass it. Keep
      // linking successors until a fresh IDR if the cache had evicted data.
      if(open&&open.readyState!==1&&(router||opt.migrate||relief))close()
      if(r.live){
        // The spare can finish its first handshake after a direct IDR.
        // A copy racing ahead of that IDR still depends on the direct chain.
        // Keep the true direct predecessor while the optional path is gone.
        // On its return the first new P-frame may depend on that predecessor.
        if(r.shelter||record.steer&&!header.key)header.shard.prev=p.last
        if(relief||side.announce.bridge)p.unguarded=id
        p.last=id
      }
      return socket
    }
    header.shard.prev=p.last
    const choose=router&&p.last&&(!bySocket||p.lost<=p.ack&&p.queue.length<Math.min(4,opt.capacity-1))&&
      (!steering||steering.active(c,clock()))
    const route=choose?router.select(index,id,header.strips?.[0]?.n||0):p.path
    if(opt.migrate||route!==index)header.shard.tx=route
    if(route>=0&&r.shelter&&r.parts[route].socket===c.socket)header.shard.tx=0
    if(route!==index)record.moved++
    if(!index)header.repair={...record,...(gate?gate.read(c,clock()):null),...drain?.status()}
    p.last=id
    return {send(wire,settings){
      // The unmodified direct path goes first, including its normal credit
      // accounting in main.send(). Only the winning transport is decoded.
      const channel=route===index?socket:socketFor(route)
      channel.send(wire,settings)
      const time=clock(),e={id,time,wire,sent:false,key:header.key,route}
      if(bySocket)e.logical=index
      p.queue.push(e)
      router?.add(e)
      record.original+=wire.length
      if(relief)reserve=Math.min(reserveLimit,reserve+wire.length*.015)
      tokens=Math.min(opt.burst,tokens+wire.length*opt.rate)
      used+=wire.length
      while(p.queue.length>opt.capacity)discard(p,true)
      while(used>opt.bytes){
        const oldest=parts.filter(s=>s.queue.length).sort((a,b)=>a.queue[0].time-b.queue[0].time)[0]
        if(!oldest)break
        discard(oldest,true)
      }
      if(grouped&&router&&latest&&parts.every(x=>x.last>=id))arm(time+1)
      if(!opt.migrate&&!drain?.blocked()&&p.until>time&&p.lost<=p.ack&&p.queue.at(-1)===e&&
          (!p.queue.at(-2)||p.queue.at(-2).sent))replay(e)
    }}
  }
  function arm(time){
    if(time>=deadline)return
    clearTimeout(timer)
    deadline=time
    timer=setTimeout(()=>{timer=0;deadline=Infinity;check()},Math.max(1,time-clock()))
    timer.unref?.()
  }
  // Recover the missing references for a delayed group of cuts together.
  // Every copy preserves its original encoded bytes and logical predecessor.
  function recoverCamera(t,activePolicy){
    if(r.shelter||!Number.isFinite(floor))return
    // On short paths an extra delivery and its confirmation can fit in 100 ms.
    // Keep an ordered prefix on the spare and let unrelated CPU tasks run.
    // With a longer round trip, demand a complete credit-sized opportunity.
    const early=2*floor+activePolicy.grace<=100
    const unresolved=parts.map(p=>early?p.queue.find(e=>!e.sent):p.queue[0])
    let id=Infinity
    for(const e of unresolved)if(e)id=Math.min(id,e.id)
    if(id>latest||parts.filter(p=>p.ack>=id).length<opt.confirm)return
    const groups=new Map()
    for(const p of parts){
      if(p.ack>=id)continue
      if(p.lost>p.ack)return
      const e=unresolved[p.index]
      if(!e||e.id!==id){
        if(early)continue
        return
      }
      if(e.sent)continue
      const k=early?e.route%r.links.length:0
      if(!groups.has(k))groups.set(k,[])
      groups.get(k).push(e)
    }
    const due=[]
    let bytes=0
    for(const group of groups.values()){
      const start=(early?Math.min:Math.max)(...group.map(e=>e.time))
      // A newer confirmed write can overtake an earlier packet on a
      // delayed sibling socket. Without that evidence the links may be
      // serializing together. Keep the token budget for a longer hold.
      // Every new receipt rechecks the deadline immediately.
      // On a slow client a whole burst of acknowledgements may wait
      // behind one task. The optional minimum only affects that case
      // until a newer write is confirmed, even if a timer is armed.
      const base=floor+activePolicy.grace
      const normal=start+(seen<start+4?Math.max(t<quietUntil?quietMs:0,base+Math.min(90,2*floor)):base)
      const deadline=Math.max(normal,router.defer(group,start,t))
      if(t<deadline){arm(deadline);continue}
      due.push(...group)
      for(const e of group)bytes+=e.wire.length
    }
    if(!due.length||due.length>Math.min(opt.max,parts.length-opt.confirm))return
    // A round-robin assignment can put one more logical cut on each
    // of the first physical links. Allow half of the links to recover
    // together, bounded by the largest such balanced assignment.
    if(due.length>parts.length/2){
      const links=r.links.length,half=Math.floor(links/2)
      const largest=Math.floor(parts.length/links)*half+Math.min(parts.length%links,half)
      if(due.length>largest||new Set(due.map(e=>e.route%links)).size>half)return
    }
    // Keep an already copied prefix on the ordered spare. For a short
    // round trip, leave direct links available for newer pictures once
    // the next camera starts arriving. Each missing packet gets one copy.
    const peer=steer.peer===true&&(!early||parts.every(p=>p.last<=id))&&
      due.every(e=>parts[e.logical].queue[0]===e)&&router.backup(due,bytes,opt.burst,t)
    if(bytes>tokens||(!peer&&open.bufferedAmount+bytes>opt.burst)){record.busy++;return}
    record.alarms++
    for(const e of due)if(!replay(e,peer?peer.link.socket:open,peer))return
    if(early)arm(t+1)
  }
  function check(){
    if(!valid())return
    const t=clock()
    if(drain?.blocked()){
      for(const p of parts)p.until=0
      // Credits can be full when the last receipt arrives. Keep the chance
      // to repair a truly stalled path once the common queue has drained.
      if(parts.some(p=>p.queue.length))arm(drain.resume())
      return
    }
    if(relief)seekRelief(t)
    const activePolicy=gate?gate.read(c,t):opt
    if(grouped&&router)return recoverCamera(t,activePolicy)
    let active=parts.filter(p=>p.until>t).length
    for(const p of parts){
      if(relief&&p.path===-1)continue
      const e=opt.migrate?p.queue[0]:p.queue.find(x=>!x.sent)
      if(!e||p.lost>p.ack||e.id>latest)continue
      if(opt.confirm>1&&parts.filter(x=>x.ack>=e.id).length<opt.confirm)continue
      // A report for a later camera is evidence from the same clock
      // domain. Only charge lead time that another path demonstrably had.
      // For a full credit queue the last report can be the last packet.
      const lead=Math.max(0,seen-e.time)
      const floor=gate?e.time+activePolicy.rtt+Math.min(16,activePolicy.grace*.42):0
      e.due=Math.min(e.due??Infinity,Math.max(floor,t+Math.max(0,activePolicy.grace-lead)))
      if(t<e.due){arm(e.due);continue}
      if(opt.migrate){
        if(t<nextSwap)arm(nextSwap)
        else migrate(p,t)
        continue
      }
      if(!(p.until>t)){
        if(active>=opt.max)continue
        active++
        record.alarms++
      }
      p.until=t+activePolicy.hold
      for(const q of p.queue)if(!q.sent&&!replay(q))break
    }
  }
  let epoch=0,requests=0
  function receive(data,binary){
    const t=clock()
    if(t-epoch>=1000){epoch=t;requests=0}
    // A JSON list can have a ten-digit frame number for every logical
    // region plus two counters, even with one physical connection.
    const bytes=Math.max(160,11*(Math.min(64,parts.length)+2)+1)
    if(binary||data.length>bytes||++requests>260)return false
    let progress
    try{progress=JSON.parse(data)}catch{return false}
    if(!Array.isArray(progress))return relief?probeReply(progress,t):false
    if(gate&&progress.length===parts.length+2){
      if(!gate.feedback(progress[parts.length],progress[parts.length+1]))return false
      progress.length=parts.length
    }
    if(progress.length!==parts.length)return false
    if(!valid())return true
    let advanced=false
    for(const [i,id] of progress.entries()){
      const p=parts[i]
      if(!Number.isSafeInteger(id)||id<0)return false
      // Before this side joined, original frames had no replay tags.
      if(id<=p.ack||id>p.last)continue
      while(p.queue.length&&p.queue[0].id<=id){
        seen=Math.max(seen,p.queue[0].time)
        if(p.queue[0].id===id){
          const sample=t-p.queue[0].time
          if(relief&&sample>0)baseline=Math.min(sample,baseline+.03)
          if(!p.queue[0].sent){
            gate?.observe(sample)
            if(grouped&&sample>0)floor=Math.min(floor+.018,sample)
          }
          drain?.observe(i,sample,t)
          steering?.observe(p.queue[0].route,sample,t)
        }
        discard(p,false)
      }
      p.ack=id
      latest=Math.max(latest,id)
      advanced=true
    }
    if(!advanced)return true
    // Even the newest confirmed packet spent longer in flight than
    // usual. Extra caution covers a short burst of late receipts.
    if(quietMs&&t-seen>=floor+24)quietUntil=t+360
    record.reports++
    drain?.inspect(parts,t)
    check()
    return true
  }
  return side
}
