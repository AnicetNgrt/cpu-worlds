// Gate Bridge, Pelagos. The renderer and this guard use the same landing knots.
// This route is independent of the retired cities, coaches and their schedules.
import {readFileSync,existsSync} from 'node:fs'
import {NEIGHBOURS} from './civ-course.mjs'
import {join,basename} from 'node:path'
import {createHash} from 'node:crypto'

const origin=[-7990578.578036,304877.845780,6017770.697815]
const xAxis=[-.548207777368052,-.449712501370840,-.705143176201800]
const yAxis=[-.798435876256000,.030464053080659,.601308650342910]
const zAxis=[.248934498092358,-.892653688493293,.375767225924275]
const axes=[xAxis,yAxis,zAxis]
export const pavement=3172.919921875
const centre=origin.map((v,i)=>v+pavement*yAxis[i])
const abs=Math.abs,max=Math.max,min=Math.min,sqrt=Math.sqrt
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const sub=(a,b)=>[a[0]-b[0],a[1]-b[1],a[2]-b[2]]
const length=a=>sqrt(dot(a,a))
const add=(a,b,k)=>[a[0]+k*b[0],a[1]+k*b[1],a[2]+k*b[2]]
export const fromGate=(body,p)=>body.pos.map((v,i)=>v+1e-6*(centre[i]+p[0]*xAxis[i]+p[1]*yAxis[i]+p[2]*zAxis[i]))
const relative=(body,pos)=>[1e6*(pos[0]-body.pos[0]),1e6*(pos[1]-body.pos[1]),1e6*(pos[2]-body.pos[2])]
export const toGate=(body,pos)=>{const a=sub(relative(body,pos),centre);return [dot(a,xAxis),dot(a,yAxis),dot(a,zAxis)]}

const signature=b=>createHash('sha256').update(b).digest('hex')
function requireMatch(ok,what){if(!ok)throw new Error('Gate Bridge tram: '+what)}
const checked=(dir,file,hash)=>{
  const data=readFileSync(join(dir,file))
  requireMatch(signature(data)===hash,'unexpected '+file)
  return data
}
export function landing(dir){
  // The air-flights.hpp interpolation is clamped at both ends of this one flight.
  checked(dir,'lanes.tab','a6efbcb07583a0969bd1fa30a737249f14bd08a89965df552ef7b81558709467')
  checked(dir,'flights.tab','b591804b1912b7ca1a3f7410e24f28a9b792860f176c744245cf38a67b3c5305')
  const b=checked(dir,'flights.bin','8a4ea47b703eaf6001caf81118dbc6c617c46f6a7c36ff03d65a9291b4382488')
  const x=new Float64Array(721)
  for(let i=0;i<721;i++)x[i]=b.readFloatLE(i*16)
  return t=>{
    const s=t-180*Math.floor(t/180),w=s/180*720,j=min(719,Math.floor(w)),e=w-j
    const a=x[max(0,j-1)],b=x[j],c=x[j+1],d=x[min(720,j+2)]
    return b+e*(.5*(c-a)+e*(a-2.5*b+2*c-.5*d+e*(1.5*(b-c)+.5*(d-a))))
  }
}

// The 18.72 m car has half-width 1.33. Keep the walking shell (.65 + .20)
// outside it, plus 2 cm for interpolation, float geometry and contact ties.
// The upper limit includes the pilot's legs. Never pull a jump back to earth.
const X=10.23,Z=2.20,Y0=-.81,Y1=5.46,EXIT=2.52,PACE=2.65
const POST_X=214, POST_Z=-2.6
const inside=(p,x)=>abs(p[0]-x)<=X&&abs(p[2])<=Z&&p[1]>=Y0&&p[1]<=Y1
const within=p=>abs(p[0])<=250&&abs(p[2])<=5&&p[1]>=.94&&p[1]<=6
const tie=(p,v)=>v===0?(p.id%2===0?-1:1):Math.sign(v)
const protectedPilots=new WeakSet()
export const atGate=p=>protectedPilots.has(p)

// Clip the relative pilot segment against the car. A substep is at most
// .1 s, so even 1.6 m/s² changes the linear chord by at most 2 mm.
export function contact(a,b,x0,x1,xRadius=X){
  let enter=0,leave=1
  for(let k=0;k<3;k++){
    const l=k===0?-xRadius:k===1?Y0:-Z,h=k===0?xRadius:k===1?Y1:Z
    const s=k?a[k]:a[0]-x0,e=k?b[k]:b[0]-x1
    if(s<l&&e<l||s>h&&e>h)return Infinity
    const d=e-s
    if(abs(d)<1e-12)continue
    let u=(l-s)/d,v=(h-s)/d
    if(u>v){const r=u;u=v;v=r}
    enter=max(enter,u);leave=min(leave,v)
    if(enter>leave)return Infinity
  }
  return enter
}

