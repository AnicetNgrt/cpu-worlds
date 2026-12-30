import {civClosed} from './civ-land.mjs'
import {occupied,shoreCover,groundSupply,availableStem} from "./cover.mjs"
import {life} from "./life-store.mjs"
import {surfaceHeight,rooting,lithosphere} from "./surface.mjs"
import {solvedLand} from "./landforms.mjs"
import {bareOf} from "./dune-roots.mjs"
import {sandyOf} from "./sand-roots.mjs"
import {settle,growStem} from "./succession.mjs"
import {clearedCoast} from "./habitat-coast.mjs"
import {forestDistrict,reclaimed} from "./settlements.mjs"
import {solid} from "./plate-store.mjs"
import {rootedLatitude,treeCollar} from "./life-store.mjs"
import {caveSoil} from "./caverns.mjs"
import {birches,kindOf,sizeOf} from './birch.mjs'
import {raiseIsle} from './isles.mjs'

const islands=Boolean(process.env.PERI_ISLES),warm=Boolean(process.env.PERI_WARM_BEACH)&&process.env.PERI_WARM_BEACH[0]!=='0'
// Green share, island share and height over the sea at a point, as biosphere::islandLife. Null: open sea or mainland.
function islandAt(x,y,z){
  const i=raiseIsle(x,y,z,-4000);if(!(i.share>0))return null
  const g=grove(x,y,z,i.head);return {green:i.share*max(smooth((i.head-1.55)/1.75),g.share),share:i.share,head:i.head,near:g.low-g.share,in:i.share*g.share}
}
function downhill(unit,east,north,reach,level,here){
  return [east,north].map(w=>{const p=unit.map((v,k)=>v+w[k]*reach/radius),l=1/Math.hypot(...p);return (level(p[0]*l,p[1]*l,p[2]*l)-here)/reach})
}
const isPalm=code=>code%48>=40
// Twin of biosphere::islandGrove in render/life-store.hpp.
function grove(x,y,z,h){
  const k=radius/Math.hypot(x,y,z),{sin}=Math;x*=k;y*=k;z*=k
  const m=(sin(x/13.1+y/17.3+2.1*sin(z/41))+sin(y/11.7-z/15.9+1.9*sin(x/53))+sin(z/12.3-x/19.1+2.3*sin(y/47)))/3
  const low=smooth((8-h)/3);return {low,share:low*smooth((h-.55)/.5)*smooth((m-.12)/.35)}
}

