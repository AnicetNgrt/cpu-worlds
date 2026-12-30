// Distances below are metres except the engine's absolute positions.
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
const add=(a,b,t=1)=>[a[0]+t*b[0],a[1]+t*b[1],a[2]+t*b[2]]
const mul=(a,t)=>[a[0]*t,a[1]*t,a[2]*t]
const length=a=>Math.sqrt(dot(a,a))
const eye=1.85,foot=1.55

export function crossThreshold(field,p,body,from,dt,others,space){
  if(!body||body.descent!=='ground')return
  const start=add(from,body.pos,-1),radius=length(start),up=mul(start,1/radius)
  const d=mul(add(p.pos,from,-1),1e6)
  const rise=dot(d,up),side=add(d,up,-rise),run=length(side)
  const height=(t,y)=>{
    const x=start[0]+1e-6*(side[0]*t+up[0]*y)
    const v=start[1]+1e-6*(side[1]*t+up[1]*y)
    const z=start[2]+1e-6*(side[2]*t+up[2]*y)
    const alt=Math.sqrt(x*x+v*v+z*z)-body.radius
    return (alt-field.reach(body.id,x,v,z,alt))*1e6
  }
  // A camera restored over a freshly cut street can begin a little
  // below standing height. Ease up in place before asking for a whole
  // stride, which at high frame rates may need several such steps.
  if(p.agl<1.85e-6){
    const alt=radius-body.radius
    const initial=(alt-field.level(body.id,start[0],start[1],start[2],alt))*1e6
    if(initial>1.54&&initial<1.84997){
      const gain=Math.min(eye-initial+.00001,3*dt)
      if(height(0,gain)>=initial+gain-.00002){
        p.pos=add(from,up,gain*1e-6)
        p.velocity=add(p.velocity,up,-dot(p.velocity,up))
        return
      }
    }
  }
  const vertical=dot(p.velocity,up)*1e6
  let ceiling=dt*(p.thrustInput?.[1]>0?Math.max(18,vertical):18)
  let y=Math.min(rise,ceiling)
  if(run<.000001&&Math.abs(rise)<.000001){
    if(vertical<=.05||!p.thrustInput?.some(Boolean))return
    y=Math.min(ceiling,vertical*dt)
  }
  const samples=Math.min(240,2*Math.max(1,Math.ceil(run/.165),Math.ceil(Math.abs(y)/.26)))
  let limit=1
  // Move underneath a bridge up to its lower opening. Selecting the
  // higher floor while rising can otherwise leave a walker in its deck.
  const ceilingAt=(t,candidates,target)=>{
    let hi=candidates,lo=0
    if(height(t,0)<target-1e-6){
      // A low passage can slope away as well as up. Test the lowest
      // reachable course and the shoulder immediately above its floor.
      lo=-Math.min(18*dt,.12+run*2)
      const floor=height(t,t*lo)
      lo+=Math.max(0,(target-floor+.00002)/t)
      if(lo>=hi||height(t,t*lo)<target-1e-6)return hi
    }
    if(lo>=hi)return hi
    for(let n=0;n<12&&hi-lo>.001;n++){
      const m=(lo+hi)*.5
      if(height(t,t*m)<target-1e-6)hi=m
      else lo=m
    }
    return lo
  }
  for(let i=1;i<=samples;i++){
    const t=i/samples,target=i===samples?eye:foot
    let need=target-height(t,y*t)
    if(need<=1e-6)continue
    for(let n=0;n<3&&need>1e-6;n++){
      const proposed=Math.min(ceiling,y+(need+.002)/t)
      if(y>=-18*dt){
        const lower=ceilingAt(t,y,target)
        if(lower<y){ceiling=lower;y=lower;need=target-height(t,y*t);break}
      }
      if(proposed<=y)break
      y=proposed
      need=target-height(t,y*t)
    }
    if(need<=1e-6)continue
    let lo=(i-1)/samples,hi=t
    for(let n=0;n<13&&(hi-lo)*run>.0005;n++){
      const m=(lo+hi)*.5
      if(height(m,y)>=eye)lo=m
      else hi=m
    }
    limit=lo
    break
  }
  if(limit===1&&y===rise)return
  for(let pass=0;pass<6;pass++){
    let safe=true
    const n=2*Math.max(1,Math.ceil(samples*limit*.5),Math.ceil(Math.abs(y)/.16))
    for(let i=1;i<=n;i++){
      const t=i/n,target=i===n?eye:foot
      if(height(limit*t,y*t)<target-.00002){
        const lower=limit>0?ceilingAt(limit*t,y/limit,target)*limit:y
        if(limit>0&&lower<y-1e-6)y=lower
        else limit*=Math.max(0,(i-1)/n)
        safe=false
        break
      }
    }
    if(safe)break
    if(!limit||pass===5){limit=0;if(height(0,y)<eye-1e-6)y=0;break}
  }
  let motion=add(mul(side,limit),up,y)
  // At a narrowing passage keep the component parallel to the joining
  // face. Both the proposed chord and the end position must be clear.
  if(limit<.9&&run>.004){
    const along=mul(side,1/run)
    const v=[up[1]*along[2]-up[2]*along[1],up[2]*along[0]-up[0]*along[2],up[0]*along[1]-up[1]*along[0]]
    const distance=(m,t=1)=>{
      const x=add(start,m,t*1e-6)
      const alt=length(x)-body.radius
      return (alt-field.level(body.id,x[0],x[1],x[2],alt))*1e6
    }
    const query=(axis,eps)=>Math.min(3,distance(add(motion,axis,-eps)))-Math.min(3,distance(add(motion,axis,eps)))
    const eps=Math.min(.09,.03+.09*run)
    const a=query(along,eps),b=query(v,eps)
    if(a>0&&Math.abs(b)>.08*a){
      const offset=-(1-limit)*run*a/(a*a+b*b)
      const lane=add(side,add(mul(along,a),v,b),offset)
      for(let f=1;f>.19;f*=.5){
        const q=add(add(motion,lane,f),side,-limit*f)
        const n=Math.max(2,2*Math.ceil(length(q)/.16))
        if(distance(q)<eye-1.e-6)continue
        let valid=true
        for(let i=1;i<n;i++)if(distance(q,i/n)<foot){valid=false;break}
        if(valid){motion=q;break}
      }
    }
  }
  // A doorstep is climbed no faster than he walks: straight up first, then on, with his speed kept.
  const pace=Math.max(run,.5*dt),climbing=y>Math.max(rise,0)+pace
  if(climbing)motion=mul(up,Math.max(rise,0)+pace)
  const candidate=add(from,motion,1e-6)
  for(const other of others)if(other!==p){
    const gap=space(other)
    if(!gap)continue
    const r=mul(add(from,other.pos,-1),1e6)
    const t=Math.max(0,Math.min(1,-dot(r,motion)/Math.max(1e-18,dot(motion,motion))))
    if(length(add(r,motion,t))<gap*1e6-1e-6){p.pos=from;return}
  }
  const post=add(candidate,body.pos,-1),above=length(post)-body.radius
  const lift=(above-field.level(body.id,post[0],post[1],post[2],above))*1e6
  if(lift<eye-.0001){p.pos=from;p.velocity=[0,0,0];return}
  if(!climbing&&(limit<1||Math.abs(rise-y)>.0005)){
    // Motion into a wall cannot survive as hidden kinetic energy.
    const expiry=1e-6/dt,permitted=mul(motion,expiry)
    const actual=dot(permitted,up)
    const commanded=dot(p.velocity,up)
    const vertical=commanded>0?Math.max(0,Math.min(actual,commanded)):Math.min(0,Math.max(actual,commanded))
    p.velocity=add(permitted,up,vertical-actual)
  }
  p.pos=candidate
}

