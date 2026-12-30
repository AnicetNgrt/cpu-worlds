import {life} from './life-store.mjs'
import {assemble} from './alluvial.mjs'
// The canopy model lives in planetary material coordinates. Four dry
// matter pools occupy each site. Decomposition releases minerals into
// the soil. Every unit consumed by new wood comes out of that reserve.
// Seed dispersal and fire reach the six neighbouring stands each epoch.
// All exchanges use integer arithmetic shared with succession.hpp.
const size=32,cells=size*size*size,epochs=48
const {min,max,floor,abs,imul,sqrt}=Math
function seed(x){
  x^=x>>>16;x=imul(x,0x7feb352d);x^=x>>>15;x=imul(x,0x846ca68b)
  return (x^(x>>>16))>>>0
}
function neighbors(index){
  const x=index&31,y=(index>>5)&31,z=index>>10
  return [index+(x===0?31:-1),index+(x===31?-31:1),
          index+(y===0?992:-32),index+(y===31?-992:32),
          index+(z===0?31744:-1024),index+(z===31?-31744:1024)]
}
export function grow(stats){
  const field=()=>new Int32Array(cells),adjacent=new Int32Array(6*cells)
  const rain=field(),heat=field(),temp=field()
  let a=field(),b=field(),c=field(),litter=field(),fire=field()
  let A=field(),B=field(),C=field(),L=field(),F=field()
  let transfers=0,burns=0,growth=0,dead=0
  for(let p=0;p<cells;p++){
    adjacent.set(neighbors(p),6*p)
    let v=seed(p+407921)
    rain[p]=(v&255)-128
    heat[p]=((v>>>8)&255)-128
    a[p]=((v>>>16)&15)+1;b[p]=((v>>>20)&15)+1;c[p]=((v>>>24)&15)+1
    litter[p]=(v>>>28)*2
  }
  for(const field of [rain,heat]){
    for(let i=0;i<5;i++){
      for(let p=0;p<cells;p++){
        let s=6*field[p]
        for(let j=6*p;j<6*p+6;j++)s+=field[adjacent[j]]
        temp[p]=floor((s+6)/12)
      }
      field.set(temp)
    }
    for(let p=0;p<cells;p++)field[p]=min(255,max(0,128+4*field[p]))
  }
  for(let year=0;year<epochs;year++){
    const front=(seed(year+60793)&127)-68
    for(let p=0;p<cells;p++){
      let sp=0,sb=0,sc=0,ember=0
      for(let j=6*p;j<6*p+6;j++){
        const i=adjacent[j]
        sp+=a[i];sb+=b[i];sc+=c[i];ember+=fire[i]
      }
      const old=a[p]+b[p]+c[p],soil=255-old-litter[p]
      const v=seed(p+year*cells+991581)
      const wet=min(255,max(0,rain[p]+front+(litter[p]>>1)-(old>>3)))
      const hot=heat[p],light=255-old
      const spread=max(0,181-wet)*(old+litter[p])
      const burn=old>45&&((v&65535)<((spread*(9+ember*281))>>10))
      F[p]=burn?1:0
      const drought=max(0,76-wet),cold=max(0,82-hot)
      const dieP=min(a[p],(a[p]*(7+(drought>>2)+max(0,hot-169)+(burn?133:0))+((v>>>16)&255))>>8)
      const dieB=min(b[p],(b[p]*(5+(drought>>1)+(cold>>1)+(burn?202:0))+((v>>>20)&255))>>8)
      const dieC=min(c[p],(c[p]*(15+(old>>4)+(cold>>1)+(burn?94:0))+(v>>>24))>>8)
      const loss=dieP+dieB+dieC
      const decay=min(litter[p],(litter[p]*(19+(wet>>3)+(hot>>4))+(v&255))>>8)
      const nextSoil=soil+decay
      const pine=max(4,224-hot+(wet>>2))
      const broad=max(4,wet+(hot>>1)-41)
      const pioneer=max(4,106+(hot>>2)+(light>>1)-(wet>>2))
      const wp=(a[p]*22+sp+37)*pine
      const wb=(b[p]*25+sb+28)*broad
      const wc=(c[p]*19+sc+126)*pioneer
      const total=wp+wb+wc+1
      const available=burn?0:((nextSoil*(31+wet+(hot>>2)+(light>>2))+(v&1023))>>10)
      const gp=min(available,floor((available*wp+(v&8191))/total))
      const gb=min(available-gp,floor((available*wb+((v>>>13)&8191))/total))
      const gc=available-gp-gb
      A[p]=a[p]-dieP+gp;B[p]=b[p]-dieB+gb;C[p]=c[p]-dieC+gc
      L[p]=litter[p]+loss-decay
      if(stats){
        transfers+=decay;burns+=F[p];growth+=available;dead+=loss
        if(soil<0||gp<0||gb<0||gc<0||L[p]+A[p]+B[p]+C[p]+nextSoil-available!==255)throw Error('organic exchange')
      }
    }
    let tmp=a;a=A;A=tmp;tmp=b;b=B;B=tmp;tmp=c;c=C;C=tmp
    tmp=litter;litter=L;L=tmp;tmp=fire;fire=F;F=tmp
  }
  const cover=new Uint32Array(cells)
  for(let p=0;p<cells;p++)cover[p]=a[p]|(b[p]<<8)|(c[p]<<16)|(litter[p]<<24)
  if(stats)Object.assign(stats,{growth,dead,burns,transfers})
  return cover
}
const brood=[[-4604363.8,-303106.12,8871750.71],[-4604296.96,-303512.48,8871771.51],[-5565389.3,4711067.58,6843411.73],[-5397127.78,5817546.84,6084994.7]]
const ramp=v=>v<0?0:v>1?1:v*v*(3-2*v)
const blend=(a,b,t)=>a+(b-a)*t
const clamp=v=>min(1,max(0,v))
const cover=life?null:grow()
export function settle(reserve,x,y,z,opening,bank,isle){
  // Conserved roost terraces. The present nesting generation keeps
  // its old supports while forest succession proceeds outside it.
  let wild=1
  for(const [a,b,c] of brood){
    if(abs(x-a)>212)continue
    const d2=(x-a)**2+(y-b)**2+(z-c)**2
    wild=min(wild,ramp((sqrt(d2)-126)/86))
  }
  const r=1/(abs(x)+abs(y)+abs(z)),f=max(0,-y)
  if(life){
    const {n,width,trees,herbs}=life
    const a=(1+(x+(x<0?-f:f))*r)*(.5*n)+.5
    const b=(1+(z+(z<0?-f:f))*r)*(.5*n)+.5
    const i=floor(a),j=floor(b),base=i+j*width
    const read=(table,k)=>{
      const v=q=>(table[base+q]>>>k)&255
      return blend(blend(v(0),v(1),a-i),blend(v(width),v(width+1),a-i),b-j)*(1/255)
    }
    let conifer=read(trees,0),deciduous=read(trees,8),humid=read(trees,16),savanna=read(trees,24)
    let grass=read(herbs,0),tundra=read(herbs,8),scrub=read(herbs,16),sedges=read(herbs,24)
    if(isle){      // plants of the wet tropics instead of the empty sea floor of the plant map, as isles::settle
      const {green,share}=isle,put=(v,want)=>v+(green/Math.max(1e-6,share)*want-v)*share
      conifer=put(conifer,0);deciduous=put(deciduous,.06);humid=put(humid,.76);savanna=put(savanna,.05);grass=put(grass,.10);tundra=put(tundra,0);scrub=put(scrub,.02);sedges=put(sedges,.06)
    }
    if(bank){
      const adjusted=assemble({conifer,deciduous,humid,savanna,grass,tundra,scrub,sedges},bank)
      ;({conifer,deciduous,humid,savanna,grass,tundra,scrub,sedges}=adjusted)
    }
    const timber=conifer+deciduous+humid+savanna
    const recruitment=ramp((clamp(timber)-.013)*1.297)
    const spacing=clamp(.387+1.044*opening+.261*clamp(timber))
    const roots=clamp(1.18*recruitment*spacing+.067*opening)
    const amount=blend(opening,roots,wild)
    const pine=conifer*243,broad=deciduous*244+humid*127,pioneer=savanna*276+humid*95
    const soil=clamp(.115+sedges*1.42+humid*1.37+deciduous*.917+conifer*.61+grass*.41+savanna*.279)
    const mature=ramp((timber-.117)/.615)
    const dry=clamp(.041+scrub*1.35+grass*.47+savanna*1.04-humid*.51)
    const litter=clamp(grass+tundra+scrub+sedges+.311*timber)*255
    return {amount,wild,mature,pine,broad,pioneer,soil,litter,dry,grant:bank?.available||0}
  }
  const u=(1+(x+(x<0?-f:f))*r)*176+.5,v=(1+(z+(z<0?-f:f))*r)*176+.5
  const i=floor(u),j=floor(v),q=i+j*354
  const soil=blend(blend(reserve[q],reserve[q+1],u-i),
                   blend(reserve[q+354],reserve[q+355],u-i),v-j)/255
  const a=x/128,b=y/128,c=z/128
  const X=floor(a),Y=floor(b),Z=floor(c),U=ramp(a-X),V=ramp(b-Y),W=ramp(c-Z)
  const get=(x,y,z)=>cover[(x&31)+32*(y&31)+1024*(z&31)]
  const field=mask=>{
    const row=(y,z)=>blend((get(X,y,z)>>>mask)&255,(get(X+1,y,z)>>>mask)&255,U)
    return blend(blend(row(Y,Z),row(Y+1,Z),V),blend(row(Y,Z+1),row(Y+1,Z+1),V),W)
  }
  const pine=field(0),broad=field(8),pioneer=field(16),litter=field(24)
  const timber=pine+broad+pioneer
  const mature=ramp((timber-122)/91)
  // Match the latitude of the descending dry belt in rainfall.hpp.
  // Pockets above productive alluvium retain a dispersed savanna.
  const x0=x*1e-7,y0=y*1e-7,z0=z*1e-7
  const belt=abs(y0+.074*x0-.053*z0+.147*x0*z0+.068*y0*(x0*x0-z0*z0))
  const dry=ramp((.241-abs(belt-.456))/.188)*ramp((.988-soil)/.437)
  const roots=clamp(.24*opening+.816*ramp((.687*opening+.653*mature+.476*soil-.502)/.82))
  const amount=blend(opening,roots*(1-.872*dry),wild)
  return {amount,wild,mature,pine,broad,pioneer,soil,litter,dry}
}
export function growStem(site,lat,height,roll,age){
  const alpine=ramp((height-8110)/1580+.78*abs(lat)-.19)
  const humidity=site.soil
  const pine=(18+site.pine)*(.64+2.7*alpine)
  const broad=(26+site.broad)*(1.36-.89*alpine)
  const fan=(16+site.pioneer)*(.96+.29*humidity)
  const total=pine+broad+fan
  const l=blend(.266,pine/total,site.wild)
  const h=blend(.81,1-fan/total,site.wild)
  const type=site.wild===0?roll:roll<l ? .11 : roll>h ? .93 : .54
  const vigor=clamp(.683*site.mature+.33*humidity-.177*alpine-.435*site.dry)
  const stature=blend(1,.83+.524*vigor+.481*vigor*age*age*age,site.wild)
  // Same mature stand and competition law as render/stature.hpp.
  const reach=site.mature*humidity*humidity*(1-.50*alpine)*(1-.75*site.dry)
  let width=1+site.wild*(.482*reach+.163*site.dry)
  if(site.grant)width=1+(width-1)*(1-.78*site.grant)
  const intercept=1+site.wild*(-.086-.163*site.dry-.079*alpine+.059*reach)
  const leader=site.wild*(.11+.541*reach)
  const length=intercept+leader*age
  const stout=1+site.wild*(.173*site.dry+.123*reach+.051*alpine)
  return {type,stature:stature*length,stout,survival:1/(width*width)}
}