// All input and output lengths are metres in Pelagos planet-space.
// Query a small radius around the vehicle, then test against each returned
// trunk. The three tapered capsules follow the rendered centerlines. The
// root start lies inside the soil. All lengths are in planet-centric metres.
const radius=1e7,cell=6.125,salt=4580571
const A=501125321,B=1136930381,C=1720413743
const {imul,floor,sqrt,abs,min,max}=Math
function mix(x){
  x^=x>>>16;x=imul(x,0x7feb352d);x^=x>>>15;x=imul(x,0x846ca68b)
  return (x^(x>>>16))>>>0
}
function smooth(x){
  x=max(0,min(1,x))
  return x*x*(3-2*x)
}
function climate(p,span,seed){
  const [a,b,c,d,e,f,g,h0,j0]=span===134?
    [-.83140805540057,-.52251252923417,-.18905370191656,-.30361167138836,.71212946460159,-.63300203683955,.4653822068062,-.46888408209233,-.75071107568]:
    [.86505475113476,.01604570356425,-.50142079427992,-.5000816801913,-.05207661420178,-.86441097829119,-.03998237957181,.9985141769902,-.03702496014]
  const u=(a*p[0]+b*p[1]+c*p[2])/span,v=(d*p[0]+e*p[1]+f*p[2])/span,w=(g*p[0]+h0*p[1]+j0*p[2])/span
  const i=floor(u),j=floor(v),k=floor(w)
  const x=smooth(u-i),y=smooth(v-j),z=smooth(w-k)
  const n=imul(i,A)+imul(j,B)+imul(k,C)+seed
  const h=t=>imul(t^(t>>>15),0x27d4eb2d)/2147483648
  const row=t=>h(t)*(1-x)+h(t+A)*x
  const layer=t=>row(t)*(1-y)+row(t+B)*y
  return layer(n)*(1-z)+layer(n+C)*z
}
export function woodland(point,seed=salt){
  return smooth(.32+1.06*climate(point,134,0x845d923+seed)+.88*climate(point,30,0x683991ad+seed))
}
export function trunksNear(eye,range=4,seed=salt,time=0){
  return trunkField(eye,range,seed,time,false)
}
// A straight move projects to a short great-circle arc on the tree
// datum. Cover its chord plus the sagitta, root tilt, girth, sway
// and observer. No roots are selected by distance along the arc.
const sweptStems=process.env.PERI_STEM_SWEEP==='1'
function projectedTrack(eye,ray,limit){
  const d=length(eye)
  const tip=step(eye,ray,limit),d1=length(tip)
  if(d<radius||d1<radius||limit>radius*.025)return null
  const p=scale(eye,radius/d),delta=minus(scale(tip,radius/d1),p)
  const span2=dot(delta,delta)
  // Maximum deviation R-sqrt(R^2-L^2/4) in a stable form.
  // A birch may reach 1.12 x 56 m. Lateral lean and wind are
  // bounded by .1147 H, full girth by .0351 x 56 m, and head
  // radius is .248 m. A 14 m island palm may lean 4.2 times
  // as much, still inside this bound.
  const pad=9.75+span2/(4*(radius+sqrt(max(0,radius*radius-.25*span2))))
  const inv=span2>1.e-12?1/span2:0
  return {p,delta,pad,outside(unit){
    const x=unit[0]*radius-p[0],y=unit[1]*radius-p[1],z=unit[2]*radius-p[2]
    const dot=x*delta[0]+y*delta[1]+z*delta[2]
    const t=max(0,min(1,dot*inv))
    const dx=x-t*delta[0],dy=y-t*delta[1],dz=z-t*delta[2]
    return dx*dx+dy*dy+dz*dz>pad*pad
  }}
}
function trunkField(eye,range,seed,time,live,track=null){
  const d=Math.hypot(...eye)
  if(d<radius||d>radius+18000+range)return []
  const town=forestDistrict(eye,d,range+8)
  const axis=abs(eye[0])>abs(eye[1])?(abs(eye[0])>abs(eye[2])?0:2):
      (abs(eye[1])>abs(eye[2])?1:2)
  const a=(axis+1)%3,b=(axis+2)%3
  const y0=floor(eye[b]*radius/(d*cell)),x0=floor(eye[a]*radius/(d*cell))
  // Retain every tapered segment even when the apex leans into the
  // query from a distant root. Stems under 56 m lean at most .1147 H.
  const n=Math.ceil((range+8)/cell)+1,results=[]
  // The root lies within .438 cells of its sampled shell point. The
  // extra full cell bounds that offset together with .422 of jitter.
  const margin=track?track.pad+cell:0
  let lo=y0-n,hi=y0+n
  if(track){
    const v=track.p[b],w=v+track.delta[b]
    lo=max(lo,floor((min(v,w)-margin)/cell-.5))
    hi=min(hi,Math.ceil((max(v,w)+margin)/cell-.5))
  }
  for(let j=lo;j<=hi;j++){
    let first=x0-n,last=x0+n
    if(track){
      const db=track.delta[b],u=track.p[a],du=track.delta[a]
      const middle=(j+.5)*cell-track.p[b]
      const t0=abs(db)<1.e-8?0:(middle-margin)/db
      const t1=abs(db)<1.e-8?1:(middle+margin)/db
      const ta=max(0,min(t0,t1)),tb=min(1,max(t0,t1))
      if(ta>tb)continue
      const ua=u+ta*du,ub=u+tb*du
      first=max(first,floor((min(ua,ub)-margin)/cell-.5))
      last=min(last,Math.ceil((max(ua,ub)+margin)/cell-.5))
    }
    for(let i=first;i<=last;i++){
    const dx=(i+.5)*cell,dy=(j+.5)*cell
    const z0=floor(Math.sign(eye[axis])*sqrt(max(0,radius*radius-dx*dx-dy*dy))/cell)
    const ix=[0,0,0]
    ix[a]=i;ix[b]=j
    for(let k=z0-2;k<=z0+2;k++){
      ix[axis]=k
      let code=mix(imul(ix[0],A)+imul(ix[1],B)+imul(ix[2],C)+seed)
      const id=code
      const dice=()=>((code=mix(code+2992727))>>>8)/16777216
      const p=ix.map(q=>cell*(q+.5+(dice()-.5)*.844))
      const q=Math.hypot(...p)
      if(abs(q-radius)>.438*cell)continue
      const acceptance=dice()
      const unit=p.map(v=>v/q)
      if(track&&track.outside(unit))continue
      if(solid&&clearedCoast(...unit)||!caveSoil(unit))continue
      const near=unit.map((v,k)=>v*d-eye[k])
      if(Math.hypot(...near)>range+8||bareOf(unit,id)||solvedLand(...unit))continue
      const latitude=rootedLatitude(unit)
      const collar=treeCollar(latitude)
      if(!(collar>0)||acceptance>.858*collar)continue
      const pointOnSphere=unit.map(v=>v*radius)
      const isle=islands?islandAt(...unit):null
      if(isle&&!(isle.green>0))continue
      const axes=()=>{
        const cross=([x,y,z],[X,Y,Z])=>[y*Z-z*Y,z*X-x*Z,x*Y-y*X]
        const e=cross(Math.fround(abs(unit[1]))>Math.fround(.96)?[1,0,0]:[0,1,0],unit),l=Math.hypot(...e),east=e.map(v=>v/l)
        return [east,cross(unit,east)]
      }
      let climb=isle?downhill(unit,...axes(),12,(a,b,c)=>islandAt(a,b,c)?.head??-4000,isle.head):null
      const opening=woodland(pointOnSphere,seed)
      let stand=settle(lithosphere.soil,...pointOnSphere,opening,undefined,isle)
      let amount=stand.amount
      let presence=(isle?min(.858,max(0,(isle.green*(.20+.42*min(1,max(0,(isle.head-3)*.12)))*(1-.6*isle.near)+.5*isle.in)*1.146*(1+.569*(opening-.437)))):occupied(unit,opening,amount))*collar
      const connected=shoreCover&&Boolean(life)&&!isle
      if(!(presence>0)||(!connected&&acceptance>presence))continue
      const field=connected?groundSupply(...unit):{}
      const h=connected?field[0]:surfaceHeight(0,...unit,field)*1e6
      if(!isle&&(connected?field[1]:field.wet)>.15)continue
      const rooted=isle?smooth((1.30-Math.hypot(...climb))/.55):connected?field[2]:rooting(...unit,h)
      const turnover=connected&&field[6]>0
      const ceiling=turnover?1.42:1
      if(connected){
        const pressure={available:field[3],loss:field[4],reed:field[5]}
        if(pressure.available+pressure.loss+pressure.reed>0){
          stand=settle(lithosphere.soil,...pointOnSphere,opening,pressure)
          amount=stand.amount
          presence=occupied(unit,opening,amount,pressure)*collar
        }
        if(acceptance>presence*ceiling)continue
      }
      const habitat=smooth((h-7791+(isle?17*isle.green:0))/19)*smooth((10390-h)/923)
      // Match the native stem test even for an exactly zero dice roll.
      const probability=presence*habitat*rooted
      if(!(probability>0)||acceptance>probability*ceiling)continue
      if(town&&reclaimed(town,unit,h))continue
      if(civClosed&&civClosed(0,unit,h))continue
      if(sandyOf(unit,id,field,surfaceHeight))continue
      const base=unit.map(v=>v*(radius+h))
      const roll=dice(),age=dice()
      const {type:born,stature,stout,survival}=growStem(stand,latitude,h,roll,age)
      let type=born,pale=false
      const own=k=>(mix(id^k)>>>8)/16777216
      // The bank sampler supplies a geodetic disturbance duty cycle
      // and the retained opening at this particular seed.
      let retained=survival
      if(turnover){
        const share=field[6],gap=field[7]
        const density=Math.min(1,max(0,presence*survival/(.858*collar)))
        const contrast=Math.min(.983/(1-share),.983*(1-density)/max(.00001,density*share))
        retained*=1+(share-gap)*contrast
      }
      if(acceptance>probability*retained)continue
      if(birches)({type,pale}=kindOf(unit,radius,h-7790,born,stand.dry,own))
      let height=(3.25+9.3*Math.sqrt(age))*(.769+.431*amount)*(.78+.46*dice())*stature
      let girth=height*(.01+.016*dice())*stout,bowed=0
      if(pale){const [a,b]=sizeOf(own);height*=a;girth*=b}
      if(isle||warm&&h-7790<14){
        // Palms at the edge of the beach: their own height, slender stems, a lean down the beach.
        const draw=k=>(mix(id^k)>>>8)/16777216,rise=isle?isle.head:h-7790
        const t=min(1,max(0,(.27-latitude*latitude)*10)),reach=isle?1:t*t*(3-2*t)
        if(reach>0&&draw(0x51ed270b)<reach*(isle&&rise<3.6 ? 1 : rise<7 ? .93 : max(isle ? .05 : 0,.93-.13*(rise-7)))){
          climb??=downhill(unit,...axes(),20,(a,b,c)=>surfaceHeight(0,a,b,c)*1e6-7790,h-7790)
          const fall=Math.hypot(...climb)
          for(let k=0;k<600;k++){
            const key=mix(id+imul(0x9e3779b9,k+1));code=key
            const turn=dice()*6.283185307;dice();dice();dice()
            const slot=code;code=key
            if(!isPalm(slot))continue
            if(k<500&&fall>.004&&-(Math.cos(turn)*climb[0]+Math.sin(turn)*climb[1])<.75*fall)continue
            break
          }
          if(isle&&draw(0x64c1b7e3)<.30)continue
          height=isle?7.5+6.5*draw(0x3b0f61c5):6+8.5*draw(0x3b0f61c5);girth=height*(.0105+.003*draw(0x7d11a90f));bowed=.7+2.3*draw(0x19c3d44d)+(isle?1.2*(1-smooth((rise-.8)*.5)):0)
        }
      }
      const phase=dice()*6.283185307,pine=!bowed&&type<.266
      const permit=shoreCover&&Boolean(life)&&seed===salt?availableStem(ix[0],ix[1],ix[2],+pine,height,girth):255
      if(permit<0)continue
      const leaning=bowed||permit/255
      const cross=([x,y,z],[X,Y,Z])=>[y*Z-z*Y,z*X-x*Z,x*Y-y*X]
      const e=cross(Math.fround(abs(unit[1]))>Math.fround(.96)?[1,0,0]:[0,1,0],unit)
      const length=Math.hypot(...e),east=e.map(v=>v/length),north=cross(unit,east)
      const bend=east.map((x,k)=>x*Math.cos(phase)+north[k]*Math.sin(phase))
      const point=(h,tilt,wind=0)=>base.map((v,k)=>v+height*(unit[k]*h+tilt*leaning*bend[k]+wind*east[k]))
      const p0=point(-min(.68/height,.137),0)
      const palm=min(1,max(0,leaning-1))
      const p1=point(.313,pine ? .004 : .008+.018*palm)
      const p2=point(.603,pine ? .017 : .045+.018*palm)
      // The top stem and the roost use the same oscillator as growTree.
      // Keep the rest frame in metres. Only the upper endpoint moves.
      const tip=now=>point(.922,pine ? .013 : .109,.001+.0047*Math.sin(now*.96+phase))
      const top=tip(time)
      const segment=(a,b,k)=>({a,b,r0:girth*k,r1:girth*k*.744})
      const segments=[segment(p0,p1,1),segment(p1,p2,.774),segment(p2,top,.51)]
      if(live)segments[2].sway=tip
      results.push({id,base,up:unit,top,height,girth,amount,type:bowed?.93:type,segments})
    }
  }
  }
  return results
}

