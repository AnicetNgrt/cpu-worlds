/** A small copy/literal stream over a complete baseline JPEG.
 * Restart markers give 68 content-independent resync locations at 1080p.
 * Compare exact compressed bytes. Never refer to a lossy approximation,
 * an unacknowledged datagram or pixels from a different camera.
 */
const unit=128
function common(buf,prev,x,y,limit,reverse){
  if(limit<unit)return 0
  let low=0,high=Math.floor(limit/unit)
  function match(num){
    const len=num*unit
    return reverse?buf.compare(prev,y-len,y,x-len,x)===0:buf.compare(prev,y,y+len,x,x+len)===0
  }
  if(!match(1))return 0
  low=1
  while(low<high){
    const n=(low+high+1)>>1
    if(match(n))low=n
    else high=n-1
  }
  return low*unit
}
export function delta(now,last,deep=true){
  if(!last||last.bounds?.length!==now.bounds.length||now.bounds.length<2)return null
  const {bytes:a,bounds:hi}=now,{bytes:b,bounds:lo}=last
  const copy=[]
  let total=0
  function retain(x,y,len){
    if(!len)return
    total+=len
    const l=copy.length
    if(l&&copy[l-3]+copy[l-1]===x&&copy[l-2]+copy[l-1]===y)copy[l-1]+=len
    else copy.push(x,y,len)
  }
  for(let i=1;i<hi.length;i++){
    const x=hi[i-1],y=lo[i-1],w=hi[i]-x,h=lo[i]-y
    if(w===h&&!a.compare(b,y,lo[i],x,hi[i]))retain(x,y,w)
    else if(deep){
      const size=Math.min(w,h)
      const n=common(a,b,x,y,size,false)
      retain(x,y,n)
      const k=common(a,b,hi[i],lo[i],size-n,true)
      retain(hi[i]-k,lo[i]-k,k)
    }
  }
  if(total<Math.max(4096,a.length/24))return null
  const runs=[]
  let offset=0
  for(let i=0;i<copy.length;i+=3){
    const start=copy[i]
    if(offset<start)runs.push(a.subarray(offset,start))
    offset=start+copy[i+2]
  }
  if(offset<a.length)runs.push(a.subarray(offset))
  return {meta:{from:last.frame,n:a.length,copy},runs}
}
