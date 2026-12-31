// Points chosen by chance on a world, to judge the land without choosing the view. Prints a list of views for game/draw/draw.py.
// node points.mjs WORLD N [SEED] [KIND] > views.txt      WORLD: pelagos aurelia cinder vesper glacia. SEED: a number, the same number gives the same points; without one a new one is taken and printed.
// KIND: only for Pelagos, one of the words that `node points.mjs kinds` prints: all N points lie on that kind of land, for a check before landing.
// Or `sky`, on every world with air: N points to judge clouds and sky, from the ground to 1,000 km, in turn 8 by day and 8 with the sun 1 to 7 degrees high. Near the ground the eye looks up.
// Or `night`, on every world with ground: N points on land with both suns 12 to 40 degrees under the horizon, in turn from 1.7 m, 20 m, 300 m and 10 km.
// N points are shared out evenly over 8 distances, from the globe to 2 m over the ground. On every world a point is as likely as its area; on Pelagos half of them lie on land, a quarter on coasts, a quarter at sea.
// Aurelia: three of five points over and in its clouds, two over and in its rings. The cameras are files in the folder CAMERAS (points-cameras).
// Needs the environment of game/draw/views.mjs: the gateway's settings, GAME_SERVER, and NOW, the world second of the saved weather.
import {mkdirSync,writeFileSync} from 'node:fs'
const WORLDS=['pelagos','aurelia','cinder','vesper','glacia'],RADIUS=[10,16,1.42,14,11]      // thousands of km, like all lengths here that are not called metres
const [world,count,seedText,wanted]=process.argv.slice(2),body=WORLDS.indexOf(world)
const SEA=7790,R=RADIUS[body]*1e6,S=process.env.GAME_SERVER,NOW=+process.env.NOW
const add=(a,b)=>a.map((v,i)=>v+b[i]),mul=(a,s)=>a.map(v=>v*s),dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],unit=a=>mul(a,1/Math.hypot(...a)),cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
// What a place on Pelagos is, from its climate and its ground. The first line that fits. f: metres over the sea, mean warmth in degrees, how wet the soil is, 0 to 1 (half of the land has under .24), height between the lowest and highest of 8 points 5 km away, share of sea there and 60 km away
const KINDS={
  'sea-ice':f=>f.sea&&f.frozen>.5,'open-sea':f=>f.sea&&!f.coast,island:f=>f.coast&&f.seaFar>.99,coast:f=>f.coast,
  'ice-cap':f=>f.warmth<-12,'high-mountains':f=>f.relief>900,tundra:f=>f.warmth<-2,desert:f=>f.wet<.2,'northern-forest':f=>f.warmth<5&&f.wet>.33,
  steppe:f=>f.wet<.33,'temperate-forest':f=>f.warmth<17,rainforest:f=>f.warmth>21&&f.wet>.6,savanna:()=>true}
