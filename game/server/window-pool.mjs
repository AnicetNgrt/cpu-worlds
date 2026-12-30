// Two independent AVC histories per pilot. Admit only complete immutable
// camera records. Hold unissued work at the gateway until a worker is idle.
import {performance} from 'node:perf_hooks'
import {Bindings} from './window-map.mjs'
import {accountAdmission,activeHistory,assigned} from './window-lend.mjs'
import {recordSpan,admitSpan} from './window-cadence.mjs'
import {currentRate,observeRelativeFrame} from './relative-rate.mjs'
import {supplyRatio} from './supply.mjs'
const schedulers=new WeakMap(),seats=new WeakMap()
const now=()=>performance.now()
const clip=(x,l,h)=>Math.max(l,Math.min(h,x))

function commandCosts(s,bank){
  const costs=new Map()
  for(const [i,lane]of bank.entries()){
    const w=assigned(lane)
    if(!w?.enabled)return null
    costs.set(w,(costs.get(w)??w.path)+s.estimate[i]/(w.cores*w.rate)+w.service)
  }
  return costs
}

export function windowReady(r,cfg,t){
  const s=seats.get(r)
  if(!s)return true
  if(s.cfg!==cfg||!r.windowRepair&&(cfg.regionWindow!==true||cfg.cutBalance)){
    if(s.frames.length)return false
    releaseWindow(r)
    return true
  }
  if(!activeHistory(s,t))return false
  if(!s.frames.length)return true
  if(s.frames.length>=2)return false
  // Avoid capturing a second record if the projected tail would be
  // dominated by work booked for earlier cameras. Each bank keeps its
  // own encoder history throughout.
  const cohort=s.banks[s.next]
  if(s.ctrl.cfg.batch){
    const costs=commandCosts(s,cohort)
    if(!costs)return false
    let peak=0,end=-Infinity,total=0,idle=0
    for(const [w,cost]of costs){
      peak=Math.max(peak,cost);total+=cost
      if(w.idle)idle+=cost
      else end=Math.max(end,w.end+cost)
    }
    return idle>=total*.45&&end<=t+peak+5&&admitSpan(s,t,peak,end)
  }
  let peak=0,end=-Infinity,total=0,idle=0
  for(let i=0;i<cohort.length;i++){
    const w=cohort[i].home
    if(!w?.enabled)return false
    const cost=s.estimate[i]/(w.cores*w.rate)+w.path+w.service
    peak=Math.max(peak,cost);total+=cost
    if(w.idle)idle+=cost
    else end=Math.max(end,w.end+cost)
  }
  return idle>=total*.45&&end<=t+peak+5
}

export function releaseWindow(r){
  const s=seats.get(r)
  if(!s)return
  seats.delete(r)
  const {ctrl,c}=s
  for(const f of s.frames)for(const task of f.jobs)if(task.state===0){
    // Already issued jobs finish through the regular worker callbacks.
    const part=task.item.s
    part.reset=true
    part.waiting--
    if(part.index===0)c.waiting--
    task.state=-1
  }
  c.resetLane=true
  s.frames.length=0
  ctrl.clients.splice(ctrl.clients.indexOf(s),1)
  ctrl.bindings=null
  if(!ctrl.clients.length){
    clearTimeout(ctrl.retry)
    ctrl.retry=null
    if(schedulers.get(s.cfg)===ctrl)schedulers.delete(s.cfg)
  }
}

function join(c,r,cfg,bank){
  let ctrl=schedulers.get(cfg)
  if(!ctrl){
    ctrl={cfg:{bySeat:true,floor:8,redistribute:true,rotate:4,minGain:.08,swaps:2,batch:cfg.windowBatch===true,
      lend:cfg.windowBatch===true&&(cfg.windowProvision===true||cfg.windowProvision&&typeof cfg.windowProvision==='object'),
      park:cfg.windowProvision?.park!==false,visits:cfg.windowProvision?.visits!==false},
      workers:[],hosts:new WeakMap(),nextHost:0,clients:[],bindings:null,epoch:0,total:0,retry:null}
    schedulers.set(cfg,ctrl)
  }
  const bankState=()=>r.parts.map(()=>({home:null,owner:null}))
  const s={r,c,cfg,ctrl,token:Symbol(),id:ctrl.clients.length,n:r.count,serial:bank.id,next:bank.id,frames:[],
    banks:[bankState(),bankState()],estimate:r.parts.map(()=>1900/r.count),
    latest:new Uint32Array(r.count),outputs:r.parts.map(()=>[]),done:0}
  ctrl.clients.push(s)
  ctrl.bindings=null
  seats.set(r,s)
  return s
}

