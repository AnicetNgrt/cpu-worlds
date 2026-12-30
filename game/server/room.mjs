// A cabin's floor for the person in it: how far the nearest solid is, how he slides along it, and the way round it. Metres, x and z of the cabin.
// Filled either from a clearance map made out of the maker's own solids (tools/cabin.cpp), or from a list of simple bodies:
//   {at:[x,z], half:[hx,hz], turn:radians}  a box seen from above, turn like atan2(x,z)      {at:[x,z], r}  something round
// Only what stands between knee and head belongs in the list. No state: the same question always has the same answer.
const {hypot,min,max,ceil,floor,round,sin,cos}=Math
export const BODY=.24                                    // half a person's width; the makers test their boats with .25
export class Room{
  constructor({x0,z0,cell,nx,nz,far}){Object.assign(this,{x0,z0,cell,nx,nz,far});this.ways=new Map()}      // far: metres, row after row along x
  // Bodies inside a floor lo..hi; outside the floor everything is solid
  static of(lo,hi,bodies,cell=.05){
    const nx=round((hi[0]-lo[0])/cell)+1,nz=round((hi[1]-lo[1])/cell)+1,far=new Float32Array(nx*nz)
    for(let j=0;j<nz;j++)for(let i=0;i<nx;i++){
      const x=lo[0]+i*cell,z=lo[1]+j*cell;let d=min(x-lo[0],hi[0]-x,z-lo[1],hi[1]-z)
      for(const b of bodies){const u=x-b.at[0],w=z-b.at[1]
        if(b.r)d=min(d,hypot(u,w)-b.r)
        else{const s=sin(b.turn??0),c=cos(b.turn??0),a=Math.abs(u*c-w*s)-b.half[0],e=Math.abs(u*s+w*c)-b.half[1];d=min(d,a>0||e>0?hypot(max(a,0),max(e,0)):max(a,e))}}
      far[j*nx+i]=max(0,d)
    }
    return new Room({x0:lo[0],z0:lo[1],cell,nx,nz,far})
  }
  clear(x,z){
    const u=(x-this.x0)/this.cell,v=(z-this.z0)/this.cell,i=floor(u),j=floor(v);if(!(i>=0&&j>=0&&i<this.nx-1&&j<this.nz-1))return 0
    const a=u-i,b=v-j,q=j*this.nx+i,f=this.far;return (f[q]*(1-a)+f[q+1]*a)*(1-b)+(f[q+this.nx]*(1-a)+f[q+this.nx+1]*a)*b
  }
  // One step on the floor. What is in the way turns the step along its surface; nothing is ever entered.
  slide(x,z,dx,dz){
    const n=max(1,ceil(hypot(dx,dz)/.03)),e=.02;dx/=n;dz/=n
    for(let k=0;k<n;k++){
      let a=x+dx,b=z+dz
      for(let r=0;r<4&&this.clear(a,b)<BODY;r++){
        const gx=this.clear(a+e,b)-this.clear(a-e,b),gz=this.clear(a,b+e)-this.clear(a,b-e),g=hypot(gx,gz);if(g<1e-9)break
        const out=BODY-this.clear(a,b)+1e-4;a+=gx/g*out;b+=gz/g*out
      }
      if(this.clear(a,b)>=BODY&&hypot(a-x,b-z)<.05){x=a;z=b}
      else if(this.clear(x+dx,z)>=BODY)x+=dx
      else if(this.clear(x,z+dz)>=BODY)z+=dz
      else break
    }
    return [x,z]
  }
  // May one step from cell q to its neighbour (a,b)? Across a corner the middle counts too, not only both ends
  step(q,a,b){if(!a||!b)return true;const [x,z]=this.node(q);return this.clear(x+a*this.cell/2,z+b*this.cell/2)>=BODY}
  node(q){return [this.x0+q%this.nx*this.cell,this.z0+floor(q/this.nx)*this.cell]}
  // The free cell nearest to a point
  near(x,z){
    const ci=round((x-this.x0)/this.cell),cj=round((z-this.z0)/this.cell);let best=-1,d=Infinity
    for(let r=0;r<max(this.nx,this.nz)&&r*this.cell<=d+this.cell;r++)for(let j=cj-r;j<=cj+r;j++)for(let i=ci-r;i<=ci+r;i+=(j===cj-r||j===cj+r)?1:max(1,2*r)){
      if(i<0||j<0||i>=this.nx||j>=this.nz)continue;const q=j*this.nx+i;if(this.far[q]<BODY+.002)continue
      const [a,b]=this.node(q),l=hypot(a-x,b-z);if(l<d&&(l<.2||this.free(x,z,a,b)||this.clear(x,z)<BODY)){d=l;best=q}
    }
    return best
  }
  free(x,z,a,b){const n=ceil(hypot(a-x,b-z)/.02)||1;for(let k=0;k<=n;k++)if(this.clear(x+(a-x)*k/n,z+(b-z)*k/n)<BODY)return false;return true}
  // The way to one goal, worked out beforehand (tools/cabin-ways.mjs): for every cell the next one, 0-8 as (b+1)*3+a+1, 4 at the goal, 9 without a way
  static steps(room,goal){
    const f=room.field(goal),out=new Uint8Array(f.length).fill(9)
    for(let q=0;q<f.length;q++){if(f[q]===Infinity)continue;const i=q%room.nx,j=floor(q/room.nx);let low=f[q],k=4;for(let b=-1;b<=1;b++)for(let a=-1;a<=1;a++){if(i+a<0||j+b<0||i+a>=room.nx||j+b>=room.nz)continue;const v=f[q+b*room.nx+a];if(v<low&&room.step(q,a,b)){low=v;k=(b+1)*3+a+1}}out[q]=k}
    return out
  }
  // Metres to walk from every cell to a goal, computed once a goal
  field(goal){
    let f=this.ways.get(goal);if(f)return f
    f=new Float32Array(this.nx*this.nz).fill(Infinity);f[goal]=0
    const heap=[[0,goal]],swap=(a,b)=>{const t=heap[a];heap[a]=heap[b];heap[b]=t}
    while(heap.length){
      const [d,q]=heap[0],last=heap.pop();if(heap.length){heap[0]=last;let i=0;for(;;){let m=2*i+1;if(m>=heap.length)break;if(m+1<heap.length&&heap[m+1][0]<heap[m][0])m++;if(heap[m][0]>=heap[i][0])break;swap(i,m);i=m}}
      if(d>f[q]+1e-5)continue                                 // f holds 32 bits, d holds 64
      const i=q%this.nx,j=floor(q/this.nx)
      for(let b=-1;b<=1;b++)for(let a=-1;a<=1;a++){
        if(!a&&!b||i+a<0||j+b<0||i+a>=this.nx||j+b>=this.nz)continue;const n=q+b*this.nx+a;if(this.far[n]<BODY+.002||!this.step(q,a,b))continue
        const e=d+this.cell*(a&&b?Math.SQRT2:1)*(1+.4*max(0,.45-this.far[n]));if(e<f[n]-1e-6){f[n]=e;heap.push([e,n]);let k=heap.length-1;while(k){const m=k-1>>1;if(heap[m][0]<=heap[k][0])break;swap(m,k);k=m}}
      }
    }
    if(this.ways.size>40)this.ways.delete(this.ways.keys().next().value)
    this.ways.set(goal,f);return f
  }
  // Corners of the way from one point to another round everything that stands there; null if there is none
  way(from,to){
    if(this.free(...from,...to))return [from,to]
    const goal=this.near(...to),start=this.near(...from);if(goal<0||start<0)return null
    const cells=[from];let q=start;cells.push(this.node(q))
    if(this.known?.goal===goal){while(q!==goal){const k=this.known.next[q];if(k===9||k===4)return null;q+=(floor(k/3)-1)*this.nx+k%3-1;cells.push(this.node(q))}}
    else{const f=this.field(goal);if(f[start]===Infinity)return null
    while(q!==goal){let n=q,low=f[q];for(let b=-1;b<=1;b++)for(let a=-1;a<=1;a++){const m=q+b*this.nx+a;if(f[m]<low&&this.step(q,a,b)){low=f[m];n=m}}if(n===q)return null;q=n;cells.push(this.node(q))}}
    if(this.clear(...to)>=BODY)cells.push(to)
    const out=[from];let k=0
    while(k<cells.length-1){let m=k+1;for(let n=min(cells.length-1,k+60);n>k+1;n--)if(this.free(...cells[k],...cells[n])){m=n;break}out.push(cells[m]);k=m}
    return out
  }
}
