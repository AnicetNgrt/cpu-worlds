// Gateway sections in the joint Pelagos–Cinder chart for cable v1.
// Emit circular frusta with base, top, two centres, radii, bore and,
// for a spoke, the horizontal axis and its elevation. Units are metres.
import {sockets} from './trunk-sockets.mjs'

const {min,max,abs,exp,sin,cos,PI,floor,imul}=Math
const TAU=2*PI,RING=8846000,TOP=9942102.08,KNOT=TOP-260000
const bundle=[[1,0,.42,0],[7,.62,.125,.21],[13,.84,.085,.32],[9,.99,.05,0]]
const lanes=[0,1,3,4,6,7].map(i=>[cos(TAU*(i+.5)/9),sin(TAU*(i+.5)/9)])
const conductor=y=>900+1500*exp(-y/900000)+500*exp(-y/40000)
export const width=y=>{
  const d=(y-RING)/34000
  return conductor(y)+1060*exp(-max(0,KNOT-y)/60000)+9500*exp(-d*d)
}
function offset(y){
  const u=min(1,max(0,(y-KNOT)/60000)),t=u*u*(3-2*u)
  return 80+width(y)*(1-t)+.42*conductor(y)*t
}
function draw(seed){
  let a=(seed+0x9e3779b9)>>>0
  a=imul(a^(a>>>16),0x7feb352d)
  a=imul(a^(a>>>15),0x846ca68b)
  return ((a^(a>>>16))>>>0)/4294967296
}
export function geometry(emit,seed=61){
  function pick(){const z=draw(seed);seed=(seed+0x9e3779b9)>>>0;return z}
  const range=(a,b)=>a+(b-a)*pick()
  const at=[-6200]
  for(let y=0;y<KNOT;) {
    at.push(y)
    y+=min(400+.09*y,400+.09*(KNOT-y),2500+.12*abs(y-RING))
  }
  at.push(KNOT,TOP-9000)
  function cable(start,end,point){
    for(let i=0;i<at.length-1;i++){
      if(at[i]>=end-1)break
      if(at[i+1]<=start)continue
      const a=max(at[i],start),b=at[i+1]
      const [x,z,r]=point(max(0,a)),[u,v,d]=point(b)
      emit(a,b,x,z,u,v,r,d)
    }
  }
  for(const [j,[count,axis,base,turn]] of bundle.entries()){
    for(let k=0;k<count;k++){
      if(j)pick()
      const a=TAU*(k+turn)/count,c=cos(a),s=sin(a)
      const q=.6180339887*k+.37*j,t=j?.62+.38*(q-floor(q)):1
      cable(j===3?11450:j===2?11100:-6200,j?KNOT:TOP,y=>[
        width(y)*axis*c,width(y)*axis*s,conductor(y)*base*t])
    }
  }
  const clamp=width(11500)
  emit(11500,11850,0,0,0,0,clamp+60,clamp+60,clamp*1.045+4,clamp*1.045+4)
  for(let y=11525;y<11850;y+=75)emit(y,y+16,0,0,0,0,clamp+74,clamp+74,clamp+50,clamp+50)
  for(let i=0;i<sockets.length;i+=7){
    const [x,y,z,u,h,v,r]=sockets.subarray(i,i+7)
    emit(y,h,x,z,u,v,r,r)
  }
  for(const [c,s]of lanes)for(const e of [70,-70])for(const rail of [-17,17]){
    cable(11960,KNOT,y=>[(offset(y)-66)*c-(e+rail)*s,(offset(y)-66)*s+(e+rail)*c,3.5])
  }
  for(let y=16000;y<KNOT-500;y+=1000+min(3000,.02*min(y-16000,abs(y-RING),KNOT-y))){
    const w=width(y)
    emit(y-26,y+26,0,0,0,0,.985*w,.985*w,.955*w,.955*w)
    for(const [c,s]of lanes)for(const x of [70,-70])
      emit(.97*w,w+12,x,0,x,0,9,5.5,0,0,c,s,y)
  }
  function floors(h,g){
    const w=width(h),n=2+floor(4*pick())
    let y=h
    for(let j=0;j<n;j++){
      const tall=range(70,300)*g,k=pick(),b=w+140+range(20,60)
      const r=b+w*(.05+k*k*.9)+range(60,240)*g
      pick() // Material draws remain in the native generator's order.
      const u=range(.93,.99),v=range(.97,1),t=range(.86,.97)
      emit(y,y+tall*.55,0,0,0,0,r*u,r,b,b)
      emit(y+tall*.55,y+tall,0,0,0,0,r*v,r*t,b,b)
      const count=9+floor(17*pick())
      for(let i=0;i<count;i++){
        const a=pick()*TAU,d=range(1.03*b,.93*r),s=range(28,95)*g
        const x=d*cos(a),z=d*sin(a),down=pick()<.6,l=range(180,1100)*g*(down?1:.55),tip=s*range(.12,.65)
        if(down)emit(y-l,y,x,z,x,z,tip,s)
        else emit(y+tall,y+tall+l,x,z,x,z,s,tip)
      }
      for(let i=0;i<9;i++){
        const a=TAU*i/9,s=min(.045*w,range(12,34)*g),level=y+tall*range(.2,.8)
        if(pick()>=.25)emit(w*.9,b+20,0,0,0,0,s,s*1.4,0,0,cos(a),sin(a),level)
      }
      y+=tall*range(1.15,2.7)
    }
  }
  for(let y=50000;y<RING-160000;y+=range(.75,1.5)*(1300+.16*y))floors(y,1+min(2.2,y/70000))
  for(let y=4000;y<KNOT-RING-160000;y+=range(.75,1.5)*(1600+.18*y))floors(KNOT-y,1+min(2.2,y/70000))
  const mid=RING-9000
  emit(mid-4500,mid+4500,0,0,0,0,46140,46140,45000,45000)
  for(const e of [-1,1]){
    const a=mid+e*4500,b=mid+e*4900
    emit(min(a,b),max(a,b),0,0,0,0,46700,46700,42100,42100)
  }
  for(let j=0;j<18;j++){
    const a=TAU*j/18,s=j%3?150:480
    emit(6000,44990,0,0,0,0,s,s*1.5,0,0,cos(a),sin(a),mid)
  }
  for(let i=0;i<360;i++){
    if(i>=16&&i<43||i>=200&&i<210)continue
    const garden=i>=70&&i<100,n=garden?44:26
    for(const e of [-1,1]){
      const a=TAU*(i+.5+e*(garden?.2:.25))/360,c=cos(a),s=sin(a)
      let y=mid-4560,r=45000-2908
      for(let j=1;j<=n;j++){
        const t=PI*j/n,b=mid-4560*cos(t),w=45000-(2908+(garden?888:608)*sin(t))
        emit(y,b,r*c,r*s,w*c,w*s,2.4,2.4)
        y=b;r=w
      }
    }
  }
  for(const a of [-24000,-13000,-3000,8000,17000,29000]){
    const y=RING+a,w=width(y)*.93,b=y+range(700,2300),r=w*range(.8,1)
    emit(y,b,0,0,0,0,w,r,w*.35,w*.35)
    pick()
  }
}
const chance=(a,b,c=0)=>draw((imul(a,73856093)^imul(b,19349663)^imul(c,83492791))>>>0)
const path=[...lanes.entries()].flatMap(([lane,[c,s]])=>[0,1].flatMap(down=>
  [[12000,RING-40000],[RING+40000,TOP-15500]].map(([lo,hi])=>({
    lo,hi,c,s,e:down?-70:70,sign:down?-1:1,coaches:Array.from({length:34},(_,i)=>({
      base:(i+.8*chance(i,lane*2+down,9))/34,scale:chance(i*97+lane*13+down,3)<.3?1.35:1
    }))
  }))))
export const lines=path
export function car(lane,coach,t){
  const q=coach.base+lane.sign*t/900,u=q-floor(q)
  const d=(exp((u<.5?u*2:2-2*u)*7.2)-1)/(exp(7.2)-1)*(lane.hi-lane.lo)*.5
  const y=u<.5?lane.lo+d:lane.hi-d,w=offset(y)
  return [w*lane.c-lane.e*lane.s,y,w*lane.s+lane.e*lane.c]
}
export const sections=[[-40,-8,14,21],[-8,14,22,22],[14,44,21,17],[44,53,17,5]]
