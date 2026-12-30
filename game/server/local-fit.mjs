// Local cuts can be useful before a worker has an independent rate.
// A new owner pays an uncertainty premium on every incoming strip.
// Rays within the same original padded plane retain the measured cost.
import {windows} from './windows.mjs'

const attributes=['x','y','w','h']
function line(parts,costs,capacity,axis,uncertainty){
  const pos=attributes[axis],size=attributes[axis+2],extent=axis?1080:1920
  const sorted=parts.slice().sort((a,b)=>a[pos]-b[pos])
  const cells=Math.ceil(extent/16),pixel=i=>Math.min(extent,16*i)
  const total=new Float64Array(cells+1)
  let cursor=0
  for(const p of sorted){
    if(cursor!==p[pos])return
    const l=Math.max(0,cursor-16),r=Math.min(extent,cursor+p[size]+16)
    const rate=costs[p.index]*capacity[p.index]/(r-l)
    cursor+=p[size]
    for(let i=p[pos]/16;i*16<cursor;i++)total[i+1]=total[i]+rate*(pixel(i+1)-pixel(i))
  }
  if(cursor!==extent)return
  let prev=[{end:0,peak:0,moment:0,moves:0}]
  for(const p of sorted){
    const first=p[pos]/16,last=Math.ceil((p[pos]+p[size])/16)
    const left=Math.max(0,first-1),right=Math.min(cells,last+1)
    const ownRate=costs[p.index]/(pixel(right)-pixel(left))
    const factor=uncertainty/capacity[p.index]
    const shift=Math.floor(.52*p[size]/16),next=[]
    const lo=last===cells?cells:Math.max(4,last-shift)
    const hi=last===cells?cells:Math.min(cells-4,last+shift)
    const min=Math.max(64,.52*p[size]),max=1.55*p[size]
    for(let end=lo;end<=hi;end++){
      const finish=pixel(end),b=Math.min(cells,end+1),j=Math.min(b,right)
      const endCost=total[b]-total[j],endPixel=pixel(j)
      let prevBest,best=Infinity,count=Infinity,energy=Infinity,pay=0
      for(let k=0;k<prev.length;k++){
        const q=prev[k],width=finish-q.end*16
        if(width<min)break
        if(width>max||q.peak>best)continue
        const a=Math.max(0,q.end-1),i=Math.max(a,left)
        if(i>=j)continue
        const own=ownRate*(endPixel-16*i)
        const extra=endCost+total[i]-total[a]
        const price=own+extra*factor
        const peak=Math.max(q.peak,price),moment=q.moment+price*price
        const moves=q.moves+Number(q.end!==first||end!==last)
        if(peak<best||peak===best&&(moves<count||moves===count&&moment<energy)){
          prevBest=q;best=peak;count=moves;energy=moment;pay=price
        }
      }
      if(prevBest)next.push({end,start:16*prevBest.end,width:finish-16*prevBest.end,
        index:p.index,price:pay,peak:best,moves:count,moment:energy,prev:prevBest})
    }
    prev=next
  }
  return prev[0]
}
function score(cost){
  return .8*Math.max(...cost)+.2*(cost.reduce((s,v)=>s+v**6,0)/cost.length)**(1/6)
}
export function localFit(r,cfg,field){
  const o=cfg.cutBalance,n=r.count,d=r.demand
  if(o?.local!==true||!o.verify||(cfg.regionPad??16)!==16||d?.active!==n||r.crop||
     d.reason!=='compute'||new Set(r.parts.map(p=>p.node)).size!==n)return
  const capacity=field?.capacity??r.parts.map(p=>p.node.cores**(cfg.elasticPower??.92))
  const cost=r.cuts.map((c,i)=>{
    const work=field?field.density[i]*(c.w+c.left+c.right)*(c.h+c.top+c.bottom):d.work[i]
    return work/capacity[i]
  })
  if(cost.some(x=>!Number.isFinite(x)||x<=0))return
  const prior=score(cost)
  let best
  for(const axis of [0,1]){
    const groups=new Map(),fixed=attributes[1-axis],span=attributes[3-axis]
    for(const c of r.cuts){
      const id=c[fixed]*2048+c[span]
      if(!groups.has(id))groups.set(id,[])
      groups.get(id).push(c)
    }
    const rects=r.cuts.map(p=>[p.x,p.y,p.w,p.h]),prices=cost.slice()
    for(const group of groups.values()){
      if(group.length<2)continue
      const peak=Math.max(...group.map(c=>cost[c.index]))
      const min=Math.min(...group.map(c=>cost[c.index]))
      if(peak<1.4*min||peak<.72*prior)continue
      let plan=line(group,cost,capacity,axis,1.65)
      if(!plan||plan.peak>.9*peak)continue
      while(plan.prev){
        rects[plan.index][axis]=plan.start
        rects[plan.index][axis+2]=plan.width
        prices[plan.index]=plan.price
        plan=plan.prev
      }
    }
    const gain=1-score(prices)/prior
    if(gain<.14||best&&gain<=best.gain)continue
    const cuts=windows(n,{regionWindows:rects,regionPad:16})
    if(cuts)best={cuts,gain,cols:cuts.filter(c=>c.y===0).length,split:true,local:true}
  }
  return best
}
