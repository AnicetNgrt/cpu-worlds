// The shaped land of our places for the server: cuts, terraces, lanes, house plots and halls, as a layer over the untouched land of the planet.
// Use in place of surfaceHeight from surface.mjs, same arguments, same answer (millions of metres over the radius of the body).
// Switch: PERI_CIV_LAND=/a.land[:/b.land]. Not set: this IS the function of surface.mjs, bit for bit. Files: pack-land.mjs.
// The files are read at the start, beside the running server, and stay: reading 100 MB when somebody logs in inside a city would hold up everybody for 40 to 85 ms.
// PERI_CIV_LAND_KEEP=0: a file is read when somebody first asks within `near` of its place, and let go when nobody has asked for `idle`.
import {openSync,readSync,closeSync,readFileSync,readFile} from "node:fs"
import {createHash} from "node:crypto"
import {surfaceHeight as untouched} from "./surface.mjs"
// The squares of a cut in which it is known whether something is built: 3 rows of 10 cm at both ends and 4 at both sides of a way, all of a house plot in 25 cm.
// Which one holds this point (s along, q across), or -1: the paving of a way, whose squares of 20 cm come after these
export function rim(cut,c,s,q){
  const H=cut[c+4],W=cut[c+5],kind=cut[c+9];if(kind===1)return -1
  const step=kind===2?.25:.1,ns=Math.max(1,Math.round(2*H/step)),nq=Math.max(1,Math.round(2*W/step)),i=Math.min(ns-1,Math.max(0,Math.floor((s+H)/(2*H)*ns))),j=Math.min(nq-1,Math.max(0,Math.floor((q+W)/(2*W)*nq)))
  if(kind===2||ns<7)return i*nq+j
  if(i<3)return i*nq+j
  if(i>=ns-3)return (2+ns-i)*nq+j
  if(j<4)return 6*nq+(i-3)*8+j
  if(j>=nq-4)return 6*nq+(i-3)*8+3+nq-j
  return -1
}
export function paving(cut,c,s,q){
  const H=cut[c+4],W=cut[c+5],ns=Math.max(1,Math.round(H/.1)),nq=Math.max(1,Math.round(W/.1))
  return cells(cut,c,true)+Math.min(ns-1,Math.max(0,Math.floor((s+H)/(2*H)*ns)))*nq+Math.min(nq-1,Math.max(0,Math.floor((q+W)/(2*W)*nq)))
}
const ones=x=>{x-=x>>>1&0x55555555;x=(x&0x33333333)+(x>>>2&0x33333333);return Math.imul(x+(x>>>4)&0x0f0f0f0f,0x01010101)>>>24}
export function cells(cut,c,rimOnly){
  const kind=cut[c+9];if(kind===1)return 0
  const step=kind===2?.25:.1,ns=Math.max(1,Math.round(2*cut[c+4]/step)),nq=Math.max(1,Math.round(2*cut[c+5]/step))
  return kind===2||ns<7?ns*nq:6*nq+(ns-6)*8+(rimOnly?0:Math.max(1,Math.round(cut[c+4]/.1))*Math.max(1,Math.round(cut[c+5]/.1)))
}
const near=50e3,idle=6e5,gap=.0178
// PERI_CIV_PLACE_OF: the place.txt files that are drawn (full paths) or their sha256, separated by `:`. Every .land and .paving carries the sha256 of the place.txt it was made from; one that belongs to another place is left out. Not set: no check.
const drawn=(process.env.PERI_CIV_PLACE_OF??"").split(":").filter(Boolean).map(t=>{try{return t.includes("/")?createHash("sha256").update(readFileSync(t)).digest("hex"):t}catch(e){console.error("civ-land: "+t+" cannot be read: "+e.message);return "none"}})
const mine=h=>{const m=[...h.slice(26,32)].map((v,i)=>v.toString(16).padStart(i<5?11:9,"0")).join("");if(drawn.length&&!drawn.includes(m))throw Error("made from another place.txt ("+m.slice(0,8)+", drawn: "+drawn.map(d=>d.slice(0,8)).join(" ")+")")}
const radius=[10e6,16e6,1.42e6,14e6,11e6]
const places=(process.env.PERI_CIV_LAND??"").split(":").filter(Boolean).map(file=>{try{                      // a file that is missing or broken leaves its place out, the server goes on
  const b=new Uint8Array(256),f=openSync(file,"r");try{readSync(f,b,0,256,0)}finally{closeSync(f)}
  const h=new Float64Array(b.buffer)
  if(h[0]!==0x4c414e44||h[1]!==4)throw Error("not a land file: "+file);mine(h)
  const o=[h[3],h[4],h[5]],l=Math.hypot(...o),dot=i=>h[i]*o[0]+h[i+1]*o[1]+h[i+2]*o[2]
  return {file,id:h[2],R:radius[h[2]],way:o.map(v=>v/l),e:h.slice(6,9),u:h.slice(9,12),n:h.slice(12,15),eo:dot(6),uo:dot(9),no:dot(12),
    x0:h[15],z0:h[16],size:h[17],nx:h[18],nz:h[19],count:h[20],items:h[21],words:h[24],depths:h[25],close:Math.cos(h[22]/l),far:Math.cos((h[22]+near)/l),data:null,used:0}
}catch(e){console.error('civ-land: '+file+' left out: '+e.message);return null}}).filter(Boolean)
function load(p){try{take(p,readFileSync(p.file))}catch(e){lost(p,e)}}
function lost(p,e){p.lost=true;console.error("civ-land: "+p.file+" cannot be read: "+e.message)}
function fetch(p){if(p.asked||p.lost)return;p.asked=true;readFile(p.file,(e,f)=>{p.asked=false;if(p.data)return;try{if(e)throw e;take(p,f)}catch(x){lost(p,x)}})}       // far away there is time: no tick waits for the disk
function take(p,f){
  const need=256+p.count*48+(p.nx*p.nz+1+p.items)*4+(p.count+1)*4+p.words*12+p.depths*2;if(!(f.byteLength>=need))throw Error('cut off: '+f.byteLength+' of '+need+' bytes')
  const own=f.byteOffset%4===0,b=own?f.buffer:f.buffer.slice(f.byteOffset,f.byteOffset+f.byteLength),o=own?f.byteOffset:0,a=o+256+p.count*48,c=p.nx*p.nz+1,d=a+(c+p.items)*4,e=d+(p.count+1)*4,g=e+p.words*4
  p.data={cut:new Float32Array(b,o+256,p.count*12),first:new Uint32Array(b,a,c),list:new Uint32Array(b,a+c*4,p.items),start:new Uint32Array(b,d,p.count+1),rank:new Uint32Array(b,e,p.words),gone:new Uint32Array(b,g,p.words),deep:new Uint32Array(b,g+p.words*4,p.words),depth:new Uint16Array(b,g+p.words*8,p.depths),bytes:f.byteLength}
}
const KEEP=process.env.PERI_CIV_LAND_KEEP!=='0'
if(KEEP)for(const p of places)fetch(p)
else if(places.length)setInterval(()=>{const t=Date.now();for(const p of places)if(p.data&&t-p.used>idle)p.data=null},6e4).unref()
export const civLandState=()=>places.map(p=>({file:p.file,body:p.id,bytes:p.data?.bytes??0}))
// PERI_CIV_PLOT=1: the plot of a house is no pit. The land inside a house built into a slope is taken away down to its floor, up to 30 m; whoever came over the slope from behind fell in there, since the server knows no house walls.
// With the switch the floor of the house carries only somebody whose eye is at most 3.2 m over it, that is who came in at the door. Whoever is higher and over the untouched land stays on that land; whoever is higher and under it (from a lane cut into the slope) goes on level.
const PLOT=process.env.PERI_CIV_PLOT==='1',DOOR=3.2
// h: untouched height in metres over the radius. eye: height of whoever asks, or NaN. Same rule as Place::cut and trace() in render/civ-city.cpp.
function shape(p,x,y,z,h,eye){
  const {cut,first,list,start,rank,gone,deep,depth}=p.data,ke=p.e[0]*x+p.e[1]*y+p.e[2]*z,ku=p.u[0]*x+p.u[1]*y+p.u[2]*z,kn=p.n[0]*x+p.n[1]*y+p.n[2]*z
  const t=p.R+h,X=t*ke-p.eo,Y=t*ku-p.uo,Z=t*kn-p.no,i=Math.floor((X-p.x0)/p.size),j=Math.floor((Z-p.z0)/p.size)
  if(!(i>=0&&j>=0&&i<p.nx&&j<p.nz))return h
  const E=(p.R+eye)*ku-p.uo;let low=1e9,over=-1e9,inside=1e9,mouth=1e9,taken=false,fine=false,drop=0,level2=false
  for(let k=first[j*p.nx+i],end=first[j*p.nx+i+1];k<end;k++){
    const n=list[k],c=n*12,a=X-cut[c],b=Z-cut[c+1],s=a*cut[c+2]+b*cut[c+3]
    if(s>cut[c+4]||s<-cut[c+4])continue
    const w=b*cut[c+2]-a*cut[c+3];if(w>cut[c+5]||w<-cut[c+5])continue
    const level=cut[c+6]+cut[c+7]*s,top=level+cut[c+8]
    if(PLOT&&cut[c+9]===2&&E>level+DOOR){if(E<Y)level2=true;continue}
    if(cut[c+9]!==1){
      if(level<low)low=level;if(top>over)over=top
      let r=rim(cut,c,s,w);const small=r>=0&&cut[c+9]===0        // where ways overlap, the smallest squares know best
      if(small||!fine){
        if(r<0)r=paving(cut,c,s,w)
        if(small&&!fine){fine=true;taken=false;drop=0}
        const q=start[n]+r,i=q>>>5,bit=q&31
        if(gone[i]>>>bit&1){taken=true;if(deep[i]>>>bit&1)drop=Math.max(drop,depth[rank[i]+ones(deep[i]&(1<<bit)-1)]*.01)}
      }
    }
    if(cut[c+9]===1&&Y>level){                                       // a hall in the rock: land inside its space is its open mouth, for everybody
      const half=cut[c+5],roof=cut[c+10]?top-half+Math.sqrt(Math.max(0,half*half-w*w)):top;if(Y<roof){if(level<mouth)mouth=level;continue}
    }
    if(E<Y&&E>level-2&&E<top&&level<inside)inside=level   // somebody under the untouched land, in a covered way or a hall: its floor is his ground
  }
  const street=Y>low-.05&&Y<over&&taken?low-drop:1e9
  const under=Math.min(inside,mouth),floor=under<1e9&&!(street<=E-1)?under:street              // a hall or covered way under a street: who is not over the street stands on the lower floor
  if(level2&&!(floor<=E-1))return eye-1.85
  return floor<Y?(floor+p.uo)/ku-p.R:h
}
function layered(id,nx,ny,nz,info,range){
  const natural=untouched(id,nx,ny,nz,info,range)
  for(const p of places){
    if(p.id!==id||p.lost)continue
    const l=Math.sqrt(nx*nx+ny*ny+nz*nz),x=nx/l,y=ny/l,z=nz/l,d=x*p.way[0]+y*p.way[1]+z*p.way[2]
    if(d<p.far)continue
    p.used=Date.now()
    if(d<p.close){if(!p.data)fetch(p);continue}
    if(!p.data)load(p)
    if(!p.data)continue
    // range 0 asks for the exact ground and says nothing about who asks; without a range a long vector does.
    const eye=range?(range+gap)*1e6:range===undefined&&l>1.01?(l>1e5?l:l*1e6)-p.R:NaN
    return shape(p,x,y,z,natural*1e6,eye)*1e-6
  }
  return natural
}
// PERI_CIV_CLOCK=1, for tests: milliseconds spent in here, longest single call and sum, with or without places
export const civLandClock={longest:0,sum:0,calls:0,closed:0}
// Floors that are not land: bridges, ramps, stairs, raised streets. Switch: PERI_CIV_PAVING=/a.paving[:/b.paving], off when not set. Files: pack-paving.mjs.
// A floor carries only somebody whose eye is at least `over` above it, so it never is a wall or a roof for anybody below. Who asks without an eye (trees, the exact ground) gets the land.
const RAMP=process.env.PERI_CIV_RAMP==='1',over=RAMP?-.15:.5            // with the ramp a street up to 2 m higher carries as well: before, whoever met one 1.35 to 2 m higher went on inside it, his eye just at the paving. Nobody can stand under a deck whose top is .15 m over his eye
const decks=(process.env.PERI_CIV_PAVING??"").split(":").filter(Boolean).map(file=>{const p={file,lost:true};readFile(file,(e,f)=>{try{
  if(e)throw e;const b=f.buffer.slice(f.byteOffset,f.byteOffset+f.byteLength);if(b.byteLength<256)throw Error("cut off");const h=new Float64Array(b,0,32);if(h[0]!==0x50415645||h[1]!==2)throw Error("not a paving file");mine(h)
  const o=[h[3],h[4],h[5]],l=Math.hypot(...o),dot=i=>h[i]*o[0]+h[i+1]*o[1]+h[i+2]*o[2],[x0,z0,size,nx,nz,count,items]=h.slice(15,22),need=256+count*44+(nx*nz+1+items)*4;if(b.byteLength!==need)throw Error("cut off: "+b.byteLength+" of "+need+" bytes")
  Object.assign(p,{id:h[2],R:radius[h[2]],way:o.map(v=>v/l),e:h.slice(6,9),u:h.slice(9,12),n:h.slice(12,15),eo:dot(6),uo:dot(9),no:dot(12),x0,z0,size,nx,nz,close:Math.cos(h[22]/l),bytes:b.byteLength,
    floor:new Float32Array(b,256,count*11),first:new Uint32Array(b,256+count*44,nx*nz+1),list:new Uint32Array(b,256+count*44+(nx*nz+1)*4,items),lost:false})
}catch(x){console.error("civ-land: "+file+" left out: "+x.message)}});return p})
export const civPavingState=()=>decks.map(p=>({file:p.file,bytes:p.lost?0:p.bytes}))
// Whose turn it is. Somebody who isn't sinking and meets a higher floor from the side is raised by at most 4 m/s (or as fast as he walks, for stairs), not thrown up in one step.
// One edit in flight.mjs, at the start of a pilot's step: civWalk(p,bodies,dt). Without it every floor holds at once.
const ABOVE=process.env.PERI_CIV_FACE==='2'      // however slowly somebody is raised, his eye stays at least .15 m over the true ground
const EYE=1.85,walk={x:0,y:0,z:0,top:Infinity}
const step=decks.length?(p,bodies,dt)=>{
  const b=bodies[p.near];walk.top=Infinity;if(!b||!p.velocity)return
  const x=p.pos[0]-b.pos[0],y=p.pos[1]-b.pos[1],z=p.pos[2]-b.pos[2],l=Math.sqrt(x*x+y*y+z*z),v=p.velocity,up=(v[0]*x+v[1]*y+v[2]*z)/l*1e6
  if(!(up>-1))return                                                    // he comes down: the floor holds him at once
  const fast=Math.sqrt(Math.max(0,(v[0]*v[0]+v[1]*v[1]+v[2]*v[2])*1e12-up*up));walk.x=x/l;walk.y=y/l;walk.z=z/l;walk.top=l*1e6-radius[p.near]-EYE+(RAMP?Math.min(process.env.PERI_CIV_FACE==='2'?Math.max(18,1.2*fast):18,Math.max(4,1.2*fast)):Math.max(4,1.2*fast))*dt
}:null
// PERI_CIV_LIFT=1, at every place with or without our files: nobody is held inside the ground, and nobody is thrown up out of it. It begins when his eye is within the land itself (up to 60 m deep) and no covered lane
// or hall is around him or up to 2.5 m below his eye: who stands under a roof, or presses against it, is given the floor below him as his ground and is left alone, and so is everybody under bridges and arcades.
// Then, for this pilot alone, the ground reaches no higher than his feet plus 3 m/s, until he stands on it, and inside the rock he goes sideways at no more than 1.5 m/s. Built walls are another check and stay.
export const civLifted={people:0,most:0}
const LIFT=process.env.PERI_CIV_LIFT==="1",RISE=3,held=new WeakMap(),cap={x:0,y:0,z:0,id:-1,top:Infinity,deep:false},land=places.length?layered:untouched
const lift=LIFT?(p,bodies,dt)=>{
  cap.top=Infinity;const b=bodies[p.near];if(!b||b.descent!=="ground"||p.near===1||p.plan||p.order||p.ride||p.passenger||p.platform||p.outer||p.mode!=="manual"||!(p.agl<1e-4)){held.delete(p);return}
  const x=p.pos[0]-b.pos[0],y=p.pos[1]-b.pos[1],z=p.pos[2]-b.pos[2],l=Math.sqrt(x*x+y*y+z*z),alt=l-b.radius,rock=low=>(land(p.near,x/l,y/l,z/l,null,(p.near===0?alt-.0178:alt)-low)-alt)*1e6
  let m=held.get(p)
  if(!m){
    const deep=rock(0);if(!(deep>.05&&deep<60)||places.length&&!(rock(.5e-6)>.05&&rock(1.5e-6)>.05&&rock(2.5e-6)>.05))return
    held.set(p,m={time:30});civLifted.people++;civLifted.most=Math.max(civLifted.most,deep)
  }
  m.time-=dt;if(m.time<=0||land(p.near,x/l,y/l,z/l,null,0)<=alt-1.83e-6){held.delete(p);return}
  cap.id=p.near;cap.x=x/l;cap.y=y/l;cap.z=z/l;cap.top=alt+(RISE*dt-EYE)*1e-6;cap.deep=true
  const v=p.velocity;if(v){const up=(v[0]*x+v[1]*y+v[2]*z)/l,a=[v[0]-up*x/l,v[1]-up*y/l,v[2]-up*z/l],w=Math.hypot(...a);if(w>1.5e-6){const k=1.5e-6/w-1;p.velocity=[v[0]+a[0]*k,v[1]+a[1]*k,v[2]+a[2]*k]}}
}:null
// PERI_CIV_RAMP=1, only in our places: whoever glides along the ground (under 12 m: who has just left an edge is still 3 to 6 m up when the next one comes; under 40 m/s) is raised by it at no more than 18 m/s, .3 m in a step of 1/60 s, never in one jump. The limit holds in every step, since nobody
// knows beforehand that he will meet an edge. While the ground is more than 1.5 m over his feet he goes sideways at no more than 6 m/s, so he is through within half a second. Ground more than 8 m over his feet puts him on top at once, as before (with PERI_CIV_SLIT=1: 29 m/s up to 30 m).
export const civRamped={people:0,most:0}
// With PERI_CIV_SLIT=1 up to 40 m over the ground: 13 m over a low lane he met the bank beside it and was thrown up 8 m.
const HIGH=process.env.PERI_CIV_SLIT==="1"?40e-6:12e-6,LONG=process.env.PERI_CIV_SLIT==="1"?1.6:1.2,SLOPE=18,climbing=new WeakMap(),ramp=RAMP&&places.length?(p,bodies,dt)=>{
  const b=bodies[p.near];if(!b||b.descent!=="ground"||p.near===1||p.plan||p.order||p.ride||p.passenger||p.platform||p.outer||p.mode!=="manual"||!p.velocity||!(p.agl<HIGH)||held.has(p)){climbing.delete(p);return false}
  const x=p.pos[0]-b.pos[0],y=p.pos[1]-b.pos[1],z=p.pos[2]-b.pos[2],l=Math.sqrt(x*x+y*y+z*z),X=x/l,Y=y/l,Z=z/l;let here=false;for(const q of places)if(q.id===p.near&&!q.lost&&X*q.way[0]+Y*q.way[1]+Z*q.way[2]>=q.close)here=true
  if(!here){climbing.delete(p);return false}
  const v=p.velocity,up=v[0]*X+v[1]*Y+v[2]*Z,a=[v[0]-up*X,v[1]-up*Y,v[2]-up*Z],fast=Math.hypot(...a);if(fast>40e-6){climbing.delete(p);return false}
  const alt=l-b.radius,under=whole(p.near,X,Y,Z,null,alt-gap)*1e6-alt*1e6+EYE,high=under>8;if(under>(SLIT?30:8)){climbing.delete(p);return false}
  if(under>.03){const m=climbing.get(p)??{time:LONG};climbing.set(p,m);if(m.time===LONG)civRamped.people++;civRamped.most=Math.max(civRamped.most,under);m.time-=dt;if(m.time<=0)return false}else climbing.delete(p)
  cap.id=p.near;cap.x=X;cap.y=Y;cap.z=Z;cap.top=alt+((high?29:SLOPE)*dt-EYE)*1e-6;cap.deep=false
  if(under>1.5&&fast>6e-6){const k=6e-6/fast-1;p.velocity=[v[0]+a[0]*k,v[1]+a[1]*k,v[2]+a[2]*k]}
  return true
}:null
// PERI_CIV_SLIT=1, only in our places: an opening narrower than a body (.7 m) is floor. Where the ground under a walker is more than .35 m lower than his feet, and on two opposite sides of him, together at most .7 m apart,
// it is higher, the lower of the two sides carries him as well, for this pilot alone and only if it is no higher than .35 m over his feet: nobody is raised by it, nobody sinks into the crack.
export const civBridged={people:0,most:0}
const SLIT=process.env.PERI_CIV_SLIT==="1",BODY=.7,REACH=[.1,.2,.35,.5,.6],brim={x:0,y:0,z:0,id:-1,low:-Infinity},slit=SLIT&&places.length?(p,bodies)=>{
  brim.low=-Infinity;const b=bodies[p.near];if(!b||b.descent!=="ground"||p.near===1||p.plan||p.order||p.ride||p.passenger||p.platform||p.outer||p.mode!=="manual"||!p.velocity)return
  const x=p.pos[0]-b.pos[0],y=p.pos[1]-b.pos[1],z=p.pos[2]-b.pos[2],l=Math.sqrt(x*x+y*y+z*z),X=x/l,Y=y/l,Z=z/l,v=p.velocity;if(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]>225e-12)return
  let here=false;for(const q of places)if(q.id===p.near&&!q.lost&&X*q.way[0]+Y*q.way[1]+Z*q.way[2]>=q.close)here=true
  if(!here)return
  const alt=l-b.radius,feet=alt*1e6-EYE,at=(dx,dy,dz)=>{const a=X+dx,c=Y+dy,e=Z+dz,k=Math.sqrt(a*a+c*c+e*e);return whole(p.near,a/k,c/k,e/k,null,alt-gap)*1e6},under=at(0,0,0);if(!(under<feet-.35))return
  const t=Math.abs(X)<.8?[0,Z,-Y]:[-Z,0,X],tl=Math.hypot(...t),A=t.map(k=>k/tl),B=[Y*A[2]-Z*A[1],Z*A[0]-X*A[2],X*A[1]-Y*A[0]],m=1e-6/l
  let best=-Infinity
  for(let i=0;i<4;i++){const c=Math.cos(i*Math.PI/4)*m,d=Math.sin(i*Math.PI/4)*m,D=[A[0]*c+B[0]*d,A[1]*c+B[1]*d,A[2]*c+B[2]*d]
    const one=[],two=[];for(const q of REACH){one.push(at(D[0]*q,D[1]*q,D[2]*q))}
    if(!one.some(h=>h>under+.3&&h<=feet+.35&&h>feet-4))continue             // nothing to stand on at this side: the other needs no look
    for(const q of REACH)two.push(at(-D[0]*q,-D[1]*q,-D[2]*q))
    for(let j=0;j<REACH.length;j++)for(let k=0;k<REACH.length;k++)if(REACH[j]+REACH[k]<=BODY+1e-9){const h=Math.min(one[j],two[k]);if(h>best&&h<=feet+.35)best=h}}
  if(!(best>under+.3))return
  brim.id=p.near;brim.x=X;brim.y=Y;brim.z=Z;brim.low=best*1e-6;civBridged.people++;civBridged.most=Math.max(civBridged.most,best-under)
}:null
const bridged=(id,nx,ny,nz,h)=>{                                          // within .3 m of him
  if(!(brim.low>h)||id!==brim.id)return h
  const l=Math.sqrt(nx*nx+ny*ny+nz*nz),a=nx/l-brim.x,b=ny/l-brim.y,c=nz/l-brim.z,r=.3e-6/radius[id]*1e6;return a*a+b*b+c*c<r*r?brim.low:h
}
// PERI_CIV_RISE=1, only in our places: whoever flies low (under 80 m) and faster than 25 m/s is lifted ahead of a higher edge. The ground is looked at in ten steps along his course, close ones first, 1.15 s ahead, so the way grows with the speed;
// he climbs evenly at the least rate that brings his feet .15 m over all of it in time. The climb itself begins and ends at 150 m/s2 at most, more when he is fast (600 from 300 m/s on).
export const civRisen={people:0,most:0}
const SOON=[.025,.05,.085,.13,.19,.27,.38,.54,.78,1.15],AHEAD=process.env.PERI_CIV_RISE==="1",rising=new WeakMap(),rise=AHEAD&&places.length?(p,bodies,dt)=>{
  const b=bodies[p.near],v=p.velocity;if(!b||b.descent!=="ground"||p.near===1||p.plan||p.order||p.ride||p.passenger||p.platform||p.outer||p.mode!=="manual"||!v||!(p.agl<80e-6)){rising.delete(p);return}
  const x=p.pos[0]-b.pos[0],y=p.pos[1]-b.pos[1],z=p.pos[2]-b.pos[2],l=Math.sqrt(x*x+y*y+z*z),X=x/l,Y=y/l,Z=z/l,up=v[0]*X+v[1]*Y+v[2]*Z,a=[v[0]-up*X,v[1]-up*Y,v[2]-up*Z],fast=Math.hypot(...a)*1e6
  if(!(fast>25&&fast<800)){rising.delete(p);return}
  let here=false;for(const q of places)if(q.id===p.near&&!q.lost&&X*q.way[0]+Y*q.way[1]+Z*q.way[2]>=q.close)here=true
  if(!here){rising.delete(p);return}
  const alt=l-b.radius,feet=alt*1e6-EYE;let want=0
  for(const s of SOON){const t=s/l,h=whole(p.near,X+a[0]*t,Y+a[1]*t,Z+a[2]*t,null,alt-gap+1.2e-6)*1e6,w=(h+.15-feet)/s;if(w>want)want=w}      // on an even slope every look gives the same rate, the one the ground itself asks for: nobody is thrown up a hill. Asked 1.2 m over his eye, so that a street nearly 3 m over his feet is seen before he is under it
  want=Math.min(want,fast+10);const m=rising.get(p)??{v:0};rising.set(p,m)
  if(want>0&&m.v===0)civRisen.people++;const most=Math.min(600,150+1.5*fast)*dt;m.v+=Math.max(-most,Math.min(most,want-m.v));if(m.v<=0){m.v=0;return}
  civRisen.most=Math.max(civRisen.most,m.v);const k=m.v*1.2e-6-up;if(k>0)p.velocity=[v[0]+X*k,v[1]+Y*k,v[2]+Z*k]          // 1.2: the drive takes that much away again in the same step
}:null
// PERI_CIV_FACE=1, only in our places: nobody goes into a face of land or stone more than 1.4 m over his feet. Whoever walks or glides against one (under 40 m/s, face up to 60 m) keeps .35 m in front of it and is carried up along it,
// beginning and ending softly, at no more than 18 m/s (29 at faces over 8 m), and goes on at the top. He isn't blocked, and his eye is never inside the ground. A face over 60 m stops him.
export const civFaced={people:0,most:0}
// PERI_CIV_FACE=2 instead: a step up to .45 m as before; a face up to 2 m is climbed at walking pace (1.8 m/s up, soft at both ends) while he stands .35 m in front of it; a higher one stops him and he slides along it. Slopes and stairs are no faces:
// a face is where the ground rises more than .45 m within 12 cm.
const FACE=process.env.PERI_CIV_FACE==='1',SPLIT=process.env.PERI_CIV_FACE==='2',CLIMB=2,PACE=1.8,TURNS=[.2,-.2,.45,-.45,.75,-.75,1.05,-1.05,1.3,-1.3,1.5,-1.5,1.9,-1.9,2.4,-2.4,Math.PI],facing=new WeakMap(),split=SPLIT&&places.length?(p,bodies,dt)=>{
  const b=bodies[p.near],v=p.velocity;if(!b||b.descent!=="ground"||p.near===1||p.plan||p.order||p.ride||p.passenger||p.platform||p.outer||p.mode!=="manual"||!v||!(p.agl<80e-6)){facing.delete(p);return}
  const x=p.pos[0]-b.pos[0],y=p.pos[1]-b.pos[1],z=p.pos[2]-b.pos[2],l=Math.sqrt(x*x+y*y+z*z),X=x/l,Y=y/l,Z=z/l,up=v[0]*X+v[1]*Y+v[2]*Z,a=[v[0]-up*X,v[1]-up*Y,v[2]-up*Z],fast=Math.hypot(...a)*1e6;if(!(fast>.02&&fast<800)){facing.delete(p);return}
  let here=false;for(const q of places)if(q.id===p.near&&!q.lost&&X*q.way[0]+Y*q.way[1]+Z*q.way[2]>=q.close)here=true
  if(!here){facing.delete(p);return}
  const alt=l-b.radius,feet=alt*1e6-EYE,A=a.map(k=>k/fast*1e6),under=whole(p.near,X,Y,Z,null,alt-gap)*1e6-feet
  // the highest face in this direction within his next step and .35 m: its top over his feet, or 0
  // asked half a metre over his eye: a deck at the height of his head stops him too, before he is in it. `reach` in front of him; and to both sides of his course, so that he never slides along a wall closer than some 20 cm
  const turn=(D,t)=>{const c=Math.cos(t),q=Math.sin(t),S=[Y*D[2]-Z*D[1],Z*D[0]-X*D[2],X*D[1]-Y*D[0]];return D.map((k,i)=>k*c+S[i]*q)}
  // Whoever stands under a low slab already (its top within half a metre over his eye) may go wherever there is more room under it, but not to where there is less.
  const tight=whole(p.near,X,Y,Z,null,alt-gap+.5e-6)*1e6-feet-under,roofed=tight>.45?tight:0
  const wall=(D,way,reach=.35)=>{const far=way*dt+reach,n=Math.min(40,Math.ceil(far/.12)),steep=Math.max(.45,far/n*3.75);let was=under,top=0;for(let i=1;i<=n;i++){const k=far*i/n*1e-6/l,x=X+D[0]*k,y=Y+D[1]*k,z=Z+D[2]*k,h=whole(p.near,x,y,z,null,alt-gap+.5e-6)*1e6-feet,low=roofed?whole(p.near,x,y,z,null,alt-gap)*1e6-feet:h
    if(h>.45&&(low>.45&&low-Math.max(was,-1)>steep||h-low>.45&&h-low<roofed-.001)&&h>top)top=h;was=low}return top}
  const beside=(D,reach)=>Math.max(wall(turn(D,.9),0,reach),wall(turn(D,-.9),0,reach)),high=Math.max(wall(A,fast),beside(A,.15));if(!high){facing.delete(p);return}
  if(!facing.has(p))civFaced.people++;civFaced.most=Math.max(civFaced.most,high)
  if(high<=CLIMB&&!(whole(p.near,X,Y,Z,null,alt-gap+1e-6)*1e6-feet>EYE)){          // not with a slab over his head
    const m=facing.get(p)??{v:0};facing.set(p,m);m.v=Math.min(PACE,m.v+12*dt,Math.sqrt(16*(high+.02)));const w=m.v*1.2e-6;p.velocity=[X*w,Y*w,Z*w];return}
  facing.set(p,{v:0});const off=wall(A,0,.2)?-.8e-6:0;          // the drive presses him on against the wall: closer than 20 cm he is held off it
  for(const t of TURNS){const D=turn(A,t),way=Math.abs(t)<1.55?fast*Math.cos(t):Math.min(.6,fast);if(!wall(D,way)&&!(Math.abs(t)<1.55&&beside(D,.28))){p.velocity=[X*up+D[0]*way*1e-6+A[0]*off,Y*up+D[1]*way*1e-6+A[1]*off,Z*up+D[2]*way*1e-6+A[2]*off];return}}
  p.velocity=[X*up+A[0]*off,Y*up+A[1]*off,Z*up+A[2]*off]
}:null,face=FACE&&places.length?(p,bodies,dt)=>{
  const b=bodies[p.near],v=p.velocity;if(!b||b.descent!=="ground"||p.near===1||p.plan||p.order||p.ride||p.passenger||p.platform||p.outer||p.mode!=="manual"||!v||!(p.agl<80e-6)){facing.delete(p);return}
  const x=p.pos[0]-b.pos[0],y=p.pos[1]-b.pos[1],z=p.pos[2]-b.pos[2],l=Math.sqrt(x*x+y*y+z*z),X=x/l,Y=y/l,Z=z/l,up=v[0]*X+v[1]*Y+v[2]*Z,a=[v[0]-up*X,v[1]-up*Y,v[2]-up*Z],fast=Math.hypot(...a)*1e6;if(!(fast>.02&&fast<40)){facing.delete(p);return}
  let here=false;for(const q of places)if(q.id===p.near&&!q.lost&&X*q.way[0]+Y*q.way[1]+Z*q.way[2]>=q.close)here=true
  if(!here){facing.delete(p);return}
  const alt=l-b.radius,feet=alt*1e6-EYE;let high=0
  for(const s of [fast*dt+.35,(fast*dt+.35)/2]){const k=s*1e-6/(fast*1e-6)/l,g=whole(p.near,X+a[0]*k,Y+a[1]*k,Z+a[2]*k,null,alt-gap)*1e6-feet;if(g>high)high=g}
  const m=facing.get(p);if(!(high>1.4)){facing.delete(p);return}
  const n=m??{v:Math.max(0,up*1e6)};if(!m){facing.set(p,n);civFaced.people++}civFaced.most=Math.max(civFaced.most,high)
  n.v=high>60?0:Math.min(high>8?29:18,n.v+90*dt,Math.sqrt(2*90*(high-1.2)));const w=n.v*1.2e-6;p.velocity=[X*w,Y*w,Z*w]
}:null
const from={p:null,x:0,y:0,z:0,up:0,dt:0};
export const civWalk=step||lift||ramp||slit||rise||face||split?(p,bodies,dt)=>{if(ABOVE){const b=bodies[p.near],v=p.velocity;from.p=null;if(b&&v){const x=p.pos[0]-b.pos[0],y=p.pos[1]-b.pos[1],z=p.pos[2]-b.pos[2];from.p=p;from.x=x;from.y=y;from.z=z;from.dt=dt;from.up=(v[0]*x+v[1]*y+v[2]*z)/Math.sqrt(x*x+y*y+z*z)}}rise?.(p,bodies,dt);face?.(p,bodies,dt);split?.(p,bodies,dt);step?.(p,bodies,dt);cap.top=Infinity;brim.low=-Infinity;if(!ramp?.(p,bodies,dt))lift?.(p,bodies,dt);slit?.(p,bodies)}:null
// The highest floor under this eye (metres over the radius), or h where the land is higher
export function floorUnder(id,x,y,z,h,eye,topLimit=walk.top){
  for(const p of decks){
    if(p.lost||p.id!==id||x*p.way[0]+y*p.way[1]+z*p.way[2]<p.close)continue
    const t=p.R+eye,ku=p.u[0]*x+p.u[1]*y+p.u[2]*z,X=t*(p.e[0]*x+p.e[1]*y+p.e[2]*z)-p.eo,Y=t*ku-p.uo-over,Z=t*(p.n[0]*x+p.n[1]*y+p.n[2]*z)-p.no,i=Math.floor((X-p.x0)/p.size),j=Math.floor((Z-p.z0)/p.size)
    if(!(i>=0&&j>=0&&i<p.nx&&j<p.nz))continue
    const f=p.floor;let best=-1e9
    for(let k=p.first[j*p.nx+i],end=p.first[j*p.nx+i+1];k<end;k++){
      const c=p.list[k]*11,a=X-f[c],b=Z-f[c+1],s=a*f[c+2]+b*f[c+3],past=Math.abs(s)-f[c+4];if(past>f[c+8]||Math.abs(b*f[c+2]-a*f[c+3]-f[c+10]*s)>f[c+5]+f[c+9]*s)continue
      const top=f[c+6]+f[c+7]*s-(past>0?.03:0);if(top<=Y&&top>best)best=top
    }
    if(best>-1e9){
      let top=(best+p.uo)/ku-p.R;if(top>topLimit&&x*walk.x+y*walk.y+z*walk.z>1-1e-12)top=ABOVE?Math.max(topLimit,top-1.7):topLimit          // within some 14 m of the one whose turn it is
      return Math.max(h,top)
    }
  }
  return h
}
function floored(id,nx,ny,nz,info,range,limit=walk.top){
  const h=places.length?layered(id,nx,ny,nz,info,range):untouched(id,nx,ny,nz,info,range),l=Math.sqrt(nx*nx+ny*ny+nz*nz)
  const eye=range?(range+gap)*1e6:range===undefined&&l>1.01?(l>1e5?l:l*1e6)-radius[id]:NaN
  if(!(eye<2e4))return h
  const land=h*1e6,top=floorUnder(id,nx/l,ny/l,nz/l,land,eye,limit);return top>land?top*1e-6:h                     // no floor: the same number, to the last bit
}
const whole=decks.length?floored:places.length?layered:untouched
// The approach controller can temporarily soften an abrupt rise. The
// collision step also needs the real grade, including the oldest shelf.
export const thresholds=process.env.PERI_CIV_THRESHOLD==='1'&&places.length?{
  places,decks,shape,raw:untouched,
  nearby(id,x,y,z){
    const l=Math.sqrt(x*x+y*y+z*z)
    for(const p of places)if(p.id===id&&!p.lost&&x*p.way[0]+y*p.way[1]+z*p.way[2]>=p.close*l){
      // A replaced floor may start above the pilot. Let the usual
      // inherited-position recovery work upward from below it.
      const alt=l-p.R*1e-6
      return alt-this.level(id,x,y,z,alt)>=1.54e-6
    }
    return false
  },
  level(id,x,y,z,alt){return whole(id,x,y,z,null,alt-gap,Infinity)},
  // Cuts which expose a covered storey use the eye height to distinguish
  // a room from the street above it. Keep a little headroom on this side
  // of that switch. A high aperture remains clear under its own deck.
  reach(id,x,y,z,alt){
    const l=Math.sqrt(x*x+y*y+z*z),X=x/l,Y=y/l,Z=z/l
    const base=untouched(id,x,y,z,null,alt-gap)*1e6
    const eye=alt*1e6
    let floor=base
    for(const p of places){
      if(p.id!==id||p.lost||X*p.way[0]+Y*p.way[1]+Z*p.way[2]<p.close)continue
      if(!p.data)load(p)
      if(!p.data)break
      floor=shape(p,X,Y,Z,base,eye)
      if(eye-base<1.6&&floor<base-.05){
        const above=shape(p,X,Y,Z,base,eye+.09)
        if(Math.abs(above-eye+1.76)>.000001)floor=Math.max(floor,above)
      }
      break
    }
    return floorUnder(id,X,Y,Z,floor,eye,Infinity)*1e-6
  }
}:null
const chosen=LIFT||RAMP||SLIT?(id,nx,ny,nz,info,range)=>{
  let h=whole(id,nx,ny,nz,info,range);if(SLIT)h=bridged(id,nx,ny,nz,h);if(!(h>cap.top)||id!==cap.id)return h
  return (nx*cap.x+ny*cap.y+nz*cap.z)/Math.sqrt(nx*nx+ny*ny+nz*nz)>1-1e-12?(ABOVE&&!cap.deep?Math.max(cap.top,h-1.7e-6):cap.top):h      // within some 14 m of him
}:whole
// With PERI_CIV_FACE=2, at the end of a pilot's step (one line in flight.mjs, before `const delta=sub(p.pos,old)`): the last sweeps move him once more after the ground was asked, and a deck that lay just over his head may now be around it.
// The true ground is asked from where he really is, and his eye stands at least .15 m over it before anybody sees him. At most .3 m at once; who starts deep inside rock is brought out by the lift instead.
export const civStood={people:0,most:0}
export const civStand=ABOVE&&places.length?(p,bodies)=>{
  walk.top=Infinity;const b=bodies[p.near];                             // without his own limit: it would hide the very deck this looks for
  if(!b||b.descent!=="ground"||p.near===1||p.plan||p.order||p.ride||p.passenger||p.platform||p.outer||p.mode!=="manual"||!p.velocity||held.has(p))return
  const x=p.pos[0]-b.pos[0],y=p.pos[1]-b.pos[1],z=p.pos[2]-b.pos[2],l=Math.sqrt(x*x+y*y+z*z),X=x/l,Y=y/l,Z=z/l;if(l-b.radius>.02)return
  let here=false;for(const q of places)if(q.id===p.near&&!q.lost&&X*q.way[0]+Y*q.way[1]+Z*q.way[2]>=q.close)here=true
  if(!here)return
  // The drive itself pushes him on by about a centimetre in every step, also into a face he was just stopped at. If this step brought him onto something more than a step higher than his feet were, or into a slab over his head,
  // while he was walking (under 40 m/s along, under 5 m/s up: a step is climbed at 2, and Space is known by its key), he stays where he was: no way in, and no throw to the top. Whoever takes off is let through, and so is everybody who was in it already.
  if(from.p===p&&from.up<5e-6&&!p.keys?.has('Space')){
    const L=Math.sqrt(from.x*from.x+from.y*from.y+from.z*from.z),A=from.x/L,B=from.y/L,C=from.z/L,k=l/L,d=Math.sqrt((x-from.x*k)**2+(y-from.y*k)**2+(z-from.z*k)**2)*1e6,old=L-b.radius,feet=old*1e6-EYE
    const high=d<40*from.dt?whole(p.near,X,Y,Z,null,l-b.radius-gap)*1e6-feet:0;if(high>.45+1.2*d){const low=whole(p.near,A,B,C,null,old-gap)*1e6-feet;if(high>low+.45+1.2*d){
      // under a slab he sinks gently to the floor below him, so that he has room again to walk out; whoever is just being raised onto a step goes on rising where he is
      const down=low<-.02&&whole(p.near,A,B,C,null,old-gap+.5e-6)*1e6-feet>low+.45?-.6e-6:0,v=low>.03?0:Math.min(down,from.up),r=1+(low>.03?Math.min(low,18*from.dt)*1e-6:v*from.dt)/L
      civStood.kept=(civStood.kept??0)+1;p.pos=[b.pos[0]+from.x*r,b.pos[1]+from.y*r,b.pos[2]+from.z*r];p.velocity=[A*v,B*v,C*v];return
    }}
  }
  let up=0;for(let i=0;i<3;i++){const alt=l-b.radius+up,low=(whole(p.near,X,Y,Z,null,alt-gap)-alt)*1e6+.15;if(!(low>1e-6&&low<2))break;up+=low*1e-6}
  if(up>0){civStood.people++;civStood.most=Math.max(civStood.most,up*1e6);p.pos=[p.pos[0]+X*up,p.pos[1]+Y*up,p.pos[2]+Z*up]}
}:null
export const surfaceHeight=process.env.PERI_CIV_CLOCK==='1'?(...a)=>{const t=performance.now(),h=chosen(...a),k=performance.now()-t;civLandClock.sum+=k;civLandClock.calls++;if(k>civLandClock.longest)civLandClock.longest=k;return h}:chosen
// May no wild tree have its root here? unit direction, height of the ground in metres over the radius. Same rule as Growth::occupied(.9, 12) in render/civ-ground.hpp,
// so that the server knows no trunk that isn't drawn. null while the layer is off.
const ROOT=.9,TALL=12
export const civClosed=places.length?(id,[x,y,z],h)=>{
  for(const p of places){
    if(p.id!==id||p.lost||x*p.way[0]+y*p.way[1]+z*p.way[2]<p.close)continue
    p.used=Date.now();if(!p.data)load(p);if(!p.data)continue
    const {cut,first,list}=p.data,t=p.R+h,X=t*(p.e[0]*x+p.e[1]*y+p.e[2]*z)-p.eo,Y=t*(p.u[0]*x+p.u[1]*y+p.u[2]*z)-p.uo,Z=t*(p.n[0]*x+p.n[1]*y+p.n[2]*z)-p.no
    const i=Math.floor((X-p.x0)/p.size),j=Math.floor((Z-p.z0)/p.size);if(!(i>=0&&j>=0&&i<p.nx&&j<p.nz))return false
    for(let k=first[j*p.nx+i],end=first[j*p.nx+i+1];k<end;k++){
      const c=list[k]*12,kind=cut[c+9];if(kind&1||Y<cut[c+10]-TALL||Y>cut[c+11]+.5)continue
      const a=X-cut[c],b=Z-cut[c+1]
      if(Math.abs(a*cut[c+2]+b*cut[c+3])<cut[c+4]+ROOT&&Math.abs(b*cut[c+2]-a*cut[c+3])<cut[c+5]+ROOT)return true
    }
    return false
  }
  return false
}:null
// Does something at this point, reaching e metres to all sides, touch a cave of a place (kind 1)? Unit direction, height in metres over the radius. There the wild ground is gone and its stones with it: the same measure as Cave::touches() in civ-opencut.hpp.
// e = 0: is the point itself inside? low: how far under the floor still counts.
export const civHall=(id,x,y,z,h,e=0,low=e)=>{
  for(const p of places){
    if(p.id!==id||p.lost||x*p.way[0]+y*p.way[1]+z*p.way[2]<(e>0?Math.cos((p.edge??=Math.acos(p.close))+e/p.R):p.close))continue      // the box of the place, wider by the reach
    p.used=Date.now();if(!p.data)load(p);if(!p.data)continue
    const {cut}=p.data;if(!p.halls){p.halls=[];for(let c=0;c<cut.length;c+=12)if(cut[c+9]===1)p.halls.push(c)}
    if(!p.halls.length)continue
    const t=p.R+h,X=t*(p.e[0]*x+p.e[1]*y+p.e[2]*z)-p.eo,Y=t*(p.u[0]*x+p.u[1]*y+p.u[2]*z)-p.uo,Z=t*(p.n[0]*x+p.n[1]*y+p.n[2]*z)-p.no
    for(const c of p.halls){
      const a=X-cut[c],b=Z-cut[c+1],s=a*cut[c+2]+b*cut[c+3],w=b*cut[c+2]-a*cut[c+3],half=cut[c+5];if(Math.abs(s)>cut[c+4]+e||Math.abs(w)>half+e)continue
      const v=Y-cut[c+6]-cut[c+7]*s,tall=cut[c+8];if(v>=-low&&v<=tall+e&&(!cut[c+10]||v<=tall-half||Math.hypot(w,v-tall+half)<=half+e))return true
    }
  }
  return false
}
