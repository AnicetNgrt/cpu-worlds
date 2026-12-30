import {paleoterrain,records as paleoRecords} from "./paleo.mjs"
import {riftBed} from './vault.mjs'
import {clearedBoulder} from './boulder-sites.mjs'
import {rise,sand,brooks,cinder,terrainContact} from './landforms.mjs'
import {seaIce,iceOn} from './banquise.mjs'
import * as ice from './ice-plates.mjs'
import {terraceHeight,terraces} from "./terrace.mjs"
import {solid} from './plate-store.mjs'
import {incision} from './incision.mjs'
import {raiseIsle} from './isles.mjs'
import {erosion,parentSlope} from './fan.mjs'
import {generate,steer,sample as adjust} from './lithosphere.mjs'
// Deterministic collision surface. Distances inside the field are metres.
const continental=[1,.59,.16,.03]
const wavelength=[-0.252, -0.078, 93700.0, 36810.0, 14960.0, 5610.0, 1734.0, 516.0, 134.0, 30.0, 7.53, 1.85, 0.432, 0.098, 0.021, 0.0046, 0.0011]
const relief=[[0.79, 1.19, 0.67, 0.91, 0.208, 0.51, 0.469, 0.637, 0.817, 0.939, 0.834, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0], [0.99, 1.0, 1.85, 1.0, 1.0, 0.399, 0.892, 0.816, 0.88, 0.976, 0.886, 0.829, 1.0, 1.0, 1.0, 1.0, 1.0], [1.0, 1.02, 1.257, 1.35, 0.61, 0.963, 0.63, 0.818, 0.61, 0.813, 0.79, 0.717, 0.91, 0.906, 0.87, 0.96, 1.0]]
const height=[2400.0, 1340.0, 966.0, 1170.0, 2380.0, 1420.0, 469.0, 120.0, 20.2, 3.8, 1.18, 0.221, 0.044, 0.0087, 0.00183, 0.000376, 8.7e-05]
const types=[[0, 0, 1, 0, 5, 5, 1, 8, 7, 0, 3, 2, 7, 3, 0, 1, 0], [0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 0, 0, 0, 0], [14, 9, -6, 10, -7, 11, -8, 15, 16, -9, 17, 12, 18, 3, 12, 3, 0], [0, 5, 13, 1, 6, 13, 8, 1, 13, 8, 7, 1, 1, 7, 3, 1, 0], [0, -1, 1, 5, -4, 8, -3, 1, -5, 8, 1, 8, 1, 0, 8, 0, 1]]
const planets=[[10, 7590, 7790, 6420], [16, 7720, -1, 2116], [1.42, 7550, -1, 4609], [14, 7700, -1, 11481], [11, 7900, -1, 732]]
const basis=[[0.2878925631583, -0.57207160879526, 0.76801819411297, -0.9021586268521, -0.43106588647778, 0.01708840283515, 0.32129065357472, -0.69779386349088, -0.6402], [0.17954066234552, -0.13295834409638, 0.97472418114033, 0.9354849648221, -0.2834701378781, -0.21098000266177, 0.30435674981232, 0.94971930572487, 0.07348611554], [0.40075496214664, 0.72840418688264, 0.55571827471002, -0.74338888344698, 0.61305455727659, -0.26746416165508, -0.53550763606348, -0.3059271977681, 0.78717223108], [0.19247199614538, -0.69143159782712, 0.69633101053023, -0.44174200533169, -0.69468429425524, -0.56769510482356, 0.87625255002502, -0.19833324693892, -0.43914165338], [0.74825693991354, 0.31656446133469, 0.58300814204529, 0.37368560149076, 0.52500688246185, -0.76467433892225, -0.54815200730245, 0.79003462910658, 0.27454446216], [-0.95817004286699, -0.25794961515275, 0.12398453530508, -0.28320238067054, 0.91707884601196, -0.28064711254511, -0.04131077988617, -0.30402037142257, -0.9517694223], [0.66216841758522, -0.72876756690229, 0.17444431829097, -0.06512362819538, -0.28787739437553, -0.95545042721128, 0.74651985894774, 0.62130865054244, -0.23808330676], [0.02139770116941, 0.99860854030748, -0.04819877186856, -0.47695491930409, -0.03217387574863, -0.87833868562812, -0.87866725404802, 0.04178307006773, 0.47560280878], [-0.83140805540057, -0.52251252923417, -0.18905370191656, -0.30361167138836, 0.71212946460159, -0.63300203683955, 0.4653822068062, -0.46888408209233, -0.75071107568], [0.86505475113476, 0.01604570356425, -0.50142079427992, -0.5000816801913, -0.05207661420178, -0.86441097829119, -0.03998237957181, 0.9985141769902, -0.03702496014], [-0.854299138836, 0.1109258008493, -0.50780749117161, 0.21052425951609, -0.81940118591107, -0.53316154463983, -0.47523943180177, -0.56238524450191, 0.6766611554], [-0.38860011748377, -0.59757100849953, -0.70135500175907, -0.40299116512103, 0.79474214805178, -0.45385354349662, 0.82860610034322, 0.10627232899914, -0.54965272906], [0.06513579254626, 0.36087765163689, -0.93033577222335, -0.58799428552452, -0.73938780159604, -0.32797621718882, -0.80623820842223, 0.56839510852929, 0.16403338648], [0.08538148571533, -0.87495911436277, -0.4766094313907, 0.99108513543407, 0.12368641250529, -0.04951692320006, 0.102275394004, -0.46813269438813, 0.87771950202], [-0.28735370061819, -0.23267530470122, -0.92913403410016, -0.83400871149055, 0.53780811257346, 0.12325543885787, 0.47101732441483, 0.81032378505901, -0.34859438244], [-0.21823401908654, -0.44432593893632, -0.86887765128451, 0.40329995930909, -0.85181540799691, 0.33430473152552, -0.88866363475424, -0.27746165624717, 0.3650917331], [-0.4012674822435, 0.81467172872828, -0.41868171933444, 0.79205408108641, 0.53818984450875, 0.28810071832957, 0.46003775967666, -0.21601311459847, -0.86122215136]]
const imul=Math.imul
const dX=501125321,dY=1136930381,dZ=1720413743
const unit=1/2147483648
const hash=q=>imul(q^(q>>>15),0x27d4eb2d)*unit
const lerp=(a,b,t)=>a+(b-a)*t
const clamp=x=>Math.max(0,Math.min(1,x))
const ease=x=>x*x*(3-2*x)
function wave(v){
  const x=v-Math.floor(v+.5)
  const f=x*(8-16*Math.abs(x))
  return f*(.775+.225*Math.abs(f))
}
// Superposed non-commensurate displacement modes in the same body
// chart as render/fracture.hpp. The wave primitive is C1 across periods.
const basement=[
  [.293127161,-.286393831,.083252711],
  [-.157382911,.268299357,.382933757],
  [-.342923833,-.176534893,-.306471881],
  [.261396733,.397113113,-.167281987],
  [-.214673587,.424318291,.158335637],
  [.467148643,-.182173781,-.341275583],
  [.027924371,-.081131671,.573312163],
  [-.249171643,-.394412713,.237171969],
]
// Cinder's secondary crater trains. Keep profiles and compact support
// identical to render/fragments.hpp, including the tangent-plane tilt.
function train(kind,a,b,c,d,x,y,z,nx,ny,nz){
  const du=x-.5-.074*a,dv=y-.5-.074*b,dw=z-.5-.074*c
  const plane=du*nx+dv*ny+dw*nz,normal=Math.abs(plane)
  const u=du-plane*nx,v=dv-plane*ny,w=dw-plane*nz
  const rr=u*u+v*v+w*w
  if(rr>=.1156||normal>=.233)return 0
  const fade=ease(clamp((normal-.151)*(1/(.233-.151))))
  const nx0=c*ny-b*nz,ny0=a*nz-c*nx,nz0=b*nx-a*ny
  const pr=nx0*nx0+ny0*ny0+nz0*nz0
  const inv=1/Math.sqrt(pr+.0036)
  const along=(u*nx0+v*ny0+w*nz0)*inv,cross2=rr-along*along
  const gain=kind===15?6.75039246:kind===16?8.1199413:kind===17?7.65150591:9.81818182
  let height=0
  const strike=(offset,radius,aspect,depth,energy)=>{
    const dx=along-offset,scale=1/(radius*radius)
    const q=(cross2+aspect*dx*dx)*scale
    const pit=clamp(1-q),band=q-.934,rim=clamp(1-1.39*band*band)
    const mag=energy*radius*depth*gain
    height+=mag*(.189*rim*rim-pit*pit)
  }
  const clean=.83+.17*c
  const split=clean*clamp(pr*9.3)*clamp(.2+1.6*b)
  strike(0,.122+.038*a+.016*d,.89+.163*d,.305+.062*d,clean)
  strike(.161+.032*a,.053+.015*b+.008*c,.775+.096*c,.234+.043*a,split)
  strike(-.212+.022*b,.045+.011*d,.816-.147*c,.196+.038*b,split)
  return height*(1-fade)
}

