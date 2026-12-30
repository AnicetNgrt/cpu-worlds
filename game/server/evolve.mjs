// Move complete shared edges in a verified tiling. The number of streams
// stays independent of host membership. No source-specific data.
import {windows} from './windows.mjs'
import {normalizedFrame} from './fresh.mjs'
import {staticRate} from './worker-rate.mjs'
import {supplyRatio} from './supply.mjs'
const clip=(x,l,h)=>Math.max(l,Math.min(x,h))
const finite=(x,d,l,h)=>Number.isFinite(x)?clip(x,l,h):d
const yes=x=>Number.isFinite(x)&&x>0
const fields=['x','y','w','h']
const same=(a,b)=>a.x===b.x&&a.y===b.y&&a.w===b.w&&a.h===b.h
const area=a=>(a.w+a.left+a.right)*(a.h+a.top+a.bottom)

function pad(c,p){
  const {x,y,w,h}=c
  return {x,y,w,h,left:Math.min(x,p),right:Math.min(1920-x-w,p),top:Math.min(y,p),bottom:Math.min(1080-y-h,p)}
}
function integral(model,c){
  return model.work(c.x-c.left,c.y-c.top,c.w+c.left+c.right,c.h+c.top+c.bottom)
}

// Conservative fallback for a gateway without per-tile samples. Effort
// has units of summed worker thread-ms. Normalize heterogeneous owners
// before spreading that effort across their measured padded apertures.
function estimate(r,cfg,now){
  const a=normalizedFrame(r,cfg,now)
  const rates=r.parts.map(({node},i)=>{
    const learned=node.calibration?.cfg===cfg&&node.calibration?.rate
    const speed=(a?.nodes[i]===node?a.rate[i]:null)??(learned||staticRate(node,cfg)||1)
    return finite(speed*supplyRatio(node,cfg,now),1,.25,3)
  })
  const density=r.cuts.map((c,i)=>(a?a.work[i]:r.demand.work[i]*rates[i])/area(c))
  const avg=density.reduce((s,x)=>s+x,0)/density.length
  const weights=density.map(d=>.09*avg+.91*clip(d,.02*avg,8*avg))
  return {rates,work(x,y,w,h){
    let value=0
    for(let i=0;i<r.cuts.length;i++){
      const c=r.cuts[i],u=Math.min(x+w,c.x+c.w)-Math.max(x,c.x)
      if(u>0)value+=u*Math.max(0,Math.min(y+h,c.y+c.h)-Math.max(y,c.y))*weights[i]
    }
    return value
  }}
}

// A straight edge may join several neighbouring cells at T-junctions.
// At a four-way crossing the two halves can move independently. Traversing
// positive-length contacts gives the smallest set that must move together.
export function seams(cuts){
  const out=[]
  for(let axis=0;axis<2;axis++){
    const a=fields[axis],b=fields[1-axis],m=fields[axis+2],h=fields[3-axis]
    const lines=new Map()
    for(const [i,c]of cuts.entries()){
      for(const sign of [-1,1]){
        const x=c[a]+(sign>0?c[m]:0)
        if(x<=0||x>=(axis?1080:1920))continue
        let line=lines.get(x)
        if(!line)lines.set(x,line=[])
        line.push({i,sign,lo:c[b],hi:c[b]+c[h]})
      }
    }
    for(const [x,line]of lines){
      for(const seed of line){
        if(seed.seen)continue
        const part=[seed]
        seed.seen=true
        for(const v of part)for(const e of line){
          if(!e.seen&&e.sign!==v.sign&&e.lo<v.hi&&v.lo<e.hi){
            e.seen=true;part.push(e)
          }
        }
        if(part.length>=2)out.push({axis,x,part})
      }
    }
  }
  return out
}