// Resolve the intervals between changes of the cut or paving cell.
// A vertical wall can enter and leave through adjacent faces within
// a millimetre even though both endpoints of a long step are in air.
function visit(map,x,z,u,v,fn){
  const k=map.size
  const i0=Math.max(0,Math.floor((Math.min(x,u)-map.x0-.002)/k))
  const i1=Math.min(map.nx-1,Math.floor((Math.max(x,u)-map.x0+.002)/k))
  const j0=Math.max(0,Math.floor((Math.min(z,v)-map.z0-.002)/k))
  const j1=Math.min(map.nz-1,Math.floor((Math.max(z,v)-map.z0+.002)/k))
  const a=map.data||map
  const seen=i0===i1&&j0===j1?null:new Set()
  for(let j=j0;j<=j1;j++)for(let i=i0;i<=i1;i++){
    const index=j*map.nx+i
    for(let n=a.first[index],end=a.first[index+1];n<end;n++){
      const m=a.list[n]
      if(seen){if(seen.has(m))continue;seen.add(m)}
      if(fn(m))return true
    }
  }
  return false
}

function deckCrossing(map,A,D,bad){
  const x=dot(map.e,A)-map.eo,z=dot(map.n,A)-map.no,y=dot(map.u,A)-map.uo
  const dx=dot(map.e,D),dz=dot(map.n,D),dy=dot(map.u,D)
  const f=map.floor
  let lo,hi
  // Intersection with value + t*change >= 0.
  const inside=(value,change)=>{
    if(change>0)lo=Math.max(lo,-value/change)
    else if(change<0)hi=Math.min(hi,-value/change)
    else return value>=0
    return lo<hi
  }
  return visit(map,x,z,x+dx,z+dz,id=>{
    const j=id*11,a=x-f[j],b=z-f[j+1],c=f[j+2],s=f[j+3]
    const q=a*c+b*s,dq=dx*c+dz*s
    const h=f[j+4]+f[j+8]
    lo=0;hi=1
    if(!inside(h-q,-dq)||!inside(h+q,dq))return false
    const r=b*c-a*s-f[j+10]*q,dr=dz*c-dx*s-f[j+10]*dq
    const w=f[j+5]+f[j+9]*q,dw=f[j+9]*dq
    if(!inside(w-r,dw-dr)||!inside(w+r,dw+dr))return false
    const e=y-f[j+6]-f[j+7]*q,de=dy-f[j+7]*dq
    if(!inside(e+.18,de)||!inside(1.48-e,-de))return false
    // Each end tongue is 30 mm below the running face.
    const edge=f[j+4]
    const part=(first,last,drop)=>{
      const t0=lo,t1=hi
      const hit=inside(q-first,dq)&&inside(last-q,-dq)&&
        inside(e+drop+.15,de)&&inside(1.46-e-drop,-de)&&bad((lo+hi)*.5)
      lo=t0;hi=t1
      return hit
    }
    return part(-edge,edge,0)||(h>edge&&(part(-h,-edge,.03)||part(edge,h,.03)))
  })
}

