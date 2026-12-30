// City coordinates are metres. The same convex solids expand for the
// rider's feet and eyes on surveyed routes and arbitrary departures.
const d=(a,b)=>Math.hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2])
const mix=(a,b,t)=>[a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t,a[2]+(b[2]-a[2])*t]
const ceiling=(q,y)=>[q[0],y,q[2]]
const bearings=Array.from({length:16},(_,i)=>{
  const a=Math.PI*(i%4)*.5+Math.PI*(i>>2)*.125
  return [Math.cos(a),Math.sin(a)]
})

// A departure under a roof must reach the mouth of an aisle before
// climbing. Probe the projected floor in order of walking distance.
// If an aisle bends, retain reachable points at its walls for a turn.
export function openSky(start,height,clear,gap){
  const exposed=q=>clear(q,ceiling(q,height))
  if(exposed(start))return [start]
  const queue=[[start]],seen=[start]
  for(let i=0;i<queue.length&&i<10;i++){
    const path=queue[i],p=path.at(-1),options=[]
    let best=null,score=Infinity
    for(const [x,z] of bearings){
      const end=[p[0]+380*x,p[1]+.01,p[2]+380*z],hit={}
      clear(p,end,hit)
      const reach=(hit.fraction??1)*380
      if(reach<.35)continue
      const far=Math.min(reach-.12,score)
      let last=0
      for(let span=1.5;last<far;span*=2.1){
        const distance=Math.min(span,far)
        const q=mix(p,end,distance/380)
        if(exposed(q)&&clear(p,q)){
          let lo=last,hi=distance
          for(let j=0;j<6;j++){
            const mid=(lo+hi)*.5
            if(exposed(mix(p,end,mid/380)))hi=mid
            else lo=mid
          }
          // Leave space to bank instead of running up a canopy edge.
          const step=Math.min(reach-.12,hi+Math.min(3,.8+.1*hi))
          const at=mix(p,end,step/380)
          const corner=exposed(at)&&clear(p,at)?at:q
          const cost=d(corner,p)
          if(cost<score){score=cost;best=corner}
          break
        }
        last=distance
      }
      if(!best&&i<3&&far>.8){
        const q=mix(p,end,far/380)
        if(gap(q,true,null,.01)>=-.00001&&clear(p,q))options.push(q)
      }
    }
    if(best)return [...path,best]
    options.sort((a,b)=>d(b,p)-d(a,p))
    for(const q of options){
      if(seen.some(v=>d(v,q)<.75))continue
      seen.push(q)
      queue.push([...path,q])
    }
  }
  return null
}

// Shortest certified subsequence of a surveyed path. Each chord must
// pass even when it connects two consecutive survey points. The first
// one can start anywhere the player walked or perched.
function shortest(points,clear){
  const cost=new Float64Array(points.length).fill(Infinity)
  const prior=new Int32Array(points.length)
  cost[0]=0
  for(let i=1;i<points.length;i++){
    const b=points[i]
    // Both calls follow the rejected direct chord from first to last.
    for(let j=i===points.length-1?1:0;j<i;j++){
      const a=points[j],length=cost[j]+d(a,b)
      if(length>=cost[i]||!clear(a,b))continue
      cost[i]=length
      prior[i]=j
    }
  }
  if(!Number.isFinite(cost.at(-1)))return null
  const path=[]
  for(let i=points.length-1;i>0;i=prior[i])path.push(points[i])
  path.push(points[0])
  return path.reverse()
}
export function corridor(legs,local,clear,gap){
  const first=local(legs[0].start),last=local(legs.at(-1).goal)
  if(clear(first,last))return [first,last]
  const nodes=[first]
  for(const leg of legs){
    const a=nodes.at(-1),b=local(leg.goal)
    const n=leg.length>10?3:1
    for(let i=1;i<=n;i++)nodes.push(i===n?b:mix(a,b,i/n))
  }
  const route=shortest(nodes,clear)
  if(route)return route
  // The landing survey was made from another starting point. Solve
  // independent exits from both ends and lower their joining chord.
  const height=Math.max(920,first[1]+12,last[1]+12)
  const from=openSky(first,height,clear,gap),to=openSky(last,height,clear,gap)
  if(!from||!to)return null
  const a=from.at(-1),b=to.at(-1)
  let lo=Math.max(a[1],b[1]),hi=height
  if(!clear(ceiling(a,hi),ceiling(b,hi)))return null
  for(let i=0;i<10;i++){
    const mid=(lo+hi)*.5
    if(clear(ceiling(a,mid),ceiling(b,mid)))hi=mid
    else lo=mid
  }
  const y=Math.min(height,hi+4)
  return shortest([...from,ceiling(a,y),ceiling(b,y),...to.reverse()],clear)
}

// A coarse simulation step can span an entire bend in the continuous
// path. Keep the next sampled chord visible, even at the 100 ms limit.
// Straight lines take no extra collision queries.
export function alongStreet(plan,distance,clear,local=false){
  const {path}=plan
  const start=plan.index
  let i=start
  while(i+2<path.length&&path[i+1].length<=distance)i++
  const a=path[i],b=path[i+1]
  const u=Math.max(0,Math.min(1,(distance-a.length)/Math.max(1e-12,b.length-a.length)))
  const q=mix(a.q,b.q,u)
  if(i!==start&&!clear(plan.here??path[start].q,q)){
    let j=start+1,k=i+1
    while(j+1<k){
      const m=(j+k)>>1
      if(clear(plan.here??path[start].q,path[m].q))j=m
      else k=m
    }
    plan.index=j
    plan.here=path[j].q
    return local?path[j].q:path[j].pos
  }
  plan.index=i
  plan.here=q
  return distance>=plan.length?null:local?q:mix(a.pos,b.pos,u)
}
