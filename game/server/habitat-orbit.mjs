// Camera positions are metres in a station-centred frame. Frame axes
// stay inertial. The wheel completes one physical rotation each minute.
export const meridianCentre=[.12,-1.67,7.3]
export const stationRadius=941
export const shipRadius=11.6
export const shipGap=24e-6
export const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
export const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
export const scale=(a,w)=>a.map(v=>w*v)
export const sum=(a,b)=>a.map((v,k)=>v+b[k])
export const sub=(a,b)=>a.map((v,k)=>v-b[k])
export const unit=a=>scale(a,1/Math.hypot(...a))
export const axis=unit([.779,-.328,.536])
export const rail=unit(cross([0,1,0],axis))
export const north=cross(axis,rail)
export const localVector=([u,v,w])=>sum(sum(scale(rail,u),scale(north,v)),scale(axis,w))
export const localPoint=p=>sum(meridianCentre,scale(localVector(p),1e-6))
export function localOrbit(p){
  const q=scale(sub(p,meridianCentre),1e6)
  return [dot(q,rail),dot(q,north),dot(q,axis)]
}
export function camera(pos,forward,head=[0,1,0],tanHalf=.55){
  const right=unit(cross(head,forward))
  return {pos,forward:unit(forward),right,up:unit(cross(forward,right)),tanHalf,near:5}
}
export const lookAt=(eye,target,head=[0,1,0])=>camera(localPoint(eye),localVector(sub(target,eye)),localVector(head))
export function launch(slot=0,mode=0){
  // Meridian is in the foreground. Pelagos, Cinder and the banded giant
  // have their own physical positions behind it.
  const [x,y,z,hd,tilt,roll]=[
    [.027,-.121,2570,.014,.006,0],
    [.075,-.036,2150,.052,.025,0],
    [-.092,-.088,2990,-.013,.018,-.133],
    [-.116,.019,1990,-.038,.052,-.149],
    [.063,-.016,1790,.004,.046,.169],
    [.012,-.094,2940,.025,.048,.095],
    [-.012,-.085,2340,.031,.019,.27],
    [.093,-.059,3410,-.015,.009,-.082],
    [.12,-.07,2120,.075,.016,-.065],
    [-.033,.017,1740,-.055,.046,.093],
    [.122,.074,2820,.086,.038,-.18],
    [.006,.049,2410,.006,.028,.147]
  ][mode]
  const origin=sum(meridianCentre,scale([x,y,1],-z*1e-6))
  const view=camera(origin,[hd,tilt,1],[roll,1,0])
  if(slot){
    const sign=slot%2?1:-1,row=(slot-1)>>1
    const off=sum(scale(view.right,sign*(48+26*row)),sum(scale(view.up,11*(row%3-1)),scale(view.forward,82+31*row)))
    view.pos=sum(view.pos,scale(off,1e-6))
  }
  return view
}

