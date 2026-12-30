// Optional CPU contact module built from the same world data as the
// street renderer. The catalogue is prepared once outside the tick.
import {createRequire} from 'node:module'
import {identity} from './retirement.mjs'
import {existsSync} from 'node:fs'
import {isMainThread} from 'node:worker_threads'
import {openSky} from './corridor.mjs'
import {wearSuit} from './traveller.mjs'
import {progress} from './approach.mjs'

const file='./municipal.node'
const enabled=isMainThread&&process.env.PERI_FABRIC==='1'&&
  (Number(process.env.PERI_SETTLEMENTS??15)&2)&&existsSync(new URL(file,import.meta.url))
const model=enabled?createRequire(import.meta.url)(file):null
if(model&&(model.retirement??0)!==identity)throw Error('Municipal profile mismatch')
export const surveyed=model?await model.ready:null
export function stops(body,tag){return model?.stops(body,tag)}
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const add=(a,b,k=1)=>[a[0]+k*b[0],a[1]+k*b[1],a[2]+k*b[2]]
const mul=(a,k)=>[a[0]*k,a[1]*k,a[2]*k]
const sub=(a,b)=>add(a,b,-1)
const length=a=>Math.hypot(...a)
const unit=a=>mul(a,1/Math.max(1.e-16,length(a)))
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
const ease=t=>t<=0?0:t>=1?1:t*t*t*(10+t*(6*t-15))

// Each pilot descends through a separate column at the intersection.
// The columns narrow above the tallest roof. Only the last few metres
// lead to the centreline at this pilot's own surveyed stopping height.
export function townVisit(view,normal,slot){
  const eye=add(view.eye,normal,slot*32.e-6)
  if(!model)return {...view,eye}
  const right=unit(cross(normal,sub(view.aim,view.eye)))
  const forward=cross(right,normal)
  const azimuth=slot*5*Math.PI/8
  const lane=add(mul(right,Math.cos(azimuth)),forward,Math.sin(azimuth))
  return {...view,eye,normal,lane,centre:view.eye,entry:add(eye,lane,72.e-6)}
}
export function townVisitor(p){
  const active=p.plan?.town?.lane?p.plan.town:null
  const stop=active??p.townBerth
  if(!stop||stop.body!==p.near)return false
  const d=sub(p.pos,stop.eye),r=active?.0058:.000028
  return dot(d,d)<r*r
}
export function arriveTown(a,eye){
  const q=a.town
  if(!q.lane)return eye
  const h=dot(sub(eye,q.eye),q.normal)
  const heightAboveCourt=dot(sub(eye,q.centre),q.normal)
  const width=4.5+67.5*ease((heightAboveCourt-.00150)/.0036)
  const column=add(add(q.eye,q.normal,h),q.lane,width*1.e-6*ease(h/14.e-6))
  const height=dot(sub(a.start.eye,q.eye),q.normal)
  return add(column,sub(eye,column),ease((h-.0052)/Math.max(.00005,height-.0052)))
}
const chart=new WeakMap()
function sample(p){
  if(!model||p.near===1||p.near>4||p.alt>.039)return
  const pos=p.pos
  let c=chart.get(pos)
  if(c?.body===p.near&&c.x===pos[0]&&c.y===pos[1]&&c.z===pos[2])return c.active?c:undefined
  const q=model.chart(p.near,...pos)
  c=q?{active:true,body:p.near,distance:q[0],ceiling:q[1],
       east:q.slice(2,5),up:q.slice(5,8),south:q.slice(8,11)}:{body:p.near}
  c.x=pos[0];c.y=pos[1];c.z=pos[2]
  chart.set(pos,c)
  return q?c:undefined
}
const sweep=(id,start,delta)=>model.sweep(id,start[0],start[1],start[2],delta[0],delta[1],delta[2])
export function clearDistrict(id,start,end,hit){
  if(!model)return true
  const block=sweep(id,start,sub(end,start))
  if(block&&hit){
    hit.fraction=block[0]
    if(hit.needNormal)hit.normal=block.slice(1)
  }
  return !block
}
function below(p,c){
  if(c.floor!==undefined)return c.floor
  const h=140
  const hit=sweep(c.body,p.pos,mul(c.up,-h*1.e-6))
  return c.floor=hit&&dot(c.up,hit.slice(1))>.5?h*hit[0]:Infinity
}
export function localCourse(p,speed,precision){
  const c=sample(p)
  if(!c)return
  // A near-miss never restricts thrust. Only a surface on the projected
  // heading can brake a course, and only the component towards that face.
  if(c.distance<136){
    const floor=below(p,c)
    const stride=floor<.09?(precision?2.16:6.4):24+1.24*floor
    speed=Math.min(speed,stride*1.e-6)
  }
  return {speed,municipal:true,predict(dir,range){
    if(c.distance>range)return
    const hit=sweep(c.body,p.pos,mul(dir,range*1.e-6))
    if(hit)return {distance:range*hit[0],normal:hit.slice(1)}
  }}
}
export function groundHere(p){
  const c=sample(p)
  return c&&c.distance<.05&&below(p,c)<.05?c:null
}
export function townSpacing(p,spacing){
  const c=sample(p)
  if(!c||c.distance>26)return spacing
  return Math.min(spacing,Math.max(1.6,c.distance)*1.e-6)
}

