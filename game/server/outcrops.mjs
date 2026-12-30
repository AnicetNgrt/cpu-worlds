import {terraceWeight} from "./terrace.mjs"
// World-space fracture sites shared with joint.hpp. Convex envelopes bound the eroded signed surface in outcrops.hpp.
// Distances inside this module are metres, relative to the body centre.
import {surfaceHeight} from './surface.mjs'
import {civHall} from './civ-land.mjs'
const spacing=[8.25,36.75,171.25,802.5,3.22,.921,.281]
const lithicSeed=[0,0,2081,9973,7621]
const chance=[[],[],[.6,.1,0,0,.64,.64,.64],[.126,.083,.061,.048,.314,.446,.575],[.111,.087,.068,.054,.116,.169,.241]]
const pitchX=501125321,pitchY=1136930381,pitchZ=1720413743
const imul=Math.imul
const sample01=s=>{
  s=imul(s^(s>>>16),0x7feb352d)
  s=imul(s^(s>>>15),0x846ca68b)
  return ((s^(s>>>16))>>>8)/16777216
}
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const scale=(a,w)=>[w*a[0],w*a[1],w*a[2]]
const add=(a,b,w=1)=>[a[0]+b[0]*w,a[1]+b[1]*w,a[2]+b[2]*w]
const unit=a=>scale(a,1/Math.sqrt(dot(a,a)+1e-40))
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
import {records} from './paleo.mjs'
// Parent rock follows the same geodetic slope and conserved state as joint.hpp.
function province(id,n,r){
  const sheet=records[id]
  if(!sheet)return {gradient:[0,0,0],crust:.5,rupture:.3,ridge:.3,vein:.4,scar:.5,flow:.5}
  const {data,stride}=sheet
  const inv=1/(Math.abs(n[0])+Math.abs(n[1])+Math.abs(n[2]))
  const mag=sheet.n*.5,fold=Math.max(0,-n[1])
  const m=n.map(v=>v<0?-1:1)
  const u=(n[0]+m[0]*fold)*inv,v=(n[2]+m[2]*fold)*inv
  const x=(1+u)*mag+.5,y=(1+v)*mag+.5
  const i=Math.floor(x),j=Math.floor(y),a=x-i,b=y-j
  const k=32+i+j*stride,texture=k+stride*stride,state=texture+stride*stride
  function at(q,bit){
    const code=t=>(data[q+t]>>>bit)&255
    return (((1-a)*code(0)+a*code(1))*(1-b)+((1-a)*code(stride)+a*code(stride+1))*b)*(1/255)
  }
  const h=t=>data[k+t]&65535
  const du=(1-b)*(h(1)-h(0))+b*(h(stride+1)-h(stride))
  const dv=(1-a)*(h(stride)-h(0))+a*(h(stride+1)-h(1))
  const gradU=add([1,n[1]<0?-m[0]:0,0],m,-u)
  const gradV=add([0,n[1]<0?-m[2]:0,1],m,-v)
  return {
    gradient:scale(add(scale(gradU,du),gradV,dv),mag*.25*inv/r),
    crust:at(k,16),rupture:at(k,24),ridge:at(texture,8),
    vein:at(state,id===2?0:24),scar:at(state,16),flow:at(state,8)
  }
}
// How much of the ground here a young crater of Cinder threw out, 0 to 1: `fresh` of craters.hpp.
function young(n,r){
  let most=0
  for(const m of [17000,6400,2400,900,340,128,48]){
    const at=n.map(v=>v*r/m-.5),cell=at.map(Math.floor),f=at.map((v,a)=>v-cell[a])
    const key=imul(cell[0]&0xfffffff,0x1f123bb5)+imul(cell[1]&0xfffffff,0x5a3b9c71)+imul(cell[2]&0xfffffff,0x2c8f1d49)+0x7fffffff
    for(let c=0;c<8;c++){
      const corner=[c&1,c>>1&1,c>>2]
      let h=(key+imul(corner[0],0x1f123bb5)+imul(corner[1],0x5a3b9c71)+imul(corner[2],0x2c8f1d49))|0
      const roll=()=>{h=imul(h+(h>>>15),0x5bd1e995);h=imul(h+(h>>>13),0x2545f491);return (h>>>12)/1048575}
      const d=corner.map((v,a)=>f[a]-v-(roll()-.5)*.36),wide=.13+.29*roll()**2,age=roll()
      const off=dot(d,n),x=Math.sqrt(Math.max(0,dot(d,d)-off*off))/wide
      most=Math.max(most,ease(sat((.5-Math.abs(off))/.1))*ease(sat((age-.8)/.18))*ease(sat((1.75-x)/1.05)))
    }
  }
  return most
}
function site(id,k,i,j,z,r){
  const hash=(imul(i,pitchX)+imul(j,pitchY)+imul(z,pitchZ)+imul(lithicSeed[id]+k*17,0x4ab127dd))>>>0
  const draw=sample01(hash),rate=chance[id][k]
  if(draw>rate*(id===4?3.04:1.55))return
  const cell=spacing[k]
  const x=(i+.14+.72*sample01(hash+1))*cell
  const y=(j+.14+.72*sample01(hash+2))*cell
  const depth=(z+.14+.72*sample01(hash+3))*cell
  const length=Math.sqrt(x*x+y*y+depth*depth)
  if(Math.abs(length-r)>.304*cell)return
  let stress=0
  if(id===4){
    const wave=stride=>{
      const m=1/(stride*cell)
      return value(x*m,y*m,depth*m)
    }
    stress=ease(sat((.218-Math.abs(wave(5.41)+.176*wave(1.37)))/.183))
    if(draw>rate*(.256+2.78*stress))return
  }
  const m=1/length,up=[x*m,y*m,depth*m]
  const p=province(id,up,r)
  const damage=sat(.58*p.rupture+.19*p.ridge+.14*p.vein+.09*p.scar)
  const fresh=id===2?young(up,r):0
  let density=id===2?.015+1.5*fresh:
                id===3?.275+1.163*damage+.43*p.flow+.41*p.vein:
                (.166+2.099*stress)*(.72+.75*damage+.46*p.vein)
  if(id===3){
    const scale=r/(k===3?4170:k>=4?40.63:472.8)
    const field=value(up[0]*scale,up[1]*scale,up[2]*scale)
    const shear=ease(sat((.39-Math.abs(field+.152*damage))/.33))
    density*=.46+.931*shear
  }
  if(draw>rate*density||terraceWeight(id,...up,.83*cell+9)>.96)return
  const q=sample01(hash+5)
  const radius=cell*(k<4?.068+.151*q:.044+.211*q*q)
  const plate=k===3?6910:k>=4?103.2:951
  const factor=r/plate
  const fabric=ease(sat(.5+.952*value(up[0]*factor,up[1]*factor,up[2]*factor)))
  const facies=sat(.138*sample01(hash+42)+.621*fabric+.241*damage)
  const state=sample01(hash+11),breakup=sample01(hash+12)
  let family
  if(id===2)family=breakup<.3?2:0
  else if(id===3)family=state<(.08+.301*p.flow+.202*p.ridge)*(.198+.921*facies)?3:breakup<.149+.251*damage+.13*p.vein+.177*facies?4:5
  else family=state<.136+.367*stress+.347*damage+.159*p.vein+.163*facies?7:breakup<.51+.37*p.crust?6:8
  if(k>=4){
    if(id===3&&family===3)family=4
    if(id===4&&state>.56*damage+.33*stress)family=8
  }
  let count=k<4?3+Math.floor(4*sample01(hash+6)):1+Math.floor((k===4?3.11:2.16)*sample01(hash+6))
  if(id===4&&k<4)count+=Math.floor(4.1*stress)
  if(family===3)count+=1+Math.floor(1.85*damage)
  return {hash,id,k,up,east:null,north:p.gradient,pieces:null,radius,count,damage,facies,family,dip:0,base:0}
}
function orient(s,r){
  const {up,hash}=s
  const u=unit(cross(Math.abs(up[1])<.934?[0,1,0]:[1,0,0],up))
  const v=cross(up,u)
  let downhill=scale(s.north,-1)
  const az=2*Math.PI*sample01(hash+4)
  s.base=r+surfaceHeight(s.id,...up)*1e6
  if(s.k<4){
    const h=1.27*s.radius
    const slope=a=>(s.base-r-surfaceHeight(s.id,...unit(add(scale(up,r),a,h)))*1e6)/h
    downhill=add(add(scale(downhill,.36),u,slope(u)),v,slope(v))
  }
  const grade=Math.sqrt(dot(downhill,downhill))
  const fall=add(downhill,add(scale(u,Math.cos(az)),v,Math.sin(az)),.017)
  s.east=unit(cross(fall,up))
  s.north=cross(up,s.east)
  if(grade>.71&&s.family===0&&s.id!==2)s.family=1
  s.dip=(sample01(hash+8)-.5)*(.133+.481*s.damage)-Math.min(.367,.578*grade)
}
function form(s,j,r,piece){
  const hash=(s.hash+imul(j,0x168492ed)+21371)>>>0
  const at=n=>sample01(hash+n),whole=n=>sample01(s.hash+n)
  const family=s.family,dip=s.dip
  const t=j/Math.max(1,s.count-1)
  const side=j&1?-1:1,rank=(j+1)>>1
  let x=0,z=0,turn=0,lean=0,rake=-dip
  let L,W,H,lift,edge
  const column=family===3
  if(family===0){
    // Rockfall. The coarsest detached blocks outrun their fines.
    if(j){
      x=side*(.32+.51*at(2)+.32*t)
      z=.3+1.86*t+.28*(at(1)-.5)
    }
    const d=j?.24+.25*t+.15*at(6):.85+.22*at(6)
    L=d*(.803+.37*at(7))
    W=d*(.44+.38*at(8))
    H=d*(.327+.397*at(9))
    turn=(at(3)-.5)*2.1
    lean=.54*(at(4)-.5)
    rake+=.41*(at(5)-.5)
    lift=.22+.19*at(10)
    edge=.79+.21*at(21)
  }else if(family===1){
    // A retreating sedimentary step. A spine of connected beds
    // sheds angular detritus into one side of the talus apron.
    const apron=j>=3
    if(j){
      x=apron?(at(2)-.5)*2.73:side*(1.15+.36*at(1))
      z=apron?.83+.99*at(1):.19*(at(2)-.5)
    }
    const d=apron?.31+.26*at(6):j?.633+.19*at(6):1
    L=d*(apron?.812+.301*at(7):1.061+.364*at(7))
    W=d*(.427+.327*at(8))
    H=d*(apron?.31+.376*at(9):.218+.432*whole(27)+.216*at(9))
    turn=(at(3)-.5)*(apron?1.67:.21)
    lean=(at(4)-.5)*(apron?.72:.064)
    rake+=(at(5)-.5)*(apron?.79:.065)
    lift=apron?.094+.213*at(10):.34+.31*at(10)
    edge=apron?.81:.251+.216*at(21)
  }else if(family===2||family===8){
    // Fragmentation about the remnant impact block or a buried
    // ice raft. Two uneven lobes and an open lee are intentional.
    if(j){
      const a=(at(1)-.5)*2.42
      const d=.86+.74*at(2)+.32*t
      x=side*d*Math.cos(a)
      z=d*Math.sin(a)+.21
    }
    const d=j?.22+.46*at(6):1
    L=d*(.771+.4*at(7))
    W=d*(.448+.473*at(8))
    H=d*(.389+.59*at(9))
    turn=(at(3)-.5)*1.78
    lean=.72*(at(4)-.5)
    rake+=.61*(at(5)-.5)
    lift=.16+.314*at(10)
    edge=.63+.28*at(21)
    if(family===8){
      H*=.287+.627*at(17)
      rake+=.56*(at(5)-.5)
      edge*=1.477
    }
  }else if(column){
    // Joint normals are common to one cooling front. The joint
    // spacing and three staggered ranks share a hexagonal basis.
    const pitch=.724+.291*whole(27)
    const xx=[0,-1,1,-.5,.5,-.5,.5,1.5]
    const zz=[0,0,0,1,1,-1,-1,1]
    const split=whole(39)
    const bend=(whole(40)-.5)*.303
    const dx=j?(at(1)-.5)*.154:0
    const dz=j?(at(2)-.5)*.157:0
    x=(xx[j]+dx+zz[j]*bend)*pitch
    z=(zz[j]*.866025403784439+dz)*pitch
    L=W=pitch*(.416+.123*at(7))
    lean=.393*(whole(24)-.5)+.113*(at(31)-.5)
    rake=.398*(whole(25)-.5)-.327*dip+.063*(at(32)-.5)
    const bench=j?.53+.36*at(9)+.132*xx[j]*(split-.5)-zz[j]*.161:1
    const margin=.347+.653*s.facies
    H=(.643+1.446*whole(23))*margin*bench
    lean+=.212*(split-.5)*zz[j]
    turn=.096*(split-.5)*xx[j]
    lift=.151+.257*margin+.143*at(10)
    edge=.181+.174*at(21)
  }else if(family===4){
    // The quenched face folds outward into a splayed
    // entablature. Short, inclined columns form the scar.
    const spread=.291+.28*whole(23)
    x=side*rank*spread
    if(j)z=(at(1)-.5)*1.247+.29*t
    const d=j?.496+.272*at(6):1
    const strength=.126+.704*s.facies+.17*whole(22)
    L=d*(.271+.258*at(7))
    W=d*(.43+.373*at(8))
    H=d*(.349+strength*(.561+.977*at(9)))
    turn=.45*(at(3)-.5)+.19*x
    lean=.481*x+.699*(at(4)-.5)
    rake+=.123+.92*(at(5)-.5)
    lift=.114+.241*strength+.162*at(10)
    edge=.54+.29*at(21)
  }else if(family===5){
    // Inflation clefts on paired lobes, steepest along
    // the raised spine and thin where the toes spill out.
    const spine=whole(26)<.43+.32*s.facies
    const turn0=.466*(whole(29)-.5)
    if(j){
      x=side*(.644+.277*at(1)+.143*t)
      z=spine?(rank-1.42)*.721+.193*(at(2)-.5):(at(2)-.43)*2.36
    }
    const d=j?.481+.272*at(6):1
    const rise=.19+.516*s.facies+.294*whole(36)
    L=d*(.585+.185*at(7))
    W=d*(1.033+.377*at(8))
    H=d*(.126+rise*(.23+.414*at(9)))
    turn=turn0+.396*(at(3)-.5)
    lean=(spine?.467*x:.17*x)+.197*(at(4)-.5)
    rake+=.383*(at(5)-.5)
    lift=.143+.16*whole(30)+.18*at(10)
    edge=.447+.436*at(21)
  }else if(family===6){
    // The edge of a raft shatters into thinner overlapping
    // shingles. Elevated shards follow the upstream plate.
    if(j){
      x=side*(.416+.184*rank+.178*at(1))
      z=(at(2)-.5)*1.227+.31*t
    }
    const d=j?.431+.251*at(6):1
    const breakage=.331+.488*s.facies+.181*whole(23)
    L=d*(.824+.468*at(7))
    W=d*(.394+.472*at(8))
    H=d*(.119+.305*at(9))
    turn=.814*(at(3)-.5)
    lean=breakage*.68*(at(4)-.5)
    rake+=.093+breakage*(.194+.583*(at(5)-.5))
    lift=.077+.197*at(10)
    edge=.914+.896*at(21)
  }else{
    // Compressive ridging. Paired, splayed keels enclose a
    // pressure seam. The side lobes diminish out toward each end.
    const bank=j&1?1:-1
    x=((j+2)>>2)*(j%4>=2?-1:1)*.84
    z=j?(bank>0?.711:0)+.19*(at(1)-.5):0
    const d=j?.879-.21*Math.abs(x)+.132*at(6):1
    L=d*(.453+.371*at(7))
    W=d*(.139+.217*at(8))
    H=d*(.349+1.736*at(9))*(.428+.572*s.facies)
    turn=.557*(at(3)-.5)+.171*x
    H*=1-.206*Math.abs(x)
    lean=.762*(at(4)-.5)
    rake=bank*(.275+.747*at(5))-.31*dip
    lift=.119+.271*at(10)
    edge=.712+.617*at(21)
  }
  if(s.k>=4){
    // Scree loses coherence when breaking free of the joint faces.
    turn+=1.973*(at(51)-.5)
    H*=.324+.486*at(52)
    lift*=.37+.53*at(53)
    edge*=.74
  }
  const anchor=(x===0&&z===0)?s.up:unit(add(add(scale(s.up,r),s.east,x*s.radius),s.north,z*s.radius))
  const base=(x===0&&z===0)?s.base:r+surfaceHeight(s.id,...anchor)*1e6
  const u=add(scale(s.east,Math.cos(turn)),s.north,Math.sin(turn))
  const v=cross(s.up,u)
  const up=unit(add(add(anchor,u,lean),v,rake))
  const north=unit(cross(up,u)),east=cross(north,up)
  L*=s.radius
  W*=s.radius
  H*=s.radius
  const size=Math.min(s.radius,Math.max(L,W,.621*H))
  const {center,planes}=piece
  piece.size=size
  piece.seed=at(44)
  piece.wear=s.id===4?.43:s.id===3?.76:1
  let face=0
  const cap=(x,y,z,d)=>{
    const a=east[0]*x+north[0]*y+up[0]*z
    const b=east[1]*x+north[1]*y+up[1]*z
    const c=east[2]*x+north[2]*y+up[2]*z
    const m=1/Math.sqrt(a*a+b*b+c*c)
    planes[face++]=a*m;planes[face++]=b*m
    planes[face++]=c*m;planes[face++]=d*m
  }
  cap(0,0,-1,H)
  cap(0,0,1,H*(.804+.196*at(11)))
  if(column){
    for(let i=0;i<6;i++){
      const x=i===0?1:i===3?-1:(i===1||i===5)?.5:-.5
      const y=i===0||i===3?0:(i<3?.866025403784439:-.866025403784439)
      cap(x,y,.065*(at(31+i)-.5),L*(.823+.278*at(13+i)))
      const shell=.546+.497*at(23+i)
      cap(.841*x-.34*y,.841*y+.34*x,1,H*shell+L*.367)
    }
  }else{
    const k=s.id===3?.044:s.id===4?.023:.079
    const tx=(family===7?.251+.456*at(47):.083+.374*at(47))*L/H
    const ty=(family===7?.119+.313*at(48):.062+.33*at(48))*W/H
    cap(1,0,k+tx,L)
    cap(-1,0,-k+tx*.76,L*(.81+.19*at(12)))
    cap(0,1,-k+ty,W)
    cap(0,-1,k+ty*.69,W*(.73+.27*at(13)))
    for(let side=0;side<4;side++){
      const x=side&1?-.762:.762,y=side&2?-.648:.648
      const clip=.459+.431*at(14+side)
      cap(x,y,(at(18+side)-.226)*.421,(.762*L+.648*W)*clip)
    }
    const shear=family===1?.41:family===6?.329:family===7?1.058:family===5?.35:1
    cap(.707*shear,.282*shear,1,H*(.241+.568*at(22))+L*.163)
    cap(-.44*shear,.62*shear,1,H*(.223+.559*at(23))+W*.241)
    cap(-.221*shear,-.733*shear,1,H*(.204+.497*at(24))+W*.072)
    cap(.53,-.42,-.616,H*.359+W*(.17+.318*at(25)))
  }
  // Reach of the fragment as joint.hpp has it: the picture leaves out what touches a cave, so nobody may be stopped by it.
  let reach
  if(column)reach=Math.hypot(1.156*(1.101*L+.033*H),H)
  else{
    const k=s.id===3?.044:s.id===4?.023:.079
    const tx=(family===7?.251+.456*at(47):.083+.374*at(47))*L/H
    const ty=(family===7?.119+.313*at(48):.062+.33*at(48))*W/H
    reach=Math.hypot(L+(k+tx)*H,W+(k+ty)*H,H)
  }
  let rise=H*lift
  for(let i=0;i<planes.length;i+=4){
    const c=-project(planes,i,anchor)
    if(c>0)rise=Math.min(rise,Math.max(0,planes[i+3]-.102*size)/c)
  }
  let seat=H
  for(let i=0;i<planes.length;i+=4)seat=Math.min(seat,planes[i+3]+rise*project(planes,i,anchor))
  const loss=s.id===4?.06021:s.id===3?.1581:.2721
  piece.bevel=Math.min(edge,.76*seat/(loss*size))
  for(let i=0;i<3;i++)center[i]=(base+rise)*anchor[i]
  piece.gone=civHall(s.id,anchor[0],anchor[1],anchor[2],base+rise-r,.5*reach)
}

