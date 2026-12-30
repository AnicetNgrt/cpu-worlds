import {readFileSync,statSync} from 'node:fs'
import {solid} from './plate-store.mjs'
import {incision} from './incision.mjs'

// A drainage reconstruction belongs to an exact pair of terrain assets.
// Keep one snapshot from startup until process exit, like the crust.
const cells=55243,side=256,tiles=Math.ceil(2*cells/side),pages=6*tiles*tiles
const words=6
function rank(v){
  v-=(v>>>1)&0x55555555
  v=(v&0x33333333)+((v>>>2)&0x33333333)
  return Math.imul((v+(v>>>4))&0x0f0f0f0f,0x01010101)>>>24
}
function control(key){
  const c=rivers.bends
  if(!c)return 0
  const i=(key-pages-1)/words,j=2*(i>>>5)
  const mask=1<<(i&31),bits=c[j+1]
  return bits&mask?c[c[j]+rank(bits&(mask-1))]:0
}
function curve(bits,length){
  const a=bits<<24>>24,b=bits<<16>>24,c=bits<<8>>24,d=bits>>24
  const scale=length/1024,left=5*a,right=-5*d
  return {left:scale*left,right:scale*right,
    sweep:scale*(10*(b+c)-3*(left-right))*.125,turn:scale*(10*(c-b)+left+right)*.125}
}
// Distance in the surveyed chart follows the bent centreline.
// Integrate both halves with an eight-point Gauss rule. Straight
// entries retain their original arithmetic.
export function gaugeDistance(key,length){
  const bits=control(key)
  if(!bits)return length
  const {left,right,sweep,turn}=curve(bits,1)
  const speed=t=>{
    const s=t*(1-t),bow=(1-t)*left-t*right+4*s*(sweep+turn*(2*t-1))
    const yaw=(1-2*t)*bow+s*(-left-right+4*(sweep*(1-2*t)+turn*(6*s-1)))
    return Math.sqrt(1+yaw*yaw)
  }
  let sum=0
  for(const middle of [.25,.75]){
    const pair=x=>speed(middle-x*.25)+speed(middle+x*.25)
    sum+=.36268378337836198*pair(.1834346424956498)
         +.31370664587788729*pair(.5255324099163290)
         +.22238103445337447*pair(.7966664774136267)
         +.10122853629037626*pair(.9602898564975363)
  }
  return .25*length*sum
}
function load(path){
  if(path===undefined||path==='')return null
  if(!solid||!incision||!statSync(path).isFile())throw Error('PERI_RIVERS requires terrain and a file')
  const bytes=readFileSync(path)
  if(bytes.length<128||bytes.length%4)throw Error('truncated PERI_RIVERS')
  const view=new Uint32Array(bytes.buffer,bytes.byteOffset,bytes.byteLength/4)
  const [signature,layout,body,n,radius,sea,stride,count,crust,erosion,check,model,size,gate,springs,mouths]=view
  if(signature!==0x32564f52||(layout!==1&&layout!==2)||body!==0||n!==tiles||radius!==10000000||
     sea!==7790||stride!==words||count!==pages+1+size*words||view.length!==32+count+(layout===2?view[20]:0)||
     crust!==solid.check||erosion!==incision.check||(model<1||model>3)||!size||!springs||!mouths)
    throw Error('PERI_RIVERS schema or terrain mismatch')
  let bends
  if(layout===2){
    bends=view.subarray(32+count)
    const blocks=Math.ceil(size/32)
    let next=blocks*2,h=0x811c9dc5
    for(let i=0;i<blocks;i++){
      if(bends[2*i]!==next)throw Error('damaged curve directory')
      next+=rank(bends[2*i+1])
    }
    for(let i=0;i<bends.length;i++)h=Math.imul(h^bends[i],0x01000193)
    if(next!==bends.length||(h>>>0)!==view[21])throw Error('damaged river curve data')
  }
  const data=view.subarray(32,32+count)
  let c=0x811c9dc5
  for(let i=0;i<data.length;i++)c=Math.imul(c^data[i],0x01000193)
  if(check!==(c>>>0)||data[0]!==pages+1||data[pages]!==count)throw Error('damaged PERI_RIVERS')
  for(let j=0;j<pages;j++)if(data[j]>data[j+1]||(data[j+1]-data[j])%words)
    throw Error('bad PERI_RIVERS directory')
  const volume=view[16]+2**32*view[17],sediment=view[18]+2**32*view[19]
  return {units:model===1?128:model===2?32:16,check,size,gate,springs,mouths,volume,sediment,data,tiles,pages,words,bends,curveDigest:bends?view[21]:undefined}
}
export const rivers=load(process.env.PERI_RIVERS)
export const pageOf=(face,x,y)=>(face*tiles+((y+cells)>>8))*tiles+((x+cells)>>8)
export function findStation(face,x,y){
  const j=pageOf(face,x,y),v=((y+cells)&255)*256+((x+cells)&255),a=rivers.data
  let left=a[j],right=a[j+1]
  while(left<right){
    const t=left+words*Math.floor((right-left)/(2*words)),at=a[t]&65535
    if(at===v)return t
    if(at<v)left=t+words
    else right=t
  }
  return -1
}
export function stationAddress(page,i){
  const x=(page%tiles)*256+(rivers.data[i]&255)-cells
  const y=(Math.floor(page/tiles)%tiles)*256+((rivers.data[i]>>8)&255)-cells
  return {face:Math.floor(page/(tiles*tiles)),x,y}
}
export const offsets=[[-1,-1],[0,-1],[1,-1],[-1,0],[1,0],[-1,1],[0,1],[1,1]]