// A slide around a corner must also clear the person standing beside
// it. Find the first hit along the very same segment for both tests.
function obstruction(p,peers,from,delta){
  let hit=sweep(p.near,from,delta)
  if(!peers)return hit
  const vv=dot(delta,delta)
  if(vv<1.e-23)return hit
  for(const q of peers)if(q!==p){
    const d=sub(from,q.pos),dv=dot(d,delta)
    if(dv>=0)continue
    const disc=dv*dv-vv*(dot(d,d)-1.6e-6*1.6e-6)
    if(disc<=0)continue
    const u=Math.max(0,(-dv-Math.sqrt(disc))/vv)
    if(u<=(hit?hit[0]:1))hit=[u,...unit(add(d,delta,u))]
  }
  return hit
}

// Slide along simultaneous faces with a minute separation bias to avoid
// recontact after converting world coordinates back to a floating origin.
export function slideTown(p,old,others){
  if(!model||p.pos===old||p.near===1||p.near>4)return false
  let from=old,delta=sub(p.pos,old)
  if(p.alt>.039+length(delta))return false
  const peers=!p.plan?.berth?.near&&others?.length>1&&((p.outfit?.[0]>=2&&p.outfit[0]<=3)||sample(p)?.distance<=26)?others:null
  for(let i=0;i<6;i++){
    const hit=obstruction(p,peers,from,delta)
    if(!hit){
      if(!i)return false
      from=add(from,delta)
      break
    }
    const normal=hit.slice(1),u=hit[0]
    from=add(add(from,delta,u),normal,12.e-12)
    delta=mul(add(delta,normal,-dot(delta,normal)),1-u)
    const closing=dot(p.velocity,normal)
    if(closing<0)p.velocity=add(p.velocity,normal,-closing)
    if(dot(delta,delta)<1.e-22)break
  }
  // Peers and cameras interpolate between the tick endpoints. Keep
  // that chord clear even if the actual slide used several faces.
  for(let i=0;i<3;i++){
    const chord=sub(from,old)
    const hit=obstruction(p,peers,old,chord)
    if(!hit)break
    // At a grazing contact, scaling by path length alone can leave
    // the endpoint in contact after rounding back to world coordinates.
    const remaining=Math.max(0,hit[0]-12.e-12/Math.max(.001*length(chord),-dot(chord,hit.slice(1))))
    from=remaining?add(old,chord,remaining):old
    if(!remaining)break
  }
  p.pos=from
  return true
}

// Under bridges, galleries or rooftop canopies, find a clear opening
// before the radial launch. Store only Cartesian points in the flight
// plan, so a restored pilot can follow exactly the same corridor.
export function townExit(p,body){
  const c=sample(p)
  if(!c||c.ceiling<=0||c.distance>c.ceiling+6)return null
  const at=v=>add(add(add(p.pos,c.east,1.e-6*v[0]),c.up,1.e-6*v[1]),c.south,1.e-6*v[2])
  const radial=q=>unit(sub(q,body.pos))
  function clear(a,b,hit){
    const start=at(a)
    const delta=b[1]===c.ceiling?mul(radial(start),1.e-6*(c.ceiling-a[1])+6.e-6):sub(at(b),start)
    const block=sweep(c.body,start,delta)
    if(block&&hit)hit.fraction=block[0]
    return !block
  }
  let route=openSky([0,0,0],c.ceiling,clear,()=>0)
  if(!route){
    // At a quay, a rail can close every ground-level exit even when
    // the same sheltered terrace opens cleanly above shoulder height.
    const ceiling=sweep(c.body,p.pos,mul(c.up,c.ceiling*1.e-6))
    const room=(ceiling?.[0]??1)*c.ceiling
    for(const rise of [Math.min(.48*room,2.4),.84*room]){
      if(rise<.12||!clear([0,0,0],[0,rise,0]))continue
      const path=openSky([0,rise,0],c.ceiling,clear,()=>0)
      if(path){route=[[0,0,0],...path];break}
    }
  }
  if(!route)return {blocked:true}
  if(route.length===1)return null
  const path=route.map(at),steps=[0]
  for(let i=1;i<path.length;i++)steps.push(steps[i-1]+1.e6*length(sub(path[i],path[i-1])))
  const span=steps.at(-1),eye=path.at(-1)
  return {municipal:true,path,steps,index:0,time:0,duration:.64+.176*Math.log1p(span/3),span,eye,
    margin:Math.max(p.agl,1.85e-6)}
}
export function leaveTown(p,a,dt){
  const u=Math.min(1,(a.time+=dt)/a.duration)
  const distance=progress(u,a.span,6)*a.span
  const i=a.index,t=Math.max(0,Math.min(1,(distance-a.steps[i])/(a.steps[i+1]-a.steps[i])))
  p.pos=t>=1?a.path[i+1]:add(a.path[i],sub(a.path[i+1],a.path[i]),t)
  return t>=1&&++a.index===a.path.length-1
}

// A close wall needs the same space as the grounded wearer. Keep the
// personal silhouette through small hovers and the first rise from a roof.
export function townSuit(p,old,dt,bodies,transit){
  const c=sample(p)
  const held=p.outfit?.[0]>=2&&p.outfit[0]<=3
  if(townVisitor(p))return wearSuit(p,old,dt,2,unit(sub(p.pos,bodies[p.near].pos)),false)
  if(!c||c.distance>(held?28:20))return false
  if(transit&&(p.passenger||p.platform||p.plan?.terminal||p.plan?.attached||!held&&below(p,c)>.08))return false
  const up=unit(sub(p.pos,bodies[c.body].pos))
  return wearSuit(p,old,dt,2,up,below(p,c)<.05)
}
