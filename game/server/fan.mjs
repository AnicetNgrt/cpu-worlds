import {fraction,sampleSheet} from './incision.mjs'

// A periodic sloping catchment in material coordinates. The torus
// preserves a uniform head drop across its down-gradient boundary.
// Fixed-point bed and flux calculations agree with render/fan.hpp.
const N=128,mask=N-1,size=N*N
function hash(p){
  let x=Math.imul(p^(p>>>16),0x7feb352d)
  x=Math.imul(x^(x>>>15),0x846ca68b)
  return ((x^(x>>>16))>>>24)-128
}
const at=(x,y)=>(x&mask)+N*(y&mask)
function body(x,y,span,salt){
  const u=Math.floor(x/span),v=Math.floor(y/span)
  const a=(x-u*span)/span,b=(y-v*span)/span
  const p=a*a*(3-2*a),q=b*b*(3-2*b),wrap=N/span-1
  const grid=(i,j)=>hash(salt+Math.imul(i&wrap,0x33f6715b)+Math.imul(j&wrap,0x7244bd91))
  const f=grid(u,v),g=grid(u,v+1)
  const r=f+(grid(u+1,v)-f)*p,t=g+(grid(u+1,v+1)-g)*p
  return Math.floor(r+(t-r)*q+.5)
}
export function generateFan(){
  let bed=new Int32Array(size),land=new Int32Array(size)
  let runoff=new Int32Array(size),water=new Int32Array(size)
  let mass=new Int32Array(size),load=new Int32Array(size)
  const strength=new Int32Array(size),rain=new Int32Array(size)
  let supplied=0,escaped=0,cut=0,retained=0,exported=0,creep=0
  for(let y=0;y<N;y++)for(let x=0;x<N;x++){
    const i=at(x,y)
    const coarse=body(x,y,32,511),bend=body(x,y,8,325),fine=body(x,y,2,2931)
    bed[i]=coarse*5+bend*4+Math.floor(fine*.41)
    const hardness=body(x,y,16,124)+.4*body(x,y,4,923)
    strength[i]=Math.max(32,Math.min(253,Math.floor(157+1.48*hardness+.29*hash(i+6829))))
    rain[i]=256+body(x,y,32,1173)+Math.floor(.46*hash(i+7131))
  }
  const targets=new Int32Array(9),weights=new Int32Array(9)
  for(let epoch=0;epoch<92;epoch++){
    water.fill(0);load.fill(0);land.set(bed)
    for(let y=0;y<N;y++)for(let x=0;x<N;x++){
      const i=at(x,y)
      let best=0,spill=i,total=0,n=0
      const elevation=bed[i]
      for(let j=-1;j<=1;j++)for(let h=-1;h<=1;h++){
        const k=at(x+h,y+j)
        const grade=(elevation+136*h+73*j-bed[k])*(h&&j?181:256)
        if(grade>0){
          if(grade>best){best=grade;spill=k}
          const a=Math.min(239,Math.floor(grade/1024))+1
          const amount=a*a*a
          targets[n]=k;weights[n]=amount;total+=amount;n++
        }
      }
      const flux=runoff[i]+rain[i]
      const slope=Math.floor(best/256)
      const power=Math.floor(Math.sqrt(flux)*slope/77)
      const capacity=Math.min(1060,power)
      const delta=capacity-mass[i]
      const rock=(elevation+12*x-20*y)&511
      const lid=rock>69&&rock<255?96:256
      const mine=delta>0?Math.floor(delta*strength[i]*lid/72960):0
      const drop=delta<0?Math.floor(-delta*182/256):0
      const outgoing=mass[i]+mine-drop
      const discharge=spill===i?0:Math.floor(flux*249/256)
      const sediment=spill===i?0:Math.floor(outgoing*193/256)
      // Talus avalanches transfer solid material to the same receiver.
      // Resistant ledges have the larger angle of repose.
      const shed=Math.max(0,Math.floor((slope-(507-strength[i]))*.09375))
      land[i]+=drop-mine-shed;land[spill]+=shed
      let f=0,g=0
      for(let j=0;j<n;j++){
        const a=Math.floor(discharge*weights[j]/total),b=Math.floor(sediment*weights[j]/total)
        water[targets[j]]+=a;load[targets[j]]+=b;f+=a;g+=b
      }
      water[spill]+=discharge-f;load[spill]+=sediment-g
      supplied+=rain[i];escaped+=flux-discharge
      cut+=mine;retained+=drop;exported+=outgoing-sediment;creep+=shed
    }
    const a=bed;bed=land;land=a
    const b=runoff;runoff=water;water=b
    const c=mass;mass=load;load=c
  }
  const fluxError=supplied-escaped-runoff.reduce((a,b)=>a+b,0)
  const loadError=cut-retained-exported-mass.reduce((a,b)=>a+b,0)
  if(fluxError||loadError)throw Error('Incision flux imbalance')
  const rows=new Int32Array(size)
  let mean=0
  for(let y=0;y<N;y++)for(let x=0;x<N;x++){
    const k=at(x,y)
    const near=bed[at(x-1,y)]+bed[at(x+1,y)]+bed[at(x,y-1)]+bed[at(x,y+1)]
    land[k]=Math.floor((4*bed[k]+near+4)/8)
    mean+=land[k]
  }
  mean=Math.floor(mean/size+.5)
  function tangent(i,j,k){
    const l=land[j]-land[i],r=land[k]-land[j]
    if(l*r<=0)return 0
    return Math.max(-511,Math.min(511,Math.floor(.5*l*r/(l+r)+.5)))
  }
  for(let y=0;y<N;y++)for(let x=0;x<N;x++){
    const k=at(x,y)
    const h=Math.max(-2047,Math.min(2047,Math.floor((land[k]-mean)*.25+.5)))
    const u=tangent(at(x-1,y),k,at(x+1,y))
    const v=tangent(at(x,y-1),k,at(x,y+1))
    rows[k]=(h&4095)|((u&1023)<<12)|(v<<22)
  }
  return {rows,cut,retained,exported,creep,supplied,escaped,mean}
}
export const fan=generateFan()
const cubic=(t,a,b,da,db)=>a+t*(da+t*(3*(b-a)-2*da-db+t*(da+db-2*(b-a))))
export function sampleFan(u,v){
  const x=Math.floor(u),y=Math.floor(v),t=u-x,s=v-y
  const a=fan.rows[at(x,y)],b=fan.rows[at(x+1,y)]
  const c=fan.rows[at(x,y+1)],d=fan.rows[at(x+1,y+1)]
  const row=(p,q)=>cubic(t,p<<20>>20,q<<20>>20,p<<10>>22,q<<10>>22)
  const grad=(p,q)=>(p>>22)+t*t*(3-2*t)*((q>>22)-(p>>22))
  return .25*cubic(s,row(a,b),row(c,d),grad(a,b),grad(c,d))
}

