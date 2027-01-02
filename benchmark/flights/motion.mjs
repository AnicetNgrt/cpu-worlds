// node benchmark/flights/motion.mjs OUT --game GAME [--time SECOND]
// node benchmark/flights/motion.mjs OUT --cameras FILE...    for reusing a fixed survey
// Each input camera is the native slot produced by draw/views.mjs.
// Coordinates inside a planet chart are measured in millions of metres.
import {readFileSync,writeFileSync,mkdirSync,mkdtempSync,rmSync} from 'node:fs'
import {execFileSync} from 'node:child_process'
import {tmpdir} from 'node:os'
import {parseArgs} from 'node:util'
import {resolve,join} from 'node:path'
import {fileURLToPath,pathToFileURL} from 'node:url'
const plus=(p,q)=>p.map((x,i)=>x+q[i])
const scale=(p,k)=>p.map(x=>x*k)
const add=(p,q,k)=>plus(p,scale(q,k))
const dot=(p,q)=>p.reduce((s,x,i)=>s+x*q[i],0)
const unit=p=>scale(p,1/Math.hypot(...p))
const cross=([x,y,z],[a,b,c])=>[y*c-z*b,z*a-x*c,x*b-y*a]
const planets=[[-17,-10,36],[24,6,69],[-5,3,24],[55,-22,-48],[-68,24,-24]]
// zoom gives range in metres, peak magnification, tilt from vertical and
// the distance in metres along the original sightline to the target.
export const routes=JSON.parse(readFileSync(new URL('./motion.json',import.meta.url),'utf8'))
export const duration=10000
export function readCameras(data){
  if(!data.length||data.length%800)throw Error('Expected 800-byte labeled cameras')
  const map=new Map()
  for(let i=0;i<data.length;i+=800){
    const name=data.toString('ascii',i,i+64).split('\0')[0]
    const camera=data.subarray(i+64,i+800)
    if(map.has(name)||!name||camera.readUInt32LE(0)!==1920||camera.readUInt32LE(4)!==1080)
      throw Error('Bad camera '+name)
    map.set(name,camera)
  }
  return map
}
const triple=(b,f)=>[0,1,2].map(i=>b.readFloatLE(f+4*i))
function define({id,world,zoom,raise=0},b){
  const spin=!zoom
  const fv=unit(triple(b,28))
  const rv=unit(cross(triple(b,52),fv))
  const uv=unit(cross(fv,rv))
  const base=b.readInt32LE(708)
  const ground=[0,1,2].map(i=>b.readDoubleLE(712+i*8))
  const point=raise?add(ground,unit(ground),raise*1e-6):ground
  if(base!==world||!point.every(Number.isFinite)||
      Math.hypot(...add(plus(planet(world),point),triple(b,16),-1))>1e-5)
    throw Error('Expected a local camera at '+id)
  const t=b.readFloatLE(8)+b.readFloatLE(680)+b.readFloatLE(684)
  const raw={id,world,spin,t,cam:b,seat:base,eye:point,pos:plus(planet(world),point),fv,rv,uv,max:1,range:0}
  if(spin)return raw
  const [range,max,tilt,aim]=zoom,angle=tilt*Math.PI/180
  const target=add(point,fv,aim*1e-6)
  const vertical=unit(target)
  const lateral=add(fv,vertical,-dot(fv,vertical))
  const tangent=unit(Math.hypot(...lateral)>1e-6?lateral:rv)
  const f=tilt===0?fv:unit(add(scale(vertical,-Math.cos(angle)),tangent,Math.sin(angle)))
  const r=unit(cross(tilt===0?uv:vertical,f)),u=unit(cross(f,r))
  const local=add(target,f,-range*1e-6)
  // In space the engine expects absolute coordinates in the system's
  // frame. Cinder and Pelagos occupy the same sector.
  const outside=Math.hypot(...local)>=[10,16,1.42,14,11][world]+1.7
  const pos=plus(planet(world),local)
  return {...raw,seat:outside?-16-(world===2?0:world):world,eye:outside?pos:local,pos,fv:f,rv:r,uv:u,max,range}
}
function planet(k){if(!planets[k])throw Error('Unknown world');return planets[k]}
export function pose(s,timeMs){
  const t=Math.max(0,Math.min(duration,timeMs)),leg=t/5000
  const a=leg<=1?leg:2-leg
  // Constant yaw speed or constant log magnification. An immediate reversal
  // at five seconds stresses changes in direction and detail residency.
  const angle=s.spin?Math.PI*a:0
  const c=Math.cos(angle),b=Math.sin(angle)
  const forward=add(scale(s.fv,c),s.rv,b)
  const right=add(scale(s.rv,c),s.fv,-b)
  const up=s.uv,zoom=Math.exp(Math.log(s.max)*a)
  return {forward,right,up,zoom,tanHalf:s.cam.readFloatLE(12)/zoom,pos:s.pos,seconds:s.t+t/1000}
}
export function encode(s,p){
  const b=Buffer.from(s.cam)
  const t=Math.fround(p.seconds),left=p.seconds-t
  b.writeFloatLE(t,8)
  b.writeFloatLE(p.tanHalf,12)
  const a=[...p.pos,...p.forward,...p.right,...p.up]
  a.forEach((v,i)=>b.writeFloatLE(v,16+i*4))
  // The survey is made without a clock override, motion blur or peers.
  if(b.readUInt32LE(64)||![0,0x31534d54].includes(b.readUInt32LE(704)))throw Error('Unexpected camera metadata')
  b.writeFloatLE(left,680)
  b.writeFloatLE(left-Math.fround(left),684)
  b.writeUInt32LE(left?0x31534d54:0,704)
  b.writeInt32LE(s.seat,708)
  s.eye.forEach((x,i)=>b.writeDoubleLE(x,712+8*i))
  if(![t,p.tanHalf,...a,...s.eye].every(Number.isFinite)||!(p.tanHalf>0))
    throw Error('Invalid pose '+s.id)
  return b
}
export function catalog(files){
  const cameras=new Map()
  for(const file of files)for(const [id,b] of readCameras(readFileSync(file))){
    if(cameras.has(id))throw Error('Duplicate camera '+id)
    cameras.set(id,b)
  }
  const runs=new Map()
  for(const route of routes){
    const {id,zoom}=route
    if(!/^[a-z0-9-]+$/.test(id)||runs.has(id)||!cameras.has(id))throw Error('Check location '+id)
    if(zoom&&(zoom.length!==4||!zoom.every(Number.isFinite)||zoom[0]<=0||zoom[1]<=1||zoom[1]>1000))
      throw Error('Bad zoom at '+id)
    runs.set(id,define(route,cameras.get(id)))
  }
  if(runs.size!==50||[...runs.values()].filter(x=>x.spin).length!==25)throw Error('Unbalanced suite')
  return runs
}