function shift(c,axis,delta,sign,p){
  const {x,y,w,h}=c
  const add=sign>0?0:delta
  return axis?pad({x,y:y+add,w,h:h+delta*sign},p):pad({x:x+add,y,w:w+delta*sign,h},p)
}
function split(a,b,axis,d,p){
  const x=Math.min(a.x,b.x),y=Math.min(a.y,b.y)
  const w=Math.max(a.x+a.w,b.x+b.w)-x,h=Math.max(a.y+a.h,b.y+b.h)-y
  const point=16*Math.round(((axis?w:h)*.5+d)/16)
  return axis?[pad({x,y,w:point,h},p),pad({x:x+point,y,w:w-point,h},p)]:
    [pad({x,y,w,h:point},p),pad({x,y:y+point,w,h:h-point},p)]
}

// A high-cost plateau can occupy several adjacent cells. Moving just one
// seam would transfer the overload to another hot owner. Walk straight
// runs in both directions so all interior boundaries can move together.
function runs(cuts,limit){
  const out=[]
  for(let axis=0;axis<2;axis++){
    const a=fields[axis],b=fields[1-axis],m=fields[axis+2],h=fields[3-axis]
    const lines=new Map()
    for(let i=0;i<cuts.length;i++){
      const c=cuts[i],key=c[b]*4096+c[h]
      let row=lines.get(key)
      if(!row)lines.set(key,row=[])
      row.push(i)
    }
    for(const row of lines.values()){
      row.sort((i,j)=>cuts[i][a]-cuts[j][a])
      for(let start=0;start+2<row.length;start++){
        const part=[{i:row[start]}]
        for(let l=start+1;l<row.length&&l<start+limit;l++){
          const prior=cuts[row[l-1]]
          if(prior[a]+prior[m]!==cuts[row[l]][a])break
          part.push({i:row[l]})
          if(part.length>=3)out.push({axis,part:part.slice(),run:true})
        }
      }
    }
  }
  return out
}

function distribute(axis,part,cuts,cost,group,rates,loads,work,model,p,min,reach){
  const a=fields[axis],b=fields[1-axis],m=fields[axis+2],h=fields[3-axis]
  const first=cuts[part[0].i],last=cuts[part.at(-1).i],end=last[a]+last[m]
  const sum=d=>axis?model.work(first[b],first[a],first[h],d-first[a]):
    model.work(first[a],first[b],d-first[a],first[h])
  const total=sum(end)
  if(!yes(total))return
  // Remove these cells from each owner's current load. Divide available
  // throughput among the cells relying on that same physical CPU. Keep
  // the observed rendered-to-visible ratio when estimating equal finish.
  const factors=[],base=[],remaining=new Map()
  for(const {i} of part){
    const j=group[i]
    if(!remaining.has(j))remaining.set(j,{base:loads[j],count:0})
    const r=remaining.get(j)
    r.base-=cost[i]
    r.count++
  }
  let scale=0,offset=0
  for(const {i} of part){
    const c=cuts[i],r=remaining.get(group[i])
    const v=model.work(c.x,c.y,c.w,c.h)
    const f=rates[i]*clip(v/work[i],.25,1)/r.count
    factors.push(f);base.push(r.base)
    scale+=f;offset+=f*r.base
  }
  const elapsed=(total+offset)/scale
  const target=factors.map((f,i)=>Math.max(total*.04,f*(elapsed-base[i])))
  const ratio=total/target.reduce((s,v)=>s+v,0)
  let prefix=0,left=first[a],travel=0,sign=0
  const next=[]
  for(let k=0;k<part.length;k++){
    const c=cuts[part[k].i],prev=c[a]+c[m]
    let right=end
    if(k<part.length-1){
      prefix+=target[k]*ratio
      let l=Math.max(left+min,prev-reach),r=Math.min(Math.floor((end-min*(part.length-k-1))/16)*16,prev+reach)
      if(l>r)return
      while(l+16<r){
        const mid=Math.floor((l+r)/32)*16
        if(sum(mid)<prefix)l=mid
        else r=mid
      }
      right=Math.abs(sum(l)-prefix)<Math.abs(sum(r)-prefix)?l:r
    }
    if(right===prev&&left===c[a])return
    const t={...c}
    t[a]=left;t[m]=right-left
    next.push(pad(t,p))
    if(!sign)sign=Math.sign(right-prev)
    travel+=Math.abs(right-prev)
    left=right
  }
  return {next,delta:travel*sign}
}


