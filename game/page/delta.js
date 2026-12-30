/* Transport reconstruction runs before decode or skipping. All ranges are
   bytes in the original JPEG, including exact quantizers and restart markers.
   An invalid reference never replaces the last complete decoded frame. */
;(() => {
  let prev=null,id=0
  const valid=(n,limit)=>Number.isSafeInteger(n)&&n>=0&&n<=limit
  const bad=()=>{prev=null;throw new Error('Invalid JPEG reference')}
  globalThis.periDecodeJPEG=(frame,payload)=>{
    let bytes=payload
    if(frame.delta){
      const {from,n,copy}=frame.delta
      if(!prev||from!==id||!valid(n,12000000)||!Array.isArray(copy)||copy.length%3||copy.length>1500)bad()
      bytes=new Uint8Array(n)
      let head=0,p=0
      for(let i=0;i<copy.length;i+=3){
        const dst=copy[i],src=copy[i+1],len=copy[i+2]
        if(!valid(len,n)||!valid(dst,n-len)||dst<head||!valid(src,prev.length-len))bad()
        const end=p+dst-head
        if(end>payload.length)bad()
        bytes.set(payload.subarray(p,end),head)
        bytes.set(prev.subarray(src,src+len),dst)
        p=end;head=dst+len
      }
      if(payload.length-p!==n-head)bad()
      bytes.set(payload.subarray(p),head)
    }
    prev=bytes
    id=frame.frame
    return bytes
  }
})()