// A sweep reads all planes of a single fracture before moving to the
// next one. Retain recently encountered shapes and reuse their buffers
// on eviction. Root locations and erosion remain entirely procedural.
const shapes=new Array(1024)
let nextShape=0
function assemble(q,r){
  if(q.pieces)return q.pieces
  if(!q.east)orient(q,r)
  const row=shapes[nextShape]??={owner:null,items:[]}
  nextShape=(nextShape+1)%shapes.length
  if(row.owner)row.owner.pieces=null
  row.owner=q
  for(let i=0;i<q.count;i++){
    const piece=row.items[i]??={center:[0,0,0],planes:new Float64Array(56),size:0,seed:0,wear:0,bevel:1}
    form(q,i,r,piece)
  }
  return q.pieces=row.items
}
// Keep the +/-2 neighbourhood centred on the middle of its cell.
// In one coordinate each omitted raw site lies at least 2.64 cells
// away. Projection to the shell moves it by at most .304 cells and
// the radial test reaches at most 4*.255 cells. A full 1.30 cells
// therefore remain for the query displacement and both chord ends.
const cache=Array.from({length:5},()=>spacing.map(()=>null))
function neighbours(id,k,n,r,margin=0){
  const reach=1.30-margin
  let c=cache[id][k]
  if(!c||c.r!==r)c=cache[id][k]={r,list:[],frames:0,forms:new Array(2048)}
  const s=r/spacing[k]
  const u=n[0]*s,v=n[1]*s,w=n[2]*s
  const stamp=++c.frames
  let oldest=0
  for(let i=0;i<c.list.length;i++){
    const row=c.list[i]
    if(Math.abs(row.u-u)<reach&&Math.abs(row.v-v)<reach&&Math.abs(row.w-w)<reach){
      row.last=stamp
      return row.sites
    }
    if(row.last<c.list[oldest].last)oldest=i
  }
  const x=Math.floor(u),y=Math.floor(v),z=Math.floor(w)
  const sites=[]
  // A raw site lies in [0.14, 0.86]^3 inside its cell. Its distance
  // from that cell's centre is at most sqrt(3)*.36. The centre of a
  // cell containing a valid root must be within .928 cells of the
  // sphere since site() accepts a .304-cell radial deviation.
  const inner=(s-.928)*(s-.928),outer=(s+.928)*(s+.928)
  for(let i=x-2;i<=x+2;i++)for(let j=y-2;j<=y+2;j++)for(let l=z-2;l<=z+2;l++){
    const r2=(i+.5)*(i+.5)+(j+.5)*(j+.5)+(l+.5)*(l+.5)
    if(r2<inner||r2>outer)continue
    const slot=(imul(i,pitchX)^imul(j,pitchY)^imul(l,pitchZ))&2047
    const saved=c.forms[slot]
    if(saved&&saved.i===i&&saved.j===j&&saved.l===l){
      sites.push(saved.q)
      continue
    }
    const q=site(id,k,i,j,l,r)
    if(q){
      c.forms[slot]={i,j,l,q}
      sites.push(q)
    }
  }
  c.list[c.list.length<16?c.list.length:oldest]={u:x+.5,v:y+.5,w:z+.5,sites,last:stamp}
  return sites
}

