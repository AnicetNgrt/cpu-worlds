// The same stations define the server's signed clearance field and the
// renderer's tapered panels. Regenerate the C++ rows with
// node lab/tandem/habitat/keels.mjs --write
// Dimensions are thousandths of the axial half-length. Each row gives
// z, x, y, semi-beam, semi-height and corner cut as a percentage.
// Negative z is aft. At every scale +Y faces away from the planet.
import {crown} from './habitat-crowns.mjs'
const planes=[[],[],[],[],[]]
export {planes}
export const lengths=[72000,52500,64000,58000,76500]
// The outer berth carries a longer hull whose full breadth is about a
// tenth of its world's apparent diameter when seen from the far field.
export const flagship=[1010000,1520000,185000,1330000,1100000]
function append(rows,material,mirror,...points){
  for(let i=1;i<points.length;++i){
    const l=points[i-1],r=points[i]
    if(!(l[0]<r[0]&&l[3]>0&&l[4]>0&&r[3]>0&&r[4]>0))throw Error('Invalid capital line')
    // A rib across the centreline is already its own reflection.
    rows.push({material,mirror:mirror&&(l[1]!==0||r[1]!==0),l,r})
  }
}
for(const [style,rows] of planes.entries()){
  const line=(m,...p)=>append(rows,m,false,...p)
  const pair=(m,...p)=>append(rows,m,true,...p)
  const skin=['thermal','ceramic','shield','carbon','cerulean'][style]
  // Deep, chamfered keel, stepped aft shoulders, and two refractory shoes.
  line('shield',[-963,0,-12,74,45,36],[-814,0,-9,143,69,32],[-494,0,-14,149,67,48],
    [-103,0,-33,82,39,52],[455,0,-18,62,43,44],[802,0,-12,73,39,37],[1000,0,0,30,22,49])
  pair('burnish',[-1000,79,-10,42,37,41],[-936,89,-10,49,41,33],[-766,119,-8,68,61,51])
  pair(skin,[-940,92,11,45,32,31],[-744,109,14,92,69,36],[-581,117,6,104,57,38])
  line('graphite',[-862,0,41,88,39,31],[-742,0,75,104,44,19],[-548,0,66,103,39,37],[-456,0,21,89,29,53])
  line('stateroom',[-805,0,90,77,13,38],[-735,0,105,107,9,37],[-555,0,93,105,9,43],[-497,0,61,96,7,48])
  line('ceramic',[-824,0,93,63,8,47],[-737,0,121,111,12,22],[-561,0,107,108,11,25],[-493,0,71,91,9,28])
  // A ventral maw and a raised pressure brow enclose the bow transfer rail.
  line(skin,[563,0,-4,102,40,44],[786,0,-9,112,58,48],[945,0,-6,57,37,48],[999,0,0,31,24,46])
  pair('brass',[822,80,3,33,26,48],[954,38,7,18,18,42],[999.75,18,0,13,14,52])
  line('panorama',[774,0,39,91,8,36],[871,0,36,82,9,43],[981,0,17,34,6,31])
  line('ceramic',[731,0,47,83,7,57],[863,0,49,89,10,39],[987,0,23,34,4,36])
  if(style===0){
    // Lancaster seed vault. Two broad recurved leaves grow from a
    // sunken inhabited stem. A pair of open spans divides leaf and stem.
    line('cerulean',[-592,0,17,154,60,44],[-328,0,11,115,73,51],[157,0,8,92,78,57],
      [458,0,36,123,59,48],[786,0,14,81,39,57])
    pair('thermal',[-737,121,1,39,29,46],[-546,242,5,157,60,43],[-243,381,9,113,72,48],
      [54,394,13,89,64,47],[322,338,24,97,46,54],[603,170,11,137,45,52],[712,77,4,66,24,59])
    pair('greenhouse',[-654,155,42,48,13,42],[-457,279,53,128,26,44],[-178,368,64,79,31,51],
      [27,377,65,57,30,48],[311,314,63,75,16,43],[591,154,40,85,11,31])
    pair('brass',[-660,217,3,33,31,49],[-415,432,9,36,23,41],[-180,485,16,26,17,37],
      [65,477,14,22,14,36],[296,425,22,17,9,34],[527,309,14,19,7,31],[702,139,7,12,5,35])
    pair('stateroom',[-711,185,-19,27,9,41],[-447,344,-35,115,12,34],[-225,403,-41,88,13,29],
      [37,409,-33,68,12,39],[328,351,-7,84,12,47],[602,243,-17,56,8,21])
    line('greenhouse',[-425,0,62,77,26,61],[121,0,58,66,51,74],[458,0,72,96,33,57],[671,0,61,54,9,63])
  }else if(style===1){
    // Three isolated hydrocarbon holds under a pale movable sunshade.
    line('ceramic',[-652,0,24,157,49,38],[-458,0,42,191,73,62],[323,0,43,187,78,61],[692,0,16,99,51,41])
    pair('graphite',[-711,96,-14,42,28,42],[-588,159,-28,96,35,34],[439,159,-25,92,35,31],[783,84,-10,27,24,49])
    for(let i=0;i<3;i++){
      const z=361*i-394
      pair(i===1?'thermal':'ceramic',[z-176,222,6,34,39,68],[z-116,222,5,125,105,62],
        [z+101,222,6,124,111,66],[z+171,222,9,33,34,61])
      for(const s of [-1,1])pair('brass',[z+s*91-8,222,6,130,113,62],[z+s*91+8,222,6,130,113,62])
    }
    line('solar',[-622,0,101,96,11,21],[-462,0,134,274,9,22],[354,0,138,261,8,19],[659,0,71,109,7,13])
    line('thermal',[-621,0,84,35,27,33],[-442,0,104,48,44,38],[377,0,106,45,44,36],[641,0,63,41,23,39])
    pair('stateroom',[417,147,35,87,12,43],[554,119,42,96,11,32],[737,77,4,71,9,48])
  }else if(style===2){
    // A long offset mill with two parallel freight channels. One of the
    // return rails turns into a vertical stack at the bow breakwater.
    line('shield',[-653,0,19,211,58,21],[-486,0,16,381,66,14],[-329,0,13,383,63,22],[-272,0,8,271,20,21])
    line('thermal',[-876,-147,18,84,49,28],[-789,-238,24,118,68,22],[412,-255,26,124,68,26],[806,-163,14,82,34,34])
    line('composite',[-586,272,-1,88,71,33],[461,286,4,84,78,24],[717,194,7,55,43,27])
    line('stateroom',[-751,-339,50,21,18,37],[427,-358,49,22,18,26],[696,-275,39,19,14,22])
    line('brass',[-665,358,27,14,36,38],[483,368,25,11,31,33],[742,246,13,7,24,41])
    line('ceramic',[349,147,6,134,28,31],[448,42,19,331,72,17],[593,-11,28,337,84,19],[739,-58,17,225,61,25])
    line('stateroom',[412,115,39,101,17,24],[483,57,66,341,9,43],[603,-11,74,325,9,39],[690,-68,59,268,11,27])
    line('shield',[409,-175,44,131,32,34],[512,-247,107,142,58,21],[591,-281,111,106,63,32],[738,-211,32,54,16,38])
    for(let j=0;j<7;j++){
      const z=-267+j*98
      line(j%3?'oxidized':'emblem',[z,-230,90,104,17,25],[z+72,-230,90,104,17,25])
      line(j%2?'cerulean':'thermal',[z+14,267,71,68,18,21],[z+98,267,71,68,18,21])
    }
  }else if(style===3){
    // Refractory core with staggered fan evaporators. The outer halves
    // of each pair open to cold sky above and below the trunk.
    line('heatTile',[-654,0,24,101,33,31],[-507,0,19,209,59,31],[162,0,6,131,74,35],[714,0,16,122,41,44])
    pair('burnish',[-791,174,11,37,33,36],[-258,178,0,89,76,41],[443,103,24,59,38,34],[773,84,21,27,21,29])
    for(let j=0;j<9;j++){
      const z=-527+j*125
      const x=Math.round(391+142*Math.sin(.407*j+.18)-j*6)
      const y=j%2?108:-116
      pair(j%3===0?'gold':'burnish',[z-91,x,y,23,26,37],[z,240,0,x-214,56,26],[z+32,177,1,101,37,24])
      pair(j%2?'radiator':'solar',[z-117,x+14,y,28,16,29],[z-41,x-97,y*.6,135,18,21],[z+11,231,9,118,28,23])
    }
    pair('stateroom',[417,101,4,47,12,32],[553,137,17,49,14,41],[788,86,8,48,9,24])
  }else{
    // An axial interferometer. Opposed gold reflector crescents enclose
    // two open baselines with narrow, recurved leading ends.
    line('fabric',[-625,0,31,117,56,42],[-409,0,28,154,68,47],[78,0,34,91,73,64],[482,0,17,105,61,47],[838,0,0,89,38,43])
    pair('cerulean',[-741,101,16,55,14,37],[-536,285,4,158,43,34],[-342,442,-6,96,52,54],
      [205,463,-4,56,45,41],[589,358,17,39,38,44],[858,256,51,23,9,32])
    pair('gold',[-659,168,18,49,17,47],[-495,284,39,89,41,49],[-193,435,28,88,51,44],
      [193,432,28,59,48,47],[521,365,43,46,32,41],[819,269,51,27,16,44])
    pair('brass',[311,117,12,58,22,37],[398,255,1,211,22,31],[445,323,-7,134,17,41])
    line('greenhouse',[-489,0,28,115,37,41],[-241,0,89,76,39,31],[-136,0,112,56,47,42],[214,0,39,71,31,11])
    pair('stateroom',[347,63,9,59,17,31],[521,92,31,32,21,47],[787,51,21,49,11,48])
  }
  // The citadel rises from the aft shoulder. Asymmetric observatories
  // leave the longitudinal launch path and cooling alleys unobstructed.
  line('shield',[-801,0,96,55,18,31],[-725,0,133,85,18,21],[-603,0,120,87,15,19],[-548,0,108,58,8,42])
  line('stateroom',[-762,0,129,67,6,24],[-714,0,147,87,6,17],[-606,0,136,83,5,21],[-563,0,123,58,4,34])
  line('thermal',[-783,0,135,49,5,29],[-718,0,154,92,5,23],[-598,0,143,87,5,21],[-558,0,127,47,3,33])
  line('graphite',[-759,-12,136,43,9,32],[-683,-7,154,59,20,19],[-596,7,143,35,13,39])
  line('panorama',[-714,-7,168,41,4,23],[-671,-8,173,61,4,19],[-616,5,154,41,3,41])
  line('brass',[-734,-9,171,29,3,23],[-669,-7,178,65,3,21],[-604,3,156,33,3,37])
  for(let n=0;n<5;++n){
    const z=-716+n*17,x=-29+7*n,h=[186,199,217,192,185][n]
    line(n%2?'cerulean':'thermal',[z,x,168,6,11,25],[z+5,x,170,7,h-170,33],[z+12,x,169,4,12,22])
  }
  // Durable outer masonry along the physical chamfers. Set stations
  // from the original hull instead of ornamenting the camera-facing
  // side. This produces the same walkway supports in shadow and in orbit.
  const pressure=rows.slice()
  for(const [serial,q] of pressure.entries()){
    const {l,r,mirror,material}=q
    const length=r[0]-l[0]
    if(length<73||Math.min(l[3],r[3])<17||Math.max(l[4],r[4])<19)continue
    const side=l[1]+r[1]<0?-1:1
    const double=mirror||Math.abs(l[1])+Math.abs(r[1])===0
    const segment=(paint,...sections)=>append(rows,paint,double,...sections.map(frame=>frame.map(v=>Math.round(v*4)/4)))
    const along=(u,outer,up,w,h,b)=>{
      const sample=k=>l[k]+u*(r[k]-l[k])
      return [sample(0),sample(1)+side*sample(3)*outer,sample(2)+sample(4)*up,w,h,b]
    }
    if(material==='greenhouse'||material==='solar'||material==='radiator'){
      const count=Math.max(2,Math.round(length/68))
      for(let j=0;j<count;++j){
        const u=(j+.39)/count
        const a=along(u,0,1,1,3,16),b=along(u+3.4/length,0,1,1,3,16)
        a[3]=b[3]=.81*(l[3]*(1-u)+r[3]*u)
        segment(j%3?'oxidized':'brass',a,b)
      }
      continue
    }
    if(!['thermal','shield','ceramic','cerulean','fabric','composite','heatTile'].includes(material))continue
    const h=Math.min(l[4],r[4])
    // Narrow galleries follow the shoulders and wrap around each
    // coaming. Secondary flights of platework remain on the same datum.
    const band=(serial+style)%3===1?'brass':'composite'
    segment('graphite',along(.024,.93,0,7,.29*h,27),along(.114,.99,0,12,.43*h,24),
      along(.869,.99,0,12,.41*h,24),along(.964,.92,0,5,.25*h,29))
    segment('stateroom',along(.068,.98,.14,6,2,33),along(.139,1,.14,14,3,23),
      along(.872,1,.14,14,3,21),along(.931,.97,.14,7,2,37))
    const count=Math.max(1,Math.round(length/113))
    for(let j=0;j<count;++j){
      const u=(j+.127)/count,v=(j+.829)/count
      const w=10+((serial*5+j*3)%11)
      segment(j%4===0?band:material,along(u,.973,-.23,9,.21*h,38),
        along(u+.11/count,1,-.28,w,.31*h,37),along(v-.09/count,1,-.24,w,.29*h,37),along(v,.946,-.17,8,.21*h,31))
    }
    if(Math.min(l[3],r[3])<40||length<140)continue
    // Banks of shallow launch-city blocks, arranged on a diagonal grid.
    for(let j=0;j<count;j++){
      const u=(j+.036)/count,v=(j+.945)/count
      const s=.16+.032*((serial+j*3)%7)
      const w=Math.min(l[3],r[3])*(double?Math.min(.211,s-.013):.211)
      const rise=4+((serial+j*5)%9)
      segment(j%3===0?'oxidized':band,along(u,s,.98,w*.59,4,27),
        along(u+.1/count,s,1,w,rise,24),along(v-.13/count,s,1,w,.88*rise,32),along(v,s,.97,w*.61,3,33))
    }
  }
  stagger(rows)
}
function stagger(rows,preserved=0){
  // Coincident caps fight for the first intersection on orbit-scale
  // pressure plates. Recess overlapping panels into their host. Shared
  // cross-sections are single objects so a joint cannot open up here.
  for(const end of ['l','r']){
    const seen=new Map()
    for(const [index,{mirror,[end]:p}] of rows.entries()){
      const crosses=({u,paired})=>{
        const x=mirror||paired?Math.abs(Math.abs(p[1])-Math.abs(u[1])):Math.abs(p[1]-u[1])
        return x<p[3]+u[3]&&Math.abs(p[2]-u[2])<p[4]+u[4]
      }
      while(index>=preserved&&seen.get(p[0])?.some(crosses))p[0]+=end==='l'?.03125:-.03125
      if(!seen.has(p[0]))seen.set(p[0],[])
      seen.get(p[0]).push({u:p,paired:mirror})
    }
  }
}