// Three surveyed river terraces carry measured thermal-flight paths
// and trunk-tip nests. Keep their bed observations, then relax the
// constraint into the surrounding mountain profile over the apron.
const terraces=[[-4604250,-303550,8871790],[-5397100,5817620,6084950],[-5565400,4711000,6843450]]
function apron(x,y,z){
  const inner=4460544,span=26675856
  for(let i=0;i<terraces.length;i++){
    const p=terraces[i],a=x-p[0],b=y-p[1],c=z-p[2]
    const r=a*a+b*b+c*c
    if(r>=inner+span)continue
    const t=Math.max(0,(r-inner)/span)
    return t*t*(3-2*t)
  }
  return 1
}

// Resolve the downhill coordinate from coarse relief. A second transverse
// orientation decorrelates tributaries across lithological provinces.
function legacyErosion(x,y,z,bed,summit,ridge){
  if(bed<=8047)return 0
  const t=Math.min(1,(bed-8047)/406),b=t*t*(3-2*t)
  const u=-summit/55,v=(.797*x-.561*y+.227*z)/97+0.00275*ridge
  const a=sampleFan(.88*u-.474*v,.474*u+.88*v)
  const p=(-ridge-0.997*a)/12.3,q=(.429*x+.883*y+.184*z)/25-0.0035*summit
  const c=sampleFan(.88*p-.474*q,.474*p+.88*q)
  return apron(x,y,z)*b*(0.126*(bed-8047)+2.41*a+0.491*c)
}
// Gradient along the downhill and transverse material coordinates.
function derivatives(u,v){
  const i=Math.floor(u),j=Math.floor(v),t=u-i,s=v-j
  const slope=(t,a,b,da,db)=>da+t*(6*(b-a)-4*da-2*db+t*(3*(da+db)-6*(b-a)))
  const h=[],du=[],dv=[],both=[]
  for(let k=0;k<2;k++){
    const a=fan.rows[at(i,j+k)],b=fan.rows[at(i+1,j+k)]
    const ha=a<<20>>20,hb=b<<20>>20,ua=a<<10>>22,ub=b<<10>>22,va=a>>22,vb=b>>22
    h[k]=cubic(t,ha,hb,ua,ub);du[k]=slope(t,ha,hb,ua,ub)
    dv[k]=va+t*t*(3-2*t)*(vb-va);both[k]=6*t*(1-t)*(vb-va)
  }
  const dx=.25*cubic(s,du[0],du[1],both[0],both[1])
  const dy=.25*slope(s,h[0],h[1],dv[0],dv[1])
  return [.88*dx+.474*dy,-.474*dx+.88*dy]
}

