import {readFileSync,statSync} from "node:fs"
import {terraces as lots} from './terrace.mjs'

function read(id,series,radius,key,path) {
  const name=process.env[key]
  if(name===undefined){
    if(!statSync(path,{throwIfNoEntry:false})?.isFile())return null
  }else if(!name)return null
  else path=name
  const stat=statSync(path)
  if(!stat.isFile()||stat.size<128||stat.size>1024*1024*1024||stat.size%4)
    throw Error("invalid planetary atlas file")
  const raw=readFileSync(path)
  const data=new Uint32Array(raw.buffer,raw.byteOffset,raw.length/4)
  const [signature,schema,version,body,n,stride,r,fields,iterations,count,checksum]=data
  if(signature!==0x31414750||schema!==1||version!==series||body!==id||r!==radius||
      n<128||n>8192||(n&(n-1))||stride!==n+2||fields!==3||!iterations||iterations>4096||
      data.length!==count||count!==32+3*stride*stride)
    throw Error("incompatible planetary atlas")
  let check=2166136261
  for(let i=32;i<count;i++)check=Math.imul(check^data[i],16777619)
  if((check>>>0)!==checksum)throw Error('damaged planetary atlas')
  return {data,n,stride,radius,checksum}
}
export const records=[
  null,null,
  read(2,8701,1420000,'PERI_CINDER','maps/cinder.pga'),
  read(3,21501,14000000,'PERI_VESPER','maps/vesper.pga'),
  read(4,8501,11000000,'PERI_GLACIA','maps/glacia.pga')
]
function basis(i,t){
  if(i===1)return .75-t*t
  const u=.5+(i===2?t:-t)
  return .5*u*u
}
// Fraction of buried relief exposed by mechanical failure. Match the
// per-column mixture at the renderer's nine spline controls (paleo.hpp).
const rock=[null,null,[.017,.626,1],[0,.467,1.148],[.048,.771,1.074]]
// Interpolate local rock height and unresolved relief in one quadratic
// partition of unity. Keep a quiet zone around the cut-and-fill grades.
export function paleoterrain(id,x,y,z,height,base){
  const chart=records[id]
  if(!chart)return height
  const {n,stride,data,radius}=chart
  const [offset,damage,exposed]=rock[id]
  const lot=lots[id-2]
  const da=x-radius*lot.up[0],db=y-radius*lot.up[1],dc=z-radius*lot.up[2]
  const r=Math.sqrt(da*da+db*db+dc*dc)
  if(r<=8000)return height
  const v=Math.min(1,(r-8000)/45600)
  const w=v*v*(3-2*v)
  const inv=1/(Math.abs(x)+Math.abs(y)+Math.abs(z)),fold=Math.max(0,-y)
  const u=(1+(x+(x<0?-fold:fold))*inv)*(.5*n)
  const t=(1+(z+(z<0?-fold:fold))*inv)*(.5*n)
  const i=Math.max(0,Math.min(n-1,Math.floor(u))),j=Math.max(0,Math.min(n-1,Math.floor(t)))
  // The lunar tether lies on the opposite hemisphere from the graded
  // landing strip. Its surveyed bed includes the old burial profile.
  // The direction (-12,-13,12) maps to (6/37,31/37). Protect all nine
  // spline controls and taper in control space for a C1 transition.
  const cx=i-.5-6*n/37,cz=j-.5-31*n/37
  const inner=2.25+.009*n,outer=inner+.008*n
  const protectedSite=id===2&&cx*cx+cz*cz<(outer+3)*(outer+3)
  let h=0,ratio=0
  for(let b=0;b<3;b++){
    const by=basis(b,t-j-.5)
    for(let a=0;a<3;a++){
      const m=data[32+(j+b)*stride+i+a],gain=by*basis(a,u-i-.5)
      h+=gain*((m&65535)-32768)*.25
      const buried=.185+1.062*((m>>>16)&255)/255
      let area=offset+damage*(m>>>24)/255
      if(protectedSite){
        const d2=(cx+a)*(cx+a)+(cz+b)*(cz+b)
        const q=Math.max(0,Math.min(1,(d2-inner*inner)/(outer*outer-inner*inner)))
        area*=q*q*(3-2*q)
      }
      ratio+=gain*(buried+area*(exposed-buried))
    }
  }
  return height+w*(h+(ratio-1)*(height-base))
}
