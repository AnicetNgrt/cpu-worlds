// Points where somebody can be set down in a town: eyes over its floors, away from every wall. The server reads them beside the walls (civ-course.mjs).
//   node start.mjs FEET_DIR NAME SERVER_DIR      writes FEET_DIR/NAME.near2.ways, `x y z` a line, metres from the planet's middle
import {readFileSync,writeFileSync} from 'node:fs'
const [dir,name,server]=process.argv.slice(2),{structures}=await import(server+'/structures.mjs')
const lines=f=>readFileSync(`${dir}/${f}`,'utf8').split('\n').map(l=>l.trim().split(/\s+/)),place=lines('place.txt')
const origin=place.find(w=>w[0]==='origin').slice(1,4).map(Number),a=place.find(w=>w[0]==='axes').slice(1,10).map(Number),EYE=1.85,ROOM=1.2,APART=30
const world=(x,y,z)=>[0,1,2].map(i=>origin[i]+a[i]*x+a[3+i]*y+a[6+i]*z),city=structures(`${dir}/${name}.near2`),kept=[]
for(const w of lines('extra.txt'))if(w[0]==='stand'){
  const [x,y,z,ax,az,half,wide,slope]=w.slice(1).map(Number);let best=null
  for(const s of [0,-.4,.4,-.8,.8])for(const q of [0,-.4,.4,-.8,.8]){                 // the first point with room for a body that is far from the others
    const u=s*half,v=q*wide,p=world(x+ax*u-az*v,y+slope*u+EYE,z+az*u+ax*v);if(best||kept.some(k=>Math.hypot(p[0]-k[0],p[1]-k[1],p[2]-k[2])<APART))continue
    if((city.nearest(p,ROOM)?.gap??ROOM)>=ROOM)best=p}
  if(best)kept.push(best)
}
writeFileSync(`${dir}/${name}.near2.ways`,kept.map(p=>p.map(v=>v.toFixed(4)).join(' ')).join('\n')+'\n');console.log(name,kept.length,'points to be set down at')
