// A comparison always involves the same guarded crop. A timing from a
// single worker in isolation cannot separate host speed from view cost.
import {staticRate} from './worker-rate.mjs'
import {supplyRatio} from './supply.mjs'
const fleets=new WeakMap()
const histories=new WeakMap()
const finite=Number.isFinite
const clip=(x,l,h)=>Math.max(l,Math.min(x,h))
const live=n=>n&&typeof n==='object'&&!n.syncing&&!n.sock?.destroyed
const base=(n,cfg)=>clip(staticRate(n,cfg)??1,.35,2.4)
const enabled=cfg=>cfg?.relativeRate===true
const horizon=15000
function state(n,cfg,now){
  const s=fleets.get(cfg)?.get(n)
  if(!s||now<s.at||now-s.at>=horizon)return
  return s
}
function decay(s,t){
  const age=t-s.at
  return age<=2400?1:Math.max(0,1-(age-2400)/(horizon-2400))
}
// Per-core multiplier. Consumers apply cpuSupply and core count once.
export function currentRate(node,cfg,now){
  if(!node||!cfg)return 1
  const p=base(node,cfg)
  if(!enabled(cfg)||!live(node)||!finite(now))return p
  const s=state(node,cfg,now)
  return s?p*Math.exp(s.log*decay(s,now)):p
}
export function relativeInfo(node,cfg,now){
  if(!enabled(cfg)||!live(node)||!finite(now))return
  const s=state(node,cfg,now)
  if(!s)return
  return {rate:currentRate(node,cfg,now),at:s.at,samples:s.samples,
    weight:s.weight*decay(s,now),races:s.races,frames:s.samples-s.races}
}
function median(values){
  values.sort((a,b)=>a-b)
  const n=values.length>>1
  return (values[n]+values[values.length-1-n])*.5
}
function compare(a,b,target,cfg,time,weight,race){
  if(!enabled(cfg)||!finite(time)||!finite(target)||a===b||!live(a)||!live(b))return
  let fleet=fleets.get(cfg)
  if(!fleet)fleets.set(cfg,fleet=new WeakMap())
  if(fleet.get(a)?.at>time||fleet.get(b)?.at>time)return
  const x=currentRate(a,cfg,time),y=currentRate(b,cfg,time)
  const sa=state(a,cfg,time),sb=state(b,cfg,time)
  const votes=s=>s?s.weight*Math.exp(-(time-s.at)/3500):0
  const ca=votes(sa),cb=votes(sb)
  const va=1/(1+Math.min(5,ca)),vb=1/(1+Math.min(5,cb))
  const error=clip(target+Math.log(x/y),-1.10,1.10)
  const gain=weight*(race ? .55 : .46)
  function apply(n,s,old,prior,delta){
    // Keep established calibration limits. A measured static prior beyond
    // either limit remains valid, including on the very first comparison.
    const anchor=base(n,cfg)
    const value=clip(old*Math.exp(delta),Math.min(.52,anchor),Math.max(1.9,anchor))
    fleet.set(n,{log:Math.log(value/anchor),at:time,weight:Math.min(14,prior+weight),
      samples:(s?.samples??0)+1,races:(s?.races??0)+Number(race)})
  }
  apply(a,sa,x,ca,-gain*error*va/(va+vb))
  apply(b,sb,y,cb, gain*error*vb/(va+vb))
  return true
}
// Use summed elapsed renderer task time only. Encoding, queue, network,
// setup, and the winner's arrival order do not belong in this signal.
export function observeRelativeRace(a,b,am,bm,cfg,now){
  if(!enabled(cfg)||!live(a)||!live(b)||!(am>=5&&bm>=5)||!finite(am+bm))return
  const s=am*supplyRatio(a,cfg,now)/(bm*supplyRatio(b,cfg,now))
  return compare(a,b,Math.log(s),cfg,now,clip(Math.min(am,bm)/40,.25,1),true)
}
const equal=(a,b)=>a&&b&&a.x===b.x&&a.y===b.y&&a.w===b.w&&a.h===b.h&&
  a.left===b.left&&a.right===b.right&&a.top===b.top&&a.bottom===b.bottom&&
  !a.atlas&&!b.atlas&&!a.segments&&!b.segments