function crater(kind,a,b,c,d,x,y,z,nx,ny,nz){
  const pivot=kind===14?.083:.132
  const du=x-.5-pivot*a,dv=y-.5-pivot*b,dw=z-.5-pivot*c
  const plane=du*nx+dv*ny+dw*nz
  const u=du-plane*nx,v=dv-plane*ny,w=dw-plane*nz
  const scale=kind===14?5.36+1.12*d:kind===13?5.19+.43*d:(5.09+1.49*d)/.55
  let r2=(u*u+v*v+w*w)*scale*scale
  const ap=Math.abs(plane)
  if(r2>=3.28||ap>=.183)return 0
  const ramp=(q,i,j)=>ease(clamp((q-i)*(1/(j-i))))
  const weight=1-ramp(ap,.064,.183),support=1-(kind===14?ramp(r2,1.93,2.41):ramp(r2,2.1,3.28))
  if(kind===13){
    const r=Math.sqrt(r2+.0064)
    const flank=clamp(1-.77*r)
    const apron=1-ramp(r2,1.41,1.97)
    const caldera=1-ramp(r2,.012,.067)
    const cone=1.98*flank*flank
    const base=cone+(.56-cone)*caldera
    return base*(.84+.16*c)*apron*weight
  }
  const left=(u*a+v*b+w*c)*scale,right=(u*c-v*a+w*b)*scale
  const lip=left-.217*d,scarp=right-.11*c
  const slip=Math.sqrt(.0036+lip*lip),scree=Math.sqrt(.0051+scarp*scarp)
  const wear=.171*(slip-.346)-.133*(scree-.327)+.117*left
  r2*=1+wear*(1-ramp(r2,1.04,1.823))
  let bowl
  if(kind===9||kind===10||kind===14){
    const peak=kind===14?.137:kind===9?.571:.247
    bowl=.731*ramp(r2,.184,.951)+.118*ramp(r2,.319,.458)+.151*ramp(r2,.57,.773)-1+peak*(1-ramp(r2,0,.068))
  }else{
    const q=clamp(1-r2);bowl=-q*q
  }
  const m=r2-1,r=1+.5*(m+Math.sqrt(m*m+.0025))
  const deposit=1/(r*Math.sqrt(r))
  const depth=kind===14?1.341:kind===9?1.77:kind===10?.921:kind===11?.313:.195
  const crest=kind===14?.296:kind===9?.493:kind===10?.283:kind===11?.097:.054
  const maturity=(.84+.16*c)*(1-.18*d)
  return (depth*bowl+crest*ramp(r2,.57,1.016)*deposit)*maturity*support*weight
}

// Nearest and second-nearest vertices on each of two offset lattices.
// Their radial support, value and derivatives match render/arete.hpp.
function crest(seed,x,y,z,grad=null,province=false){
  let value=0,weight=0,du=0,dv=0,dw=0,gu=0,gv=0,gw=0
  for(let grid=0;grid<2;grid++){
    const i=grid?.5:+(x>.5),j=grid?.5:+(y>.5),k=grid?.5:+(z>.5)
    let u=x-i,v=y-j,w=z-k
    let key=grid?seed+0x68281ff5:seed+i*dX+j*dY+k*dZ
    for(let n=0;n<2;n++){
      if(n){
        const a=Math.abs(u),b=Math.abs(v),c=Math.abs(w)
        if(a>b&&a>c){
          const d=u<0?-1:1;u-=d;key+=d*dX
        }else if(b>c){
          const d=v<0?-1:1;v-=d;key+=d*dY
        }else{
          const d=w<0?-1:1;w-=d;key+=d*dZ
        }
      }
      const m=Math.max(0,(.5-u*u)-(v*v+w*w))
      if(!m)continue
      let h=imul(key^(key>>>16),0x7feb352d)
      h=imul(h^(h>>>15),0x846ca68b)
      h=h^(h>>>16)
      const base=.71*((h&255)-127.5)/128
      const ax=.91*(((h>>>8)&255)-127.5)/128
      const ay=.91*(((h>>>16)&255)-127.5)/128
      const az=.91*((h>>>24)-127.5)/128
      const f=m*m,q=base+u*ax+v*ay+w*az
      value+=q*f;weight+=f
      if(grad){
        const a=-4*m*u,b=-4*m*v,c=-4*m*w
        du=du+a*q+f*ax;dv=dv+b*q+f*ay;dw=dw+c*q+f*az
        gu+=a;gv+=b;gw+=c
      }
    }
  }
  const inv=1/weight,v=value*inv
  if(province===2)return v
  if(province){
    if(grad){
      const scale=inv*.434
      grad[0]=(du-v*gu)*scale;grad[1]=(dv-v*gv)*scale;grad[2]=(dw-v*gw)*scale
    }
    return .0887+.434*v
  }
  const u=v-0.098,h=Math.sqrt(u*u+.0016)
  if(grad){
    const scale=inv*(0.455-0.887*u/h)
    grad[0]=(du-v*gu)*scale;grad[1]=(dv-v*gv)*scale;grad[2]=(dw-v*gw)*scale
  }
  return 0.328+0.455*v-0.887*h
}
// Excavation preserves Ravel's measured grading inside the survey.
function ravelSurvey(x,y,z){
  const q=terraces[0]
  x-=q.up[0]*q.radius;y-=q.up[1]*q.radius;z-=q.up[2]*q.radius
  const square=x*x+y*y+z*z
  if(square>=8000*8000)return 0
  if(square<=3200*3200)return 1
  const t=(8000-Math.sqrt(square))/4800
  return t*t*(3-2*t)
}
// Same value and support as talus::slide in render/scarps.hpp.
function adjustedBlock(a,b,c,d,e,f,g,h,x,y,z,block){
  const band=.03125
  if(Math.abs(x-.5)<=.5-band&&Math.abs(y-.5)<=.5-band&&Math.abs(z-.5)<=.5-band&&
      Math.abs(x-y)>=band&&Math.abs(y-z)>=band&&Math.abs(z-x)>=band)return block
  const edge=x=>{
    const d=Math.min(x,1-x),s=clamp(1-d*(1/band))
    return x-((x>.5?-1:1)*d*s)*(s*s)
  }
  const meet=(x,y)=>{
    const t=x+y,end=clamp((t*(2-t))*(.25/band)),width=(band*end)*(2-end)
    const s=clamp(1-Math.abs(x-y)/(width||1))
    return Math.min(x,y)-(width*(1/6)*(s*s))*s
  }
  const i=edge(x),j=edge(y),k=edge(z),ij=meet(i,j)
  const u=b-a,v=c-a,w=e-a,uv=(d-c)-u,uw=(f-e)-u,vw=(g-e)-v,uvw=(h-g)-(f-e)-uv
  return a+u*i+v*j+w*k+uv*ij+uw*meet(i,k)+vw*meet(j,k)+uvw*meet(ij,k)
}