function legacySlope(x,y,z,altitude,summit,ridge,g,mid,rim){
  if(altitude<=8047)return g
  const t=Math.min(1,(altitude-8047)/406),mask=apron(x,y,z)*t*t*(3-2*t)
  const u=-summit/55,v=(.797*x-.561*y+.227*z)/97+0.00275*ridge
  const a=sampleFan(.88*u-.474*v,.474*u+.88*v)
  const p=(-ridge-0.997*a)/12.3,q=(.429*x+.883*y+.184*z)/25-0.0035*summit
  const fold=s=>Math.fround(s-128*Math.floor(s/128+.5))
  const [ax,ay]=derivatives(fold(.88*u-.474*v),fold(.474*u+.88*v))
  const [bx,by]=derivatives(fold(.88*p-.474*q),fold(.474*p+.88*q))
  function part(slope,m,r,e,j){
    const du=-m/55,dv=e/97+0.00275*r
    const first=ax*du+ay*dv
    const dp=(-r-0.997*first)/12.3,dq=j/25-0.0035*m
    const second=bx*dp+by*dq
    return Math.fround(slope+mask*(0.126*slope+2.41*first+0.491*second))
  }
  return [part(g[0],mid[0],rim[0],.797,.429),part(g[1],mid[1],rim[1],-.561,.883),part(g[2],mid[2],rim[2],.227,.184)]
}

export function erosion(x,y,z,bed,summit,ridge,modern=0,deposit=null){
  if(bed<=8047)return 0
  const w=fraction(x,y,z,modern)
  if(w<=0)return legacyErosion(x,y,z,bed,summit,ridge)
  const fresh=sampleSheet(x,y,z,bed,summit,ridge,null,null,null,deposit)
  if(deposit?.release)deposit.release*=w
  if(w>=1)return fresh
  const old=legacyErosion(x,y,z,bed,summit,ridge)
  return old+w*(fresh-old)
}
export function parentSlope(x,y,z,altitude,summit,ridge,g,mid,rim,modern=0){
  if(altitude<=8047)return g
  const w=fraction(x,y,z,modern)
  if(w<=0)return legacySlope(x,y,z,altitude,summit,ridge,g,mid,rim)
  const fresh=sampleSheet(x,y,z,altitude,summit,ridge,g,mid,rim)
  if(w>=1)return fresh
  const old=legacySlope(x,y,z,altitude,summit,ridge,g,mid,rim)
  return old.map((v,k)=>Math.fround(v+w*(fresh[k]-v)))
}
