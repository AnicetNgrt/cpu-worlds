// Cameras for game/draw/draw.py, made with the gateway's own code.
// node views.mjs OUT.bin NOW LIST      NOW: world second of the saved weather.
// LIST has one view a line:  NAME BODY WHERE HEIGHT_M DOWN_DEG TURN_DEG SUN [WIDTH HEIGHT]
//   WHERE  a place's id, or LAT,LON in degrees      HEIGHT_M  over the ground, or "own" for the place's own arrival view
//   SUN    height of the sun in degrees, the nearest hour that has it
import {writeFileSync,readFileSync} from 'node:fs'
const [out,now,list]=[process.argv[2],Number(process.argv[3]),process.argv[4]]
const S=new URL('../server',import.meta.url).pathname
const sites=await import(S+'/sites.mjs'),{position,directions}=await import(S+'/ephemeris.mjs'),{surfaceHeight}=await import(S+'/surface.mjs')
const bodies=[[-17,-10,36,10],[24,6,69,16],[-5,3,24,1.42],[55,-22,-48,14],[-68,24,-24,11]].map((b,id)=>({id,pos:b.slice(0,3),radius:b[3]}))
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],mul=(a,s)=>a.map(v=>v*s),add=(a,b)=>a.map((v,i)=>v+b[i]),sub=(a,b)=>a.map((v,i)=>v-b[i])
const unit=a=>mul(a,1/Math.sqrt(dot(a,a))),cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],rad=Math.PI/180
const camera=c=>{const b=Buffer.alloc(736);b.writeUInt32LE(c.w,0);b.writeUInt32LE(c.h,4);let p=8
  for(const x of [c.t,.55,...c.pos,...c.forward,...c.right,...c.up])p=b.writeFloatLE(x,p)
  const left=c.t-Math.fround(c.t),q=668;if(left){b.writeFloatLE(Math.fround(left),q+12);b.writeUInt32LE(0x31534d54,q+36)}
  b.writeInt32LE(c.body,708);c.eye.forEach((v,i)=>b.writeDoubleLE(v,712+8*i));return b}
const chunks=[]
for(const line of readFileSync(list,'utf8').split('\n')){
  const [name,where0,where,height,down,turn,sun,w=1920,h=1080]=line.trim().split(/\s+/);if(!name||name[0]==='#')continue
  const body=bodies[+where0],site=/^-?[\d.]+,/.test(where)?null:sites.find(where)
  if(!site&&!/^-?[\d.]+,/.test(where)){console.error('no place',where);continue}
  let eye,forward,up
  if(height==='own'){const v=sites.visit(site,body,0,()=>-1);eye=sub(v.eye,body.pos);up=unit(eye);forward=unit(sub(v.aim,v.eye))}
  else{
    const [lat,lon]=site?[]:where.split(',').map(v=>v*rad)
    up=site?unit(site.eye):[Math.cos(lat)*Math.cos(lon),Math.sin(lat),Math.cos(lat)*Math.sin(lon)]
    const ground=body.id===1?0:surfaceHeight(body.id,...up)              // thousands of km over the globe's radius
    eye=mul(up,body.radius+ground+height*1e-6)
    const ahead=site?unit(sub(sub(site.aim,site.eye),mul(up,dot(sub(site.aim,site.eye),up)))):unit(cross(Math.abs(up[1])>.95?[1,0,0]:[0,1,0],up))
    const side=cross(up,ahead),t=turn*rad,dir=add(mul(ahead,Math.cos(t)),mul(side,Math.sin(t)))
    forward=unit(add(mul(dir,Math.cos(down*rad)),mul(up,-Math.sin(down*rad))))
  }
  const rise=t=>{try{return Math.max(...directions(position(body.id,t)).map(d=>dot(d,up)))}catch{return NaN}}
  let t=now,off=9;for(let k=0;k<4000;++k)for(const s of [1,-1]){const q=now+s*k*30;if(q<0)continue;const e=Math.abs(Math.asin(Math.min(1,rise(q)))/rad-sun);if(e<off-.01){off=e;t=q}if(off<1.5)k=1e9}
  const upright=Math.abs(dot(up,forward))>.999?[0,1,0]:up,right=unit(cross(upright,forward))
  const b=Buffer.alloc(64);b.write(name);chunks.push(b,camera({w:+w,h:+h,t,pos:add(body.pos,eye),forward,right,up:cross(forward,right),body:body.id,eye}))
  console.log(name,'time',Math.round(t),'sun',(Math.asin(Math.min(1,rise(t)))/rad).toFixed(0),'ground',body.id===1?'-':Math.round(surfaceHeight(body.id,...unit(eye))*1e6),'m')
}
writeFileSync(out,Buffer.concat(chunks));process.exit(0)
