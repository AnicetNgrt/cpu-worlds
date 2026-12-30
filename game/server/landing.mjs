// The fixed landing structures live in the cable chart. Their convex
// forms are exported by lab/models/lift-layout.cpp from the renderer.
import {region} from './habitat-contact.mjs'
import {clearDistrict,surveyed} from './municipal.mjs'
import {openSky} from './corridor.mjs'
import {stations} from './lift-layout.mjs'
import {routes} from './lift-routes.mjs'
import {outside,doorway,choices,row} from './lift-clearance.mjs'
import {progress} from './approach.mjs'
import {approachLine,outbound} from './cable-route.mjs'
import {terminalTie} from './lift-ties.mjs'
import * as t from './tether.mjs'
const {abs,min,max,hypot}=Math
const add=(a,b,k=1)=>[a[0]+k*b[0],a[1]+k*b[1],a[2]+k*b[2]]
const sub=(a,b)=>add(a,b,-1)
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const length=a=>hypot(...a)
const distance=(a,b)=>hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2])
const shape={offset:0,radius:.158,half:0}
const fields=stations.map(forms=>region(forms,shape))
export const field=site=>fields[site]
const anchors=routes.map(book=>book&&Array.from({length:book.length/row},(_,i)=>
  [book[i*row],book[i*row+1],book[i*row+2]]))
