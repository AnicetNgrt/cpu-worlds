// Binoculars: magnification and gaze of one pilot. Off unless PERI_ZOOM=1.
//
// All state sits in plain fields directly on the pilot. Arrays are replaced,
// never changed in place, so a shallow copy of a pilot can be ticked safely.
//   zoom       magnification now, 1 to MAX
//   zoomGoal   magnification wanted, set as soon as the input arrives
//   zoomRate   d ln(zoom) / dt
//   tanHalf0   lens without binoculars. tanHalf = tanHalf0 / zoom
//   gaze       direction of view, null while it is the ship's own
//   gazeUp, gazeDx, gazeDy, gazeTurn
//   gazeBody, gazePoint, gazeRange   the place held in view, in the body's own
//              chart, and its distance (null: sky)
//   gazeHome   [gaze, up] in the ship's axes on the way back, else null
//   gazeWait   seconds until the held place may be measured again
//
// Looking through the binoculars never turns the ship. An autopilot, a lift or
// a walk goes on undisturbed. Steering puts them down.
import {up as CITY_UP} from './tether.mjs'
import {retired} from './retirement.mjs'
import {forestDistrict} from './settlements.mjs'
import {existsSync,readFileSync} from 'node:fs'
import {pathToFileURL} from 'node:url'
const release=(()=>{
  if(!process.argv[1]||pathToFileURL(process.argv[1]).href!==new URL('./main.mjs',import.meta.url).href)return false
  const path=new URL('../config.json',import.meta.url)
  if(!existsSync(path))return false
  const {binoculars}=JSON.parse(readFileSync(path,'utf8'))
  if(binoculars===undefined||binoculars===false)return false
  if(binoculars==='landscape100')return 100
  if(binoculars!=='landscape20')throw new Error('Unsupported binoculars profile')
  return true
})()
export const enabled=(process.env.PERI_ZOOM??(release?'1':'0'))==='1'
// PERI_ZOOM_MAX is the highest magnification, 2 to 1000. Without it, or with a
// value that makes no sense, 20: beyond that the renderer still loses towns.
export const limit=(text,safe=20)=>{const n=Number(text);return text?.trim()&&n>=2&&n<=1000?n:safe}
export const MAX=limit(process.env.PERI_ZOOM_MAX,release===100?100:20)
// A limit by what is in view, apart from the controls and with a switch of its
// own. PERI_ZOOM_CLOUDS is the highest magnification towards a gas planet, 1 to
// PERI_ZOOM_MAX; 1 = no zoom there, and the browser says so. Without it: none.
// Reason: renderer G745 needs 5 to 20 times as long for a gas planet under a
// narrower lens. Take the switch away once the renderer no longer does.
export const CLOUDS=(n=>n>=1&&n<MAX?n:MAX)(Number((process.env.PERI_ZOOM_CLOUDS??(release===100?'100':release?'1':'')).trim()||NaN))
// The same towards the elevator city, as a rule for every distance: PERI_ZOOM_CITY is
// how many metres of its nearest part one pixel must cover at least, 1 to 100; 6.5 for
// renderer G745. Without it: no limit. Reason: below about 6 m the renderer builds the
// city's sun shadows as tables, in finer and finer detail as the lens gets narrower.
// Close to the city and inside it those tables are there at 1x already: free again.
export const CITY=(retired&16)?0:(n=>n>=1&&n<=100?n:0)(Number((process.env.PERI_ZOOM_CITY??(release===100?'0':release?'6.5':'')).trim()||NaN))
const CITY_CORE=.009,CITY_LEAST=1.7,CITY_IN=.006,CITY_OUT=.008   // 1000 km; 1.7x is what stays cheap between 8 and 20 km
// The same low over Pelagos, the one body with forests: PERI_ZOOM_GROUND. Without it:
// none. Reason: renderer G745 needs more and more time for trees under a narrower lens.
// It holds everywhere on the ground outside towns and the city, because nothing here
// tells dense forest from open land well enough.
export const GROUND=(n=>n>=1&&n<MAX?n:MAX)(Number(process.env.PERI_ZOOM_GROUND?.trim()||NaN))
const LOW_OVER=.003                    // 1000 km above the ground; opens a quarter higher
const CITY_HIGH=.0078,CITY_WIDE=.0201,CITY_FAR=.128  // 1000 km: above the globe, radius, drawn up to here
const CORNER=Math.hypot(1,16/9)        // half diagonal of the picture over tanHalf
const FREE=2                           // free if the planet is outside the picture from 2x on
const LOW=.5                           // 1000 km: this close, whatever the direction
const GLIDE=1.7                        // ln units per second, just under a held arrow key: 20x to 1x in 1.8 s
const CALM=.3                          // s without a look: the view has settled
const GENTLE=.5                        // s: no limit takes less to pull the lens down
export function gasInView(pos,d,tanHalf,bodies,open=false,up=null,most=FREE){
  // Judged in the picture at the limit itself: every higher magnification shows less than that. What lies
  // outside it can never be seen there. Opens a quarter of that picture later than it closes.
  const lens=tanHalf/Math.max(FREE,most),late=open?0:Math.min(.05,.25*lens),reach=Math.atan(CORNER*lens)+late
  for(const b of bodies)if(b.descent==='clouds'){
    const to=sub(b.pos,pos),r=length(to)
    if(r<b.radius+LOW)return true
    const disc=Math.asin(b.radius/r)
    if(angle(d,to)-disc>=reach)continue
    // The diagonal is only a broad test. A cloud limb entirely beyond
    // any one edge cannot reach the 2x frame, even close to a corner.
    if(up){
      const f=unit(d),x=cross(up,f),n=length(x),h=lens,w=h*16/9
      const z=dot(to,f),rim=r*Math.sin(Math.min(Math.PI/2,disc+late))
      if(n>1e-8&&(Math.abs(dot(to,x))>n*(z*w+rim*Math.hypot(1,w))||
        Math.abs(dot(to,cross(f,x)))>n*(z*h+rim*Math.hypot(1,h))))continue
    }
    // Behind another planet: the gas planet wholly, for example below the horizon, or all of the picture lies on that planet's own ground.
    if(!bodies.some(o=>o!==b&&o.descent==='ground'&&(q=>{const s=length(q),edge=Math.asin(Math.min(1,o.radius/s));return s<r&&(angle(q,to)+disc<edge||angle(q,d)+reach<edge)})(sub(o.pos,pos))))return true
  }
  return false
}
// Would the city be in the picture from 2x on? Closes and opens 3 degrees and 6 km apart.
export function cityInView(pos,d,tanHalf,bodies,open=false){
  if(retired&16)return false
  const b=bodies.find(b=>b.id===0)
  if(!b)return false
  const to=sub(add(b.pos,mul(CITY_UP,b.radius+CITY_HIGH)),pos),r=length(to)
  if(r>CITY_FAR+(open?0:.006))return false
  if(r<=CITY_WIDE)return true
  return angle(d,to)-Math.asin(CITY_WIDE/r)<Math.atan(CORNER*tanHalf/FREE)+(open?0:.05)
}
// The highest lens the rule allows at this distance. No step anywhere on the way in.
export function cityMost(pos,tanHalf,bodies){
  if(retired&16)return MAX
  const b=bodies.find(b=>b.id===0),r=length(sub(add(b.pos,mul(CITY_UP,b.radius+CITY_HIGH)),pos))
  const pixel=2*tanHalf*(r-CITY_CORE)*1e6/1080,far=clamp(pixel/CITY,Math.min(CITY_LEAST,MAX),MAX)
  const k=clamp((CITY_OUT-r)/(CITY_OUT-CITY_IN),0,1),s=k*k*(3-2*k)
  return far*(MAX/far)**s
}
export function overForest(p,bodies,open=false){
  const b=bodies.find(b=>b.id===0)
  if(!b||p.near!==0||!(p.agl<LOW_OVER*(open?1:1.25)))return false
  const to=sub(p.pos,b.pos),r=length(to)
  if(!(retired&16)&&length(sub(to,mul(CITY_UP,b.radius+CITY_HIGH)))<CITY_WIDE-(open?0:.0003))return false
  return !forestDistrict(mul(to,1e6),r*1e6,open?0:-150)
}
function glide(p,dt,bodies){
  // The magnification changes only when the pilot looks elsewhere or asks for another one, never by itself because a planet has moved.
  // A look counts from the tick after it was applied, so the answer is always for the view it led to. When the last one is over,
  // one more answer without the margin that keeps the lens calm during a turn.
  const wanted=p.zoomGoal!==p.zoomAsk,moved=p.zoomLook===true
  p.zoomAsk=p.zoomGoal;p.zoomLook=false
  let rest=false
  if(wanted||moved)p.zoomCalm=CALM
  else if(p.zoomCalm>0)rest=(p.zoomCalm-=dt)<=0
  const asked=p.zoomGoal<=1||p.zoomTo===undefined||wanted||moved||rest
  const to=asked?allowed(p,bodies,rest):p.zoomTo,before=p.zoomMost??to
  if(p.zoomTo!==to){p.zoomTo=to;p.zoomPace=0}
  if(to>=before){p.zoomMost=Math.min(to,before*Math.exp(GLIDE*dt));p.zoomPace=0;return}
  // Downwards from where the lens really is, so all of the glide is seen.
  const now=p.zoomPace?before:Math.max(to,Math.min(before,p.zoom))
  p.zoomPace||=Math.max(1e-3,Math.min(GLIDE,Math.log(now/to)/GENTLE))
  p.zoomMost=Math.max(to,now*Math.exp(-p.zoomPace*dt))
}
function allowed(p,bodies,exact=false){
  const d=p.gaze??p.forward,why=p.zoomWhy
  const gas=CLOUDS<MAX&&gasInView(p.pos,d,p.tanHalf0,bodies,exact||!why?.includes('gas'),p.gaze?p.gazeUp:p.up,CLOUDS)
  const most=CITY&&cityInView(p.pos,d,p.tanHalf0,bodies,exact||!why?.includes('city'))?cityMost(p.pos,p.tanHalf0,bodies):MAX,city=most<MAX
  const ground=GROUND<MAX&&overForest(p,bodies,exact||!why?.includes('ground'))
  p.zoomWhy=(gas?'gas ':'')+(city?'city ':'')+(ground?'ground':'')
  p.zoomOpen=!p.zoomWhy
  return Math.min(gas?CLOUDS:MAX,most,ground?GROUND:MAX)
}
const OMEGA=14                 // 1/s, critically damped
const FASTEST=14               // ln units per second: 1000x in half a second
const STEER=['KeyW','KeyA','KeyS','KeyD','KeyQ','KeyE','KeyC','Space']
const HELD=['ControlLeft','ControlRight','ShiftLeft','ShiftRight']
const LOOK=['ArrowUp','ArrowDown','ArrowLeft','ArrowRight']

