// heat.mjs   What the places of a picture cost, learned from the measured times of its pieces. Pure calculation: no network, no clock.
// A time is work divided by the machine's own speed. So every machine has a learned factor (partUnit), and what all its pieces share in one picture is the machine's, not the places'.
// A piece's time goes to its cells in the shares known so far, so a cell keeps its value when the borders of the pieces move. At rest every picture counts 1/n; one odd time is
// cut to the usual scatter, a lasting change (four pictures or more) makes the cell learn anew.
import {matrix,shift} from './turn.mjs'
const CELL=16,W=120,H=68,N=W*H,FULL=CELL*CELL
const half=l=>l.sort((a,b)=>a-b)[l.length>>1]
// As in polypart.mjs: a cell nobody is sure of follows its neighbours, a sure one stands for itself.
export function smooth(h){
  const {log,sure,out}=h
  for(let y=0;y<H;y++)for(let x=0;x<W;x++){
    const i=y*W+x,l=log[i],left=x?1:0,right=x+1<W?1:0
    const top=y?i-W:i,bottom=y+1<H?i+W:i
    let s=0,n=0
    for(let row=top;row<=bottom;row+=W)for(let j=row-left;j<=row+right;j++){
      const d=log[j]-l,k=(j===i?1:.35/(1+d*d))*(sure[j]+.05)
      s+=k*log[j];n+=k
    }
    out[i]=Math.max(1e-4,Math.exp(s/n))
  }
  return out
}
/** list: [tile, thread-ms, machine, least] of one picture; least = broken off, it takes at least that long. Answer: the picture's own value per cell, NaN where nothing was measured, or null. */
export function learnTimes(h,list,{rest=false,forget=0}={}){
  if(!list.length)return null
  const dev=h.dev??=new Float64Array(N).fill(.3),run=h.run??=new Float64Array(N),keep=Math.max(0,1-forget),most=rest?400:12
  const know=new Float64Array(N),by=new Map(),pieces=[]
  for(let i=0;i<N;i++){
    const s=h.sure[i]=Math.min(rest?400:24,h.sure[i]*keep)
    know[i]=s>=1?Math.exp(h.log[i]):h.out[i]
  }
  // Keep the original order of both the reports and the covered cells.
  // Entries include half rows, field edges, and partial tiles from retries.
  const residual=new Float64Array(list.length)
  for(let i=0;i<list.length;i++){
    const item=list[i],took=item[1]
    if(!(took>0))continue
    const tile=item[0],node=item[2],x=tile[0],y=tile[1],z=Math.min(x+tile[2],1920),d=Math.min(y+tile[3],1080)
    let e=0,s=0,a=0
    for(let r=y>>4;r*CELL<d;r++){
      const dy=Math.min(d,r*CELL+CELL)-Math.max(y,r*CELL)
      for(let c=x>>4;c*CELL<z;c++){
        const j=r*W+c,k=(Math.min(z,c*CELL+CELL)-Math.max(x,c*CELL))*dy/FULL
        e+=know[j]*k;s+=h.sure[j]*k;a+=k
      }
    }
    if(!(a>0))continue
    const r=Math.log((took*(node?.partUnit??1)+1e-3)/(e+1e-3))
    residual[i]=r;pieces.push(i)
    if(!item[3]&&s/a>=2&&took>.3&&node){const l=by.get(node);if(l)l.push(r);else by.set(node,[r])}
  }
  if(!pieces.length)return null
  const mids=new Map();for(const [n,l] of by)if(l.length>=4)mids.set(n,[half(l),l.length])
  if(mids.size>2){
    const all=half([...mids.values()].map(m=>m[0]))
    for(const [n,m] of mids){m[0]=(m[0]-all)*m[1]/(m[1]+2);n.partUnitN=Math.min(50,(n.partUnitN??0)+1);n.partUnit=Math.min(4,Math.max(.25,(n.partUnit??1)*Math.exp(-m[0]/(n.partUnitN+2))))}
  }else mids.clear()
  const sum=new Float64Array(N),area=new Float64Array(N),one=new Float64Array(N).fill(NaN)
  for(let j=0;j<pieces.length;j++){
    const i=pieces[j],item=list[i],r=residual[i]-(mids.get(item[2])?.[0]??0)
    if(item[3]&&r<=0)continue
    const tile=item[0],x=tile[0],y=tile[1],z=Math.min(x+tile[2],1920),d=Math.min(y+tile[3],1080)
    for(let row=y>>4;row*CELL<d;row++){
      const dy=Math.min(d,row*CELL+CELL)-Math.max(y,row*CELL)
      for(let c=x>>4;c*CELL<z;c++){
        const ix=row*W+c,k=(Math.min(z,c*CELL+CELL)-Math.max(x,c*CELL))*dy/FULL
        sum[ix]+=k*r;area[ix]+=k
      }
    }
  }
  for(let i=0;i<N;i++){
    if(!area[i])continue;const l=Math.log(know[i]+1e-9);let r=sum[i]/area[i];one[i]=Math.exp(l+r)
    if(h.sure[i]<1){h.sure[i]=1;h.log[i]=l+r;dev[i]=.3;run[i]=0;continue}
    const z=Math.max(-4,Math.min(4,r/dev[i]));run[i]=.9*run[i]+z
    if(Math.abs(run[i])>(rest?16:12)){run[i]=0;h.sure[i]=Math.min(h.sure[i],rest?4:1)}else if(h.sure[i]>=3)r=Math.max(-3*dev[i],Math.min(3*dev[i],r))
    const n=h.sure[i]=Math.min(most,h.sure[i]+1);h.log[i]=l+r/n;dev[i]=Math.min(.6,Math.max(.08,dev[i]+(Math.min(Math.abs(r),4*dev[i])-dev[i])/Math.min(20,n+2)))
  }
  h.n++;smooth(h);return one
}
/** The eye turned: every value goes where its place is now. Only once the turn is half a cell, from the camera the map was last laid for, so slow turns do not blur it. */
export function carryHeat(h,cam){
  if(!h.cam||!h.n){h.cam=cam;return false}
  const m=matrix(cam,h.cam),d=shift(m);if(!(d>=CELL/2))return false
  h.cam=cam;const dev=h.dev??=new Float64Array(N).fill(.3),run=h.run??=new Float64Array(N),L=new Float64Array(N),S=new Float64Array(N),D=new Float64Array(N).fill(.3)
  for(let y=0;y<H;y++)for(let x=0;x<W;x++){
    const i=y*W+x,X=(x+.5)*CELL,Y=Math.min(1076,(y+.5)*CELL),z=m[6]*X+m[7]*Y+m[8];let a=x,b=y,out=true
    if(z>1e-6){a=(m[0]*X+m[1]*Y+m[2])/z/CELL-.5;b=(m[3]*X+m[4]*Y+m[5])/z/CELL-.5;out=!(a>-1&&b>-1&&a<W&&b<H)}
    a=Math.min(W-1,Math.max(0,a));b=Math.min(H-1,Math.max(0,b));const u=Math.floor(a),v=Math.floor(b);let s=0,n=0,q=0
    for(const [c,r,k] of [[u,v,(1-a+u)*(1-b+v)],[u+1,v,(a-u)*(1-b+v)],[u,v+1,(1-a+u)*(b-v)],[u+1,v+1,(a-u)*(b-v)]])if(k>0&&c<W&&r<H){const j=r*W+c,e=k*(h.sure[j]+.05);s+=e*h.log[j];n+=e;q+=k*h.sure[j]}
    L[i]=n>0?s/n:0;S[i]=out?0:q;if(!out)D[i]=dev[Math.round(b)*W+Math.round(a)]
  }
  h.log.set(L);h.sure.set(S);dev.set(D);run.fill(0);smooth(h);return true
}
/** The time shown for a machine: at rest, with the same layout, the mean over all pictures since; otherwise the newest one. A picture's fields report one after the other: the latest end counts. */
export function meanEnd(was,at,ms,steady){
  if(was?.at===at){const raw=Math.max(was.raw,ms);return {...was,raw,ms:was.base+(raw-was.base)/was.n}}
  const n=steady&&was?.n?was.n+1:1,base=n>1?was.ms:0;return {at,raw:ms,n,base,ms:base+(ms-base)/n}
}