// The planet-relative hash and C1 interpolation match noise() in simd.hpp.
const ease=t=>t*t*(3-2*t)
const sat=x=>Math.max(0,Math.min(1,x))
const mix=(a,b,t)=>a+(b-a)*t
const node=s=>imul(s^(s>>>15),0x27d4eb2d)/2147483648
function value(x,y,z){
  const i=Math.floor(x),j=Math.floor(y),k=Math.floor(z)
  const u=ease(x-i),v=ease(y-j),w=ease(z-k)
  const s=imul(i,pitchX)+imul(j,pitchY)+imul(k,pitchZ)+0x6412b95f
  const p=mix(mix(node(s),node(s+pitchX),u),mix(node(s+pitchY),node(s+pitchX+pitchY),u),v)
  const q=mix(mix(node(s+pitchZ),node(s+pitchZ+pitchX),u),
              mix(node(s+pitchZ+pitchY),node(s+pitchZ+pitchX+pitchY),u),v)
  return mix(p,q,w)
}
function erosion(piece,x,y,z){
  return piece.bevel*etch(piece,x,y,z)
}
function etch(piece,x,y,z){
  const seed=piece.seed
  x+=3.71*seed
  y+=6.11*seed
  z+=1.31*seed
  const a=value(x*3.27,y*3.27,z*3.27)
  const b=value(x*8.92+.34*a,y*8.92+.28*a,z*8.92-.43*a)
  if(piece.wear<.5){
    const crack=sat(1-10.34*Math.abs(.411*a-.493*b+.149))
    return .014+.031*Math.abs(a)+.0085*Math.abs(b)+.0067*crack*crack
  }
  if(piece.wear<.9){
    const crack=sat(.94-16*Math.abs(a+.35*b))
    const vesicle=ease(sat((-b+.36*a-.21)/.41))
    return .027+.064*sat(.5+.97*a)+.038*vesicle+.029*crack*crack
  }
  const seam=sat(1-8.6*Math.abs(a+.19*b+.061))
  return (.026+.134*sat(.456+.69*a)+.061*sat(.42+.863*b)+.051*seam*seam)*piece.wear
}
const project=(a,i,n)=>a[i]*n[0]+a[i+1]*n[1]+a[i+2]*n[2]
// Resolve the outermost material over one ground column. The convex
// envelope excludes empty columns before evaluating any rock weathering.
// A lower bound on weathering over each interval bounds all its planes.
const heights=new Float64Array(14*2)
function trace(piece,n,p,low,high){
  const inv=1/piece.size,planes=piece.planes
  const inset=(piece.bevel??1)*(piece.wear<.5?.014:piece.wear<.9?.027:.026*piece.wear)*piece.size-1e-8
  for(let i=0,k=0;i<planes.length;i+=4,k+=2){
    const d=project(planes,i,n),bound=planes[i+3]-project(planes,i,p)
    heights[k]=d;heights[k+1]=bound
    if(d>0)high=Math.min(high,(bound-inset)/d)
    else if(d<0)low=Math.max(low,(bound-inset)/d)
    else if(bound<inset)return -Infinity
    if(high<=low)return -Infinity
  }
  // Clip against the weakest possible wear in this interval. If the
  // midpoint is solid, the roof lies on or above it. Otherwise visit
  // the outer range first, including detached tips and thin seams.
  const solve=(a,b)=>{
    const y=.5*(a+b),extent=(b-a)*.5
    const x=(p[0]+n[0]*y)*inv,v=(p[1]+n[1]*y)*inv,z=(p[2]+n[2]*y)*inv
    const e=extent*inv
    const wear=piece.size*(minWear(piece,x,v,z,Math.abs(n[0])*e,Math.abs(n[1])*e,Math.abs(n[2])*e)-1e-11)
    let d=-Infinity
    for(let i=0;i<heights.length;i+=2){
      const slope=heights[i],bound=heights[i+1]
      d=Math.max(d,slope*y-bound)
      if(slope>0)b=Math.min(b,(bound-wear)/slope)
      else if(slope<0)a=Math.max(a,(bound-wear)/slope)
      else if(bound<wear)return -Infinity
      if(a>=b)return -Infinity
    }
    const inside=y>=a&&y<=b&&d+piece.size*erosion(piece,x,v,z)<=0
    // Return a roof only after finding an actual material sample. The
    // reported height is at most 10 micrometres above that sample.
    if(inside&&b-y<=.00001)return b
    if(b-a<5.e-9)return inside?y:-Infinity
    if(inside)return Math.max(y,solve(y,b))
    const mid=.5*(a+b),front=solve(mid,b)
    return front>-Infinity?front:solve(a,mid)
  }
  return solve(low,high)
}