// If most pressure follows a single coordinate, preserve the transverse
// rows or columns. Crossing them would turn a later cheap two-stream
// movement into a long connected seam that exceeds the IDR allowance.
function direction(cuts,work){
  const horizontal=new Float64Array(120),vertical=new Float64Array(68)
  let total=0,square=0
  for(let i=0;i<cuts.length;i++){
    const c=cuts[i],density=work[i]/area(c),pixels=c.w*c.h
    total+=density*pixels;square+=density*density*pixels
    for(let x=c.x/16;x<(c.x+c.w)/16;x++)horizontal[x]+=density*c.h/1080
    for(let y=c.y/16;y<(c.y+c.h)/16;y++)vertical[y]+=density*c.w/1920
  }
  const mean=total/(1920*1080)
  const spread=square/(1920*1080)-mean*mean
  if(!(spread>.24*mean*mean))return
  for(const [axis,line] of [horizontal,vertical].entries()){
    let v=0,peak=0
    for(let i=0;i<line.length;i++){
      const d=line[i]-mean
      v+=d*d*(axis&&i===line.length-1 ? .5 : 1)
      peak=Math.max(peak,line[i])
    }
    if(peak>1.8*mean&&v>(axis?67.5:120)*spread*.52)return axis
  }
}

// Exact bounded row partition for a steep, persistent spatial gradient.
// For a given completion deadline take the farthest feasible end of
// each rectangle. Removing a left prefix cannot increase the following
// rectangle's cost, so a failed greedy pass rules out that deadline.
function directedSplit(axis,part,cuts,cost,group,rates,loads,model,p,min,reach,unit){
  const groups=new Set(part.map(e=>group[e.i]))
  if(groups.size!==part.length)return
  const a=fields[axis],m=fields[axis+2],h=fields[3-axis]
  const first=cuts[part[0].i],last=cuts[part.at(-1).i],end=last[a]+last[m]
  const width=first[h],lower=Math.max(min,unit*.23/width),upper=unit*2.7/width
  let low=0,high=0
  for(const {i} of part)high=Math.max(high,loads[group[i]])
  const points=new Array(part.length)
  const make=(c,l,r)=>pad({...c,[a]:l,[m]:r-l},p)
  const across=fields[1-axis]
  const near=Math.max(0,first[across]-p)
  const length=Math.min(axis?1920:1080,first[across]+width+p)-near
  const along=axis?1080:1920
  function amount(l,r){
    const from=Math.max(0,l-p),span=Math.min(along,r+p)-from
    return axis?model.work(near,from,length,span):model.work(from,near,span,length)
  }
  function possible(bound){
    let left=first[a]
    for(let j=0;j<part.length;j++){
      const i=part[j].i,c=cuts[i],prev=c[a]+c[m],more=part.length-j-1
      const budget=(bound-loads[group[i]]+cost[i])*rates[i]
      if(!(budget>0))return false
      if(!more){
        if(end-left<lower||end-left>upper||amount(left,end)>budget)return false
        points[j]=end
        continue
      }
      let l=16*Math.ceil(Math.max(left+lower,end-more*upper,prev-reach)/16)
      let r=16*Math.floor(Math.min(left+upper,end-more*lower,prev+reach)/16)
      if(l>r||amount(left,l)>budget)return false
      while(l<r){
        const mid=16*Math.ceil((l+r)/32)
        if(amount(left,mid)<=budget)l=mid
        else r=mid-16
      }
      points[j]=left=l
    }
    return true
  }
  for(let k=0;k<11;k++){
    const middle=(low+high)*.5
    if(possible(middle))high=middle
    else low=middle
  }
  if(!possible(high))return
  let travel=0,sign=0,left=first[a]
  const next=[]
  for(const [j,{i}]of part.entries()){
    const c=cuts[i],right=points[j],d=right-c[a]-c[m]
    if(left===c[a]&&!d)return
    next.push(make(c,left,right))
    travel+=Math.abs(d)
    if(!sign)sign=Math.sign(d)
    left=right
  }
  return {next,delta:travel*sign}
}

