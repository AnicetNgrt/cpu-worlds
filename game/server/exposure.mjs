// The camera may clear several kilometres of cloud in one interval. Redistribute
// the existing approach time by distance through the atmosphere, without adding
// a stop. The derivative of the cumulative map is strictly positive.
const clouds=[[.0115,.0225],null,null,[.0051,.042],[.0078,.0316]]
const settings={rise:[.206,.70,.18,.19],land:[.123,.70,.18,.19]}
const smooth=x=>x*x*(3-2*x)
export function profile(body,ground,start,finish,override){
  const band=clouds[body]
  if(!band||start===finish||start<=0||finish<=0)return null
  // Only Glacia cleared the two-way cloud-crossing test. Other bodies
  // remain available to offline sweeps with an explicit candidate curve.
  if(body!==4&&!override)return null
  const up=start<finish
  const [mix,center,width,second]=override??(up?settings.rise:settings.land)
  if(mix<=0)return null
  const span=Math.log(finish/start)
  const [base,top]=band
  const tau=(top-base)
  const weight=z=>{
    // Smooth elevation landmarks span the opaque upper cap and cloud base.
    const h=(z-base)/tau
    return .5+.5*((1-second)*Math.tanh((h-center)/width)+second*Math.tanh((h-.15)/.145))
  }
  const a=weight(ground+start),b=weight(ground+finish)
  const m=mix*Math.min(1,Math.abs(b-a)*1.12)
  if(m<.005)return null
  const count=512,table=new Float64Array(count+1)
  for(let i=1;i<count;i++){
    const u=i/count
    const radius=ground+start*Math.exp(span*smooth(u))
    table[i]=u*(1-m)+m*(weight(radius)-a)/(b-a)
  }
  table[count]=1
  return table
}
export function phase(clock,ratio){
  if(!clock||ratio<=0||ratio>=1)return ratio
  let a=0,b=clock.length-1
  while(a+1<b){
    const c=(a+b)>>1
    if(clock[c]<ratio)a=c
    else b=c
  }
  return (a+(ratio-clock[a])/(clock[b]-clock[a]))/(clock.length-1)
}
