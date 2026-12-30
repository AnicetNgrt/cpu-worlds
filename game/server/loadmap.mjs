// loadmap.mjs   the live picture of the load, for whoever switched it on in the page (the key left of 1): which machine drew which part of the picture, and how long it took.
// Nothing here runs while nobody watches. Without times per rectangle from the machines (PERI_SHARE_TELL_TILES=1) a whole strip is one part.
import {polyView} from './share.mjs'
const watchers=new Map()         // player -> {send,parts,timer}
const ms=()=>performance.now()
export const watching=()=>watchers.size>0
export function watch(player,send){
  const old=watchers.get(player)
  if(old){clearInterval(old.timer);watchers.delete(player)}
  if(!send)return
  const w={send,parts:[],timer:null}
  // The polygon plan also exists for orders without a direct, unsplit strip.
  // Read only the requesting player's learned field, even during a long draw.
  w.timer=setInterval(()=>{
    if(watchers.get(player)!==w)return
    const plan=polyView(player)
    if(!plan)return
    const cutoff=ms()-4000
    w.parts=w.parts.filter(p=>p.at>=cutoff)
    w.send({loadMap:{...pack(w.parts),...plan}})
  },200)
  w.timer.unref()
  watchers.set(player,w)
}
const common=(a,b)=>Math.max(0,Math.min(a.x+a.w,b.x+b.w)-Math.max(a.x,b.x))*Math.max(0,Math.min(a.y+a.h,b.y+b.h)-Math.max(a.y,b.y))
/** A finished order, called by pool.mjs. index: the strip that came early, or -1 for all of the order. rects: [[x,y,w,h,us,machine]...] in pixels of the picture, or null. */
export function drawn(node,job,time,index,rects){
  if(!job.direct)return
  for(const i of index<0?job.tiles.keys():[index]){
    const w=watchers.get(job.owners?.[i]),t=job.tiles[i];if(!w||t.segments||t.areas)continue
    const v=t.visible??t,stream=job.direct[i].stream,p={x:v.x??0,y:v.y,w:v.w??1920,h:v.h,machine:node.id,cores:node.cores,ms:Math.round(time),work:t.ms,at:ms(),stream,rects:job.tiles.length===1?rects:null}
    // A second answer for the same place (a machine that lost the race) comes after the one on the screen: it does not count.
    if(w.parts.some(q=>q.stream===stream&&p.at-q.at<30&&common(q,p)>.9*p.w*p.h))continue
    w.parts=w.parts.filter(q=>p.at-q.at<4000&&common(q,p)<=.5*Math.min(p.w*p.h,q.w*q.h));w.parts.push(p)
  }
}
export function pack(parts){
  const machines=new Set()
  const list=parts.map(p=>{
    machines.add(p.machine);const cells=[]
    for(const [x,y,w,h,us,machine] of p.rects??[]){
      const l=Math.max(x,p.x),t=Math.max(y,p.y),r=Math.min(x+w,p.x+p.w),b=Math.min(y+h,p.y+p.h);if(l>=r||t>=b)continue           // the padded edge is not shown
      machines.add(machine);cells.push(l,t,r-l,b-t,Math.max(1,Math.round(us/100)),machine)
    }
    return {at:[p.x,p.y,p.w,p.h],machine:p.machine,cores:p.cores,ms:p.ms,work:p.work,cells}
  })
  return {machines:machines.size,slowest:Math.max(0,...parts.map(p=>p.ms)),parts:list}
}