// The player skips eight lead cameras when timing at 24 Hz.
// Time zero is the last warm camera. The two legs end at frames 120 and 240.
export function tape(s){
  const parts=[]
  for(let i=-7;i<=240;i++){
    const p=pose(s,i*1000/24)
    if(i<0)p.seconds=s.t+i/24
    parts.push(encode(s,p))
  }
  return Buffer.concat(parts)
}
export function routeName(s){return (s.spin?'turn-':'zoom-')+s.id}
// Build the same starting views as draw.py. Give the gateway its own
// settings and data root so no live time, weather or player input leaks in.
export function survey(game,second,directory){
  if(!Number.isFinite(second)||second<0)throw Error('Expected world time in seconds')
  const root=resolve(game)
  const load=f=>JSON.parse(readFileSync(join(root,f),'utf8'))
  const env={PATH:process.env.PATH,HOME:process.env.HOME,LC_ALL:'C',
    PERI_SITES:load('config.json').cities.join(','),GAME_SERVER:join(root,'server')}
  const cache=join(directory,'cache')
  mkdirSync(join(cache,'heads'),{recursive:true})
  for(const [k,v] of Object.entries(load('settings/gateway.json')))
    env[k]=String(v).replaceAll('{game}',root).replaceAll('{cache}',cache)
  const file=join(directory,'views'),out=join(directory,'survey.bin')
  writeFileSync(file,routes.map(r=>[r.id,r.world,r.place,r.camera,1920,1080].join(' ')).join('\n')+'\n')
  execFileSync(process.execPath,[fileURLToPath(new URL('../../game/draw/views.mjs',import.meta.url)),out,String(second),file],
    {cwd:root,env,stdio:['ignore',2,2]})
  return out
}
export function generate(out,runs){
  mkdirSync(out,{recursive:true})
  for(const s of runs.values()){
    const id=routeName(s)
    writeFileSync(join(out,id),tape(s))
    console.log(JSON.stringify({id,seconds:10,frames:240,lead:8,at:s.t}))
  }
}

if(process.argv[1]&&pathToFileURL(resolve(process.argv[1])).href===import.meta.url){
  const {values,positionals:[out,...files]}=parseArgs({allowPositionals:true,options:{
    game:{type:'string'},time:{type:'string'},cameras:{type:'boolean'}
  }})
  if(values.cameras&&out&&files.length&&!values.game&&!values.time)generate(out,catalog(files))
  else if(values.game&&out&&!files.length&&!values.cameras){
    const tmp=mkdtempSync(join(tmpdir(),'cpuw-motion-'))
    try{generate(out,catalog([survey(values.game,Number(values.time??720),tmp)]))}
    finally{rmSync(tmp,{force:true,recursive:true})}
  }else throw Error('motion.mjs OUT --game GAME [--time SECOND] or OUT --cameras FILE...')
}
