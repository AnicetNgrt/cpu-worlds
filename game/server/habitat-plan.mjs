// Solenne Quay, quantities in metres in the east / up / approach frame.
// The pilot and renderer share the same geometry. The deployment generator
// writes the static solid list once for the native CPU renderer.
import {refinery} from './habitat-refinery.mjs'
export const radial=[-.43674475457084355,.23347982610153134,-.86875841875544]
export const east=[.3774976201995717,.9241550930503627,.058591046523639785]
export const altitude=.174
export const sites=[[0,0,0,0]]
export const kinds=['porcelain','shell','keel','brass','facade','amber','signal','atrium',
  'slate','landing','promenade','red','jade','glass','roof','steel','white','saffron','fabric','rubber']
export function foundations(){
  const p=[]
  const tau=Math.PI*2
  const solid=(type,skin,x,y,z,w,h,d,a=0)=>{
    const m=kinds.indexOf(skin)
    if(m<0||![x,y,z,w,h,d,a].every(Number.isFinite)||Math.min(w,h,d)<=0)throw Error('Invalid building')
    p.push([type,m,x,y,z,w,h,d,a])
  }
  const box=(...v)=>solid(0,...v)
  const drum=(...v)=>solid(1,...v)
  const egg=(...v)=>solid(2,...v)
  const rod=(skin,x,y,z,u,v,w,r)=>p.push([3,kinds.indexOf(skin),x,y,z,u,v,w,r])
  function bridge(x,z,u,w,y,b=18){
    const dx=u-x,dz=w-z,length=Math.hypot(dx,dz),a=Math.atan2(dx,dz)
    for(const [skin,width,off,height]of[['keel',b*.62,-6,9],['brass',b+.2,-2.54,.8],['shell',b,-1.62,2.42],
        ['promenade',b-.4,-.23,.46]]){
      box(skin,(x+u)/2,y+off,(z+w)/2,width,height,length,a)
    }
    for(const side of [-.47,.47]){
      const m=side*b*dz/length,n=-side*b*dx/length
      box('steel',(x+u)/2+m,y+.38,(z+w)/2+n,.24,.92,length,a)
      box('signal',(x+u)/2+m,y+.93,(z+w)/2+n,.23,.087,length,a)
      for(let j=0;j<4;j++){
        const point=t=>[x+m+dx*t,z+n+dz*t]
        const [ax,az]=point(j/4),[bx,bz]=point((j+.5)/4),[cx,cz]=point((j+1)/4)
        rod('steel',ax,y-2,az,bx,y-14,bz,.88)
        rod('steel',bx,y-14,bz,cx,y-2,cz,.88)
      }
    }
  }
  // Raised dimensional wayfinding. A glyph is a sequence of pen strokes,
  // each encoded as (column,row), with the baseline at row zero.
  const strokes={
    A:'003660 1252',B:'00064665545303 5352615000',
    C:'65560601005061',D:'00064665504000',
    E:'66060060 0343',F:'000666 0343',G:'655606010050636333',
    H:'0006 6066 0363',I:'0600',J:'066661500001',K:'0006 0266 2360',
    L:'060060',M:'0006336660',N:'00066066',O:'105061655616050110',
    P:'00065665545303',Q:'105061655616050110 3260',
    R:'00065665545303 3360',S:'6556160504145261501001',
    T:'0666 3630',U:'060110506166',V:'063066',W:'0601336166',X:'0660 0066',
    Y:'063366 3330',Z:'06660060',0:'105061655616050110 1165',1:'152620 0040',
    2:'0516566564500060',3:'06566554336362515000',4:'4640 0663 0363',5:'66060353626150501001'
  }
  function nameplate(text,x,y,z,h,face='white',gap=.98){
    let u=x+(text.length-1)*gap*h*.5
    for(const c of text){
      if(c!==' '){
        for(const path of strokes[c].split(' ')){
          let last
          for(let index=0;index<path.length;index+=2){
            const pt=[u-(+path[index]-3)*h*.111,y+(+path[index+1]-3)*h/6,z]
            if(last)rod(face,...last,...pt,.043*h)
            last=pt
          }
        }
      }
      u-=gap*h
    }
  }
  refinery({box,egg,drum,rod,bridge,nameplate})
  return p
}