function roster(ctrl,pool){
  if(ctrl.workers.length===pool.length&&ctrl.workers.every((w,i)=>w.w===pool[i]))return
  for(const st of ctrl.workers)if(!pool.includes(st.w))st.enabled=false
  ctrl.workers=pool.map(w=>{
    let st=ctrl.hosts.get(w)
    if(!st){
      st={w,index:ctrl.nextHost++,cores:w.cores,rate:1,
        flight:null,end:0,stamp:null,service:1.2,path:2.5}
      ctrl.hosts.set(w,st)
    }
    return st
  })
  ctrl.bindings=null
}

export function queueWindow({cfg,c,r,v,key,refresh,bank,pool,start,launch,wake,alive,abort}){
  if(!bank||!r.windowRepair&&!seats.has(r)&&(cfg.regionWindow!==true||r.count!==12||cfg.cutBalance||
      r.cuts.some(x=>!x.w||x.atlas)||!pool.every(n=>n.windows)))return false
  const s=seats.get(r)??join(c,r,cfg,bank.track)
  const ctrl=s.ctrl
  if(!pool.length||bank.track.id!==s.next||s.frames.length>=2)
    throw Error('Invalid camera window')
  roster(ctrl,pool)
  if(ctrl.cfg.lend)accountAdmission(s,start)
  s.lastBank=bank.track.id
  s.next=1-s.lastBank
  if(cfg.relativeRate===true)updateRates(s,start)
  ctrl.alive=alive
  const serial=++s.serial
  const f={s,serial,t:start,cuts:r.cuts,launch,wake,abort,jobs:[],left:r.count,queued:r.count,loan:false,forecast:0}
  if(ctrl.cfg.batch)f.claims=new Set()
  const track=bank.track
  const history=s.banks[track.id]
  // Flight updates can mutate vectors before a deferred worker is idle.
  // The deck motion tuple is private and deliberately non-enumerable.
  const poses=o=>({...o,pos:o.pos.slice(),forward:o.forward.slice(),up:o.up.slice()})
  v={...poses(v),right:v.right.slice(),shutter:v.shutter?.slice(),peers:v.peers.map(peer=>{
    const saved=poses(peer)
    if(peer.onDeck)Object.defineProperty(saved,'onDeck',{value:peer.onDeck.slice()})
    return saved
  })}
  for(const part of track.parts){
    const i=part.index,lane=history[i],expected=s.estimate[i]
    const home=assigned(lane)
    if(home)f.forecast=Math.max(f.forecast,expected/(home.cores*home.rate)+home.service+home.path)
    const item={c,s:part,r,v,cut:r.cuts[i],refresh,reset:!!(key||part.reset)}
    // Transport receipts count logical lanes, not AVC histories. Keep
    // their predecessors strictly increasing even with reversed finishes.
    // At most one later encoded packet can be waiting on a given lane.
    if(r.windowRepair){
      const output=s.outputs[i],slot={}
      output.push(slot)
      item.publish=send=>{
        slot.send=send
        while(output[0]?.send&&c.tiles===r&&r.live&&!c.pause)output.shift().send()
      }
    }
    part.waiting++
    part.reset=false
    f.jobs.push({index:i,lane,frame:f,item,expected,state:0})
  }
  s.frames.push(f)
  v.cameraWindow={bank:track.id,depth:s.frames.length,pool:pool.length,
    pending:ctrl.workers.filter(w=>w.flight).length,
    predictedMs:f.forecast?Math.round(f.forecast*10)/10:null}
  return true
}

