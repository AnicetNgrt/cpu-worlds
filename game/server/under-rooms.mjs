// under-rooms.mjs : rooms under the ground, see put-under-server.py. Lengths here: 1 = 1e6 m, as in flight.mjs.
import {readFileSync} from 'node:fs'
const RADIUS={0:10,2:1.42,3:14,4:11},list=[]
for(const e of (process.env.PERI_CIV_UNDER??'').split(':').filter(Boolean)){
  try{
    const [dir,b]=e.split('@'),body=Number(b),L=readFileSync(dir+'/place.txt','utf8').split('\n').map(l=>l.trim().split(/\s+/)),g=k=>L.find(l=>l[0]===k).slice(1).map(Number)
    const o=g('origin').slice(0,3),a=g('axes'),A=[a.slice(0,3),a.slice(3,6),a.slice(6,9)],R=RADIUS[body]*1e6,parts=[]
    if(!(R>0)||a.length!==9||![...o,...a].every(Number.isFinite))throw Error('body, origin or axes')
    for(const l of readFileSync(dir+'/under.txt','utf8').split('\n')){
      const w=l.trim().split(/\s+/),v=w.slice(2).map(Number);if(!w[0]||w[0][0]==='#')continue
      if(!v.every(Number.isFinite))throw Error('line '+l)
      if(w[0]==='shaft'&&v.length===4&&v[2]>0)parts.push({shaft:true,x:v[0],z:v[1],r:v[2],floor:v[3]})
      else if(w[0]==='hall'&&v.length===6&&v[1]>v[0]&&v[3]>v[2]&&v[4]>v[5])parts.push({x0:v[0],x1:v[1],z0:v[2],z1:v[3],crown:v[4],floor:v[5]})
      else throw Error('line '+l)
    }
    if(!parts.length)throw Error('no room')
    // reach of the whole place from its origin, for one quick look
    const reach=Math.max(...parts.map(q=>q.shaft?Math.hypot(q.x,q.z)+q.r+Math.abs(q.floor):Math.hypot(Math.max(Math.abs(q.x0),Math.abs(q.x1)),Math.max(Math.abs(q.z0),Math.abs(q.z1)))+Math.max(Math.abs(q.floor),Math.abs(q.crown))))
    list.push({body,o,A,R,parts,reach,up:o.map(x=>x/Math.hypot(...o)),h0:Math.hypot(...o)})
    console.log(`under the ground: ${dir.split('/').pop()}, ${parts.length} rooms`)
  }catch(q){console.error(`PERI_CIV_UNDER: ${e.split('/').pop()} left out: ${q.message}`)}
}
export const rooms=list.length>0
// The room round a point (metres from the body's middle) and the height of its floor there, measured from the middle; null outside.
// wide: metres round a room that still count, for looks ahead from inside it (a hall below its crown, a shaft 60 m and more below the chart's zero).
function find(body,X,Y,Z,high,wide=0){
  for(const p of list){
    if(p.body!==body)continue
    const dx=X-p.o[0],dy=Y-p.o[1],dz=Z-p.o[2],A=p.A,x=dx*A[0][0]+dy*A[0][1]+dz*A[0][2],z=dx*A[2][0]+dy*A[2][1]+dz*A[2][2]
    if(x>p.reach||x<-p.reach||z>p.reach||z<-p.reach)continue
    const y=dx*A[1][0]+dy*A[1][1]+dz*A[1][2];let best=null
    if(y<-p.R*.5)continue
    for(const q of p.parts)if(q.shaft?(x-q.x)**2+(z-q.z)**2<(high&&y<-60?q.r+wide:q.r)**2:x>q.x0-wide&&x<q.x1+wide&&z>q.z0-wide&&z<q.z1+wide&&high&&y<q.crown)if(best===null||q.floor<best)best=q.floor
    // the floor lies level in the chart: go down along the plumb line to it
    if(best!==null){const l=Math.hypot(X,Y,Z),c=(X*A[1][0]+Y*A[1][1]+Z*A[1][2])/l;return l+(best-y)/c}
  }
  return null
}
// n: a place (its length is its distance from the middle) or a bare direction; range: height over the mean radius less .0178, if the caller gives it.
export function roomFloor(body,x,y,z,range){
  const R=RADIUS[body];if(!R)return null
  const l=Math.hypot(x,y,z),known=Math.abs(l-R)<.03&&Math.abs(l-1)>1e-9,given=typeof range==='number'&&range!==0&&range!==1,h=known?l:given?R+range+.0178:0
  // Without a height only a shaft counts; look at the height of each place's own origin.
  for(const p of list){if(p.body!==body)continue
    const k=(h?h*1e6:p.h0)/l,r=find(body,x*k,y*k,z*k,h>0,h>0?40:0);if(r!==null)return r*1e-6-R}
  return null
}
export function roomAt(body,rel){return find(body,rel[0]*1e6,rel[1]*1e6,rel[2]*1e6,true)!==null}
