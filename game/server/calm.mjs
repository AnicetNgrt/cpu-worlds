// The view on a trip to a menu place. PERI_CALM=1; without it nothing here runs.
// The way flown stays the game's own. Only the view is guided: it keeps the place in the picture, leaning towards the arrival view, with limits on
// speed and acceleration of the turn. Where the view could not keep up, the pilot's own route clock runs slower: near the end the clock looks ahead.
// A look by mouse, finger or arrow keys takes the view over for the rest of the trip; the ship flies on.
// All state is p.calm, plain values, so a pilot can be handed to the next server.
// PERI_CALM=2: also the last stretch comes in obliquely, from behind the arrival view, instead of straight down on the place.
export const enabled=true,oblique=false
// PERI_CALM_NOT=PLACE,PLACE: trips to these places keep the game's own view and way, as without PERI_CALM.
const plain=new Set(['sledge-town'].map(s=>s.trim()).filter(Boolean))
const DEG=Math.PI/180,RATE=37.5*DEG,ACC=54*DEG,JERK=330*DEG,BRAKE=30*DEG,SOFT=8*DEG,LONGER=1.85,LONGEST=14.8,LEAN=26*DEG,EARLY=.45,SPARE=30*DEG,SLOWEST=.1
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],mul=(a,k)=>[a[0]*k,a[1]*k,a[2]*k],add=(a,b,k=1)=>[a[0]+b[0]*k,a[1]+b[1]*k,a[2]+b[2]*k]
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],len=a=>Math.hypot(a[0],a[1],a[2]),unit=a=>mul(a,1/len(a))
const clamp=(x,a,b)=>Math.max(a,Math.min(b,x)),angle=(a,b)=>Math.atan2(len(cross(a,b)),dot(a,b))
const spin=(v,n,t)=>{const c=Math.cos(t);return add(add(mul(v,c),cross(n,v),Math.sin(t)),n,dot(n,v)*(1-c))}
const side=a=>unit(cross(a,Math.abs(a[1])>.85?[1,0,0]:[0,1,0]))
const flat=(v,f,u)=>{const q=add(v,f,-dot(v,f));return len(q)>1e-6?unit(q):u}
// The axis of the shortest turn a -> b; opposite directions turn round `about`.
const axisOf=(a,b,about)=>{const x=cross(a,b);return len(x)>1e-5?unit(x):dot(a,b)>0?null:flat(about,a,side(a))}
const carry=(u,a,b)=>{const n=axisOf(a,b,u);return n?spin(u,n,angle(a,b)):u}
// One single turn that takes view f, head u to F, U: its axis times its angle.
function between(f,u,F,U){
  const A=[cross(u,f),u,f],B=[cross(U,F),U,F],m=(i,j)=>A[0][j]*B[0][i]+A[1][j]*B[1][i]+A[2][j]*B[2][i]
  const t=m(0,0)+m(1,1)+m(2,2);let q
  if(t>0)q=[m(2,1)-m(1,2),m(0,2)-m(2,0),m(1,0)-m(0,1),1+t]
  else if(m(0,0)>=m(1,1)&&m(0,0)>=m(2,2))q=[1+m(0,0)-m(1,1)-m(2,2),m(0,1)+m(1,0),m(0,2)+m(2,0),m(2,1)-m(1,2)]
  else if(m(1,1)>=m(2,2))q=[m(0,1)+m(1,0),1+m(1,1)-m(0,0)-m(2,2),m(1,2)+m(2,1),m(0,2)-m(2,0)]
  else q=[m(0,2)+m(2,0),m(1,2)+m(2,1),1+m(2,2)-m(0,0)-m(1,1),m(1,0)-m(0,1)]
  if(q[3]<0)q=q.map(v=>-v)
  const s=len(q);return s<1e-12?[0,0,0]:mul(q,2*Math.atan2(s,q[3])/s)
}
const swept=(w,f)=>len(cross(w,f))                                      // how far the view itself moves
// The single turn with as much of the levelling in it as the allowance permits. The rest follows by itself further on.
function turnTo(f,u,F,U,room){
  const bare=carry(u,f,F),roll=Math.atan2(dot(cross(bare,U),F),dot(bare,U)),at=k=>between(f,u,F,spin(bare,F,roll*k))
  let w=at(1);if(swept(w,f)<=room)return w
  let a=0,b=1;for(let i=0;i<9;i++){const k=(a+b)/2;if(swept(at(k),f)<=room)a=k;else b=k}
  return at(a)
}
const pace=t=>Math.min(RATE,Math.sqrt(2*BRAKE*t+SOFT*SOFT)-SOFT)
const table=[0];for(let i=1;i<=1800;i++){const t=(i-.5)*.1*DEG;table.push(table[i-1]+(t<.1*DEG?0:.1*DEG/pace(t)))}
const needs=(t,w)=>table[Math.min(1800,Math.round(t/DEG*10))]+.5*(1-Math.min(1,w/RATE))
// Seconds of the route clock still to go. Legs not begun yet count with their usual length.
function left(p,same){
  const a=p.plan
  if(!a)return p.order?(same?6.5:13):0
  if(a.trip)return a.trip.duration-a.trip.time+5.6
  if(a.lift)return a.lift.duration-a.lift.time+(same?5.5:11.4)
  if(a.path)return a.duration-a.time+LAST
  return a.start?a.duration-a.time:LAST
}
const LAST=oblique?3.9:3.5
const LOOK=['ArrowLeft','ArrowRight','ArrowUp','ArrowDown']
export function steady(fly,{bodies,visit,space,domain,choose}){
  return function(p,dt,others,time){
    if(!(dt>0)||p.resetRequested){p.calm=null;return fly(p,dt,others,time)}
    dt=Math.min(.1,dt)
    if(p.order){
      // A place with several arrival points (sites.mjs): the choice is made here, once, so that the view and the flight have the same goal.
      if(choose&&p.order.site)p.order.site=choose(p.order.site,bodies[p.order.site.body],time)
      const site=p.order.site
      if(!site||plain.has(site.id))p.calm=null
      else if(p.calm?.order!==p.order){
        const v=visit(site,p.slot),old=p.calm,body=bodies[site.body]
        p.calm={order:p.order,site:site.id,body:site.body,aim:v.aim.map((x,i)=>x-body.pos[i]),eye:v.eye.map((x,i)=>x-body.pos[i]),up:v.up,from:mul(unit(add(v.entry??v.eye,body.pos,-1)),v.route??len(add(v.eye,body.pos,-1))),
          f:null,u:null,w:old?.f?old.w:[0,0,0],a:old?.f?old.a:[0,0,0],k:old?.f?old.k:0,sector:null,next:null,age:0,late:0,spare:SPARE,after:0,hand:false}
      }
    }
    const c=p.calm
    if(!c)return fly(p,dt,others,time)
    const riding=()=>p.passenger||p.platform||p.ride||p.plan?.attached||p.plan?.ingress||p.plan?.castoff||p.plan?.yard||p.plan?.landing
    const travelling=()=>!riding()&&(p.plan||p.order),keep=[p.forward,p.up,p.sector],active=travelling()
    // ---- the player looks round himself
    let yaw=0,pitch=0,keys=null,manual=false,rest=null
    if(active){
      const key=k=>Number(p.keys.has(k)||p.pressed.has(k)),part=p.lookLeft<=dt+1e-10?1:dt/p.lookLeft
      // Steering puts the pilot back on the normal clock at this step.
      manual=key('KeyD')!==key('KeyA')||key('KeyW')!==key('KeyS')||
        key('Space')!==Math.max(key('KeyC'),key('ControlLeft'),key('ControlRight'))
      yaw=p.dx*part;pitch=p.dy*part;if(part<1)rest=[p.dx-yaw,p.dy-pitch,p.lookLeft-dt];p.dx=p.dy=p.lookLeft=0
      yaw+=(key('ArrowRight')-key('ArrowLeft'))*dt*1.45;pitch+=(key('ArrowDown')-key('ArrowUp'))*dt*1.35
      if(LOOK.some(k=>key(k))){keys=p.keys;p.keys=new Set([...keys].filter(k=>!LOOK.includes(k)));for(const k of LOOK)p.pressed.delete(k)}
    }
    const slow=active&&!manual&&c.k>0?c.k:1
    try{fly(p,dt*slow,others,time)}finally{if(rest){p.dx+=rest[0];p.dy+=rest[1];p.lookLeft=rest[2]}if(keys)p.keys=keys}
    if(p.calm!==c)return
    c.age+=dt;c.late+=(1-slow)*dt
    if(slow!==1&&p.speed){p.speed*=slow;p.shutter=mul(p.shutter,slow)}
    const arrived=!p.plan&&!p.order&&p.mode==='habitat'&&p.landedSite===c.site
    if(!p.plan&&!p.order&&!arrived||arrived&&(c.hand||!c.f||p.dx||p.dy||p.keys.size)){
      if(c.f&&c.sector===p.sector&&active)put(p,c)                       // the view stays where it is when the trip ends early
      p.calm=null;return
    }
    if(!arrived&&!travelling())return
    // The game stretches the last leg by the turn its own view would need. Ours is guided, so the distance alone counts.
    const leg=p.plan;if(leg?.town&&leg.start&&!leg.calm){leg.calm=true;leg.duration=Math.min(leg.duration,Math.max(2.4,.44+.345*Math.log1p(leg.range/3)))}
    // ---- everything in the axes of the pilot's present planet
    if(!c.f){c.f=keep[0];c.u=keep[1];c.sector=keep[2]}
    const here=p.sector==null?null:space(p.sector,time),home=domain(c.body),body=bodies[c.body]
    if(c.sector!==p.sector){
      const q=here.peer({pos:p.pos,forward:c.f,up:c.u},c.sector),r=here.peer({pos:p.pos,forward:c.w,up:c.a},c.sector)
      // The two planets' axes turn at different speeds. Keep the turn among the stars steady.
      const b=space(p.sector,time-dt).peer({pos:p.pos,forward:c.f,up:c.u},c.sector)
      const f=unit(b.forward),u=unit(b.up);c.w=add(r.forward,between(f,u,unit(q.forward),unit(q.up)),1/dt);c.f=f;c.u=u;c.a=r.up;c.next=null;c.sector=p.sector
    }
    let goal={pos:add(body.pos,c.aim),forward:unit(add(c.aim,c.eye,-1)),up:c.up}
    const same=p.sector==null||p.sector===home;if(!same)goal=here.peer(goal,home)
    const F=unit(goal.forward),U=flat(goal.up,F,side(F)),near=bodies[p.near],off=add(p.pos,near.pos,-1),n=near.descent&&len(off)<near.radius*1.3?unit(off):null
    if(yaw||pitch){
      const about=n??c.u;c.hand=true;c.w=c.a=[0,0,0]
      let f=spin(c.f,about,yaw),u=spin(c.u,about,yaw);const r=unit(cross(u,f)),high=n?Math.asin(clamp(dot(f,n),-1,1)):0
      const by=n&&dot(u,n)>0?clamp(pitch,Math.min(0,high-1.56),Math.max(0,high+1.56)):pitch
      c.f=unit(spin(f,r,by));c.u=flat(spin(u,r,by),c.f,u)
    }
    if(c.hand){
      // His direction stays. Only the horizon comes level near a planet, gently, so that he does not arrive askew.
      if(n&&Math.abs(dot(n,c.f))<.95&&p.autoLevel!==false){const v=flat(n,c.f,c.u),roll=Math.atan2(dot(cross(c.u,v),c.f),dot(c.u,v));c.u=flat(spin(c.u,c.f,clamp(roll*2,-.7,.7)*dt),c.f,c.u)}
      c.k=Math.min(1,(c.k||1)+.8*dt);put(p,c);return
    }
    const still=arrived?0:left(p,same),m=unit(add(goal.pos,p.pos,-1))
    // The place stays in the picture, up to LEAN from its middle towards the arrival view; at the end both are the same.
    const lean=d=>{const q=angle(d,F),k=axisOf(d,F,U);return !k||q<=LEAN?F:spin(d,k,LEAN)},last=arrived||p.plan?.town&&p.plan.start
    // What the clock may still give. Most of it is kept for the last stretch, where the place swings from below to ahead.
    const gift=Math.min((last?LONGER:EARLY)-c.late,LONGEST-c.age-still)
    const hurry=last&&still+Math.max(0,gift)<needs(angle(c.f,F),len(c.w))
    let x=arrived||hurry?F:lean(m)
    if(!last){
      // Before the last stretch the direction of the place swings round, above all past a planet. Turn once, to where the last stretch will look,
      // and take the place in on the way as far as that costs little more.
      const start=add(body.pos,c.from),ahead=lean(unit(add(goal.pos,same?start:here.peer({pos:start,forward:F,up:U},home).pos,-1)))
      // A place that is looked at from the side, not from above: high over the planet the view may at most reach its edge, or there is only black sky.
      const down=add(body.pos,p.pos,-1),edge=Math.max(LEAN,Math.asin(Math.min(1,body.radius/len(down)))),over=same?(angle(unit(down),ahead)-edge)*clamp((edge/DEG-35)/10,0,1)*clamp((angle(ahead,mul(unit(c.from),-1))/DEG-45)/10,0,1):0
      const back=over>0?axisOf(ahead,unit(down),U):null,y=back?unit(spin(ahead,back,over)):ahead
      const n1=axisOf(c.f,m,c.u),full=Math.max(0,angle(c.f,m)-LEAN),straight=angle(c.f,y),at=k=>n1?spin(c.f,n1,full*k):c.f
      const fits=k=>full*k+angle(at(k),y)<=straight+Math.max(0,c.spare)
      let k=1;if(!fits(1)){let a=0,b=1;for(let i=0;i<12;i++){k=(a+b)/2;if(fits(k))a=k;else b=k}k=a}
      x=full*k>3*DEG?at(k):y
      c.next=y;c.after=angle(x,y)+angle(y,F)
    }else c.after=angle(x,F)
    const way=angle(c.f,x),level=n&&!arrived&&len(off)<near.radius+.05&&Math.abs(dot(n,x))<.93?flat(n,x,c.u):carry(U,F,x)
    const want=turnTo(c.f,c.u,x,level,way+15*DEG),speed=len(c.w)
    if(still>0){
      // On the way: slower if the turn would not be done in time. In the last stretch at full speed, so that the place comes ahead soon; only the
      // last metres wait for the view.
      let to=!last?still/(needs(len(want)+c.after,speed)+.15):still<.5?still/(needs(angle(c.f,F),speed)+.1):1
      to=clamp(to,Math.max(SLOWEST,1-gift*3),1);c.k=c.k?c.k+clamp(to-c.k,-2.5*dt,2.5*dt):to
    }
    // ---- turn there: speed by the angle still to go, acceleration and its change limited
    const t=len(want),aim=t>1e-9?mul(want,pace(t)/t):[0,0,0]
    let push=mul(add(aim,c.w,-1),1/.16);if(len(push)>ACC)push=mul(unit(push),ACC)
    let step=add(push,c.a,-1);if(len(step)>JERK*dt)step=mul(unit(step),JERK*dt)
    c.a=add(c.a,step);c.w=add(c.w,c.a,dt);const v=len(c.w)
    if(v>1e-12){
      const by=v*dt,axis=unit(c.w),was=c.f;c.f=unit(spin(c.f,axis,by));c.u=flat(spin(c.u,axis,by),c.f,c.u)
      if(c.next&&!last)c.spare-=angle(was,c.f)+angle(c.f,c.next)-angle(was,c.next)      // what a detour has really cost
    }
    if(arrived&&len(between(c.f,c.u,F,U))<.001*DEG&&v<.01*DEG){c.f=F;c.u=U;put(p,c);p.calm=null;return}
    put(p,c)
  }
}
function put(p,c){p.forward=c.f;p.right=unit(cross(c.u,c.f));p.up=cross(c.f,p.right);p.heading=(Math.atan2(c.f[0],c.f[2])/DEG+360)%360}