// The maximum alone cannot distinguish a useful move when several owners
// would finish together. A convex overload term also values simultaneous
// reductions in the next few largest loads. Its scale is fixed for the
// whole search, so relieving one owner never erases pressure on its peers.
function score(loads,scale){
  let peak=0,sum=0,total=0
  for(let i=0;i<loads.length;i++){
    const t=loads[i]
    peak=Math.max(peak,t)
    const v=t*t
    sum+=v*v*v
    total+=t
  }
  scale=scale||peak||1
  return {peak,total,value:.55*peak+.70*sum/(6*scale**5)}
}

// Decoder groups can share up to twelve streams with identical coded
// dimensions. H.264 rounds the final bottom strip to a whole macroblock.
// The receiver still handles lagging, in-flight and retiring streams.
const coded=c=>(c.w+c.left+c.right)*128+Math.ceil((c.h+c.top+c.bottom)/16)
function contextBudget(cuts,options){
  if(!(options.maxContexts>0&&Number.isFinite(options.maxContexts)))return
  const maximum=Math.floor(clip(options.maxContexts,1,16))
  const price=finite(options.contextMs,.35,0,20)
  const keys=cuts.map(coded),usage=new Map()
  for(const key of keys)usage.set(key,(usage.get(key)??0)+1)
  let total=0
  for(const n of usage.values())total+=Math.ceil(n/12)
  const diff=new Map()
  return function check(gain,first,grid,second,other){
    if(!gain)return
    diff.clear()
    const change=(part,next)=>{
      for(let j=0;j<part.length;j++){
        const k=keys[part[j].i],v=coded(next[j])
        if(k===v)continue
        diff.set(k,(diff.get(k)??0)-1)
        diff.set(v,(diff.get(v)??0)+1)
      }
    }
    change(first,grid)
    if(second)change(second,other)
    let active=total,opened=0
    for(const [key,d] of diff){
      if(!d)continue
      const count=usage.get(key)??0
      const delta=Math.ceil((count+d)/12)-Math.ceil(count/12)
      active+=delta;opened+=Math.max(0,delta)
    }
    // A lower bound for active groups and the immediate old/new union.
    // If a new setting is tighter than a live layout, accept only moves
    // that reduce its requirement without opening additional groups.
    if(total>maximum?(active>=total||opened>0):
        (active>maximum||total+opened>Math.min(16,maximum+2)))return
    gain.net-=opened*price
    if(gain.net<=0)return
    gain.contexts=active
    gain.overlap=total+opened
    return gain
  }
}

