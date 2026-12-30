// turn.mjs   Old pieces that fill a picture's gaps, turned to where they belong now. Needs only the two cameras, no distances: around one eye point this is exact for near and far.
// Whole pixels are taken (the nearest one), never mixed ones: as sharp as drawn, at most half a pixel off. A step of the eye itself is not corrected: near things stay as wrong as without this.
const HALF=0x01000000,PACK=0x02000000,CX=60,CY=135,WIDE=1920,HIGH=1080
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],unit=a=>{const l=Math.hypot(...a);return a.map(v=>v/l)}
function axes(cam){const f=unit(cam[1]),r=unit(cross(cam[2],f));return [r,cross(f,r),f]}
// Nine numbers: where the middle of a pixel of `now` was in `old`. cam = [pos, forward, up, tanHalf], as share.mjs keeps it.
export function matrix(now,old){
  const n=axes(now),o=axes(old),F=.5*HIGH/now[3],G=.5*HIGH/old[3],mx=WIDE/2,my=HIGH/2,a=o.map(k=>{const x=dot(k,n[0])/F,y=-dot(k,n[1])/F;return [x,y,dot(k,n[2])-mx*x-my*y]})
  return [0,1,2].map(k=>G*a[0][k]+mx*a[2][k]).concat([0,1,2].map(k=>-G*a[1][k]+my*a[2][k]),a[2])
}
// The farthest any corner of the picture moves, in pixels.
export function shift(m){let d=0;for(const [x,y] of [[0,0],[WIDE,0],[0,HIGH],[WIDE,HIGH]]){const z=m[6]*x+m[7]*y+m[8];if(z<.05)return 1e9;d=Math.max(d,Math.hypot((m[0]*x+m[1]*y+m[2])/z-x,(m[3]*x+m[4]*y+m[5])/z-y))}return d}
// As piecepack.hpp, unpack(): lossless. null: not such a piece.
export function unpack(p,w,h){
  const out=new Uint8Array(w*h*3/2),end=p.length,z=new Uint8Array(64);if(end<1||p[0]>7)return null
  const ways=p[0];let q=1,base=0
  for(let k=0;k<3;k++){
    const a=k?w/2:w,n=k?w*h/4:w*h;let i=0
    for(;i+64<=n;i+=64){
      if(q>=end)return null;const tag=p[q++],bits=tag&15;if(tag&~30||bits>8||q+8*bits>end)return null
      if(!bits)z.fill(0);else if(bits===8)for(let e=0;e<64;e++)z[e]=p[q+e];else if(bits===2)for(let e=0;e<64;e++)z[e]=p[q+(e>>2)]>>2*(e&3)&3;else for(let e=0;e<64;e++)z[e]=p[q+(e>>1)]>>4*(e&1)&15
      if(bits===6)for(let e=0;e<64;e++)z[e]|=(p[q+32+(e>>2)]>>2*(e&3)&3)<<4
      q+=8*bits
      if(tag&16){if(q+8>end)return null;let e=q+8;for(let b=0;b<64;b++)if(p[q+(b>>3)]>>(b&7)&1){if(e>=end)return null;z[b]=p[e++]}q=e}
      for(let e=0;e<64;e++)out[base+i+e]=z[e]>>1^-(z[e]&1)
    }
    if(q+n-i>end)return null;for(;i<n;i++)out[base+i]=p[q++]
    const slope=ways>>k&1;for(let x=1;x<a;x++)out[base+x]+=out[base+x-1]
    for(let y=a;y<n;y+=a){if(slope)for(let x=1;x<a;x++)out[base+y+x]+=out[base+y+x-1];for(let x=0;x<a;x++)out[base+y+x]+=out[base+y+x-a]}
    base+=n
  }
  return q===end?out:null
}
const size=c=>[32*(c&63),8*(c>>6&255),32*((c>>14&3)+1),8*((c>>16&3)+1)]
export function pixels(f,i){                                                      // Y, U, V of a stored piece; packed ones are opened once
  const m=f.open_??=new Map();let v=m.get(i);if(v!==undefined)return v
  const s=f.b.subarray(f.at[i],f.at[i+1]),[,y,w,h]=size(f.code[i]),n=Math.min(h,HIGH-y),form=f.form[i]
  v=form===HALF&&s.length===w*n*3/2?s:form===(HALF|PACK)>>>0&&n===h?unpack(s,w,h):null;m.set(i,v);return v
}
// films: newest first, each with map and grid made. views: view number -> camera. base: today's filling, kept where nothing can be turned.
// Always from a piece as it was drawn (view not 0), however many pictures old: nothing is turned twice, nothing wears out.
// share.mjs builds a new grid after any append and on each slot rotation.
// Key on that snapshot, not the film slot. No view, camera, or pixel survives
// invalidation here. The view order is just the original descending order.
const turnsByGrid=new WeakMap()
function angles(f){
  let a=turnsByGrid.get(f.grid)
  if(a===undefined){
    const s=new Set()
    for(let i=0;i<f.n;i++)if(f.view[i])s.add(f.view[i])
    turnsByGrid.set(f.grid,a=[...s].sort((a,b)=>b-a).slice(0,4))
  }
  return a
}
export function turned(code,now,films,views,base){
  const [x0,y0,w,h0]=size(code),h=Math.min(h0,HIGH-y0),known=new Map(),out=new Uint8Array(w*h*3/2);let missed=0,moved=0
  const way=v=>{let m=known.get(v);if(m===undefined){const c=views.get(v);m=c?matrix(now,c):null;if(m&&shift(m)>1e8)m=null;known.set(v,m)}return m}
  const list=[];for(const f of films){for(const v of angles(f)){const m=way(v);if(m){list.push({f,v,m});moved=Math.max(moved,shift(m))}}}
  if(!list.length||moved<.5)return null
  const plain=base.form===HALF?base.data:base.form===(HALF|PACK)>>>0&&h===h0?unpack(base.data,w,h):null
  let last=-1,lastF=null,px=null,ax=0,ay=0,aw=0,an=0
  const take=(X,Y,d)=>{                                                    // d 1: Y, 2: U and V. Answer: the place in px, or -1
    for(let j=0;j<list.length;j++){
      const {f,v,m}=list[j]
      const z=m[6]*X+m[7]*Y+m[8];if(z<=1e-6)continue
      let a=(m[0]*X+m[1]*Y+m[2])/z,b=(m[3]*X+m[4]*Y+m[5])/z
      if(a<0||b<0||a>=WIDE||b>=HIGH)continue
      a|=0;b|=0;const i=f.grid[(b>>3)*CX+(a>>5)];if(i<0||f.view[i]!==v)continue
      if(i!==last||f!==lastF){px=pixels(f,i);last=i;lastF=f;const c=f.code[i];ax=32*(c&63);ay=8*(c>>6&255);aw=32*((c>>14&3)+1);an=Math.min(8*((c>>16&3)+1),HIGH-ay)}
      if(!px){last=-1;continue}
      return d===1?(b-ay)*aw+a-ax:aw*an+(b-ay>>1)*(aw>>1)+(a-ax>>1)
    }
    return -1}
  let o=0;for(let r=0;r<h;r++)for(let c=0;c<w;c++,o++){const k=take(x0+c+.5,y0+r+.5,1);if(k>=0)out[o]=px[k];else{missed++;out[o]=plain?plain[o]:0}}
  if(missed&&!plain)return null
  const n=w*h>>2;for(let r=0;r<h>>1;r++)for(let c=0;c<w>>1;c++,o++){const k=take(x0+2*c+1,y0+2*r+1,2);if(k>=0){out[o]=px[k];out[o+n]=px[k+(aw*an>>2)]}else{out[o]=plain?plain[o]:128;out[o+n]=plain?plain[o+n]:128}}
  return {data:Buffer.from(out.buffer),missed:missed/(w*h)}
}
// The old views a picture is turned from, newest first, in the form turnall.c takes: exactly the list of turned(). null: nothing to turn.
export function list(now,films,views){
  const known=new Map(),mats=[],meta=[];let moved=0
  films.forEach((f,k)=>{for(const v of angles(f)){let m=known.get(v);if(m===undefined){const c=views.get(v);m=c?matrix(now,c):null;if(m&&shift(m)>1e8)m=null;known.set(v,m)}if(m){mats.push(...m);meta.push(k,v);moved=Math.max(moved,shift(m))}}})
  return meta.length&&moved>=.5?{mats:Float64Array.from(mats),meta:Int32Array.from(meta)}:null
}