// ---- PERI_CALM=2. The last stretch, by the height h above the arrival point: x(h) metres behind it. Steep and nearly vertical low down, where
// houses stand, and flatter further up. height(direction) is the ground; a slope too close to it is made steeper, down to today's vertical.
const BEND=1100,behind=h=>h-BEND*(1-Math.exp(-h/BEND)),slopes=new Map()
export function slant(v,centre,height,floats){
  if(!oblique||!v)return v
  const at=v.eye.map((x,i)=>x-centre[i]),up=v.up,ahead=flat(add(v.aim,v.eye,-1),up,null);if(!ahead)return v
  const top=Math.max(12000,(v.route-len(at))*1e6),place=(h,k)=>add(add(at,up,h*1e-6),ahead,-k*behind(h)*1e-6)
  let k=slopes.get(v.site)
  if(k===undefined){
    const free=k=>{for(let h=20;h<top;h*=1.22){const q=place(h,k),n=unit(q);if((len(q)-height(n))*1e6<Math.min(25+h*.12,400))return false}return true}
    k=[2.2,1.7,1.2,.8,.4].find(q=>floats||free(q))??0;slopes.set(v.site,k)
  }
  if(!k)return v
  const start=place(top,k)
  return {...v,entry:add(centre,start),route:len(start),glide:{k,ahead}}
}
export function glide(q,eye){
  const h=dot(add(eye,q.eye,-1),q.up)*1e6
  return h>0?add(add(q.eye,q.up,h*1e-6),q.glide.ahead,-q.glide.k*behind(h)*1e-6):eye
}