// Shared structural plans are stored once. The additional crown belongs
// to one world and one service. It participates in exactly the same
// solid, optical, and clearance calculations as a joint in the keel.
export const crowns=planes.flatMap((_,world)=>planes.map((base,style)=>{
  const extra=[]
  crown(world,style,(m,mirror,...points)=>append(extra,m,mirror,...points))
  stagger(base.concat(extra),base.length)
  return extra
}))
export function sections(style,world){
  return planes[style].concat(crowns[5*world+style])
}

// For each pressure section form the same two caps, four plane faces
// and four corner planes used by Kit::loft. Normalize in metres. The
// maximum signed plane offset is a conservative sphere tracing step.
function volume(parts,xScale,yScale,l,r,sign){
  const [z0,x0,y0,u0,v0,b0]=l,[z1,x1,y1,u1,v1,b1]=r
  const dx=.5*sign*(x1-x0)*xScale,dy=.5*(y1-y0)*yScale,dz=.5*(z1-z0)*yScale
  const w=Math.max(u0,u1)*xScale+Math.abs(dx),h=Math.max(v0,v1)*yScale+Math.abs(dy)
  const a=u0*xScale/w,b=u1*xScale/w,c=v0*yScale/h,d=v1*yScale/h
  const rise=Math.min(a,c)*b0*.01,fall=Math.min(b,d)*b1*.01
  const cuts=[]
  function face(i,j){
    const m=Math.abs(i),n=Math.abs(j)
    const u=i/w,v=j/h
    const A=m*a+n*c-m*n*rise,B=m*b+n*d-m*n*fall
    const slope=(.5*(A-B)-dx*u-dy*v)/dz,k=1/Math.hypot(u,v,slope)
    cuts.push(u*k,v*k,slope*k,-.5*(A+B)*k)
  }
  for(const i of [-1,1]){face(i,0);face(0,i);face(i,-1);face(i,1)}
  parts.push({x:sign*xScale*.5*(x0+x1),y:yScale*.5*(y0+y1),z:yScale*.5*(z0+z1),
    w,h,dz,cuts})
}
// A stackless hierarchy over the stationary lofts. Visit the two children
// in array order or jump over both. Including each loft's redundant box
// planes below makes the bound valid even inside an oblique chamfer.
function hierarchy(parts){
  const tree=[]
  function node(first,last){
    let a=Infinity,b=a,c=a,d=-a,e=d,f=d
    for(let i=first;i<last;i++){
      const q=parts[i]
      a=Math.min(a,q.x-q.w);b=Math.min(b,q.y-q.h);c=Math.min(c,q.z-q.dz)
      d=Math.max(d,q.x+q.w);e=Math.max(e,q.y+q.h);f=Math.max(f,q.z+q.dz)
    }
    const w=(d-a)*.5,h=(e-b)*.5,z=(f-c)*.5
    const item={x:a+w,y:b+h,z:c+z,w,h,dz:z,first,last,escape:0}
    tree.push(item)
    if(last-first>5){
      const key=z>=w&&z>=h?'z':w>=h?'x':'y'
      const leaf=parts.slice(first,last).sort((a,b)=>a[key]-b[key])
      for(let j=0;j<leaf.length;j++)parts[first+j]=leaf[j]
      const pivot=(last+first)>>1
      item.last=first
      node(first,pivot)
      node(pivot,last)
    }
    item.escape=tree.length
  }
  node(0,parts.length)
  return tree
}
export function capital(radius,style,key,major=0,world=0){
  const h=major||lengths[style]+(key%7-3)*1650
  const scale=h*.001,beam=scale*(.89+.033*(key%8))
  const reach=h+13500
  const phase=major?Math.asin(reach/radius):reach/radius,s=Math.sin(phase),c=Math.cos(phase)
  // The flagship follows its own Keplerian centre of mass. Its escort
  // holds station 13.5 km beyond the bow and slightly higher in the
  // potential well. At this scale a tangent offset exceeds a lower orbit.
  const orbit=major?radius*c:radius
  const y0=major?-reach*s:radius*(c-1),z0=major?-reach*c:-radius*s
  const local=([x,y,z])=>[x,c*(y-y0)-s*(z-z0),s*(y-y0)+c*(z-z0)]
  const frame=([x,y,z])=>[x,y0+c*y+s*z,z0-s*y+c*z]
  const volumes=[]
  // The radial component at each end of a convex loft bounds its
  // whole interior. Reserve the escort bank and outboard conduits too.
  let inner=radius-9000
  for(const p of sections(style,world)){
    volume(volumes,beam,scale,p.l,p.r,1)
    if(p.mirror)volume(volumes,beam,scale,p.l,p.r,-1)
    for(const a of [p.l,p.r])inner=Math.min(inner,orbit+(a[2]-a[4])*scale-175)
  }
  const releaseBelow=inner-Math.min(42000,.17*h)
  const tree=hierarchy(volumes)
  function gap(p,closest=Infinity){
    const [x,y,z]=local(p)
    // Pad the shell only for the surface conduits and power-cable runs.
    // The aft drive bells are inset. Pontoon bridges sit on the fore cap.
    const pad=29
    let best=closest+pad
    for(let n=0;n<tree.length;){
      const v=tree[n++]
      if(Math.abs(z-v.z)-v.dz>=best||Math.abs(x-v.x)-v.w>=best||Math.abs(y-v.y)-v.h>=best){
        n=v.escape
        continue
      }
      for(let i=v.first;i<v.last;++i){
        const q=volumes[i],dz=z-q.z
        const dx=x-q.x,dy=y-q.y
        let d=Math.max(Math.abs(dz)-q.dz,Math.abs(dx)-q.w,Math.abs(dy)-q.h)
        const a=q.cuts
        for(let j=0;j<a.length&&d<best;j+=4)d=Math.max(d,a[j]*dx+a[j+1]*dy+a[j+2]*dz+a[j+3])
        if(d<best)best=d
      }
    }
    return Math.min(best-pad,Math.max(Math.abs(x)-744,Math.abs(y)-396,Math.abs(z-h-58)-75))
  }
  return {h,scale,beam,y0,z0,c,s,orbit,local,frame,gap,releaseBelow}
}

