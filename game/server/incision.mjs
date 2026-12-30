import {solid} from './plate-store.mjs'
import {readFileSync,statSync} from 'node:fs'

// Three pre-solved sheets of weathered strata and transverse flow.
function load(path){
  if(path===undefined){
    if(!solid)return null
    path='maps/incision.pge'
    if(!statSync(path,{throwIfNoEntry:false})?.isFile())return null
  }else if(path==='')return null
  else if(!statSync(path).isFile())throw new Error('invalid PERI_INCISION file')
  const buffer=readFileSync(path)
  if(buffer.byteLength<128||buffer.byteLength%4)throw new Error('truncated PERI_INCISION')
  const s=new Uint32Array(buffer.buffer,buffer.byteOffset,buffer.byteLength/4)
  const [signature,layout,body,n,radius,sea,layers,cells,epochs,years,check,model]=s
  if(signature!==0x31454750||layout!==1||body!==0||radius!==10000000||sea!==7790||
     layers!==3||n<256||n>4096||(n&(n-1))||cells!==(n+1)**2||
     (model!==7901&&model!==22001)||!solid||solid.model!==7302||s.length!==32+layers*cells)throw new Error('invalid PERI_INCISION schema')
  let h=0x811c9dc5
  for(let i=32;i<s.length;i++)h=Math.imul(h^s[i],0x01000193)
  if((h>>>0)!==check)throw new Error('invalid PERI_INCISION payload')
  return {n,width:n+1,epochs,years,check,model,cells,rows:s.subarray(32)}
}

export const incision=load(process.env.PERI_INCISION)

// Preserve active port sites at their measured elevations. Relax each
// anchor over a broad shell with a horizontal normal at both endpoints.
const ports=[[-5952848,6133399,5190859],[-8572008,1255391,4994463]]
const lerp=(a,b,t)=>a+(b-a)*t
export function fraction(x,y,z,modern){
  if(!incision||!modern)return 0
  for(const p of ports){
    const u=x-p[0],v=y-p[1],w=z-p[2],d=u*u+v*v+w*w
    if(d>=11600*11600)continue
    const t=Math.max(0,(d-4096*4096)/(11600*11600-4096*4096))
    return modern*t*t*(3-2*t)
  }
  return modern
}

// Match the renderer's two-dimensional height Hermite and its analytic
// derivatives in material space. Height and centered slopes are in 1/16 m.
function phase(u,v,layer,grad){
  const i=.88*u-.474*v,j=.474*u+.88*v
  const p=Math.floor(i),q=Math.floor(j),x=i-p,y=j-q
  const {rows,n,width:w,cells}=incision,m=n-1
  const k=layer*cells+(p&m)+w*(q&m)
  const a=rows[k],b=rows[k+1],c=rows[k+w],d=rows[k+w+1]
  const ah=a<<20>>20,bh=b<<20>>20,ch=c<<20>>20,dh=d<<20>>20
  const ax=a<<10>>22,bx=b<<10>>22,cx=c<<10>>22,dx=d<<10>>22
  const ay=a>>22,by=b>>22,cy=c>>22,dy=d>>22
  const sx=x*x*(3-2*x),sy=y*y*(3-2*y),fx=x*(1-x),fy=y*(1-y)
  const hx0=lerp(ax,-bx,x),hx1=lerp(cx,-dx,x),hy0=lerp(ay,-cy,y),hy1=lerp(by,-dy,y)
  const h0=lerp(ah,bh,sx)+hx0*fx,h1=lerp(ch,dh,sx)+hx1*fx
  if(grad){
    const px0=(bh-ah)*(6*fx)+(1-2*x)*hx0-(bx+ax)*fx
    const px1=(dh-ch)*(6*fx)+(1-2*x)*hx1-(dx+cx)*fx
    const py0=(1-2*y)*hy0-(cy+ay)*fy,py1=(1-2*y)*hy1-(dy+by)*fy
    const hx=lerp(px0,px1,sy)+(hy1-hy0)*(6*fx*fy),hy=lerp(py0,py1,sx)+(h1-h0)*(6*fy)
    grad[layer*2]=(.88*hx+.474*hy)/16
    grad[layer*2+1]=(-.474*hx+.88*hy)/16
  }
  return (lerp(h0,h1,sy)+lerp(hy0,hy1,sx)*fy)/16
}