const add=(a,b)=>[a[0]+b[0],a[1]+b[1],a[2]+b[2]]
const sub=(a,b)=>[a[0]-b[0],a[1]-b[1],a[2]-b[2]]
const mul=(a,k)=>[a[0]*k,a[1]*k,a[2]*k]
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
const along=(a,b,t)=>add(a,mul(b,t))
const length=a=>Math.hypot(a[0],a[1],a[2])
const unit=a=>mul(a,1/length(a))
const clamp=(x,a,b)=>Math.max(a,Math.min(b,x))
const side=a=>unit(cross(a,Math.abs(a[1])>.85?[1,0,0]:[0,1,0]))
const spin=(v,n,t)=>{
  const c=Math.cos(t)
  return along(along(mul(v,c),cross(n,v),Math.sin(t)),n,dot(n,v)*(1-c))
}
// Accurate for tiny angles, where acos is not.
const angle=(a,b)=>Math.atan2(length(cross(a,b)),dot(a,b))
const flat=(v,n)=>{const f=along(v,n,-dot(v,n));return length(f)>1e-9?unit(f):side(n)}
const vec=v=>Array.isArray(v)&&v.length===3&&v.every(Number.isFinite)

export function reset(p){
  p.tanHalf0=p.tanHalf=.55
  p.zoom=p.zoomGoal=1
  p.zoomRate=0
  forget(p)
}
function forget(p){
  p.gazeDirty=true
  p.gaze=p.gazeUp=p.gazeBody=p.gazePoint=p.gazeRange=p.gazeHome=null
  p.gazeDx=p.gazeDy=p.gazeTurn=p.gazeWait=0
}
// A restored flight may come from a gateway without binoculars, with the
// switch set differently, or damaged.
export function restore(p){
  if(!enabled){
    if(p.tanHalf0===undefined)return
    p.tanHalf=p.tanHalf0>0&&Number.isFinite(p.tanHalf0)?p.tanHalf0:.55
    for(const k of Object.keys(p))if(/^(zoom|gaze)/.test(k)||k==='tanHalf0')delete p[k]
    return
  }
  const ok=p.tanHalf0>0&&p.tanHalf0<4&&p.zoom>=1&&p.zoom<=1000&&p.zoomGoal>=1&&p.zoomGoal<=1000&&
    Number.isFinite(p.zoomRate)&&(p.gaze===null||vec(p.gaze)&&vec(p.gazeUp)&&length(p.gaze)>.9)&&
    (p.gazePoint===null||vec(p.gazePoint)&&Number.isInteger(p.gazeBody))
  if(!ok)return reset(p)
  if((retired&8)&&p.gazeBody===5){
    // Retain the optical direction, then range the newly visible surface.
    p.gazeBody=p.gazePoint=p.gazeRange=null
    p.gazeDirty=true
  }
  for(const k of ['zoomMost','zoomOpen','zoomWhy','zoomTo','zoomPace','zoomAsk','zoomLook','zoomCalm'])delete p[k]
  // The limit may have been lowered since.
  if(p.zoom>MAX||p.zoomGoal>MAX){p.zoom=Math.min(p.zoom,MAX);p.zoomGoal=Math.min(p.zoomGoal,MAX);p.zoomRate=0}
  p.gazeDx=p.gazeDy=p.gazeTurn=p.gazeWait=0
  p.gazeHome=null
  p.tanHalf=p.tanHalf0/p.zoom
}

