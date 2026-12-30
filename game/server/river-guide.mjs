// Generate survey bearings from active drainage. This guide chooses
// viewpoints only. Rendering and collision have no dependency on it.
import {Worker,isMainThread,parentPort,workerData} from 'node:worker_threads'
import {river, surfaceHeight} from './surface.mjs'
import {solid} from './plate-store.mjs'
import {incision} from './incision.mjs'

const signature=[solid?.check,incision?.check,river.sea,river.span].join('/')
const {sqrt, floor, sin, cos, max, min, abs, imul} = Math
const sub=(a,b)=>a.map((v,i)=>v-b[i])
const add=(a,b,t)=>a.map((v,i)=>v+t*b[i])
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const mag=a=>sqrt(dot(a,a))
const unit=a=>{const r=1/mag(a);return a.map(v=>v*r)}
const ramp=x=>min(1,max(0,x))

function channel(r,t,side) {
  const b=t*(1-t)*((1-t)*r.k0-t*r.k1+4*t*(1-t)*(r.sweep+r.curve*(2*t-1)))+side
  return [r.sx+t*r.dx+b*r.ux,r.sy+t*r.dy+b*r.uy,r.sz+t*r.dz+b*r.uz]
}

function inspect(p,R,h=0) {
  const n=unit(p),info={}
  const stage=surfaceHeight(0,...n,info,0)*1e6
  return {stage,n,p:n.map(v=>v*(R+stage+h)),info}
}

function ray(from,to,R,steps) {
  const d=sub(to,from)
  let clearance=Infinity
  for(let i=1;i<=steps;i++){
    const p=add(from,d,i/(steps+1))
    clearance=min(clearance,mag(p)-R-1e6*surfaceHeight(0,...p,null,0))
    if(clearance<-.20)break
  }
  return clearance
}

// The illuminated waterfall, rapid and bend samples share one
// clearance test. Classify them by their hydraulics, never by position.
function divide(step) {
  if(!step?.rim)return 0
  if(step.rim.solve)step.rim=step.rim.solve()
  const z=step.rim.ridge
  let wet=false,channels=0
  for(let i=2;i<=18;i++){
    const exposed=(z[i-1]+4*z[i]+z[i+1])/6<.044
    if(exposed&&!wet)channels++
    wet=exposed
  }
  return channels
}
function view(r,step,R,sea,sun,offset) {
  const head=step?.h||0
  const lip=step?max(0,(step.start-.087/step.inv)/r.estuary):.105
  const toe=step?(step.start+1.08/step.inv)/r.estuary:.407
  const width=2*(r.jet+toe*r.dJet)*min(21,1.43+.936*sqrt(r.q0))
  const t=min(.974,toe+max(13,.68*width+1.32*head,step?0:.32*r.length)/r.length)
  const dist=r.length*(t-toe)
  if(dist<8||dist<.95*head)return
  const eye=inspect(channel(r,t,offset*width),R,2.43)
  if(!(eye.info.wet>.999)||eye.stage<=sea+.5||eye.info.lakeDepth>0)return
  const check=inspect(channel(r,t-.025,offset*width),R)
  if(abs(check.stage-eye.stage)>.34||!(check.info.wet>.999))return
  const crest=inspect(channel(r,lip,0),R,.15),pool=inspect(channel(r,toe,0),R,.23)
  if(step&&crest.stage<pool.stage+(step.rim?1.5:.34))return
  const focus=add(pool.p,sub(crest.p,pool.p),.41)
  const look=unit(sub(focus,eye.p)),pitch=dot(look,eye.n)
  if(pitch<-.16||pitch>.435)return
  const exposed=ray(eye.p,crest.p,R,8)
  if(exposed<.01)return
  const base=ray(eye.p,pool.p,R,7)
  if(base<-.1)return
  const light=ray(focus,add(focus,sun,142),R,6)
  const span=crest.stage-pool.stage
  const scale=span/mag(sub(crest.p,eye.p))
  const feature=step?(step.rim?2:1):0
  const aspect=feature===2?.43:feature===1?.148:.026
  const viewAngle=1-ramp(abs(scale-aspect)*2.12)
  const split=divide(step)
  const relief=step?ramp((span-3)/5):ramp(abs(r.sweep)/width)
  const score=1.5*viewAngle+.98*ramp(width/dist)+.7*ramp(exposed)+.81*ramp(base+.1)+
      1.83*ramp(1+.48*light)-.73*dot(look,sun)+.5*relief+.51*ramp(split-1)+(feature===2?1.26*abs(offset):0)
  return {n:eye.n,look,span,width,dist,score,light,pitch,id:r.n.id,feature,split}
}