// The eight physical pressure thresholds have stable coordinates in
// each terminal frame. All other points, including a pilot interrupting
// a previous journey, are linked by a fresh swept visibility test.
export function approachPath(from,gate,site,exit){
  const town=field(site)
  const high=(site===1?1:-1)*from[1]>160
  const clear=(a,b)=>outside(a,b)&&!terminalTie(a,b,site)&&town.clearSegment(a,b)
  if(!high&&clear(from,gate))return [from,gate]
  const id=exit??((gate[2]>0?1:0)+(gate[0]>0?2:0)+(gate[1]<-2?4:0))
  const nodes=anchors[site],book=routes[site],base=3+2*id
  const queue=[]
  for(let i=0;i<nodes.length;i++){
    const point=nodes[i]
    if(high&&(abs(point[0])<35||abs(point[1])<68))continue
    const cost=distance(point,from)+book[base+row*i+1]
    if(Number.isFinite(cost))queue.push({i,cost})
  }
  queue.sort((a,b)=>a.cost-b.cost)
  function through(candidate,path){
    for(let i=candidate.i;i!==id;i=book[base+row*i])path.push(nodes[i])
    path.push(gate)
    return path
  }
  for(const candidate of queue){
    if(clear(from,nodes[candidate.i]))return through(candidate,[from])
  }
  // A traveller can start in a narrow recess between two braces.
  // First reach the nearest visible corner of that recess.
  if(high||!outside(from,from))return
  const normal=[]
  town.localGap(from,true,normal,4)
  queue.sort((a,b)=>distance(nodes[a.i],from)-distance(nodes[b.i],from))
  const near=queue.slice(0,40)
  for(let i=0;i<32;i++){
    const h=(i-16)/16,r=Math.sqrt(max(0,1-h*h)),angle=i*2.39996323
    const n=!i&&normal.length?normal:[r*Math.cos(angle),h,r*Math.sin(angle)]
    for(const step of [.54,1.58,3.8]){
      const q=add(from,n,step)
      if(!clear(from,q))break
      for(const entry of near)if(clear(q,nodes[entry.i]))return through(entry,[from,q])
    }
  }
}
// A waiting pilot may be on either side of the landing, including
// directly between a departing player and the outward passage. Include
// their reserved standing position while they finish walking there.
function occupants(p,others,base){
  const peers=[]
  for(const q of others){
    if(q===p||q.sector!==p.sector||!q.platform)continue
    const here=sub(t.toLocal(q.pos),base)
    if(abs(here[0])>52||abs(here[1])>78||abs(here[2])>44)continue
    peers.push(here)
    if(q.platform.steps?.length&&q.platform.target){
      const end=sub(t.toLocal(q.platform.target),base)
      const steps=Math.ceil(distance(here,end)/.25)
      if(steps<=20)for(let i=1;i<=steps;i++)peers.push(add(here,sub(end,here),i/steps))
    }
  }
  return peers
}
function room(path,site,peers){
  if(!path||!peers.length)return path
  const town=field(site)
  function occupied(a,b){
    const d=sub(b,a),den=max(1e-10,dot(d,d))
    for(const q of peers){
      const t=max(0,min(1,dot(sub(q,a),d)/den))
      if(distance(add(a,d,t),q)<.422)return true
    }
    return false
  }
  let first=path.length,last=0
  for(let i=1;i<path.length;i++)if(occupied(path[i-1],path[i])){
    first=min(first,i-1);last=i
  }
  if(!last)return path
  const a=path[first],b=path[last]
  function safe(points){
    for(let i=1;i<points.length;i++){
      const a=points[i-1],b=points[i]
      if(!outside(a,b)||occupied(a,b)||terminalTie(a,b,site)||!town.clearSegment(a,b))return false
    }
    return true
  }
  for(const shift of [[0,.84,0],[0,1.21,0],[0,-.8,0],[.82,0,0],[-.82,0,0],[0,0,.82],[0,0,-.82]]){
    const u=add(a,shift),v=add(b,shift)
    for(const move of [[a,u,b],[a,v,b],[a,u,v,b],[a,...path.slice(first,last+1).map(q=>add(q,shift)),b]]){
      if(safe(move))return [...path.slice(0,first),...move,...path.slice(last+1)]
    }
    if(last===first+1&&distance(a,b)>2){
      for(const size of [1.18,2.3,4.65]){
        if(size>distance(a,b))break
        const q=add(a,sub(b,a),size/distance(a,b))
        const r=add(b,sub(a,b),size/distance(a,b))
        for(const move of [[a,u,q,b],[a,u,add(q,shift),q,b],[a,r,v,b],[a,r,add(r,shift),v,b]]){
          if(safe(move))return [...path.slice(0,first),...move,...path.slice(last+1)]
        }
      }
    }
  }
}
// The cable terminal stands in the pressure port's open centre.
// Keep the fast surveyed approach if the city is clear. Otherwise
// enter from above the roofs and use a tested corridor through that
// central bore, outside the two cars and their cross-bracing.
function bore(path,start,gate,site,center,edge){
  if(!surveyed)return path
  const global=q=>t.toGlobal(add(center,q))
  const civil=(a,b,hit)=>clearDistrict(site===1?0:2,global(a),global(b),hit)
  const valid=points=>points&&points.every((b,i)=>!i||civil(points[i-1],b))
  if(valid(path))return path
  const station=field(site)
  const up=site===1?1:-1
  // Above the end collar all ordinary ties, bearings and return
  // conductors fit a shared 18 m radius. Constrain the entire chord
  // above it, including a change of side on a high approach.
  const outsideShaft=(a,b)=>{
    let low=0,high=1
    const u=a[1]*up,v=b[1]*up
    if(max(u,v)<61)return true
    if(u<61)low=(61-u)/(v-u)
    if(v<61)high=(61-u)/(v-u)
    const x=b[0]-a[0],z=b[2]-a[2]
    const t=max(low,min(high,-(a[0]*x+a[2]*z)/max(1e-14,x*x+z*z)))
    return hypot(a[0]+x*t,a[2]+z*t)>=18.2
  }
  const visible=(a,b)=>outsideShaft(a,b)&&outside(a,b)&&!terminalTie(a,b,site)&&station.clearSegment(a,b)&&civil(a,b)
  const hand=gate[0]<0?-1:1,side=gate[2]<0?-1:1
  const high=up*(hypot(start[0],start[2])>350?1510:472)
  const via=edge?[edge[0],high,edge[2]]:[start[0],high,start[2]]
  let approach
  for(const z of [side,-side])for(const x of [hand,-hand])for(const [r,s,h]of [[21,11,101],[19,15,88],[24,4.91,84],[4,21,92]]){
    const port=[x*r,up*h,z*s]
    const tail=approachPath(port,gate,site)
    if(!valid(tail))continue
    if(!edge&&visible(start,port))return [start,...tail]
    // The first lunar service truss lies 1006 m above the plate.
    // Stay outside its full 40 m reach until below that collar.
    const bypass=site===2&&high< -900
    const top=bypass?[x*52,high,z*32]:[port[0],high,port[2]]
    const mouth=bypass?[x*52,-752,z*32]:top
    if(!visible(top,mouth)||!visible(mouth,port))continue
    const end=bypass?[top,mouth,...tail]:[top,...tail]
    if(!edge&&visible(start,top))return [start,...end]
    if(visible(start,via)&&visible(via,top))return [start,via,...end]
    const above=[start[0],high,start[2]]
    if(edge&&visible(start,above)&&visible(above,top))return [start,above,...end]
    if(!approach||distance(above,top)<distance(above,approach[0]))approach=end
  }
  // An overhanging concourse can block a direct climb even when a
  // free path runs a few metres along the apron. Solve that opening
  // once and join it to the certified entrance above the roofs.
  if(approach){
    const level=q=>[q[0],q[1]*up,q[2]]
    const clear=(a,b,hit)=>{
      const p=level(a),q=level(b)
      return civil(p,q,hit)&&station.clearSegment(p,q,hit)&&outside(p,q)&&!terminalTie(p,q,site)&&outsideShaft(p,q)
    }
    for(const rise of [0,2.4,.58,9,24,55]){
      const a=level(start)
      a[1]+=rise
      if(rise&&!visible(start,level(a)))continue
      const path=openSky(a,high*up,clear,()=>0)?.map(level)
      if(path){
        if(rise)path.unshift(start)
        const q=path.at(-1),top=[q[0],high,q[2]]
        if(visible(q,top)&&visible(top,approach[0]))return [...path,top,...approach]
      }
    }
  }
  return null
}
export function arrival(origin,from,gate,p,others){
  const time=p.instrumentTime
  const line=t.line(time)
  if(!line)return
  const local=t.toLocal(origin)
  const moon=local[1]>t.span*.5
  const center=line.on(moon?t.span-55:55)
  const offset=sub(local,center)
  if(length(offset)>18)return
  const site=moon?2:1
  const start=add(from,offset),edge=approachLine(start,site,line)
  const route=approachPath(edge??start,add(gate,offset),site)
  if(route&&edge)route.unshift(start)
  const clear=bore(route,start,add(gate,offset),site,center,edge)
  const path=room(clear,site,occupants(p,others,center))
  if(!path)return null
  return path.map((p,i)=>i===0?from:i===path.length-1?gate:sub(p,offset))
}
function deck(line,site){return line.on(site===2?t.span-55:55)}
function departure(origin,site,target){
  const town=field(site)
  const clear=(a,b)=>outside(a,b)&&!terminalTie(a,b,site)&&town.clearSegment(a,b)
  const side=site===1?1:-1
  const routes=[]
  const y=origin[1]
  function consider(path){
    let score=0
    for(let i=1;i<path.length;i++)score+=distance(path[i],path[i-1])
    if(target)score+=distance(path.at(-1),target)
    routes.push({path,score})
  }
  for(const x of [-1,1])for(const z of [-4.7857,4.7857]){
    const cap=[x*51,side*76,z]
    const edge=[x*39,y,z],throat=[x*15.67,y,z],turn=[origin[0],y,z]
    consider([origin,cap]);consider([origin,edge,cap])
    consider([origin,throat,cap]);consider([origin,turn,throat,cap])
  }
  routes.sort((a,b)=>a.score-b.score)
  for(const {path} of routes){
    let j=0
    while(j<path.length-1&&clear(path[j],path[j+1]))j++
    if(j===path.length-1&&(!target||clear(path[j],target)))return path
  }
  const exits=[]
  for(let index=8;index<choices;index++){
    const edge=doorway(index,site)
    if(target&&!clear(edge,target))continue
    exits.push({index,edge,cost:distance(edge,origin)+(target?distance(edge,target):0)})
  }
  exits.sort((a,b)=>a.cost-b.cost)
  for(const {index,edge} of exits){
    const path=approachPath(origin,edge,site,index)
    if(path)return path
  }
}
// A manual pilot can be between the tracks when no car is present.
// Find a short clear chord out of that moving reservation before
// searching the fixed paths. Evaluate each car in the service clock.
function acrossGuides(origin,site,time,dt){
  const town=field(site),candidates=[]
  const old=t.line(time-dt).time
  const rate=max(0,min(80,(t.line(time).time-old)/dt))
  const y=site===1?55:t.span-55
  const cars=[]
  for(let id=0;id<12;id++){
    const phase=(old+14080*id/12)%14080
    const next=site===1?14080:7040
    if(min(abs(phase-next),abs(phase-next+14080))<375)cars.push(id)
  }
  function ray(x,y,z){
    const d=[x,y,z],bounds=[14.22,50.55,4.85]
    let span=Infinity
    for(let i=0;i<3;i++)if(abs(d[i])>1e-8)
      span=min(span,((d[i]>0?1:-1)*bounds[i]-origin[i])/d[i])
    if(span>15)return
    const end=add(origin,d,span)
    if(town.clearSegment(origin,end))candidates.push({span,end})
  }
  for(const s of [-1,1]){ray(0,0,s);ray(s,0,0);ray(0,s,0)}
  function available(end,duration){
    const [dx,dy,dz]=sub(end,origin)
    const width=max(1e-10,dx*dx+dz*dz)
    const span=duration>dt?duration+.1:dt
    const progress=age=>{const u=min(1,age/duration);return u*(2-u)}
    for(const id of cars)for(let j=0;j<=96;j++){
      const age=j*span/96,stamp=old+rate*age
      const height=y+origin[1]-t.carriage(id,stamp)-.5
      if(abs(height)>49.78+abs(dy))continue
      // The first step is known. Thereafter every linear sample chord
      // of the concave release profile lies between the true curve and
      // the chord spanning both possible ends of a 100 ms interval.
      const a=max(dt,age-.1),b=age+.1
      const low=age<=dt?progress(dt)*age/dt:progress(a)+(age-a)*(progress(b)-progress(a))/(b-a)
      const high=age<=dt?low:progress(age)
      if(min(height+dy*low,height+dy*high)>49.78||max(height+dy*low,height+dy*high)< -49.78)continue
      const x=origin[0]-t.track(id,stamp),z=origin[2]
      const u=max(low,min(high,-(x*dx+z*dz)/width))
      if((x+u*dx)**2+(z+u*dz)**2<4.61**2)return false
    }
    return true
  }
  for(let pass=0;pass<2;pass++){
    if(pass)for(let i=0;i<64;i++){
      const h=(i-31.5)/32,r=Math.sqrt(1-h*h),angle=i*2.39996323
      ray(r*Math.cos(angle),h,r*Math.sin(angle))
    }
    candidates.sort((a,b)=>a.span-b.span)
    for(const speed of [1,.44,.17,0])for(const {span,end} of candidates){
      const duration=max(dt,speed*(.16+.048*span))
      if(available(end,duration))return {path:[origin,end],duration}
    }
  }
  // An arriving end shield may already be less than one frame away.
  // Reach the outside sooner along the shortest unobstructed ray.
  // Where a roof prevents that, move briefly with the bearing instead.
  const sweep=cars.map(id=>Array.from({length:97},(_,i)=>{
    const u=i/96,stamp=old+rate*dt*u
    return [u,origin[0]-t.track(id,stamp),y+origin[1]-t.carriage(id,stamp)-.5]
  }))
  let best=null,limit=Infinity
  for(const candidate of candidates){
    const d=sub(candidate.end,origin)
    if(abs(candidate.end[0])<14.2&&abs(candidate.end[2])<4.8)continue
    for(let span=candidate.span;span<=min(limit,24);span+=1.2){
      const end=add(origin,d,span/candidate.span)
      for(const marks of sweep){
        const side=marks[0][2]>0?1:-1
        let shift=0
        const [dx,dy,dz]=sub(end,origin)
        for(let i=1;i<=96;i++){
          const [u,x,h]=marks[i]
          if((x+u*dx)**2+(origin[2]+u*dz)**2>4.65**2)continue
          shift=max(shift,(49.8-side*(h+u*dy))/u)
        }
        end[1]+=side*shift
      }
      const score=distance(origin,end)
      if(score>=limit||!town.clearSegment(origin,end)||!available(end,dt))continue
      best={path:[origin,end],duration:dt}
      limit=score
    }
  }
  return best
}
// Move into clear space before the long-range solver takes over. The
// same departure is used for a pilot standing on a landing and one
// flying freely between the two receiving decks.
export function leavingLanding(p,order,body,time,others,dt=1/60,preview){
  if(t.lineOnly)return false
  if(!t.active(p)||p.ride)return false
  const active=p.plan?.landing
  if(active){active.order=order;p.plan.body=body;return true}
  const local=t.toLocal(p.pos)
  const site=local[1]>t.span*.5?2:1
  const line=t.line(time)
  if(!line)return false
  if(abs(local[1]-(site===2?t.span-55:55))>66){
    const exit=outbound(p,order,local,t.line(time-dt),field(0),preview)
    if(exit&&surveyed){
      const base=line.on(exit.height),world=q=>t.toGlobal(add(q,base))
      if(!exit.path.every((q,i,path)=>!i||clearDistrict(site===2?2:0,world(path[i-1]),world(q))))return false
    }
    if(exit)return depart(p,body,order,site,exit.path,null,exit.height)
    return false
  }
  const base=deck(line,site),origin=sub(local,base)
  if(abs(origin[0])>38||abs(origin[2])>28)return false
  const slip=!outside(origin,origin)&&acrossGuides(origin,site,time,dt)
  if(!slip&&order.terminal==='climber')return false
  const view=!slip&&order.terminal&&t.guide(order.terminal,p.slot,time,{})
  const target=view&&sub(t.toLocal(view.eye),base)
  const peers=occupants(p,others,base)
  let path=slip?.path??room(departure(origin,site,target),site,peers)??room(departure(origin,site,null),site,peers)
  if(!path&&peers.length){
    for(let i=8;i<choices&&!path;i++)
      path=room(approachPath(origin,doorway(i,site),site,i),site,peers)
  }
  if(!path)return false
  return depart(p,body,order,site,path,slip)
}
function depart(p,body,order,site,path,slip,height){
  let span=0
  const steps=path.map((q,i)=>{
    if(i)span+=distance(q,path[i-1])
    return span
  })
  const duration=slip?.duration??(.64+.176*Math.log1p(span/3))
  p.plan={body,landing:{path,steps,site,height,span,order,age:0,index:0,duration,slip:!!slip}}
  p.mode='approach'
  p.velocity=[0,0,0]
  p.following=p.escort=p.platform=p.fleetOrder=null
  return true
}
export function leaveLanding(p,dt){
  const a=p.plan.landing
  const {path,steps,span,index:i}=a
  const u=min(1,(a.age+=dt)/a.duration)
  const travelled=span*(a.slip?u*(2-u):progress(u,span,6))
  const fraction=min(1,max(0,(travelled-steps[i])/max(1e-8,steps[i+1]-steps[i])))
  const point=add(path[i],sub(path[i+1],path[i]),fraction)
  const line=t.line(p.instrumentTime)
  const base=a.height?line.on(a.height):deck(line,a.site)
  p.pos=t.toGlobal(add(point,base))
  if(fraction>=1-1e-9||u===1){
    a.index++
    if(a.index===path.length-1){p.order=a.order;a.done=true}
  }
}