// Each parent moves one complete common edge, or rotates a pair of
// rectangles. A parent preserves its exact rectangular union. Parents
// with disjoint members can therefore be combined without holes or overlap.
// Recompute the combined score on the actual owner groups before acceptance.
export function search(r,model,options={},locks=[],frame=0,p=16){
  const cuts=r.cuts,n=cuts.length
  const group=[],nodes=[],rates=[],work=[],cost=[],lag=[]
  for(let i=0;i<n;i++){
    const node=r.parts[i].node
    let j=nodes.indexOf(node)
    if(j<0){
      group[i]=nodes.length;nodes.push(node)
      lag.push(finite(model.lag?.[i],0,0,20)*finite(options.lagWeight,.5,0,1))
    }else group[i]=j
    rates.push((node?.cores||1)*finite(model.rates?.[i],1,.2,3))
    work.push(integral(model,cuts[i]))
    if(!yes(work[i]))return
    cost.push(work[i]/rates[i])
  }
  const loads=Float64Array.from(lag)
  for(let i=0;i<n;i++)loads[group[i]]+=cost[i]
  const before=score(loads)
  const average=before.total/nodes.length
  if(before.peak<finite(options.minMs,9,0,500)||before.peak<average*1.10)return
  const min=16*Math.ceil(finite(options.minSide,80,64,256)/16)
  const reach=16*Math.floor(finite(options.step,96,16,240)/16)
  const limit=Math.floor(finite(options.keys,4,2,12))
  const unit=1920*1080/n
  const confidence=finite(model.confidence,1,0,1)
  const kb=finite(options.keyDensity,.17,.01,.8)
  const maxBytes=finite(options.maxBytes,176000,16000,2000000)
  const byteMs=Math.max(.008/finite(options.mbps,52,4,10000),finite(model.perByte,0,0,.005))
  const horizon=finite(options.horizon,9,2,60)
  const threshold=Math.max(.24,before.peak*finite(options.threshold,.024,.002,.5)*(1.55-.55*confidence))
  const trial=new Float64Array(loads.length)
  const candidates=[]
  const compatible=contextBudget(cuts,options)
  let pick
  function evaluate(bytes,streams,travel){
    if(bytes>maxBytes)return
    const after=score(trial,before.peak)
    if(after.peak>before.peak+.001||after.total>before.total*1.055)return
    const gain=before.value-after.value
    const penalty=bytes*byteMs/horizon+streams*.1+Math.max(0,after.total-before.total)*.06+travel*.0015
    const net=gain-penalty
    if(net<=0)return
    return {gain,net,before,after,bytes,streams,travel}
  }
  const edges=seams(cuts)
  const directed=options.align===true?direction(cuts,work):undefined
  if((options.strip||directed!=null)&&limit>2)edges.push(...runs(cuts,Math.min(limit,6)))
  for(const {axis,part,run} of edges){
    if(directed!=null&&axis!==directed)continue
    if(part.length>limit||part.some(e=>locks[e.i]>frame))continue
    let hot=0,lo=Infinity
    for(const e of part){
      const load=loads[group[e.i]]
      hot=Math.max(hot,load);lo=Math.min(lo,load)
    }
    if(hot<.68*before.peak||hot-lo<Math.max(1.8,.11*average))continue
    let local
    const inspect=(next,tag,delta)=>{
      trial.set(loads)
      let changed=0,raw=0
      const prior=[],project=[]
      for(let j=0;j<part.length;j++){
        const i=part[j].i,c=next[j]
        if(c.w<min||c.h<min||c.w*c.h<unit*.23||c.w*c.h>unit*2.7)return
        // Only the variable fraction of a command scales with newly
        // covered pixels. Keep the prior measured work as the anchor.
        const full=integral(model,c)
        if(!yes(full))return
        const fraction=limit<=4&&(tag<2||run)?finite(options.deltaWeight,1,.1,1):1
        const estimate=fraction===1?full:work[i]+fraction*(full-work[i])
        const amount=estimate-work[i]
        trial[group[i]]+=amount/rates[i]
        prior.push(work[i]);project.push(estimate)
        if(!same(c,cuts[i])&&!r.parts[i].reset){changed++;raw+=area(c)}
      }
      let result=evaluate(raw*kb,changed,Math.abs(delta))
      if(compatible)result=compatible(result,part,next)
      if(!result||local&&result.net<=local.net)return
      const signature=[tag,Math.sign(delta),...part.map(e=>e.i)].join(',')
      local={...result,tag,part,next,delta,signature,prior,project}
    }
    if(run){
      const shape=distribute(axis,part,cuts,cost,group,rates,loads,work,model,p,min,reach)
      if(shape)inspect(shape.next,axis+6,shape.delta)
      if(directed!=null&&options.span>0&&part.length<=4){
        const spread=directedSplit(axis,part,cuts,cost,group,rates,loads,model,p,min,finite(options.span,reach,16,480),unit)
        if(spread)inspect(spread.next,axis+6,spread.delta)
      }
    }else for(let d=16;d<=reach;d+=16)for(const delta of [-d,d]){
      const next=part.map(e=>shift(cuts[e.i],axis,delta,e.sign,p))
      inspect(next,axis,delta)
    }
    if(options.turn&&directed==null&&part.length===2){
      const [u,v]=part.map(e=>cuts[e.i])
      for(const d of [0,-32,32]){
        const next=split(u,v,axis,d,p)
        inspect(next,2+axis,d);inspect([...next].reverse(),4+axis,d)
      }
    }
    if(local)candidates.push(local)
  }
  candidates.sort((a,b)=>b.net-a.net)
  const width=Math.min(candidates.length,Math.floor(finite(options.population,8,1,16)))
  for(let i=0;i<width;i++){
    let parent=candidates[i]
    if(!pick||parent.net>pick.net)pick=parent
    if(parent.part.length+2>limit)continue
    for(let j=0;j<width;j++){
      const other=candidates[j]
      if(parent.part.length+other.part.length>limit||parent.bytes+other.bytes>maxBytes||
          other.part.some(a=>parent.part.some(b=>a.i===b.i)))continue
      trial.set(loads)
      for(const candidate of [parent,other])for(const [k,e] of candidate.part.entries()){
        trial[group[e.i]]+=(candidate.project[k]-candidate.prior[k])/rates[e.i]
      }
      let combined=evaluate(parent.bytes+other.bytes,parent.streams+other.streams,parent.travel+other.travel)
      if(compatible)combined=compatible(combined,parent.part,parent.next,other.part,other.next)
      if(!combined||combined.net<=parent.net+.1)continue
      parent={...combined,part:parent.part.concat(other.part),next:parent.next.concat(other.next),
        prior:parent.prior.concat(other.prior),project:parent.project.concat(other.project),
        signature:parent.signature+'|'+other.signature}
      if(parent.net>pick.net)pick=parent
      if(parent.part.length+2>limit)break
    }
  }
  if(!pick||pick.net<=threshold)return
  const out=cuts.map(c=>fields.map(k=>c[k]))
  for(const [j,e]of pick.part.entries())out[e.i]=fields.map(k=>pick.next[j][k])
  const result=windows(n,{regionWindows:out,regionPad:p})
  if(!result)return
  pick.cuts=result
  return pick
}