// Collision and navigation use the same inertial basis as the hulls.
// envelope() returns a signed gap in metres. Only the wheel spins. The
// solar gantry and the outward cargo run stay on the docking spine.
const length=p=>Math.hypot(...p)
const clamp=t=>Math.max(0,Math.min(1,t))
const cubic=t=>clamp(t)**2*(3-2*clamp(t))
const mix=(a,b,t)=>a.map((v,k)=>v+(b[k]-v)*t)
const TAU=2*Math.PI
const slide=(a,b,t)=>sum(a,scale(b,t))
const cycle=(t,period)=>t-Math.floor(t/period)*period
function box(a,b,c=0){
  return Math.hypot(Math.max(0,a),Math.max(0,b),Math.max(0,c))+Math.min(0,Math.max(a,b,c))
}
// Vessel axes in the inertial world frame at Meridian. All ship
// equipment and the deck handlers share this same orientation.
const anchor=[2770,-1185,2290]
const seam=sum(meridianCentre,scale(anchor,1e-6))
export const convoyHull={pos:seam,radius:.001315}
const bow=unit([-.784,.128,.61])
const starboard=unit(cross([0,1,0],bow))
const bridge=cross(bow,starboard)
const lateral=sum(scale(starboard,Math.cos(.28)),scale(bridge,Math.sin(.28)))
const dorsal=sub(scale(bridge,Math.cos(.28)),scale(starboard,Math.sin(.28)))
export function convoyPoint([x,y,z]){
  const d=slide(slide(slide(anchor,lateral,x),dorsal,y),bow,z)
  return [dot(d,rail),dot(d,north),dot(d,axis)]
}
export function convoyLocal(pos){
  const d=sub(localVector(pos),anchor)
  return [dot(d,lateral),dot(d,dorsal),dot(d,bow)]
}
export function escort(t,side){
  const a=cycle(t+side*64,194)
  const along=cubic((a-24)/58)-cubic((a-117)/58)
  const cast=cubic((a-14)/14)-cubic((a-82)/14)+cubic((a-103)/14)-cubic((a-171)/14)
  return [-146-38*cast,side*(49+50*cast),side*(-252+504*along)]
}
export function lighter(t){
  const u=cycle(t+92,519)
  const run=cubic((u-93)/167)-cubic((u-281)/196)
  return [-154-483*run,-10-59*run,67+113*run]
}
// Conservative clearances in the carrier frame. The cargo aisle is
// traversable. Four short-lived craft and load keep-outs follow their
// actual positions rather than blocking the full flight corridor.
export function convoyGap(pos,t){
  const [x,y,z]=pos,rho=Math.hypot(x,y),range=Math.hypot(rho,z)
  if(range>2800)return range-1240
  const X=Math.abs(x),Y=Math.abs(y)
  let d=1e5
  const hull=(a,b,c)=>{d=Math.min(d,box(a,b,c))}
  const beam=(x0,y0,z0,w,h,l)=>hull(Math.abs(x-x0)-w,Math.abs(y-y0)-h,Math.abs(z-z0)-l)
  const drum=(r,z0,h)=>hull(rho-r,Math.abs(z-z0)-h,-1e5)
  // Armoured prow, raised citadel, lidar pods and inset instrument mast.
  beam(0,-9,760,71,81,51)
  beam(0,7,916,110,127,116)
  beam(0,15,1066,101,125,35)
  beam(0,5,1110,81,94,53)
  beam(0,-29,1166,47,51,21)
  beam(0,118,890,71,62,123)
  beam(-26,181,930,26,23,42)
  beam(-64,169,886,51,21,51)
  beam(-17,171,889,8,27,23)
  beam(0,49,1076,96,59,48)
  beam(0,46,1127,59,47,37)
  beam(0,-29,1184,26,26,4)
  hull(X-101,Math.abs(y+79)-28,Math.abs(z-1043)-45)
  drum(42,557,202)
  for(const s of [-1,1]){
    const radius=s<0?202:164,centre=532+s*105
    const arc=Math.PI/4
    const a=cycle(Math.atan2(-x,y)-s*Math.sqrt(8.56/radius)*t+arc/2,arc)-arc/2
    const central=Math.abs(z-centre)
    drum(63,centre,55)
    hull(Math.abs(rho-radius)-23,central-35,-1e5)
    hull(Math.abs(rho*Math.cos(a)-radius/2)-radius/2,Math.abs(rho*Math.sin(a))-45,central-40)
    beam(0,0,338*s,105,98,35)
    beam(-15,77*s,0,112,23,344)
    beam(-4,36*s,0,20,16,307)
    const phase=cycle(t+47*s,184)
    const slideZ=-237+474*(cubic((phase-8)/74)-cubic((phase-99)/74))
    const lower=11+9*(cubic((phase-82)/6)-cubic((phase-91)/6))
    beam(-69,50*s,slideZ,30,18,12)
    beam(-68,(48-lower)*s,slideZ,18,13,9)
    d=Math.min(d,length(sub(pos,escort(t,s)))-11.6)
  }
  beam(39,0,0,49,74,336)
  // Service arms remain on the far side of the transfer aisle. Each
  // of the four tug sockets has a dedicated nose pad at x = -136.779.
  hull(Math.abs(x+111)-27,Math.abs(Y-63)-22,Math.abs(Math.abs(z)-252)-8)
  beam(-130,-10,67,5.9,7.5,24)
  beam(-128.4,-41,67,4.24,36,22)
  beam(-111,-76,67,20,10,23)
  beam(-663,-69,180,9,8,24)
  beam(-707,-69,180,43,29,55)
  hull(Math.abs(x+720)-28,Math.abs(y+69)-58,Math.abs(Math.abs(z-180)-49)-26)
  hull(Math.abs(x+720)-12,Math.abs(y+69)-49,Math.abs(Math.abs(z-180)-106)-39)
  beam(-720,-69,180,5,50,53)
  beam(-703,-69,180,24,44,55)
  beam(...lighter(t),21,15,64)
  drum(139,-512,157)
  drum(94,-786,144)
  for(const s of [-1,1])for(const q of [-1,1]){
    const a=q*(s<0?2.54:.6016),c=Math.cos(a),u=Math.sin(a)
    hull(Math.abs(c*x+u*y)-11,Math.abs(c*y-u*x-251)-219,Math.abs(z+782)-99)
  }
  drum(135,-964,51)
  drum(48,-1060,65)
  const arc=Math.PI/3
  const angle=cycle(Math.atan2(-x,y)-.231+arc/2,arc)-arc/2
  hull(Math.abs(rho*Math.cos(angle)-94)-48,Math.abs(rho*Math.sin(angle))-48,Math.abs(z+1085)-83)
  hull(Math.abs(rho*Math.cos(angle)-126)-37,Math.abs(rho*Math.sin(angle))-25,Math.abs(z+991)-70)
  return d
}
export function supply(t){
  const c=cycle(t+112,192)
  const outbound=cubic((48.5-Math.abs(c-97.5))/37)
  return [192,0,-309.44-693*outbound]
}
export function visitor(t,i){
  const a=TAU*(.125+.25*i),phase=cycle(t+44*i,176)
  const u=clamp((56-Math.abs(phase-88))/46)
  const drift=.5-.5*Math.cos(Math.PI*u)
  return [-142*Math.cos(a),142*Math.sin(a),-257.25-357*drift]
}
export function envelope(pos,t=0){
  const [x,y,z]=pos,rho=Math.hypot(x,y),depth=Math.abs(z)
  const range=Math.hypot(rho,z)
  if(range>12000)return range-1052
  // Ring, central rotary bearing and the stepped pressure chambers.
  let d=Math.min(box(Math.abs(rho-837)-64,depth-78,-1e5),box(rho-139,depth-102,-1e5),
      box(rho-96,depth-142,-1e5),box(rho-72,depth-233,-1e5),box(rho-49,depth-307,-1e5),
      box(rho-40,depth-346,-1e5))
  if(depth<400){
    // Adjacent spokes repeat at 60 degrees in the rotating frame.
    const delta=cycle(Math.atan2(y,x)-TAU*t/60+TAU/12,TAU/6)-TAU/12
    const a=rho*Math.cos(delta),b=Math.abs(rho*Math.sin(delta))
    d=Math.min(d,box(Math.abs(a-451)-368,b-31,depth-22),
      box(Math.abs(a-689)-127,b-76,depth-17),
      box(Math.abs(a-195)-116,b-16,depth-38))
    // Four stationary berths per face, separated from the rotary seal.
    const l=cycle(Math.atan2(y,x),TAU/4)-TAU/8
    const u=rho*Math.cos(l),v=Math.abs(rho*Math.sin(l))
    d=Math.min(d,box(Math.abs(u-116)-64,v-24,Math.abs(depth-203)-46))
    const ca=Math.cos(.218),sa=Math.sin(.218),ax=Math.abs(x*ca-y*sa),ay=Math.abs(y*ca+x*sa)
    d=Math.min(d,box(ax-561,ay-14,Math.abs(z-319)-15),box(Math.abs(ax-354)-195,ay-235,Math.abs(z-319)-17))
    d=Math.min(d,box(Math.abs(x-142)-112,Math.abs(y)-24,Math.abs(z+287)-19))
  }
  // Visitors use axial lanes over the fixed berths. Outbound travel
  // is eased to a stop before the transfer arm engages.
  const carrier=supply(t)
  const local=Math.abs(x-192)
  d=Math.min(d,box(local-32,Math.abs(y)-7,Math.abs(z-carrier[2])-8.4),
    box(local-11,Math.abs(y-6)-11,Math.abs(z+298)-15),
    box(local-33,Math.abs(y-19)-10,Math.abs(z+1002.44)-15),
    box(local-38,Math.abs(y-20)-24,Math.abs(z+1026.44)-11),
    box(local-38,Math.abs(y-40)-2,Math.abs(z+1023.44)-14),
    box(local-3,Math.abs(y-10)-5,Math.abs(z+1002.44)-6),
    box(Math.abs(rho-42)-17,Math.abs(z+462)-163,-1e5),
    box(rho-56,Math.abs(z+618)-29,-1e5))
  for(let i=0;i<4;i++){
    const a=TAU*(.125+.25*i)
    const u=-x*Math.cos(a)+y*Math.sin(a),v=x*Math.sin(a)+y*Math.cos(a)
    d=Math.min(d,length(sub(pos,visitor(t,i)))-12,
      Math.hypot(x-142*Math.cos(a),y-142*Math.sin(a),z-258)-12,
      box(Math.abs(u-142)-22,Math.abs(v-14)-14,Math.abs(z+614.25)-26),
      box(Math.abs(u-93)-59,Math.abs(v-10)-15,Math.abs(z+610)-16))
  }
  return Math.min(d,convoyGap(convoyLocal(pos),t))
}
export function stationGap(pos,t){
  const range=Math.hypot(...sub(pos,meridianCentre))
  if(range>.012)return range-.001052
  const gap=envelope(localOrbit(pos),t)*1e-6
  const vessel=length(sub(pos,seam))
  const fade=Math.min(cubic((range-.004)/.008),cubic((vessel-.00165)/.006))
  return gap+(range-.001052-gap)*fade
}
// A variable-speed manual pass. Keep fine control close to pressure
// skins, then recover planetary flight as the yard falls behind.
export function stationSpeed(p,requested){
  const d=Math.max(0,p.alt*1e6-shipRadius)
  const near=4.75+.194*d+.577*Math.max(0,d-1280)
  const speed=Math.min(requested,(5.+d*1.35)*1e-6,near*1e-6+requested*cubic((d-8000)/345000))
  const v=length(p.velocity)
  if(v>5*speed)p.velocity=scale(p.velocity,5*speed/v)
  return speed
}