// Azimuth and latitude are drawn on the sphere before the cubed-sphere
// projection. An upstream basin, stable wet footing and clear sight rays
// are measured on the very same field a walking avatar uses. No landmark
// coordinates enter either the sampling distribution or the score.
export function riverGuide(sun,R,seed=0,occupied=[]) {
  const {sea,span}=river
  const routes=occupied.map(q=>Array.isArray(q)?{n:q}:q)
  let state=(seed^(solid?.check||0)^imul(incision?.check||0,0x9e3779b9))>>>0
  const rand=()=>{
    state=(state+0x9e3779b9)>>>0
    let x=imul(state^(state>>>16),0x7feb352d)
    x=imul(x^(x>>>15),0x846ca68b)
    return ((x^(x>>>16))>>>0)/4294967296
  }
  let cells=0,probes=0,revisions=0
  function next(light){
    let best=null,areas=0
    // Avoid selecting the same frontal curtain for every pilot. Seek
    // the most underrepresented family, while retaining a safe fallback
    // on arid terrain or at a change of season.
    const demand=[.30,.23,.47].map(p=>p*(routes.length+1)+.09*rand())
    for(const route of routes)if(route.feature!==undefined)demand[route.feature]--
    const prefer=demand.indexOf(max(...demand))
    for(let i=0;i<8192&&areas<27;i++){
      const y=2*rand()-1,b=sqrt(1-y*y),a=2*Math.PI*rand()
      const v=[b*sin(a),y,b*cos(a)]
      if(dot(v,light)<(i<2048?.22:-.92))continue
      if(routes.some(x=>dot(x.n,v)>1-.5*(560000/R)**2))continue
      const {face,x,y:t}=river.map(...v),u=floor(x/span),w=floor(t/span)
      const n=river.point(face,u,w)
      probes++
      if(n.h<sea+27||n.h>sea+3800||n.rain<(areas<10?1.35:.8)||n.limit>sea)continue
      areas++;cells++
      const picks=[]
      for(const r of river.arcs(face,u,w)){
        if(r.q0<29.5||r.q1<29.5||r.n.water<=sea+.7||r.estuary>1)continue
        const base=(r.ex*light[0]+r.ey*light[1]+r.ez*light[2])+min(.86,sqrt(r.q0)*.087)
        for(const step of r.knicks){
          const kind=step.rim?2:1
          if((kind!==prefer&&areas<8)||step.h<(kind===2?2:.55)||step.h>(kind===2?30:8))continue
          const reach=r.length*(1-(step.start+1/step.inv)/r.estuary)
          if(reach<=max(11,step.h*1.1))continue
          const scale=kind===2?ramp((step.h-2)/6)*ramp((28-step.h)/10):ramp(step.h*step.inv/r.length*8)
          picks.push({r,step,rank:base+2.1*scale+(kind===prefer?3:0)})
        }
        if((!prefer||areas>=8)&&r.n.water-r.m.water<.04*r.length){
          const bend=abs(r.sweep)+.42*abs(r.curve)+.15*abs(r.k0-r.k1)
          picks.push({r,rank:base+1.97*ramp(bend/(.29*r.length))+(prefer?0:3)})
        }
      }
      picks.sort((a,b)=>b.rank-a.rank)
      for(const {r,step} of picks.slice(0,5)){
        const sign=rand()>.5?1:-1
        for(const offset of [sign*(.28+.17*rand()),-sign*(.23+.16*rand()),0]){
          const q=view(r,step,R,sea,light,offset)
          if(q){
            if(q.feature!==prefer)q.score-=1.4
            if(!best||q.score>best.score)best=q
          }
        }
        if(best?.score>5.27)return best
      }
      if(best&&(best.score>4.66||areas>9))return best
    }
    return best
  }
  // A generation occupies only complete, validated routes. Replacing
  // a bearing does not change the object owned by a pilot in flight.
  let due=0,cursor=0,job=0,pending=null,worker=null,disabled=false
  const stop=()=>{
    pending=null
    disabled=true
    const old=worker
    worker=null
    if(old)old.terminate().catch(()=>{})
  }
  function launch(){
    try{
      // Only the two Pelagos relief maps are needed by this solver.
      const env={PERI_CINDER:'',PERI_GLACIA:'',PERI_VOIDS:'',PERI_COVER:'',PERI_BIOSPHERE:''}
      for(const name of ['PERI_CRUST','PERI_INCISION','PERI_MANTLE'])
        if(process.env[name]!=null)env[name]=process.env[name]
      worker=new Worker(new URL('./river-guide.mjs',import.meta.url),{
        env,resourceLimits:{maxOldGenerationSizeMb:96,maxYoungGenerationSizeMb:12},
        workerData:{role:'drainage-survey'},execArgv:[],name:'channel-survey'
      })
      worker.on('message',({world,serial,result})=>{
        if(!pending||pending.serial!==serial)return
        const {slot}=pending
        pending=null
        if(world!==signature){stop();return}
        if(result){
          routes[slot]=result
          revisions++
        }
      })
      worker.on('error',stop)
      worker.on('exit',()=>{disabled=true;pending=null;worker=null})
      worker.unref()
    }catch{stop()}
  }
  return {
    at(i){
      // Warm synchronous search runs only before the server admits
      // pilots. Subsequent requests read a complete cached bearing.
      while(routes.length<=i){
        const q=next(sun)
        if(!q)return
        routes.push(q)
      }
      return routes[i]
    },
    watch(t,bearing){
      if(t<due||disabled||pending||!routes.length)return
      const now=bearing(t)
      for(let i=0;i<routes.length;i++){
        const slot=(cursor++)%routes.length
        if(dot(now,routes[slot].n)>=.058)continue
        // Search the presently illuminated side as night approaches.
        // On restart, worker failure or an arid result the old route
        // is still geographically valid and remains safe to fly.
        if(!worker)launch()
        if(!worker)return
        pending={slot,serial:++job}
        due=t+.45
        try{
          worker.postMessage({serial:job,sun:now,R,seed:state^imul(job,0x2176d331),
                              occupied:routes.map(({n,feature})=>({n,feature})),world:signature})
        }catch{stop()}
        return
      }
      due=t+5
    },
    metrics:()=>({cells,probes,revisions,sites:routes.length,pending:!!pending,disabled}),
    close:stop
  }
}

// A single unreferenced worker per active gateway, independent of the
// number of players. Only bearings, flow classes and a star direction cross
// this boundary. No bitmap, field volume or pilot state is copied.
if(!isMainThread&&workerData?.role==='drainage-survey'){
  parentPort.on('message',({world,sun,R,seed,serial,occupied})=>{
    const result=world===signature?riverGuide(sun,R,seed,occupied).at(occupied.length):null
    river.releaseSurvey()
    parentPort.postMessage({serial,result,world:signature})
  })
}