// Cache small neighborhoods by pilot. A step crossing the cache boundary
// refreshes the list before sweeping the full move, including a boost.
// The server works in world units. The narrow phase below is in metres.
const neighbors=new WeakMap()
const headRadius=.248
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const minus=(a,b)=>[a[0]-b[0],a[1]-b[1],a[2]-b[2]]
const step=(a,b,k)=>[a[0]+b[0]*k,a[1]+b[1]*k,a[2]+b[2]*k]
const scale=(a,k)=>[a[0]*k,a[1]*k,a[2]*k]
const length=a=>sqrt(dot(a,a))
const meters=(a,o)=>[(a[0]-o[0])*1e6,(a[1]-o[1])*1e6,(a[2]-o[2])*1e6]

function nearby(p,eye,reach,rising=false,track=null){
  let area=track?null:neighbors.get(p)
  // Trees are selected by distance on the root sphere. A vertical
  // ascent needs the same set until it diverts in the tangent plane.
  if(area){
    const sample=rising?scale(eye,length(area.eye)/length(eye)):eye
    if(length(minus(area.eye,sample))+reach<area.range-3.1)return area.segments
  }
  const range=max(8,reach+6.25)
  const segments=[]
  for(const tree of trunkField(eye,range,salt,0,true,track)){
    for(const segment of tree.segments){
      const {a,b,r0,r1}=segment
      const axis=minus(b,a),span=length(axis)
      // A sphere around the rest segment also covers its full swing.
      // Use twice the sinusoid amplitude from any cached starting phase.
      const swing=segment.sway ? .0094*tree.height : 0
      segments.push({a,b,axis:scale(axis,1/span),span,
        r0:r0+headRadius,r1:r1+headRadius,slope:(r1-r0)/span,
        cx:.5*(a[0]+b[0]),cy:.5*(a[1]+b[1]),cz:.5*(a[2]+b[2]),
        guard:.5*span+max(r0,r1)+headRadius+swing+1e-6,
        sway:segment.sway,swing,time:0,taper:r1-r0})
    }
  }
  // A corridor does not cover the whole disk. Never cache it as one.
  if(!track)neighbors.set(p,{eye,range,segments})
  return segments
}