// Called with every control message. Returns the message the flight controls
// should see: while the binoculars are up it has no look and no steering.
export function input(p,msg){
  if(p.tanHalf0===undefined)reset(p)
  if(msg.pause===true){p.gazeDx=p.gazeDy=p.gazeTurn=0;return msg}
  if(typeof msg.zoom==='number'&&Number.isFinite(msg.zoom))p.zoomGoal=clamp(msg.zoom,1,MAX)
  const keys=Array.isArray(msg.keys)?msg.keys.slice(0,20):null
  if(keys?.some(k=>STEER.includes(k)))p.zoomGoal=1
  if(p.zoomGoal<=1){p.gazeDx=p.gazeDy=p.gazeTurn=0;return msg}
  const next={...msg}
  if(Number.isFinite(msg.dx))p.gazeDx=clamp(p.gazeDx+msg.dx,-Math.PI,Math.PI)
  if(Number.isFinite(msg.dy))p.gazeDy=clamp(p.gazeDy+msg.dy,-Math.PI,Math.PI)
  delete next.dx;delete next.dy;delete next.lookMs;delete next.lookEdge
  if(keys){
    p.gazeTurn=Number(keys.includes('ArrowRight'))-Number(keys.includes('ArrowLeft'))
    next.keys=keys.filter(k=>!LOOK.includes(k)&&!HELD.includes(k))
  }
  return next
}

