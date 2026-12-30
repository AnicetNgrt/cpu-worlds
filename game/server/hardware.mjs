// Turn a sequence of identical guarded crops crossing workers into
// a connected set of per-core speed observations. Only the heatmap
// consumer uses the result. Membership, reservations and encoders are
// independent. Worker identity is the live connection, never its ordinal.
import {staticRate} from './worker-rate.mjs'
import {supplyRatio} from './supply.mjs'
const histories=new WeakMap(),fleets=new WeakMap()
const finite=Number.isFinite,clip=(x,l,h)=>Math.max(l,Math.min(h,x))
const live=n=>n&&typeof n==='object'&&!n.syncing&&!n.sock?.destroyed
const base=(n,cfg)=>clip(staticRate(n,cfg)??1,.25,3)
const life=44000,cap=96
const same=(c,p)=>c&&p&&c.x===p.x&&c.y===p.y&&c.w===p.w&&c.h===p.h&&
  c.left===p.left&&c.top===p.top&&c.right===p.right&&c.bottom===p.bottom&&
  !c.atlas&&!p.atlas&&!c.segments&&!p.segments
function near(v,u){
  if(!u||!v)return true
  if(v.mode!==u.mode||v.sector!==u.sector)return false
  if(v.tanHalf&&u.tanHalf&&Math.abs(Math.log(v.tanHalf/u.tanHalf))>.08)return false
  for(const key of ['forward','up']){
    const a=v[key],b=u[key]
    if(a&&b&&a[0]*b[0]+a[1]*b[1]+a[2]*b[2]<.994)return false
  }
  return true
}
function median(a){
  a.sort((x,y)=>x-y)
  const n=a.length>>1
  return .5*(a[n]+a[a.length-1-n])
}
function vertex(g,node,now){
  let v=g.get(node)
  if(!v&&g.size<cap){
    v={x:0,edges:new Map(),at:now,confidence:0}
    g.set(node,v)
  }
  return v
}
function link(g,a,b,x,w,now){
  const u=vertex(g,a,now),v=vertex(g,b,now)
  if(!u||!v)return
  const p=u.edges.get(v)
  const size=p?Math.min(14,p.size*Math.exp(-(now-p.at)/16000)):0
  const old=p?.value??0
  const amount=old+clip(x-old,size>=1?-.7:-1.6,size>=1?.7:1.6)*w/(size+w)
  u.edges.set(v,{value:amount,size:size+w,at:now})
  v.edges.set(u,{value:-amount,size:size+w,at:now})
  u.at=v.at=now
}
function expire(g,now){
  for(const [n,u] of g){
    if(!live(n)||now-u.at>life){
      for(const v of u.edges.keys())v.edges.delete(u)
      g.delete(n)
    }else{
      for(const [v,e] of u.edges)if(now-e.at>life)u.edges.delete(v)
    }
  }
}
// Weighted least squares over x_u - x_v = log(relative throughput).
// A small prior at zero on each vertex fixes the origin in every
// disconnected component, including after a worker leaves.
function solve(g,now){
  for(const u of g.values())for(const e of u.edges.values()){
    e.mass=Math.min(8,e.size*Math.exp(-(now-e.at)/16000))
  }
  for(let i=0;i<7;i++){
    for(const u of g.values()){
      let cost=0,weight=0
      for(const [v,e] of u.edges){
        const err=v.x+e.value-u.x
        const robust=i<2?1:Math.min(1,.32/Math.max(.00001,Math.abs(err)))
        cost+=e.mass*robust*(v.x+e.value)
        weight+=e.mass*robust
      }
      u.x=clip(cost/(weight+.6),-1.42,1.05)
      u.confidence=clip(weight/2,0,1)
    }
  }
}

export function observeHardware(r,cfg,now,packet){
  const {frame,capture,nodes,cuts,effort,view}=packet
  if(!r||cfg?.cutBalance?.hardware!==true||!finite(now)||!finite(capture)||capture>now||
    !Number.isSafeInteger(frame)||!Array.isArray(nodes)||nodes.length!==effort?.length||
    nodes.length!==cuts?.length||nodes.length<4||nodes.length>64||packet.normalized||packet.synthetic)return
  const last=histories.get(r)
  if(last?.cfg===cfg&&(frame<=last.frame||capture<=last.capture||now<last.at))return
  const count=new Map()
  for(const n of nodes)count.set(n,(count.get(n)??0)+1)
  const value=effort.map((ms,i)=>{
    const n=nodes[i]
    if(!live(n)||count.get(n)!==1||!(ms>=10&&finite(ms)))return NaN
    return Math.log(ms*base(n,cfg)*supplyRatio(n,cfg,now))
  })
  histories.set(r,{cfg,frame,at:now,capture,nodes:nodes.slice(),cuts:cuts.map(c=>c&&({...c})),value,
    view:view&&{sector:view.sector,mode:view.mode,tanHalf:view.tanHalf,forward:view.forward?.slice(),up:view.up?.slice()}})
  if(!last||last.cfg!==cfg||frame!==last.frame+1||capture-last.capture>350||
     !near(view,last.view)||nodes.length!==last.nodes.length)return
  const controls=[],pairs=[]
  for(let i=0;i<nodes.length;i++){
    const a=last.nodes[i],b=nodes[i],x=value[i]-last.value[i]
    if(!live(a)||!live(b)||!same(cuts[i],last.cuts[i])||!finite(x))continue
    if(a===b)controls.push(x)
    else pairs.push({a,b,x})
  }
  if(!pairs.length||controls.length<4)return
  const center=median(controls),noise=median(controls.map(x=>Math.abs(x-center)))
  if(noise>.26||Math.abs(center)>.6)return
  let g=fleets.get(cfg)
  if(!g)fleets.set(cfg,g=new Map())
  expire(g,now)
  const w=clip(1-2*noise,.4,1)
  for(const {a,b,x} of pairs)link(g,a,b,x-center,w,now)
  solve(g,now)
  return pairs.length
}
export function hardwareRate(node,cfg,now,prior){
  if(cfg?.cutBalance?.hardware!==true||!live(node)||!finite(now)||!(prior>0&&finite(prior)))return prior
  const v=fleets.get(cfg)?.get(node)
  if(!v||v.at>now||now-v.at>=life)return prior
  const weight=v.confidence*clip((life-(now-v.at))/21000,0,1)
  const estimate=base(node,cfg)*Math.exp(v.x)
  return prior*Math.exp(weight*Math.log(estimate/prior))
}