// Guided climbs can cross several metres in a tick. Reserve the full
// swing of the upper tip, tapering that pad to zero at the fixed hinge.
// The cached bounding sphere already encloses every phase.
function upward(part){
  if(part.rise)return part.rise
  const tip=part.sway
  const b=tip?scale(step(tip(0),tip(Math.PI/.96),1),.5):part.b
  const delta=minus(b,part.a),span=length(delta)
  const taper=part.taper+.5*part.swing,slope=taper/span
  const pad=.001+max(part.r0,part.r1)*slope*slope
  return part.rise={...part,b,sway:null,span,axis:scale(delta,1/span),
    slope,taper,r0:part.r0+pad,r1:part.r1+.5*part.swing+pad,guard:part.guard+pad}
}

function trunkContact(eye,ray,limit,segment,fallback,time=0){
  const x=eye[0]-segment.cx,y=eye[1]-segment.cy,w=eye[2]-segment.cz
  const guard=limit+segment.guard
  if(x*x+y*y+w*w>guard*guard)return null
  if(segment.sway&&segment.time!==time){
    const b=segment.sway(time)
    const direction=minus(b,segment.a)
    const span=length(direction)
    segment.b=b
    segment.span=span
    segment.axis=scale(direction,1/span)
    segment.slope=segment.taper/span
    segment.time=time
  }
  const {a,b,axis,span,r0,r1,slope}=segment
  const q=minus(eye,a)
  const z=dot(q,axis),dz=dot(ray,axis)
  const u=max(0,min(span,z))
  const side=step(q,axis,-u)
  const radial=length(side),radius=r0+slope*u
  if(radial>radius+limit*(1+abs(slope)))return null
  const normal=(v,h)=>{
    const l=length(v)
    // Only a teleport or scenery change can put the eye on the axis.
    if(l<1e-8){
      const n=step(fallback,axis,-dot(fallback,axis))
      if(length(n)>1e-8)return scale(n,1/length(n))
      const a=abs(axis[0])<.9?[1,0,0]:[0,1,0]
      const b=step(a,axis,-dot(a,axis))
      return scale(b,1/length(b))
    }
    const n=scale(v,1/l)
    return h>0&&h<span?scale(step(n,axis,-slope),1/sqrt(1+slope*slope)):n
  }
  if(radial<=radius+1e-7){
    const n=normal(side,z)
    if(radial<radius-1e-7||dot(n,ray)<-1e-6)return {distance:0,inside:max(0,radius-radial),n}
    return null
  }
  // Truncated cone with a round cap at either end. The contact is the
  // entering root of the swept quadratic, clipped to the contributing
  // portion of that primitive.
  let distance=Infinity,n
  const qr=dot(q,ray),qq=dot(q,q)
  const size=r0+slope*z,rate=slope*dz
  const A=1-dz*dz-rate*rate
  const B=qr-z*dz-size*rate
  const C=qq-z*z-size*size
  const D=B*B-A*C
  if(D>0){
    const t=B<0?C/(-B+sqrt(D)):(-B-sqrt(D))/A
    const h=z+t*dz
    if(t>=0&&t<=limit&&h>=0&&h<=span){
      n=normal(step(step(q,ray,t),axis,-h),h)
      distance=t
    }
  }
  for(let i=0;i<2;i++){
    const v=i?minus(eye,b):q
    const b0=dot(v,ray)
    const r=i?r1:r0
    const disc=b0*b0-dot(v,v)+r*r
    if(disc<=0||b0>=0)continue
    const t=-b0-sqrt(disc)
    if(t<0||t>limit||t>=distance)continue
    const h=z+t*dz
    if(i?h<span:h>0)continue
    distance=t
    n=normal(step(v,ray,t),h)
  }
  return n?{distance,inside:0,n}:null
}

