import {findStation,rivers,trunks} from './trunks.mjs'
import {backfill,boundary,poolAt,lakeShore} from './catchment.mjs'
import {limestoneCover} from './karst-cover.mjs'
import {brooks,jointed,rise,soaked,gathered} from './landforms.mjs'
// The same finite catchments are evaluated at every position on the planet.
// Heights and map coordinates are metres. Discharge is in local rain units.
const R=10000000,sea=7790,span=128
const {floor,sqrt,min,max,abs,imul}=Math
const clip=t=>min(1,max(0,t))
const smooth=t=>{t=clip(t);return t*t*(3-2*t)}
function noise(t) {
  t=imul(t^(t>>>16),0x7feb352d)
  t=imul(t^(t>>>15),0x846ca68b)
  return ((t^(t>>>16))>>>8)*(1/16777216)
}
// A cubed-sphere grid with exact integer turns at all twelve edges.
// Equal spacing in sin(angle) keeps nodes roughly 128 m apart. Physical
// arcs are evaluated in 3D, so both faces see the same river at a join.
const cells=55243,limit=cells*span,scaleFace=limit*Math.SQRT2
const sign=v=>v<0?-1:1
function sphere(face,x,y){
  const u=x/sqrt(scaleFace*scaleFace-x*x),v=y/sqrt(scaleFace*scaleFace-y*y)
  const a=face>>1,h=R/sqrt(1+u*u+v*v),p=[0,0,0]
  p[a]=(face&1)?-h:h
  p[(a+1)%3]=u*h
  p[(a+2)%3]=v*h
  return p
}
function map(nx,ny,nz){
  const n=[nx,ny,nz]
  const axis=abs(nx)>abs(ny)?(abs(nx)>abs(nz)?0:2):(abs(ny)>abs(nz)?1:2)
  const face=2*axis+(n[axis]<0?1:0)
  const u=n[(axis+1)%3],v=n[(axis+2)%3],z=n[axis]
  const x=scaleFace*u/sqrt(u*u+z*z),y=scaleFace*v/sqrt(v*v+z*z)
  // The eight singular vertices have only three incident quads.
  // Fade incision inside the final finite-solver support there.
  const taper=smooth((limit-min(abs(x),abs(y))-4270)/3160)
  return {x,y,z,axis,face,taper}
}
const interior=(i,j)=>i>=-cells&&i<cells&&j>=-cells&&j<cells
function fold(face,i,j,f=0){
  for(let turn=0;turn<2&&!interior(i,j);++turn){
    const first=i< -cells||i>=cells
    const a=first?i:j,over=a<0?-cells-1-a:a-cells
    const replacement=face&1?-cells+over:cells-1-over
    const previous=face&1?-1:1
    face=2*(((face>>1)+(first?1:2))%3)+(a<0?1:0)
    const flip=previous*sign(a)>0
    if(first){
      i=j;j=replacement
      f=f<2?2+(f^(flip?1:0)):f-2
    }else{
      j=i;i=replacement
      f=f<2?f:(f^(flip?1:0))
      f=f<2?f+2:f-2
    }
  }
  return {face,i,j,f}
}
const neighbors=[[-1,-1],[0,-1],[1,-1],[-1,0],[1,0],[-1,1],[0,1],[1,1]]
const key=(face,i,j)=>((face*262144+j)*262144+i)
// Calibrate a bankfull discharge from the catchment runoff. Each
// steep reach is partitioned into low-gradient pools and concentrated
// energy drops. Each crest discharges close to critical velocity.
function controls(key,head,length,width,dock,leave,critical,rock,load,level,wetted){
    const n=15,clamp=(v,a,b)=>min(b,max(a,v))
    const result=new Float64Array(18)
    if(head<=.00001){result[0]=head;return result;}
    let size=length*(1.-dock-leave),dx=size/n;
    let hc=critical*critical/9.81;
    // Keep the five measured stretches of the thalweg. Positive loss
    // is distributed between these stretches, with a small allowance
    // for the unsurveyed channel floor. A buried sill is never uphill.
    let reach=[],loss=0.,rough=0.;
    for(let i=0;i<5;i++){
        reach[i]=max(0.,rock[i]-rock[i+1]);
        loss+=reach[i];
        if(i>0)rough+=abs(reach[i]-reach[i-1]);
    }
    const texture=smooth(rough/(loss+3.*hc));
    const friction=.032+.025*texture+.013*smooth(load/27.);
    const drag=9.81*friction*friction/Math.cbrt(hc);
    const roughness=.61+.46*texture;
    const gentle=min(.012,.0024+.28*drag);
    const pool=min(head,size*gentle);
    result[0]=pool;
    if(head<=pool+.00001){result[0]=head;return result;}
    const resistance=[],drop=[],rain=[],erosion=[],power=[];
    let den=0.;
    for(let i=0;i<n;i++){
        let seed=key+i*0x3c6ef372;
        const cell=floor(i/3);
        let measured=(reach[cell]+.26*hc)/(loss+1.3*hc);
        let fracture=noise(seed+0x567947cd);
        let bands=noise(key+cell*0xd6e8feb9);
        resistance[i]=.53+.67*bands+.35*fracture;
        rain[i]=(.76+.41*fracture)*drag;
        drop[i]=(.14/n+.86*measured/3.)*(.76+.31*fracture+.17*bands);
        den+=drop[i];
        power[i]=0.;
    }
    for(let i=0;i<n;i++)drop[i]*=head/den;
    for(let epoch=0;epoch<7;epoch++){
        let depth=hc*(.78+.73*noise(key+epoch*0x89e18257));
        let carrying=.053+.43*smooth(load/17.);
        let head0=1.5*depth;
        erosion[0]=0.;
        // The supercritical branch conserves unit discharge. Energy
        // gained from bed fall drives the flow until a hydraulic jump
        // transfers momentum into a deep, slower receiving pool.
        for(let i=0;i<n;i++){
            let available=head0+drop[i];
            let sink=min(available-1.5*depth,dx*rain[i]);
            let e=(available-sink)/depth;
            // Factor the specific-energy cubic about the critical
            // state. Its first derivative vanishes at v=1.
            // (v-1)^2 * (v+2) = 2v * (e-1.5)
            let excess=sqrt(max(0.,2.*(e-1.5)));
            let first=excess*(.579+(.421*excess)/(excess+2.318));
            let v=1.+excess*sqrt((1.+first)/(3.+first));
            for(let j=0;j<2;j++){
                let v2=v*v;
                let change=(.5*v2+1./v-e)/max(.00001,v-1./v2);
                v=max(1.,v-change);
            }
            let mobile=depth/v;
            let froude=v*v*v;
            let conjugate=.5*mobile*(sqrt(1.+8.*froude)-1.);
            let jump=conjugate-mobile;
            let dissipated=(jump*jump*jump)/(4.*mobile*conjugate);
            let receiving=i+1<n?drop[i+1]:0.;
            let ready=smooth((.78*depth+.87*drop[i]-receiving)/(1.11*depth+.44*drop[i]));
            let loss=dissipated*ready;
            head0=max(1.5*depth,available-sink-loss);
            let shear=drop[i]/dx;
            let impact=loss/depth;
            let capacity=(.135+.81*shear+.416*impact)*roughness;
            let difference=capacity-carrying;
            let rock=(.061*max(.0,difference)+.09*impact)*min(1.35,1./resistance[i]);
            let settle=.137*max(.0,-difference);
            carrying=max(.0,carrying+rock-settle);
            erosion[i+1]=depth*min(1.34,rock-settle);
            power[i]+=loss;
        }
        // Keep both graph nodes fixed. Share line-integrated changes
        // between adjacent stations and preserve the available head.
        erosion[n]=0.;den=0.;
        for(let i=0;i<n;i++){
            drop[i]=max(1.e-7,drop[i]+erosion[i+1]-erosion[i]);
            den+=drop[i];
        }
        for(let i=0;i<n;i++)drop[i]*=head/den;
    }
    // Extract the dominant hydraulic jumps. Successive release points
    // compete for a recovery length proportional to the wetted width.
    // Flat cells and background friction do not generate free jets.
    const peak=[],pos=[],height=[],moment=[];
    let count=0;
    for(let k=0;k<4;k++){
        let best=-1.;let selected=0;
        for(let i=0;i<n;i++){
            let at=(i+.5)*(1./n);
            let value=drop[i]+.116*power[i];
            for(let j=0;j<count;j++){
                let separation=abs(at-pos[j])*size;
                value*=smooth((separation-.52*width-1.6)/(.97*width+2.2));
            }
            if(value>best){best=value;selected=i;}
        }
        if(k>0&&best<max(.27*peak[0],.69*hc,1.24*head/n))break;
        peak[k]=best;pos[k]=(selected+.5)*(1./n);count++;
    }
    for(let i=1;i<count;i++)for(let j=0;j<i;j++)if(pos[i]<pos[j]){
        [pos[i],pos[j]]=[pos[j],pos[i]];
        [peak[i],peak[j]]=[peak[j],peak[i]];
    }
    for(let i=0;i<count;i++){height[i]=0.;moment[i]=0.;}
    for(let i=0;i<n;i++){
        let t=(i+.5)*(1./n);
        let k=0;
        while(k+1<count&&t>.5*(pos[k]+pos[k+1]))k++;
        height[k]+=drop[i];
        moment[k]+=t*drop[i];
    }
    result[1]=count;
    for(let i=0;i<count;i++){
        let h=height[i]*(1.-pool/head);
        let at=.68*pos[i]+.32*moment[i]/height[i];
        let a=i==0?0.:.5*(pos[i-1]+pos[i]);
        let b=i+1==count?1.:.5*(pos[i]+pos[i+1]);
        let interval=(b-a)*size;
        let focus=smooth((peak[i]*n/head-1.14)/2.54);
        const cell=min(4,floor(at*5)),steep=reach[cell]
        const shoulder=.5*(reach[max(0,cell-1)]+reach[min(4,cell+1)])
        const knick=smooth((steep-shoulder)/(.47*steep+hc))
        let roll=smooth((h/hc-1.23)/2.32)*smooth((h/interval-.072+.053*focus)/.163)
        roll*=.44+.56*(.23*focus+.77*knick)
        let jet=max(.351*h,(1.08+.17*focus)*critical*sqrt(2.*h/9.81));
        const free=smooth((roll-.26)/.33)
        const speed=sqrt(1+2*h/hc)
        const capture=.5*hc*(sqrt(1+8*speed*speed*speed)-1)/speed
        let run=min(.89*interval,(1.-free)*.956*interval+free*(jet+.61*capture));
        // An attached chute has to carry the discharge over rough
        // rock. Cap the mean grade by the Manning friction slope of
        // a sheet travelling at about 2.4 times critical velocity.
        if(!wetted||Math.fround(h)<Math.fround(.79)||Math.fround(roll)<Math.fround(.59))
            run=min(.89*interval,max(run,h/(18.51*drag)))
        let margin=(interval-run)*.113/size;
        let start=clamp(at-(.68-.24*roll)*run/size,a+margin,b-margin-run/size);
        // An unsupported pool must drain before it leaves the
        // surveyed valley. Use x^2 as a conservative lower bound on
        // the falling fraction, then restrict each crest to its slot.
        for(let j=1;j<=4;j++){
          const t=(j/5-dock)*length/size
          if(t<=a||t>=b)continue
          const excess=level-pool*smooth(t)-rock[j]-1.5*hc
          if(excess<=0)continue
          const bound=t-sqrt(min(1,excess/h))*run/size
          start+=smooth(excess/(hc+.075*h))*(clamp(bound,a+margin,start)-start)
        }
        level-=h
        result[2+i*4]=dock+start*size/length;
        result[3+i*4]=run/length;
        result[4+i*4]=h;
        result[5+i*4]=roll;
    }
    return result;
}
function makeScar(key,relief,ridge,stability){
  const span=ridge.length,beds=12,previous=new Float64Array(span)
  const face=new Float32Array((beds+1)*span)
  const energy=.52+.43*smooth(relief*1.67)
  const clamp=(a,b,c)=>min(c,max(b,a))
  for(let k=beds-1;k>0;k--){
    const layer=key+0x9be4e37b+k*0x7192fb25
    const joint=noise(layer+0xdb1f778f)
    const cement=.23+.59*noise(layer+0xa926bd9b)
    let saturation=0
    const pulse=.67+.31*noise(layer+0x8c86a401)
    for(let i=0;i<span;i++){
      const segment=i*(.18+.31*joint)+.17*noise(layer+0xf26a230b)
      const code=layer+floor(segment)*0x54d91c87
      const block=noise(code+0xa0912be3)
      const breakage=noise(code+i*0xd6e8feb9)
      const strength=.63*cement+.27*block+.10*breakage
      const spill=smooth(.91-1.42*ridge[i])
      saturation=.52*saturation+.48*spill
      const moment=.61*previous[i]+.13*(saturation+spill)
      let wear=0,under=0
      for(let j=0;j<4;j++){
        const load=pulse*(.29+.79*energy)*(1.+.34*moment)
        const loss=max(0,load-.94*strength)
        under+=loss*(.27+.14*breakage)
        const pressure=moment+under
        const collapse=pressure>(.195+.79*strength*strength)?.57*under:0
        under-=collapse
        wear+=collapse+.029*loss
      }
      previous[i]=wear+under
      let attack=.19*(.49-strength)+.108*(wear+under-.31)
      const last=face[(k+1)*span+i],step=.399/beds
      attack=clamp(attack,last-step,last+step)
      face[k*span+i]=clamp(attack,-k*step,k*step)
    }
  }
  for(let i=0;i<face.length;i++)face[i]*=stability
  return {face,beds,span}
}
function spalled(lip,across,pass,profile){
  if(pass<=0||pass>=1||profile.rock<=.178)return 0
  const {face,beds,span}=lip.panel
  const s=min(max(10+lip.wing+lip.scale*across,0),span-1.00001)
  const p=min(max(pass*beds,0),beds-.00001)
  const i=floor(s),j=floor(p),a=j*span+i
  const u=smooth(s-i),v=smooth(p-j)
  const top=face[a]+(face[a+1]-face[a])*u
  const bottom=face[a+span]+(face[a+span+1]-face[a+span])*u
  return (top+(bottom-top)*v)*smooth((profile.rock-.178)*1.042)
}
function makeRim(key,width,critical,drop,reserve,tail,ratio,dip){
  const n=19,jet=new Float32Array(19),bed=new Float64Array(n),work=new Float64Array(n),cut=new Float64Array(n)
  const crest=new Float64Array(n),change=new Float64Array(n),cement=new Float64Array(n)
  const wing=16
  const full=Array.from({length:3},()=>new Float32Array(n+2+2*wing))
  const [shift,run,ridge]=full.map(t=>t.subarray(wing,wing+n+2))
  let scale,before,after,relief
  const f=Math.fround
  const clamp=(a,b,c)=>min(c,max(b,a))
        const joint=.148+.374*noise(key+0x34a7db61)
        const phase=noise(key+0x7e9bf12d)
        let grade=.41*dip+.18*(noise(key+0xa75f20ae)-.5);
        let weather=.064+.132*noise(key+0x9de451cb);
        let amp=.83+1.23*noise(key+0x973b57d5);
        let gouge=.28+.64*noise(key+0x14df83bf);
        let breakage=.11+.83*noise(key+0x44f7ef0f);
        let eta=0;
        for(let i=0;i<n;i++){
            let seed=key+i*0x3c6ef372;
            let x=(i-9)*(1./8.);
            const site=i*joint+phase,code=floor(site)
            const block=noise(key+code*0x761db52f)
            const next=noise(key+(code+1)*0x761db52f)
            const fault=.31*noise(seed+0x56af892b)+.69*(block+(next-block)*smooth(site-code))
            cement[i]=smooth((fault-.34)*2.87)
            // The pre-existing thalweg at the section centre carries
            // low flow even between coarse boulder jams.
            let thalweg=smooth(1.-16.9*x*x);
            let knuckle=smooth((fault-.421)*4.41);
            bed[i]=amp*(.862*x*x*x*x+2.89*(fault-.5)+.89*x*grade);
            bed[i]+=breakage*knuckle*2.35;
            bed[i]+=thalweg*(-.37-.77*bed[i]);
            work[i]=.47+.63*noise(seed+0xa8befaa1)+.68*(1.-cement[i])+.14*thalweg;
            cut[i]=0.;
            eta=max(eta,bed[i]+1.);
        }
        // Keep the entrenched low-flow thalweg. The transverse
        // samples represent resistant shoulders and boulder jams,
        // outside the established route of the perennial creek.
        let low=bed[9];
        for(let i=1;i<n-1;i++)low=min(low,bed[i]);
        bed[9]=min(bed[9],low-.12);
        const pressure=16*critical*critical/(9.81*width)
        const face=(bed[10]-bed[8])+.53*grade+.31*(cement[10]-cement[8])
        const shiftBed=0.25*face/(1+abs(face))
        const armour=.24+.66/(1+pressure)
        const under=new Float64Array(n),debris=new Float64Array(n)
        bed[8]=min(bed[8],low+armour-shiftBed)
        bed[10]=min(bed[10],low+armour+shiftBed)
        // The channel is 16 control volumes wide at bankfull.
        for(let event=0;event<=11;event++){
            let supply=16.*(event>=10?1.:.68+1.63*noise(key+event*0x2da1982b));
            for(let step=0;step<6;step++){
                let flux=0.,sensitivity=0.;
                for(let i=0;i<n;i++){
                    let head=max(0.,eta-bed[i]);
                    let wave=sqrt(head);
                    flux+=head*wave;sensitivity+=wave;
                }
                eta+=(supply-flux)/max(1.,1.5*sensitivity);
            }
            if(event==11)break
            if(event==10){
                const sill=eta-.46
                if(max(bed[8],bed[9],bed[10])<=sill)break
                for(let j=8;j<=10;j++)bed[j]=min(bed[j],sill)
                continue
            }
            debris.fill(0)
            for(let i=1;i<n-1;i++){
                let head=max(0.,eta-bed[i]);
                let stress=max(0.,head-.14);
                let abrasive=work[i]*stress/(1.+.416*stress);
                let relax=(.059-.045*cement[i])*(bed[i-1]+bed[i+1]-2.*bed[i]);
                const left=max(0,eta-bed[i-1]-head-.12)
                const right=max(0,eta-bed[i+1]-head-.12)
                const torque=left/(1+.43*left)+right/(1+.43*right)
                under[i]=.96*under[i]+(.069+.23*smooth((drop/width-.31)/.64))*torque*pressure/(.2+pressure)
                const limit=.52+.36*cement[i]+.14*joint
                const slump=under[i]>limit ? .81*max(0,max(left,right)-.23*(1+cement[i])):0
                if(slump>0){
                    under[i]=.2*limit
                    const rubble=0.16*slump/(left+right)
                    debris[i-1]+=rubble*left
                    debris[i+1]+=rubble*right
                }
                change[i]=relax-weather*abrasive-slump;
                crest[i]=.102*abrasive+.093*slump+.057*(cut[i-1]+cut[i+1]-2.*cut[i]);
            }
            for(let i=1;i<n-1;i++){
                bed[i]+=change[i]+debris[i];
                cut[i]+=crest[i];
            }
        }
        const stability=width/sqrt(width*width+4*drop*drop)
        const support=smooth((stability-.17)/.57)
        let mean=0.;
        for(let i=1;i<n-1;i++)mean+=cut[i]*(1./17.);
        let head0=critical*critical/9.81;
        let depth=min(.28*drop,head0);
        scale=f(16./width);
        relief=f(min((.92+.17*width/(width+drop))*depth,.21*drop));
        before=f(-reserve-.37*min(.75,reserve));
        after=f(1.+tail+.22*min(.75,tail));
        for(let i=0;i<n;i++){
            let head=eta-bed[i];
            jet[i]=max(0,head)*sqrt(max(0,head))
            // A ventilated jet travels horizontally at the critical
            // velocity while falling for sqrt(2*drop/g) seconds.
            let dist=clamp(sqrt(.25+.75*max(0,head)),.73,1.39)*smooth(head/.9)+.98*(1-smooth(head/.9));
            let section=(i-9)*(1./8.);
            let edge=smooth((1.219-abs(section))/.482);
            let retreat=(mean-cut[i])*(.149+.061*ratio)-.68*grade*section;
            retreat+=gouge*(section*section-.62);
            retreat+=.12*(1.-dist)+.079*(noise(key+i*0x7be1545d)-.5);
            dist=1.+edge*(dist-1.);
            dist=min(dist,1.+(1.-.36*support)*(reserve+tail));
            const room=1.+reserve+tail-dist
            let foot=clamp(edge*retreat,-reserve,max(-reserve,room-reserve))
            const rib=retreat+.423*gouge+.248*(cement[i]-.5)-.21*grade*section
            const scallop=.5*room*(1.+edge*rib/sqrt(.079+rib*rib))-reserve
            foot+=support*(scallop-foot)
            shift[i+1]=f(foot);
            run[i+1]=f(dist);
            ridge[i+1]=f((.33+edge*(clamp(.18-head,-1.13,1.26)-.33)));
        }
        // Adjacent strips share the same control and entrain their
        // neighbours. Bound lateral changes of the crest and impact
        // positions by the width of one transverse cell. Limiting both
        // positions also bounds shear midway through the free jet.
        // Relax adjacent discharge strips symmetrically. Apply the
        // same nondecreasing filter to crest and landing. It preserves
        // every common translation, hence their minimum separation.
        const leg=(.382+.23*support)*ratio/16.*1.3
        for(let i=0;i<n;i++){
          work[i]=shift[i+1]
          cut[i]=work[i]+run[i+1]
        }
        function relax(x){
          for(let pass=0;pass<2;pass++){
            let prev=0
            for(let i=0;i<n;i++){
              const g=i<n-1?x[i+1]-x[i]:0
              const spread=.24*(g-clamp(g,-leg,leg))
              x[i]+=spread-prev
              prev=spread
            }
          }
          // Intersect the upper and lower slope cones. Both resulting
          // envelopes and their midpoint obey the shear limit exactly.
          crest[0]=change[0]=x[0]
          for(let i=1;i<n;i++){
            crest[i]=min(x[i],crest[i-1]+leg)
            change[i]=max(x[i],change[i-1]-leg)
          }
          for(let i=n-2;i>=0;i--){
            crest[i]=min(crest[i],crest[i+1]+leg)
            change[i]=max(change[i],change[i+1]-leg)
          }
          for(let i=0;i<n;i++)x[i]=.5*(crest[i]+change[i])
        }
        relax(work)
        relax(cut)
        for(let i=0;i<n;i++){
          shift[i+1]=f(work[i])
          run[i+1]=f(cut[i]-work[i])
        }
        shift[0]=shift[1];shift[n+1]=shift[n];
        run[0]=run[1];run[n+1]=run[n];
        ridge[0]=ridge[1];ridge[n+1]=ridge[n];

        // Outside the wetted control, spill and spray erode a finite
        // width of dry cliff. Model the two abutments independently.
        // A hard cap can overhang the weakened layers until bending
        // failure. Neighbouring ribs share part of the load.
        for(let bank=0;bank<2;bank++){
            let seed=key+0x9fe5d24f+bank*0x3d7ac1a5;
            const hard=new Float64Array(wing+1),scar=new Float64Array(wing+1),weak=new Float64Array(wing+1),tip=new Float64Array(wing+1);
            let joint=.29+.43*noise(seed+0x717ef2a9);
            for(let j=1;j<=wing;j++){
                let stone=noise(seed+(j)*0x633be772);
                let member=noise(seed+floor(j/3)*0x32d41537);
                hard[j]=.29+.76*(.33*stone+.67*member);
                weak[j]=.47+.96*noise(seed+(j)*0xc118a221);
            }
            for(let flood=0;flood<9;flood++){
                let stage=.57+.92*noise(seed+(flood)*0x6a09e667);
                for(let j=1;j<=wing;j++){
                    let next=min(j+1,wing);
                    let head=stage/(1.+(.108+.082*joint)*j);
                    let bend=max(0.,.5*(scar[j-1]+scar[next])-scar[j]);
                    let loss=.086*weak[j]*max(0.,head-.143*hard[j]);
                    let margin=tip[j]+loss+.18*bend;
                    // Flood pressure weakens basal support. Release a
                    // cap only when its unsupported moment is critical.
                    let limit=.079+.47*joint*hard[j]*hard[j];
                    let slump=margin>limit?.74*margin:0.;
                    tip[j]=margin-slump;
                    scar[j]+=slump+.163*loss;
                }
            }
            let root=wing+(bank?n+1:0),sign=bank?1:-1;
            let step=max(.038,min(.159,.077*ratio));
            let edge=full[0][root],toe=edge+full[1][root];
            for(let j=1;j<=wing;j++){
                let k=root+j*sign;
                let sound=smooth((hard[j]-.21)*1.48);
                let chip=min(1.,.51*scar[j]+1.31*tip[j]);
                let length=.959+.263*(1.-sound)+.18*chip;
                length=min(length,1.+reserve+tail);
                let lag=.578*sound+.657*smooth(j*.168)-1.127*chip;
                let crest=clamp(lag,-reserve,max(-reserve,1.+tail-length));
                let lip=clamp(crest,edge-step,edge+step);
                let land=clamp(crest+length,toe-step,toe+step);
                // The interpolation hull cannot invert or overlap the
                // neighbouring pool. Keep finite slopes on both faces.
                land=max(land,lip+.958);
                land=min(1.+tail,land);
                full[0][k]=f(lip);
                full[1][k]=f(land-lip);
                full[2][k]=f(.29+.817*sound-.23*chip);
                edge=lip;toe=land;
            }
            for(let j=wing-1;j<=wing;j++){
                let k=root+j*sign
                for(const row of full)row[k]=row[k-sign]
            }
        }

  const panel=makeScar(key,relief,full[2],stability)
  // Match each half-sector to a genuinely open point on the same
  // crest. Resolve distances in both directions before interpolation.
  const throat=new Float32Array(33)
  for(const dir of [-1,1]){
    const at=i=>full[2][wing+10+dir*i]
    for(let j=0;j<8;j++){
      const a=at(j-1),b=at(j),c=at(j+1),d=at(j+2)
      const mid=(a+d+23*(b+c))/48,end=(b+d+4*c)/6
      throat[16+dir*(2*j+1)]=+(mid>-.03)
      throat[16+dir*(2*j+2)]=+(end>-.03)
    }
  }
  // Inside the narrowing throat, retain the nearest opening that
  // clears both banks. Past the divide the entire lip is available.
  let coreLeft=6,coreRight=26
  while(throat[coreLeft])coreLeft++
  while(throat[coreRight])coreRight--
  let last=-32
  for(let j=0;j<=32;j++){
    if(!throat[j])last=j
    throat[j]=last-j
  }
  last=64
  for(let j=32;j>=0;j--){
    if(!throat[j])last=j
    if(last-j < -throat[j]||(last-j===-throat[j]&&j<16))throat[j]=last-j
  }
  return {shift,run,ridge,full,wing,scale,relief,before,after,jet,throat,coreLeft,coreRight,panel}
}
// The lip deflects a sheet in the direction of its local normal.
// Neighbouring filaments exchange transverse momentum in proportion
// to their discharge. Bound the displacement derivative so that one
// release coordinate never maps to multiple streams in the roller.
function transport(lip,length,dip){
  const n=19,L=length*lip.scale,D=new Float32Array(n+2)
  const lo=new Float64Array(n),hi=new Float64Array(n),v=new Float64Array(n)
  const q=lip.jet
  const cap=i=>{const k=abs(i-9);return min(.26*L,.39*max(0,min(k+.85,8-k)))}
  for(let i=1;i<n-1;i++){
    const c=cap(i)
    if(c===0)continue
    const cross=(q[i+1]-q[i-1])/(q[i+1]+q[i-1]+.5*q[i]+.5)
    const tilt=.5*L*(lip.shift[i+2]-lip.shift[i])
    const wanted=L*(-.11*cross-.31*tilt-.44*dip)
    v[i]=c*wanted/sqrt(c*c+wanted*wanted)
  }
  for(let pass=0;pass<5;pass++){
    for(let i=1;i<n-1;i++){
      const a=2*(.15+q[i-1]),b=1+.8*q[i],c=2*(.15+q[i+1])
      lo[i]=(v[i-1]*a+v[i]*b+v[i+1]*c)/(a+b+c)
    }
    for(let i=1;i<n-1;i++)v[i]=min(cap(i),max(-cap(i),lo[i]))
  }
  for(let i=1;i<n;i++){
    lo[i]=min(v[i],lo[i-1]+.39)
    hi[i]=max(v[i],hi[i-1]-.39)
  }
  for(let i=n-2;i>0;i--){
    lo[i]=min(lo[i],lo[i+1]+.39)
    hi[i]=max(hi[i],hi[i+1]-.39)
    D[i+1]=.5*(lo[i]+hi[i])
  }
  lip.carry=D
}
function deflect(lip,pass,y){
  const D=lip.carry
  const s=min(17.99999,max(0,9+lip.scale*y)),i=floor(s),x=s-i
  const a=1-x,b=x*x,c=a*a,w0=a*c/6,w3=x*b/6,w2=1/6+.5*x*(1+x*a),w1=1-w2-w0-w3
  const d=(((w0*D[i]+w1*D[i+1])+w2*D[i+2])+w3*D[i+3])/lip.scale
  const t=(D[i+2]-D[i+1])*(1-.5*(c+b))+.5*((D[i+1]-D[i])*c+(D[i+3]-D[i+2])*b)
  const j=clip(pass),phase=smooth(j)
  return [y-phase*d,6*j*(1-j)*d/(1-phase*t)]
}
function profileAt(lip,across){
  const u=9+lip.scale*across
  const p=min(max(u,-lip.wing),17.99999+lip.wing)
  const j=floor(p)+lip.wing,x=p-floor(p),a=1-x,b=x*x,c=a*a
  const w0=(1/6)*a*c,w3=(1/6)*x*b,w2=1/6+.5*x*(1+x*a),w1=1-w2-w0-w3
  const read=g=>((w0*g[j]+w1*g[j+1])+w2*g[j+2])+w3*g[j+3]
  const g=lip.full[2]
  const normal=u<=-lip.wing||u>=18+lip.wing?0:
    (g[j+2]-g[j+1])*(1-.5*(c+b))+.5*((g[j+1]-g[j])*c+(g[j+3]-g[j+2])*b)
  return {foot:read(lip.full[0]),flight:read(lip.full[1]),rock:read(g),normal}
}
function profile(r,sample){
  const q=Math.fround(r.q0),flow=q*(.283+.032*sqrt(q))
  const width=2*(Math.fround(r.jet)+.5*Math.fround(r.dJet))*min(21,1.43+.936*sqrt(q))
  const u=Math.cbrt(9.81*flow/width)
  const length=Math.fround(r.length)/Math.fround(r.estuary)
  const head=max(0,r.n.water-r.m.water)
  const grade=head/length
  const high=smooth((grade-.022)/.089)
  const opening=Math.fround(r.opening)
  const leave=outCap(length,width,opening)
  const dock=min(.206,1.05*width/length)*(.91-.57*high)
  const room=1-dock-leave
  const a=clip((r.n.water-r.rock[0]+1.2)/max(.001,head))
  const b=clip((r.n.water-r.rock[1]+1.2)/max(.001,head))
  const F=Math.fround
  const receiving=r.m.sink||r.m.water===sea||r.m.water===r.m.limit
  // A free sheet needs a wet approach and a wet receiving pool.
  // Runoff varies linearly between nodes, so its lower endpoint
  // bounds the whole reach. Seasonal gullies still cut chutes.
  const wetted=smooth((q+min(0,F(r.q1-r.q0))-14)/15)>.94
  r.pool=0;r.critical=u;r.knicks=[]
  const level=F(r.n.water-sea),dz=F(r.m.water-r.n.water)
  const mark=h=>F(smooth((abs(h)-5)/45))
  const cut=mark(F(r.n.h)-sea-level)
  const dCut=F(mark(F(r.m.h)-sea-level-dz)-cut)
  r.plan={width,dock,scale:1/room,recover:F(length/(.65*width)),lowerPool:receiving?F(1/leave):0,cut,dCut}
  if(head>0){
    r.plan.split=F(1/(1.76+.118*width+.193*sqrt(head)))
    r.plan.grade0=F(-.175*head-.52*head*a)
    r.plan.grade1=F(-.557*head-.36*head*b)
    // The native renderer stores an integral origin and a 32-bit
    // residual. Reconstruct the very same transect in the pilot.
    const rock=[F(r.n.h),0,0,0,0,F(r.m.h)]
    if(head>.0024*length*room){
      const base=p=>{const whole=floor(p/32)*32;return whole+F(p-whole)}
      for(let j=1;j<=4;j++){
        const t=(j/5)/F(r.estuary),s=t*(1-t)
        const offset=s*((1-t)*F(r.k0)-t*F(r.k1)+4*s*(F(r.sweep)+F(r.curve)*(2*t-1)))
        const pos=(p,e,l)=>base(p)+(t*F(r.length))*F(e)+offset*F(l)
        const h=sample(0,pos(r.sx,r.ex,r.ux),pos(r.sy,r.ey,r.uy),pos(r.sz,r.ez,r.uz),9)
        rock[j]=floor(h*256+.5)/256
      }
    }
    const schedule=controls(r.code,head,length,width,dock,leave,u,rock,F(r.n.deposit),r.n.water,wetted)
    r.pool=schedule[0]
    for(let i=0;i<schedule[1];i++){
      const start=schedule[2+i*4],radius=schedule[3+i*4]
      const h=schedule[4+i*4],roll=schedule[5+i*4],run=radius*length
      const reach=sqrt(run*run+(1.21*width)*(1.21*width))
      const adjust=F(length/reach)
      const work=F(min(1,run/reach)*(.411+.589*roll))
      r.knicks.push({start:F(start),inv:F(1/radius),h,roll,adjust,work})
    }
  }
  for(const k of r.knicks){
    const run=length/k.inv
    const cap=0.46*width
    const lead=min(k.start*length,max(.5*run,cap))
    const fall=min((1-k.start)*length-.91*run,max(run/1.79,cap))
    k.before=F(run/max(.001,lead))
    k.after=F(run/max(.001,fall))
  }
  const criticalSlope=9.81*.046*.046/Math.cbrt(u*u/9.81)
  r.plan.approach=F(min(.84,max(.24,(F(r.pool)/(room*length*criticalSlope))**.3)))
  if(wetted&&width>0)for(let i=0;i<r.knicks.length;i++){
    const step=r.knicks[i]
    if(F(step.h)<F(.79)||F(step.roll)<F(.59))continue
    const prev=i===0?dock:r.knicks[i-1].start+1/r.knicks[i-1].inv
    const next=i+1<r.knicks.length?r.knicks[i+1].start:1-leave
    const front=min(.89,max(0,.39*(step.start-prev)*step.inv))
    const tail=min(.89,max(0,.39*((next-step.start)*step.inv-1)))
    if(front<.021||tail<.021)continue
    const side=smooth(3*step.start/F(r.estuary)-1)
    const rise=r.bankDip[0]+side*F(r.bankDip[1]-r.bankDip[0])
    const dip=rise/(.167*width+.48+abs(rise))
    if(!r.plan.first)r.plan.first=F(1/max(.01,step.start+F(-front-.37*min(.75,front))/step.inv))
    step.rim={before:Math.fround(-front-.37*min(.75,front)),after:Math.fround(1+tail+.22*min(.75,tail)),
      solve(){
        const lip=makeRim(r.code+i*0x761db52f,width,u,F(step.h),front,tail,min(2.64,width*step.inv/length),dip)
        const speed=u*(r.plan.approach+(1.16-r.plan.approach)*(.51+.49*F(step.roll)))
        const ratio=min(1,max(0.64,speed*sqrt(2*F(step.h)/9.81)/(length/step.inv)))
        const a=1/ratio-.5
        transport(lip,length/step.inv,dip)
        lip.clock=F(1/ratio)
        lip.launch=F((length/step.inv)*ratio/sqrt(2*F(step.h)/9.81))
        lip.roller=F(1/(1-.5*ratio))
        lip.joint0=F(2.25-a)
        lip.joint1=F(4.5-3*a-a*a)
        return lip
      }}
  }
}
function outCap(length,width,opening){return min(.52,max(.74, .94/max(.1,opening))*width/length)}
function divert(lip,y,onset,pulse,blocked,profile){
  const x=lip.scale*y,p=min(32,max(0,16+2*x))
  const i=min(31,floor(p)),core=smooth((.5-onset)*25)
  let a=lip.throat[i]+i,b=lip.throat[i+1]+i+1
  a+=core*(min(lip.coreRight,max(lip.coreLeft,a))-a)
  b+=core*(min(lip.coreRight,max(lip.coreLeft,b))-b)
  const d=.5*(a+(p-i)*(b-a)-16)-x
  const steer=smooth((abs(d)-.25)/.21)
  const impound=smooth((blocked-.06)/.28)
  const take=max(steer*smooth(pulse/.31),impound)
  // Use the physical derivative when an open slot is narrower than
  // a half-sector. It has priority over the outer bank in that case.
  const active=smooth((onset-.49)/.15)*smooth((pulse-.34)/.14)*
      (smooth((profile.rock+.24)/.16)*smooth((.51-profile.rock)*5))
  const lock=smooth((blocked-.025)/.275)
  const grad=-profile.normal/sqrt(.0025+profile.normal*profile.normal)
  const side=.66*take*d/sqrt(.0225+d*d)
  return [take+active*(.64*lock-take),side+active*(.57*grad*lock-side),active*lock]
}
function stage(r,t,across){
  let h=r.n.water-r.pool*smooth((t-r.plan.dock)*r.plan.scale)
  let open=1,momentum=1,speed=0,diversion=0,offset=0,bypass=0
  let carrier=0,launch=0,slew=0
  for(const p of r.knicks){
    let pass=(t-p.start)*p.inv
    let a=clip(pass),l=a*a
    if(p.rim&&pass>p.rim.before&&pass<p.rim.after){
      const lip=p.rim.solve?(p.rim=p.rim.solve()):p.rim
      const [from,tilt]=deflect(lip,pass,across)
      const profile=profileAt(lip,from)
      const jet=(pass-profile.foot+spalled(lip,from,pass,profile))/profile.flight
      a=clip(jet);l=a*a
      // Only the launch distance is ballistic. The receiving roller
      // uses the remaining length, matching elevation, slope and
      // curvature to a stationary pool through a quintic.
      const clock=lip.clock
      const half=min(.5,a*clock)
      const k=clip((1-a)*lip.roller),z=1-k
      const down=half*half+(.75-k*k*k*(.75+z*(lip.joint0+z*lip.joint1)))
      const onset=smooth(1+pass/(-lip.before))
      const pulse=onset*smooth((lip.after-pass)/(lip.after-1))
      const blocked=pulse*smooth((profile.rock+.069)*4.42)
      h=h-p.h*down+lip.relief*max(0,profile.rock)*smooth(2*blocked-1)
      open*=1-blocked
      const [take,side,active]=divert(lip,from,onset,pulse,blocked,profile)
      // Open water follows its own ballistic age and lateral label.
      // Resolve both components before mixing into the receiving roller.
      const gate=smooth((pass-lip.before)/(profile.foot-lip.before))*smooth(k)*
          (1-smooth((profile.rock+.069)*4.42))
      carrier+=gate
      launch+=gate*profile.flight*lip.launch
      slew+=gate*tilt*p.inv*r.estuary*r.inv
      bypass+=active
      diversion+=take;offset+=side+(1-take)*tilt*p.inv*r.estuary*r.inv
      momentum+=pulse*(profile.flight-1)
      pass=pass+(jet-pass)*pulse
    }else h-=p.h*(l*(1+(1-a)*(2*(1-p.roll)+p.roll*l*(9-7*a))))
    speed=max(speed,(.51+.49*p.roll)*smooth(1+pass*p.before)*(1-smooth((pass-.91)*p.after)))
  }
  return {h,open,diversion,offset,bypass,carrier,launch,slew,rate:r.critical*(r.plan.approach+(1.16-r.plan.approach)*speed)*momentum}
}
// Integrate each half of the lip spline up to the first dry rib.
// Logarithmic contraction takes the wet section to the narrower
// connected opening. The controls coincide with the hydraulic sill.
function aperture(r){
  if(r.aperture)return r.aperture
  let inlet=0,recovery=0,power=0
  for(const k of r.knicks){
    if(!k.rim)continue
    const lip=k.rim.solve?(k.rim=k.rim.solve()):k.rim
    if(inlet===0)inlet=Math.fround(1/max(.01,k.start+lip.before/k.inv))
    recovery=Math.fround(1/max(.01,1-k.start-lip.after/k.inv))
    for(const dir of [-1,1]){
      const at=i=>lip.full[2][lip.wing+10+dir*i]
      let open=1,area=0
      for(let j=0;j<8&&open>0;j++){
        const a=at(j-1),b=at(j),c=at(j+1),d=at(j+2)
        const mid=(a+d+23*(b+c))/48
        const end=(b+d+4*c)/6
        open=min(open,smooth((-.042-mid)/.156));area+=open
        open=min(open,smooth((-.042-end)/.156));area+=open
      }
      power=max(power,Math.fround(Math.log(16/max(1,area))))
    }
  }
  return r.aperture={inlet,recovery,power}
}
// The transverse strain vanishes at each control. Keep the existing
// axial component so steering across a bend conserves throughflow.
function strain(r,level,y,bank,shear){
  const boundary=.92*min(1,2*abs(bank))
  let force=boundary*6*level*(1-level)
  if(r.knicks.length){
    const {inlet,recovery,power}=aperture(r)
    if(inlet>0){
      const a=clip(inlet*level),b=clip(recovery*(1-level))
      force+=6*1.12*power*(inlet*a*(1-a)-.31*recovery*b*(1-b))
    }
  }
  const drift=-y*force*r.estuary*r.inv
  return drift/sqrt(1+(drift/.87)**2)
}
function throat(r,t,mouth){
  let neck=0,pool=0,cover=0
  for(const p of r.knicks){
    const u=(t-p.start)*p.adjust+.64*(1-p.adjust/p.inv)
    neck+=(smooth(.93+1.17*u)-smooth(1.69*u-.91))*p.work
    pool+=(smooth(1.37*u-.89)-smooth(.67*u-.97))*p.work
    if(p.rim){
      const inDist=t-p.start,outDist=1/p.inv-inDist
      const gain=r.plan.recover
      const lead=max(gain,1/p.start)
      const tail=max(gain,1/(1-p.start-1/p.inv))
      cover+=(1-cover)*smooth(1+inDist*lead)*smooth(1+outDist*tail)
    }
  }
  const scale=smooth(t*r.plan.recover)*smooth((1-t)*r.plan.recover)
  neck*=scale;pool*=scale
  return [.57+.86*clip(.5+0.413*pool-0.445*neck+.37*mouth),cover]
}
const keep=true,bankSize=Number(process.env.PERI_RIVER_NODES)||12288
export function catchment(sample,drainageNode=null) {
  // Bounded caches cover a local flight path, independent of tick count.
  // PERI_RIVER_KEEP=1: two halves. Once the young half is full, only the old one
  // goes, and whatever is asked for again moves over. Without it a full cache
  // is emptied, and every valley in use is solved again from its springs.
  let nodeBank=new Map,tiles=new Map,oldNodes=null,oldTiles=null
  // The repeated 3x3 and 7x7 stencils spend most visits on the same
  // working set. Cache by local grid address and verify the full id.
  const hot=new Array(4096)
  function forget(){nodeBank.clear();oldNodes=null;hot.fill(undefined)}
  // hot only ever holds points of the young half: cleared with every turn.
  function turn(){oldNodes=nodeBank;nodeBank=new Map;hot.fill(undefined)}
  const broad=rivers?trunks(sphere,fold,datum):null
  function datum(x,y,z,receivingHead=0){
    const detail={fringe:0}
    const h=sample(0,x,y,z,undefined,detail)
    const lake=lakeShore?detail.lake:poolAt(x,y,z,detail.gain)
    if(receivingHead>0&&(!lake?.head||Math.abs(lake.head-receivingHead)>=1/1024))return Infinity
    return lake?backfill(lake,h,detail.ledge,detail.summit):h
  }
  let lookups=0,misses=0
  function point(face,i,j){
    if(!interior(i,j))({face,i,j}=fold(face,i,j))
    const id=key(face,i,j)
    const slot=(i+j*113)&4095
    let p=hot[slot]
    if(p&&p.id===id)return p
    p=nodeBank.get(id)
    if(p)return hot[slot]=p
    if(oldNodes&&(p=oldNodes.get(id))){nodeBank.set(id,p);return hot[slot]=p}
    const code=imul(i,0x793f5b77)+imul(j,0x62d2cbb3)+imul(face,0x27bb2ee7)
    // A survey of the live world follows the renderer's immutable
    // catchment. Standalone samples and open ocean need no native page.
    const input=drainageNode?.(face,i,j)
    if(input){
      const q={i,j,face,id,h:input[3],x:input[4],y:input[5],z:input[6],code,
               rain:input[7],limit:input[8],tie:input[9],limestone:input[10],head:input[11],
               direction:input[12],drop:input[13],slope:input[14],receiver:null,pred:null,solved:0,
               recharge:0,baseflow:0,groundwater:0,pressure:0,runoff:0,silt:0,infiltration:0,cut:0,deposit:0,water:0}
      nodeBank.set(id,q);return hot[slot]=q
    }
    let s=(i+.5+.552*(noise(code)-.5))*span
    let t=(j+.5+.552*(noise(code+0x2da1982b)-.5))*span
    if(broad){
      // The local catchment receives water at the physical gauge
      // selected inside this very cell by the server survey.
      const k=findStation(face,i,j)
      if(k>=0){
        const d=rivers.data[k+4]
        const u=((d<<16)>>16)/rivers.units,v=(d>>16)/rivers.units
        if(abs(u)<=span/3&&abs(v)<=span/3){s=(i+.5)*span+u;t=(j+.5)*span+v}
      }
    }
    const [x,y,z]=sphere(face,s,t)
    const metadata={fringe:0}
    let raw=floor(sample(0,x,y,z,9,metadata)*256+.5)/256
    let stage=boundary(x,y,z,metadata.gain)
    let receiving=false,sideHead=0
    if(broad){
      let water=broad(face,s,t,x,y,z,raw-sea)
      // A 128 m routing node can sit just inside the coarse bank but
      // outside the actual wet section. Issue the terminal tie only
      // after checking the exact relief and reconstructed lake sill.
      if(water&&(water.wet>0||(water.cover>.94&&water.margin<45))){
        raw=datum(x,y,z)
        water=broad(face,s,t,x,y,z,raw-sea)
      }
      if(water){
        if(water.wet<.999&&water.cover>.02){
          const stage=raw+(water.delta-water.wall)/water.cover
          if(water.cover>.5)sideHead=stage+4.5*smooth((water.cover-.5)/.5)
          const initial=max(raw+water.delta,sideHead),lift=stage+4.5-initial
          if(lift>0){
            const factor=smooth((water.cover-.02)/.06)*smooth((4.5-lift)/2.5)
            sideHead=max(sideHead,initial+factor*lift)
          }
        }
        raw+=water.delta
        // Resolve the 1/1024 m gauge on the unrounded pool surface.
        if(water.wet>=.999&&stage>0&&abs(raw-(sea+stage))<1/1024)raw=sea+stage
        if(water.wet>=.999&&raw>=sea+stage){
          stage=raw-sea
          receiving=true
        }
      }
    }
    const limit=sea+stage
    const pool=stage>0?poolAt(x,y,z,metadata.gain):null
    const flooded=receiving||(stage>0&&raw<limit)
    const natural=stage>0?max(raw,limit+4.5):raw
    const h=sideHead>0?max(natural,sideHead):natural
    const tie=receiving?-1:stage>0&&h<=limit+4.5?(pool?.brim>0?pool.rim:1):0
    // The trade winds dry the subsiding belts. Polar ocean fronts and
    // equatorial convergence replenish soil water. High windward slopes
    // recover a fraction of this potential water through forced lift.
    const u=x/R,v=y/R,w=z/R
    const latitude=abs(v+.074*u-.053*w+.147*u*w+.068*v*(u*u-w*w))
    const heat=smooth((latitude-0.211)/0.172)*smooth((.738-latitude)/.233)
    const equator=smooth((.169-latitude)/.128)
    const temperate=smooth((latitude-.628)/.166)*smooth((1.03-latitude)/.162)
    const lift=smooth((h-sea-571)/1410)
    const supply=1.55+1.2*equator+1.24*temperate-heat*(1.41-0.146*lift)
    const rain=h<sea||flooded?0:(.71+.58*noise(code+0x48a593d3))*(1.15-.7*abs(y)/R)*supply*soaked(x,y,z)
    // Keep gross precipitation and the same quantised rock cover as
    // the native pressure solve at this final, possibly moved position.
    const limestone=floor(65535*clip(limestoneCover(x,y,z))+.5)
    const q={i,j,face,id,h,x,y,z,code,rain,limit,tie,receiver:null,pred:null,drop:0,slope:0,solved:0,
             limestone,recharge:0,baseflow:0,groundwater:0,pressure:0,
             runoff:0,silt:0,infiltration:0,cut:0,deposit:0,water:0}
    nodeBank.set(id,q);return hot[slot]=q
  }
  // Minimum spill head over four downstream half-planes. Each step
  // advances one cell, so chains cannot recirculate within the flood.
  const fronts=[[[1,-1],[1,0],[1,1]],[[-1,-1],[-1,0],[-1,1]],[[-1,1],[0,1],[1,1]],[[-1,-1],[0,-1],[1,-1]]]
  const boundSpill=true
  function escape(p,f,t){
    if(t===0||p.h<=sea)return p.h
    const index=f*6+t-1
    if(!p.front)p.front=[]
    if(p.front[index]!==undefined)return p.front[index]
    let head=Infinity
    for(const d of fronts[f]){
       const i=p.i+d[0],j=p.j+d[1]
       const n=point(p.face,i,j)
       // Every downstream sill is at least its local elevation. The
       // best spill can only decrease, and this step clamps it at p.h.
       if(n.h>=head)continue
       const g=interior(i,j)?f:fold(p.face,i,j,f).f
       head=min(head,escape(n,g,t-1))
       if(head+.28515625<=p.h)break
    }
    return p.front[index]=max(p.h,head+.28515625)
  }
  // Return an exact sill below the caller's known outlet, or a
  // conservative lower bound at least as high as that outlet.
  function bounded(p,f,t,cap){
    if(t===0||p.h<=sea)return p.h
    const index=f*6+t-1
    // Exact cached heads are above sea level. Negative entries are
    // lower bounds, usable only when the caller's cap is no greater.
    if(p.front){
      const q=p.front[index]
      if(q!==undefined){
        if(q>=0)return q
        if(-q>=cap)return cap
      }
    }
    // The parent can already escape at cap. Any higher branch is
    // irrelevant to this call, even before adding the step height.
    let head=cap
    for(const d of fronts[f]){
       const i=p.i+d[0],j=p.j+d[1]
       const q=hot[(i+j*113)&4095]
       const n=q&&q.id===key(p.face,i,j)?q:point(p.face,i,j)
       if(n.h>=head)continue
       if(t===1||n.h<=sea)head=n.h
       else{
         const g=interior(i,j)?f:fold(p.face,i,j,f).f
         head=min(head,bounded(n,g,t-1,head))
       }
       if(head+.28515625<=p.h)break
    }
    // A clipped search can establish that no outlet improves its
    // parent's best head. Do not retain that partial result as a sill.
    if(!p.front)p.front=[]
    if(head===cap){
      p.front[index]=-cap
      return cap
    }
    return p.front[index]=max(p.h,head+.28515625)
  }
  function spill(p){
    if(p.head!==undefined)return p.head
    let h=p.h+(p.limit>sea&&p.h<=p.limit+4.5?0:36)
    for(let i=0;i<4&&h>p.h;i++)h=min(h,boundSpill?bounded(p,i,6,h):escape(p,i,6))
    return p.head=h
  }
  function flow(p){
    if(p.receiver)return
    if(p.direction!==undefined){
      const d=p.direction
      p.receiver=d<0?p:point(p.face,p.i+d%3-1,p.j+floor(d/3)-1)
      return
    }
    let best=p,grade=0
    if(boundSpill)spill(p)
    if(p.h>sea&&p.tie>=0)for(const d of neighbors){
      const o=point(p.face,p.i+d[0],p.j+d[1])
      const a=p.x-o.x,b=p.y-o.y,c=p.z-o.z
      const step=sqrt(a*a+b*b+c*c)
      // A receiver cannot lie below its own bed. Include positive
      // flat ties before comparing with the selected downward grade.
      if(boundSpill&&max(p.head-o.h,(p.tie-o.tie)*1e-6)/step<=grade)continue
      const drop=spill(p)-spill(o)
      const g=(drop===0?(p.tie-o.tie)*1e-6:drop)/step
      if(g>grade){
        if(broad&&o.tie>=0&&broad.crosses(p,o))continue
        best=o;grade=g
      }
    }
    p.receiver=best;p.drop=spill(p)-spill(best);p.slope=grade
  }
  function feed(p){
    if(p.pred)return p.pred
    const parents=[]
    for(const d of neighbors){
      const a=point(p.face,p.i+d[0],p.j+d[1])
      // Even at maximum fill a lower head cannot flow to p.
      // Marine and terminal neighbours drain only to themselves.
      if(boundSpill&&a!==p&&(a.h<=sea||a.tie<0||a.h+36<p.head))continue
      flow(a)
      if(a.receiver.id===p.id&&!parents.includes(a))parents.push(a)
    }
    p.pred=parents
    return parents
  }
  // A complete upstream solve, independent of fetch order and tile bounds.
  // Heads, or their shoreline tie on flats, decrease strictly downhill.
  // No predecessor can belong to two branches. The explicit work stack
  // allows long catchments without a recursion limit in the flight server.
  const transmission=.979
  function transport(root){
    if(root.solved===2)return
    const stack=[root]
    while(stack.length){
      const p=stack[stack.length-1]
      if(!p.solved){
        p.solved=1
        flow(p)
        const input=feed(p)
        for(const a of input){
          if(a.solved===1)throw Error('cyclic tributary')
          if(!a.solved)stack.push(a)
        }
        if(stack[stack.length-1]!==p)continue
      }
      let supply=0,load=0,baseflow=0,groundwater=0,pressure=Infinity
      const closed=p.receiver===p&&p.h>sea&&p.limit===sea
      const outlet=p.h<=sea||p.tie<0||(p.limit>sea&&p.h<=p.limit+4.5)
      const opening=max(p.limit,p.head-4.5)
      for(const a of p.pred){
        supply+=a.runoff
        load+=a.silt
        if(a.groundwater>0){
          // A fall in cover opens a spring only when the incoming
          // pressure can also reach the uncut local water surface.
          const loss=outlet?1:1-p.limestone/(a.limestone||65535)
          const share=closed?0:max(0,loss)*smooth((a.pressure-opening)/.28515625)
          const spring=a.groundwater*share
          baseflow+=spring
          const left=a.groundwater-spring
          if(left>0){
            groundwater+=left
            pressure=min(pressure,a.pressure)
          }
        }
      }
      // The bank and bed absorb a share of each incoming flux. They
      // retain the new rain locally until it leaves through a receiver.
      // Closed inland basins keep the remaining sediment at the bottom.
      const recharge=(p.limestone/65535)*min(.94*p.rain,2.75)
      const q=(p.rain-recharge)+transmission*supply+baseflow
      if(recharge>0){
        groundwater+=recharge
        pressure=min(pressure,p.h,p.head)
      }
      p.recharge=recharge;p.baseflow=baseflow
      p.groundwater=groundwater;p.pressure=groundwater>0?min(pressure,p.head):0
      const capacity=12.1*sqrt(q)*min(1.7,p.slope)
      const cut=max(0,capacity-load)*.61
      const deposit=closed?load:max(0,load-capacity)*.67
      p.runoff=q
      const few=gathered(p.x,p.y,p.z);p.established=q>=21*few||(q>14*few&&p.pred.some(a=>a.established))
      p.infiltration=(1-transmission)*supply
      p.silt=load+cut-deposit
      p.cut=cut;p.deposit=deposit
      let loss=min(.677*p.drop,max(cut+.46*sqrt(q),(.192*p.drop-2.7)*smooth((q-15)/13)))
      // Walls that ice left yesterday: the brook falls over the face and has not sawn a slot into it yet.
      if(brooks&&rise(0,p.x,p.y,p.z)!==0)loss=min(loss,jointed?1.5+.55*sqrt(q)+.10*min(p.drop,60):1.5+.22*sqrt(q)+.03*min(p.drop,60))
      p.water=max(p.limit,p.head-4.5-(p.receiver.tie<0&&p.receiver.limit>sea?0:loss))
      p.solved=2
      stack.pop()
    }
  }
  function course(n){
    if(n.arc)return n.arc
    if(n.h<sea)return null
    transport(n)
    const m=n.receiver
    if(m===n)return null
    const q=n.runoff
    if(q<11)return null
    transport(m)
    const sx=n.x,sy=n.y,sz=n.z,dx=m.x-sx,dy=m.y-sy,dz=m.z-sz
    const length=sqrt(dx*dx+dy*dy+dz*dz),inv=1/length
    const ex=dx*inv,ey=dy*inv,ez=dz*inv
    const a=sy*ez-sz*ey,b=sz*ex-sx*ez,c=sx*ey-sy*ex
    const norm=1/sqrt(a*a+b*b+c*c)
    const ux=a*norm,uy=b*norm,uz=c*norm
    let parent=n,best=0
    for(const p of n.pred)if(p.runoff>best){
      parent=p;best=p.runoff
    }
    const turn=(a,b)=>{
      const u=b.x-a.x,v=b.y-a.y,w=b.z-a.z
      const rise=u*ux+v*uy+w*uz,along=u*ex+v*ey+w*ez
      return length*max(-.91,min(.91,rise/max(1,sqrt(u*u+v*v+w*w)+along)))
    }
    // Each incident reach stays in its own angular sector, measured
    // from the common drainage node. Without this bound, a curved
    // tributary can cross a much lower stream before their confluence.
    let opening=2.7
    const sector=(p,dir)=>{
      let c=-1
      for(const a of p.pred){
        if(a.id===n.id)continue
        const x=a.x-p.x,y=a.y-p.y,z=a.z-p.z
        const d=dir*(x*ex+y*ey+z*ez)/sqrt(x*x+y*y+z*z)
        c=max(c,d)
      }
      if(c<=-.64)return length*2.7
      const cone=sqrt(max(0,(1-c)/(1+c)))
      if(dir<0)opening=cone
      return (.31+.58*smooth((cone-.18)/.59))*length*cone
    }
    const k0u=turn(parent,n),k1u=turn(m,m.receiver)
    // Divide the quintic offset by t and by (1-t). The resulting
    // Bernstein control points must satisfy both junction sectors.
    // These are the same four controls as the native hull test.
    const begin=sector(n,1),finish=sector(m,-1)
    const limit=(v,d)=>max(-d,min(d,v))
    const k0=limit(k0u,min(begin,4*finish)),k1=limit(k1u,min(4*begin,finish))
    let sweep=0,curve=0
    if(min(begin,finish)>1&&q>=17&&n.h>sea&&m.h>sea){
      // Alluvium can migrate across a floodplain. A confined gorge
      // follows the bed more closely even after a sediment pulse.
      const supply=smooth((n.deposit+.48*m.deposit)/(1+.09*sqrt(q)))
      const mobile=(.59+.41*supply)*(1-smooth((n.slope-.017)/.085))
      const width=min((.137+.105*mobile)*length,(.064+.057*mobile)*length+
                      (.77+.53*mobile)*min(21,1.43+.936*sqrt(q)))
      const seek=t=>{
        const offset=t*(1-t)*((1-t)*k0-t*k1)
        const height=l=>floor(sample(0,sx+t*dx+l*ux,sy+t*dy+l*uy,sz+t*dz+l*uz,9)*256+.5)/256
        const delta=height(offset-width)-height(offset+width)
        return (.91+.071*mobile)*width*delta/(.69+(.118-.054*mobile)*width+abs(delta))
      }
      const left=seek(1/3),right=seek(2/3)
      sweep=(left+right)*(81/32)
      curve=(right-left)*(243/32)*(.61+.09*mobile)
    }
    const entry=.5*k0-.25*k1,exit=.25*k0-.5*k1
    const front=limit(entry+sweep-curve,min(begin,1.5*finish))
    const back=limit(exit+sweep+curve,min(1.5*begin,finish))
    sweep=.5*((front-entry)+(back-exit))
    curve=.5*((back-exit)-(front-entry))
    const q1=min(1.17*q,max(.86*q,m.runoff))
    const jet=1-0.483*smooth((n.slope-.057)/.303)
    const dJet=1-0.483*smooth((m.slope-.057)/.303)-jet
    // A genuine emergence has no incident surface thread. Its
    // underground tributaries may already form a common dry bed.
    const spring=n.established&&q>=21&&!n.pred.some(a=>
      min(1.17*a.runoff,max(.86*a.runoff,q))>(a.established?17:20))
    return n.arc={n:{id:n.id,h:n.h,water:n.water,deposit:n.deposit,established:n.established,spring},m:{water:m.water,deposit:m.deposit,h:max(sea,m.h),limit:m.limit,regional:m.tie<0&&m.limit>sea,sink:m.receiver===m},
      code:n.code,opening,sx,sy,sz,dx,dy,dz,ex,ey,ez,length,inv,q0:q,q1,jet,dJet,ux,uy,uz,k0,k1,curve,sweep,
      estuary:m.h<sea?min(5,1+(sea-m.h)/max(5,n.head-sea)):1}
  }
  // A tributary may reach the edge of a wide, sloping channel a
  // full grid cell before its nominal outlet. Locate the physical
  // meeting point and project its pressure upstream before incision.
  function landing(n,r){
    if(r.inlet===undefined){
      let ratio=1,held=r.m.water,found=false,point
      let last=0
      const pressure=t=>{
        const b=t*(1-t)
        const bend=b*((1-t)*r.k0-t*r.k1+4*b*(r.sweep+r.curve*(2*t-1)))
        const x=r.sx+t*r.dx+bend*r.ux,y=r.sy+t*r.dy+bend*r.uy,z=r.sz+t*r.dz+bend*r.uz
        const scale=R/sqrt(x*x+y*y+z*z)
        const p=map(x,y,z)
        const raw=datum(x,y,z)
        const water=broad(p.face,p.x,p.y,x*scale,y*scale,z*scale,raw-sea)
        if(!water||water.margin>8)return null
        const head=raw+(water.delta-water.wall)/max(.05,water.cover)
        return {head,side:water.margin}
      }
      for(let l=1;l<=16;l++){
        const t=l/16
        const q=pressure(t)
        if(!q){last=t;continue}
        point=max(point??-Infinity,q.head)
        if(!found&&q.side<8){ratio=1/max(0.0117,t-0.0625);found=true}
        if(q.side>=0)continue
        let a=last,b=t
        for(let l=0;l<5;l++){
          const t=.5*(a+b),s=pressure(t)
          if(s){b=t;point=max(point,s.head)}else a=t
        }
        if(abs(point-held)>.001)held=point
        break
      }
      r.inlet={ratio,held:min(n.water,max(sea,held))}
    }
    return r.inlet
  }
  // Estimate the amount of incision necessary to keep a river from
  // following a raised causeway above its own valley. Sample the natural
  // substrate across the planned channel and along its curved centre.
  function need(n){
    if(n.need!==undefined)return n.need
    const r=course(n)
    if(!r)return n.need=0
    const m=n.receiver
    let loss=max(0,n.water-n.h,m.water-max(sea,m.h))
    if(n.h>=sea){
      r.rock=[];r.bankDip=[]
      for(let j=1;j<3;j++){
        const t=j/3,s=t*(1-t)
        const bend=s*((1-t)*r.k0-t*r.k1+4*s*(r.sweep+r.curve*(2*t-1)))
        const q=r.q0+(r.q1-r.q0)*t
        const reach=(r.jet+t*r.dJet)*min(21,1.43+.936*sqrt(q))
        const l=clip(t*r.estuary),fraction=l+.48*l*(1-l)*(2*l-1)
        const water=n.water+(m.water-n.water)*fraction
        let bottom=Infinity,rise=0
        for(let side=-1;side<=1;side+=2){
          const offset=bend+side*(0.69*reach+1.5)
          const h=sample(0,r.sx+t*r.dx+offset*r.ux,r.sy+t*r.dy+offset*r.uy,r.sz+t*r.dz+offset*r.uz,9)
          rise+=side*floor(h*256+.5)/256
          bottom=min(bottom,floor(h*256+.5)/256)
          const shortage=water-max(sea,floor(h*256+.5)/256)
          const draw=m.water===sea?max(.08,1-fraction):1
          loss=max(loss,shortage/draw)
        }
        r.rock.push(bottom);r.bankDip.push(Math.fround(rise))
      }
    }
    const activation=smooth((r.q0/gathered(n.x,n.y,n.z)-11)/13)
    return n.need=activation*min(82,1.9+loss)
  }
  // Propagate bed clearance requests through the two following reaches.
  function demand(n,k){
    if(!n.depths)n.depths=[]
    if(n.depths[k]!==undefined)return n.depths[k]
    transport(n)
    let want=max(need(n),n.water-n.h+2)
    for(const a of n.pred){
      want=max(want,need(a))
      if(k>0&&a.runoff>=11)want=max(want,demand(a,k-1)-0.68*(a.water-n.water))
    }
    return n.depths[k]=want
  }
  // At step k, available incision is bounded by the prior solution
  // at the receiving node plus 93% of the original drop. Since every
  // iteration is monotone, adjacent tiles retain the same water profile.
  function carve(n,k){
    if(k===0)return 0
    if(!n.cuts)n.cuts=[]
    if(n.cuts[k]!==undefined)return n.cuts[k]
    transport(n)
    const m=n.receiver
    if(n.water<=n.limit)return n.cuts[k]=0
    let want=min(n.water-n.limit,demand(n,2))
    if(n.limit>sea){
      const excess=n.water-n.limit-want
      want+=excess*smooth((1.05-excess)/.68)
    }
    if(n===m)return n.cuts[k]=min(want,n.water-sea)
    if(m.tie<0&&m.water>sea){
      const r=course(n)
      if(r)want=min(want,n.water-landing(n,r).held)
    }
    if(want===0)return n.cuts[k]=0
    transport(m)
    const margin=(n.limit>sea?1:.93)*(n.water-m.water)
    return n.cuts[k]=want<=margin?want:min(want,margin+carve(m,k-1))
  }
  // Determine the receiving volume after the actual channel has
  // cut through its sill. A basin may have a mapped lake plane far
  // below a separate, higher terminal pocket in the same catchment.
  function terminal(n){
    transport(n)
    if(n.receiver!==n)throw Error('not a terminal runoff node')
    const stage=n.water-carve(n,6)
    const kind=n.h<=sea?'sea':n.tie<0?'regional':
      n.limit>sea&&stage<=n.limit+1/1024?'lake':'pit'
    const retained=kind==='pit'?n.silt:0
    const storage=kind==='pit'?n.runoff+n.groundwater:0
    const exportFlow=kind==='pit'?0:n.runoff
    const exportGroundwater=kind==='pit'?0:n.groundwater
    return {stage,kind,retained,deposit:n.deposit+retained,suspended:n.silt-retained,
      storage,exportFlow,exportGroundwater}
  }
  // The mapped cell is the spherical normalization of a rectangle.
  // On this cube the largest side before normalization is 3.63e-5.
  // Each second derivative has norm <= 6 R, so the four-corner
  // interpolation error is < 2 cm. Included queries have |radius-R|
  // below 5 cm. Round outward by half a metre throughout.
  function outside(n,corners){
    flow(n)
    const m=n.receiver
    if(m===n)return true
    const a=m.x-n.x,b=m.y-n.y,c=m.z-n.z
    const L=sqrt(a*a+b*b+c*c)
    if(!(L>0))return false
    const u=n.y*c-n.z*b,v=n.z*a-n.x*c,w=n.x*b-n.y*a
    let l=Infinity,r=-Infinity,down=l,up=r
    for(let i=0;i<4;i++){
      const d=corners[i],x=d[0]-n.x,y=d[1]-n.y,z=d[2]-n.z
      const t=x*a+y*b+z*c,q=x*u+y*v+z*w
      if(t<l)l=t
      if(t>r)r=t
      if(q<down)down=q
      if(q>up)up=q
    }
    // Query weight is exactly zero at four times squared endpoint
    // distance plus squared normal distance >= 67^2.
    if(r < -34*L||l>(34+L)*L)return true
    // Quintic Bezier ordinates have absolute bounds
    // [0,.182,1.08,1.08,.182,0]*L from turn() and sector(). With
    // s=t*(1-t) the Bernstein envelope is L*s*(.91+8.07*s).
    const lateral=(68+.734*L)*sqrt(u*u+v*v+w*w)
    return down>lateral||up < -lateral
  }
  function arcs(face,i,j,local=false,x=0,y=0){
    const ix=local?min(7,max(0,floor(8*(x/span-i)))):0
    const iy=local?min(7,max(0,floor(8*(y/span-j)))):0
    lookups++
    const id=key(face,i,j)+(local?(1+ix+iy*8)*1099511627776:0)
    if(tiles.has(id))return tiles.get(id)
    const kept=oldTiles?.get(id)
    // An old hit must not enlarge an already full generation.
    if(kept){if(tiles.size<4096)tiles.set(id,kept);return kept}
    misses++
    if(nodeBank.size>=bankSize){if(keep)turn();else forget()}
    const u=i*span+ix*16,v=j*span+iy*16,d=16
    const corners=local?[sphere(face,u,v),sphere(face,u,v+d),sphere(face,u+d,v),sphere(face,u+d,v+d)]:null
    const list=[]
    for(let v=j-3;v<=j+3;v++)for(let u=i-3;u<=i+3;u++){
      const n=point(face,u,v)
      if(local&&!n.arc&&n.h>=sea&&outside(n,corners))continue
      const r=course(n)
      if(!r)continue
      if(!r.shaped){
        r.n.water=n.water-carve(n,6)
        r.m.water=n.receiver.water-carve(n.receiver,6)
        if(r.m.sink&&r.m.limit>sea&&r.m.water>r.m.limit+1/1024)
          r.m.deposit=terminal(n.receiver).deposit
        // Follow the first crossing of the natural marine shoreline.
        // The outlet may enter open water well before its final node.
        if(r.m.water===sea&&r.n.water>sea){
          let last=n.h
          for(let l=1;l<=4;l++){
            const t=l/4,b=t*(1-t)
            const bend=b*((1-t)*r.k0-t*r.k1+4*b*(r.sweep+r.curve*(2*t-1)))
            const h=floor(sample(0,r.sx+t*r.dx+bend*r.ux,r.sy+t*r.dy+bend*r.uy,r.sz+t*r.dz+bend*r.uz,9)*256+.5)/256
            if(h<=sea){
              const stop=(l-1+clip((last-sea)/max(.001,last-h)))/4
              r.estuary=max(r.estuary,1/max(.125,stop-0.016))
              break
            }
            last=h
          }
        }
        // A major channel can be much wider than one drainage cell.
        // Locate its first wetted section along the surveyed thalweg.
        // Complete the tributary drop there, before the contributing
        // centreline passes beneath the receiving surface.
        if(n.receiver.tie<0&&r.m.water>sea){
          const {ratio,held}=landing(n,r)
          r.m.water=min(r.n.water,held)
          if(r.n.water>r.m.water)r.estuary=max(r.estuary,ratio)
        }
        need(n)
        r.shaped=true
      }
      list.push(r)
    }
    if(tiles.size>=4096){if(keep){oldTiles=tiles;tiles=new Map}else tiles.clear()}
    tiles.set(id,list)
    return list
  }
  function query(nx,ny,nz,bed,info,banks=0){
    if(bed<=sea-60&&!broad)return bed
    const survey=info?.riverTrace
    const pos=map(nx,ny,nz)
    const {x,y,face,taper}=pos
    if(taper===0&&!broad)return bed
    const local=abs(nx*nx+ny*ny+nz*nz-R*R)<999999
    const group=taper===0||bed<=sea-60?[]:arcs(face,floor(x/span),floor(y/span),local,x,y)
    let available=0,margin=0,weight=0,current=0,height=0,column=0,wet=0,dry=1,sediment=0,speed=0,flowX=0,flowY=0,flowZ=0
    let crossing=0,cleared=0,carved=0
    for(const r of group){
      const a=nx-r.sx,b=ny-r.sy,c=nz-r.sz
      const k=a*r.ex+b*r.ey+c*r.ez
      const t=clip(k*r.inv),s=t*(1-t)
      const bend=s*((1-t)*r.k0-t*r.k1+4*s*(r.sweep+r.curve*(2*t-1)))
      const dx=k-t*r.length,dy=a*r.ux+b*r.uy+c*r.uz-bend
      // Flatten each end cap along the chord. The terminal pool
      // still covers its own section but yields to a tributary that
      // already descends past the junction.
      const d2=4*dx*dx+dy*dy
      if(d2>=67*67)continue
      const q=r.q0+(r.q1-r.q0)*t
      const minimum=r.n.established?17:20
      const strength=smooth((q-14)/(minimum-14)),liquid=smooth((q-21)/8)
      const bore=.38*smooth(q-minimum)
      if(strength===0)continue
      const u=sqrt(q)
      const level=clip(t*r.estuary)
      if(!r.plan)profile(r,sample)
      const mouth=r.plan.lowerPool?1-smooth((1-level)*r.plan.lowerPool):0
      const [width,cover]=throat(r,level,mouth)
      let bankfull=(r.jet+t*r.dJet)*(min(21,1.43+.936*u)+1.4*max(-2.7,min(2.7,banks)))*width
      const scour=(r.plan.cut+t*r.plan.dCut)*smooth((29-q)/7)
      const flood=(min(21,1.43+.936*u)+3.78)*(r.jet+t*r.dJet)*1.43
      // The bank follows the surveyed width through the free sheet.
      // Rejoin ordinary alluvial slopes over a finite cross-section.
      if(cover>0){
        const excess=max(0,.575*r.plan.width*cover-bankfull)
        bankfull+=excess<.2?2.5*excess*excess:excess-.1
      }
      const rim=bankfull+scour*(flood-bankfull)
      const reach=min(66,19+3.72*rim)
      let radius=liquid*bankfull+bore*(1-liquid)
      if(r.n.spring){
        const recovery=max(2.8,.23*r.plan.recover)
        const lead=r.plan.first||0
        const part=smooth(level*max(recovery,lead))
        const source=.38*sqrt(r.q0/21)*(.75+.25*r.jet)
        radius+=(1-part)*(source-radius)
      }
      const mobility=radius/bankfull
      const distance=sqrt(.01+d2)
      if(distance>=reach)continue
      const amount=strength*smooth((reach-distance)/(reach-rim-.42))*(1-(.37-0.3*scour)*smooth((distance-rim-.38)/13.6))
      const {h:station,open,rate:velocity,diversion,offset,bypass,carrier,launch,slew}=stage(r,level,dy)
      const side=max(0,distance-radius)
      // Inland and marine reaches both use an early end to the
      // active channel. Only the latter rejoins a submerged shelf.
      const seaward=r.estuary>1&&r.m.water===sea
      let tide=seaward?smooth((station-sea)/6.4):1
      // Restore submerged terrain only after the station has reached
      // sea level. Tapering earlier would imprint coastal pebbles on
      // the stream profile and make the last metres climb uphill.
      const marine=seaward?smooth((t*r.estuary-1)*4):0
      let terrace=side*(.255+.0047*side+.043*banks)
      if(r.plan.split>0){
        const a=1-level
        const wall=level*(a*a*(3*r.plan.grade0)+level*(a*(3*r.plan.grade1)+level*(r.m.water-r.n.water)))
        const relief=r.n.water-station+wall
        const v=side*r.plan.split/(1+0.45*abs(relief)*r.plan.split)
        terrace+=relief*(v*v/(1+v*v))
      }
      let toePressure=0
      if(r.plan.lowerPool>0&&r.m.water>sea){
        const depth=.84+0.85*max(0,terrace)
        tide=1-smooth((r.m.water-bed)/depth)*smooth(1+(r.m.water-station)/2)
        // Recover the drowned apron, leaving the full water filter
        // inside the moving channel. Tie the cut to critical depth.
        if(!r.m.regional){
          const u=Math.fround(r.critical)
          const h=Math.fround(Math.fround(Math.fround(1/9.81)*u)*u)
          const room=max(0,r.m.water-bed)
          toePressure=smooth((side-.25)/(.84+3*h))*room*(h/(h+room))
        }
      }
      const target=station+terrace*tide+marine*min(0,bed-sea)-(1-tide)*toePressure
      const knot=clip((1.25+(radius-distance))/3.25)
      // Distribute pressure according to the active discharge.
      // A dry tributary can cut its own bank without raising the
      // water surface of a larger channel at the confluence.
      const own=.046875+.953125*knot*knot*knot*(10+knot*(6*knot-15))*strength
      const base=own*own,w=amount*(base*base)/(0.0039063+d2)
      weight+=w;height+=w*(target-bed);dry*=1-amount
      if(survey&&w>0)survey.local.push({id:r.n.id,t,weight:w,distance,radius})
      if(broad||info){
        margin+=w*(distance-radius)
        available+=w*max(0,station-r.m.water)
      }
      if(info){
        const pond=open*(smooth((radius+.22-distance)/.46)-smooth((.22-radius-distance)/.46))
        crossing=max(crossing,wet*pond)
        wet=max(wet,pond)
        cleared=max(cleared,(radius-distance)*open)
        // Integrate the parabolic bed against the same normalized
        // lateral speed as the renderer, before reservoir mixing.
        if(radius>distance){
          const supply=q*(.283+.032*u)
          const depth=min(.64*radius,supply/(1.44*bankfull*velocity))
          const section=max(0,1-(.01+d2)/(radius*radius+.0000001))
          const hollow=depth*section*open
          carved=max(carved,hollow)
          column+=w*hollow
        }
        // Widen the receiving momentum profile with each incoming
        // arm. Pressure still resolves the immediate waterline.
        const span=max(3.25,2.25+.48*radius)
        const cone=clip((1.25+(radius-distance))/span)
        // Preserve load through the wet filter and let the transported
        // fraction fall with the carrier in the exposed bank fringe.
        const fringe=smooth(1.25+(radius-distance))
        const feed=.046875*fringe+.953125*cone*cone*cone*(10+cone*(6*cone-15))*strength
        const scale=.44*bankfull,square=feed*feed
        const advect=amount*(square*square)/(d2+.16+scale*scale)*mobility*mobility*radius*radius
        current+=advect
        sediment+=advect*(r.n.deposit+(r.m.deposit-r.n.deposit)*t)*fringe
        const len=r.inv
        let gradient=(1-2*t)*((1-t)*r.k0-t*r.k1+4*s*(r.sweep+r.curve*(2*t-1)))+
                       s*(-r.k0-r.k1+4*(r.sweep*(1-2*t)+r.curve*(6*s-1)))
        const cosine=1/sqrt(1+(gradient*len)*(gradient*len))
        const bank=2*clip(.5+.5*dy/max(.1,radius))-1
        const turn=-r.k0-r.k1+4*(r.sweep*(1-2*t)+r.curve*(6*s-1))
        const second=-2*((1-t)*r.k0-t*r.k1+4*s*(r.sweep+r.curve*(2*t-1)))+
                     2*(1-2*t)*turn+s*(-8*r.sweep+24*r.curve*(1-2*t))
        const curvature=second*len*len*cosine*cosine*cosine
        const stress=2*clip(.5+radius*curvature)-1
        const shear=1.2-.6*bank*bank-.41*stress*bank*(1-bank*bank)
        const longitudinal=velocity*shear*(r.m.regional?1/(1+.3182*mouth):1-mouth)
        let rate=longitudinal*cosine*sqrt(mobility)
        const turn0=gradient
        // At an unimpounded junction the wet envelope closes along
        // the incoming axis as well. Turn in the same elliptical
        // section before a wide tributary can overshoot its outlet.
        let wall=abs(bank)
        if(!r.plan.lowerPool&&r.estuary===1&&k>r.length){
          const ahead=2*(k-r.length)/max(.1,radius)
          wall=sqrt(bank*bank+ahead*ahead)
        }
        const edge=(1-bypass)*smooth((wall-.78)/.19)
        let forward=(1-edge)*(1-diversion)
        gradient+=r.length*strain(r,level,dy,bank,shear)
        gradient=gradient*forward+r.length*(offset*(1-edge)-.72*edge*bank)
        if(!r.plan.lowerPool&&r.estuary===1&&level>.44){
          const depth=min(1.52*radius+1,.56*r.length)
          const v=clip((1-level)*r.length/depth)
          const inward=-6*0.58*v*(1-v)*dy*forward/depth
          gradient+=r.length*inward/sqrt(1+(inward/.84)**2)
        }

        if(carrier>0){
          const free=smooth((radius-distance)/.23)
          rate+=free*(launch-carrier*rate)
          forward+=free*carrier*(1-forward)
          gradient+=free*(r.length*slew+carrier*(turn0-gradient))
        }
        speed+=advect*rate*sqrt(forward*forward+(gradient*len)*(gradient*len))
        flowX+=advect*(r.dx*forward+r.ux*gradient)*len*rate
        flowY+=advect*(r.dy*forward+r.uy*gradient)*len*rate
        flowZ+=advect*(r.dz*forward+r.uz*gradient)*len*rate
      }
    }
    // The regional graph is complete across cube corners. Only
    // a local flood stencil can lack neighbours there.
    const alpha=taper*smooth((bed-sea+60)/45)
    const gain=(1-dry)*alpha/(6.25e-14+weight)
    let side=margin/(6.25e-14+weight),depth=column/(6.25e-14+weight)
    if(crossing>0){
      const contact=crossing*smooth(-side/.23)
      depth+=contact*max(0,carved-depth)
      side-=contact*max(0,cleared+side)
    }
    if(broad){
      const regional=broad(face,x,y,nx,ny,nz,bed-sea,survey?.regional)
      if(regional){
        const open=regional.wet
        const local=(1-dry)*alpha
        const core=1-smooth(max(0,side)/4)
        const g=regional.margin-.31
        const head=(regional.delta-regional.wall)/max(.05,regional.cover)
        // Bound local pressure relief by the distance left to the
        // main channel. The fine bank itself can be metres wide.
        const transfer=max(open,(1-smooth(g/8)))
        const exposed=1-transfer,share=exposed*local
        const bridge=transfer*core*local
        const excursion=exposed*(gain*height-local*head)
        const run=max(0,g)
        const above=max(0,excursion-exposed*available*gain-1.08*run)
        const below=max(0,-excursion-.18*run)
        const active=above+below
        const fraction=active/(active+.38*run+.00390625)
        const bound=smooth(regional.cover)*fraction
        const delta=regional.delta*(1-share)+exposed*gain*height+bridge*(head-regional.delta)-(above-below)*bound
        if(info){
          // Transfer momentum on the wet overlap, with a shorter
          // turning distance where the receiving river is narrow.
          const channel=wet*alpha
          const width=max(.125,min(4+min(8,.4*max(0,-side)),0.8*regional.section))
          const into=smooth(-regional.margin/width)
          const length=sqrt(1e-32+flowX*flowX+flowY*flowY+flowZ*flowZ)
          const outward=(regional.bx*flowX+regional.by*flowY+regional.bz*flowZ)/length
          const fluid=into+open*channel*(1-into)*smooth((outward+.25)*2)
          const mix=(1-fluid)*(1-open*(1-channel))*local/(6.25e-14+current)
          const moving=open+(fluid-open)*channel
          if(survey)survey.share={local:share,regional:regional.cover*(1-share),moving,open,gap:regional.margin}
          Object.assign(info,{sandMargin:side+(1-share)*regional.cover*(regional.margin-side),weight:share+regional.cover*(1-share),wet:open+(1-open)*wet*alpha,
            mappedJet:moving*regional.jet,mappedPlunge:moving*regional.plunge,
            riverDepth:(1-fluid)*(1-open*(1-channel))*depth,
            sediment:sediment*mix+moving*regional.sediment,speed:speed*mix+moving*regional.speed,
            flowX:flowX*mix+moving*regional.flowX,flowY:flowY*mix+moving*regional.flowY,
            flowZ:flowZ*mix+moving*regional.flowZ,bed,alt:bed+delta,face})
        }
        return bed+delta
      }
    }
    if(info){
      const mix=(1-dry)*alpha/(6.25e-14+current)
      Object.assign(info,{sandMargin:weight>0?side:1e6,weight:(1-dry)*alpha,wet:wet*alpha,sediment:sediment*mix,
        riverDepth:depth,
        speed:speed*mix,flowX:flowX*mix,flowY:flowY*mix,flowZ:flowZ*mix,bed,alt:bed+gain*height,face})
    }
    return bed+gain*height
  }
  const stats=()=>({nodes:nodeBank.size,tiles:tiles.size,misses,lookups})
  // Survey tools inspect complete reaches. Ordinary collision queries
  // only resolve upstream input once they enter that reach's support.
  function survey(face,i,j){
    const group=arcs(face,i,j)
    for(const r of group)if(!r.plan)profile(r,sample)
    return group
  }
  function releaseSurvey(){forget();tiles.clear();oldTiles=null}
  return {query,broad,arcs:survey,map,stats,point,transport,terminal,sphere,fold,limit,span,sea,releaseSurvey}
}
