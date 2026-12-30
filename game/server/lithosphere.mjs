import {solid} from './plate-store.mjs'
// Same integer drainage graph as render/lithosphere.hpp. A planet is
// generated once, independently of camera position or incoming pilots.
const N=352,count=N*N,width=N+2
const poles=[
  [-965,760,3907,3843,-1933,-1919],
  [1273,-288,3883,-3992,1809,366],
  [-2208,-973,3310,675,733,-3403],
  [257,2396,3312,-4251,1832,127],
  [856,-2381,3221,295,-1845,169],
  [-3046,1013,2544,2243,-1397,-1892],
  [2512,1388,2923,82,2784,3094],
  [-1643,-2892,2390,-115,1353,2064],
  [-648,3404,2184,2658,-1626,3118],
  [2710,-1953,2370,-558,2984,-550],
  [-3812,-268,1474,-557,1581,-3129],
  [1893,3180,1756,4716,-1847,3760],
  [457,-3745,1594,1017,3176,-4009],
  [-3269,2315,854,270,-814,1103],
  [3844,-209,1397,-3452,210,-3099],
  [-2752,-2972,609,-330,-2300,-3333],
  [423,4038,541,254,4046,1064],
  [2487,-3204,573,-2212,158,-2839],
  [-4024,702,-304,-428,-4253,-1155],
  [3290,2437,146,669,3864,-2248],
  [-935,-3978,-287,-1355,-307,-2491],
  [-1343,3805,-702,-1972,-3779,-1801],
  [3929,-1122,-280,1121,4684,-801],
  [-3408,-1901,-1244,1221,2745,2137],
  [2168,3296,-1102,752,2253,-1089],
  [1471,-3642,-1164,2914,-71,-1239],
  [-3127,1812,-1928,1927,4986,-3987],
  [3747,581,-1548,-3301,-1108,-3803],
  [-1883,-2869,-2235,1607,-3555,2076],
  [8,3291,-2438,-1836,630,-2763],
  [2810,-2082,-2132,2546,2655,-3909],
  [-2806,-464,-2948,4063,-2444,-439],
  [2269,2050,-2724,78,1189,-395],
  [453,-2765,-2988,-3196,-2149,-3575],
  [-1053,1914,-3465,-3514,-1480,-3849],
  [2377,-274,-3324,1314,-2787,-375],
  [-1027,-883,-3866,539,3079,-1074],
  [669,859,-3949,460,1800,-2252]
]
const soundings=[
  [-460425,-30355,887179],
  [-539710,581762,608495],
  [-680275,363584,636422],
  [-503904,169364,846993],
  [-556540,471100,684345],
  [-504430,675056,538378],
  [-853258,-425418,301612],
  [-326304,424052,844811],
  [-620510,36509,783349],
  [-916664,-333901,219630],
  [-802781,-130977,581711],
  [-423346,617123,663278],
  [-750193,17844,660978],
  [-905740,-262093,333080],
  [-391290,278058,877255],
  [-871537,-211040,442589],
  [-920295,380295,-91830],
  [-711340,352708,-607941],
  [-627728,291764,-721687],
  [-460168,-30011,887324],
  [-895006,435665,-95712],
  [-546867,787580,283997],
  [-830372,292832,474059],
  [-802607,184671,567203]
]
const rounded=x=>Math.floor(x+.5)
function fold(x,y){
  if(x<0||x>=N){x=x<0?-1-x:2*N-1-x;y=N-1-y}
  if(y<0||y>=N){y=y<0?-1-y:2*N-1-y;x=N-1-x}
  return y*N+x
}
function smooth(x){
  x=Math.max(0,Math.min(1,x))
  return x*x*(3-2*x)
}
export function generate(platform){
  const datum=new Uint32Array(width*width)
  const make=()=>new Int32Array(count)
  const xNode=make(),yNode=make(),zNode=make(),base=make(),bed=make()
  const area=make(),moist=make(),flow=make(),solid=make(),thrust=make()
  const wind=make(),stress=make(),clay=make(),mask=make(),edges=new Int32Array(8*count)
  for(let p=0;p<count;p++){
    let i=p%N,j=(p/N)|0
    let a=2*i+1-N,b=2*j+1-N,c=N-Math.abs(a)-Math.abs(b)
    if(c<0){const t=a;a=Math.sign(a)*(N-Math.abs(b));b=Math.sign(b)*(N-Math.abs(t))}
    const r=N/Math.sqrt(a*a+b*b+c*c)
    const x=a*r/N,y=c*r/N,z=b*r/N
    xNode[p]=rounded(x*4096);yNode[p]=rounded(y*4096);zNode[p]=rounded(z*4096)
    area[p]=rounded(4*r*r*r)
    base[p]=rounded(platform(x*1e7,y*1e7,z*1e7))
    let first=-33554432,second=first,one=0,two=0
    for(let t=0;t<poles.length;t++){
      const k=poles[t],score=xNode[p]*k[0]+yNode[p]*k[1]+zNode[p]*k[2]
      if(score>first){two=one;second=first;one=t;first=score}
      else if(score>second){second=score;two=t}
    }
    const f=poles[one],g=poles[two],dx=g[0]-f[0],dy=g[1]-f[1],dz=g[2]-f[2]
    const u=f[3]-g[3],v=f[4]-g[4],w=f[5]-g[5]
    const d=Math.sqrt(dx*dx+dy*dy+dz*dz)
    const speed=((v*z-w*y)*dx+(w*x-u*z)*dy+(u*y-v*x)*dz)/(4096*d)
    const rim=smooth(1-(first-second)/(.079*4096*d))
    const compression=rim*smooth((speed+.09)/1.21)
    const extension=rim*smooth((.03-speed)/1.44)
    thrust[p]=rounded(2180*compression-1370*extension)
    stress[p]=rounded(55*compression+19*extension)
    let k=8*p
    for(let v=-1;v<=1;v++)for(let u=-1;u<=1;u++)if(u||v)edges[k++]=fold(i+u,j+v)
  }
  const tmp=make(),next=make(),order=make()
  const diffuse=field=>{
    for(let p=0;p<count;p++){
      let sum=8*field[p]
      for(let k=8*p;k<8*p+8;k++)sum+=field[edges[k]]
      tmp[p]=rounded(sum/16)
    }
    field.set(tmp)
  }
  for(let k=0;k<3;k++){diffuse(thrust);diffuse(stress)}
  for(let p=0;p<count;p++){
    bed[p]=base[p]+thrust[p]
    let best=-33554432
    const east=Math.abs(yNode[p])>1911&&Math.abs(yNode[p])<3464?1:-1
    for(let k=8*p;k<8*p+8;k++){
      const q=edges[k],dot=east*(zNode[q]*xNode[p]-xNode[q]*zNode[p])
      if(dot>best){best=dot;wind[p]=q}
    }
    moist[p]=bed[p]<7790?100:43
  }
  const head=new Int32Array(32768),filled=make(),down=make()
  function add(p,h,q){
    filled[p]=h;down[p]=q
    next[p]=head[h];head[h]=p
  }
  for(let t=0;t<8;t++){
    head.fill(-1)
    for(let p=0;p<count;p++){
      const up=wind[p],lift=Math.max(0,bed[p]-bed[up])
      const loss=Math.min(moist[up],5+Math.floor(lift/71))
      const arrival=Math.min(100,moist[up]+4)
      tmp[p]=bed[p]<7790?100:arrival-loss
      flow[p]=area[p]*(3+loss+Math.floor(moist[up]/14))
      solid[p]=0;filled[p]=-1
      if(bed[p]<7470)add(p,7470,p)
    }
    let size=0
    for(let h=7470;h<head.length;h++)while(head[h]!==-1){
      let p=head[h];head[h]=next[p];order[size++]=p
      for(let k=8*p;k<8*p+8;k++){
        const q=edges[k]
        if(filled[q]<0)add(q,Math.max(h+1,bed[q]),p)
      }
    }
    for(let k=size;k-->0;){
      const p=order[k];moist[p]=tmp[p]
      let receiver=down[p]
      if(receiver===p){
        const deposit=Math.min(108,Math.floor(solid[p]/(2*area[p])))
        clay[p]+=deposit;bed[p]+=deposit
        continue
      }
      let maxSlope=-1
      for(let i=8*p;i<8*p+8;i++){
        const q=edges[i],dh=filled[p]-filled[q]
        if(dh<=0)continue
        const x=xNode[q]-xNode[p],y=yNode[q]-yNode[p],z=zNode[q]-zNode[p]
        const slope=dh*dh/(x*x+y*y+z*z)
        if(slope>maxSlope){maxSlope=slope;receiver=q}
      }
      const spill=filled[p]-bed[p],fall=Math.max(0,bed[p]-filled[receiver])
      const power=Math.floor(Math.sqrt(flow[p]))
      const erode=Math.min(Math.floor(fall/4),Math.floor((power+7)*Math.min(fall,2250)/590))
      const supply=solid[p]+erode*area[p]
      const capacity=erode*area[p]*3+Math.floor(fall/29)*power
      const settle=Math.min(16+Math.floor(spill/3),Math.floor(Math.max(0,supply-capacity)/(area[p]*2)))
      bed[p]+=settle-erode;clay[p]+=settle
      flow[receiver]+=flow[p];solid[receiver]+=supply-settle*area[p]
    }
  }
  for(let p=0;p<count;p++){
    const land=smooth((bed[p]-7160)/2750),rock=smooth((bed[p]-8240)/2650)
    let slope=0
    for(let i=p*8;i<p*8+8;i++)slope=Math.max(slope,Math.abs(bed[p]-bed[edges[i]]))
    const fractured=smooth((slope-230)/1060)
    const coarse=rounded(26+25*land+18*rock+19*fractured)
    const flats=Math.min(15,Math.floor(clay[p]/9))
    stress[p]=Math.max(21,Math.min(96,coarse+stress[p]-flats))
    thrust[p]=bed[p]-base[p]
  }
  for(let i=0;i<2;i++){diffuse(thrust);diffuse(stress)}
  let record=0
  for(const [x,y,z] of soundings){
    record++
    const f=Math.max(0,-y),d=Math.abs(x)+Math.abs(y)+Math.abs(z)
    const i=Math.floor((1+(x+(x<0?-f:f))/d)*(.5*N)-.5)
    const j=Math.floor((1+(z+(z<0?-f:f))/d)*(.5*N)-.5)
    for(let v=j-2;v<=j+2;v++)for(let u=i-2;u<=i+2;u++){
      const p=fold(u,v)
      if(!mask[p])mask[p]=record
    }
  }
  datum.gauge=new Uint8Array(datum.length)
  datum.soil=new Uint8Array(datum.length)
  for(let y=-1;y<=N;y++)for(let x=-1;x<=N;x++){
    const p=fold(x,y)
    const slope=(u,v)=>{
      const before=thrust[fold(x-u,y-v)],after=thrust[fold(x+u,y+v)]
      const magnitude=Math.min(15,Math.floor((Math.abs(after-before)+72)/144))
      return 16+(after<before?-magnitude:magnitude)
    }
    datum.gauge[(y+1)*width+x+1]=mask[p]
    const runoff=Math.min(57,Math.floor(Math.sqrt(flow[p]/area[p])*5))
    const reserve=33+2*moist[p]+runoff+Math.min(54,clay[p]>>1)-Math.floor(stress[p]/3)
    datum.soil[(y+1)*width+x+1]=Math.min(255,Math.max(0,reserve))
    datum[(y+1)*width+x+1]=(thrust[p]+8192)|(slope(1,0)<<14)|(slope(0,1)<<19)|(stress[p]<<24)|((mask[p]!==0)<<31)
  }
  return datum
}
const lerp=(a,b,t)=>a+(b-a)*t
export function steer(datum,a,b,c,dm=null){
  const r=1/(Math.abs(a)+Math.abs(b)+Math.abs(c)),f=Math.max(0,-b)
  const u=(a+(a<0?-f:f))*r,v=(c+(c<0?-f:f))*r
  const i=((1+u)*(.5*N)+.5)|0,j=((1+v)*(.5*N)+.5)|0
  const guide=datum.gauge[i+j*width]
  if(!guide)return 1
  const station=soundings[guide-1]
  const x=a-10*station[0],y=b-10*station[1],z=c-10*station[2]
  const d=Math.sqrt(x*x+y*y+z*z)
  const s=Math.max(0,Math.min(1,(d-9400)/(36200-9400)))
  if(dm){
    const scale=6*s*(1-s)/Math.max(1,d*(36200-9400))
    dm[0]=Math.fround(x*scale);dm[1]=Math.fround(y*scale);dm[2]=Math.fround(z*scale)
  }
  return s*s*(3-2*s)
}
export function sample(datum,a,b,c,ridge,gain){
  if(gain===0)return 0
  const r=1/(Math.abs(a)+Math.abs(b)+Math.abs(c)),f=Math.max(0,-b)
  const u=(a+(a<0?-f:f))*r,v=(c+(c<0?-f:f))*r
  const N=solid?solid.n:352,width=N+2,unit=solid?24:72
  if(solid)datum=solid.bed
  let x=(1+u)*(.5*N)+.5,y=(1+v)*(.5*N)+.5
  const i=x|0,j=y|0,k=i+j*width
  x-=i;y-=j
  const q=datum[k],s=datum[k+1],t=datum[k+width],w=datum[k+width+1]
  const sx=x*x*(3-2*x),sy=y*y*(3-2*y),fx=x*(1-x),fy=y*(1-y)
  const hx0=lerp((((q>>>14)&31)-16)*unit,(16-((s>>>14)&31))*unit,x)
  const hx1=lerp((((t>>>14)&31)-16)*unit,(16-((w>>>14)&31))*unit,x)
  const hy0=lerp((((q>>>19)&31)-16)*unit,(16-((t>>>19)&31))*unit,y)
  const hy1=lerp((((s>>>19)&31)-16)*unit,(16-((w>>>19)&31))*unit,y)
  const h0=lerp((q&16383)-8192,(s&16383)-8192,sx)+hx0*fx
  const h1=lerp((t&16383)-8192,(w&16383)-8192,sx)+hx1*fx
  const r0=lerp(((q>>>24)&127)*(1/80),((s>>>24)&127)*(1/80),sx)
  const r1=lerp(((t>>>24)&127)*(1/80),((w>>>24)&127)*(1/80),sx)
  return gain*(lerp(h0,h1,sy)+lerp(hy0,hy1,sx)*fy+(lerp(r0,r1,sy)-1)*ridge)
}
