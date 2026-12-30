// What keeps ships out of our buildings, for the hook course.predict in assist.mjs. Synchronous and read only.
//   const city=structures('city.near')
//   const course=city.course(at,{hull,margin})     at: the ship, metres from the planet's middle, in the pilot's axes. hull: [[x,y,z,r],...] balls that cover
//                                                  the ship, metres from `at` in the same axes. margin: metres kept free round it
//   course.predict(dir,horizon,wanted)             null, or {distance,normal,source}: metres along dir to the first contact, outward unit normal
//   course.work                                    after predict: how much it had to look at, a measure of its cost that is the same on every machine
//   course.clearance(reach)                        metres between hull and nearest body, less the margin; never larger than the truth; reach if there is none
// Things that move: course.movers=[{id,at,velocity,r}], metres and m/s in the same axes. They meet the ship at the speed `wanted`; velocity is then in the answer.
// The bodies lie in a left-handed chart (east, up, north). That turn, and the way back for the normal, happens in here only.
import {createRequire} from 'node:module'
const model=createRequire(import.meta.url)('./near.node')
const LEAST=1e-3

function meet(movers,at,hull,margin,dir,horizon,wanted,best){
  for(const m of movers){
    const w=m.velocity??[0,0,0],speed=Math.max(wanted,1e-6)
    // Relative path per metre the ship flies
    const v=[dir[0]-w[0]/speed,dir[1]-w[1]/speed,dir[2]-w[2]/speed],vv=v[0]*v[0]+v[1]*v[1]+v[2]*v[2]
    if(vv<1e-18)continue
    for(const b of hull){
      const d=[at[0]+b[0]-m.at[0],at[1]+b[1]-m.at[1],at[2]+b[2]-m.at[2]],dd=d[0]*d[0]+d[1]*d[1]+d[2]*d[2],dv=d[0]*v[0]+d[1]*v[1]+d[2]*v[2]
      if(dv>=0||dd<1e-12)continue
      const gap=Math.sqrt(dd)-b[3]-m.r,r=b[3]+m.r+(gap>margin?margin:Math.max(0,.5*gap)),out=dv*dv-vv*(dd-r*r)
      if(out<=0)continue
      const s=dd<=r*r?0:(dd-r*r)/(-dv+Math.sqrt(out))
      if(s>horizon||(best&&s>=best.distance))continue
      const n=[d[0]+v[0]*s,d[1]+v[1]*s,d[2]+v[2]*s],l=Math.hypot(n[0],n[1],n[2])
      best={distance:Math.max(LEAST,s),normal:[n[0]/l,n[1]/l,n[2]/l],source:m.id,velocity:w}
    }
  }
  return best
}

// Reading without making anybody wait: const job=fetching(file); as soon as fetched(job) is true, structures(job)
export const fetching=file=>model.fetch(file),fetched=job=>!!model.done(job)
export function structures(file,{thin=0}={}){
  const n=new Float64Array(16+4*64),place=model.open(file,thin,n)
  const [bytes,parts,...c]=model.facts(place)
  return {bytes,parts,origin:c.slice(0,3),east:c.slice(3,6),up:c.slice(6,9),north:c.slice(9,12),middle:c.slice(12,15),radius:c[15],
    // The body nearest to a point: {gap, normal, house}, or null if none is within reach. For somebody on foot (walk/walk.mjs)
    nearest(p,reach){n[0]=p[0];n[1]=p[1];n[2]=p[2];n[6]=reach;return model.clear(place)?{gap:n[0],normal:[n[1],n[2],n[3]],house:n[5]}:null},
    course(at,{hull=[[0,0,0,2]],margin=1}={}){
      if(!hull.length||hull.length>64)throw new RangeError('a hull has 1 to 64 balls')
      return {movers:null,work:0,
        predict(dir,horizon,wanted=0){
          n[0]=at[0];n[1]=at[1];n[2]=at[2];n[3]=dir[0];n[4]=dir[1];n[5]=dir[2];n[6]=horizon;n[7]=margin;n[8]=hull.length
          for(let i=0,k=16;i<hull.length;i++)for(let j=0;j<4;j++)n[k++]=hull[i][j]
          let best=null
          const met=model.sweep(place);this.work=n[9]+10
          if(met)best={distance:Math.max(LEAST,n[0]),normal:[n[1],n[2],n[3]],source:`house:${n[5]}:${n[6]}`}
          return this.movers?meet(this.movers,at,hull,margin,dir,horizon,wanted,best):best
        },
        clearance(reach=100){
          let least=reach
          for(const b of hull){n[0]=at[0]+b[0];n[1]=at[1]+b[1];n[2]=at[2]+b[2];n[6]=reach+b[3]+margin
            if(model.clear(place))least=Math.min(least,n[0]-b[3]-margin)}
          return least
        }}
    }}
}