function cutsCrossed(map,A,B,field,bad){
  if(!map.data)return false
  const E=length(A),F=length(B)
  const a=field.raw(map.id,A[0],A[1],A[2],null,0)*1e6
  const b=field.raw(map.id,B[0],B[1],B[2],null,0)*1e6
  const span=length(add(B,A,-1))
  if(Math.min(E-a,F-b)>map.R+1.85+span*2)return false
  // The cut addresses are projected through the unexcavated surface.
  // Multi-level plots can switch floor when the eye passes the natural
  // surface. Resolve the actual curved terrain near this transition.
  if(Math.min(Math.abs(E-map.R-a),Math.abs(F-map.R-b))<.035+1.4*span){
    const steps=Math.max(2,Math.min(96,Math.ceil(span/.02)))
    for(let i=1;i<steps;i++)if(bad(i/steps))return true
  }
  const P=mul(A,(map.R+a)/E),Q=mul(B,(map.R+b)/F)
  const x=dot(map.e,P)-map.eo,z=dot(map.n,P)-map.no,y=dot(map.u,P)-map.uo
  const u=dot(map.e,Q)-map.eo,v=dot(map.n,Q)-map.no
  const dx=u-x,dz=v-z,dy=dot(map.u,Q)-map.uo-y
  const e=dot(map.u,A)-map.uo,de=dot(map.u,B)-map.uo-e
  const stops=[0,1],cut=map.data.cut
  let lo,hi
  const interval=(p,d,h)=>{
    if(!d)return Math.abs(p)<=h
    const t=-p/d,w=h/Math.abs(d)
    lo=Math.max(lo,t-w);hi=Math.min(hi,t+w)
    return lo<hi
  }
  const split=(a,b)=>{
    if(!b)return
    const t=-a/b
    if(t>lo&&t<hi)stops.push(t)
  }
  const grid=(p,d,h,pitch)=>{
    const count=Math.max(1,Math.round(h*2/pitch))
    if(!d||count<2)return
    const width=2*h/count
    const begin=Math.max(1,Math.ceil((h+p+d*(d>0?lo:hi))/width))
    const end=Math.min(count-1,Math.floor((h+p+d*(d>0?hi:lo))/width))
    for(let i=begin;i<=end;i++)stops.push((i*width-h-p)/d)
  }
  visit(map,x,z,u,v,id=>{
    const j=id*12,r=x-cut[j],q=z-cut[j+1],c=cut[j+2],s=cut[j+3]
    const X=r*c+q*s,Z=q*c-r*s,dX=dx*c+dz*s,dZ=dz*c-dx*s
    const H=cut[j+4],W=cut[j+5]
    lo=0;hi=1
    if(!interval(X,dX,H)||!interval(Z,dZ,W))return false
    if(lo>0)stops.push(lo)
    if(hi<1)stops.push(hi)
    const g=cut[j+7],f=cut[j+6]+g*X,df=g*dX,roof=f+cut[j+8]
    split(y-f+.05,dy-df);split(y-roof,dy-df)
    split(e-f+2,de-df);split(e-roof,de-df);split(e-f-1,de-df);split(e-f-3.2,de-df)
    if(cut[j+9]===1&&cut[j+10]){
      // The ceiling of an arched gallery has a circular cross-section.
      const offset=y-roof+W,rate=dy-df,u=dZ*dZ+rate*rate
      const w=Z*dZ+offset*rate,det=w*w-u*(Z*Z+offset*offset-W*W)
      if(u>0&&det>0){
        const root=Math.sqrt(det)
        split(w+root,u);split(w-root,u)
      }
    }
    if(cut[j+9]!==1){
      const size=cut[j+9]===2?.25:.1
      grid(X,dX,H,size);grid(Z,dZ,W,size)
      if(size===.1){grid(X,dX,H,.2);grid(Z,dZ,W,.2)}
    }
    return false
  })
  lo=0;hi=1;split(e-y,de-dy)
  stops.sort((a,b)=>a-b)
  const D=add(B,A,-1)
  for(let k=1;k<stops.length;k++){
    const low=stops[k-1],high=stops[k]
    if(high-low<1e-10)continue
    const probe=t=>{
      const n=add(A,D,t),l=length(n),h=a+(b-a)*t
      if(l-map.R-h>=1.55+.4*span)return false
      const level=field.shape(map,n[0]/l,n[1]/l,n[2]/l,h,l-map.R)
      return l-map.R-level<1.53+.12*span&&bad(t)
    }
    if(probe((low+high)*.5))return true
    if(high-low>.0001&&(Math.abs(de)>.06||span>.15)){
      const trim=Math.min(.00003,.00001/span)
      if(low>0&&probe(low+trim)||high<1&&probe(high-trim))return true
    }
  }
  return false
}