function finish(ctrl,members,w){
  const first=members[0],f=first.frame
  if(w.flight!==first)return
  const t=now()
  w.flight=null;w.end=t;w.idle=true
  const {s}=f
  for(const task of members)task.state=2
  if(seats.get(s.r)===s){
    const result=first.result
    if(result&&Number.isFinite(result.service)&&members.every(j=>Number.isFinite(j.result?.work))){
      const winner=ctrl.workers.find(a=>a.w===result.worker)
      if(result.worker!==w.w&&w.w.jobs.size)w.stranded=true
      if(winner){
        const used=members.reduce((a,j)=>a+Math.max(.01,j.result.work),0)
        const extra=clip((result.service-used/winner.cores)/members.length,0,25)
        const elapsed=result.rtt??(winner===w?t-first.issued:result.service)
        winner.service=.88*winner.service+.12*extra
        winner.path=.86*winner.path+.14*clip(elapsed-result.service,0,25)
        if(winner!==w&&f.claims?.has(winner))(f.reused??=new Set()).add(winner)
        f.claims?.add(winner)
      }
      for(const task of members){
        const i=task.index,used=Math.max(.01,task.result.work)
        task.lane.owner=winner??null
        task.item.s.handoff=null
        if(f.serial>s.latest[i]){
          const base=s.estimate[i],effort=used*(winner===w?task.rate:winner?.rate??1)
          s.estimate[i]=s.latest[i] ? .27*base+.73*clip(effort,base*.12,base*4+10) : effort
          s.latest[i]=f.serial
        }
      }
    }
    f.left-=members.length
    while(s.frames.length&&!s.frames[0].left){
      recordSpan(s,s.frames[0],t)
      const completed=s.frames.shift()
      if(s.cfg.relativeRate===true)recordRates(s,completed,t)
      s.done++
    }
    if(s.cap&&!s.frames.length)s.cap.idle=t
    f.wake?.()
  }
  pump(ctrl,t)
}

function recordRates(s,f,t){
  const rows=f.jobs.map(j=>j.item.windowResult)
  if(rows.some(a=>!a?.worker||!(a.work>0)))return
  const view=f.jobs[0].item.v
  observeRelativeFrame(s,s.cfg,t,{frame:f.serial,capture:f.t,cuts:f.cuts,view,
    nodes:rows.map(a=>a.worker),effort:rows.map(a=>a.work)})
}
function updateRates(s,t){
  // Keep the worker's observed transport and non-render cost in wall
  // milliseconds. Only the occupied render effort changes units.
  for(const w of s.ctrl.workers){
    const rate=currentRate(w.w,s.cfg,t)*supplyRatio(w.w,s.cfg,t)
    w.rate=Number.isFinite(rate)&&rate>0?clip(rate,.2,3):1
  }
}