function lens(p,dt){
  const to1=Math.min(p.zoomGoal,p.zoomMost??MAX),goal=Math.log(to1)
  let x=Math.log(p.zoom)-goal,v=p.zoomRate
  if(x===0&&v===0)return
  for(let left=dt;left>1e-9;){
    const h=Math.min(left,1/120)
    left-=h
    // Exact solution of a critically damped spring over h.
    const e=Math.exp(-OMEGA*h),c=v+OMEGA*x
    let to=(x+c*h)*e,rate=(v-OMEGA*c*h)*e
    if(Math.abs(to-x)>FASTEST*h){to=x+Math.sign(to-x)*FASTEST*h;rate=Math.sign(to-x)*FASTEST}
    x=to;v=rate
  }
  if(Math.abs(x)<1e-4&&Math.abs(v)<2e-3){p.zoom=to1;p.zoomRate=0}
  else{
    p.zoom=Math.exp(x+goal);p.zoomRate=v
    if(p.zoom<1||p.zoom>MAX){p.zoom=clamp(p.zoom,1,MAX);p.zoomRate=0}
  }
  p.tanHalf=p.tanHalf0/p.zoom
}

// Distance to what is in the middle of the picture: terrain or a body's outline.
// Buildings, trees, ships and people are not in it. Distances in 1000 km.
export function sight(pos,d,bodies,height){
  let best=null
  for(const b of bodies){
    if((retired&8)&&b.id===5)continue
    const o=sub(pos,b.pos),along0=dot(o,d),r=length(o)
    const lane=Math.sqrt(Math.max(0,r*r-along0*along0))
    const sphere=R=>{
      const q=(R-lane)*(R+lane)
      if(q<0)return null
      const s=Math.sqrt(q),t=r>R?-along0-s:-along0+s
      return t>0?t:null
    }
    let t=null
    if(height&&b.descent==='ground'&&r<b.radius+.2){
      // Near the ground: walk outwards in growing steps and close in on the
      // first crossing. A thin peak between two steps can be missed.
      const gap=s=>{const q=along(o,d,s);return length(q)-b.radius-height(b.id,q)}
      const end=Math.max(0,-along0)+Math.sqrt(Math.max(0,(b.radius+.018)**2-lane*lane))
      let a=0,s=Math.min(2e-6,end)
      for(let i=0;i<40&&end>0;i++){
        if(gap(s)<0){
          // A river or cave can place the eye inside this coarse surface.
          // Bisect only an entrance, never the segment from inside to inside.
          if(a===0&&gap(0)<=0)break
          for(let k=0;k<14;k++){const m=(a+s)/2;if(gap(m)<0)s=m;else a=m}
          t=s
          break
        }
        if(s>=end)break
        a=s;s=Math.min(end,s*1.5)
      }
    }else{
      t=sphere(b.radius)
      if(t!==null&&height&&b.descent==='ground')for(let k=0;k<4;k++){
        const next=sphere(b.radius+height(b.id,along(o,d,t)))
        if(next===null)break
        t=next
      }
    }
    if(t!==null&&(!best||t<best.range))best={range:t,id:b.id}
  }
  return best
}