// Cruise is set by the scale of the yard. Only a predicted intercept
// with the moving machinery brakes the closing axis. A pass beside the
// hull is no longer subject to the gap to the nearest pressure skin.
export function yardCourse(p,speed){
  const q=localOrbit(p.pos)
  const range=Math.max(0,Math.min(length(q)-1300,length(convoyLocal(q))-1500))
  const local=(156+range*1.14)*1e-6
  speed=Math.min(speed,local+(speed-local)*cubic((range-8000)/344000))
  const yard={speed}
  if(range>16000)return yard
  yard.predict=(dir,horizon,velocity)=>{
    const ray=[dot(dir,rail),dot(dir,north),dot(dir,axis)]
    const pad=shipRadius+.2
    let dist=0
    for(let i=0;i<10&&dist<horizon;i++){
      const sample=slide(q,ray,dist)
      const t=p.instrumentTime+Math.min(1.2,dist/velocity)
      const gap=envelope(sample,t)-pad
      if(gap<.15||gap<.15*dist){
        const n=[0,1,2].map(j=>{
          const v=sample.slice()
          v[j]+=.05
          return envelope(v,t)-gap-pad
        })
        if(length(n)<1e-6)return
        const normal=unit(n)
        const closing=-dot(normal,ray)
        if(closing>.025)return {normal:localVector(normal),distance:dist+Math.max(0,gap)/closing}
        // Continue past a nearby parallel face to check what lies ahead.
        dist+=Math.max(1,Math.min(9,horizon*.06))
      }else dist+=Math.max(.15,.83*gap)
    }
  }
  return yard
}
export function clearStation(p,prior,t,dt){
  // A fast approach can cross either object between ticks. Enter the
  // first protected sphere before resuming the precise local sweep.
  const v=sub(p.pos,prior),vv=dot(v,v)
  let root=Infinity,detailed=false
  for(const [centre,r] of [[meridianCentre,.0015],[seam,.0016]]){
    const from=sub(prior,centre)
    if(length(from)<=r){detailed=true;break}
    const projection=dot(from,v)
    if(vv<1e-22||projection>=0)continue
    const along=-projection/vv
    const nearest=slide(from,v,along)
    const lengthSq=dot(nearest,nearest)
    if(lengthSq>r*r)continue
    const entry=along-Math.sqrt(Math.max(0,r*r-lengthSq)/vv)
    if(entry<1)root=Math.min(root,entry)
  }
  if(!detailed){
    if(root<1){
      p.pos=slide(prior,v,clamp(root+1.e-10))
      p.velocity=scale(unit(v),.000171)
    }
    return
  }
  const pad=shipRadius+.2
  const start=localOrbit(prior)
  let point=localOrbit(p.pos)
  const step=Math.hypot(...sub(start,point))
  if(step>.9&&step<5000){
    // Sweep instead of checking only the endpoint. The velocity bound
    // includes the 94 m/s outer rim, including at the frame boundary.
    const delta=sub(point,start)
    for(let i=0,amount=0;i<104&&amount<1;i++){
      const q=slide(start,delta,amount)
      const gap=envelope(q,t-(1-amount)*dt)-pad
      if(gap<-.01){point=q;break}
      amount+=Math.max(.32,gap*.84)/(step+dt*94)
    }
  }
  for(let i=0;i<10;i++){
    const gap=envelope(point,t)-pad
    if(gap>=0)break
    const grad=[0,1,2].map(j=>{
      const q=point.slice();q[j]+=.024
      const u=envelope(q,t)
      q[j]-=.048
      return u-envelope(q,t)
    })
    const n=length(grad)>.0001?unit(grad):[0,0,point[2]<0?-1:1]
    point=slide(point,n,.03-gap)
    const world=localVector(n),speed=dot(world,p.velocity)
    if(speed<0)p.velocity=slide(p.velocity,world,-speed)
  }
  p.pos=localPoint(point)
}
export function convoyPath(slot){
  // Coordinates use the same inertial construction frame as the hull.
  // The launch line lies outside the rotating drums and both tugs.
  const y=[0,-1,1,2][slot%4],i=Math.floor(slot/4)
  return {carrier:true,eye:convoyPoint([-420-37*i,191+32*y,1267+19*i]),
    target:convoyPoint([0,16,656]),launch:convoyPoint([-1710-60*i,526+51*y,1934+41*i])}
}
export function dockPath(slot){
  const column=[0,-1,1,2][slot%4],row=Math.floor(slot/4)
  // 31 m separation is retained on the close pass. Every station is
  // east of the moving freighter or above the top of its swept hull.
  const eye=[258+row*32,26+column*31,-353-row*22]
  const target=[193,5,-299]
  const launch=[666+row*42,146+column*48,-1227-row*71]
  return {eye,target,launch}
}
export function dockView(p,a,dt){
  const route=a.dock
  a.time+=dt
  const t=clamp(a.time/7.8)
  const at=cubic(t)
  const eye=mix(route.launch,route.eye,at)
  if(!route.carrier)eye[1]+=82*Math.sin(Math.PI*at)
  const aim=mix(route.carrier?convoyPoint([0,0,0]):[0,0,0],route.target,cubic(t*1.14))
  const view=lookAt(eye,aim)
  p.pos=view.pos
  p.forward=view.forward;p.right=view.right;p.up=view.up
  if(t===1){p.plan=null;p.mode='surface'}
}