function near(a,b){
  if(!a||!b)return true
  if(a.sector!==b.sector||a.mode!==b.mode)return false
  if(a.tanHalf&&b.tanHalf&&Math.abs(Math.log(a.tanHalf/b.tanHalf))>.08)return false
  if(a.forward&&b.forward&&a.forward[0]*b.forward[0]+a.forward[1]*b.forward[1]+a.forward[2]*b.forward[2]<.994)return false
  if(a.up&&b.up&&a.up[0]*b.up[0]+a.up[1]*b.up[1]+a.up[2]*b.up[2]<.994)return false
  return true
}
// At least three independent, unchanged workers supply the scene-wide
// change for an adjacent pair. Alternating banks can also form a bracket
// A -> B -> A. Interpolate the two A endpoints at B's actual capture time.
export function observeRelativeFrame(track,cfg,now,{frame,capture,cuts,nodes,effort,view}){
  if(!enabled(cfg)||!track||!finite(now)||!finite(capture)||!Number.isSafeInteger(frame)||
     !nodes||nodes.length<4||nodes.length>64||nodes.length!==effort?.length||nodes.length!==cuts?.length)return
  let traces=histories.get(cfg)
  if(!traces)histories.set(cfg,traces=new WeakMap())
  const prev=traces.get(track)
  if(prev&&(prev.frame>=frame||prev.at>now))return
  const past=prev&&prev.frame+1===frame&&capture>prev.capture&&capture-prev.capture<=180&&near(prev.view,view)?prev:null
  const next={frame,capture,cfg,at:now,cuts:cuts.map(c=>c&&({...c})),nodes:nodes.slice(),
    work:effort.map((ms,i)=>ms>=10&&finite(ms)&&live(nodes[i])?Math.log(ms*supplyRatio(nodes[i],cfg,now)):NaN),
    view:view&&{sector:view.sector,mode:view.mode,tanHalf:view.tanHalf,forward:view.forward?.slice(),up:view.up?.slice()}}
  traces.set(track,next)
  if(!past||nodes.length!==past.nodes.length)return
  const older=past.prev
  past.prev=null
  next.prev=past
  const changed=[],controls=[],bracket=[]
  let m=0
  if(older)m=(past.capture-older.capture)/(capture-older.capture)
  for(let i=0;i<nodes.length;i++){
    const a=nodes[i],b=past.nodes[i]
    if(!live(a)||!live(b)||!equal(cuts[i],past.cuts[i]))continue
    const d=next.work[i]-past.work[i]
    if(!finite(d))continue
    if(a===b)controls.push([a,d])
    else{
      changed.push([a,b,d])
      if(older&&m>.18&&m<.82&&older.nodes[i]===a&&equal(cuts[i],older.cuts[i])&&finite(older.work[i])){
        bracket.push([a,b,(1-m)*older.work[i]+m*next.work[i]-past.work[i]])
      }
    }
  }
  if(!changed.length)return 0
  const stable=new Set(controls.map(c=>c[0])).size
  const adj=stable>=3
  const pairs=adj?changed:bracket
  const values=adj?controls.map(c=>c[1]):bracket.map(c=>c[2])
  if(!pairs.length||values.length<4&&!adj)return 0
  const center=median(values),noise=median(values.map(v=>Math.abs(v-center)))
  if(noise>(adj ? .22 : .34)||Math.abs(center)>(adj ? .7 : .5))return 0
  const used=new Set()
  let updated=0
  for(const [a,b,x]of pairs){
    if(used.has(a)||used.has(b))continue
    const w=clip(1-2*noise,.3,1)*(adj ? .73 : .51)
    if(compare(a,b,x-center,cfg,now,w,false)){
      used.add(a);used.add(b);updated++
    }
  }
  return updated
}

// Convert an existing raw timing for placement without changing the
// controller's raw effort vector or phase-profile identity.
export function relativeWork(track,index,ms,cfg,now){
  if(!enabled(cfg)||!finite(ms))return ms
  const p=histories.get(cfg)?.get(track)
  if(!p||p.cfg!==cfg||now<p.at||now-p.at>1500||!equal(track.cuts?.[index],p.cuts[index]))return ms
  const n=p.nodes[index]
  return live(n)?ms*currentRate(n,cfg,now)*supplyRatio(n,cfg,now):ms
}

// This optional health indicator is separate from the legacy probe ledger.
// It is read on a health poll only. No timing is attached to client pictures.
export function relativeSnapshot(node,cfg,time){
  if(!enabled(cfg)||!live(node)||!finite(time))return
  const p=relativeInfo(node,cfg,time)
  const speed=currentRate(node,cfg,time),round=x=>Math.round(x*1000)/1000
  return {rate:round(speed),base:round(base(node,cfg)),effective:round(speed*supplyRatio(node,cfg,time)),
    races:p?.races??0,frames:p?.frames??0,weight:round(p?.weight??0),age:p?Math.round(time-p.at):null}
}