export function checkSeams(field,p,b,from,dt=0){
  const A=mul(add(from,b.pos,-1),1e6)
  const D=mul(add(p.pos,from,-1),1e6),span=length(D)
  if(span<.00001)return
  const B=add(A,D)
  const bad=t=>{
    const x=add(A,D,t),h=(length(x)-b.radius*1e6)*1e-6
    return h-field.level(b.id,x[0],x[1],x[2],h)<1.45e-6
  }
  const up=mul(A,1/length(A))
  for(const d of field.decks){
    if(d.lost||d.id!==b.id||dot(up,d.way)<d.close)continue
    if(deckCrossing(d,A,D,bad)){
      if(dt&&p.thrustInput?.[1]<=0&&stepDown(field,p,b,from,A,up,D,dt))return
      p.pos=from;p.velocity=[0,0,0];return
    }
  }
  for(const m of field.places){
    if(m.lost||m.id!==b.id||dot(up,m.way)<m.close)continue
    if(cutsCrossed(m,A,B,field,bad)){p.pos=from;p.velocity=[0,0,0];return}
  }
}

// Follow a falling floor under a stair nose. A sample just beyond the
// joint can fit while the front edge of the overhanging tread clips the
// head. Test the actual line before accepting a shorter or lower stride.
function stepDown(field,p,b,from,A,up,D,dt){
  const dy=dot(D,up),side=add(D,up,-dy),run=length(side)
  if(run<.001)return false
  const gap=M=>{
    const alt=length(M)*1e-6-b.radius
    return (alt-field.level(b.id,M[0],M[1],M[2],alt))*1e6
  }
  const low=Math.min(.35,dt*18)
  const stride=(forward,drop)=>{
    const step=add(mul(side,forward),up,drop)
    const n=Math.max(2,Math.min(96,Math.ceil(length(step)/.045)))
    for(let i=n;i>=1;i--){
      if(gap(add(A,step,i/n))<(i===n?1.849989:1.55))return false
    }
    const test=add(from,step,1e-6)
    p.pos=test
    const v=p.velocity
    checkSeams(field,p,b,from)
    if(p.pos!==test){p.velocity=v;return false}
    const speed=dot(v,up)
    p.velocity=add(mul(side,forward*1e-6/dt),up,Math.max(drop*1e-6/dt,Math.min(0,speed)))
    return true
  }
  for(const advance of [1,.5]){
    const terrain=gap(add(add(A,side,advance),up,-low))
    const lower=1.85001-terrain-low
    if(lower>=-low&&lower<dy&&stride(advance,lower))return true
  }
  const descent=Math.min(low,gap(A)-1.85001)
  return descent>.0001&&stride(0,-descent)
}