// A single delayed receipt can keep the smoothed lag elevated for many
// seconds when server rendering takes several display intervals. Reopen
// only after distinct clean acknowledgements and no overdue coded frames.
// The raw receipt is the last entry of backlog's rolling minimum deque.
function ampleMedia(state,p,o,now,period){
  const ratio=finite(o.mediaRatio,0,0,.4)
  const latest=p?.floor?.at(-1)
  if(!(ratio>0&&p?.acks>=3&&p.cpu>=3*period&&p.base>0&&now>=p.last&&
       now-p.last<=1500&&latest?.[0]===p.last&&Number.isFinite(latest[1]))){
    state.clean=0
    return false
  }
  const limit=Math.max(finite(o.lagMs,10,1,100),Math.min(32,p.cpu*ratio))
  if(state.receipt!==p.last){
    const contiguous=state.receipt!=null&&p.last>state.receipt&&p.last-state.receipt<=1500
    state.clean=latest[1]-p.base<=limit?1+(contiguous?state.clean||0:0):0
    state.receipt=p.last
  }
  if(state.clean<2)return false
  for(const f of p.records?.values()??[]){
    if(f.at!=null&&now-f.at>p.base+limit)return false
  }
  return true
}

export function evolve(c,r,v,cfg,now,forecast){
  const o=cfg.cutBalance,d=r.demand,n=r.count
  if(!o?.evolve||!r.resize||!d||d.frames<finite(o.samples,2,1,6)||!Number.isSafeInteger(d.frame)||d.work?.length!==n||
      !d.work.every(yes)||!(n===12?c.resizeTwelve:n===24?c.resizeTwentyFour:
        n>24&&n<=64&&(c.resizeWide||n===29&&c.resizeTwentyNine))||
      v.w!==1920||v.h!==1080||r.guard||r.banks||r.ports||r.flex||r.shelter||
      cfg.regionFlow||cfg.regionLead||cfg.regionMosaic||cfg.regionLayout||cfg.regionWindows||
      cfg.regionDepth!==1||r.cuts?.length!==n||r.cuts.some(x=>!x.w||x.atlas)||
      r.parts?.length!==n||r.parts.some(s=>!s.node?.windows))return false
  const state=r.evolution??={changes:0,probes:0,resets:0,locks:[],budget:4,after:0}
  if(r.parts.some(s=>s.waiting||s.handoff)){
    state.transition=(state.transition||0)+1
    return false
  }
  if(state.frame===d.frame)return false
  state.frame=d.frame
  const frame=d.frames
  state.budget=Math.min(6,state.budget+finite(o.keysPerFrame,.4,.03,4))
  const pool=r.parts.map(p=>p.node)
  if(state.owners)for(let i=0;i<n;i++)if(pool[i]!==state.owners[i]){
    // A replacement invalidates only the affected owner's pressure.
    // Other edges stay live even during partial fleet turnover.
    state.locks[i]=Math.max(state.locks[i]||0,frame+1)
  }
  state.owners=pool
  if(d.reason==='link'||r.pulse?.budget?.until>now||d.drain||!Number.isFinite(now)){
    state.pick=null
    state.clean=0
    state.backing=(state.backing||0)+1
    return false
  }
  let ample=false
  if(o.wire===true&&cfg.feedback?.mediaBudget){
    // Avoid paying new IDRs while the last completed pictures are
    // building a queue on the receiver. A common propagation floor
    // does not contribute to rising lag.
    const pulse=r.pulse
    ample=ampleMedia(state,pulse,o,now,1000/(cfg.fps||60))
    if(ample)state.hold=0
    else if(pulse?.acks>=2&&now>=pulse.last&&now-pulse.last<=1500){
      const late=finite(o.lagMs,10,1,100)
      if(pulse.lag>late||pulse.backed>=2)
        state.hold=now+finite(o.restMs,900,0,5000)
    }
    if((pulse?.acks??0)<3||state.hold>now||!(now>=pulse.last&&now-pulse.last<=1500)){
      state.pick=null
      state.wire=(state.wire||0)+1
      return false
    }
  }
  if(frame<state.after||state.budget<2)return false
  const model=forecast?forecast(r,cfg,now,v):estimate(r,cfg,now)
  if(!model||model.pressure===true||!ample&&model.pressure>.58){
    state.forecast=(state.forecast||0)+1
    return false
  }
  if(ample)state.released=(state.released||0)+1
  const pad=cfg.regionPad??16
  if(![0,16,32,48,64].includes(pad))return false
  const keys=Math.min(Math.floor(state.budget),finite(o.keys,4,2,12))
  const best=search(r,model,{...o,keys},state.locks,frame,pad)
  state.probes++
  if(!best){state.pick=null;return false}
  const signature=best.signature
  const prior=state.pick
  state.pick={signature,count:prior?.signature===signature?prior.count+1:1}
  if(state.pick.count<finite(o.votes,2,1,8)||state.budget<best.part.length)return false
  const updated=d.work.slice()
  for(const [j,e]of best.part.entries()){
    const i=e.i
    updated[i]*=clip(best.project[j]/best.prior[j],.25,4)
    state.locks[i]=frame+finite(o.cool,5,2,40)
    r.parts[i].reset=true
  }
  r.cuts=best.cuts
  d.work=updated
  d.rev++
  r.previousLease=null
  state.changes++
  state.resets+=best.part.length
  state.budget-=best.part.length
  state.after=frame+finite(o.dwellFrames,2,1,30)
  state.predicted=best.before.peak-best.after.peak
  state.bytes=best.bytes
  state.last=frame
  state.pick=null
  return true
}