const dist2=(u,v)=>{
  const d=sub(v,u),r=dot(d,d)
  const h=r>1e-16?min(1,max(0,-dot(u,d)/r)):0
  const p=add(u,d,h)
  return dot(p,p)
}

// A correction must pass through the original walking walls without
// touching a post, including on the very first frame after a handoff.
function openStep(city,start,end){
  const delta=sub(end,start),s=length(delta)
  const r=min(.85,max(.65,(city.nearest(start,.86)?.gap??.86)-1e-5))
  if((city.nearest(end,r+.0001)?.gap??1)<r)return false
  if(s<1e-8)return true
  const hit=city.course(start,{hull:[[0,0,0,r]],margin:0}).predict(delta.map(v=>v/s),s,1)
  return !hit||hit.distance>=s+1e-7
}
function laneBusy(a,b){
  if(min(a[1],b[1])>3.9)return false
  for(const x of [-POST_X,POST_X]){
    const p=[a[0]-x,0,a[2]-POST_Z],q=[b[0]-x,0,b[2]-POST_Z]
    if(dot(p,p)<1.07**2&&dot(q,q)<dot(p,p)-1e-8)return true
    if(dist2(p,q)<min(dot(p,p),1.07**2)-1e-9)return true
  }
  return false
}

// Returns true only if a position or speed was corrected. No new fields
// enter saved players, wire packets or handoffs.
export function makeGate({body,position,walls,here,space}){
  const history=new WeakMap()
  const stats={nudges:0,stops:0,rescues:0,blocked:0}
  const hub=fromGate(body,[0,0,0])
  function protect(p,old,sector,dt,others,time){
    if(p.near!==0||p.outer||!here(p,0)){
      protectedPilots.delete(p);history.delete(p);return false
    }
    const now=p.pos,from=sector===p.sector?old:now
    // Cheap same-side rejection includes high-speed flights through both ends.
    for(let i=0;i<3;i++){
      const d=now[i]-hub[i],q=from[i]-hub[i]
      if(d>.00032&&q>.00032||d<-.00032&&q<-.00032){
        protectedPilots.delete(p);history.delete(p);return false
      }
    }
    const a=toGate(body,from),b=toGate(body,now)
    if((a[1]>7&&b[1]>7)||(a[1]<-2&&b[1]<-2)||
       a[2]>6&&b[2]>6||a[2]<-6&&b[2]<-6||
       a[0]>250&&b[0]>250||a[0]<-250&&b[0]<-250){
      protectedPilots.delete(p);history.delete(p);return false
    }
    protectedPilots.add(p)
    const previous=history.get(p)
    const elapsed=previous?time-previous.time:dt
    const span=elapsed>0&&elapsed<=.1000001?elapsed:0
    history.set(p,{time,from})
    const t=Number.isFinite(time)?time:NaN
    const x0=position(t-span),x1=position(t)
    const invalid=!Number.isFinite(x0+x1)
    const hit=invalid?contact(a,b,0,0,220+X):contact(a,b,x0,x1)
    // Escaping a conflict can take a full crossing if a stop sign or
    // another person blocks the nearer side. Reserve that time early.
    const lead=.36+(EXIT+min(Z,abs(b[2])))/PACE
    const forecast=span===0&&previous&&elapsed===0?x1:position(t+lead)
    // A head-on pilot can close much faster than the motor alone.
    const vx=dt>0?(b[0]-a[0])/dt:0
    const hereX=b[0]-x1,thenX=b[0]+vx*lead-forecast
    const ahead=invalid||min(hereX,thenX)<=X+.015&&max(hereX,thenX)>=-X-.015
    const danger=ahead&&(!invalid||abs(b[0])<=220+X)&&abs(b[2])<EXIT-1e-6&&b[1]>=Y0&&b[1]<=Y1
    if(!danger&&!Number.isFinite(hit))return false
    const start=relative(body,from),city=walls(0,start)
    const wanted=sub(b,a)
    const inside0=invalid?abs(a[0])<=220+X&&abs(a[2])<=Z&&a[1]>=Y0&&a[1]<=Y1:inside(a,x0)
    const moving=span>0&&dt>0
    const amount=moving?PACE*min(dt,.1):0
    // Use this tick's actual chord for an already advanced neighbour.
    // The pilot who moves second tests both chords, as in flight.mjs.
    let peers
    function clearOfPeers(end){
      if(!others.length)return true
      if(!peers){
        peers=[]
        for(const q of others){
          if(q===p||q.sector!==p.sector||!q.pos)continue
          const leg=history.get(q),pre=leg?.time===time?leg.from:q.pos
          const u=sub(from,pre).map(v=>v*1e6)
          const gap=.5*(space(p)+space(q))*1e6
          peers.push([u,q.pos,min(dot(u,u),gap*gap)])
        }
      }
      for(const [u,q,m] of peers){
        const v=sub(end,q).map(x=>x*1e6)
        if(dist2(u,v)<m-1e-6)return false
      }
      return true
    }
    function commit(q,kind){
      if(!within(q)||!city||laneBusy(a,q))return false
      if(!invalid){
        if(inside(q,x1))return false
        if(!inside0&&Number.isFinite(contact(a,q,x0,x1)))return false
        if(inside0){
          // A pilot in the 2 cm guard band is still clear of the actual
          // shell. Keep that separating face throughout the correction.
          const front=abs(a[0]-x0)>10.21,side=abs(a[2])>2.18,over=a[1]>5.30
          if((front||side||over)&&!(front&&Math.sign(a[0]-x0)*(q[0]-x1)>X||
             side&&Math.sign(a[2])*q[2]>Z||over&&q[1]>Y1))return false
        }
      }else if(!inside0&&contact(a,q,0,0,220+X)!==Infinity||
                inside0&&abs(q[2])<=Z&&q[1]<=Y1)return false
      const end=fromGate(body,q)
      if(!clearOfPeers(end)||!openStep(city,start,relative(body,end)))return false
      const direction=sub(q,b)
      let velocity=p.velocity
      for(let i=0;i<3;i++){
        const d=dot(velocity,axes[i])
        if(direction[i]*d<0&&abs(direction[i])>1e-7)velocity=add(velocity,axes[i],-d)
      }
      p.velocity=velocity
      p.pos=end
      const path=sub(end,from),scale=dt>0&&kind!=='rescues'?1/dt:0
      p.shutter=path.map(v=>v*1e6*scale)
      p.speed=length(path)*scale
      if(p.mode==='approach')p.motion=path.map(v=>v*scale)
      stats[kind]++
      return true
    }

    // A fast approach, descent or leap may cross the whole car in one
    // step. Keep the longest safe fraction, including the vertical part.
    if(!inside0&&hit<Infinity){
      const cut=max(0,hit-.012/max(.01,length(wanted)+abs(x1-x0)))
      const q=add(a,wanted,cut)
      if(abs(q[2])>Z||q[1]>Y1||abs(a[0]-x0)>X+1){
        if(commit(q,'stops'))return true
      }
    }
    // A person who is already outside may wait at the edge instead of
    // being pulled toward the track. Preserve jumps and parallel travel.
    if(!inside0&&abs(a[2])>=EXIT&&danger){
      if(commit([b[0],b[1],Math.sign(a[2])*EXIT],'stops'))return true
    }
    if(inside0&&a[1]>5.30){
      const high=min(6,max(b[1],Y1+.03))
      if(commit([b[0],high,b[2]],'stops')||commit([a[0],high,a[2]],'stops'))return true
    }
    const sign=tie(p,abs(a[2])>.015?a[2]:wanted[2])
    if(!invalid&&moving&&abs(a[0]-x0)>10.21&&abs(a[0]-x1)<=X+.05&&abs(a[2])<Z){
      // A late arrival directly at a moving front can require a brief
      // step with it while clearing the track. Stay on that end's side.
      const x=x1+Math.sign(a[0]-x0)*(X+.055)
      for(const side of [sign,-sign]){
        const z=side*min(EXIT,side*a[2]+amount)
        if(commit([x,b[1],z],'nudges')||commit([x,a[1],z],'nudges'))return true
      }
    }
    if(!inside0&&moving&&danger&&!invalid){
      for(const side of [sign,-sign]){
        const end=min(EXIT,side*a[2]+amount)
        const z=side*end
        if(abs(abs(a[0])-POST_X)<1.15&&side<0&&a[2]>-2)continue
        // Reserve the moving end of the car until the side step has
        // cleared it. A fast head-on pilot brakes instead of jumping aside.
        const future=position(t+.18+max(0,EXIT-end)/PACE)
        const safeX=a[0]>=x0?max(b[0],min(a[0],max(x1,future)+X+.08)):
          min(b[0],max(a[0],min(x1,future)-X-.08))
        if(commit([safeX,b[1],z],'nudges')||commit([a[0],b[1],z],'nudges'))return true
      }
    }
    if(!inside0&&hit===Infinity&&!invalid)return false
    // First appearance, changed time, or a stale saved pose inside the car.
    // Accept only a directly reachable refuge within the tested deck.
    if(within(a))for(const shift of [0,.45,-.45,1.1,-1.1,2,-2])for(const side of [sign,-sign]){
      if(commit([a[0]+shift,a[1],side*EXIT],'rescues'))return true
    }
    // Never invent an escape through a wall or another pilot.
    p.pos=from;p.velocity=[0,0,0];p.shutter=[0,0,0];p.speed=0
    if(!inside0&&!invalid&&contact(a,a,x0,x1)===Infinity)stats.stops++
    else stats.blocked++
    return true
  }
  return {protect,stats}
}