export function outcropHeight(body,direction,bed){
  if(body.id<2||body.id>4)return bed
  const n=unit(direction),r=body.radius*1e6
  if(civHall(body.id,n[0],n[1],n[2],bed*1e6,0,.5))return bed
  // A root within four radii projects by at most .881 cell on the
  // terrace. On the largest tier this is less than 32 m past the
  // exclusion margin of .83 cell + 9 m. The 500 m feather still has
  // weight above .96 there, so site() has rejected every such root.
  if(terraceWeight(body.id,...n)===1)return bed
  let height=bed*1e6
  const origin=scale(n,r)
  for(let k=0;k<spacing.length;k++)for(const q of neighbours(body.id,k,n,r)){
    const dx=origin[0]-q.up[0]*r,dy=origin[1]-q.up[1]*r,dz=origin[2]-q.up[2]*r
    if(dx*dx+dy*dy+dz*dz>16*q.radius*q.radius)continue
    const pieces=assemble(q,r)
    for(let i=0;i<q.count;i++){
      const piece=pieces[i]
      if(piece.gone)continue
      const offset=add(origin,piece.center,-1)
      height=Math.max(height,trace(piece,n,offset,height,1e30))
    }
  }
  return height*1e-6
}


// Interpolation of each lattice value is C1 across cells. Every second
// partial is bounded by 12 (mixed partials by 9). Use the gradient and
// the quadratic remainder to bound a whole small box in one visit.
function noiseBand(x,y,z,ex,ey,ez){
  const i=Math.floor(x),j=Math.floor(y),k=Math.floor(z)
  const u=x-i,v=y-j,w=z-k
  const a=ease(u),b=ease(v),c=ease(w)
  const s=imul(i,pitchX)+imul(j,pitchY)+imul(k,pitchZ)+0x6412b95f
  const l=node(s),r=node(s+pitchX),p=node(s+pitchY),q=node(s+pitchX+pitchY)
  const L=node(s+pitchZ),R=node(s+pitchZ+pitchX),P=node(s+pitchZ+pitchY),Q=node(s+pitchZ+pitchX+pitchY)
  const lo=mix(l,r,a),hi=mix(p,q,a),LO=mix(L,R,a),HI=mix(P,Q,a)
  const h=mix(lo,hi,b),H=mix(LO,HI,b)
  const dx=mix(mix(r-l,q-p,b),mix(R-L,Q-P,b),c)*6*u*(1-u)
  const dy=mix(hi-lo,HI-LO,c)*6*v*(1-v)
  const dz=(H-h)*6*w*(1-w)
  const d=ex+ey+ez
  return [mix(h,H,c),Math.min(2,Math.abs(dx)*ex+Math.abs(dy)*ey+Math.abs(dz)*ez+6*d*d)]
}