// Regional index for a 4,096 m tile. The apron and the two station
// offsets fit inside 64 projected cells on either side of the tile.
const span=128,edge=55243,half=edge*span,scale=half*Math.SQRT2
const {floor,sqrt,min,max,abs}=Math
const clip=t=>min(1,max(0,t))
const smooth=t=>{t=clip(t);return t*t*(3-2*t)}
const project=(x,y)=>scale*x/sqrt(x*x+y*y)
const size=32,width=span*size
// The last surveyed station may lie inside the receiving pool.
// Keep the full chart while closing the exposed head at the first
// supported shoreline, as in mainstem.hpp.
function receiving(p,q,length,bend,datum,index,terminal){
  if(!datum||q.mouth||q.v!==0||p.v<=0||p.h<=q.h||q.h<=0||p.feed)return 1
  const saved=terminal.get(index)
  if(saved!==undefined)return saved
  const a=p.p,b=q.p
  const ex=(b[0]-a[0])/length,ey=(b[1]-a[1])/length,ez=(b[2]-a[2])/length
  const nx=a[1]*ez-a[2]*ey,ny=a[2]*ex-a[0]*ez,nz=a[0]*ey-a[1]*ex
  const unit=1/sqrt(nx*nx+ny*ny+nz*nz)
  const depth=min(12,p.flux/(2*p.r*max(.22,p.v)))
  const buffer=.28+.175*depth,n=24
  let stage=1,prior=0
  for(let i=0;i<=n;i++){
    const t=i/n,w=t*(1-t)
    const s=bend?w*((1-t)*bend.left-t*bend.right+4*w*(bend.sweep+bend.turn*(2*t-1)))*unit:0
    const x=a[0]+t*(b[0]-a[0])+nx*s
    const y=a[1]+t*(b[1]-a[1])+ny*s
    const z=a[2]+t*(b[2]-a[2])+nz*s
    const scale=1e7/sqrt(x*x+y*y+z*z)
    const rock=datum(x*scale,y*scale,z*scale,q.h)
    const under=floor((q.h+7790-rock)*256+.5)/256
    const inlet=smooth(under/buffer)
    if(i>0)stage=min(stage,1-(1-(i-1)/n)*prior*inlet)
    prior=inlet
    if(stage<=t)break
  }
  const space=max(.083,3*depth/length,(p.h-q.h)/(.82*length))
  const stop=Math.fround(min(1,max(stage,space)))
  if(terminal.size>=1024)terminal.delete(terminal.keys().next().value)
  terminal.set(index,stop)
  return stop
}
// Same bedrock survey and gravitational head integration as mainstem.hpp.
// All coordinates refer to the unrolled gauge chord in metres.
function overflow(p,q,length,bend,nx,ny,nz,datum,stop,index,steps){
  length*=stop
  const dh=p.h-q.h
  if(dh<=.10*length||dh<=4.5||p.feed||q.mouth||!(p.v>0||q.v>0))return null
  // One gauge has the same physical section in neighbouring windows.
  const known=steps.get(index)
  if(known)return known
  const gravity=9.81,half=.5*(p.r+q.r)
  const critical=Math.cbrt(gravity*p.flux/(2*half)),depth=critical*critical/gravity
  const mix=smooth((dh/length-.10)/.116)*smooth((dh-4.5-2.25*depth)/(2+1.6*depth))*
            smooth(((p.rock-q.rock)/dh-.14)/.46)
  if(!(mix>0))return null
  const launch=min(1.86*critical,max(critical/.715,.78*p.v))
  const pool=critical*(.31+.25*depth/(depth+.12*dh))
  const setup=.5*max(0,launch*launch-p.v*p.v)/gravity
  const returnHead=.5*max(0,q.v*q.v-pool*pool)/gravity
  const approach=min(.21*dh,setup+.44*depth)
  const tail=min(.24*dh,returnHead+.36*depth)
  const drop=dh-approach-tail
  const join=.91-.24*depth/(depth+.085*drop),s=1-join
  const duration=sqrt(drop/(gravity*(.5*join+.15*s*s)))
  const speed=min(launch,.60*length/duration),run=speed*duration/length
  function location(lateral){
    let last=0,area=0,mass=.075*dh*dh,moment=.5*mass
    for(let i=0;i<=8;i++){
      const phase=i/8,t=phase*stop,s=t*(1-t)
      const y=lateral+(bend?s*((1-t)*bend.left-t*bend.right+4*s*(bend.sweep+bend.turn*(2*t-1))):0)
      const x=p.p[0]+t*(q.p[0]-p.p[0])+y*nx
      const v=p.p[1]+t*(q.p[1]-p.p[1])+y*ny
      const z=p.p[2]+t*(q.p[2]-p.p[2])+y*nz
      const rock=floor((datum(x,v,z)-7790)*256+.5)/256
      area+=(i===0||i===8?.0625:.125)*smooth((rock-q.h)/dh)
      if(i){
        const change=max(0,last-rock),weight=change*change/(1+change/(.34*dh))
        moment+=weight*(phase-.0625);mass+=weight
      }
      last=rock
    }
    return .70*(moment/mass)+.30*area-.54*run
  }
  const centre=location(0),left=location(-.8*half),right=location(.8*half)
  const margin=.125*(1-run),room=.21*(1-run)
  const at=min(max(centre,margin+room),1-run-margin-room)
  const tilt=.5*(right-left),bow=.5*(right+left)-centre
  const scale=min(1,min(room,.68*half/length)/(abs(tilt)+abs(bow)+1e-12))
  const extent=.965*min(p.r,q.r),bank=min(1.36*extent,0.76*extent+0.18*length)
  const k={at,skew:tilt*scale,bow:bow*scale,invR:1/half,extent,feather:1/bank,
    Q:p.flux,speed,pool,duration,run,join,drop,approach,tail,mix,
    radius:.965*min(p.r,q.r),strength:4*smooth((half/length-.05)/.55),
    count:40,lip:new Float32Array(40),flight:new Float32Array(40),charge:new Float32Array(40),rib:new Float32Array(40)}
  // Match the native ledge transect, critical discharge solve and
  // crest recession, including the same float interpolation knots.
  const pitch=k.radius/18,rock=[],bed=[],water=[],chip=[]
  const bankBias=.47*(q.bias-p.bias)+.48*k.skew*length/k.radius
  k.squeeze=mix*min(.235,.15*length/k.radius)
  k.tilt=min(.52,max(-.52,(p.r-q.r)/half))
  k.lean=-.84*bankBias/(.49+abs(bankBias))
  for(let j=1;j<=37;j++){
    const y=(j-19)*pitch,label=2*smooth(.5+.5*y*k.invR)-1
    const t=at+label*(k.skew+label*k.bow)
    function level(x){
      x*=stop
      const s=x*(1-x)
      const loss=k.squeeze*(4*s)*(4*s)*(1+k.tilt*(2*x-1))
      const b=(1-loss)*y/(1+(k.lean/k.radius)*loss*y)+(bend?s*((1-x)*bend.left-x*bend.right+4*s*(bend.sweep+bend.turn*(2*x-1))):0)
      const px=p.p[0]+x*(q.p[0]-p.p[0])+b*nx
      const py=p.p[1]+x*(q.p[1]-p.p[1])+b*ny
      const pz=p.p[2]+x*(q.p[2]-p.p[2])+b*nz
      return floor((datum(px,py,pz)-7790)*256+.5)/256
    }
    const d=min(.061,.61*pitch/length)
    rock[j]=.5*(level(t-d)+level(t+d))
  }
  const ratio=depth/(depth+pitch)
  const fine=2+4*ratio,wide=2.45*fine
  function reliefAt(j,width){
    let m=0,x=0,xx=0,z=0,zx=0
    for(let i=1;i<=37;i++){
      const t=(i-j)/width
      if(abs(t)>=1)continue
      const d=1-t*t,w=d*d,value=rock[j]-rock[i]
      m+=w;x+=w*t;xx+=w*t*t;z+=w*value;zx+=w*value*t
    }
    return (z*xx-zx*x)/(m*xx-x*x)
  }
  let square=.042*depth*depth
  for(let j=3;j<=35;j++){
    const rib=reliefAt(j,wide)-.97*reliefAt(j,fine)
    const joint=rock[j]-.5*(rock[j-1]+rock[j+1])+.35*(rock[j]-.5*(rock[j-2]+rock[j+2]))
    chip[j]=rib+joint*(1.9*(1.45-.9*ratio))
    square+=chip[j]*chip[j]
  }
  const rough=sqrt(square/33)+.012
  let eta=0
  for(let j=3;j<=35;j++){
    const y=(j-19)/17,y2=y*y
    const relief=chip[j]/(rough+.33*abs(chip[j]))
    const rib=2.38*relief+(2.2+.63*relief)*y2*y2
    bed[j]=rib
  }
  let deepest=bed[3]
  for(let j=4;j<=35;j++)deepest=min(deepest,bed[j])
  for(let j=3;j<=35;j++){
    const offset=j-19
    bed[j]=min(bed[j],deepest+.58+.21*offset*offset)
    eta+=bed[j]
  }
  let sum=0
  for(let phase=0;phase<3;phase++){
    eta=phase?eta:eta/33+1.2
    for(let iter=0;iter<7;iter++){
      sum=0
      let line=0
      for(let j=3;j<=35;j++){
        const d=max(0,eta-bed[j]),root=sqrt(d)
        sum+=root*d;line+=root
        water[j]=d
      }
      if(iter<6)eta+=(36-sum)/(1.5*max(1,line))
    }
    if(phase<2)for(let j=3;j<=35;j++)bed[j]-=.38*water[j]/(.62+water[j])
  }
  const begin=[],end=[]
  for(let j=3;j<=35;j++){
    const y=(j-19)*pitch,label=2*smooth(.5+.5*y*k.invR)-1
    const h=water[j],rate=h*sqrt(h)/sum
    const retreat=min(.68*k.radius/length,.29*(1-run))*(1-2.4*h/(.92+h))
    const width=min(.68,run*sqrt(.36+.64*min(2.32,h)))
    begin[j]=min(.925-width,max(.075,at+label*(k.skew+label*k.bow)+retreat))
    end[j]=begin[j]+width
    k.charge[j]=rate*p.flux/pitch
    // Measured relief above the critical head, limited to a depth.
    const excess=max(0,bed[j]-eta)
    k.rib[j]=min(.09*drop,depth*excess/(1+excess))
  }
  let passed=0
  for(let j=3;j<=35;j++){
    const volume=k.charge[j]*pitch/p.flux
    const offset=passed+.5*volume,strength=smooth(12*min(offset,1-offset))
    k.rib[j]=k.rib[j]*strength
    passed+=volume
  }
  // Match the native two-sided weathered flank on the float crest.
  const flank=Math.fround(.68*pitch)
  for(let j=4;j<=35;j++)k.rib[j]=min(k.rib[j],k.rib[j-1]+flank)
  for(let j=34;j>=3;j--)k.rib[j]=min(k.rib[j],k.rib[j+1]+flank)
  const step=1.68*pitch/length
  for(let i=1;i<=16;i++)for(let sign of [-1,1]){
    const j=19+sign*i,a=begin[j-sign],b=end[j-sign]
    begin[j]=min(a+step,max(a-step,begin[j]))
    end[j]=min(b+step,max(b-step,end[j]))
  }
  for(let j=0;j<40;j++){
    const i=min(35,max(3,j))
    k.lip[j]=begin[i]*stop
    k.flight[j]=(end[i]-begin[i])*stop
    k.rib[j]=k.rib[i]
  }
  let moment=0,power=0
  for(let j=3;j<=35;j++){
    const fraction=k.charge[j]*pitch/p.flux
    moment+=fraction*((j-19)/18)
    power+=fraction*fraction
  }
  const focus=smooth(5*(power-1/33)),bias=2.1*moment+.47*(q.bias-p.bias)+.48*k.skew*length/k.radius
  k.squeeze=mix*min(.235+.085*focus,.15*length/k.radius)
  k.tilt=min(.52,max(-.52,(p.r-q.r)/half))
  k.lean=-.84*bias/(.49+abs(bias))
  k.at*=stop;k.skew*=stop;k.bow*=stop;k.run*=stop;k.stop=stop
  if(steps.size>=2048)steps.delete(steps.keys().next().value)
  steps.set(index,k)
  return k
}
function overfall(k,t,across,head,old,along){
  const physical=across,shape=4*t*(1-t),loss=k.squeeze*shape*shape*(1+k.tilt*(2*t-1))
  const stretch=1-loss,biased=physical*(k.lean/k.radius)
  const change=k.squeeze*shape*(8*(1-2*t)*(1+k.tilt*(2*t-1))+2*k.tilt*shape)
  const direction=2*clip(.5+physical*(.5/k.radius))-1
  const lateral=-k.radius*direction*change*(1+k.lean*direction)/stretch
  const wall=2*smooth(.5+physical*(2/k.radius))-1,radius=k.radius*stretch/(1+k.lean*loss*wall)
  across=physical/max(.125,stretch-loss*biased)
  const coord=36*clip(.5+across*(.5/k.radius))
  const i=floor(coord),u=coord-i,v=1-u
  const w0=v*v*v/6,w3=u*u*u/6,w2=1/6+.5*u*(1+u*v),w1=1-w2-w0-w3
  const read=p=>(w0*p[i]+w1*p[i+1])+(w2*p[i+2]+w3*p[i+3])
  const lip=read(k.lip),run=read(k.flight),charge=read(k.charge),rib=read(k.rib)
  const film=clip(charge*(2*k.radius/(.042*k.Q))),aperture=sqrt(film)*(1.5-.5*film)
  const outgoing=1/(k.stop-lip-run),incoming=1/lip
  const a=clip(t*incoming),b=clip((t-lip-run)*outgoing),x=clip((t-lip)/run)
  const tail=1-k.join,norm=1/(.5*k.join+.15*tail*tail)
  const z=clip((1-x)*(1/tail)),wet=smooth(z)
  const eased=x>k.join?1-tail*norm*z*z*z*(1-z*((.5+.75*tail)-.4*tail*z)):.5*norm*x*x
  const stage=head-(k.approach*smooth(a)+k.drop*eased+k.tail*smooth(b))
  const weight=k.mix*(1-smooth((abs(across)-k.extent)*k.feather))
  const setup=smooth(2*a-1),down=1-smooth(2*b)
  const contact=smooth(8*b)
  const launch=weight*setup*(1-contact),landing=weight*contact*down
  const width=k.mix*smooth(a)*(1-smooth(b))
  // Along the station collar a broad endcap may be closer than
  // the measured cross-section itself. Retain the local pressure.
  const length=k.duration*k.speed/k.run,lead=along*(1/(length*0.2))
  const held=width+0.75*(k.mix*setup*down-width),collar=1/(1+lead*lead)
  const phase=held+0.32*(k.mix*collar-held)
  const support=phase*smooth(3-abs(across)*(2/k.radius))
  const ratio=1+(0+k.strength)*support/(1-0.9*support),sq=ratio*ratio,boost=sq*sq
  const interior=smooth(3-abs(across)*(2/k.radius))
  const airborne=(k.mix*smooth(a)*(1-contact))*interior,exposed=airborne*(1-aperture)
  const bankRelease=1-smooth((b-0.5)*2)
  const free=airborne+contact*k.mix*smooth(a)*bankRelease*smooth(5-abs(across)*(5/k.radius))
  const steer=weight*setup*bankRelease*interior
  return {stage:old+weight*(stage-old)+exposed*rib,launch,landing,width:k.mix*smooth(a)*bankRelease,boost,exposed,free,airborne,steer,run,speed:(k.speed/k.run)*run,charge,
    jet:9.81*k.duration*x*wet*weight,pool:9.81*k.duration*k.join*weight*(1-wet)*down,
    age:x*k.duration,water:weight*setup*down,lip,x,radius,lateral}
}
export function trunks(sphere,fold,datum){
  const cache=new Map()
  function station(f,i,j,k){
    const a=rivers.data
    const centre=[(i+.5)*span+((a[k+4]<<16)>>16)/rivers.units,(j+.5)*span+(a[k+4]>>16)/rivers.units]
    const p=sphere(f,...centre)
    const h=a[k+1]/1024,r=(a[k+5]&65535)/32,v=(a[k+5]>>>16)/2048
    const bed=(a[k+3]&65535)/3,silt=(a[k+3]>>>16)/160
    const feed=(a[k]>>21)&1,still=((a[k]>>16)&15)===8?1:(a[k]>>20)&1,bias=(a[k]>>24)/240
    const bank=min(2600-r,84+.84*r+2.35*abs(h-bed))
    return {p,h,r,v,silt,feed,still,bank,bias,flux:a[k+2]/1000,mouth:((a[k]>>16)&15)===8,rock:bed+4.5}
  }
  // The regional path may have moved laterally since its pressure
  // survey. Resolve the last kilometre against the final substrate,
  // carrying the receiving pool upstream as a lower bound. Keep the
  // gauge's explicit pressure, flux and bed-width correlation elsewhere.
  const approach=new Map(),steps=new Map(),terminal=new Map()
  function seat(s,f,i,j,k){
    if(!datum||s.still||s.feed)return
    const saved=approach.get(k)
    if(saved!==undefined){
      s.h-=saved.shift;s.rock-=saved.shift;s.shore=saved.shore
      return
    }
    const a=rivers.data
    let p=f,x=i,y=j,at=k
    const path=[]
    for(let n=0;n<12;n++){
      if((a[at]>>22)&1)break
      path.push([p,x,y,at])
      const step=offsets[(a[at]>>16)&15],next=fold(p,x+step[0],y+step[1])
      p=next.face;x=next.i;y=next.j;at=findStation(p,x,y)
      if(at<0)throw Error('missing PERI_RIVERS receiver')
      if(((a[at]>>20)&1)||((a[at]>>16)&15)===8){
        let b=station(p,x,y,at)
        const fixed=b.h
        let stage=fixed,run=0
        for(let l=n;l>=0;l--){
          const point=path[l],g=l?station(...point):s
          const [u,v,w]=g.p,[X,Y,Z]=b.p
          const du=X-u,dv=Y-v,dw=Z-w
          const length=sqrt(du*du+dv*dv+dw*dw)
          let nx=v*dw-w*dv,ny=w*du-u*dw,nz=u*dv-v*du
          const range=.68*g.r/sqrt(nx*nx+ny*ny+nz*nz)
          nx*=range;ny*=range;nz*=range
          const centre=datum(u,v,w)-7790
          const lower=min(datum(u+nx,v+ny,w+nz),datum(u-nx,v-ny,w-nz))-7790
          const ground=min(centre,.5*(centre+lower))
          const depth=min(12,a[point[3]+2]/(2000*g.r*max(.22,g.v)))
          let limit=max(stage+min(.25*depth,.00075*length),ground+.33*depth)
          // Where no natural sill projects above the receiving pool,
          // leave the channel open to the lake. Retire the dry bank
          // with the same cross-section as the moving free surface.
          if(l===n&&!b.mouth&&limit<g.h){
            const support=smooth((ground-fixed)/(depth+.076*g.r))
            limit=fixed+support*(limit-fixed)
            if(!l)s.shore=support
          }
          run+=length
          const transition=smooth((1024-run)/512)*smooth((12-(n-l))*.25)
          const drop=min(max(0,g.h-fixed),transition*max(0,g.h-limit))
          const shift=Math.floor(drop*1024)/1024
          stage=g.h-shift
          if(!l){s.h-=shift;s.rock-=shift}
          b=g
        }
        break
      }
    }
    if(approach.size>=8192)approach.clear()
    approach.set(k,{shift:a[k+1]/1024-s.h,shore:s.shore})
  }

  function window(face,tx,ty){
    const key=(face*16384+ty)*16384+tx
    let tile=cache.get(key)
    if(tile)return tile
    const l=tx*size,m=ty*size,axis=face>>1,u=(axis+1)%3,v=(axis+2)%3
    const pages=new Set(),a=rivers.data
    if(l-64>=-cells&&m-64>=-cells&&l+size+64<cells&&m+size+64<cells){
      for(let y=(m-64+cells)>>8;y<=(m+size+64+cells)>>8;y++)
      for(let x=(l-64+cells)>>8;x<=(l+size+64+cells)>>8;x++){
        const block=(face*tiles+y)*tiles+x
        if(a[block]!==a[block+1])pages.add(block)
      }
    }else{
      for(let i=-64;i<=size+64;i+=16)for(let j=-64;j<=size+64;j+=16){
        const p=fold(face,l+i,m+j)
        pages.add(pageOf(p.face,p.i,p.j))
      }
    }
    const arcs=[]
    for(const page of pages)for(let k=a[page];k<a[page+1];k+=words){
      const d=(a[k]>>16)&15
      if(d===8)continue
      const {face:f,x:i,y:j}=stationAddress(page,k)
      if(f===face&&(i<l-64||i>=l+size+64||j<m-64||j>=m+size+64))continue
      const next=fold(f,i+offsets[d][0],j+offsets[d][1]),k2=findStation(next.face,next.i,next.j)
      if(k2<0)throw Error('missing PERI_RIVERS receiver')
      const s=station(f,i,j,k),t=station(next.face,next.i,next.j,k2)
      // The final widening mixes with deeper seawater. Carry momentum
      // past the final survey section before releasing the marine bed.
      if(t.mouth){
        const widening=min(1,s.r/t.r)
        const critical=Math.cbrt(9.81*a[k+2]/(2000*t.r))
        t.v=min(s.v*widening*widening,critical)
      }
      const [x,y,z]=s.p,b=t.p
      const p0=project(s.p[u],s.p[axis])-tx*width,q0=project(s.p[v],s.p[axis])-ty*width
      const p1=project(b[u],b[axis])-tx*width,q1=project(b[v],b[axis])-ty*width
      const extent=1.48*(1+max(abs(s.bias),abs(t.bias)))
      const bits=control(k)
      const dx=b[0]-x,dy=b[1]-y,dz=b[2]-z
      const length=sqrt(dx*dx+dy*dy+dz*dz),inv=1/length
      const radius=(bits?1.425*.125*length:0)+1.425*max(extent*s.r+s.bank,extent*t.r+t.bank)+12
      const low=min(p0,p1)-radius,high=max(p0,p1)+radius,bottom=min(q0,q1)-radius,top=max(q0,q1)+radius
      if(low>width+205||bottom>width+205||high< -205||top< -205)continue
      seat(s,f,i,j,k);seat(t,next.face,next.i,next.j,k2)
      const ex=dx*inv,ey=dy*inv,ez=dz*inv
      const nx=y*ez-z*ey,ny=z*ex-x*ez,nz=x*ey-y*ex
      const g=1/sqrt(nx*nx+ny*ny+nz*nz)
      const steep=smooth((abs(t.h-s.h)/length-.006)/.046)
      const bend=bits?curve(bits,length):null
      const stop=receiving(s,t,length,bend,datum,k,terminal)
      const spill=overflow(s,t,length,bend,nx*g,ny*g,nz*g,datum,stop,k,steps)
      arcs.push({key:k,bend,steep,spill,stop,x,y,z,ex,ey,ez,nx:nx*g,ny:ny*g,nz:nz*g,length,inv,low,high,bottom,top,s,t})
    }
    arcs.sort((a,b)=>a.key-b.key)
    if(cache.size>=128)cache.clear()
    tile={arcs}
    cache.set(key,tile)
    return tile
  }
  // The receiving plain is a dry bank outside the active aperture.
  // Its width follows the actual amount of cut or valley fill. A link
  // contributes zero displacement and derivative at its outer edge.
  function query(face,x,y,nx,ny,nz,bed,survey){
    const i=floor(x/width),j=floor(y/width),u=x-i*width,v=y-j*width
    const {arcs}=window(face,i,j)
    let plains
    let retain=1,plume=1,margin=1e6,wall=0,bx=0,by=0,bz=0,section=0
    if(!arcs.length)return null
    let jet=0,plunge=0,free=0,opening=0,steer=0,air=0,blocked=0
    let sum=0,height=0,cover=0,wet=0,weight=0,speed=0,flowX=0,flowY=0,flowZ=0,sediment=0
    for(const r of arcs){
      if(u<r.low||u>r.high||v<r.bottom||v>r.top)continue
      const a=nx-r.x,b=ny-r.y,c=nz-r.z
      const station=a*r.ex+b*r.ey+c*r.ez
      const centreline=clip(station*r.inv),along=station-centreline*r.length
      const rate=max(2,20*r.length)
      const startRamp=clip(1-centreline*rate),endRamp=clip(1-(1-centreline)*rate)
      // Quintic end collars match value and two derivatives at both ends.
      const rim=startRamp+endRamp,shift=(1-centreline)*endRamp-centreline*startRamp
      const t=centreline+shift*(rim*rim*(4-3*rim))
      let across=a*r.nx+b*r.ny+c*r.nz,yaw=0
      if(r.bend){
        const {left,right,sweep,turn}=r.bend,s=t*(1-t)
        const bow=(1-t)*left-t*right+4*s*(sweep+turn*(2*t-1))
        across-=s*bow
        yaw=((1-2*t)*bow+s*(-left-right+4*(sweep*(1-2*t)+turn*(6*s-1))))*r.inv
      }
      const d2=along*along+across*across,d=sqrt(.01+d2)
      const p=r.s,q=r.t
      const base=p.r+t*(q.r-p.r),bank=p.bank+t*(q.bank-p.bank)
      const skew=p.bias+t*(q.bias-p.bias)
      const centre=base*(1+(2*smooth(.5+2*across/base)-1)*skew)
      const stageT=r.stop<1?smooth(t/r.stop):t
      const first=p.h+(r.stop<1?stageT:t+r.steep*(smooth(t)-t))*(q.h-p.h)
      const sheet=r.spill?overfall(r.spill,t,across,p.h,first,along):null
      const shore=sheet?sheet.stage:first
      if(sheet){free=max(free,sheet.free);opening=max(opening,sheet.free-sheet.exposed)}
      const rise=shore-bed
      // Match the native relative rock profile at a receiving bank.
      const shelf=(p.rock-bed)+t*(q.rock-p.rock)
      const gain=.19*rise/(4+.12*base+abs(rise))+.29*shelf/(1.7+.038*base+abs(shelf))
      const spread=centre*(1+gain)-base
      const throat=.42*base
      let radius=base+spread*throat/(throat+max(0,-spread)),source=1
      // Resolve the same finite emergence and momentum transfer as
      // the native pressure solver at the first exposed channel.
      if(p.feed){
        const runout=min(.78*r.length,12+13*p.r)
        const release=smooth(station/runout)
        const initial=p.still?1:min(1,max(.34,.68/p.r,1-.07*runout/p.r))
        const vent=initial+(1-initial)*release
        radius*=vent
        source=release/vent
      }
      if(sheet)radius+=sheet.width*(sheet.radius-radius)
      const side=d-radius
      if(r.stop<1||(!q.mouth&&p.h===q.h&&q.h>0&&p.v>0&&!q.v)){
        const depth=q.h-bed,rim=clip(.5+.5*depth/0.125),level=max(0,depth-0.125)+0.125*rim*rim
        const landed=clip(depth/0.125),retreat=level-(max(0,depth-0.125)+0.0625*landed*landed)
        const half=max(p.r,q.r),spread=max(1.35*p.r+.95*p.bank,1.35*q.r+.95*q.bank)
        const approach=p.h===q.h?r.length:(1-r.stop)*r.length
        const length=station-r.length,signed=a*r.nx+b*r.ny+c*r.nz
        const x=smooth((length+approach)/(8+.29*half))
        const outside=max(0,length)-max(0,-length-approach)
        const offset=sqrt(.01+outside*outside+signed*signed)
        const extent=smooth((spread-offset)/(0.43*(spread-1.35*half)))
        if(extent>0){
          // The occupied section is narrower than its dry bank.
          const wet=1.48*(1+max(abs(p.bias),abs(q.bias)))*half+.31+(r.bend?.125*r.length:0)
          const inner=smooth(1+(wet-offset)/(6+.34*half))
          ;(plains??=[]).push([level,extent,x,0.1*half+2.5,retreat,inner,half])
        }
      }
      if(q.mouth&&along>0){
        const tidal=smooth(-bed/.4)
        const start=(.98+.26*tidal)*q.r+.84*tidal*q.bank
        const band=.83*q.bank+(.18*q.r-.67*q.bank)*tidal
        const rim=1-smooth((d-start)/band)
        retain*=1-rim*smooth(along/(0.34*q.r))
        plume*=1-rim*smooth(along/(0.82*q.r))
      }
      if(side>=bank)continue
      const room=max(0,side)
      const lip=room*room/(12+room)
      const left=p.shore??(1-p.still),right=q.shore??(1-q.still)
      const terrace=left+stageT*(right-left)
      const target=shore+.205*terrace*lip
      const own=1-smooth(side/bank)
      if(own>0)margin=min(margin,side)
      const pressure=.13+.87*smooth(.6-side/(6+.34*base))
      // Match the native finite-segment pressure kernel. Distant
      // shoulders share the same inverse-square support in all directions.
      const factor=own*pressure*(1/(.01+d2))
      const w=factor*factor*(1+d2/(span*span))*(sheet?sheet.boost:1)
      if(sheet){air+=(w*w)*sheet.airborne;blocked+=(w*w)*sheet.exposed}
      sum+=w;height+=w*own*(target-bed);cover+=w*own;wall+=w*own*(target-shore)
      const bankWet=smooth((.31-side)/.62)
      wet=max(wet,bankWet)
      const travel=along/(12+.44*r.length)
      const core=.16+min(2.56,.16*radius*radius)
      const force=own*pressure/(1+travel*travel),advect=force*force/(core*core+d2*d2)*(sheet?sheet.boost:1)
      const fraction=across/radius
      const shear=1.2-.6*min(1,fraction*fraction)
      let longitudinal=(p.v+t*(q.v-p.v))*shear*source
      if(sheet){
        longitudinal+=sheet.launch*(sheet.speed-longitudinal)+sheet.landing*(r.spill.pool*shear-longitudinal)
        const edge=min(1,across*across/(radius*radius))
        jet+=advect*sheet.jet;plunge+=advect*sheet.pool*smooth(1-edge)
      }
      const amount=advect*longitudinal
      if(survey&&w>0)survey.push({station:(r.key-pages-1)/words,t,weight:w,distance:d,radius,wet:bankWet,spill:r.spill,sheet})
      weight+=advect;speed+=amount
      const outward=advect/d,normal=outward*across,end=outward*(1*along)
      bx+=normal*r.nx+end*r.ex
      by+=normal*r.ny+end*r.ey
      bz+=normal*r.nz+end*r.ez
      section+=advect*radius
      const drift=0.14*smooth((abs(fraction)-.26)/.67)
      let turn=yaw-(fraction<0?-drift:drift)
      if(sheet){
        turn+=sheet.steer*((yaw+sheet.lateral*r.inv)-turn)
        steer=max(steer,sheet.steer)
      }
      flowX+=amount*(r.ex+turn*r.nx)
      flowY+=amount*(r.ey+turn*r.ny)
      flowZ+=amount*(r.ez+turn*r.nz)
      sediment+=advect*(p.silt+t*(q.silt-p.silt))
    }
    if(!sum)return null
    const gain=1/(sum+1e-32),mix=1/(weight+1e-32)
    // Keep neighbouring dry banks out of the wetted stage. The
    // common head divides only by the actual channel coverage.
    let present=wet*(1-free)+opening
    if(air>0){
      const purity=air*gain*gain,authority=smooth((purity-.9)/.09)
      const film=wet*(1-free)+free*(1-blocked/(air+1e-32))
      present+=authority*(film-present)
    }
    const blend=1*smooth(1-margin/8),dry=1-blend
    const stage=(height-wall)/(cover+1e-32)
    let delta=retain*(dry*(height*gain)+blend*stage)-(1-retain)*max(0,bed)
    let ledge=dry*(wall*gain)*retain
    if(plains)for(const [level,extent,fall,width,retreat,inner,half] of plains){
      const depth=level-smooth((margin-0)/2.5)*retreat
      const over=max(0,delta-depth),slope=over/(over+1/8192)
      const behind=smooth((depth-.125)/(.5+.018*half))*smooth(2-over/(.25+.047*half))*smooth((margin-.31)/(.82+.02*half))
      const x=inner*(fall+(1-fall)*behind)
      const release=extent*(x+(1-x)*smooth((margin-.31)/(width+1.35*over)))
      delta-=release*(over*slope)
      ledge*=1-release*slope*(2-slope)
    }
    const support=retain*(dry*(cover*gain)+blend)+(1-retain)*smooth(1+bed/.12)
    const wetRadius=max(.125,section*mix)
    const reach=(1-max(free,steer))*smooth(1+margin/min(9+.2*wetRadius,.75*wetRadius))
    if(reach>0){
      const x=bx*mix,y=by*mix,z=bz*mix
      const inv=1/sqrt(1e-28+x*x+y*y+z*z)
      const outward=(flowX*x+flowY*y+flowZ*z)*inv
      const inward=0.17+0.52*smooth(1+margin/min(10,.6*wetRadius))
      const reject=reach*max(0,outward+inward*speed)*inv
      flowX-=reject*x;flowY-=reject*y;flowZ-=reject*z
    }
    return {jet:jet*mix,plunge:plunge*mix,section:section*mix,bx:bx*mix,by:by*mix,bz:bz*mix,
      delta,cover:support,wall:ledge,margin,wet:present*plume,speed:speed*mix,
      flowX:flowX*mix,flowY:flowY*mix,flowZ:flowZ*mix,sediment:sediment*mix}
  }
  query.bend=(face,x,y,key)=>window(face,floor(x/width),floor(y/width)).arcs.find(r=>r.key===key)?.bend
  // A local edge can meet the mapped water along a receiving arm.
  // It cannot enter one side of the main stem and leave the other
  // as an independent descending channel.
  query.crosses=(p,q)=>{
    const tx=floor(p.i/size),ty=floor(p.j/size)
    const {arcs}=window(p.face,tx,ty)
    if(!arcs.length)return false
    const px=(p.i+.5)*span-tx*width,py=(p.j+.5)*span-ty*width
    for(const r of arcs){
      if(px<r.low-176||px>r.high+176||py<r.bottom-176||py>r.top+176)continue
      const x=p.x-r.x,y=p.y-r.y,z=p.z-r.z
      const u=q.x-r.x,v=q.y-r.y,w=q.z-r.z
      const a=x*r.ex+y*r.ey+z*r.ez,b=u*r.ex+v*r.ey+w*r.ez
      const l=x*r.nx+y*r.ny+z*r.nz,h=u*r.nx+v*r.ny+w*r.nz
      // Extend the edge test to the measured wet perimeter whenever
      // the local bed could tunnel below its raised water table.
      if(min(p.h,q.h)<7790+max(r.s.h,r.t.h)+4.5+5){
        const radius=max(r.s.r,r.t.r)
        const extent=1+max(abs(r.s.bias),abs(r.t.bias))
        const guard=1.48*radius*extent+8+(r.bend?.125*r.length:0)
        if(max(a,b)<-guard||min(a,b)>r.length+guard||min(l,h)>guard||max(l,h)<-guard)continue
        const du=b-a,dv=h-l,den=du*du+dv*dv
        const cap=g=>{
          const t=den>0?clip(((g-a)*du-l*dv)/den):0
          const x=a+du*t-g,y=l+dv*t
          return x*x+y*y
        }
        const tip=(f,n)=>{
          const e=max(0,max(-f,f-r.length))
          return n*n+e*e
        }
        if(min(tip(a,l),tip(b,h),cap(0),cap(r.length))<guard*guard)return true
      }
      if(max(a,b)<0||min(a,b)>r.length)continue
      if(!r.bend){
        if((l>0)===(h>0)||l===h)continue
        const at=a+(b-a)*l/(l-h)
        if(at>=0&&at<=r.length)return true
      }else{
        if(min(l,h)>.125*r.length||max(l,h)<-.125*r.length)continue
        const {left,right,sweep,turn}=r.bend
        let first=0,last=1
        if(a!==b){
          const alpha=-a/(b-a),beta=(r.length-a)/(b-a)
          first=max(0,min(alpha,beta));last=min(1,max(alpha,beta))
        }
        // The quintic's second derivative is bounded by 10 L.
        // A straight chord over distance r can therefore omit at most
        // 1.25 r² / L of deflection. Refine possible tangent contacts.
        const distance=f=>{
          const t=(a+(b-a)*f)*r.inv,s=t*(1-t)
          return l+(h-l)*f-s*((1-t)*left-t*right+4*s*(sweep+turn*(2*t-1)))
        }
        const test=(a,b,x,y,bound)=>{
          if((x>0)!==(y>0))return true
          if(min(abs(x),abs(y))>bound)return false
          if(bound<.0001)return true
          const mid=.5*(a+b),d=distance(mid)
          return test(a,mid,x,d,.25*bound)||test(mid,b,d,y,.25*bound)
        }
        const run=(last-first)*(b-a)
        if(test(first,last,distance(first),distance(last),1.25*run*run*r.inv))return true
      }
    }
    return false
  }
  return query
}
