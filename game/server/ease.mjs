// Free flight slows down smoothly near built things: PERI_FLY_EASE=1. Without it nothing here is ever called.
// Top speed = 12 m/s + 1 per second of the distance to the nearest hull or deck, and 12 m/s + .7 per second of the free way ahead (looked up to 4 km). The slower one counts.
// Flying away from the nearest surface is not slowed by the first rule, only by something ahead. Holding the fast key switches both off: then all is as before.
// Distances come from travel's wall files (PERI_EASE_WALLS=FOLDER with structures.mjs, near.node, PLACE.near2), made from the same pieces the picture uses.
// With travel's solid-ships package in (civ-course.mjs beside this file and PERI_CIV_NEAR set) its own walls are asked and none are read here.
// Otherwise PERI_EASE_WALLS=FOLDER. gapAt() is the only call into either. A file that is missing or still loading means: no limit at that place.
import {existsSync} from 'node:fs'
import {pathToFileURL} from 'node:url'
import {find} from './sites.mjs'
export const enabled=process.env.PERI_FLY_EASE==='1'
// 1 tempers climb and descent, 2 also tempers a normal departure
// over an edge. Holding the fast key still bypasses both.
const onDeck=process.env.PERI_CIV_VERTICAL
const verticalRate=onDeck==='1'||onDeck==='2',allAxes=onDeck==='2'
const FOLDER=process.env.PERI_EASE_WALLS,REACH=4000,WIDE=64000,FLOOR=12,NEAR=1,AHEAD=.7
const smooth=x=>{x=Math.max(0,Math.min(1,x));return x*x*(3-2*x)},dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const places=[]
let civ=null
if(enabled&&process.env.PERI_CIV_NEAR&&existsSync(new URL('./civ-course.mjs',import.meta.url)))try{civ=await import('./civ-course.mjs');if(!civ.civGap||!civ.civWay||!civ.civCities().length)civ=null;else for(const c of civ.civCities())places.push({id:c.file,body:c.body,origin:c.origin})}catch(e){civ=null;console.error('fly ease without solid-ships: '+e.message)}
if(enabled&&FOLDER&&!civ)try{
  const {fetching,fetched,structures}=await import(pathToFileURL(FOLDER+'/structures.mjs'))
  for(const id of (process.env.PERI_SITES||'').split(',').map(s=>s.trim()).filter(Boolean)){
    const file=`${FOLDER}/${id}.near2`,site=find(id);if(!site||!existsSync(file))continue
    const place={id,body:site.body,walls:null},job=fetching(file)
    const look=setInterval(()=>{try{if(!fetched(job))return;clearInterval(look);place.walls=structures(job);places.push(place);console.log('fly ease: '+id)}catch(e){clearInterval(look);console.error('fly ease off at '+id+': '+e.message)}},50)
    look.unref()
  }
}catch(e){console.error('fly ease off: '+e.message)}
export const ready=()=>civ?places.map(p=>p.id.split('/').pop().split('.')[0]):places.map(p=>p.id)
// at: metres from the planet's middle. {gap, normal or null, ahead}, or null if no such place is near
function gapAt(body,at,dir){
  let out=null
  if(civ){
    const g=civ.civGap(at,body,REACH)??civ.civGap(at,body,WIDE)
    if(g)return {signed:true,gap:g.gap,normal:g.normal,ahead:g.gap<REACH?civ.civWay(at,body,dir,REACH)??Infinity:Infinity}
    // Outside the range in which travel reads a ship: the distance to its middle counts, so that nobody comes into that range too fast.
    for(const {body:b,origin:o} of places)if(b===body){const d=Math.hypot(at[0]-o[0],at[1]-o[1],at[2]-o[2]);if(d<WIDE*2&&(!out||d<out.gap))out={gap:d,normal:d>1?at.map((x,i)=>(x-o[i])/d):null,ahead:Infinity}}
    return out
  }
  for(const {body:b,walls:w} of places){
    if(b!==body)continue
    const far=Math.hypot(at[0]-w.middle[0],at[1]-w.middle[1],at[2]-w.middle[2])-w.radius
    if(far>WIDE||out&&far>out.gap)continue
    const n=w.nearest(at,REACH)??w.nearest(at,WIDE),gap=n?n.gap:WIDE
    if(!out||gap<out.gap)out={gap,normal:n?.normal??null,ahead:far<REACH?w.course(at,{hull:[[0,0,0,2]],margin:0}).predict(dir,REACH)?.distance??Infinity:Infinity}
  }
  return out
}
// The highest speed allowed here, in the server's unit (1e6 m/s). bodies, here: as in flight.mjs; dir: unit vector of the wanted thrust
export function limit(pos,bodies,dir,fast,here,local=0,vertical=false){
  if(fast||!places.length||dot(dir,dir)<.5)return Infinity
  let least=Infinity,seen=-1
  for(const {body} of places){
    if(body===seen||!here(body))continue
    seen=body;const c=bodies[body].pos,g=gapAt(body,[(pos[0]-c[0])*1e6,(pos[1]-c[1])*1e6,(pos[2]-c[2])*1e6],dir)
    if(!g)continue
    const leave=g.normal?1-smooth(dot(dir,g.normal)/.5):1
    least=Math.min(least,(FLOOR+NEAR*g.gap)/Math.max(1e-9,leave),FLOOR+AHEAD*g.ahead)
    // Ordinary climb and descent use the nearest installed hull in both
    // directions. Never treat a loading radius or site centre as a deck.
    if(verticalRate&&(vertical||allAxes)&&local>0&&g.signed&&g.gap<REACH){
      const close=vertical?2.6+.88*Math.max(0,g.gap-1.85):FLOOR+NEAR*g.gap
      const full=Math.min(least,local*1e6)
      // Meet the existing speed continuously over the clear approach.
      if(close<full)least=close*(full/close)**smooth((g.gap-64)/(REACH-64))
    }
  }
  return least*1e-6
}