// Resolve the last millimetres after floor, arch and wall corrections.
// The first player to advance owns a chord against a stationary neighbour.
// The second checks both the moving pair and the neighbour's final pose.
export const cohort=process.env.PERI_CIV_COHORT==='1'
export function clearCohort(field,p,b,from,dt,time,others,legs,clearance){
  const at=add(from,b.pos,-1),radius=length(at),up=mul(at,1/radius)
  const intended=mul(add(p.pos,from,-1),1e6)
  let d=intended
  const verify=()=>{
    if(!d)return false
    const n=Math.max(2,Math.min(240,Math.ceil(length(d)/.065)))
    for(let i=1;i<=n;i++){
      const x=add(at,d,i/n*1e-6),a=length(x)-b.radius
      if(a-field.level(b.id,x[0],x[1],x[2],a)<(i===n?1.84998:1.55)*1e-6)return false
    }
    return true
  }
  // The closest point on the proposed relative segment gives a separating
  // normal. With both ends on its outer side the entire chord stays clear.
  const test=(a,z,space)=>{
    const l=length(a)
    if(l<space-.0001)return true
    const r=Math.min(l,space+.004)
    const v=add(d,z),s=dot(a,v)
    if(s>=0)return true
    const t=Math.min(1,-s/Math.max(1e-24,dot(v,v)))
    const m=add(a,v,t),gap=length(m)
    if(gap>=r-.00000004)return true
    const n=mul(a,1/l)
    const parallel=dot(n,v),side=add(v,n,-parallel)
    const h=r/l,o=length(side)
    const N=o>.0000001?add(mul(n,h),side,Math.sqrt(Math.max(0,1-h*h))/o):n
    const depth=r+.000004-dot(N,add(a,v))
    if(depth<=0)return true
    const tangent=add(N,up,-dot(N,up))
    const project=dot(tangent,tangent)
    d=project>.16?add(d,tangent,depth/project):add(d,N,depth)
    return false
  }
  for(let pass=0;pass<8;pass++){
    let clean=true
    for(const q of others){
      if(q===p||q.sector!==p.sector)continue
      const space=clearance(q)*1e6
      if(!space)continue
      const held=legs.get(q)
      const a=mul(add(from,q.pos,-1),1e6)
      if(!test(a,[0,0,0],space))clean=false
      if(held?.time===time&&held.sector===p.sector&&held.from!==q.pos){
        const m=mul(add(from,held.from,-1),1e6)
        if(!test(m,add(a,m,-1),space))clean=false
      }
    }
    if(!clean)continue
    if(d===intended)return
    if(!verify())break
    p.pos=add(from,d,1e-6)
    p.velocity=add(p.velocity,add(d,intended,-1),1e-6/dt)
    return
  }
  p.pos=from;p.velocity=[0,0,0]
}

