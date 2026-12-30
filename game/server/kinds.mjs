// The grouped menu as an addition to today's list (PERI_MENU_KIND=1): landscape, culture, function and people of each place, and whether it is night there.
// Made by make-places.py. Which places there are is decided in sites.mjs alone. Without the switch nothing in here is used.
import {performance} from 'node:perf_hooks'
import {directions,position} from './ephemeris.mjs'
import {worldSecond} from './clock.mjs'
import {skyClock} from './daylight.mjs'              // only read here
export const grouped=process.env.PERI_MENU_KIND==='1'
// id: landscape, culture, function, people. null: not known, and the menu says so
export const FACTS={"town-16158":["lakeshore","terrace","farm",2962],
  "gorge":["tundra", "carver", "energy", 1545400],
  "harbour":["rainforest", "neon", "harbour", 42000],
  "pass-city":["ice", "terrace", "trade", 193000],
  "river-plain":["temperate forest", "neon", "harbour", 474000],
  "hamlet":["tundra", "terrace", "farm", 330],
  "harbour-ship":["orbit", "shipwright", "harbour", 38108],
  "ocean-capital":["open sea", "neon", "capital", 300000000],
  "moon-capital":["crater", "carver", "capital", 3118801],
  "ark":["on board", "terrace", "trade", 17640],
  "lava-bridge":["lava lake", "vault", "trade", 8800],
  "bow":["lava flow", "vault", "mine", 3100],
  "cliff-city":["cliff", "vault", "homes", 3100],
  "cave-foundry":["lava tube", "carver", "mine", 330],
  "sledge-town":["ice", "shipwright", "harbour", 550],
  "rock-island":["ice", "carver", "energy", 2400],
  "elevator-ring":["orbit", "disc", "harbour", 1665560],
  "pass-town":["tundra", "vault", "trade", 13955],
  "cloud-mast":["clouds", null, "homes", null],
  "garden-town":["cold desert", "disc", "science", 10900],
  "cloud-ring":["clouds", "cable", "harbour", 250000],
  "wheel":["planet rings", "shipwright", "homes and gardens", 35001],
  "ring-yard":["planet rings", "cable", "shipyard", 3000],
  "boulder-village":["planet rings", "neon", "trade", null],
  "hot-quay":["savanna", "shipwright", "harbour", 507],
  "warm-beach":["savanna", "neon", "harbour", 518],
  "lagoon":["temperate forest", "terrace", "harbour", 670],
  "steep-shore":["steppe", "shipwright", "harbour", 508]
}
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
// Is it night at a place, and for how many more real seconds? One planet's sun directions are worked out once and serve all its places.
const STEP=12,AHEAD=120,RADIUS=[10,16,1.42,14,11],suns=new Map()
function sunAt(body,t){
  const k=Math.floor(t/STEP),old=suns.get(body)
  if(old?.k===k)return old.list
  const list=Array.from({length:AHEAD+1},(_,i)=>directions(position(body,(k+i)*STEP))[0])
  suns.set(body,{k,list})
  return list
}
// Lit unless the planet itself is in the way. Mountains and buildings are not looked at.
function lit(s,sun){
  const d=dot(s.eye,sun)
  return d>0||Math.hypot(...s.eye.map((v,i)=>v-d*sun[i]))>RADIUS[s.body]
}
// null: day. 0: night for longer than looked ahead. Otherwise the seconds until the sun is back
export function night(s,t,rate=1){
  const list=sunAt(s.body,t)
  if(lit(s,list[0]))return null
  const i=list.findIndex(v=>lit(s,v))
  return i<0?0:Math.max(1,Math.round(i*STEP/rate))
}
// Only the two ends of the elevator have a name. All other places are called by their function, size and landscape.
const NAMED={"town-16158":"River Town",'ocean-capital':'Aster, the ocean capital','moon-capital':'Caldera, the moon capital'}
const KIND={energy:'Power',harbour:'Harbour',trade:'Trading',farm:'Farm',mine:'Mining','homes and gardens':'Garden',science:'Research',shipyard:'Shipyard',capital:'Capital'}
const WHERE={tundra:'on the tundra',rainforest:'in the rainforest',ice:'on the ice','temperate forest':'in the woods',orbit:'in orbit','open sea':'on the open sea',crater:'in a crater','on board':'on board a ship',
  'lava lake':'over a lava lake','lava flow':'in a lava flow',cliff:'on a cliff','lava tube':'in a lava tube','cold desert':'in the cold desert',clouds:'in the clouds','planet rings':'in the planet\'s rings',savanna:'on the savanna',steppe:'on the steppe'}
// The number in the place's own line in the list is newer than the table
export const people=s=>{const m=/([\d,]+) people/.exec(s.note??'');return m?Number(m[1].replaceAll(',','')):FACTS[s.id]?.[3]??null}
export function title(s){
  if(s.id==='shipstreet')return s.name||'Ship street'
  if(Object.hasOwn(NAMED,s.id))return NAMED[s.id]
  const [land,,work]=FACTS[s.id]??[],n=people(s),size=n==null?'settlement':n>=20000?'city':n>=1000?'town':'village'
  if(!work||!WHERE[land])return s.name||'Settlement'
  return (work==='shipyard'?'Shipyard':work==='homes'?size[0].toUpperCase()+size.slice(1):KIND[work]+' '+size)+' '+WHERE[land]
}
// Two places that would be called the same get their culture added, and a number if that is the same too.
export function titles(rows){
  const all=rows.map(title),twice=(list,i)=>list.filter(t=>t===list[i]).length>1
  const more=all.map((t,i)=>twice(all,i)&&FACTS[rows[i].id]?.[1]?t+', '+FACTS[rows[i].id][1]:t)
  return more.map((t,i)=>twice(more,i)?t+' '+(more.slice(0,i+1).filter(x=>x===t).length):t)
}
// rows: the running list as sites.mjs holds it, eyes in units of 1000 km
export function list(rows,solid,t=worldSecond(performance.now()*.001)){
  const called=titles(rows)
  return JSON.stringify(rows.map((s,i)=>{
    const [landscape,culture,work]=Object.hasOwn(FACTS,s.id)?FACTS[s.id]:[]
    return {id:s.id,name:called[i],text:s.text===s.note?'':s.text,body:s.body,landscape:landscape??null,culture:culture??null,function:work??null,people:people(s),
      ship:!solid.has(s.id),night:night(s,t,skyClock.current?.to??1)}
  }))
}
