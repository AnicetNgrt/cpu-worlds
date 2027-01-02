// Use the gateway's maps and movement code. Measure the camera cone and
// change of direction in inertial axes, even when crossing a chart boundary.
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {fileURLToPath} from 'node:url'
const root=fileURLToPath(new URL('..',import.meta.url)).replace(/\/$/,'')
const load=name=>JSON.parse(readFileSync(root+'/'+name,'utf8'))
const settings=load('settings/gateway.json'),cities=load('config.json').cities
for(const [key,value] of Object.entries(settings))process.env[key]=String(value).replaceAll('{game}',root)
process.env.PERI_CURVE_INLINE='1'
process.env.PERI_SITES=cities.join(',')
const flight=await import('../server/flight.mjs')
const {position,forward}=await import('../server/ephemeris.mjs')
const {shortcut,atEach}=await import('../server/sites.mjs')
const sites=new Set([...cities,...settings.PERI_MENU_MORE.split(',')])
const sub=(a,b)=>a.map((v,i)=>v-b[i]),dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0)
const len=a=>Math.hypot(...a),mul=(a,k)=>a.map(v=>v*k),unit=a=>mul(a,1/len(a))
const dt=1/120,cone=24*Math.PI/180
let samples=0,straight=0,seen=0,area=0
await new Promise(resolve=>setTimeout(resolve,3000)) // load contact maps and warm the planner
for(const key of ['shore','forest']){
  const site=shortcut(key)
  if(!site)continue
  assert.ok(atEach(site).length)
  const p=flight.spawn(1)
  flight.control(p,{[key]:1})
  assert.equal(p.order?.site?.id,site.id,key)
}
for(const site of sites){
  const p=flight.spawn(1)
  let t=20000,last=null,count=0
  for(let i=0;i<120;i++)flight.tick(p,dt,[],t+=dt)
  flight.control(p,{site})
  for(let i=0;i<4000;i++){
    flight.tick(p,dt,[],t+=dt)
    assert.ok([...p.pos,...p.forward,...p.up,p.speed].every(Number.isFinite),site)
    if(!p.plan&&!p.order)break
    const c=p.plan?.curve
    if(!c)continue
    count++
    const A=position(p.sector,t),B=position(c.to,t)
    const eye=forward(A.local,mul(sub(p.pos,flight.bodies[p.sector].pos),1e6))
    const offset=sub(eye,sub(B.center,A.center))
    const view=forward(A.local,p.forward),goal=sub(forward(B.local,c.aim),offset)
    const center=sub(forward(B.local,c.toC),offset),ray=unit(goal)
    // Only the destination sphere can occlude the point in this estimate.
    const z=Math.min(len(goal),Math.max(0,dot(center,ray)))
    const occluded=len(sub(center,mul(ray,z)))<c.R1-1
    const aimed=dot(view,ray)>Math.cos(cone)
    if(aimed&&!occluded)seen++
    if(aimed||dot(view,unit(center))>Math.cos(cone+Math.asin(Math.min(1,c.R1/len(center)))))area++
    if(p.speed>1e-5){
      const direction=forward(A.local,unit(p.motion))
      if(last&&dot(last,direction)>Math.cos(.05*Math.PI/180))straight++
      last=direction
    }
  }
  assert.equal(p.landedSite,site,site)
  assert.ok(count,site+' had no guided leg')
  samples+=count
}
console.log({routes:sites.size,samples,straight,seen,area})
process.exit(0)