// The published route must include both wall files and the checked motion table.
export function bridgeFor({body,here,space,civAt,structures},env=process.env){
  const list=k=>(env['PERI_CIV_'+k]??'').split(':')
  const near=list('NEAR'),folders=list('NEAR_OF')
  const i=near.findIndex(file=>basename(file)==='bridge.near2')
  const p=folders[i]
  requireMatch(p&&existsSync(join(p,'air/flights.bin')),'no registered air route')
  const route=landing(join(p,'air'))
  checked(p,'place.txt','5bc404089934f8a6d0be5c06f1e75f7e2e6ddb6f00719be390c064f78faf003b')
  checked(p,'extra.txt','7cff1e7b880df5da6315142a181ba92d5fa8b7a4fb91da189d27fe41fcc4bcf8')
  checked(p,'flying.txt','94579d4a277f3f10e3d4dfd997b054cbe7f528436315c965a34aaa0d90a2be39')
  checked(p,'craft/vault-7410.craft','7b4da7e6cf80322907e48dbef62bf2ae3594ee868fe0970c275a1f1d27493c67')
  checked(p,'craft/vault-7401.craft','dd7c78d4903105ee83378b556337019f88ada99ecb724e1b7dcaacbe45e6a0b2')
  const post=near.findIndex(file=>basename(file)==='tramposts.near2')
  requireMatch(post>=0&&NEIGHBOURS,'missing stop walls or neighbouring contacts')
  for(const k of [i,post]){
    const slot=name=>list(name)[k]??list(name)[0]
    requireMatch(slot('WALK_BODY')==='0'&&slot('WALK_DECK')==='1','wrong body or deck')
    const manifest=readFileSync(near[k]+'.of','utf8').trim().split('\n')
    requireMatch(manifest.length>=2,'incomplete wall .of')
    for(const l of manifest){
      const [sum,file]=l.trim().split(/\s+/)
      requireMatch(['place.txt','extra.txt'].includes(file),'wrong sidecar')
      checked(p,file,sum)
      if(folders[k]!==p)checked(folders[k],file,sum)
    }
  }
  const matches=(file,sum)=>requireMatch(file&&signature(readFileSync(file))===sum,'unmatched '+basename(file??'wall or pavement'))
  matches(near[i],'5a9e2323880d9d6593fc5742813b777f7837396ffc32a3d2a21dd5a17af7490d')
  matches(near[post],'1cb567602dc8d520a235ef2f008bbeaa0dddebf29d23ec127929209cd0ffbd92')
  const land=list('LAND').find(f=>basename(f)==='bridge.land')
  matches(land,'6a67b48655126793ac138342ed944e129fc795987a4cb6dcc38104c8302e2ba3')
  const paving=list('PAVING').find(f=>basename(f)==='bridge.paving')
  matches(paving,'2bfeebd22e854f13bf3dcdfdc3fd550d47eeba6cb85b36096b6b2edc4e63bbd6')
  // During an asynchronous cold start use the same wall reader and the
  // same datum. Once civAt supplies the local scene, release this fallback.
  let fallback
  const walls=(id,at)=>{
    const scene=civAt(id,at)
    if(scene){fallback=null;return scene}
    return fallback??=structures(near[i])
  }
  return makeGate({body,here,space,position:route,walls})
}