// A lower bound on weathering over a rectangle swept by the moving
// vertical. Noise B includes the whole range of its distortion by A.
function minWear(piece,x,y,z,ex,ey,ez){
  x+=3.71*piece.seed;y+=6.11*piece.seed;z+=1.31*piece.seed
  const [a,u]=noiseBand(x*3.27,y*3.27,z*3.27,ex*3.27,ey*3.27,ez*3.27)
  const [b,v]=noiseBand(x*8.92+.34*a,y*8.92+.28*a,z*8.92-.43*a,ex*8.92+.34*u,ey*8.92+.28*u,ez*8.92+.43*u)
  const bevel=piece.bevel??1
  if(piece.wear<.5){
    const c=sat(1-10.34*(Math.abs(.411*a-.493*b+.149)+.411*u+.493*v))
    return bevel*(.014+.031*Math.max(0,Math.abs(a)-u)+.0085*Math.max(0,Math.abs(b)-v)+.0067*c*c)
  }
  if(piece.wear<.9){
    const c=sat(.94-16*(Math.abs(a+.35*b)+u+.35*v))
    const pore=ease(sat((-b-v+.36*(a-u)-.21)/.41))
    return bevel*(.027+.064*sat(.5+.97*(a-u))+.038*pore+.029*c*c)
  }
  const c=sat(1-8.6*(Math.abs(a+.19*b+.061)+u+.19*v))
  return bevel*(.026+.134*sat(.456+.69*(a-u))+.061*sat(.42+.863*(b-v))+.051*c*c)*piece.wear
}