if(world==='kinds'){console.log(Object.keys(KINDS).join('\n'));process.exit(0)}
const sky=wanted==='sky',night=wanted==='night'
if(body<0||!(+count>0)||sky&&(body===1||body===2)||night&&body===1||wanted&&!sky&&!night&&(body||!KINDS[wanted])){console.error('node points.mjs WORLD N [SEED] [KIND]   see the top of this file');process.exit(1)}
const seed=seedText?+seedText:Math.floor(Math.random()*1e9);let state
const chance=()=>{state=state+0x6d2b79f5>>>0;let t=Math.imul(state^state>>>15,state|1);t^=t+Math.imul(t^t>>>7,t|61);return ((t^t>>>14)>>>0)/4294967296}
const {position,directions,inverse}=await import(S+'/ephemeris.mjs'),{surfaceHeight}=body===1?{}:await import(S+'/surface.mjs'),{seasonSite,seasonAt}=body?{}:await import(S+'/season.mjs')
const anywhere=()=>{const y=2*chance()-1,a=2*Math.PI*chance(),r=Math.sqrt(1-y*y);return [r*Math.cos(a),y,r*Math.sin(a)]}
const metres=n=>surfaceHeight(body,...n)*1e6-SEA
const round=(n,away)=>{const e=unit(cross([0,1,0],n)),u=cross(n,e);return Array.from({length:8},(_,k)=>unit(add(n,add(mul(e,away/RADIUS[0]*Math.cos(k*Math.PI/4)),mul(u,away/RADIUS[0]*Math.sin(k*Math.PI/4))))))}
function facts(n){
  const height=metres(n),near=round(n,.005).map(metres),far=round(n,.06).map(metres),{wet}=seasonSite(...n),s=seasonAt(...n,Math.max(0,height),NOW)
  const level=s.seaIce>.2?1.6:.01,sea=height<=level,share=v=>v.filter(h=>h<=level).length/8,seaNear=share(near)      // ice on the sea is up to 1.6 m high
  return {height,sea,level,near,coast:seaNear>0&&seaNear<1||sea!==seaNear>.5,seaFar:share(far),relief:Math.max(...near)-Math.min(...near),wet,warmth:s.annualC,frozen:s.seaIce}
}
const kind=f=>Object.keys(KINDS).find(k=>KINDS[k](f))
// The spot on the waterline between a point on land and one at sea, then a little inland: from close by, 5 km from the shore is no coast.
function shore(n,f,height){
  const others=round(n,.005),k=f.near.findIndex(h=>(h<=f.level)!==f.sea);let land=f.sea?others[k]:n,sea=f.sea?n:others[k]
  for(let i=0;i<24;i++){const m=unit(add(land,sea));if(metres(m)<=f.level)sea=m;else land=m}
  const inland=unit(add(land,mul(sea,-1))),back=Number.isFinite(inland[0])?Math.min(height,2000)*chance()*1e-6/RADIUS[0]:0
  return unit(add(land,mul(inland,back)))
}
// Is the brighter sun hidden from a body's direction n by another world? As the sky has them, and as the game draws the shade.
const shaded=(n,at,sun)=>[0,2,3,4,1].some(o=>{if(o===body)return false;const away=add(inverse(at.local,add(position(o,at.t).center,mul(at.center,-1))),mul(n,-R)),along=dot(away,sun);return along>0&&Math.hypot(...add(away,mul(sun,-along)))<RADIUS[o]*1e6+.02*along})      // with the half shade round it
// The moment nearest to the saved weather at which the brighter sun stands `high` degrees over this point, give or take 1.5, and nothing hides it.
function daytime(n,high){
  for(let k=0;k<4000;k++)for(const s of k?[1,-1]:[1]){
    const t=NOW+s*k*30;if(t<0)continue;const at=position(body,t),sun=directions(at)[0]
    if(Math.abs(Math.asin(dot(sun,n))*180/Math.PI-high)<1.5&&!shaded(n,at,sun))return t
  }
  return NaN
}
// The same for a night: the higher of both suns stands there.
function nighttime(n,high){
  for(let k=0;k<4000;k++)for(const s of k?[1,-1]:[1]){
    const t=NOW+s*k*30;if(t<0)continue
    if(Math.abs(Math.asin(Math.max(...directions(position(body,t)).map(d=>dot(d,n))))*180/Math.PI-high)<1.5)return t
  }
  return NaN
}
// How high, in metres, and how far the eye looks down, in degrees. The globe fills the picture; on a small world the next step comes nearer, so that it is one.
const STEPS=[['globe',1.4*R,90],['3000km',Math.min(3e6,.6*R),90],['300km',3e5,50],['60km',6e4,35],['10km',1e4,20],['1km',1e3,12],['100m',100,8],['2m',2,4]]
// Aurelia has no ground: its last five steps are heights over the floor of the clouds, whose tops reach some 200 km.
if(body===1)for(const [k,low,high] of [[3,25e4,28e4],[4,14e4,22e4],[5,8e4,14e4],[6,3e4,8e4],[7,3e3,3e4]])STEPS[k][3]=[low,high]
if(sky)STEPS.splice(0,8,['1000km',1e6,60],['300km',3e5,50],['60km',6e4,30],['20km',2e4,12],['10km',1e4,8],['3km',3e3,0],['300m',300,-10],['2m',2,-15])
if(night)STEPS.splice(0,8,...[1,2].flatMap(()=>[['1.7m',1.7,8],['20m',20,12],['300m',300,15],['10km',1e4,20]]))
const RINGS=[2e7,3e6,3e5,6e4,1e4,1e3,100,2],POLE=unit([-.28,.94,.20]),folder=process.env.CAMERAS||'points-cameras',CENTRES=[[-17,-10,36],[24,6,69],[-5,3,24],[55,-22,-48],[-68,24,-24]]
// One line for draw.py: a camera in a file, looking `down` degrees below the horizon and `turn` degrees round from east.
function camera(name,t,eye,up,east,down,turn){
  const d=down*Math.PI/180,a=turn*Math.PI/180,level=add(mul(east,Math.cos(a)),mul(cross(up,east),Math.sin(a))),forward=unit(add(mul(level,Math.cos(d)),mul(up,-Math.sin(d))))
  const right=cross(level,up),file=`${folder}/${name}.json`;writeFileSync(file,JSON.stringify({t,body,eye,pos:add(CENTRES[body],eye),forward,right,up:cross(right,forward)}));console.log(`${name} camera ${file}`)
}
function ring(name,k){      // over the sunlit or the dark side, never in the shade of the planet
  const sun=directions(position(1,NOW)),u=unit(cross(POLE,[1,0,0])),v=cross(POLE,u);let arm,r,p
  do{r=Math.sqrt(19.1**2+chance()*(34.8**2-19.1**2));const a=2*Math.PI*chance();arm=add(mul(u,Math.cos(a)),mul(v,Math.sin(a)));p=mul(arm,r)}while(!sun.some(s=>dot(p,s)>0||Math.hypot(...add(p,mul(s,-dot(p,s))))>16.3))
  const up=mul(POLE,chance()<.5?1:-1);camera(name,NOW,add(p,mul(up,RINGS[k]*1e-6)),up,arm,[60,50,40,30,20,12,8,4][k],360*chance())
}
mkdirSync(folder,{recursive:true})
console.log(`# ${world} seed ${seed}${wanted?' '+wanted:''}, made by planets/check/points.mjs`)
for(let i=0;i<+count;i++){
  state=Math.imul(seed+1,0x9e3779b1)+Math.imul(i+1,0x85ebca6b)>>>0      // each point has its own chance: when the land changes, the other points stay
  const k=i%8,turn=Math.floor(360*chance()),low=sky&&Math.floor(i/8)%2===1,name=`${world}-${STEPS[k][0]}${low?'-low':''}-${String(i+1).padStart(3,'0')}`
  if(body===1&&Math.floor(i/8)%5>2){ring(name.replace(STEPS[k][0],'ring-'+['20000km','3000km','300km','60km','10km','1km','100m','2m'][k]),k);continue}
  let high=night?-12-28*chance():low?2.5+3*chance():16.5+42*chance(),n,f=null,t,tries=0;const want=['land','coast','land','sea'][Math.floor(i/8)%4]
  for(;;){
    if(++tries>200000){console.error('no such place found:',wanted);process.exit(1)}
    n=anywhere()
    if(night&&body===0&&metres(n)<=1.6)continue
    if(wanted==='sea-ice'){if(!(seasonAt(...n,0,NOW).seaIce>.5))continue;high=5+53*chance();if(Number.isNaN(daytime(n,high)))continue}      // rare, and cheap to ask before the ground is; near the poles the sun stays low
    if(body===0&&!sky&&!night){
      if(!wanted&&want!=='coast'&&(want==='sea')!==(metres(n)<=1.6))continue
      f=facts(n);if(wanted?kind(f)!==wanted:want!==(f.coast?'coast':f.sea?'sea':'land'))continue
      if(f.coast&&STEPS[k][1]<2e4)n=shore(n,f,STEPS[k][1])
    }
    if(!Number.isNaN(t=(night?nighttime:daytime)(n,high)))break
  }
  const height=STEPS[k][3]?STEPS[k][3][0]+(STEPS[k][3][1]-STEPS[k][3][0])*chance():STEPS[k][1],ground=body===1?0:surfaceHeight(body,...n)
  if(f)console.log(`# ${name}: ${kind(f)}, ${Math.round(f.height)} m, ${f.warmth.toFixed(0)} C, wet ${f.wet.toFixed(2)}`)
  camera(name,t,mul(n,RADIUS[body]+ground+height*1e-6),n,unit(cross(Math.abs(n[1])>.95?[1,0,0]:[0,1,0],n)),STEPS[k][2],turn)
}
process.exit(0)