// Manual motion and the low radial part of a guided departure.
// Guard at the caller with detailed terrain.
// The widest search of a guided curve, and its hard limit in metres: beyond it nothing is searched and null comes back.
export const sweep={widest:0,limit:40}
export function slideTrunks(p,before,planet,dt,rising=false,bounded=false){
  if(p.near!==0||!rising&&p.mode!=='manual'||p.agl>=.0008||!(dt>0))return false
  let move=meters(p.pos,before)
  const amount=length(move)
  // The old leaders reach 52 m and lean into neighbouring cells.
  // Include local relief and motion before the expensive root query.
  if(p.agl>=(72+2.45*amount)*1e-6)return false
  // A parked camera can still be approached by the moving crown.
  const time=Number.isFinite(p.instrumentTime)?p.instrumentTime:0
  if(amount<1e-9&&!Number.isFinite(p.instrumentTime))return false
  const eye=meters(before,planet)
  const up=rising?scale(eye,1/length(eye)):null
  const narrow=sweptStems&&!rising&&amount>24
  if(narrow)neighbors.delete(p)
  let segments=rising||narrow?null:nearby(p,eye,amount+min(4.21,.261*amount/dt))
  if(segments&&!segments.length)return false
  const rate=5.34+.42*max(0,amount/dt-16)
  const response=-Math.expm1(-rate*dt)
  let changed=false
  for(let pass=0;pass<(rising?8:3);pass++){
    const size=length(move)
    if(size<1e-8&&pass>0)break
    const ray=size<1e-8?[0,0,0]:scale(move,1/size)
    const horizon=size+min(4.21,.261*size/dt)
    if(rising){
      const lateral=length(step(ray,up,-dot(ray,up)))
      const reach=1.01*lateral*horizon
      if(bounded){sweep.widest=max(sweep.widest,reach);if(!(reach<=sweep.limit))return null}
      segments=nearby(p,eye,reach,true)
    }
    // A hit can change the next direction even in this step.
    if(narrow)segments=nearby(p,eye,horizon,false,projectedTrack(eye,ray,horizon))
    let hit=null
    for(const segment of segments){
      if(size<1e-8&&!segment.sway)continue
      const candidate=trunkContact(eye,ray,hit?hit.distance:horizon,rising?upward(segment):segment,p.right,time)
      if(candidate&&(!hit||candidate.distance<hit.distance||
           candidate.distance===hit.distance&&candidate.inside>hit.inside))hit=candidate
    }
    if(!hit)break
    const {distance,inside,n}=hit
    const approach=max(0,-dot(ray,n))
    const gap=distance*approach
    // A soft speed limit along the contact normal leaves lateral control
    // untouched. Its exact exponential is stable through long server ticks.
    const recovery=min(inside*response,1.32*dt)
    const stepLimit=gap*response-recovery
    const into=-dot(move,n)
    let correction=into-stepLimit
    if(into>1e-8&&abs(correction)<.24*into)correction=(correction+.24*into)**2/(.96*into)
    if(correction<=1e-9)break
    move=step(move,n,correction)
    const speedLimit=rate*gap
    const excess=-1e6*dot(p.velocity,n)-speedLimit
    if(excess>0)p.velocity=step(p.velocity,n,excess*1e-6)
    changed=true
    if(correction<.24*into&&distance>size)break
  }
  if(changed)p.pos=step(before,move,1e-6)
  return changed
}