// The fourteen halfspaces are projected once for each synchronous cast.
const clipped=new Float64Array(14*3)

// Parameterize every radial column of the chord exactly in one plane.
// With r = |start| and up = start/r, a point is
// start + step*w + up*y = (start + step*t)*(1+y/r).
// The time t is w/(1+y/r). Shear out the radial motion, leaving only
// the lateral increment for the erosion range. A straight radial climb
// then sees exactly its own support instead of a swept slab.
function columnInterval(piece,start,step,up,length,first,r,floor){
  const p=add(start,piece.center,-1),planes=piece.planes
  const rate=dot(step,up),track=add(step,up,-rate)
  const width=Math.sqrt(dot(track,track))
  // A nearly radial climb can stay micrometres from one grazing fin
  // for several steps. Refine its vertical interval before stopping it.
  const tolerance=width<.0005 ? .05e-6 : 3e-6
  const inv=1/piece.size
  const min=(piece.bevel??1)*(piece.wear<.5?.014:piece.wear<.9?.027:.026*piece.wear)
  let low=0,high=Infinity
  const clip=(v,h)=>{
    if(v>0)high=Math.min(high,h/v)
    else if(v<0)low=Math.max(low,h/v)
    else if(h<0)return false
    return high>low
  }
  const inset=piece.size*min-1e-8
  for(let i=0,k=0;i<planes.length;i+=4,k+=3){
    clipped[k]=project(planes,i,up)
    clipped[k+1]=project(planes,i,track)
    clipped[k+2]=planes[i+3]-project(planes,i,p)
  }
  for(let i=0;i<clipped.length;i+=3){
    const m=clipped[i]
    if(m<0)continue
    const v=clipped[i+1],h=clipped[i+2]-inset
    const along=v+m*rate
    if(!clip(along,h+m*floor)||!clip(along*first+m*r,(h+m*r)*first))return first
    for(let j=0;j<clipped.length;j+=3){
      const n=clipped[j]
      if(n>=0)continue
      if(!clip(clipped[j+1]*m-v*n,(clipped[j+2]-inset)*m-h*n))return first
    }
  }
  if(!(first>0&&high>low))return first
  // Resolve the time interval before seeking a downstream root.
  // A vertical split only needs to prove that a height is possible.
  // The earlier half always gets first refusal, including a grazing tip.
  if(low===0&&trace(piece,up,p,-1.33,1.e30)>-1.33)return 0
  let roof
  const possible=(lo,hi,bottom,top)=>{
    if(hi<=lo)return false
    const mid=.5*(lo+hi),d=.5*(hi-lo)
    const lift=rate*(rate>=0?lo:hi)
    bottom=Math.max(bottom,lift-floor,lo*(r/first+rate)-r)
    for(let i=0;i<clipped.length;i+=3){
      const a=clipped[i],b=clipped[i+1]
      const h=clipped[i+2]-inset-b*mid+Math.abs(b)*d
      if(a>0)top=Math.min(top,h/a)
      else if(a<0)bottom=Math.max(bottom,h/a)
      else if(h<0)return false
      if(top<=bottom)return false
    }
    const early=lo/(1+(top-lift)/r)
    if(early>=first)return false
    if(roof===undefined)roof=top-lift
    const y=.5*(bottom+top),h=.5*(top-bottom)
    const x=(p[0]+track[0]*mid+up[0]*y)*inv
    const v=(p[1]+track[1]*mid+up[1]*y)*inv
    const z=(p[2]+track[2]*mid+up[2]*y)*inv
    const ex=(Math.abs(track[0])*d+Math.abs(up[0])*h)*inv
    const ey=(Math.abs(track[1])*d+Math.abs(up[1])*h)*inv
    const ez=(Math.abs(track[2])*d+Math.abs(up[2])*h)*inv
    const wear=minWear(piece,x,v,z,ex,ey,ez)-1e-11
    let dist=-Infinity
    for(let i=0;i<clipped.length;i+=3){
      const q=clipped[i]*y+clipped[i+1]*mid-clipped[i+2]
      const extent=Math.abs(clipped[i+1])*d+Math.abs(clipped[i])*h
      if(q+wear*piece.size>extent)return false
      dist=Math.max(dist,q)
    }
    const w=width*d
    if(h<=Math.max(w,tolerance)||dist*inv+erosion(piece,x,v,z)<=0)return true
    return possible(lo,hi,bottom,y)||possible(lo,hi,y,top)
  }
  const seek=(lo,hi)=>{
    if(!possible(lo,hi,-Infinity,Infinity))return false
    if((hi-lo)*length<=.00016){
      first=Math.min(first,lo/(1+roof/r))
      return true
    }
    const mid=.5*(lo+hi)
    return seek(lo,mid)||seek(mid,hi)
  }
  seek(low,high)
  return first
}