function octave(type,seed,u,v,w,nx,ny,nz,gain=0,province=false,preserved=0,block=false,mantle=null){
  const i=Math.floor(u),j=Math.floor(v),k=Math.floor(w)
  const x=u-i,y=v-j,z=w-k
  const p=(imul(i,dX)+imul(j,dY)+imul(k,dZ)+seed)|0
  if((type===5||province)&&gain===1)return crest(p,x,y,z,null,province)
  const a=hash(p),b=hash((p+dX)|0),c=hash((p+dY)|0),d=hash((p+dX+dY)|0)
  if(type>=15){
    let r=0
    if(preserved<1){
      // Independent, planet-fixed BCC carrier beneath the impact trains.
      const a=u*0.722,b=v*0.722,c=w*0.722
      const i=Math.floor(a),j=Math.floor(b),k=Math.floor(c)
      const key=(imul(i,dX)+imul(j,dY)+imul(k,dZ)+seed+0x3a0c57b9)|0
      r=crest(key,a-i,b-j,c-k,null,2)*0.894
    }
    if(preserved){
      let sum=0,shift=0
      for(let i=0;i<8;i++){
        const row=basement[i]
        const f=wave(u*row[0]+v*row[1]+w*row[2]+(i>=4?shift:0))
        sum+=f
        if(i===3)shift=.071*sum
      }
      const old=0.164*sum
      r=preserved===1?old:r+preserved*(old-r)
    }
    const base=type===16?.53-1.42*Math.sqrt(.0025+r*r):
      type===17?.14+.68*r-.54*Math.sqrt(.0009+r*r):r
    return train(type,a,b,c,d,x,y,z,nx,ny,nz)+base
  }
  if(type===14)return crater(type,a,b,c,d,x,y,z,nx,ny,nz)+.948*octave(0,seed,u,v,w)
  if(type>=9)return crater(type,a,b,c,d,x,y,z,nx,ny,nz)
  if(type===3||type===4){
    const scale=type===4 ? 3.78+.62*d : 5.29+1.91*d
    let dx=(x-.5-.17*a)*scale
    let dy=(y-.5-.17*b)*scale
    const dz=(z-.5-.17*c)*scale
    if(block){
      if(clearedBoulder&&clearedBoulder(i,j,k))return 0
      // Same volume-preserving fault and lateral shear as Breakplane.
      const mx=.327+.85*(1-Math.abs(a))+.61*(1+d)
      const my=.321+.73*(1-Math.abs(b))+.50*(1+d)
      const along=mx*(.50*b),cross=mx*(.35*c),fold=mx*(.39*d)
      const offset=.437*(c-b)
      dy=dy+(my*a)*dz
      const hinge=dz+.35*dy+offset
      dx=dx+along*dy+cross*dz+fold*(Math.abs(hinge)-Math.abs(offset))
      const A=Math.abs(dx),B=Math.abs(dy),C=Math.abs(dz)
      const r=.954192*(.42*(A+B+C)+.58*Math.max(A,B,C)-.10*Math.min(A,B,C))
      const q=Math.max(0,1-r*r)
      return q*q*(3.267938+q*(-2.995876+.727938*q))*(.71-.29*d)
    }
    const facet=type===4 ? 0 : .29*Math.abs(.63*dx+.79*dy-.32*dz)+.18*Math.abs(.71*dz-.47*dx+.21*dy)
    const q=clamp(1-dx*dx-dy*dy-dz*dz-facet)
    if(type===4)return q*(3.46-q*4.31)
    return q*(1.54-.54*q)*(.71-.29*d)
  }
  const h0=lerp(lerp(a,b,ease(x)),lerp(c,d,ease(x)),ease(y))
  const e=hash((p+dZ)|0),f=hash((p+dX+dZ)|0)
  const g=hash((p+dY+dZ)|0),h=hash((p+dX+dY+dZ)|0)
  const h1=lerp(lerp(e,f,ease(x)),lerp(g,h,ease(x)),ease(y))
  const value=lerp(h0,h1,ease(z))
  if(type<=-3){
    // Identical tetrahedra, support and stress to render/shelves.hpp.
    const tx=x>y?(x>z?b-a:f-e):(x>z?d-c:h-g)
    const ty=x>y?(y>z?d-b:h-f):(y>z?c-a:g-e)
    const tz=x>z?(y>z?h-d:f-b):(y>z?g-c:e-a)
    let block=a+x*tx+y*ty+z*tz
    if(type===-8){
      const current=adjustedBlock(a,b,c,d,e,f,g,h,x,y,z,block)
      const exposure=terraceExposure(2,nx,ny,nz)
      block=exposure===1?current:block+exposure*(current-block)
    }
    if(type<=-6){
      const sharp=type===-6?.055:type===-7?.127:type===-8?.311:.713
      const q=value+(block-value)*sharp
      const stress=ease(clamp(.381+1.784*(block-value)+.173*value))
      const ramp=(t,a,b)=>ease(clamp((t-a)*(1/(b-a))))
      if(type===-6){
        const t=Math.abs(q+.267)
        const wall=ramp(t,.0034,.0211),bench=ramp(t,.0093,.0159),roof=ramp(t,.0159,.0387)
        const pit=1-(.607*wall+.233*bench+.16*roof)
        return .986*q-(.044+.793*stress)*pit
      }
      if(type===-7){
        const step=ramp(q,.324,.399)-ramp(q,.399,.675)
        return .749*q-.539*Math.sqrt(.0016+q*q)+.129+(.029+.467*stress)*step
      }
      if(type===-8){
        const apron=ramp(q,.422,.523)-ramp(q,.523,.887)
        return .558-1.527*Math.sqrt(.0016+q*q)-(.073+.311*stress)*apron
      }
      const flank=ramp(q,-.218,-.141)-.55
      return .609*q-.452*Math.sqrt(.0025+q*q)+.109+(.057+.271*stress)*flank
    }
    const sharp=type===-5?0.897:type===-4?0.772:0.691
    const q=value+(block-value)*sharp
    const stress=ease(clamp(.476+.197*value+3.127*(block-value)))
    if(type===-3){
      const wall=ease(clamp(.514+q*4.82))-.43
      const u=(q-.071)*(1/.114),v=(q+.069)*(1/.081)
      const lip=clamp(1-u*u),cut=clamp(1-v*v)
      return .371*q+(.173+.477*stress)*wall+.111*lip*lip-(.023+.129*stress)*cut*cut-.042
    }
    if(type===-4){
      const u=(q-.089)*(1/.113),v=(q+.127)*(1/.136),w=(q-.014)*(1/.079)
      const crest=clamp(1-u*u),rim=clamp(1-v*v),cut=clamp(1-w*w)
      return .404*q+.149*crest*crest+.121*rim*rim-(.062+.523*stress)*cut*cut
    }
    const slab=ease(clamp(.53+q*4.85))-.51
    const u=(q+.072-.147*stress)*(1/.081)
    const rift=clamp(1-u*u)
    return .466*q+.367*slab-(.019+.237*stress)*rift*rift
  }
  if(type===-2){
    const nx=.71*a+.24,ny=.76*b-.14,nz=.83*c+.09
    const dx=x-.5,dy=y-.5,dz=z-.5
    const radius=4.11*(dx*dx+dy*dy+dz*dz)
    const end=ease(clamp(1-radius))
    const p=dx*nx+dy*ny+dz*nz+.132*d+.27*dx*dz
    const dist=Math.sqrt(p*p+.000064),r=(dist-.047)/.041,t=dist/.038
    const ridge=clamp(1-r*r),trough=clamp(1-t*t)
    const slab=.198*ridge*ridge-.218*trough*trough
    return .271*value+slab*end
  }
  if(type===-1){
    const dist=Math.sqrt(value*value+.0004),x=(dist-.083)/.093,y=dist/.063
    const ridge=clamp(1-x*x),trough=clamp(1-y*y)
    return .17*value+.314*ridge*ridge*ridge-.176*trough*trough-.037
  }
  if(type===1){
    const old=.53-1.42*Math.sqrt(value*value+.0025)
    return province&&gain?old+gain*(crest(p,x,y,z,null,true)-old):old
  }
  if(type===2){
    const ripple=wave(x+.39*value)*.183
    if(mantle)mantle.loose=-.75*height[11]*ripple
    return ripple+.817*value
  }
  if(type===5){
    const t=clamp(1-1.17*Math.sqrt(value*value+.0016))
    const old=t*t*t-.314
    return gain?old+gain*(crest(p,x,y,z)-old):old
  }
  if(type===6)return .309*value+.691*(ease(clamp((value+.11)*4.8))-.5)
  if(type===7){
    const q=value*3.1,f=q-Math.floor(q)
    const uplift=ease(clamp((f-.281)*2.21))-f
    if(mantle)mantle.loose-=.221*height[12]*uplift
    return value+.221*uplift
  }
  if(type===8)return .68*value-.54*Math.sqrt(value*value+.0009)+.14
  return value
}
/** Radial displacement in world units above the nominal radius.
 * Input is any direction from the planet center. */