function sampleCartesian(x,y,z,hill,summit,ridge,g=null,mid=null,rim=null){
  if(hill<=8047)return g||0
  const east=.797*x-.561*y+.227*z,north=.429*x+.883*y+.184*z,axis=-.304*x-.049*y+.975*z
  const grad=g?new Float64Array(6):null
  const p=phase(-summit/620-axis/2180-north/4357,north/701.32+east/1420+.00013*ridge,0,grad)
  const a=phase(-summit/55+.000891*axis+.0341*p,east/97+.00275*ridge+.00515*p+.000913*north,1,grad)
  const b=phase((-ridge-.997*a)/12.3+.00472*east-.0126*p,north/25-.0035*summit+.0712*a-.0381*p,2,grad)
  const t=Math.min(1,(hill-8047)/406),gate=t*t*(3-2*t)
  if(!g)return gate*(.126*(hill-8047)+1.65*p+2.26*a+.696*b)
  function part(k,e,n,w){
    const m=mid[k],r=rim[k]
    const du=grad[0]*(-m/620-w/2180-n/4357)+grad[1]*(n/701.32+e/1420+.00013*r)
    const dv=grad[2]*(-m/55+.000891*w+.0341*du)+grad[3]*(e/97+.00275*r+.00515*du+.000913*n)
    const ds=grad[4]*((-r-.997*dv)/12.3+.00472*e-.0126*du)+grad[5]*(n/25-.0035*m+.0712*dv-.0381*du)
    return Math.fround(g[k]+gate*(.126*g[k]+1.65*du+2.26*dv+.696*ds))
  }
  return [part(0,.797,.429,-.304),part(1,-.561,.883,-.049),part(2,.227,.184,.975)]
}