function pump(ctrl,t){
  clearTimeout(ctrl.retry)
  ctrl.retry=null
  for(const s of [...ctrl.clients])if(s.c.tiles!==s.r||s.c.pause||!s.r.live)releaseWindow(s.r)
  if(!ctrl.clients.length)return
  const idle=[]
  let total=0,external=false
  for(const w of ctrl.workers){
    const node=w.w
    if(w.stranded&&!node.jobs.size)w.stranded=false
    const enabled=ctrl.alive(node)&&!node.syncing&&!node.sock.destroyed&&!w.stranded
    if(w.enabled!==enabled)ctrl.bindings=null
    w.enabled=enabled
    w.idle=enabled&&!w.flight&&!node.jobs.size
    if(enabled)total+=w.cores
    if(w.idle)idle.push(w)
    if(enabled&&!w.flight&&node.jobs.size)external=true
  }
  ctrl.total=total
  if(!total){
    for(const s of [...ctrl.clients])if(s.frames.length)s.frames[0].abort(Error('Camera worker set unavailable'))
    return
  }
  if(!ctrl.bindings){
    ctrl.clients.forEach((s,i)=>s.id=i)
    ctrl.bindings=new Bindings(ctrl)
  }
  ctrl.bindings.refresh(ctrl,t)
  const waiting=[]
  for(const s of ctrl.clients)for(const [k,f]of s.frames.entries())if(f.queued){
    const v=f.jobs[0].item.v
    if(!v.elastic){
      const active=new Set(f.jobs.map(j=>assigned(j.lane)).filter(w=>w?.enabled)).size
      const team=ctrl.workers.filter(w=>w.enabled&&w.cores>=ctrl.cfg.floor&&w.team===s.id).length
      // The decoder reports the realized worker count beside this plan.
      // Its bench samples only carry the existing allocation object.
      v.elastic={...v.cameraWindow,pipelines:2,active,team,reason:'window'}
      if(s.cap){
        v.elastic.capacityMoves=s.cap.changes
        v.elastic.guests=f.jobs.filter(j=>j.lane.guest).length
        if(ctrl.cfg.park&&s.cap.park>t)v.elastic.park=true
      }
      if(f.claims){
        const costs=commandCosts(s,s.banks[v.cameraWindow.bank])
        if(costs){
          f.forecast=Math.max(...costs.values())
          v.elastic.predictedMs=Math.round(10*f.forecast)/10
          v.elastic.grouped=true
        }
      }
    }
    for(const j of f.jobs)if(j.state===0){
      j.priority=k*1e8-Math.floor((t-f.t)/4)*1e5-j.expected+(j.lane.guest?5e5:0)
      waiting.push(j)
    }
  }
  if(!waiting.length)return
  waiting.sort((a,b)=>a.priority-b.priority||a.index-b.index||a.frame.s.id-b.frame.s.id)
  const epoch=++ctrl.epoch
  for(const j of waiting)if(j.lane.owner)j.lane.owner.stamp=epoch
  for(const task of waiting){
    if(!idle.length)break
    if(task.state!==0)continue
    const f=task.frame,prior=task.lane.owner
    let home=assigned(task.lane)
    if(!home?.enabled)home=null
    if(home&&!home.idle){
      const late=home.end+task.expected/(home.cores*home.rate)+home.service+home.path-f.t-f.forecast
      if(f.s.cap&&home.flight?.lane.guest&&home.flight.frame.s!==f.s&&t-f.t<80)continue
      if((late<15&&home.end>t-12)||f.loan)continue
      home=null
    }
    let i=-1,value=Infinity
    for(const [j,w]of idle.entries()){
      if(home&&w!==home)continue
      if(!home&&assigned(task.lane)?.enabled&&f.claims?.has(w))continue
      const score=task.expected/(w.cores*w.rate)+w.path+w.service+(w===prior?-2.5:w.stamp===epoch?2.5:0)
      if(score<value){value=score;i=j}
    }
    if(i<0)continue
    const w=idle[i]
    idle[i]=idle.at(-1);idle.pop()
    if(assigned(task.lane)!==w)f.loan=true
    // The native regional protocol accepts up to four independent AVC
    // streams in one command. Never share a command across camera records.
    const members=[task]
    if(f.claims){
      f.claims.add(w)
      for(const j of f.jobs){
        if(j===task||j.state!==0)continue
        if(assigned(j.lane)!==w&&(assigned(j.lane)?.enabled||assigned(task.lane)?.enabled))continue
        members.push(j)
        if(members.length===4)break
      }
    }
    w.idle=false
    w.end=t+w.path+members.reduce((a,j)=>a+j.expected/(w.cores*w.rate)+w.service,0)
    w.flight=task
    let left=members.length
    for(const j of members){
      j.state=1;j.issued=t;j.rate=w.rate;f.queued--
      const {item}=j
      item.reset||=j.lane.owner!==w||item.s.encoderNode!==w.w
      item.s.node=w.w
      item.windowDone=result=>{
        j.result=result
        if(!--left)finish(ctrl,members,w)
      }
    }
    task.item.windowSpare=node=>{
      const state=ctrl.workers.find(a=>a.w===node)
      if(f.claims&&w.w.jobs.size){
        // A grouped command has one deadline for all of its members.
        // Re-running a known long command on another busy seat before
        // its own expected finish can double the demanded CPU time.
        const dt=now()-t,expected=w.end-t
        if(members.length>1&&dt<Math.min(460,expected*.95))return false
        if(f.claims.has(state)&&dt<Math.min(520,expected*1.35+14))return false
        if(f.reused?.has(state)&&dt<620)return false
      }
      return state?.enabled&&!state.flight&&ctrl.alive(node)&&!ctrl.clients.some(client=>
        client.frames.some(z=>z.queued&&z.jobs.some(j=>j.state===0&&assigned(j.lane)===state)))
    }
    try{
      f.launch(w.w,members.map(j=>j.item))
    }catch(err){
      for(const {item,index}of members){
        item.s.waiting--
        if(!index)item.c.waiting--
      }
      w.flight=null
      f.abort(err)
      return pump(ctrl,t)
    }
  }
  if(external&&ctrl.clients.some(s=>s.frames.some(f=>f.queued))){
    ctrl.retry=setTimeout(()=>pump(ctrl,now()),4)
    ctrl.retry.unref?.()
  }
}
export function flushWindows(cfg){
  const ctrl=schedulers.get(cfg)
  if(ctrl)pump(ctrl,now())
}
