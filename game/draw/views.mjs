// Cameras for game/draw/draw.py, made with the gateway's own code.
// node views.mjs OUT.bin NOW LIST [CHARTS.json]     NOW: world second of the saved weather.
// LIST has one view a line:  NAME BODY WHERE HEIGHT_M DOWN_DEG TURN_DEG SUN [WIDTH HEIGHT [ZOOM]]
//   WHERE  a place's id, or LAT,LON in degrees
//   HEIGHT_M  over the ground, "datum=METRES" above the reference sphere, or "own" for the place's arrival view
//   SUN    height of the sun in degrees, the nearest hour that has it
//   ZOOM   binoculars, 1 to 1000. Use the same camera frame as the player in space.
// or a camera that the live game reported (platform/pairs/live.mjs saves them):  NAME camera FILE.json
//   {t: world second, pos, forward, right, up, tanHalf, near: planet, dayStamp: {offset, speed} or null, w, h}. With body and eye (from the middle of that planet) it stays with the planet at any hour
import {writeFileSync,readFileSync} from 'node:fs'
const [out,now,list]=[process.argv[2],Number(process.argv[3]),process.argv[4]]
const S=process.env.GAME_SERVER
const {position,directions,domain,forward,inverse,compact}=await import(S+'/ephemeris.mjs'),{putDaylight}=await import(S+'/daylight.mjs')
const lines=readFileSync(list,'utf8').split('\n').map(l=>l.trim().split(/\s+/)).filter(l=>l[0]&&l[0][0]!=='#')
// A camera from the game needs neither the places nor the ground, which take 2 GB.
const all=lines.some(l=>l[1]!=='camera'),sites=all&&await import(S+'/sites.mjs'),{surfaceHeight}=all?await import(S+'/surface.mjs'):{}
const bodies=[[-17,-10,36,10],[24,6,69,16],[-5,3,24,1.42],[55,-22,-48,14],[-68,24,-24,11]].map((b,id)=>({id,pos:b.slice(0,3),radius:b[3]}))
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],mul=(a,s)=>a.map(v=>v*s),add=(a,b)=>a.map((v,i)=>v+b[i]),sub=(a,b)=>a.map((v,i)=>v-b[i])
const unit=a=>mul(a,1/Math.sqrt(dot(a,a))),cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],rad=Math.PI/180
// The offline manifest filter needs the same camera in each world's own
// axes. A missing chart admits the whole world. Angles alone are insufficient
// across rotating planetary sectors.
const charts=[]
function chart(c,b){
  const local=bodies[c.body],from=local?domain(c.body):-16-c.body,to=domain(b.id)
  if(!bodies[from])return null
  let eye=local?add(local.pos,c.eye):c.pos,aim=c.forward
  if(compact&&process.env.PERI_TRAVEL==='1'&&from!==to){
    const t=c.t+(c.dayStamp?.offset??0),o=position(from,t),q=position(to,t)
    const offset=forward(o.local,sub(eye,bodies[from].pos))
    eye=add(bodies[to].pos,inverse(q.local,add(mul(sub(o.center,q.center),1e-6),offset)))
    aim=inverse(q.local,forward(o.local,aim))
  }
  return [mul(sub(eye,b.pos),1e6),aim]
}
const camera=c=>{
  if(process.argv[5])charts.push(bodies.map(b=>chart(c,b)))
  const b=Buffer.alloc(736);b.writeUInt32LE(c.w,0);b.writeUInt32LE(c.h,4);let p=8
  for(const x of [c.t,c.tanHalf??.55,...c.pos,...c.forward,...c.right,...c.up])p=b.writeFloatLE(x,p)
  const left=c.t-Math.fround(c.t),q=668;if(left){b.writeFloatLE(Math.fround(left),q+12);b.writeUInt32LE(0x31534d54,q+36)}
  if(c.dayStamp)putDaylight(b,q,0,c.dayStamp,false)
  b.writeInt32LE(c.body,708);c.eye.forEach((v,i)=>b.writeDoubleLE(v,712+8*i));return b}