// A long low pass can cross many rows of fine gravel. Enumerate the
// cells cut by the possible root tube once along its longest axis.
// Projection displaces a seeded root by at most .304 cell, jitter by
// .36 per component and its maximum support radius is 4*.255 cells.
function sweepSites(id,k,r,a,v,sag,visit){
  const cell=spacing[k],s=r/cell
  const av=Math.abs(v[0]),bv=Math.abs(v[1]),cv=Math.abs(v[2])
  const axis=av>bv?(av>cv?0:2):(bv>cv?1:2)
  const b=(axis+1)%3,c=(axis+2)%3
  const x=a[axis]/cell-.5,y=a[b]/cell-.5,z=a[c]/cell-.5
  const u=v[axis]/cell,w=v[b]/cell,m=v[c]/cell
  const reach=1.685+sag/cell
  const i0=Math.ceil(x+Math.min(0,u)-reach),i1=Math.floor(x+Math.max(0,u)+reach)
  const inner=(s-.928)*(s-.928),outer=(s+.928)*(s+.928)
  let data=cache[id][k]
  if(!data||data.r!==r)data=cache[id][k]={r,list:[],frames:0,forms:new Array(2048)}
  const forms=data.forms,idx=[0,0,0]
  for(let i=i0;i<=i1;i++){
    const t=(i-x)/u,d=reach/Math.abs(u)
    const lo=Math.max(0,t-d),hi=Math.min(1,t+d)
    const j0=Math.ceil(y+w*(w<0?hi:lo)-reach),j1=Math.floor(y+w*(w<0?lo:hi)+reach)
    const z0=Math.ceil(z+m*(m<0?hi:lo)-reach),z1=Math.floor(z+m*(m<0?lo:hi)+reach)
    idx[axis]=i
    for(let j=j0;j<=j1;j++){
      const ij=(i+.5)*(i+.5)+(j+.5)*(j+.5)
      idx[b]=j
      for(let l=z0;l<=z1;l++){
        const d2=ij+(l+.5)*(l+.5)
        if(d2<inner||d2>outer)continue
        idx[c]=l
        const I=idx[0],J=idx[1],L=idx[2]
        const slot=(imul(I,pitchX)^imul(J,pitchY)^imul(L,pitchZ))&2047
        const saved=forms[slot]
        if(saved&&saved.i===I&&saved.j===J&&saved.l===L){visit(saved.q);continue}
        const q=site(id,k,I,J,L,r)
        if(q){forms[slot]={i:I,j:J,l:L,q};visit(q)}
      }
    }
  }
}