// Older units dip under the younger scarp. Keep the cap phase in
// formation coordinates so distant hills do not share a contour.
function mesaCoefficient(id,k){
  if(k===6)return 1
  if(k===5)return id===2?.152:.28
  return id===2?-.124:-.135
}
function exposureHeight(id,phase,older,younger,ramp){
  const moon=id===2
  const resistant=ramp(older,moon?-.26:-.43,moon?.22:.25)
  const slip=moon?.062:.051,maximum=moon?103:108
  const plunge=phase+younger*slip
  // Same mass-dependent apron width as the native contact solver.
  const width=moon?1/(.20+.19*resistant):1
  const cap=ramp(moon?(plunge-.0265)*width:plunge,moon?-.5:.064,moon?.5:.187)
  const base=ramp(plunge,moon?-.43464:-.22577,moon?.43536:.50423)
  return ((cap-base)*maximum)*(.09+1.27*resistant)
}

function terraceExposure(id,x,y,z){
  const g=terraces[id-2]
  const length=(u,v,w)=>Math.sqrt(u*u+v*v+w*w)
  const ramp=(q,a,b)=>ease(clamp((q-a)*(1/(b-a))))
  let r=length(x-g.up[0]*g.radius,y-g.up[1]*g.radius,z-g.up[2]*g.radius)
  let gain=ramp(r,8000,53600)
  if(id===2){
    const t=g.radius/Math.sqrt(457)
    gain*=ramp(length(x+12*t,y+13*t,z-12*t),36000,68000)
  }
  return gain
}
function mesa(id,x,y,z,phase,older,younger){
  const ramp=(q,a,b)=>ease(clamp((q-a)*(1/(b-a))))
  return terraceExposure(id,x,y,z)*exposureHeight(id,phase,older,younger,ramp)
}

function underIce(x,y,z){
  return Math.max(100,planets[4][2],Math.min(17800,substrate(4,x,y,z,height.length,null,true)))
}
// This contact belongs to the young surface. The channel survey and
// buried ice table must still use the pressure of the older rock.
import {life as jointLife} from './life-store.mjs'
const jointBedEnabled=true
// Static transport axes shared with the drawing program. C1 turning field
// supporting the windward ramps and the narrower broken lee of each bank.
const landForms=true
function windStart(q,x,y,z){
  const X=.8*x-.36*y+.48*z,Y=-.6*x-.48*y+.64*z,Z=.8*y+.6*z
  const turn=a=>{const t=1-4*Math.abs(a-Math.floor(a)-.5);return t*(1.5-.5*t*t)}
  const a=turn(Y/673),b=turn(Z/413),c=turn((.53125*X+.6875*Y-.4375*Z)/19)
  const sy=(Y*.9375+Z*.34375)/37+.21875*b,sz=(Z*.875-Y*.4375)/21+.15625*a
  const eddy=(Y*.375-Z*.84375)/5.125-.34375*turn(sz)+.21875*c
  q.push(X+38*a+23*b+1.484375*turn(sy)+.78125*turn(sz)+.234375*turn(eddy),Y*.140625+Z*.046875,Z*.1015625-Y*.0234375,
    .3125+.765625*ease(clamp(.453125+.609375*c+.296875*a+.375*(q[0]-.125))),0,0)
  const vy=(Z*.140625-Y*.046875)*1.e-7,vz=(-Y*.1015625-Z*.0234375)*1.e-7
  const unit=1/Math.sqrt(.0009765625+vy*vy+vz*vz)
  q.push(vy*unit,vz*unit)
}
function windMix(k,q,old,scale){
  const d=k===11?wavelength[11]:k===12?.71875:k===13?.296875:.115234375
  const stretch=k===11?3.5:k===12?2.96875:k===13?3.21875:4.03125
  const p1=q[10],p2=q[11]||0
  const u=q[6]/d+(.5*p1+.3125*p2),v=q[7]*stretch/d+(-.1875*p1+.21875*p2),w=q[8]*stretch/d+(.15625*p1-.171875*p2)
  const i=Math.floor(u),j=Math.floor(v),m=Math.floor(w)
  const p=(imul(3161+231*k,0x29184e6d)+imul(i,dX)+imul(j,dY)+imul(m,dZ))|0,l=(p+dZ)|0
  const x=jointAxis(u-i)
  const y=jointAxis(v-j),z=jointAxis(w-m)
  const along=t=>{
    const a=hash(t),b=hash(t+dX),c=hash(t+dY),d=hash(t+dX+dY)
    const r=a+(b-a)*x
    return r+((c+(d-c)*x)-r)*y
  }
  const r=along(p),f=r+(along(l)-r)*z
  let val=f
  if(k>11){
    const B=hash(p+dX),C=hash(p+dY),D=hash(p+dX+dY),F=hash(l+dX)
    const ix=4.375+.6875*B,iy=3.375+1.0625*hash(l),iz=3.5+1.125*C
    const Y=(v-j-.5)*iy+(.46875*iy-1)*hash(p)
    const Z=(w-m-.5)*iz+(.46875*iz-1)*hash(l+dY)
    const dir=Y*q[12]+Z*q[13],sweep=.34375*B+.328125*F,bow=.28125*C-.1875*D
    const X=((u-i-.5)*ix+(.484375*ix-1.75)*D+dir*(sweep+bow*dir))*(1+.3125*dir)
    const rise=clamp(1-(X*X+Y*Y+Z*Z)),lee=1-.5625*dir
    const mass=(.875+.5625*hash(l+dX+dY))*(.875+.4375*F)
    const ground=k===12?.875:k===13?.828125:.84375
    const deposit=k===12?.375:k===13?.46875:.515625
    val=ground*f+mass*deposit*rise*lee*rise*lee
  }
  q[11]=p1;q[10]=f
  const steep=k===12?.25:k===13?.4375:.3125,back=k===14?.375:-.1875
  const gain=k===12?.5625:k===13?1.03125:1.125
  const base=k===12?.5:k===13?.359375:.390625
  const pack=k===11?.8125:base+gain*ease(clamp(.421875+steep*p1+back*p2))
  const h=val*scale*pack*q[9]
  return old+q[4]*(h-old)
}