// Eight feeder lanes run from the city prow to the two service depots
// behind the lead ship. Dwell for 7.8% on the fore pressure flange and
// 8% on the silo manifolds. Neither latch moves while the ferry travels.
// The pilot can match the analytic transit velocity at either end.
export function shuttle(q,t,i,velocity=false){
  const {h,s,c,y0,z0}=q.capital
  const sign=i%2?1:-1,row=(i>>1)-1.5
  const cycle=382+((q.key+3*i)%9)*17
  const phase=(t+q.key*16.1+i*51.7)/cycle
  const signed=phase-Math.round(phase),elapsed=Math.abs(signed)
  const a=Math.max(0,Math.min(1,(elapsed-.039)/.421))
  const u=.5-.5*Math.cos(Math.PI*a)
  // The receiving flange sits 1.8 m below the feeder's centreline.
  const z=h+187,y=row*188+1.8
  const y1=y0+c*y+s*z,z1=z0-s*y+c*z
  if(velocity){
    const rate=a>0&&a<1?Math.sign(signed)*Math.PI*Math.sin(Math.PI*a)/(.842*cycle):0
    return [sign*1720*rate,(row*317-1480-y1)*rate,(-q.half-1720-z1)*rate]
  }
  return [sign*(491+1720*u),y1+(row*317-1480-y1)*u,z1+(-q.half-1720-z1)*u]
}