// An exposed fin can be narrower than a single step even when its tip
// is several metres above the far side. Broad projections below use
// metres. Return a fraction of the current simulation interval.
export function outcropSweep(body,origin,delta,clearance){
  if(body.id<2||body.id>4)return 1
  const start=scale(origin,1e6),step=scale(delta,1e6)
  const length=Math.sqrt(dot(step,step))
  if(length<1e-7)return 1
  const up=unit(start),r=body.radius*1e6
  const end=add(start,step)
  const a=scale(up,r),u=unit(end),v=add(scale(u,r),a,-1)
  // Whoever flies is measured at his feet, 1.85 m under his eye.
  if(civHall(body.id,...up,Math.sqrt(dot(start,start))-r-1.85,0,.5)||civHall(body.id,...u,Math.sqrt(dot(end,end))-r-1.85,0,.5))return 1
  if(terraceWeight(body.id,...up)===1&&terraceWeight(body.id,...u)===1)return 1
  const width=Math.sqrt(dot(v,v))
  const inverse=1/Math.max(1.e-20,dot(v,v))
  const sag=width*width/(4*r)+.0001
  const distance=Math.sqrt(dot(start,start))
  const foot=add(start,step,sat(-dot(start,step)/(length*length)))
  const floor=1.33*distance/Math.max(1,Math.sqrt(dot(foot,foot)))
  let first=1
  for(let k=0;k<=6;k++){
    const cell=spacing[k]
    // A long high pass only needs the tiers large enough to intersect
    // it. The bed profile independently searches rising terrain.
    if(width>cell*16&&clearance>Math.max(3,cell*3))continue
    if(width>1.46*cell&&width<=cell*1024&&sag<cell){
      sweepSites(body.id,k,r,a,v,sag,q=>{
        const d=add(scale(q.up,r),a,-1)
        const t=sat(dot(d,v)*inverse)
        const lateral=add(d,v,-t),extent=4*q.radius+sag
        if(dot(lateral,lateral)>extent*extent)return
        const pieces=assemble(q,r)
        for(let j=0;j<q.count;j++)if(!pieces[j].gone)first=columnInterval(pieces[j],start,step,up,length,first,distance,floor)
      })
      continue
    }
    const parts=Math.min(32,Math.max(1,Math.ceil(width/(1.46*cell))))
    const margin=(width/(2*parts)+sag)/cell
    for(let i=0;i<parts;i++){
      const mid=unit(add(a,v,(i+.5)/parts))
      for(const q of neighbours(body.id,k,mid,r,margin)){
        const d=add(scale(q.up,r),a,-1)
        const t=sat(dot(d,v)*inverse)
        if((i&&t<i/parts)||t>(i+1)/parts)continue
        const lateral=add(d,v,-t),extent=4*q.radius+sag
        if(dot(lateral,lateral)>extent*extent)continue
        const pieces=assemble(q,r)
        for(let j=0;j<q.count;j++)if(!pieces[j].gone)first=columnInterval(pieces[j],start,step,up,length,first,distance,floor)
      }
    }
  }
  return first
}

// Preserve sideways control against steep overhangs. A wall is the
// projection of a solid taller than the local step budget. Limit only the
// inward component of velocity, then let suspension handle low obstacles.
export function slideOutcrops(p,before,body,dt){
  if(!(dt>0)||p.mode!=='manual'||body.id<2||body.id>4)return
  const meters=(a,b)=>scale(add(a,b,-1),1e6)
  const length=a=>Math.sqrt(dot(a,a))
  const origin=meters(before,body.pos)
  const normal=unit(origin)
  const delta=meters(p.pos,before)
  const vertical=dot(delta,normal)
  const lateral=add(delta,normal,-vertical)
  const step=length(lateral)
  if(step<1e-8)return
  // During a fast descent a shelf can rise through almost the entire
  // clearance in one tick. Test the projected wall at a fraction of the
  // current sink distance. Leave level passes and low steps untouched.
  const buffer=p.autoLevel===false?0:Math.min(.52*Math.max(0,(p.agl??0)*1e6-8),.24*Math.max(0,-vertical/dt-4))
  const start=length(origin)-body.radius*1e6-1.85-buffer
  const tangent=scale(lateral,1/step)
  const edge=t=>add(origin,tangent,t)
  const pass=t=>start+.013+Math.min(.671*t,.183)+Math.max(0,vertical)*Math.min(1,t/step)
  const blocked=t=>{
    const feet=pass(t)
    return outcropHeight(body,edge(t),feet*1e-6)*1e6>feet+1e-5
  }
  const reach=step+Math.min(2.4+.64*buffer,step*.185/dt)
  let a=0,b=0
  if(blocked(step))b=step
  else{
    a=step
    for(const f of [.28,.58,1]){
      const t=step+(reach-step)*f
      if(blocked(t)){b=t;break}
      a=t
    }
    if(!b)return
  }
  for(let i=0;i<8;i++){
    const t=(a+b)*.5
    if(blocked(t))b=t
    else a=t
  }
  const side=cross(normal,tangent)
  const eps=Math.min(.29,.067+.36*step)
  const center=edge(b)
  const h=pass(b)-.047
  const slope=v=>{
    const at=t=>Math.min(.37,outcropHeight(body,add(center,v,t),h*1e-6)*1e6-h)
    return at(eps)-at(-eps)
  }
  const dx=Math.max(.026,slope(tangent)),dy=slope(side)
  const inward=unit(add(scale(tangent,dx),side,dy))
  const response=-Math.expm1(-(8.7+Math.min(16,step/dt*.29))*dt)
  const into=dot(lateral,inward)
  const excess=into*(1-Math.min(1,a*response/step))
  if(excess<1e-10)return
  const velocity=dot(p.velocity,inward)
  const correction=Math.max(0,velocity-(into-excess)*1e-6/dt)
  p.velocity=add(p.velocity,inward,-correction)
  let proposed=add(delta,inward,-excess)
  const feet=start+.019+Math.min(.631*step,.181)+Math.max(0,vertical)
  if(outcropHeight(body,add(origin,proposed),feet*1e-6)*1e6>feet+1e-5){
    // A concave corner can intersect both supporting planes at once.
    proposed=scale(normal,vertical)
    p.velocity=scale(normal,dot(normal,p.velocity))
  }
  p.pos=add(before,proposed,1e-6)
}
