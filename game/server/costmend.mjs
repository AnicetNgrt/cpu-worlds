// costmend.mjs   a learned cost that is no number (or below 0) never reaches the solver and never stays in a map: the cell gets its last good value, else the mean of its good neighbours. Pure calculation.
// Without this one such cell stayed for good (the average of a bad value and good ones is bad) and the solver refused every layout from then on ("piece timing").
const W=120,H=68,N=W*H
export const mending={maps:0,cells:0,last:0,near:0,plans:0,units:0,times:0,first:null}      // maps found bad, their cells, of them from the last good map, from the neighbours; plans whose costs were bad only at the end; machines' factors; times refused at the door
const good=v=>v>=0&&v<1e9
// The sum is no number or endless as soon as one value is: one addition a cell, and the search only when it is needed.
const clean=(a,low)=>{let s=0,m=0;for(let i=0;i<a.length;i++){const v=a[i];s+=v;if(v<m)m=v}return s-s===0&&(!low||m>=0)}
// The mean of the nearest good cells, four rings far; beyond that the mean of all good ones, and 1 when there is none at all (searching on for every cell of a wholly bad map took seconds).
function finder(a){
  let sum=0,count=0;for(let i=0;i<N;i++)if(good(a[i])){sum+=a[i];count++}
  const all=count?sum/count:1
  return i=>{
    if(!count)return 1
    const x=i%W,y=i/W|0;for(let d=1;d<5;d++){let s=0,n=0
      for(let r=Math.max(0,y-d);r<=Math.min(H-1,y+d);r++)for(let c=Math.max(0,x-d);c<=Math.min(W-1,x+d);c++){if(Math.max(Math.abs(r-y),Math.abs(c-x))!==d)continue;const v=a[r*W+c];if(good(v)){s+=v;n++}}
      if(n)return s/n}
    return all}
}
/** h: a map {log,sure,out,dev?,run?} right after learning. Its last good values are kept beside it (h.good); whoever turns or clears the map sets h.good to null. Returns the number of cells mended. */
export function mendMap(h,name=''){
  if(clean(h.out,true)&&clean(h.log)&&clean(h.sure,true)&&(!h.dev||clean(h.dev,true))&&(!h.run||clean(h.run))){
    if(!h.good)h.good={out:Float64Array.from(h.out),log:Float64Array.from(h.log),sure:Float64Array.from(h.sure)};else{h.good.out.set(h.out);h.good.log.set(h.log);h.good.sure.set(h.sure)}
    return 0}
  const g=h.good,bad=[];for(let i=0;i<N;i++)if(!good(h.out[i])||!Number.isFinite(h.log[i])||!good(h.sure[i])||h.dev&&!good(h.dev[i])||h.run&&!Number.isFinite(h.run[i]))bad.push(i)
  mending.maps++;mending.cells+=bad.length;mending.first??={name,cell:bad[0],cells:bad.length,out:String(h.out[bad[0]]),log:String(h.log[bad[0]]),sure:String(h.sure[bad[0]])}
  if(!g)for(const i of bad)h.out[i]=NaN
  const near=g?null:finder(h.out)
  for(const i of bad){
    if(g){h.out[i]=g.out[i];h.log[i]=g.log[i];h.sure[i]=Math.min(1,g.sure[i]);mending.last++}      // hardly sure: the next good time counts fully again
    else{const v=near(i);h.log[i]=Math.log(v+1e-3);h.sure[i]=0;mending.near++}
    if(h.dev)h.dev[i]=.3;if(h.run)h.run[i]=0}
  if(!g)for(const i of bad)h.out[i]=Math.max(1e-4,Math.exp(h.log[i])-1e-3)
  return bad.length
}
/** The costs a plan is made from. The same array when all is well, else a mended copy. */
export function soundCosts(heat){
  if(clean(heat,true))return heat
  const o=Float64Array.from(heat),near=finder(heat);let n=0;for(let i=0;i<o.length;i++)if(!good(heat[i])){o[i]=near(i);n++}
  mending.plans++;mending.cells+=n;mending.near+=n;mending.first??={name:'plan',cells:n};return o
}
/** Factors that are made from their own old value: once no number, they would stay so and spoil every cell their machine draws. */
export function soundUnits(nodes,q){
  for(const n of nodes)for(const k of ['partUnit','partPace','pace','crewPace','partWay'])if(n[k]!==undefined&&!((n[k]>0||k==='partWay'&&n[k]===0)&&n[k]<1e6)){n[k]=undefined;if(k==='partUnit')n.partUnitN=0;mending.units++;mending.first??={name:k,machine:n.id}}
  if(q.lag!==undefined&&!(q.lag>0&&q.lag<1e6)){q.lag=undefined;mending.units++;mending.first??={name:'lag'}}
}
/** Is this the time of a piece? took: thread-ms, tile: [x,y,w,h]. */
export function soundTime(tile,took,node){
  if(took>=0&&took<1e9&&tile[2]>0&&tile[3]>0)return true
  mending.times++;mending.first??={name:'time',took:String(took),tile:tile.join(),machine:node?.id};return false
}
