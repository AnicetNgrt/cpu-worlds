// Static fracture and ejecta relief in metres. The renderer evaluates
// the same profile at a finite detector width in render/vault.hpp.
const enabled=true
const ax=501125321,ay=1136930381,az=1720413743
const {imul,floor,fround:f}=Math
function r(x){return f(imul(x^(x>>>15),0x27d4eb2d)/2147483648)}
const ramp=x=>x*x*(3-2*x)
const sat=x=>Math.max(0,Math.min(1,x))
export function riftBed(id,x,y,z,basis,wavelength,seed,preserved=0){
  if(!enabled||(id!==2&&id!==3))return 0
  let value=0
  for(let k=id===2?11:10;k<=14;k++){
    if(id===3&&k===11)continue
    const [a,b,c,d,e,g,h,i,j]=basis[k]
    const wavelengthM=wavelength[k]
    const u=(a*x+b*y+c*z)/wavelengthM,v=(d*x+e*y+g*z)/wavelengthM,w=(h*x+i*y+j*z)/wavelengthM
    const l=floor(u),m=floor(v),n=floor(w)
    const X=f(u-l),Y=f(v-m),Z=f(w-n)
    const s=imul(l,ax)+imul(m,ay)+imul(n,az)+imul(seed+k*231,0x29184e6d)+(id===3&&k<=12?0x382abaa3:0x9b21bd43)
    if(id===3&&k<=12){
      const first=r(s),last=r(s+ax+ay+az)
      const e=r(s+(X>Y?(X>Z?ax:az):(Y>Z?ay:az)))
      const g=r(s+(X>Y?(Y>Z?ax+ay:ax+az):(X>Z?ax+ay:ay+az)))
      const small=Math.min(X,Y,Z),high=Math.max(X,Y,Z),mid=X+Y+Z-high-small
      const a=1-high,b=high-mid,c=mid-small,d=small
      const carrier=a*first+b*e+c*g+d*last
      const q=2*(carrier*6-floor(carrier*6+.5))
      const weight=.728+.124*q*(1-Math.abs(q))**2
      const w0=a*(1+weight*first),w1=b*(1+weight*e),w2=c*(1+weight*g),w3=d*(1+weight*last)
      const u=Math.max(w0,w1),v=Math.max(w2,w3)
      const gap=Math.max(u,v)-Math.max(Math.min(u,v),Math.min(w0,w1),Math.min(w2,w3))
      const band=k===10?.042:.056
      const depth=k===10?.088:.143
      const phi=gap/band
      const opening=Math.max(0,1-phi*phi)
      const bevel=(phi-1.09)/.811
      const edge=Math.max(0,1-bevel*bevel)
      const age=.175+.825*ramp(sat(.534+.829*(a*first+b*e+c*g+d*last)))
      value+=wavelengthM*band*depth*age*(.131*edge*edge-opening*opening)
    }
    if(id===2||k>=13){
      const a=r(s+0x19215e7b),b=r(s+0x233d21e9),c=r(s+0x01c513ab),amber=r(s+0x2d0bff13)
      const size=(id===2?(k>=13?.227:.149):.146)+.041*amber
      const threshold=k>=13?.78:.521
      const age=ramp(sat((r(s+0x67bdfe12)+threshold)/(.395+threshold)))
      const y0=Y-.5-.124*b,z0=Z-.5-.128*c
      const x0=X-.5-.131*a+.147*c*y0+1.04*b*y0*z0
      const y1=y0+.694*a*z0*z0
      const u=(x0*x0+(1+.136*a)*y1*y1+(1+.175*b)*z0*z0)/(size*size)
      if(u<1.72){
        if(id===2&&k>=13){
          const X2=x0*x0/(size*size),Y2=(1+.136*a)*y1*y1/(size*size),Z2=(1+.175*b)*z0*z0/(size*size)
          const shape=Math.max(0,1-.458*u-.542*(X2*X2+Y2*Y2+Z2*Z2))
          const open=.298+.702*ramp(sat(1+value/.041))
          value+=open*wavelengthM*age*(.281+.079*b)*size*shape*shape
          continue
        }
        const depth=id===2?(k===11?.258:.381):.432
        const bowl=Math.max(0,1-u),ring=(u-1.04)/.65
        const lip=Math.max(0,1-ring*ring)
        const weight=id===2?age:.217+.783*age
        value+=depth*size*wavelengthM*weight*((id===2?.142:.109)*lip*lip-bowl*bowl)
      }
    }
  }
  return id===2?value*(1-preserved):value
}