// Under a low sloping deck the walker's available upward distance can
// vanish while the floor behind is falling away. Keep steering in the
// requested direction if a short step follows that exposed lower floor.
export function underpass(field,p,b,from,dt){
  const k=p.thrustInput
  if(!k||k[1]!==0||!k[0]&&!k[2]||!dt)return
  const dx=mul(add(p.pos,from,-1),1e6)
  if(dot(dx,dx)>.16*dt*dt)return
  const origin=add(from,b.pos,-1),r=length(origin),up=mul(origin,1/r)
  const gap=M=>{
    const alt=length(M)-b.radius
    return (alt-field.level(b.id,M[0],M[1],M[2],alt))*1e6
  }
  if(gap(add(origin,up,.06e-6))>.22)return
  const dir=add(mul(p.right,k[0]),p.forward,k[2]),side=add(dir,up,-dot(dir,up)),mag=length(side)
  if(mag<.35)return
  const advance=mul(side,1.83*dt/mag)
  const face=add(origin,advance,1e-6)
  const depth=2.2*dt
  const bed=gap(add(face,up,-depth*1e-6))
  const dy=Math.max(-depth,eye+.00002-bed-depth)
  if(dy>depth||dy>.0005)return
  const move=add(advance,up,dy)
  const n=Math.max(2,Math.ceil(length(move)/.024))
  for(let i=n;i>=1;i--){
    const q=add(origin,move,1e-6*i/n)
    if(gap(q)<(i===n?eye:foot))return
  }
  p.pos=add(from,move,1e-6);p.velocity=mul(move,1e-6/dt)
}

// A single bridge can cross a gorge hundreds of metres above the bed.
// Check the actual paving along the approach even if the previous
// instrument reading only saw the far side of the drop.
export function nearWalk(field,p,b,from){
  if(p.agl<.00008)return true
  const stop=add(p.pos,b.pos,-1),alt=length(stop)-b.radius
  if(alt-field.level(b.id,stop[0],stop[1],stop[2],alt)<.00008)return true
  const A=mul(add(from,b.pos,-1),1e6)
  const D=mul(add(p.pos,from,-1),1e6)
  for(const d of field.decks)if(!d.lost&&d.id===b.id&&deckCrossing(d,A,D,()=>true))return true
  return false
}