// Project along the largest-magnitude axis in an orthonormal frame.
// Adjacent charts overlap using the same continuous, unit-energy
// weights as the renderer. The dry-ground path needs no gradient work.
const drainage=incision?.model===22001
const divideGain=drainage?11.2:1.65,slopeGain=drainage?5.72:2.26,gullyGain=drainage?1.817:.696
function rockBudget(h,raw,derivatives){
  const gate=h/(h+135),area=h*h+64,guard=1.11*raw
  const inv=1/Math.sqrt(area+guard*guard),signal=raw*inv
  if(!derivatives)return h*gate*(0.364+signal)
  const base=gate*((2-gate)*(0.364+signal)-h*h*inv*inv*signal)
  return [base,h*gate*area*inv*inv*inv]
}
const axes=[[.36,.48,-.80],[-.80,.60,0],[.48,.64,.60]]
const width=6.25
function window(x){
  const u=Math.max(0,Math.min(1,x))
  return u*u*(3-2*u)
}
function facet(e,n,mid,rim,face,grad){
  const p=phase(e*0.001289817232376-n*0.000201044386423-mid*0.001713215797553+359.78934*face,
                e*0.000201044386423+n*0.001289817232376+rim*0.001163817305272+856.15934*face,0,grad)
  const a=phase(-e*0.006552083333333+n*0.00809375-mid*0.00426556285265+p*0.0826608+751.25934*face,
                e*0.00809375+n*0.006552083333333+rim*0.002614933215059+p*0.048402+1247.62934*face,1,grad)
  const b=phase(e*0.0305+n*0.028375-rim*0.007674559805707+p*0.034393-a*0.0384+1142.72934*face,
                -e*0.028375+n*0.0305-mid*0.005734712857475-p*0.036494+a*0.0259668+1639.09934*face,2,grad)
  return p*divideGain+a*slopeGain+b*gullyGain
}
function sampleMantle(x,y,z,hill,summit,ridge,g=null,mid=null,rim=null,deposit=null){
  if(hill<=8047)return g||0
  const t=Math.min(1,(hill-8047)/406),mask=t*t*(3-2*t)
  const l=.36*x+.48*y-.80*z,m=-.80*x+.60*y,k=.48*x+.64*y+.60*z
  const dx=l*l*1e-14,dy=m*m*1e-14,dz=k*k*1e-14
  const a=window(.5+width*(dx-dy))*window(.5+width*(dx-dz))
  const b=window(.5+width*(dy-dz))*window(.5+width*(dy-dx))
  const c=window(.5+width*(dz-dx))*window(.5+width*(dz-dy))
  const inv=1/Math.sqrt(a*a+b*b+c*c)
  if(!g){
    let h=0
    if(a>0)h+=(a*inv)*facet(m,k,summit,ridge,0,null)
    if(b>0)h+=(b*inv)*facet(k,l,summit,ridge,1,null)
    if(c>0)h+=(c*inv)*facet(l,m,summit,ridge,2,null)
    if(drainage){
      if(deposit){
        const [base]=rockBudget(hill-8047,h,true)
        const t=Math.max(0,Math.min(1,base/.364))
        deposit.release=base*t*(2-t)
      }
      return rockBudget(hill-8047,h,false)
    }
    return mask*(.126*(hill-8047)+h)
  }
  const pos=[l,m,k],q=[dx,dy,dz],w=[a*inv,b*inv,c*inv]
  const slopes=[0,0,0],dw=[0,0,0],grad=new Float64Array(6)
  let raw=0
  for(let i=0;i<3;i++){
    if(!w[i])continue
    const u=(i+1)%3,v=(i+2)%3
    const z=facet(pos[u],pos[v],summit,ridge,i,grad)
    raw+=w[i]*z
    const a=Math.max(0,Math.min(1,.5+width*(q[i]-q[u])))
    const b=Math.max(0,Math.min(1,.5+width*(q[i]-q[v])))
    for(let j=0;j<3;j++){
      const E=axes[u][j],N=axes[v][j],gm=mid[j],gr=rim[j]
      const gp=grad[0]*(E*0.001289817232376-N*0.000201044386423-gm*0.001713215797553)
              +grad[1]*(E*0.000201044386423+N*0.001289817232376+gr*0.001163817305272)
      const ga=grad[2]*(-E*0.006552083333333+N*0.00809375-gm*0.00426556285265+gp*0.0826608)
              +grad[3]*(E*0.00809375+N*0.006552083333333+gr*0.002614933215059+gp*0.048402)
      const gb=grad[4]*(E*0.0305+N*0.028375-gr*0.007674559805707+gp*0.034393-ga*0.0384)
              +grad[5]*(-E*0.028375+N*0.0305-gm*0.005734712857475-gp*0.036494+ga*0.0259668)
      const p=pos[i]*axes[i][j]
      const du=(window(b)*a*(1-a)*(p-pos[u]*E)+window(a)*b*(1-b)*(p-pos[v]*N))*(width*12e-14)
      slopes[j]+=w[i]*(gp*divideGain+ga*slopeGain+gb*gullyGain)+inv*du*z
      dw[j]+=w[i]*du
    }
  }
  if(drainage){
    const [base,weight]=rockBudget(hill-8047,raw,true)
    return slopes.map((x,j)=>Math.fround(g[j]+base*g[j]+weight*(x-inv*dw[j]*raw)))
  }
  const gate=t*(1-t)*(6/406)*(.126*(hill-8047)+raw)
  for(let j=0;j<3;j++){
    const slope=.126*g[j]+slopes[j]-inv*dw[j]*raw
    slopes[j]=Math.fround(g[j]+mask*slope+gate*g[j])
  }
  return slopes
}

// Read once per process, as in the rendering worker.
export const sampleSheet=drainage||true?sampleMantle:sampleCartesian