function leeBank(seed,u,v,w,nx,ny,nz,rock){
  const wx=-.36*nz-.48*ny,wy=.48*nx-.8*nz,wz=.8*ny+.36*nx
  const wind=wx*wx+wy*wy+wz*wz,inv=1/Math.sqrt(1e-9+wind),m=basis[10]
  const project=i=>(m[i]*wx+m[i+1]*wy+m[i+2]*wz)*inv
  const radial=i=>m[i]*nx+m[i+1]*ny+m[i+2]*nz
  const tx=project(0),ty=project(3),tz=project(6)
  const sx=ty*radial(6)-tz*radial(3),sy=tz*radial(0)-tx*radial(6),sz=tx*radial(3)-ty*radial(0)
  let H=0,depth=0
  for(let n=0;n<3;n++){
    const reach=2.9375*n
    const U=u-(reach/7.53)*tx,V=v-(reach/7.53)*ty,W=w-(reach/7.53)*tz
    const i=Math.floor(U),j=Math.floor(V),k=Math.floor(W)
    if(clearedBoulder&&clearedBoulder(i,j,k)&&n)continue
    const p=(imul(i,dX)+imul(j,dY)+imul(k,dZ)+seed)|0
    const a=hash(p),b=hash(p+dX),c=hash(p+dY),d=hash(p+dX+dY)
    const x=(U-i-.5-.17*a)*7.53+reach*tx,y=(V-j-.5-.17*b)*7.53+reach*ty,z=(W-k-.5-.17*c)*7.53+reach*tz
    const t=x*tx+y*ty+z*tz,thick=.53125+.125*a-.0625*c
    if(!n)depth=thick
    const peak=1.18*(.71-.29*d)
    const relief=(clearedBoulder&&clearedBoulder(i,j,k)?0:1)*ease(clamp((peak-thick+.08203125)*2.4375))*ease(clamp(64*wind))
    const e=clamp(t/Math.min(7.6,peak*(3+5*clamp(.5+.31*b-.25*c+.18*a))))
    const bend=.4140625*a*e*(1-e),width=(1.375+.125*b+.046875*c)*(1-.484375*e)
    const rx=x-t*tx-bend*sx,ry=y-t*ty-bend*sy,rz=z-t*tz-bend*sz
    const q=clamp(1-(rx*rx+ry*ry+rz*rz)/(width*width))
    const lo=clamp((t-reach-1.1875)/.5625),hi=clamp((t-reach+1.75)/.5625)
    const weight=n===0?1-ease(lo):n===1?ease(hi)-ease(lo):ease(hi)
    H+=weight*ease(clamp((t+.875)*.625))*(1-ease(e))*(.484375*peak-.1484375)*relief*q*q
    if(!n)H-=.0703125*relief*clamp(1-.421875*(x*x+y*y+z*z))**2*ease(clamp(.375-.75*t))
  }
  const delta=rock-depth-H,cap=clamp(.5+.5*delta/.140625)
  return H+cap*(delta+(1-cap)*.140625)-rock
}
function jointSubstrate(id,a,b,c){
  const r=1/(Math.abs(a)+Math.abs(b)+Math.abs(c)),fold=Math.max(0,-b)
  const bank=n=>{
    const W=n+2
    let x=(1+(a+(a<0?-fold:fold))*r)*(.5*n)+.5
    let y=(1+(c+(c<0?-fold:fold))*r)*(.5*n)+.5
    const i=Math.floor(x),j=Math.floor(y),at=i+j*W
    x=ease(clamp(x-i));y=ease(clamp(y-j))
    return (data,bit,bits=8,gain=255)=>{
      if(!data)return 0
      const read=k=>(data[at+k]>>>bit)&((1<<bits)-1)
      const p=read(0)+(read(1)-read(0))*x,q=read(W)+(read(W+1)-read(W))*x
      return (p+(q-p)*y)/gain
    }
  }
  if(id){
    const chart=paleoRecords[id]
    let energy=0,deposit=0
    if(chart){
      const channel=bank(chart.n),bed=chart.data.subarray(32)
      energy=channel(bed,24);deposit=channel(bed,16)
    }
    if(id===2){
      const fresh=ease(clamp((energy-.125)*1.5))
      return [.296875+.625*fresh,.21875+.28125*deposit,.5+.25*fresh,0]
    }
    if(id===3){
      const broken=ease(clamp((energy-.15625)*1.3125))
      return [.375+.6875*broken,.1875+.25*broken,.25+.75*deposit,0]
    }
    const crush=ease(clamp(energy*1.5625))
    return [.140625+.671875*crush,.0625+.15625*crush,.09375+.3125*deposit,0]
  }
  let trees=0,herbs=0,scrub=0,dry=0,snow=0,energy=0,elevation=0
  if(jointLife){
    const t=bank(jointLife.n)
    trees=t(jointLife.trees,0)+t(jointLife.trees,8)+t(jointLife.trees,16)
    herbs=t(jointLife.herbs,0)+t(jointLife.herbs,24)
    scrub=t(jointLife.herbs,16)
    dry=t(jointLife.regime,16)
    snow=t(jointLife.regime,24)
  }
  if(solid?.channels){
    const plate=bank(solid.n)
    energy=plate(solid.bed,24,7,80)
    elevation=clamp(plate(solid.channels,0,15,9600))
  }
  const ridge=ease(clamp((energy-.09375)*2.25)),frost=1-.75*clamp(snow)
  const wood=ease(clamp(trees*1.5625)),root=ease(clamp((.5625*trees+herbs)*1.625))
  const dust=ease(clamp(dry+scrub-.375))*(1-wood),talus=.25+.6875*ridge+.0625*elevation
  const bound=ease(clamp(.5*root+.9375*wood+.125*scrub))
  const mat=bound*(1-ridge)*(1-.625*dust)*(1-clamp(snow))
  const q=[(talus-.125*wood*(1-ridge))*frost,
     (.296875+.34375*root+.390625*wood-.15625*dust+.15625*ridge)*frost,
     (.125+.5*wood+.25*root+.375*dust)*frost,0,ease(clamp((snow-.625)*Math.fround(3.2))),mat]
  if(landForms&&q[4]>0)windStart(q,a,b,c)
  return q
}
function jointAxis(t){
  const s=t*(1-t)
  return ease(t)+1.5*s*s*(1-2*t)
}
function cleavage(u,v,w,a,b,c,d,e,f,g,h){
  const x=u-.5-.109375*a,y=v-.5-.109375*b,z=w-.5-.109375*c
  const ax=.375*d,ay=.25*e,az=.4375*f
  const wall=(r,width)=>width-Math.sqrt(r*r+.0001220703125)
  const meet=(x,y)=>{
    const b=clamp(.5+16*(x-y))
    return x+b*(y-x)-.03125*b*(1-b)
  }
  const one=wall(x+ax*y+ay*z,.234375+.0234375*g)
  const two=wall(y-ax*x+az*z,.1875+.0234375*h)
  const three=wall(z-ay*x-az*y,.1640625+.015625*d)
  const cap=.1328125+.1328125*g*x+.2421875*h*y+.3125*c*z
  const q=meet(meet(meet(one,two),three),cap)
  const p=clamp(32*q)
  return (q*p-.015625*p*p)*(1+.375*g)-.0016326904296875
}
function jointBed(id,k,u,v,w,salt,profile){
  const warp=profile[3]
  u+=.375*warp;v-=.3125*warp;w+=.25*warp
  const i=Math.floor(u),j=Math.floor(v),m=Math.floor(w)
  const p=(salt+imul(i,dX)+imul(j,dY)+imul(m,dZ))|0,t=(p+dZ)|0
  const a=hash(p),b=hash(p+dX),c=hash(p+dY),d=hash(p+dX+dY)
  const e=hash(t),f=hash(t+dX),g=hash(t+dY),h=hash(t+dX+dY)
  const x=jointAxis(u-i),y=jointAxis(v-j),z=jointAxis(w-m)
  const line=(a,b,c,d,e,f,g,h)=>{
    const r=a+(b-a)*x,s=c+(d-c)*x,t=e+(f-e)*x,u=g+(h-g)*x
    const m=r+(s-r)*y,n=t+(u-t)*y
    return m+(n-m)*z
  }
  const raw=line(a,b,c,d,e,f,g,h),abs=Math.abs
  const pressure=line(abs(a),abs(b),abs(c),abs(d),abs(e),abs(f),abs(g),abs(h))
  profile[3]=raw
  const contact=Math.sqrt(raw*raw+.00390625),opening=clamp((.25-contact)*Math.fround(16/3))
  const width=id===4?.03125:id===3?.125:id===2?.0625:.078125
  const lift=k<13?.3125:.46875,side=k<13?.3125:.375,compact=k<13?.453125:.671875
  let value=lift*raw+compact*(pressure-.5)+side*(contact-.28125)-width*(ease(opening)-.28125)
  if(k>=13){
    const force=pressure-.5,radius=.09375
    const face=1.4375*raw+.5625*force-.15625,cap=.40625-.25*raw+.84375*force
    const q0=clamp(.5+(face-cap)*Math.fround(1/(2*radius)))
    const zone=face+q0*(cap-face)-radius*q0*(1-q0)
    const reach=clamp(.5+zone*Math.fround(1/(2*radius)))
    const block=reach*zone+radius*reach*(1-reach)
    value+=(k===13?.84375:.5625)*(block-.1015625)
  }
  if(id===0&&k>=12){
    const fill=profile[5]*(k===12?.5:k===13?1:.8125)
    const skin=.21875*raw+.53125*(pressure-.5)+.125*(raw*raw-.125)
    value+=fill*(skin-value)
  }
  const [rack,fines,crust]=profile
  const scale=k===11?.15625*rack:k===12?.0625*(rack+.25*fines):
    k===13?.02734375*(.5625*rack+fines):.0068359375*(.375*rack+.75*fines+.5*crust)
  if(id===0&&k===13){
    const stone=cleavage(u-i,v-j,w-m,a,b,c,d,e,f,g,h)
    const exposed=(1-profile[4])*(1-.75*profile[5])*(.6875+.3125*ease(clamp(rack)))
    if(landForms&&profile[4]>0)return windMix(k,profile,value*scale+height[13]*6.1796875*exposed*stone,scale)
    return value*scale+height[13]*6.1796875*exposed*stone
  }
  if(landForms&&id===0&&profile[4]>0)return windMix(k,profile,value*scale,scale)
  return value*scale
}