// What the eye is measured from, by the rule of cameras() in pool.mjs: a planet, the station, the ring that turns under the eye, or nothing.
const seat=async c=>{
  const here=id=>c.sector==null||domain(id)===c.sector
  const near=(b,reach)=>here(b.id)&&Math.hypot(...sub(c.pos,b.pos))<reach
  const planet=bodies.find(b=>near(b,b.radius+1.7));if(planet)return {body:planet.id,eye:sub(c.pos,planet.pos)}
  const game=await import(S+'/flight.mjs'),station=game.bodies.find(b=>b.kind==='station'&&near(b,.12))
  if(station)return {body:station.id,eye:sub(c.pos,station.pos)}
  const ring=here(1)&&game.ringLocal(c)
  return ring?{body:1,eye:[...ring]}:{body:c.sector==null?-1:-16-c.sector,eye:c.pos}
}
const chunks=[]
for(const [name,where0,where,height,down,turn,sun,w=1920,h=1080,zoom] of lines){
  const label=()=>{const b=Buffer.alloc(64);b.write(name);return b}
  if(where0==='camera'){
    const c=JSON.parse(readFileSync(where,'utf8'))
    chunks.push(label(),camera({w:1920,h:1080,...c,...c.eye?{}:await seat(c)}));console.log(name,'time',Math.round(c.t),'as reported by the game');continue
  }
  const body=bodies[+where0],site=/^-?[\d.]+,/.test(where)?null:sites.find(where)
  if(!site&&!/^-?[\d.]+,/.test(where)){console.error('no place',where);continue}
  let eye,forward,up
  if(height==='own'){const v=sites.visit(site,body,0,()=>-1);eye=sub(v.eye,body.pos);up=unit(eye);forward=unit(sub(v.aim,v.eye))}
  else{
    const [lat,lon]=site?[]:where.split(',').map(v=>v*rad)
    up=site?unit(site.eye):[Math.cos(lat)*Math.cos(lon),Math.sin(lat),Math.cos(lat)*Math.sin(lon)]
    const datum=height.startsWith('datum='),metres=datum?height.slice(6):height
    if(!metres||!Number.isFinite(+metres))throw Error(name+': invalid camera height')
    const ground=datum||body.id===1?0:surfaceHeight(body.id,...up)       // thousands of km over the globe's radius
    eye=mul(up,body.radius+ground+metres*1e-6)
    const ahead=site?unit(sub(sub(site.aim,site.eye),mul(up,dot(sub(site.aim,site.eye),up)))):unit(cross(Math.abs(up[1])>.95?[1,0,0]:[0,1,0],up))
    const side=cross(up,ahead),t=turn*rad,dir=add(mul(ahead,Math.cos(t)),mul(side,Math.sin(t)))
    forward=unit(add(mul(dir,Math.cos(down*rad)),mul(up,-Math.sin(down*rad))))
  }
  const rise=t=>{try{return Math.max(...directions(position(body.id,t)).map(d=>dot(d,up)))}catch{return NaN}}
  let t=now,off=9;for(let k=0;k<4000;++k)for(const s of [1,-1]){const q=now+s*k*30;if(q<0)continue;const e=Math.abs(Math.asin(Math.min(1,rise(q)))/rad-sun);if(e<off-.01){off=e;t=q}if(off<1.5)k=1e9}
  if(zoom!==undefined&&!(+zoom>=1&&+zoom<=1000))throw Error(name+': zoom must be between 1 and 1000')
  const upright=Math.abs(dot(up,forward))>.999?(Math.abs(forward[1])<.98?[0,1,0]:[1,0,0]):up,right=unit(cross(upright,forward))
  const pos=add(body.pos,eye),sector=process.env.PERI_TRAVEL==='1'&&process.env.PERI_SOLAR==='1'?domain(body.id):null
  // Named views give a planet and a whole second. A distant lens uses
  // the sector's coordinates, even outside the planet's precision shell.
  const frame=zoom!==undefined&&sector!=null&&Math.hypot(...eye)>=body.radius+1.7?{body:-16-sector,eye:pos}:{body:body.id,eye}
  chunks.push(label(),camera({w:+w,h:+h,t,pos,forward,right,up:cross(forward,right),tanHalf:.55/(zoom??1),...frame}))
  console.log(name,'time',Math.round(t),'sun',(Math.asin(Math.min(1,rise(t)))/rad).toFixed(0),'ground',body.id===1?'-':Math.round(surfaceHeight(body.id,...unit(eye))*1e6),'m')
}
if(process.argv[5])writeFileSync(process.argv[5],JSON.stringify(charts))
writeFileSync(out,Buffer.concat(chunks));process.exit(0)
