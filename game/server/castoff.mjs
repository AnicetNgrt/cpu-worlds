// Keep departure in the moving vessel's own metre chart. Dropping the
// chart at a window lets a kilometre of hull cross a stationary camera
// before the first interplanetary sample has started accelerating.
import {armada as fleet} from './habitat-fleet.mjs'
import {flotilla} from './habitat-helm.mjs'
const add=(a,b,k=1)=>a.map((v,i)=>v+k*b[i])
const sub=(a,b)=>add(a,b,-1)
const norm=a=>Math.hypot(...a)
const unit=a=>{const r=norm(a);return a.map(v=>v/r)}
const ease=t=>t*t*(3-2*t)
const zero=[0,0,0]
const source=(ship,pace)=>pace===-1?fleet.escort(ship,0):pace==null?zero:fleet.shuttle(ship.q,ship.t,pace)
function departure(ship,start,sign){
  // The next leg may turn aft over a ship several thousand km long.
  // Set off on the same side of its orbital plane as that leg, even
  // when the pilot was standing on the other side of the superstructure.
  const h=ship.q.capital.h
  const gate=[sign*(76000+.95*h),95000+.71*h,41000+.33*h]
  const direct=sub(gate,start),distance=norm(direct)
  let ray=direct
  if(flotilla.stop(ship,start,gate)){
    const side=start[0]<0?-1:1
    let score=0
    ray=null
    const axes=[[sign,1.3,-.25],[sign,.34,.7],[sign,.38,-.16],[0,1,.3],
      [side,1,.46],[-side,1,.38],[side,-.2,.19],[0,1,-1],[-side,.24,.64],[0,-1,.3]]
    for(let i=0;i<axes.length+40;i++){
      const a=i*2.39996323,y=1-2*(i-axes.length+.5)/40,r=Math.sqrt(Math.max(0,1-y*y))
      const direction=axes[i]?unit(axes[i]):[r*Math.cos(a),y,r*Math.sin(a)]
      const vector=direction.map(v=>v*distance)
      if(flotilla.stop(ship,start,add(start,vector)))continue
      const margin=flotilla.gap(ship,add(start,direction,270))
      const quality=margin*(1+.58*direction[1]+.35*sign*direction[0])
      if(quality>score){ray=vector;score=quality}
      if(score>190||score&&i>=axes.length)break
    }
    if(!ray)return null
  }
  const shoulder=Math.max(18,Math.min(distance*.32,flotilla.gap(ship,start)-12.4))
  const span=Math.log1p(distance/shoulder)
  return {start,sign,ray,direct,distance,span,shoulder,time:0,duration:1.02+.18*span}
}
export function leaving(p,order,body,target){
  const {ship,visit}=p.ride
  if(order.fleet?.world===ship.q.world&&order.fleet.index===ship.q.index)return false
  const active=p.plan?.castoff
  const sign=fleet.local(ship,target)[0]<0?-1:1
  if(active?.sign===sign){
    active.order=order
    p.plan.body=body
    return true
  }
  const origin=fleet.local(ship,p.pos)
  if(flotilla.gap(ship,origin)>Math.max(260000,1.7*ship.q.capital.h))return false
  const start=flotilla.stop(ship,origin,origin)?.p??origin
  const pace=p.ride.pace??(visit?.site===2&&norm(sub(start,fleet.escort(ship,0)))<1800?-1:null)
  const leg=departure(ship,start,sign)
  if(!leg){p.plan=null;p.mode='manual';return true}
  p.plan={body,castoff:{...leg,order,pace,source:source(ship,pace)}}
  p.velocity=zero
  p.mode='approach'
  p.following=p.escort=p.fleetOrder=null
  return true
}
export function disembark(p,dt){
  const a=p.plan.castoff,ship=p.ride.ship
  const t=Math.min(1,(a.time+=dt)/a.duration)
  const s=a.shoulder*Math.expm1(a.span*ease(t))/a.distance
  // Compare both ends of a chord at the same instant, including the
  // short motion of an escort or a ferry along its parent formation.
  const live=source(ship,a.pace)
  const drift=sub(live,a.source)
  const start=add(fleet.local(ship,p.pos),sub(live,a.previous??a.source),a.lock??1)
  a.previous=live
  a.lock=1-ease(Math.max(0,Math.min(1,s*a.distance/270-1)))
  const bend=ease(Math.min(1,Math.max(0,(s-.21)/.79)))
  const along=add(a.ray,sub(a.direct,a.ray),bend)
  let next=add(add(a.start,along,s),drift,a.lock)
  // Integrate the fading angular velocity rather than dropping the
  // reference frame at full speed when the last metre has been flown.
  const coast=Math.max(0,1-a.duration*(1-t)/.24)
  if(coast>0){
    const epoch=ship.t-.24*coast**3*(1-.5*coast)
    const ref=fleet.at(ship.q.world,ship.q.index,epoch)
    next=fleet.local(ship,fleet.global(ref,next))
  }
  const hit=flotilla.stop(ship,start,next)
  if(hit){
    p.pos=fleet.global(ship,hit.p)
    const fresh=departure(ship,hit.p,a.sign)
    if(fresh){
      Object.assign(a,fresh)
      a.source=live
      a.lock=1
    }else{
      p.mode='manual'
      p.plan=null
    }
    return
  }
  p.pos=fleet.global(ship,next)
  if(t===1){a.done=true;p.order=a.order}
}