function substrate(id,nx,ny,nz,count=height.length,detail=null,under=false){
  if(!Number.isInteger(id)||id<0||id>=planets.length)return 0
  const [radius,base,sea,seed]=planets[id]
  const scale=count===2?1:radius*1e6/Math.sqrt(nx*nx+ny*ny+nz*nz)
  if(!Number.isFinite(scale))return 0
  const x=nx*scale,y=ny*scale,z=nz*scale
  let weathering=0
  let sum=base,warp=0,plate=0,ridge=0,summit=0,apron=0,rubble=0,foldDepth=0,olderUnit=0,youngUnit=0
  const gain=id===0&&count>2?steer(lithosphere,x,y,z):0
  if(detail){detail.gain=gain;detail.release=0;detail.recent=-0.011742731948150321}
  const preserved=id===2&&count>=8?ravelSurvey(x,y,z):0
  const profile=jointBedEnabled&&!under&&id!==1&&count===height.length&&(id||detail)?
      jointSubstrate(id,x,y,z):null
  let fracture=0
  for(let k=0;k<count;k++){
    const [a,b,c,d,e,f,g,h,i]=basis[k]
    const cell=wavelength[k]<0 ? -wavelength[k]*radius*1e6 : wavelength[k]
    const type=types[id][k],distortion=type>=9?.075*warp:warp
    const px=x*a+y*b+z*c,py=x*d+y*e+z*f,pz=x*g+y*h+z*i
    const u=px/cell+.391*distortion
    const v=py/cell-.277*distortion
    const w=pz/cell+.197*distortion
    const salt=imul(seed+k*231,0x29184e6d)
    if(profile&&k>=11&&k<=14)fracture+=jointBed(id,k,px/cell,py/cell,pz/cell,salt,profile)
    const r=radius*1e6
    if(type===-8)warp=octave(type,salt,u,v,w,x,y,z)
    else warp=type>=9?octave(type,salt,u,v,w,px/r,py/r,pz/r,0,false,preserved):octave(type,salt,u,v,w,0,0,0,gain,id===0&&k===2,0,id===0&&k===10,id===0&&(k===11||k===12)?detail:null)
    if(k===10&&id===0&&landForms&&profile&&profile[4]>0)
      fracture+=profile[4]*leeBank(salt,u,v,w,x*1e-7,y*1e-7,z*1e-7,height[10]*warp)
    sum+=(id<2?height[k]:height[k]*relief[id-2][k])*warp
    if((id===2||id===3)&&k>=4&&k<=7){
      if(k<7)foldDepth+=warp*mesaCoefficient(id,k)
      else youngUnit=warp
      if(k===4)olderUnit=warp
      if(k===5)olderUnit+=warp*(id===2?.61:-1.4)
    }
    if(id>=2&&k>=11)rubble+=height[k]*relief[id-2][k]*warp
    if(id===0&&k===9)weathering=height[k]*warp
    if(detail&&k>=10&&k<=12)detail.recent+=height[k]*warp
    if(id===0&&k>=11&&k!==13&&profile&&landForms){
      if(k===12)fracture-=profile[4]*detail.loose
      const mean=Math.fround(k===11?3.19644570e-4:k===12?-2.38731971e-3:k===14?-4.75442659e-4:k===15?8.67369206e-2:3.00869254e-4)
      fracture-=profile[4]*height[k]*(warp-mean)
    }
    if(id===0&&k===13&&profile)fracture-=height[k]*(warp-Math.fround(1.00898541e-2))
    if(detail&&k>=9&&k<=12)detail.fringe+=warp*([2.24,1.29,.655*.201,.23*.201][k-9])
    if(id===0&&k<4)plate+=continental[k]*warp
    if(id===0&&k>=3&&k<=6)ridge+=height[k]*warp
    if(id===0&&k===5)summit=ridge
    if(detail&&id===0&&k===6){detail.ledge=warp;detail.summit=summit}
    if(id===0&&solid&&k>=7&&k<=8)apron+=height[k]*warp
  }
  if(id===0){
    if(profile)detail.loose+=fracture
    sum+=3200*(ease(clamp((plate+.32)/.54))-1)
    // Match terrane::height before river erosion and the sea clamp.
    const u=x*1e-7,v=y*1e-7,w=z*1e-7
    const t=Math.abs(v+.074*u-.053*w+.147*u*w+.068*v*(u*u-w*w))
    const climate=Math.min((t-.191)/.166,(.775-t)/.174)
    sum+=ease(clamp(climate))*(1800*ease(clamp((plate-.046)/.257))-790)
    if(count>2)sum+=adjust(lithosphere,x,y,z,ridge+apron,gain)
    if(count>=9){
      sum+=erosion(x,y,z,sum,summit,ridge,gain,detail)
      // Only the full contact sees the settled shore; the nine-band drainage keeps the old ground
      const shore=lakeShore&&detail&&count===height.length?detail.lake=poolAt(x,y,z,gain):undefined
      if(shore)sum-=settle(shore,sum-7790-shore.stage,(ridge-summit)/height[6])
      if(incision?.model===22001&&sum>8047){
        const lake=shore===undefined?poolAt(x,y,z,gain):shore
        if(lake?.brim>257){
          const reserve=lake.brim-257,t=Math.min(1,(sum-8047)/reserve)
          sum-=0.364*reserve*(1-lake.rim)*(t*t*(3-2*t))
        }
      }
    }
    // The full contact includes the resistant lens. The nine-band
    // regional drainage prepass sees only its unchanged parent rock.
    if(solid&&count>9){
      const depth=.13*(ridge-summit)+.53*apron+.42*weathering-19.03006
      const u=depth*(1/14), gate=Math.max(0,1-u*u)
      sum+=gain*((1.24*depth)*(gate*gate*gate))
    }
  }
  if(id>=2&&count===height.length){
    const r=radius*1e6
    if((id===2||id===3)&&paleoRecords[id])sum+=mesa(id,x,y,z,foldDepth,olderUnit,youngUnit)
    sum=paleoterrain(id,x,y,z,sum,base)
    if(id===2||id===3)sum+=riftBed(id,x,y,z,basis,wavelength,seed,preserved)
    if(id===4&&ice.enabled&&!under)sum+=ice.ridge(x,y,z,basis,underIce)
    return terraceHeight(id,x/r,y/r,z/r,sum+(1-preserved)*fracture,rubble)
  }
  return sum
}
export const lithosphere=generate((x,y,z)=>substrate(0,x,y,z,2))
import {catchment} from './watershed.mjs'
import {poolAt,reservoir,backfill,lakeShore,settle,lowered} from './catchment.mjs'
export const river=catchment(brooks?(id,x,y,z,count,info)=>{const h=substrate(id,x,y,z,count,info);return h<7790?h+rise(id,x,y,z):h}:substrate)
// Metres relative to mean sea on Pelagos. Negative values are marine
// depths. Sample the full channel profile at the 3D direction, however
// far above ground the caller is. This is the calm reference surface,
// independent of wind ripples. Positive river sections report water stage.
export function shoreBed(nx,ny,nz,info){
  const n=Math.sqrt(nx*nx+ny*ny+nz*nz)
  if(!(n>0&&Number.isFinite(n)))return NaN
  const detail={fringe:0}
  const bed=substrate(0,nx,ny,nz,height.length,detail)+rise(0,nx,ny,nz)
  const k=1e7/n
  if(info)Object.assign(info,{weight:0,wet:0,riverDepth:0,sediment:0,speed:0,flowX:0,flowY:0,flowZ:0,bed,alt:bed})
  const contact=info||detail
  const pool=lakeShore?detail.lake:null,old=bed+(pool?.worn||0)
  let level=bed>7730||river.broad?river.query(nx*k,ny*k,nz*k,old,contact,detail.fringe):old
  if(pool?.flat>0)level=bed+lowered(pool.flat,old-7790-pool.stage,level-old)
  const stage=level-7790
  const dry=ease(clamp(1-2*(contact.weight||0)))
  const room=stage-((lakeShore?pool:poolAt(nx,ny,nz,detail.gain))?.head||0)-.25
  const mantle=dry*(ease(clamp(room))*detail.loose-ease(clamp(room/3.2))*detail.release*detail.recent)
  if(info){info.alt+=mantle;info.bed+=mantle}
  const isle=raiseIsle(nx,ny,nz,stage+mantle)
  if(isle.share>0){if(info)info.alt=info.bed=7790+isle.head;return isle.head}
  // The regional survey still reads substrate() above. Shore queries also
  // need the true submerged floor when Frame clamps the surface at the sea.
  const rock=terrainContact(nx,ny,nz)
  if(rock){
    const floor=rock[5],top=rock[4],height=top<=7790&&floor<7790?floor:top
    if(info){info.alt=height;info.bed=floor;info.riverDepth=rock[9];info.weight=rock[8];info.wet=rock[10]}
    return height-7790
  }
  return stage+mantle
}
export function surfaceHeight(id,nx,ny,nz,info,range){
  if(!Number.isInteger(id)||id<0||id>=planets.length)return 0
  // A body-relative eye in game units reports the same AGL contact as
  // the simulation. Unit directions and metric survey points on the
  // radius receive the full local field. An explicit range of zero also
  // requests that exact ground query, independent of observer altitude.
  let length
  if(id===0&&range===undefined){
    length=Math.sqrt(nx*nx+ny*ny+nz*nz)
    range=(length>1e5?length*1e-6:length)-10-.0178
  }
  if(id===0&&!info){
    const hit=terrainContact(nx,ny,nz,range)
    if(hit){
      const rock=hit[4],cap=iceOn?seaIce(nx,ny,nz,rock-7790):0
      return Math.max(7790,Math.min(17800,rock+Math.max(0,cap)))*1e-6
    }
  }
  const detail=id===0?{fringe:0}:null
  let sum=substrate(id,nx,ny,nz,height.length,detail)+rise(id,nx,ny,nz)
  if(id===2)sum=cinder(nx,ny,nz,sum)
  const lake=detail&&(lakeShore?detail.lake:poolAt(nx,ny,nz,detail.gain)),worn=lakeShore&&lake?.worn||0
  if(lake)sum=backfill(lake,sum,detail.ledge,detail.summit)
  let submerged=0,inlet=0,carry=0,coverage=0,sandMargin=1e6
  if(info&&detail){
    info.weight=info.riverDepth=info.mappedJet=info.mappedPlunge=0
    info.bed=sum
  }
  const regional=detail&&river.broad&&range>.0058
  if(detail&&(range<.0103||regional)&&(sum>7730||river.broad)){
    length??=Math.sqrt(nx*nx+ny*ny+nz*nz)
    const radius=1e7/length
    const x=nx*radius,y=ny*radius,z=nz*radius
    const near=ease(clamp((.0103-range)/.0045))
    const contact=info||detail
    contact.sandMargin=1e6
    const old=sum+worn,a=near>0?river.query(x,y,z,old,contact,detail.fringe):old
    coverage=near*(contact.weight||0)
    if(near>0)sandMargin=contact.sandMargin
    let delta=near*(a-old)
    if(regional){
      // Local tributaries become unresolved before the surveyed valley.
      // Physical height has no optical footprint. Retain the graph's
      // full pressure and bank relief as the local contribution fades.
      const m=river.map(x,y,z)
      const q=river.broad(m.face,m.x,m.y,x,y,z,old-7790)
      const weight=q?1-near:0
      if(q){delta+=weight*q.delta;coverage+=weight*q.cover;if(weight>0&&q.cover>0)sandMargin=Math.min(sandMargin,q.margin??1e6)}
      if(info){
        const wet=weight*(q?.wet||0)
        const blend=(key,gain)=>near*(info[key]||0)+gain*(q?.[key]||0)
        Object.assign(info,{weight:near*(info.weight||0)+weight*(q?.cover||0),
          wet:near*(info.wet||0)+wet,sediment:blend('sediment',weight),
          riverDepth:near*(info.riverDepth||0),
          mappedJet:near*info.mappedJet+wet*(q?.jet||0),
          mappedPlunge:near*info.mappedPlunge+wet*(q?.plunge||0),
          speed:blend('speed',wet),flowX:blend('flowX',wet),flowY:blend('flowY',wet),
          flowZ:blend('flowZ',wet),bed:sum,alt:sum+delta,face:m.face})
      }
    }
    if(lakeShore&&lake?.flat>0)delta=lowered(lake.flat,old-7790-lake.stage,delta)
    if(lake?.head>0&&(delta!==0||info?.riverDepth>0)){
      const depth=7790+lake.head-sum
      // Match the native pool plane. A fill must keep the submerged
      // bottom. A cut touching from above must keep exposed banks.
      if(depth>0&&delta>depth&&delta<depth+1/1024)delta=depth
      if(depth<=0&&delta<depth&&delta>depth-1/1024)delta=depth
      const free=delta-depth
      if(delta>0){
        const open=1-(1-(info?.wet||0))*ease(clamp(free*2048))
        submerged=delta*ease(clamp(depth/.84))*ease(clamp((.15-free)/.132))*open
        // A bank made of fill continues below the pool. Let the moving
        // aperture recover its floor and the uncovered part seat over
        // the submerged relief. Retain the common contact quantum.
        if(submerged>1/1024){
          const q=clamp(-free/Math.max(1/1024,depth))
          // A drowned reach also raises the pressure surface. Only
          // the excess over that hydrostatic load is solid relief.
          const hydrostatic=coverage*depth
          const shoulder=ease(clamp((delta-hydrostatic)/Math.max(1/1024,hydrostatic)))
          const retain=shoulder*(1-(info?.wet||0))*(1-q*q)
          submerged=Math.min(submerged,delta-(delta-1/1024)*retain)
        }
      }
      // Preserve the channel floor when the cut meets the lake.
      if(info?.riverDepth>0){
        const occupied=ease(clamp((info.wet-.9)*10))*info.riverDepth
        inlet=occupied*ease(clamp(1-(free-occupied-.018)/(.132+1.5*occupied)))
        // A cut above the original lake floor still conducts water.
        // Transfer momentum to the reservoir as the bed opens out.
        const h=info.riverDepth
        carry=ease(clamp(-depth/(.84+.85*h)))*ease(clamp(h/.36))*
              ease(clamp((info.wet-.15)/.75))*ease(clamp((2.25-free)/1.5))
      }
    }
    sum+=delta
  }
  if(detail){
    const room=sum-7790-(lake?.head||0)-.25
    const dry=ease(clamp(1-2*coverage))
    const mantle=dry*(ease(clamp(room))*detail.loose-ease(clamp(room/3.2))*detail.release*detail.recent)
    sum+=mantle
    if(info){info.alt=sum;info.bed+=mantle}
  }
  let floorForSand=sum
  if(lake){
    // Separate the moving surface from the receiving lake's real
    // bottom, so no dry island forms under a levelling tributary.
    // A surviving inflow above the spill remains moving river water.
    // The undisturbed reservoir remains at rest beyond the bed.
    const stage=7790+lake.head
    const floor=sum-Math.max(submerged,inlet)
    const bottom=sum<=stage?sum-submerged:sum
    floorForSand=bottom
    sum=Math.max(sum,reservoir(lake,bottom,info,true))
    if(info){
      info.alt=sum
      // An incoming stream can overlie the receiving basin. Report
      // the submerged bed independently from the hydraulic surface
      // so motion and shoreline membership do not switch on a depth tie.
      if(lake.head>0){
        info.lakeShelf=floor
        info.lakeDepth=Math.max(0,stage-floor)
      }
      if(lake.head>0&&info.flowX!==undefined){
        // Limit the incoming current by the gravity wave speed at
        // the exposed head. The last two metres share the same mixing
        // depth as the channel relief. Round the transition so the
        // current grows monotonically with incident speed and depth.
        const head=Math.max(0,sum-7790-lake.head-1/256)
        const speed2=info.flowX**2+info.flowY**2+info.flowZ**2
        const ratio=(head/(head+2))*Math.sqrt(9.81*head/(speed2+1e-13))
        let moving=ratio<.75?ratio:1-Math.max(0,1.25-ratio)**2
        if(carry>0){
          const wave=Math.sqrt(9.81*(head+info.riverDepth)/(speed2+1e-13))
          const supplied=wave<.75?wave:1-Math.max(0,1.25-wave)**2
          moving+=carry*(supplied-moving)
        }
        info.speed*=moving
        info.flowX*=moving;info.flowY*=moving;info.flowZ*=moving
      }
    }
  }
  // sand comes last and fills the land up to its own surface
  if(id===0||id===3||id===4){
    const head=lake?.head||0, inLake=head>0&&floorForSand<7790+head&&sum<=7790+head
    const more=sand(id,nx,ny,nz,Math.max(planets[id][2],sum)-7790,head,inLake?floorForSand-7790-head:sandMargin,inLake?1:coverage);if(info)info.sand=more;if(more!==0){sum=Math.max(planets[id][2],sum)+more;if(info)info.alt=sum}}
  if(id===0){
    const isle=raiseIsle(nx,ny,nz,sum-7790)
    if(isle.share>0){sum=7790+isle.head;if(info)info.alt=sum}
  }
  // Keep the stream velocity and catchment metadata. Replace the finished
  // contact once, before the sea-ice step shared with the scalar path.
  if(id===0&&info){
    const hit=terrainContact(nx,ny,nz,range)
    if(hit){
      sum=hit[4]
      info.alt=sum; info.bed=hit[5]; info.sand=hit[7]
      info.weight=hit[8]; info.riverDepth=hit[9]; info.wet=hit[10]
      if(lake?.head>0){
        info.lakeShelf=hit[5]
        info.lakeDepth=Math.max(0,7790+lake.head-hit[5])
      }
    }
  }
  // ice lies on the sea and on the lowest shore, after everything else
  if(iceOn&&id===0){const base=Math.max(planets[id][2],sum),more=seaIce(nx,ny,nz,base-7790);if(more>0){sum=base+more;if(info)info.alt=sum}}
  return Math.max(100,planets[id][2],Math.min(17800,sum))*1e-6
}

