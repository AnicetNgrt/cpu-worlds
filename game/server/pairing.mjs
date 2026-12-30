/** G70. Minimize two cameras' worst completion times jointly, allowing
 * different degrees of sharing per worker. A worker already busy with the
 * other pilot costs only the expected remaining time of its predecessor.
 * Resolve only at lease boundaries. The hot path is still asynchronous.
 */
import {staticRate} from './worker-rate.mjs'
export function pairCuts(entries,nodes,opt,budget,cfg){
  if(entries.length!==2||nodes.length<3||nodes.length>8)return
  const n=nodes.length,m=entries[0].r.parts.length,k=m+entries[1].r.parts.length
  if(k>16||k<4||k>n*4||entries.some(e=>e.work.length!==e.r.parts.length))return
  const prior=entries.flatMap(e=>e.r.parts.map(p=>nodes.indexOf(p.node)))
  if(prior.some(id=>id<0))return
  const cost=entries.flatMap(e=>e.work)
  if(cost.some(x=>!Number.isFinite(x)||x<=0))return
  // The chosen number can shrink on an easy view without shrinking the
  // other camera. Gain and migration penalties discourage unnecessary IDR.
  const cap=entries.map(e=>Math.max(Math.ceil(e.work.length/4),
    Math.min(n,e.work.length,e.r.demand?.limit??n)))
  const delay=nodes.map(w=>Math.max(0,Math.min(w.delay||0,45)))
  const speed=nodes.map(w=>1/(Math.pow(w.cores,.92)*Math.max(.35,staticRate(w,cfg)??1)))
  const joint=opt.joint??.58,move=opt.move??.034
  const load=new Float64Array(2*n),count=new Int8Array(n)
  const target=budget*.83
  function evaluate(p){
    load.fill(0)
    count.fill(0)
    let moved=0,excess=0
    for(let i=0;i<k;i++){
      const j=p[i]
      if(++count[j]>4)excess++
      load[j+(i<m?0:n)]+=cost[i]*speed[j]
      if(j!==prior[i])moved++
    }
    let left=0,right=0,a=0,b=0,hot=0
    for(let i=0;i<n;++i){
      const x=load[i],y=load[i+n]
      if(x){a++;left=Math.max(left,x+y*joint+delay[i])}
      if(y){b++;right=Math.max(right,y+x*joint+delay[i])}
      hot=Math.max(hot,x+y)
    }
    excess+=Math.max(0,a-cap[0])+Math.max(0,b-cap[1])
    // Use a soft knee to avoid spending reference refreshes on sub-budget cuts.
    const u=Math.max(target,left)+.13*left
    const v=Math.max(target,right)+.13*right
    return 40*excess+Math.log(u*v)+.51*Math.log(Math.max(target,hot))+
           .38*Math.log(Math.max(u,v))+move*moved
  }
  let best=prior.slice(),score=evaluate(best)
  // Seed 2 packs descending thread-times into the least expensive free
  // worker. The two searches share no stochastic or cross-frame state.
  const order=cost.map((_,i)=>i).sort((a,b)=>cost[b]-cost[a])
  const seed=prior.slice()
  load.fill(0)
  count.fill(0)
  for(const i of order){
    let low=Infinity
    for(let j=0;j<n;++j)if(count[j]<4){
      const t=load[j]+cost[i]*speed[j]+delay[j]+(prior[i]===j?0:.7)
      if(t<low){low=t;seed[i]=j}
    }
    count[seed[i]]++
    load[seed[i]]+=cost[i]*speed[seed[i]]
  }
  for(const p of [prior.slice(),seed]){
    let v=evaluate(p)
    for(let iter=0;iter<6;++iter){
      let at=-1,swap=-1,dest=-1
      for(let i=0;i<k;++i){
        const id=p[i]
        for(let j=0;j<n;++j)if(id!==j){
          p[i]=j
          const t=evaluate(p)
          if(t<v-1e-8){v=t;at=i;dest=j;swap=-1}
        }
        p[i]=id
        for(let j=i+1;j<k;++j)if(p[j]!==id){
          const q=p[j]
          p[i]=q;p[j]=id
          const t=evaluate(p)
          if(t<v-1e-8){v=t;at=i;dest=q;swap=j}
          p[i]=id;p[j]=q
        }
      }
      if(at<0)break
      if(swap>=0)p[swap]=p[at]
      p[at]=dest
    }
    if(v<score-1e-8){best=p.slice();score=v}
  }
  if(score>=40)return
  const plan=[best.slice(0,m),best.slice(m)].map(list=>list.map(i=>nodes[i]))
  const overlap=new Set(plan[0].filter(node=>plan[1].includes(node)))
  return plan.map(owners=>({owners,overlap:overlap.size}))
}
// A near-due partner can join a dispatch without saving a stale camera.
// Check credits, visibility and pose again on the next loop. A hung peer
// cannot extend an existing timer. No delay is imposed on a lone player.
export function nearDue(active,clients,cfg,now){
  const ms=Math.min(cfg.pilotSchedule?.gather||0,4)
  if(!(ms>0)||active.length!==1||clients.length!==2)return false
  const a=active[0],b=clients.find(c=>c!==a)
  if(!a.tiles?.live||!b?.tiles?.live||b.pause||!a.elastic||!b.elastic)return false
  const r=a.tiles
  if(r.heldFrame!==a.frame){
    r.heldFrame=a.frame
    r.togetherUntil=now+ms
  }
  if(now>=r.togetherUntil||b.due>r.togetherUntil+.45)return false
  if(!b.tiles.parts.some(p=>r.parts.some(q=>q.node===p.node)))return false
  const remaining=b.tiles.parts.reduce((n,p)=>n+Number(p.waiting>0),0)
  return remaining>0&&remaining<3||remaining===0&&b.due>now
}