// world: {bodies(), toBody(id,point), fromBody(id,point), height(id,offset),
//         vertical(): unit vector or null}
export function step(p,dt,world){
  if(p.tanHalf0===undefined)reset(p)
  if(!(dt>0&&Number.isFinite(dt)))return
  dt=Math.min(.1,dt)
  if(CITY||Math.min(CLOUDS,GROUND)<MAX)glide(p,dt,world.bodies())
  lens(p,dt)
  const up=p.zoomGoal>1
  if(!up){
    if(p.gaze)home(p,dt)
    return
  }
  p.gazeHome=null
  if(!p.gaze){p.gaze=p.forward;p.gazeUp=p.up;p.gazeWait=0;p.gazeRange=null}
  // Stay on the same place while the ship, the lift or the planet moves.
  if(p.gazePoint){
    const to=sub(world.fromBody(p.gazeBody,p.gazePoint),p.pos),range=length(to)
    if(range>1e-9){p.gaze=mul(to,1/range);p.gazeRange=range}
  }
  const n=world.vertical()
  if(n){
    const k=-Math.expm1(-3*dt),mixed=add(mul(p.gazeUp,1-k),mul(n,k))
    p.gazeUp=length(mixed)>1e-6?unit(mixed):n
  }
  const yaw=p.gazeDx+p.gazeTurn*dt*1.45/p.zoom,pitch=p.gazeDy
  p.gazeDx=p.gazeDy=0
  p.gazeWait=Math.max(0,p.gazeWait-dt)
  if(yaw||pitch){
    let f=spin(p.gaze,p.gazeUp,yaw),u=p.gazeUp
    if(pitch){
      const right=unit(cross(flat(u,f),f)),high=Math.PI/2-angle(f,u),cap=Math.PI/2-.006
      const limited=n?clamp(pitch,Math.min(0,high-cap),Math.max(0,high+cap)):pitch
      f=spin(f,right,limited)
      if(!n)u=spin(u,right,limited)
    }
    p.gaze=unit(f);p.gazeUp=unit(u);p.zoomLook=true
    // Keep the distance while turning. Measure at most ten times a second.
    if(p.gazePoint)p.gazePoint=world.toBody(p.gazeBody,along(p.pos,p.gaze,p.gazeRange))
    p.gazeDirty=true
  }
  if(p.gazeWait<=0&&(p.gazeDirty!==false)){
    const hit=sight(p.pos,p.gaze,world.bodies(),world.height)
    p.gazeBody=hit?hit.id:null
    p.gazeRange=hit?hit.range:null
    p.gazePoint=hit?world.toBody(hit.id,along(p.pos,p.gaze,hit.range)):null
    p.gazeDirty=false
    p.gazeWait=.1
  }
}
// Down again: back to the ship's nose, slowly while the picture is still
// narrow, so the way back is seen in the wide picture. The rest of the angle
// fades in the ship's own axes, so it also ends while an autopilot turns.
function home(p,dt){
  p.gazePoint=p.gazeBody=p.gazeRange=null
  p.gazeDirty=true
  const f=p.forward,r=unit(cross(p.up,f)),u=cross(f,r)
  const into=v=>[dot(v,r),dot(v,u),dot(v,f)],out=v=>add(add(mul(r,v[0]),mul(u,v[1])),mul(f,v[2]))
  const [g,h]=p.gazeHome??[into(p.gaze),into(p.gazeUp)],nose=[0,0,1],top=[0,1,0]
  const a=angle(g,nose),b=angle(flat(h,g),flat(top,g))
  if(p.zoom===1&&a<5e-4&&b<5e-3){p.gaze=p.gazeUp=p.gazeHome=null;return}
  const k=-Math.expm1(-dt*16/(1+Math.log2(p.zoom)))
  let axis=cross(g,nose)
  axis=length(axis)>1e-12?unit(axis):side(g)
  const mixed=add(mul(h,1-k),mul(top,k))
  p.gazeHome=[unit(spin(g,axis,a*k)),length(mixed)>1e-6?unit(mixed):top]
  p.gaze=unit(out(p.gazeHome[0]));p.gazeUp=unit(out(p.gazeHome[1]))
}
// The speed behind the picture's motion blur. It fades out from 1x to 2x
// instead of switching off, and is exactly the ship's own at 1x.
export function shutter(p){
  if(p.zoom<=1||!p.shutter)return p.shutter
  const k=Math.max(0,1-Math.log2(p.zoom)),s=k*k*(3-2*k)
  return s>0?mul(p.shutter,s):[0,0,0]
}
// Is every number of this player's view a number? A worker finds no edge in any other view and draws a single strip of it for minutes.
export const sound=p=>Number.isFinite(p.tanHalf)&&[p.pos,p.forward,p.up,p.right,p.gaze,p.gazeUp].every(v=>!v||v.every(Number.isFinite))
// The camera for one picture. The pilot keeps the ship's own axes.
export function axes(p){
  if(!enabled||!p.gaze)return p
  const forward=p.gaze,up0=flat(p.gazeUp,forward),right=unit(cross(up0,forward))
  // Motion blur follows the ship's speed. A held view turns against it, so
  // blur would smear exactly what the eye rests on.
  return {...p,forward,right,up:cross(forward,right),shutter:shutter(p)}
}
export const fields=p=>enabled&&p.zoom!==undefined?
  {zoom:p.zoom,zoomGoal:p.zoomGoal,tanHalf0:p.tanHalf0,zoomRange:p.gazeRange,zoomMax:p.zoomOpen===false?p.zoomMost:MAX,
    ...(p.zoomWhy?{zoomLimit:p.zoomTo,zoomWhy:p.zoomWhy.includes('gas')&&p.zoomTo===CLOUDS?'gas':'place'}:null)}:null