// Match the renderer's parent-hillslope gate. Fractional coordinates and
// lattice gradients are evaluated in double precision. The cached layer
// slope and recurrence have the same float boundaries as Stratum::setup.
export function rooting(nx,ny,nz,altitude){
  const [radius,,,seed]=planets[0]
  const scale=radius*1e6/Math.sqrt(nx*nx+ny*ny+nz*nz)
  const X=nx*scale,Y=ny*scale,Z=nz*scale,F=Math.fround
  let warp=0,gx=0,gy=0,gz=0,px=0,py=0,pz=0
  const mid=[0,0,0],rim=[0,0,0]
  let upper=0,lower=0
  const dm=[0,0,0],apex=[0,0,0]
  const gain=steer(lithosphere,X,Y,Z,dm)
  for(let k=0;k<8;k++){
    const m=basis[k],span=wavelength[k]<0?-wavelength[k]*radius*1e6:wavelength[k]
    const u=(X*m[0]+Y*m[1]+Z*m[2])/span+.391*warp
    const v=(X*m[3]+Y*m[4]+Z*m[5])/span-.277*warp
    const w=(X*m[6]+Y*m[7]+Z*m[8])/span+.197*warp
    const I=Math.floor(u),J=Math.floor(v),K=Math.floor(w)
    const x=u-I,y=v-J,z=w-K,s=ease(x),t=ease(y),r=ease(z)
    const p=(imul(I,dX)+imul(J,dY)+imul(K,dZ)+imul(seed+k*231,0x29184e6d))|0
    const a=hash(p),b=hash((p+dX)|0),c=hash((p+dY)|0),d=hash((p+dX+dY)|0)
    const e=hash((p+dZ)|0),f=hash((p+dX+dZ)|0),g=hash((p+dY+dZ)|0),h=hash((p+dX+dY+dZ)|0)
    const p0=lerp(a,b,s),q0=lerp(c,d,s),p1=lerp(e,f,s),q1=lerp(g,h,s)
    const l=lerp(p0,q0,t),j=lerp(p1,q1,t)
    warp=lerp(l,j,r)
    let factor=1
    const kind=types[0][k]
    if(kind===1){
      const q=Math.sqrt(warp*warp+.0025)
      factor=-1.42*warp/q
      warp=.53-1.42*q
    }else if(kind===5){
      const q=Math.sqrt(warp*warp+.0016),z=clamp(1-1.17*q)
      factor=-3.51*z*z*warp/q
      warp=z*z*z-.314
    }else if(kind===8){
      const q=Math.sqrt(warp*warp+.0009)
      factor=.68-.54*warp/q
      warp=.68*warp-.54*q+.14
    }
    let du=factor*(6*x*(1-x)*lerp(lerp(b-a,d-c,t),lerp(f-e,h-g,t),r))
    let dv=factor*(6*y*(1-y)*lerp(q0-p0,q1-p1,r))
    let dw=factor*(6*z*(1-z)*(j-l))
    let transported=0
    if((kind===5||k===2)&&gain>0){
      const shape=crest(p,x,y,z,apex,k===2)
      transported=F((shape-warp)*height[k])
      if(gain===1){warp=shape;du=apex[0];dv=apex[1];dw=apex[2]}
      else{
        warp+=gain*(shape-warp)
        du+=gain*(apex[0]-du);dv+=gain*(apex[1]-dv);dw+=gain*(apex[2]-dw)
      }
    }
    const link=F((.391*du-.277*dv+.197*dw)*height[k])
    const grad=(j,prior)=>F(F((m[j]*du+m[j+3]*dv+m[j+6]*dw)*height[k]/span)+F(link*prior))
    const a0=F(grad(0,px)+F(transported*dm[0])),a1=F(grad(1,py)+F(transported*dm[1])),a2=F(grad(2,pz)+F(transported*dm[2]))
    gx=F(gx+a0);gy=F(gy+a1);gz=F(gz+a2)
    if(k>=3&&k<=6){
      lower+=warp*height[k]
      rim[0]=F(rim[0]+a0);rim[1]=F(rim[1]+a1);rim[2]=F(rim[2]+a2)
      if(k===5){upper=lower;mid[0]=rim[0];mid[1]=rim[1];mid[2]=rim[2]}
    }
    px=F(a0/F(height[k]));py=F(a1/F(height[k]));pz=F(a2/F(height[k]))
  }
  altitude??=surfaceHeight(0,nx,ny,nz)*1e6
  const scaled=parentSlope(X,Y,Z,altitude,upper,lower,[gx,gy,gz],mid,rim,gain)
  gx=scaled[0];gy=scaled[1];gz=scaled[2]
  const len=Math.sqrt(nx*nx+ny*ny+nz*nz)
  nx=F(nx/len);ny=F(ny/len);nz=F(nz/len)
  const vertical=F(F(F(nx*gx)+F(ny*gy))+F(nz*gz))
  gx=F(gx-F(vertical*nx));gy=F(gy-F(vertical*ny));gz=F(gz-F(vertical*nz))
  const slope=F(Math.sqrt(F(F(F(gx*gx)+F(gy*gy))+F(gz*gz))))
  const value=clamp(F(F(F(1.228)-slope)/F(.519)))
  return F(F(value*value)*F(3-F(2*value)))
}
