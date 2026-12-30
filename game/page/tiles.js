// Direct H.264 band delivery. Each worker owns a separate reference chain.
// Complete-camera presentation by default. Optional experimental advancement
// uses immutable coverage and per-edge evidence from each AVC producer.
(()=>{
'use strict';
const integer=Number.isSafeInteger;
const violations=new WeakMap();
const valid=(test,why)=>{
  if(test)return;
  const error=Error('Bands: '+why);
  violations.set(error,why.replaceAll(' ','-'));
  throw error;
};
// Compare the same world pixels carried on either side of a strip boundary.
// No camera images leave the page. A different mean level is not a shift.
function seamOffset(a,b,w,h){
  if(a.length!==w*h||b.length!==a.length||w<32||h<32)return null
  let sum=0,square=0
  // Only the inner half establishes a mismatch. Ignore noisy outer padding.
  const margin=(h>>2)*w, samples=a.length-margin*2
  for(let i=margin;i<a.length-margin;i++){
    const d=a[i]-b[i]
    sum+=d;square+=d*d
  }
  const zero=square/samples-(sum/samples)**2
  if(zero<25)return null
  const ceiling=1.6*Math.min(100,zero/5)+4
  let winner=null,first=Infinity,second=Infinity
  for(let dy=-16;dy<=16;dy++) nextShift:for(let dx=-16;dx<=16;dx++){
    const x0=Math.max(0,-dx),x1=Math.min(w,w-dx)
    const y0=Math.max(0,-dy),y1=Math.min(h,h-dy)
    const jump=dy*w+dx
    const cutoff=ceiling*Math.ceil((y1-y0)/2)*Math.ceil((x1-x0)/2)+1e-6
    let ax=0,bx=0,aa=0,bb=0,ab=0,n=0
    for(let y=y0;y<y1;y+=2){
      for(let x=x0+(y>>1&1);x<x1;x+=2){
        const k=y*w+x,p=a[k],q=b[k+jump]
        ax+=p;bx+=q;aa+=p*p;bb+=q*q;ab+=p*q;n++
      }
      // Centred squared error cannot fall as samples are added. Once
      // above the largest possible runner-up score, stop testing this shift.
      if((y===y0+2||y===y0+8||y===y0+16)&&aa+bb-2*ab-(ax-bx)**2/n>cutoff)continue nextShift
    }
    // Both sides must carry structure. A dark or indistinct part of the
    // picture can fit many offsets, especially near the guard's edge.
    if(n<256||aa-ax*ax/n<49*n||bb-bx*bx/n<49*n)continue
    const loss=Math.max(0,(aa+bb-2*ab-(ax-bx)**2/n)/n)
    if(loss<first){
      second=first;first=loss;winner={dx,dy}
    }else if(loss<second)second=loss
  }
  if(!winner||!(winner.dx||winner.dy)||first>100||first*5>=zero||
     second<first*1.6+4)return null
  // A low-contrast residual against a strong repeating pattern is ambiguous.
  const along=Math.abs(winner.dy)>Math.abs(winner.dx)?w:1
  let energy=0,probes=0
  for(let i=0;i<a.length-along;i++){
    if(along===1&&(i+1)%w===0)continue
    energy+=(a[i]-a[i+along])**2+(b[i]-b[i+along])**2;probes+=2
  }
  return zero*probes<.08*energy?null:winner
}

// WebKit 260459 ignores the source rectangle for VideoFrame. Keep the
// guard pixels outside the destination, including in the seam sampler.
const frameClip=/AppleWebKit\//.test(globalThis.navigator?.userAgent||'')&&
  !/(?:Chrome|Chromium|Edg|OPR)\//.test(globalThis.navigator.userAgent);
function drawCut(ctx,image,u,v,w,h,x,y,scale=1){
  if(!frameClip||!image.displayWidth){
    ctx.drawImage(image,u/scale,v/scale,w/scale,h/scale,x,y,w,h);
    return;
  }
  ctx.save();
  try{
    ctx.beginPath();ctx.rect(x,y,w,h);ctx.clip();
    ctx.drawImage(image,x-u,y-v,image.displayWidth*scale,image.displayHeight*scale);
  }finally{ctx.restore()}
}

// Keep at most one screen's narrow guard bands, never retain a VideoFrame.
// One readback per sampled picture. Images are never sent, logged or stored.
function seamGuard(checked,yieldBank){
  const width=2048,height=576
  let ctx,active,edges=[],left=0,top=0,remaining=2,disabled=false,retry=0
  let checks=0,hits=0,spent=0,next=0,expensive=false
  const unsampled=new WeakSet()
  let burst=performance.now()+3000
  const geometry=new Map()
  function release(pic){
    if(pic!==active)return
    active=null;edges=[];left=top=0;spent=0
  }
  function reset(){
    release(active)
    remaining=2;geometry.clear();next=0;burst=performance.now()+3000
    if(ctx?.canvas)ctx.canvas.width=0
    ctx=null
  }
  function unavailable(pic,error){
    unsampled.add(pic)
    if(error?.name==='SecurityError'||error?.name==='NotAllowedError')disabled=true
    else retry=performance.now()+3000
    reset()
  }
  function capture(pic,c,f){
    if(disabled||c.atlas||c.half||pic.members.length<2)return
    if(retry){
      if(performance.now()<retry){unsampled.add(pic);return}
      retry=0
    }
    const {x=0,y,w=pic.w,h,left:l=0,top:t=0,right:r=0,bottom:b=0}=c
    const previous=geometry.get(c.index)
    const shape=[x,y,w,h,l,t,r,b].join(',')
    if(previous!==shape){
      remaining=2
      geometry.set(c.index,shape)
    }
    if(unsampled.has(pic))return
    if(active&&active!==pic||w<16||h<16){unsampled.add(pic);return}
    const now=performance.now()
    if(!active&&expensive&&now<next){unsampled.add(pic);return}
    if(!active&&remaining<=1&&now>=burst&&now>=next&&now-next<1000&&yieldBank?.(pic)){
      unsampled.add(pic);return
    }
    if(!remaining&&(now>=next||(!expensive&&now<burst)))remaining=1
    if(!remaining){unsampled.add(pic);return}
    active=pic
    try{
      if(!ctx){
        const canvas=document.createElement('canvas')
        canvas.width=width;canvas.height=height
        ctx=canvas.getContext('2d',{alpha:false,willReadFrequently:true})
        if(!ctx?.getImageData)throw Error('no local readback')
      }
      // Rotate neither source nor picture. Transpose the two vertical
      // margins in this private scratch canvas so all bands pack in rows.
      const grab=(vertical,end,line,start,len,sx,sy)=>{
        if(len<96)return
        // Every margin gets room even on a full-height or full-width cut.
        const cap=Math.floor(width/Math.ceil(4*pic.members.length/(height/32)))
        if(len>cap){
          const skip=Math.floor((len-cap)/2)
          if(vertical)sy+=skip
          else sx+=skip
          start+=skip;len=cap
        }
        if(left+len>width){left=0;top+=32}
        if(top+32>height)return
        if(vertical)ctx.setTransform(0,1,1,0,left,top)
        else ctx.setTransform(1,0,0,1,left,top)
        const sw=vertical?32:len,sh=vertical?len:32
        drawCut(ctx,f,sx,sy,sw,sh,0,0)
        edges.push({vertical,end,line,start,len,at:top*width+left,strip:c.index})
        left+=len
      }
      if(l>=16)grab(true,false,x,y,h,l-16,t)
      if(r>=16)grab(true,true,x+w,y,h,l+w-16,t)
      if(t>=16)grab(false,false,y,x,w,l,t-16)
      if(b>=16)grab(false,true,y+h,x,w,l,t+h-16)
    }catch(error){
      // A device can deny readback while ordinary presentation still works.
      unavailable(pic,error)
    }finally{
      if(active===pic)spent+=performance.now()-now
    }
  }
  function compare(pic){
    if(pic!==active)return false
    try{
      remaining--
      if(pic.part||!edges.length)return false
      const rgba=ctx.getImageData(0,0,width,Math.min(height,top+32)).data
      let tested=false
      const a=new Uint8Array(96*32),b=new Uint8Array(96*32)
      function read(out,edge,offset,widthInPixels){
        for(let i=0,y=0;y<32;y++){
          let k=4*(edge.at+offset-edge.start+y*width)
          for(let x=0;x<widthInPixels;x++,k+=4)out[i++]=(77*rgba[k]+150*rgba[k+1]+29*rgba[k+2])>>8
        }
      }
      // One cut can have only one textured window on each of several
      // sides. Confirm those against a second neighbour of that same cut.
      const votes=new Map()
      function corroborated(edge,peer,x,y){
        const key=edge.strip+','+x+','+y
        if(votes.has(key))return votes.get(key)!==peer.strip
        votes.set(key,peer.strip)
        return false
      }
      for(const p of edges)if(p.end)for(const q of edges){
        if(q.end||p.vertical!==q.vertical||p.line!==q.line)continue
        const start=Math.max(p.start,q.start)
        const span=Math.min(p.start+p.len,q.start+q.len)-start
        if(span<96)continue
        if(!tested){checks++;tested=true;checked?.(pic.bank)}
        const matches=new Set()
        // A short edge can cast one vote. Leave the corner pixels out
        // so the perpendicular edge cannot count them a second time.
        const count=Math.min(10,Math.floor(span/96))
        const size=count===1?Math.min(96,span-32):96
        const first=size===96?a:a.subarray(0,size*32)
        const second=size===96?b:b.subarray(0,size*32)
        for(let j=0;j<count;j++){
          const x=start+Math.floor((span-size)*(count===1 ? .5 : j/(count-1)))
          read(first,p,x,size);read(second,q,x,size)
          const offset=seamOffset(first,second,size,32)
          if(!offset)continue
          const dx=p.vertical?offset.dy:offset.dx
          const dy=p.vertical?offset.dx:offset.dy
          if(corroborated(p,q,-dx,-dy)||corroborated(q,p,dx,dy))return true
          const key=offset.dx+','+offset.dy
          if(matches.has(key))return true
          matches.add(key)
        }
      }
      return false
    }catch(error){
      unavailable(pic,error);return false
    }finally{
      release(pic)
    }
  }
  function displaced(pic){
    if(pic!==active)return false
    const before=performance.now(),used=spent
    const result=compare(pic)
    if(result)hits++
    const now=performance.now()
    if(used+now-before>8)expensive=true
    next=now+(expensive?3000:1000)
    return result
  }
  function counts(){return {checks,hits}}
  function arm(){remaining=2}
  return {capture,displaced,release,reset,arm,counts}
}
const MAX_CAMERAS=8,MAX_WAITING=16;
const canvas=(w,h)=>{
  const c=document.createElement('canvas');
  c.width=w;c.height=h;
  return c;
};
// Same single-picture resolve for devices without accelerated WebGL.
// One import-free SIMD module, built from lab/atlas-lod/resolve.c.
function scalarResolve(){
  const data=Uint8Array.from(atob('AGFzbQEAAAABCQFgBX9/f39/AAMCAQAFBQEBAYAQBxQCB3NwYXRpYWwAAAZtZW1vcnkCAAqCHwH/HgUFfwV7D38Dew9/QQAhBQJAIAQgA2wiBkEQSA0AQQAhB0EAIQgDQCAAIAdqIgn9AAAAIQogCUEQav0AAAAhCyAJQSBq/QAAACEMIAEgB2oiBUEwaiAJQTBq/QAAACIN/QsAACAFQSBqIAz9CwAAIAVBEGogC/0LAAAgBSAK/QsAACACIAhqIAogC/0NAQUJDREVGR0AAAAAAAAAACAMIA39DQEFCQ0RFRkdAAAAAAAAAAD9DQABAgMEBQYHEBESExQVFhciDiAKIAv9DQAECAwQFBgcAAAAAAAAAAAgDCAN/Q0ABAgMEBQYHAAAAAAAAAAA/Q0AAQIDBAUGBxAREhMUFRYXIA4gCiAL/Q0CBgoOEhYaHgAAAAAAAAAAIAwgDf0NAgYKDhIWGh4AAAAAAAAAAP0NAAECAwQFBgcQERITFBUWF/17/Xv9e/0LAAAgB0HAAGohByAIQSBqIQkgCEEQaiIFIQggCSAGTA0ACwsCQCAGIAVMDQACQCAGIAVrIg9BDEkNACACIAVqIgcgASAGQQJ0IghqIhBJIAEgBUECdCIJaiIRIAIgBmoiEklxDQAgByAAIAhqIghJIAAgCWoiCSASSXENACARIAhJIAkgEElxDQAgASAFQQJ0IglqIQggACAJaiEJIAUgDyAGQQNxIhJrIg9qIQUDQCAIIAn9AAIAIgr9CwIAIAcgCkEB/asB/Qz+AQAA/gEAAP4BAAD+AQAA/U4gCkEQ/a0B/Qz/AAAA/wAAAP8AAAD/AAAAIgv9Tv2uASAKQQj9rQEgC/1O/QwFAAAABQAAAAUAAAAFAAAA/bUB/a4B/QwEAAAABAAAAAQAAAAEAAAA/a4BQQP9rQEgCv0NAAQIDAAAAAAAAAAAAAAAAP1aAAAAIAhBEGohCCAHQQRqIQcgCUEQaiEJIA9BfGoiDw0ACyASRQ0BCyACIAVqIQggBiAFayEGIAAgBUECdCIJaiEHIAEgCWohCQNAIAggBygCACIFQQF0Qf4DcSAFQRB2Qf8BcWogBUEIdkH/AXFBBWxqQQRqQQN2OgAAIAkgBygCADYCACAHQQRqIQcgCEEBaiEIIAlBBGohCSAGQX9qIgYNAAsLAkAgA0EXSA0AIARBF0gNACAEQX1qIRNBASADayEUIANBf3MhFUEAIANrIRYgA0F+aiEXQQIhGANAIBggA2whGSAYQX9zIARqIRpBAiEbA0ACQCACIBsgGWoiHGoiHf0AAAAiCiAdQX9q/QAAACILIB39AAABIgz9eyAdIBZq/QAAACINIB0gA2r9AAAAIg79e/17Ih79eSAKIB79d/1xIAogCyAM/XkiHyANIA79eSIg/Xn9eSIeIAogCyAM/XciDCANIA79dyIN/Xf9dyIO/XEiC0ED/W39DAUFBQUFBQUFBQUFBQUFBQX9ef0sIAsgHkED/W39DBMTExMTExMTExMTExMTExP9ef0o/U4gHiAK/XEgCiAO/XH9dyALQQT9bf0MAgICAgICAgICAgICAgICAv15/Sr9TiAfIAz9cSAgIA39cf15IAsgC0EC/W39cf0sIAv9DFpaWlpaWlpaWlpaWlpaWlr9KP1Q/U79ZEF/IBcgG2siB0EQIAdBEEgbdEF/c3EiEEUNAANAIB0gEGgiIWoiCC0AACIHIAhBf2otAAAiBiAILQABIg8gBiAPShsiEiAIIBZqLQAAIgkgCCADaiIRLQAAIgUgCSAFShsiIiASICJKGyISIAcgEkobIAcgBiAPIAYgD0gbIhIgCSAFIAkgBUgbIiIgEiAiSBsiEiAHIBJIG2siEkEGbSEjIAggFGotAAAhIiAIIBVqLQAAISQgEUEBai0AACElIBFBf2otAAAhEQJAAkAgBSAJaiImIAdBAnQiJ2sgDyAGaiIoaiIpIClBH3UiKXMgKWtBCmwgEkEkbEwNACAiICRqQQAgJ2tqIBFqICVqIikgKUEfdSIpcyApa0ECdCASSA0BCyAjwSEnICEgHGohKiAJIAVrIikgKUEfdSIpcyApayEjAkACQAJAAkACQAJAIAYgD2siKSApQR91IilzIClrIitBBWwiLCASQQJ0IilIIi0NACAjICdKDQAgByAJayIuIC5BH3UiLnMgLmsiLiAHIAVrIi8gL0EfdSIvcyAvayIvIC4gL0obQQVsIClIDQAgJCARayIuIC5BH3UiLnMgLmsiLiAiICVrIi8gL0EfdSIvcyAvayIvIC4gL0obQQJ0IBJBA2xKDQELICNBBWwgKUgNAyArICdKDQIgByAGayIjICNBH3UiI3MgI2siIyAHIA9rIisgK0EfdSIrcyArayIrICMgK0obQQVsIClIDQIgJCAiayIjICNBH3UiI3MgI2siIyARICVrIisgK0EfdSIrcyArayIrICMgK0obQQJ0IBJBA2xMDQIgLCApTg0AIBYgAyAJIAdrIgkgCUEfdSIJcyAJayAFIAdrIgkgCUEfdSIJcyAJa0sbIRJBASEPDAELQX9BASAGIAdrIgkgCUEfdSIJcyAJayAPIAdrIgkgCUEfdSIJcyAJa0sbIRIgAyEPCyAAICpBAnRqIiIoAgAhBSAAICogD2tBAnRqKAIAIQlBzwAhBiAIIBIgD2tqLQAAIAdrIhEgEUEfdSIRcyARayIRIAggEmogD2otAAAgB2siByAHQR91IgdzIAdrIgdLDQIgIiAPQQJ0aigCACEIAkAgESAHTw0AIAghCQwDCyAIQYD+A3EgCUGA/gNxIgdrQQd0IAdBCHRqQYCAAmpBCHZBgP4DcSAIQf+B/AdxIAlB/4H8B3EiB2tBB3QgB0EIdGpBgIGABGpBCHZB/4H8B3FyQYCAgHhyIQkMAgsgLQ0AAkAgCEF/QQEgBiAHayIpIClBH3UiKXMgKWsgDyAHayIpIClBH3UiKXMgKWtLGyIpQQF0ai0AACAHayIjICNBH3UiI3MgI2sgJ0wNACAIIBYgAyAJIAdrIikgKUEfdSIpcyApayAFIAdrIikgKUEfdSIpcyApa0sbIilBAXRqLQAAIAdrIiMgI0EfdSIjcyAjayAnSg0BCyAAICpBAnRqIgcgKUECdGooAgAhCSAHKAIAIQVBzwAhBgwBCyAJIAYgESAkaiAGQQF0ayIpIClBH3UiKXMgKWsgJiAHQQF0IilrIiMgI0EfdSIjcyAja0EBdGogJSAiaiAPQQF0ayIjICNBH3UiI3MgI2tqICIgJGogCUEBdGsiIiAiQR91IiJzICJrICggKWsiIiAiQR91IiJzICJrQQF0aiAlIBFqIAVBAXRrIhEgEUEfdSIRcyARa2pLIhEbIgkgBSAPIBEbIgUgCSAHayIJIAlBH3UiCXMgCWsgBSAHayIJIAlBH3UiCXMgCWtLIgYbIg8gB2siCSAJQR91IglzIAlrIgVBA2wiJyASSA0BICEgG2ohJEECISICQAJAIAhBASADIBEbIiFrIgktAAAgDyAHaiIpayAJQQAgA0EBIBEbIiVrICUgBhsiJWotAABqIgkgCUEfdSIGcyAGayAFQQF2IiNLDQBBACEGICQgGCARGyImQQJJDQFBBCEiIAggIUEBdGsiCS0AACApayAJICVqLQAAaiIJIAlBH3UiKHMgKGsgI0sNACAmQQJGDQFBBiEiIAggIUF9bGoiCS0AACApayAJICVqLQAAaiIJIAlBH3UiKHMgKGsgI0sNACAmQQRJDQFBCCEiIAggIUECdGsiCS0AACApayAJICVqLQAAaiIJIAlBH3UiKHMgKGsgI0sNACAmQQRGDQFBCiEiIAggIUF7bGoiCS0AACApayAJICVqLQAAaiIJIAlBH3UiKHMgKGsgI0sNACAmQQZJDQFBDCEiIAggIUF6bGoiCS0AACApayAJICVqLQAAaiIJIAlBH3UiKHMgKGsgI0sNACAmQQhJDQFBECEiIAggIUEDdGsiCS0AACApayAJICVqLQAAaiIJIAlBH3UiKHMgKGsgI0sNACAmQQpJDQFBFCEiIAggIUF2bGoiCS0AACApayAJICVqLQAAaiIJIAlBH3UiJnMgJmsgI00NAQtBASAiayAiQX9qIAlBAEgbIQYLQQAhCQJAICRBf3MgA2ogGiARGyIkQQFIDQBBAiEiAkAgCCAhaiIRLQAAIClrIBEgJWotAABqIhEgEUEfdSImcyAmayAjSw0AICRBAUYNAUEEISIgCCAhQQF0aiIRLQAAIClrIBEgJWotAABqIhEgEUEfdSImcyAmayAjSw0AICRBA0kNAUEGISIgCCAhQQNsaiIRLQAAIClrIBEgJWotAABqIhEgEUEfdSImcyAmayAjSw0AICRBA0YNAUEIISIgCCAhQQJ0aiIRLQAAIClrIBEgJWotAABqIhEgEUEfdSImcyAmayAjSw0AICRBBUkNAUEKISIgCCAhQQVsaiIRLQAAIClrIBEgJWotAABqIhEgEUEfdSImcyAmayAjSw0AICRBBUYNAUEMISIgCCAhQQZsaiIRLQAAIClrIBEgJWotAABqIhEgEUEfdSImcyAmayAjSw0AICRBCEgNAUEQISIgCCAhQQN0aiIRLQAAIClrIBEgJWotAABqIhEgEUEfdSImcyAmayAjSw0AICRBCkgNAUEUISIgCCAhQQpsaiIILQAAIClrIAggJWotAABqIhEgEUEfdSIIcyAIayAjTQ0BC0EBICJrICJBf2ogEUEASBshCQsgCSAGckUNASAJIAZsIiJBAEoNAQJA/QwdAAAAHQAAAB0AAAAdAAAAIAb9ESAJ/RwBIgr9oAEgCv0MAAAAAAAAAAAAAAAAAAAAAP03/VIiCv0bACIIIAr9GwEiEUYNACAGIAkgCCARSRsgByAPa2xBAEoNAgsCQAJAIBEgCGoiByAIIBEgCCARSBsiCEEBdEYNAEGAASAIQQh0IAduayEHDAELQcAAIAduIQcLIAcgB0HNAWxBCHUgIhshBwJAIAVBCmwgEkEJbE4NACAHICcgEmsiCEEAIAhBAEobbCASQQF0bSEHCyAHQQJIDQEgACAqQQJ0aiIIICVBAnRqKAIAIQkgB0H1ACAHQfUASBshBiAIKAIAIQULIAEgKkECdGogCUGA/gNxIAVBgP4DcSIHayAGbCAHQQh0akGAgAJqQQh2QYD+A3EgCUH/gfwHcSAFQf+B/AdxIgdrIAZsIAdBCHRqQYCBgARqQQh2Qf+B/AdxckGAgIB4cjYCAAsgEEF/aiAQcSIQDQALCyAbQRBqIhsgF0gNAAsgGCATRyEHIBhBAWohGCAHDQALCws='),c=>c.charCodeAt(0));
  const mod=new WebAssembly.Module(data);
  const {spatial,memory}=new WebAssembly.Instance(mod).exports;
  let W=0,H=0,ctx=null,layer=null,snapshot=null,input=null;
  return (output,w,h,images,cuts)=>{
    const count=w*h;
    if(!Number.isSafeInteger(count)||w<1||h<1||count>9437184)throw Error('spatial size');
    if(W!==w||H!==h||layer!==output){
      output.width=w;output.height=h;
      const used=9*count+64;
      if(memory.buffer.byteLength<used)memory.grow(Math.ceil((used-memory.buffer.byteLength)/65536));
      const rgb=4*count;
      input=new Uint8ClampedArray(memory.buffer,32,rgb);
      snapshot=new ImageData(new Uint8ClampedArray(memory.buffer,32+rgb,rgb),w,h);
      ctx=output.getContext('2d',{alpha:false,willReadFrequently:true});
      W=w;H=h;layer=output;
    }
    for(let i=0;i<images.length;i++)ctx.drawImage(images[i],cuts[i].x||0,cuts[i].y||0);
    input.set(ctx.getImageData(0,0,w,h).data);
    const dst=32+count*4;
    spatial(32,dst,dst+count*4,w,h);
    ctx.putImageData(snapshot,0,0);
  };
}
// A slow software GL implementation can still grant WebGL 2. Probe
// completion on actual frames in the worker without calling finish()
// or downloading rendered pixels. Switch once if it misses the budget.
function hardwareResolve(){
  const output=new OffscreenCanvas(2,2);
  const g=output.getContext('webgl2',{alpha:false,failIfMajorPerformanceCaveat:true,antialias:false,
    stencil:false,depth:false,preserveDrawingBuffer:false,premultipliedAlpha:false});
  if(!g)return null;
  const VERTEX=`#version 300 es
void main(){
    gl_Position=vec4(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.,0.,1.);
}`;
  const FRAGMENT=`#version 300 es
precision highp float;
precision highp int;
uniform highp sampler2D frame;
out vec4 outPixel;
vec2 texel;
ivec2 limits;
vec3 exactAt(ivec2 x){return texelFetch(frame,clamp(x,ivec2(0),limits),0).rgb;}
float lum(vec3 c){return dot(c,vec3(.23,.66,.11));}
vec3 readp(vec2 p){return textureLod(frame,p,0.).rgb;}
float yAt(vec2 p){return lum(readp(p));}
// Walk the boundary between two rows (or two columns). A corner
// terminates the run when the two sides meet. Signed distance encodes
// which side fills the next cell. The first six probes resolve short
// diagonals exactly, the others bound the tails of shallow slopes.
vec2 endPoint(vec2 edge,vec2 along,float band,float mid){
    float d=1.;
    for(int k=0;k<9;k++){
        float err=yAt(edge+along*d)-mid;
        if(abs(err)>=band)return vec2(d-.5,err);
        d+=k<5?1.:(k==5?2.:(k==6?3.:5.));
    }
    return vec2(20.,0.);
}
void main(){
    texel=1./vec2(textureSize(frame,0));
    vec2 p=vec2(gl_FragCoord.x*texel.x,1.-gl_FragCoord.y*texel.y);
    vec2 x=vec2(texel.x,0.),y=vec2(0.,texel.y);
    limits=textureSize(frame,0)-ivec2(1);
    ivec2 ij=ivec2(int(gl_FragCoord.x),limits.y-int(gl_FragCoord.y));
    const ivec2 east=ivec2(1,0),south=ivec2(0,1);
    vec3 rgb=exactAt(ij),cw=exactAt(ij-east),ce=exactAt(ij+east),cn=exactAt(ij-south),cs=exactAt(ij+south);
    outPixel=vec4(rgb,1.);
    float c=lum(rgb),w=lum(cw),e=lum(ce),n=lum(cn),s=lum(cs);
    float hi=max(c,max(max(w,e),max(n,s)));
    float lo=min(c,min(min(w,e),min(n,s)));
    float contrast=hi-lo;
    if(contrast<max(.044,hi*.104))return;
    // Ignore both sides of an already filtered contour, and keep
    // grass or masonry whose local oscillation lacks a dominant edge.
    float split=max(abs(w-e),abs(n-s));
    float extremum=min(hi-c,c-lo);
    float departure=abs(c-.25*(w+e+n+s));
    if(extremum>.16*contrast || departure<.082*contrast)return;
    if(split<.60*contrast && contrast<.32)return;
    float nw=lum(exactAt(ij-east-south)),ne=lum(exactAt(ij+east-south)),sw=lum(exactAt(ij-east+south)),se=lum(exactAt(ij+east+south));
    // Repeating alternating cells are texture. A spatial resolve cannot
    // disambiguate a checkerboard from a silhouette by contrast alone.
    float sides=abs(w+e+n+s-4.*c);
    float diagonal=abs(nw+ne+sw+se-4.*c);
    if(sides>3.64*contrast&&diagonal<.28*contrast)return;
    // A one-sample rail sliding between rows leaves a pair of opposed
    // corners. Resolve the rail and its adjacent sample with the same
    // overlap weight. This avoids shortening fragments of bright rails.
    float limit=.17*contrast;
    bool stepX=abs(w-e)>.79*contrast,stepY=abs(n-s)>.79*contrast;
    bool fineX=abs(n-s)<limit&&max(abs(c-n),abs(c-s))>.81*contrast;
    bool fineY=abs(w-e)<limit&&max(abs(c-w),abs(c-e))>.81*contrast;
    if((stepX&&fineX)||(stepY&&fineY)){
        bool diagonal=stepX?
            (abs(nw-sw)>.77*contrast||abs(ne-se)>.77*contrast):
            (abs(nw-ne)>.77*contrast||abs(sw-se)>.77*contrast);
        if(diagonal){
            // Look across the break. Blend on the side the rail leaves exposed.
            bool negSide=stepX?abs(w-c)>abs(e-c):abs(n-c)>abs(s-c);
            vec2 ends=stepX?(negSide?vec2(nw,sw):vec2(ne,se)):
                            (negSide?vec2(nw,ne):vec2(sw,se));
            vec2 d=abs(ends-c);
            vec3 a=stepX?cn:cw,b=stepX?cs:ce;
            vec3 exposed=d.x>d.y?a:d.x<d.y?b:.5*(a+b);
            outPixel=vec4(mix(rgb,exposed,.31),1.);
            return;
        }
    }
    if(stepX&&stepY){
        vec2 throughX=(abs(w-c)>abs(e-c)?-x:x);
        vec2 throughY=(abs(n-c)>abs(s-c)?-y:y);
        float otherX=yAt(p+2.*throughX),otherY=yAt(p+2.*throughY);
        if(abs(otherX-c)<limit||abs(otherY-c)<limit){
            outPixel=vec4(mix(rgb,readp(p+(abs(otherX-c)<limit?throughX:throughY)),.31),1.);
            return;
        }
    }
    float horiz=2.*abs(n+s-2.*c)+abs(nw+sw-2.*w)+abs(ne+se-2.*e);
    float vert=2.*abs(w+e-2.*c)+abs(nw+ne-2.*n)+abs(sw+se-2.*s);
    bool horizontal=horiz>vert;
    vec2 tangent=horizontal?x:y;
    vec2 normal=horizontal?y:x;
    float a=horizontal?n:w,b=horizontal?s:e;
    bool neg=abs(a-c)>abs(b-c);
    float nearSide=neg?a:b;
    vec2 over=neg?-normal:normal;
    float stepSize=abs(nearSide-c);
    if(stepSize<.28*contrast)return;
    float strength=smoothstep(.30,.91,stepSize/contrast);
    float mid=.5*(nearSide+c);
    vec2 row=p+.5*over;
    vec2 u=endPoint(row,-tangent,.27*stepSize,mid);
    vec2 v=endPoint(row,tangent,.27*stepSize,mid);
    vec2 end1=u.x<v.x?u:v;
    float span=u.x+v.x;
    float pixelHalf=.5/span;
    float intercept=.5-end1.x/span;
    float area=intercept>=pixelHalf?intercept:.5*span*(intercept+pixelHalf)*(intercept+pixelHalf);
    // A genuine slope has opposite turns at its ends. Equal turns
    // are corners. Preserve isolated corners and exact axis edges.
    float slope=u.y*v.y<0.?1.:(u.y*v.y==0.? .82:.0);
    if(end1.y*(c-mid)>0.&&u.x!=v.x)area=0.;
    if(u.y==0.&&v.y==0.)area=0.;
    float blend=area*strength*slope;
    // Keep fine foliage and lettering. A one-pixel wire changes sides
    // twice. Give its neighbours a matching share of the filament.
    float twin=smoothstep(.56,.94,min(abs(a-c),abs(b-c))/contrast);
    float across=horizontal?abs(e-w):abs(n-s);
    float peaks=abs((w+e+n+s)*.25-c)/contrast;
    float lonely=smoothstep(.48,.91,peaks);
    // A continuous filament leaves at least two supporting pixels in
    // its local footprint. Estimate how much of that filament crossed
    // the boundary on the other side. The two sides share its light.
    float line=smoothstep(.36,.86,across/contrast);
    float grain=max(.085*lonely,.06*twin*line);
    float continuity=1.-smoothstep(.2,.6,abs(a-b)/contrast);
    float silhouette=continuity*twin*line;
    blend=max(blend,.035*silhouette);
    vec3 pair=horizontal?(neg?cn:cs):(neg?cw:ce);
    vec3 average=.25*(cn+cs+cw+ce);
    // Integrate in a display-referred response. Softening the transfer
    // near black protects the silhouette of a wire against the sky.
    vec3 dst=mix(pair,average,grain/max(.00001,grain+blend));
    float t=min(.46,max(grain,blend));
    vec3 delta=dst-rgb;
    vec3 fill=rgb+t*delta;
    vec3 power=sqrt(max(vec3(0.),mix(rgb*rgb,dst*dst,t)));
    float guard=smoothstep(.12,.42,contrast);
    float regular=smoothstep(.52,.92,split/contrast);
    float confidence=mix(.41+.59*regular,1.,guard);
    outPixel=vec4(mix(rgb,mix(fill,power,.26),confidence),1.);
}`;
  const prog=g.createProgram();
  const attach=(type,source)=>{
    const shader=g.createShader(type);
    g.shaderSource(shader,source);
    g.compileShader(shader);
    g.attachShader(prog,shader);
    g.deleteShader(shader);
  };
  attach(g.VERTEX_SHADER,VERTEX);
  attach(g.FRAGMENT_SHADER,FRAGMENT);
  g.linkProgram(prog);
  if(!g.getProgramParameter(prog,g.LINK_STATUS))throw Error('spatial program');
  g.useProgram(prog);
  g.uniform1i(g.getUniformLocation(prog,'frame'),0);
  g.bindTexture(g.TEXTURE_2D,g.createTexture());
  g.texParameteri(g.TEXTURE_2D,g.TEXTURE_WRAP_S,g.CLAMP_TO_EDGE);
  g.texParameteri(g.TEXTURE_2D,g.TEXTURE_WRAP_T,g.CLAMP_TO_EDGE);
  g.texParameteri(g.TEXTURE_2D,g.TEXTURE_MIN_FILTER,g.LINEAR);
  g.texParameteri(g.TEXTURE_2D,g.TEXTURE_MAG_FILTER,g.LINEAR);
  g.pixelStorei(g.UNPACK_COLORSPACE_CONVERSION_WEBGL,g.NONE);
  g.disable(g.BLEND);g.disable(g.DITHER);

  let w0=0,h0=0,probes=0,slow=0;
  function draw(w,h,images,cuts){
    if(w!==w0||h!==h0){
      output.width=w;output.height=h;
      g.viewport(0,0,w,h);
      if(g.drawingBufferWidth!==w||g.drawingBufferHeight!==h)throw Error('spatial bounds');
      g.texImage2D(g.TEXTURE_2D,0,g.RGBA8,w,h,0,g.RGBA,g.UNSIGNED_BYTE,null);
      w0=w;h0=h;
    }
    for(let i=0;i<images.length;i++)
      g.texSubImage2D(g.TEXTURE_2D,0,cuts[i].x,cuts[i].y,g.RGBA,g.UNSIGNED_BYTE,images[i]);
    g.drawArrays(g.TRIANGLES,0,3);
    if(g.isContextLost()||g.getError()!==g.NO_ERROR)throw Error('spatial draw');
    if(w*h>=350000&&probes++<8){
      const sync=g.fenceSync(g.SYNC_GPU_COMMANDS_COMPLETE,0);
      if(sync){
        g.flush();
        setTimeout(()=>{
          if(g.isContextLost())return;
          if(g.clientWaitSync(sync,0,0)===g.TIMEOUT_EXPIRED)slow++;
          g.deleteSync(sync);
        },16);
      }
    }
    return output.transferToImageBitmap();
  }
  return {draw,usable:()=>slow<2&&!g.isContextLost()};
}
// Resolve a snapshot once. Start up, transfer pixels and filter off the
// display thread. No frames are retained for blending or reprojection.
// The bundled page and the copy of this script run under the gateway's
// original script policy. This integer filter needs only ordinary JS.
function portableResolve(){
  let w0=0,h0=0,ctx,y8,result,dest;
  const abs=Math.abs,max=Math.max,min=Math.min;
  function mix(a,b,t){
    const rb=0xff00ff,ag=0xff00;
    let x=a&rb,y=b&rb;
    const c=((x*256+(y-x)*t+0x800080)>>>8)&rb;
    x=a&ag;y=b&ag;
    return 0xff000000|c|(((x*256+(y-x)*t+0x8000)>>>8)&ag);
  }
  function extent(p,k,step,normal,mid,band,available){
    for(let i=0,d=1;i<8&&d<=available;d+=i++<5?1:2){
      const j=k+d*step,v=p[j]+p[j+normal]-mid;
      if(abs(v)>band)return v<0?1-d*2:d*2-1;
    }
    return 0;
  }
  function cover(p,pixels,out,k,w,h,x,y,c,l,r,n,s,spread){
    const u=p[k-w-1],v=p[k-w+1],a=p[k+w-1],b=p[k+w+1];
    const limit=spread/6|0;
    if(abs(l+r+n+s-4*c)*10>36*spread&&abs(u+v+a+b-4*c)*4<spread)return;
    const xedge=abs(l-r)*5>=4*spread,yedge=abs(n-s)*5>=4*spread;
    if((xedge&&abs(n-s)<=limit&&max(abs(c-n),abs(c-s))*5>=4*spread&&max(abs(u-a),abs(v-b))*4>3*spread)||
       (yedge&&abs(l-r)<=limit&&max(abs(c-l),abs(c-r))*5>=4*spread&&max(abs(u-v),abs(a-b))*4>3*spread)){
      const step=xedge?w:1;
      const off=xedge?(abs(l-c)>abs(r-c)?-1:1):(abs(n-c)>abs(s-c)?-w:w);
      const da=abs(p[k+off-step]-c),db=abs(p[k+off+step]-c);
      const first=pixels[k-step],last=pixels[k+step];
      out[k]=mix(pixels[k],da>db?first:da<db?last:mix(first,last,128),79);
      return;
    }
    if(xedge&&yedge){
      const dx=abs(l-c)>abs(r-c)?-1:1,dy=abs(n-c)>abs(s-c)?-w:w;
      if(abs(p[k+2*dx]-c)<=limit||abs(p[k+2*dy]-c)<=limit){
        out[k]=mix(pixels[k],pixels[k+(abs(p[k+2*dx]-c)<=limit?dx:dy)],79);return;
      }
    }
    const row=2*abs(n+s-2*c)+abs(u+a-2*l)+abs(v+b-2*r)>
              2*abs(l+r-2*c)+abs(u+v-2*n)+abs(a+b-2*s);
    const lo=row?n:l,hi=row?s:r,neg=abs(lo-c)>abs(hi-c);
    const near=neg?lo:hi,power=abs(near-c);
    if(power*3<spread)return;
    const z=(neg?-1:1)*(row?w:1),j=row?1:w;
    const m=extent(p,k,-j,z,near+c,power>>1,row?x:y);
    const t=extent(p,k,j,z,near+c,power>>1,row?w-x-1:h-y-1);
    if(!(m|t)||m*t>0)return;
    const i=m?abs(m):29,f=t?abs(t):29;
    const shorter=min(i,f),span=i+f;
    if(i!==f&&(i<f?m:t)*(c-near)>0)return;
    let weight=span===shorter*2?(64/span)|0:128-((256*shorter/span)|0);
    if(!m||!t)weight=weight*205>>8;
    if(power*10<9*spread)weight=weight*max(0,3*power-spread)/(2*spread)|0;
    if(weight>1)out[k]=mix(pixels[k],pixels[k+z],min(117,weight));
  }
  return (output,w,h,images,cuts)=>{
    if(!ctx||w!==w0||h!==h0){
      output.width=w;output.height=h;
      ctx=output.getContext('2d',{alpha:false,willReadFrequently:true});
      y8=new Uint8Array(w*h);
      result=new ImageData(w,h);
      dest=new Uint32Array(result.data.buffer);
      w0=w;h0=h;
    }
    for(let i=0;i<images.length;i++)ctx.drawImage(images[i],cuts[i].x,cuts[i].y);
    if(w<23||h<23)return;
    const p=y8,rgba=ctx.getImageData(0,0,w,h),src=new Uint32Array(rgba.data.buffer);
    dest.set(src);
    const length=w*h,last=length&~15;
    for(let i=0;i<length;i++){
      const v=src[i],g=v>>8&255,r=v&255,b=v>>16&255;
      p[i]=i<last?(g+((r+((g+b+1)>>1)+1)>>1)+1)>>1:(2*r+5*g+b+4)>>3;
    }
    for(let y=2;y<h-2;y++){
      let k=y*w+2;
      for(let x=2;x<w-2;x++,k++){
        const c=p[k],l=p[k-1],r=p[k+1],n=p[k-w],s=p[k+w];
        const high=max(c,l,r,n,s),low=min(c,l,r,n,s),d=high-low;
        if(d<=max(19,high>>3)||min(high-c,c-low)>max(2,d>>4))continue;
        if(d<=90&&max(abs(l-r),abs(n-s))<d-(d>>2))continue;
        if(abs(c-(((l+r+1>>1)+(n+s+1>>1)+1)>>1))<max(5,d>>3))continue;
        cover(p,src,dest,k,w,h,x,y,c,l,r,n,s,d);
      }
    }
    ctx.putImageData(result,0,0);
  };
}
function workerResolve(){
  let gpu,filter,output,blocked=0,backend;
  self.onmessage=({data:{w,h,images,cuts,serial,bundled}})=>{
    try{
      let bitmap;
      if(gpu===undefined){
        try{gpu=hardwareResolve()}catch{gpu=null}
      }
      const start=performance.now();
      if(blocked<2&&gpu?.usable()){
        try{bitmap=gpu.draw(w,h,images,cuts)}catch{gpu=null}
      }
      if(!bitmap){
        gpu=null;
        if(!filter){
          if(!bundled){
            try{filter=scalarResolve();backend='simd'}catch{}
          }
          if(!filter){filter=portableResolve();backend='js'}
        }
        output??=new OffscreenCanvas(w,h);
        filter(output,w,h,images,cuts);
        bitmap=output.transferToImageBitmap();
      }
      const ms=performance.now()-start;
      // A software compositor may block in transferToImageBitmap.
      // Its fence is then ready by the time the timer can run. Count
      // consecutive synchronous delays as well as late GPU fences.
      if(gpu)blocked=ms>16?blocked+1:0;
      self.postMessage({serial,bitmap,ms,backend:gpu?'gl':backend},[bitmap]);
    }finally{
      for(const image of images)image.close();
    }
  };
}
if(typeof document==='undefined'){
  workerResolve();
  return;
}
// The production page embeds this source with a script hash. Its
// worker is served separately by the same origin at the same path.
const bundled=!document.currentScript?.src;
const spatialScript=document.currentScript?.src||new URL("tiles.js",document.baseURI).href;
function combineFront(finish,fail){
  if(typeof Worker==='undefined'||typeof OffscreenCanvas==='undefined'||
     typeof createImageBitmap==='undefined')throw Error('spatial support');
  let serial=0,busy=null,waiting=null,closed=false;
  const thread=new Worker(spatialScript,{name:'spatial-aa'});
  function stop(){
    if(closed)return;
    closed=true;
    thread.terminate();
    waiting=busy=null;
  }
  function abort(){
    if(closed)return;
    stop();
    fail();
  }
  async function pump(){
    if(closed||busy||!waiting)return;
    const job=busy=waiting;waiting=null;
    const {w,h,images,cuts,serial}=job;
    const snapshots=[];
    let sent=false;
    try{
      await Promise.all(images.map(async(image,i)=>{
        try{snapshots[i]=await createImageBitmap(image)}catch{snapshots[i]=null}
      }));
      if(closed||job.discard)return;
      if(snapshots.includes(null))throw Error('spatial snapshot');
      const positions=cuts.map(({x=0,y=0})=>({x,y}));
      thread.postMessage({w,h,cuts:positions,images:snapshots,serial,bundled},snapshots);
      sent=true;
    }catch{abort()}finally{
      if(!sent){
        for(const bitmap of snapshots)bitmap?.close();
        busy=null;
        pump();
      }
    }
  }
  thread.onmessage=({data:{serial,bitmap,ms,backend}})=>{
    const task=busy;
    busy=null;
    try{
      if(!closed&&task&&!task.discard&&task.serial===serial)finish(task,bitmap,ms,backend);
    }catch{abort()}finally{bitmap.close()}
    pump();
  };
  thread.onmessageerror=thread.onerror=abort;
  function clear(){
    waiting=null;
    if(busy)busy.discard=true;
  }
  function submit(job){
    clear();
    waiting={...job,serial:++serial};
    pump();
  }
  return {submit,clear,stop};
}
// Only complete cameras are candidates. Keep the original display
// underneath until a result for this exact front is available.
function spatialAA(){
  let target=null,active=null,client=null,disabled=false;
  const stats={presented:0,skipped:0,failed:0,ms:0,backend:null};
  function clear(){
    client?.clear();
    active=null;
    target?.remove();
  }
  function release(){
    clear();
    client?.stop();
    client=target=null;
  }
  function stop(){
    release();
    disabled=true;
    stats.failed++;
  }
  function complete(w,h,images,cuts){
    if(!Number.isSafeInteger(w)||!Number.isSafeInteger(h)||w<1||h<1||w*h>9437184||
       !images.length||images.length!==cuts.length)return false;
    let area=0;
    for(let i=0;i<images.length;i++){
      const src=images[i],a=cuts[i];
      const {x=0,y=0,w:dx=w,h:dy}=a;
      if(![x,y,dx,dy].every(Number.isSafeInteger)||x<0||y<0||dx<1||dy<1||x+dx>w||y+dy>h||
         (src.videoWidth||src.width)!==dx||(src.videoHeight||src.height)!==dy)return false;
      for(let j=0;j<i;j++){
        const {x:u=0,y:v=0,w:b=w,h:c}=cuts[j];
        if(u<x+dx&&v<y+dy&&u+b>x&&v+c>y)return false;
      }
      area+=dx*dy;
    }
    return area===w*h;
  }
  function ready(job,bitmap,ms,backend){
    const {node,anchor,id,w,h,images}=job;
    const after=anchor||images[images.length-1];
    if(!after.parentElement||node&&after.parentElement!==node)return;
    if(bitmap.width!==w||bitmap.height!==h)throw Error('spatial output');
    if(target.width!==w)target.width=w;
    if(target.height!==h)target.height=h;
    const transfer=target.getContext('bitmaprenderer',{alpha:false});
    if(transfer)transfer.transferFromImageBitmap(bitmap);
    else target.getContext('2d',{alpha:false}).drawImage(bitmap,0,0);
    after.after(target);
    active={node,anchor,id,w,h};
    stats.workerMs=ms;stats.backend=backend;
    stats.presented++;
  }
  function resolve(w,h,images,cuts,node,anchor,id){
    clear();
    if(disabled)return;
    const start=performance.now();
    try{
      if(!complete(w,h,images,cuts)){stats.skipped++;return}
      if(!client){
        target=document.createElement('canvas');
        target.setAttribute('aria-hidden','true');
        target.style.cssText='position:absolute;inset:0;width:100%;height:100%;display:block;object-fit:cover;pointer-events:none';
        client=combineFront(ready,stop);
      }
      client.submit({w,h,images,cuts,node,anchor,id});
      stats.ms=performance.now()-start;
    }catch{stop()}
  }
  function present(surface,id){
    if(surface.part||surface.grid||surface.coherent===false){
      stats.skipped++;clear();return;
    }
    resolve(surface.w,surface.h,surface.canvases,surface.cuts,surface.node,null,id);
  }
  function copy(dest,w,h,node){
    if(!client||!active||!target?.parentElement||active.w!==w||active.h!==h||active.node!==node)return false;
    dest.drawImage(target,0,0,w,h);
    return true;
  }
  // A direct canvas belongs to this packet until the next complete
  // presentation. A media element, by contrast, advances independently
  // of the UI thread, so never cover it with a previous video sample.
  function whole(p,anchor){
    clear();
    if(anchor?.tagName!=='CANVAS'||!anchor.parentElement)return anchor;
    const {w,h}=p.frame;
    resolve(w,h,[anchor],[{x:0,y:0,w,h}],null,anchor,p.id);
    return anchor;
  }
  return {present,whole,copy,clear,release,stats:()=>({...stats})};
}

// Camera light is carried in prefix, user_data_unregistered H.264 SEI.
// The decoder and packet keep their original timestamps. No state is keyed by arrival order.
function cameraLight(){
  const UUID=[80,69,82,73,71,76,79,87,128,49,83,69,49,72,68,82];
  const MAX_CELLS=65535, MAX_PREFIX=786432, MAX_UNITS=48, MAX_BLOCKS=8;
  const packets=new WeakMap(), images=new WeakMap();
  const stats={lit:0,packets:0,invalid:0,errors:0,cells:0,frame:null,ms:0};
  const u16=(a,k)=>a[k]|a[k+1]<<8;
  const scale=Float64Array.from({length:97},(_,i)=>2**(i-72));
  const usable=(w,h)=>Number.isInteger(w)&&Number.isInteger(h)&&w>0&&h>0&&w<=4096&&h<=4096&&
    Math.ceil(w/8)*Math.ceil(h/8)<=MAX_CELLS;
  function block(a,w,h){
    if(a.length<16||a[0]!==71||a[1]!==76||a[2]!==87||a[3]!==49||a[15])return null;
    const x=u16(a,4),y=u16(a,6),width=u16(a,8),height=u16(a,10),count=u16(a,12);
    if(!width||!height||x+width>w||y+height>h)return null;
    const x0=x>>3,y0=y>>3,cols=((x+width+7)>>3)-x0,rows=((y+height+7)>>3)-y0;
    const n=cols*rows,mask=(n+7)>>3,sparse=2*count<mask,start=16+(sparse?count*2:mask);
    if(!count||count>n||n>MAX_CELLS||a[14]!==+sparse||a.length!==start+6*count)return null;
    const cells=new Uint16Array(count);
    if(sparse){
      let last=-1;
      for(let i=0;i<count;i++){
        const c=u16(a,16+2*i);
        if(c<=last||c>=n)return null;
        cells[i]=last=c;
      }
    }else{
      let i=0;
      for(let j=0;j<mask;j++){
        let bits=a[16+j];
        while(bits){
          const c=8*j+31-clz32(bits&-bits);
          if(c>=n||i>=count)return null;
          cells[i++]=c;
          bits&=bits-1;
        }
      }
      if(i!==count)return null;
    }
    for(let i=start;i<a.length;i+=6)
      if(a[i+3]<64||a[i+3]>160||(a[i]|a[i+1]|a[i+2])<128)return null;
    return {x,y,width,height,x0,y0,cols,cells,values:a.slice(start)};
  }
  // Returns the prefix offset and first byte after the start code. Never scan a slice.
  function prefix(a,at,limit){
    for(let i=at+2;i<limit;i++)if(a[i]===1&&a[i-1]===0&&a[i-2]===0)
      return [i>=at+3&&a[i-3]===0?i-3:i-2,i+1];
    return null;
  }
  function rbsp(src,lo,hi){
    const data=new Uint8Array(hi-lo);
    let used=0,zeros=0;
    for(let i=lo;i<hi;i++){
      const b=src[i];
      if(zeros===2){
        if(b===3){
          if(i+1===hi||src[i+1]>3)return null;
          zeros=0;continue;
        }
        if(b<3)return null;
      }
      data[used++]=b;
      zeros=b===0?zeros+1:0;
    }
    return data.subarray(0,used);
  }
  function sei(a,f,parts){
    if(!a||a.length<3||a[a.length-1]!==128)return -1;
    let i=0,ours=0,other=0;
    const end=a.length-1;
    while(i<end){
      let type=0,n=0;
      while(i<end&&a[i]===255){type+=255;i++}
      if(i>=end)return -1;
      type+=a[i++];
      while(i<end&&a[i]===255){n+=255;i++}
      if(i>=end)return -1;
      n+=a[i++];
      if(n>end-i)return -1;
      if(type===5&&n>=16&&UUID.every((b,k)=>a[i+k]===b)){
        if(parts.length>=MAX_BLOCKS)return -1;
        const part=block(a.subarray(i+16,i+n),f.w,f.h);
        if(!part)return -1;
        // Guards of two distinct atlas entries may overlap. Bind each to its own visible rectangle below.
        parts.push(part);ours++;
      }else other++;
      i+=n;
    }
    // A vendor sharing one SEI NAL with another message keeps that entire NAL.
    return ours&&!other?1:0;
  }
  function owned(parts,f){
    const s=f.shard;
    if(!s)return parts.length===1&&parts[0].x===0&&parts[0].y===0&&parts[0].width===f.w&&parts[0].height===f.h;
    if(s.atlas){
      if(!s.atlas.length||s.atlas.length>8||s.half)return false;
      const pad=(s.w-s.atlas[0][2])/2;
      if(!Number.isInteger(pad)||pad<0)return false;
      let used=0;
      for(const p of parts){
        const index=s.atlas.findIndex(([x,y,w,h,u])=>{
          const top=Math.max(0,y-pad);
          return p.x===x-u&&p.y===top&&p.width===s.w&&p.height===Math.min(f.h,y+h+pad)-top;
        });
        if(index<0||used&(1<<index))return false;
        used|=1<<index;
        p.rect=s.atlas[index];
      }
      return true;
    }
    const {x=0,y,w=f.w,h,left=0,right=0,top=0,bottom=0}=s,p=parts[0];
    if(parts.length!==1)return false;
    if(s.half){
      p.half=true;
      return f.w===1920&&f.h===1080&&p.x===480+(x-left)/2&&p.y===270+(y-top)/2&&
        p.width===(w+left+right)/2&&p.height===(h+top+bottom)/2;
    }
    return p.x===x-left&&p.y===y-top&&p.width===w+left+right&&p.height===h+top+bottom;
  }
  function extract(packet,src){
    const f=packet.frame;
    if(!usable(f.w,f.h)||!(src instanceof Uint8Array)||src.length<10||src.length>16*1024*1024)return src;
    const limit=Math.min(src.length,MAX_PREFIX);
    let cur=prefix(src,0,Math.min(limit,32)),sliced=false,units=0,size=0;
    if(!cur)return src;
    for(let j=0;j<cur[0];j++)if(src[j]!==0)return src;
    const parts=[],remove=[];
    while(cur&&cur[1]<limit&&units++<MAX_UNITS){
      const [begin,head]=cur,type=src[head]&31;
      if(type>=1&&type<=5||type>=19&&type<=21){sliced=true;break}
      const next=prefix(src,head+1,limit);
      if(!next)break;
      if(type===6){
        let end=next[0];
        while(end>head+1&&src[end-1]===0)end--;
        const verdict=sei(rbsp(src,head+1,end),f,parts);
        if(verdict<0){stats.invalid++;return src}
        if(verdict){remove.push([begin,next[0]]);size+=next[0]-begin}
      }
      cur=next;
    }
    if(!sliced||!parts.length)return src;
    if(!owned(parts,f)){stats.invalid++;return src}
    // A stale JPEG repeat, a dropped rectangle or a previous decoder generation is never a light source.
    if(!f.same&&!f.reuse&&!(f.shard?.skip||[]).includes(f.shard?.index)){
      packets.set(packet,parts);stats.packets++;
    }
    if(!size)return src;
    if(remove.length===1&&remove[0][0]===0)return src.subarray(remove[0][1]);
    const clean=new Uint8Array(src.length-size);
    let from=0,to=0;
    for(const [a,b] of remove){clean.set(src.subarray(from,a),to);to+=a-from;from=b}
    clean.set(src.subarray(from),to);
    return clean;
  }
  function read(packet,src){
    packets.delete(packet);
    try{return extract(packet,src)}catch{packets.delete(packet);stats.invalid++;return src}
  }
  // Five normalized scales, adapted from the A302 laboratory optics study.
  // Spread the supplied linear energy on one camera lattice before display conversion.
  // The finest five-by-five footprint covers 1600 pixels. Half a white level
  // of excess averaged over that area is the shoulder for the additional veil.
  const CELL=8,PAD=4,STRENGTH=.05,HIGHEST=800;
  const SHARE=[.34,.26,.19,.13,.08];
  const {floor,min,max,clz32}=Math;
  function plan(w,h){
    const levels=[];
    for(let k=0,a=Math.ceil(w/8),b=Math.ceil(h/8);k<SHARE.length;k++,a=Math.ceil(a/2),b=Math.ceil(b/2)){
      const W=a+2*PAD,H=b+2*PAD,n=4*W*H;
      levels.push({a,b,W,H,dark:new Uint8Array(H),raw:new Float32Array(n),mid:new Float32Array(n),out:new Float32Array(n)});
    }
    return {w,h,levels,cells:0};
  }
  function field(p,parts){
    const {levels}=p,first=levels[0];
    const X=new Float64Array(3),Y=new Float64Array(3);
    p.cells=0;
    for(const l of levels)l.raw.fill(0);
    for(const entry of parts){
      if(!entry)continue;
      const {blocks,rects}=entry;
      for(const block of blocks){
        const {cells,values,x0,y0,cols,half,rect}=block;
        for(let i=0,k=0;i<cells.length;i++,k+=6){
          const c=cells[i];
          let cx=x0+c%cols,cy=y0+floor(c/cols);
          let u=values[k+4]/255,v=values[k+5]/255;
          // Centroids are in the full 8-pixel cell. Keep a rounded endpoint on its own side.
          let x=8*cx+min(7.99999,8*u),y=8*cy+min(7.99999,8*v);
          if(half){
            x=2*(x-480);y=2*(y-270);
            cx=floor(x/8);cy=floor(y/8);u=x/8-cx;v=y/8-cy;
          }
          if(rect&&(x<rect[0]||x>=rect[0]+rect[2]||y<rect[1]||y>=rect[1]+rect[3]))continue;
          let won=false;
          for(let j=0;j<rects.length;j++){
            const t=rects[j];
            if(x>=t[0]&&x<t[0]+t[2]&&y>=t[1]&&y<t[1]+t[3]){won=true;break}
          }
          if(!won)continue;
          const s=scale[values[k+3]-64],r=s*values[k],g=s*values[k+1],b=s*values[k+2];
          const z=half?4:1,R=z*r,G=z*g,B=z*b;
          X[0]=.5*(1-u)*(1-u);X[1]=.75-(u-.5)*(u-.5);X[2]=.5*u*u;
          Y[0]=.5*(1-v)*(1-v);Y[1]=.75-(v-.5)*(v-.5);Y[2]=.5*v*v;
          for(let j=0;j<3;j++)for(let m=0;m<3;m++){
            const q=Y[j]*X[m],o=4*((cy+PAD+j-1)*first.W+cx+PAD+m-1);
            first.raw[o]+=q*R;first.raw[o+1]+=q*G;first.raw[o+2]+=q*B;
          }
          p.cells++;
        }
      }
    }
    if(!p.cells)return null;
    // Compress only after all the owners' energy has landed. All nine
    // contributions of a point see that same point in this footprint,
    // including when it straddles a cell, guard, atlas or strip boundary.
    // The unused fourth channel holds photopic energy and its row sum.
    const {W,H,raw,mid}=first,stride=4*W;
    for(let i=0;i<raw.length;i+=4)
      raw[i+3]=.2126*raw[i]+.7152*raw[i+1]+.0722*raw[i+2];
    for(let y=0;y<H;y++)
      for(let j=y*stride+11,end=(y+1)*stride-8;j<end;j+=4)
        mid[j]=raw[j-8]+raw[j-4]+raw[j]+raw[j+4]+raw[j+8];
    for(let y=2;y<H-2;y++){
      for(let j=y*stride+11,end=(y+1)*stride-8;j<end;j+=4){
        if(!raw[j])continue;
        const l=mid[j-2*stride]+mid[j-stride]+mid[j]+mid[j+stride]+mid[j+2*stride];
        const z=HIGHEST/(HIGHEST+l);
        raw[j-3]*=z;raw[j-2]*=z;raw[j-1]*=z;raw[j]=0;
      }
    }
    // Each wider level holds the same energy in cells of twice the size.
    for(let k=1;k<levels.length;k++){
      const f=levels[k-1],l=levels[k],s=f.raw,d=l.raw;
      for(let y=0;y<f.H;y++){
        const v=(y-PAD+.5)/2-.5+PAD,j=floor(v),t=v-j;
        for(let x=0;x<f.W;x++){
          const o=4*(y*f.W+x),r=s[o],g=s[o+1],b=s[o+2];if(r+g+b===0)continue;
          const h=(x-PAD+.5)/2-.5+PAD,i=floor(h),e=h-i;
          for(let m=0;m<4;m++){const q=(m&1?e:1-e)*(m&2?t:1-t),z=4*((j+(m>>1))*l.W+i+(m&1));d[z]+=q*r;d[z+1]+=q*g;d[z+2]+=q*b}
        }
      }
    }
    // One narrow blur per level, 1 4 6 4 1 each way; beyond the border there is nothing.
    let pixels=CELL*CELL;
    for(const [k,l] of levels.entries()){
      const {W,H,raw:s,mid:m,out:d}=l,n=4*W,gain=STRENGTH*SHARE[k]/pixels/256;pixels*=4;
      // PAD is 4: the two outermost places of a row or column are only border and stay 0. dark: rows without any light.
      const dark=l.dark;
      dark.fill(0);
      for(let y=0;y<H;y++){
        const a=y*n,z=a+n;let any=0;for(let o=a;o<z;o+=4)any+=s[o]+s[o+1]+s[o+2];
        if(!any){dark[y]=1;m.fill(0,a,z);continue}
        m.fill(0,a,a+8);m.fill(0,z-8,z);
        for(let o=a+8;o<z-8;o++)m[o]=6*s[o]+4*(s[o-4]+s[o+4])+s[o-8]+s[o+8];
      }
      d.fill(0,0,2*n);d.fill(0,(H-2)*n);
      for(let y=2;y<H-2;y++){
        const a=y*n,z=a+n;
        if(dark[y]&&dark[y-1]&&dark[y+1]&&dark[y-2]&&dark[y+2]){d.fill(0,a,z);continue}
        for(let o=a;o<z;o++)d[o]=gain*(6*m[o]+4*(m[o-n]+m[o+n])+m[o-2*n]+m[o+2*n]);
      }
    }
    // From the widest down: each level is read as a smooth cubic surface and added to the next finer one.
    for(let k=levels.length-1;k>0;k--){
      const c=levels[k],f=levels[k-1],s=c.out,m=f.mid,d=f.out;      // m: c's rows at f's columns
      // Places outside c count as 0; f's own outermost two places are never read by the picture.
      for(let y=0;y<c.H;y++)for(let x=2;x<f.W-2;x++){
        const i=(x+3)>>1,q=cubic[x&1],q0=q[0],q1=q[1],q2=q[2],q3=q[3],o=4*(y*f.W+x),a=4*(y*c.W+i);
        m[o]=q0*s[a-4]+q1*s[a]+q2*s[a+4]+q3*s[a+8];m[o+1]=q0*s[a-3]+q1*s[a+1]+q2*s[a+5]+q3*s[a+9];m[o+2]=q0*s[a-2]+q1*s[a+2]+q2*s[a+6]+q3*s[a+10];
      }
      for(let y=2;y<f.H-2;y++){
        const j=(y+3)>>1,[q0,q1,q2,q3]=cubic[y&1],n=4*f.W,b=j*n;
        for(let o=y*n+8,z=o+n-16,a=b+8;o<z;o++,a++)d[o]+=q0*m[a-n]+q1*m[a]+q2*m[a+n]+q3*m[a+2*n];
      }
    }
    return first;
  }
  const spline=t=>[(1-t)**3/6,(3*t**3-6*t*t+4)/6,(-3*t**3+3*t*t+3*t+1)/6,t**3/6];
  const cubic=[spline(.75),spline(.25)];                // even places lie .75 past a wide cell's middle, odd ones .25
  // A low-resolution, screen-blended 2D layer avoids a second graphics
  // context, uploading decoded video and reading pixels back from the display.
  // Use the display's sRGB transfer on *linear* scattered light. Screen
  // composition in display space approximates linear mixing over mid-tones.
  let grid=null,flat=null,ctx=null,pixels=null,curve=null,active=null,dirty=false,raf=0;
  function response(x){
    const l=-Math.expm1(-x);
    return 255*(l<=.0031308?12.92*l:1.055*l**(1/2.4)-.055);
  }
  function detach(){
    flat?.remove();
    stats.cells=0;stats.frame=null;
  }
  function clear(){
    active=null;dirty=false;
    if(raf)cancelAnimationFrame(raf);
    raf=0;detach();
  }
  function flush(){
    if(!dirty)return;
    dirty=false;
    const job=active;
    if(!job||!job.entries.some(Boolean)){detach();return}
    const {w,h}=job,time=performance.now();
    try{
      if(grid?.w!==w||grid.h!==h)grid=plan(w,h);
      const f=field(grid,job.entries);
      if(!f){detach();return}
      if(!flat){
        flat=document.createElement('canvas');
        flat.setAttribute('aria-hidden','true');
        flat.style.cssText='position:absolute;inset:0;width:100%;height:100%;display:block;object-fit:cover;pointer-events:none';
        flat.style.mixBlendMode='screen';
        if(flat.style.mixBlendMode!=='screen'){flat=null;detach();return}
        ctx=flat.getContext('2d',{alpha:false,willReadFrequently:true});
        if(!ctx){flat=null;detach();return}
        curve=Float32Array.from({length:32769},(_,i)=>response(i/4096));
      }
      if(flat.width!==f.a||flat.height!==f.b||!pixels){
        flat.width=f.a;flat.height=f.b;
        pixels=ctx.createImageData(f.a,f.b);
      }
      const d=pixels.data;
      for(let y=0;y<f.b;y++){
        let o=4*y*f.a,i=4*((y+PAD)*f.W+PAD);
        for(let x=0;x<f.a;x++,o+=4,i+=4){
          for(let k=0;k<3;k++){
            const t=min(32767.999,f.out[i+k]*4096),v=t|0;
            d[o+k]=curve[v]+(t-v)*(curve[v+1]-curve[v]);
          }
          d[o+3]=255;
        }
      }
      ctx.putImageData(pixels,0,0);
      if(job.anchor){
        if(job.anchor.nextElementSibling!==flat)job.anchor.after(flat);
      }else if(flat.parentElement!==job.node)job.node.append(flat);
      stats.cells=grid.cells;stats.lit++;stats.frame=job.id;
      stats.ms=performance.now()-time;
    }catch{stats.errors++;detach()}
  }
  function schedule(){
    dirty=true;
    if(!raf)raf=requestAnimationFrame(()=>{raf=0;flush()});
  }
  function copy(dest,w,h){
    flush();
    if(!active||stats.frame!==active.id||!flat?.parentElement||active.w!==w||active.h!==h)return;
    dest.save();
    try{
      dest.globalCompositeOperation='screen';dest.imageSmoothingEnabled=true;
      dest.drawImage(flat,0,0,w,h);
    }finally{dest.restore()}
  }
  function job(s,id){return {id,w:s.w,h:s.h,node:s.node,entries:[]}}
  function contribute(j,m,visible){
    const a=packets.get(m.packet),c=m.cut;
    if(j.id!==m.packet.id||!a)return;
    j.entries[c.index]={blocks:a,rects:visible||c.atlas||[[c.x||0,c.y,c.w||j.w,c.h]]};
  }
  function stage(s,pic){
    const j=job(s,pic.id);
    for(const m of pic.members)if(m?.readyAt!=null)contribute(j,m);
    images.set(s,j);
  }
  function mount(s){
    active=images.get(s);dirty=true;flush();
  }
  // Fragment paths paint newer regions into an older front. Replace all
  // previous emitters at the first pixel from the next camera, then coalesce
  // incoming strips once per paint. A late older fill never restarts a field.
  function step(s,id,m,visible){
    let j=images.get(s);
    if(!j||id<j.id)return;
    if(id>j.id){
      j=job(s,id);images.set(s,j);
      active=j;detach();
    }
    if(!packets.has(m.packet))return;
    contribute(j,m,visible);
    schedule();
  }
  function inherit(s,src,id){
    const prior=images.get(s),incoming=images.get(src);
    if(!incoming||incoming.id!==id||prior&&prior.id>id)return;
    const j=job(s,id);
    j.entries=incoming.entries;
    images.set(s,j);mount(s);
  }
  function whole(p,anchor){
    const a=packets.get(p);
    if(!a){clear();return}
    const {w,h}=p.frame;
    active={w,h,id:p.id,anchor,entries:[{blocks:a,rects:[[0,0,w,h]]}]};
    dirty=true;flush();
  }
  return {read,whole,stage,mount,step,inherit,clear,copy,release:s=>images.delete(s),stats:()=>({...stats})};
}
// Retain a decoder only while it owns a pending output or conversion.
// Some implementations collect a self-referencing decoder during decode.
const serving=new Set();
window.periTiles=function({onReady,onAck,onError,mode='layers',acceleration,fragments=null,movingColumns=false,resizeRegions=false,codecTrace=false}){
  const light=cameraLight(),edges=spatialAA();
  const rgba=mode==='rgba'?{active:typeof ImageData==='function',copied:0,direct:0,failures:0}:null;
  const canLayer=!frameClip&&mode!=='canvas'&&!rgba&&typeof window.createImageBitmap==='function'&&
    typeof window.ImageBitmapRenderingContext?.prototype.transferFromImageBitmap==='function';
  let useLayers=canLayer;
  let resizeRun=null;
  const stats={mode:useLayers?'layers':'canvas',received:0,decoded:0,ready:0,shown:0,stale:0,
    patched:0,groups:0,pixels:0,dropped:0,errors:0,reconfigured:0,run:null,count:0,frame:null,spread:0,convertMs:0,swapMs:0};
  const channels=new Map(),pictures=new Map(),staged=new Set(),pool=[];
  // Two pictures can finish out of order. Never let the first capture
  // consume the only scratch buffer and skip the picture that wins.
  const overlaps=(()=>{
    let previous=-1,seenBanks=0,deferred=0
    function checked(bank){previous=bank;deferred=0}
    function yieldBank(pic){
      // An even interval can sample one decoder forever. Give the other
      // bank a chance even if a picture drops. Never delay presentation.
      if(owners.size!==1||seenBanks!==3||pic.bank!==previous||deferred>=2)return false
      deferred++
      return true
    }
    const lanes=[seamGuard(checked,yieldBank)], owners=new Map(), evicted=new WeakMap()
    let missed=0,captures=0
    function release(pic,retired=true){
      const lane=owners.get(pic)
      if(lane){
        owners.delete(pic);lane.release(pic)
        if(retired&&owners.size&&owners.keys().next().value.id>pic.id)missed++
      }
    }
    function capture(pic,cut,frame){
      let lane=owners.get(pic)
      if(!lane){
        if(evicted.has(pic))return
        // Count first captures, since sender drops can skip frame IDs. Keep
        // one sample every 11 admissions after the first window fills. This
        // steps through both banks and every repeating group of 2–8 pictures.
        seenBanks|=1<<pic.bank
        pic.sampleOverlap=++captures%11===MAX_CAMERAS
        // At most two scratch canvases. A complete capture can release
        // its canvas before the pending bitmap or pixel copy resolves.
        if(owners.size>=2){
          let victim, complete=false
          for(const held of owners.keys()){
            if(held.came===held.members.length&&held.members.every(m=>m?.composeAt!=null)){
              victim=held;complete=true;break
            }
          }
          // Keep the oldest still finishing and the newest that can win.
          // Otherwise a continuous queue evicts each sample just before
          // its last decoded strip arrives.
          if(!complete){
            // Break a repeating loss pattern if both prior choices stalled.
            const rotate=missed>=2
            const sorted=[...owners.keys(),pic].sort((a,b)=>a.id-b.id)
            victim=sorted[rotate||sorted[1].sampleOverlap?0:1]
            if(rotate)missed=0
          }else missed=0
          evicted.set(victim,complete&&owners.get(victim).displaced(victim))
          if(victim===pic)return
          release(victim,false)
        }
        const occupied=owners.values().next().value
        if(occupied===lanes[0]&&!lanes[1])lanes.push(seamGuard(checked,yieldBank))
        lane=occupied===lanes[0]?lanes[1]:lanes[0]
        owners.set(pic,lane)
      }
      lane.capture(pic,cut,frame)
    }
    function displaced(pic){
      if(owners.has(pic))missed=0
      try{return evicted.get(pic)??owners.get(pic)?.displaced(pic)??false}
      finally{release(pic,false)}
    }
    function reset(){missed=0;captures=0;previous=-1;seenBanks=deferred=0;owners.clear();for(const lane of lanes)lane.reset()}
    function arm(){for(const lane of lanes)lane.arm()}
    function counts(){
      let checks=0,hits=0
      for(const lane of lanes){const c=lane.counts();checks+=c.checks;hits+=c.hits}
      return {checks,hits}
    }
    return {capture,displaced,release,reset,arm,counts}
  })();
  // ref names the actual encoder input. prev only orders network delivery.
  // Keep the contract across decoder resets in a run. Banks have separate decoders.
  let referenceRun=null;
  const refs={checked:0,outputs:0,duplicates:0,gaps:0,missing:0,outputGaps:0,discarded:0,parts:{}};
  function countRef(kind,stream,n=1){
    const part=refs.parts[stream]??={};
    refs[kind]+=n;part[kind]=(part[kind]||0)+n;
  }
  function checkRef(ch,member,output){
    const {frame:f}=member.packet,ref=f.shard.ref;
    if(!output&&ref!==undefined)referenceRun=f.shard.run;
    if(output ? !member.checkOutput : referenceRun!==f.shard.run)return true;
    const last=output?ch.out:ch.last;
    if(!(Number.isSafeInteger(ref)&&(f.key?ref===0:ref>0&&ref===last&&ref<f.frame))){
      countRef(output?'outputGaps':'gaps',ch.stream);
      if(ref===undefined)countRef('missing',ch.stream);
      fail(Error('AVC reference discontinuity'),'reference',member.packet,output?'output':'input');
      return false;
    }
    refs[output?'outputs':'checked']++;
    return true;
  }
  // LATE STRIPS. When half of the strips have arrived, a picture waits this long for the others (ms). What is missing keeps its last content.
  // A surface remembers for every 8 x 8 pixels which picture they come from (stamp, -1 = nothing of its own yet).
  // The wait is for strips that have NOT ARRIVED. A strip that is here and only waits for its decoder belongs to the picture: shown without it, the page would tear
  // a picture itself. Only a decoder that has given nothing for STUCK ms (or 4 times
  // the usual time between two strips out of one decoder, at most 2 s) while strips lie in it is no longer waited for.
  const PATIENCE=25,CELL=8,STUCK=500;
  let usual=0;                                            // ms between two strips out of one busy decoder, smoothed
  let lastFull=null;
  const late={shown:0,painted:0,outdated:0,missing:0,decoding:0,stuck:0,waits:[],slowest:[]};      // waits: ms from half of the strips there to the picture on the page, the last 240 pictures
  function stampCut(s,cut,id){
    const x0=(cut.x??0)/CELL|0,x1=Math.ceil(((cut.x??0)+(cut.w??s.w))/CELL),y0=cut.y/CELL|0,y1=Math.ceil((cut.y+cut.h)/CELL);
    for(let y=y0;y<y1;y++)s.stamp.fill(id,y*s.gw+x0,y*s.gw+x1);
  }
  // The cells of a box that pass the test, as few rectangles as rows allow, in pixels.
  function areas(s,x0,y0,x1,y1,test){
    const out=[];let open=new Map();
    for(let y=y0;y<y1;y++){
      const next=new Map();
      for(let x=x0;x<x1;x++){
        if(!test(y*s.gw+x))continue;
        const from=x;while(x<x1&&test(y*s.gw+x))x++;
        const key=from+' '+x,r=open.get(key)??{x:from,w:x-from,y,h:0};
        if(!r.h)out.push(r);
        r.h++;next.set(key,r);
      }
      open=next;
    }
    return out.map(r=>[r.x*CELL,r.y*CELL,Math.min(s.w,(r.x+r.w)*CELL)-r.x*CELL,Math.min(s.h,(r.y+r.h)*CELL)-r.y*CELL]);
  }
  const canShowPart=pic=>!useLayers&&!independent&&!rolling&&!layout?.packed&&!pic.all&&!!lastFull&&front?.generation===generation&&front.w===pic.w&&front.h===pic.h&&!!pic.surface;
  const enough=pic=>Math.min(pic.need,Math.ceil(pic.members.length/2));
  function expire(pic){
    pic.timer=0;
    if(pic.generation!==generation||pictures.get(pic.id)!==pic)return;
    if(!pic.expired){pic.expired=true;if(inDecoder(pic)>0)late.decoding++}
    const left=inDecoder(pic);
    if(left>0){pic.timer=setTimeout(()=>expire(pic),left+1);return}      // always asked again: a dead decoder must not hold the picture
    if(pic.ready<enough(pic)||!canShowPart(pic))return;
    if(left<0)late.stuck++;
    try{finish(pic,pic.lastReady)}catch(error){fail(error,'presentation',pic.lastReady?.packet,'part')}
  }
  // 0: every strip that was here in time is decoded. > 0: some are still in a decoder that works, and it counts as stuck in so many ms. < 0: only stuck ones are left.
  function inDecoder(pic){
    let left=0,stuck=false;const t=performance.now();
    for(const m of pic.members)if(m&&m.readyAt==null&&!m.after){const d=Math.min(2000,Math.max(STUCK,4*usual))-(t-m.channel.movedAt);if(d>0)left=Math.max(left,d);else stuck=true}
    return left||(stuck?-1:0);
  }
  // A strip whose picture has been shown without it, or was overtaken: into its place on the surface in front, but only where that is older.
  function paintLate(member,image){
    const {packet:p,cut}=member,s=front;
    if(!s||s.generation!==generation||useLayers||independent||rolling||cut.atlas||cut.run!==layout?.run||s.w!==p.frame.w||s.h!==p.frame.h)return;
    const {left=0,x=0,w=s.w}=cut,x0=x/CELL|0,x1=Math.ceil((x+w)/CELL),y0=cut.y/CELL|0,y1=Math.ceil((cut.y+cut.h)/CELL);
    const list=areas(s,x0,y0,x1,y1,k=>s.stamp[k]<p.id);
    if(!list.length){late.outdated++;return}
    const ctx=s.contexts[0];
    ctx.save();ctx.beginPath();
    for(const [a,b,c,d] of list)ctx.rect(a,b,c,d);
    ctx.clip();
    stretch(ctx,image,left,cut.top,w,cut.h,x,cut.y,cut.half);
    ctx.restore();
    for(let y=y0;y<y1;y++)for(let i=x0;i<x1;i++)if(s.stamp[y*s.gw+i]<p.id)s.stamp[y*s.gw+i]=p.id;
    s.views[cut.index]=viewOf(p.frame);
    s.coherent=null;
    late.painted++;
    edges.clear();light.step(s,p.id,member,list);
    between?.late(s,list,p.id);
  }
  // Camera and picture number of every strip in front (a late strip shows an older view than its neighbours).
  const viewOf=f=>({frame:f.frame,pos:f.pos,forward:f.forward,up:f.up,right:f.right,tanHalf:f.tanHalf});
  // Optional local diagnostics only. A decoder's request queue excludes
  // work already accepted by the codec. The waiting map includes both.
  const trace=codecTrace?{calls:0,signals:0,drawMs:0,peakPrior:0,peakQueue:0,loopMs:0}:null;
  let probe=0;
  function observeQueue(ch){
    if(ch.generation!==generation)return;
    const remaining=ch.decoder.decodeQueueSize;
    if(!integer(remaining))return;
    trace.signals++;
    let accepted=ch.waiting.size-remaining;
    const time=performance.now();
    for(const member of ch.waiting.values()){
      if(--accepted<0)break;
      member.trace.dequeueMs??=time-member.queuedAt;
    }
  }
  let generation=0,epoch=null,layout=null,failed=false,front=null,observer=null,observed=null;
  let watermark=-1,shown=-1,width=0,height=0,ratio=1;

  // A verified, regular layout remains fixed for the duration of a run.
  // bits L R T B encode which neighbours a region must wait for locally.
  // Grade 0,1,2 mean <=1,6,15 RGB levels of maximum absolute change
  // on the incoming worker's *whole* overlapping guard. Grade 3 includes
  // every unknown/reset, so no reference continuity is ever presumed.
  const gate={still:0,guard:1,soft:2,open:3}[fragments];
  const rolling=!canLayer&&Number.isInteger(gate);
  // Paint a completed region immediately into the existing front buffer.
  // Patches retain the command's immutable camera timestamp. Moving seams
  // can change ownership of part of a rectangle while it is in flight.
  // Only newer *pixels* have priority, regardless of which stream sent them.
  // The normal presentation and feedback clock still counts full cameras.
  const independent=!canLayer&&!rgba&&fragments==='latest';
  // Pictures in between (periBetween, end of this file): only where one whole canvas is in front.
  const between=null;      // Never transform a rendered frame to simulate another view.
  let claims=[],newest=-1;
  // shard.half: the strip was drawn and encoded at half the width and height. Its place in the picture is that of a full one.
  function stretch(ctx,source,u,v,w,h,x,y,half){
    if(!half){drawCut(ctx,source,u,v,w,h,x,y);return}
    ctx.imageSmoothingEnabled=true;
    drawCut(ctx,source,u,v,w,h,x,y,2);
    ctx.imageSmoothingEnabled=false;
  }
  function paintLatest(id,x,y,w,h,source,u,v,member=null){
    if(id<=shown)return;
    const target=front.contexts[0],x1=x+w,y1=y+h;
    let visible=[[x,y,x1,y1]];
    if(newest>id){
      for(const [other,a,b,c,d] of claims){
        if(other<=id||x>=c||y>=d||x1<=a||y1<=b)continue;
        // Exact rectangular difference, no blend, stretch or readback.
        for(let i=visible.length-1;i>=0;i--){
          const [l,t,r,f]=visible[i];
          if(l>=c||t>=d||r<=a||f<=b)continue;
          visible.splice(i,1);
          if(t<b)visible.push([l,t,r,b]);
          if(d<f)visible.push([l,d,r,f]);
          if(l<a)visible.push([l,Math.max(t,b),a,Math.min(f,d)]);
          if(c<r)visible.push([c,Math.max(t,b),r,Math.min(f,d)]);
        }
        if(!visible.length)break;
      }
    }
    let area=0;
    for(const [l,t,r,b] of visible){
      stretch(target,source,u+l-x,v+t-y,r-l,b-t,l,t,member?.cut.half&&!member.placed);
      area+=(r-l)*(b-t);
    }
    if(!area)return;
    newest=Math.max(id,newest);
    // The full cut is covered by this id or one later. All of it protects
    // against older arrivals, even if a newer cut clipped this draw.
    claims.push([id,x,y,x1,y1]);
    valid(claims.length<=32*(MAX_CAMERAS+MAX_WAITING+2),'region history limit');
    if(member){
      light.step(front,id,member);
      member.earlyAt=performance.now();
      member.earlyPixels=area;
      stats.patched++;stats.groups++;stats.pixels+=area;
    }
  }
  function immediateFront(){return independent&&!layout?.packed&&front?.generation===generation}
  function proof(pic){
    if(!rolling||pic.members.some(m=>m.cut.atlas||!integer(m.packet.frame.shard.edges)))return null;
    const rects=pic.members.map(m=>m.cut);
    const n=rects.length;
    const peers=Array.from({length:n},()=>[0,0,0,0]);
    for(let i=0;i<n;i++){
      const a=rects[i];
      if(!a.w||a.x&&a.left!==16||a.y&&a.top!==16||
         a.x+a.w!==pic.w&&a.right!==16||a.y+a.h!==pic.h&&a.bottom!==16)return null;
      for(let j=0;j<n;j++){
        const b=rects[j];
        if(a.y<b.y+b.h&&b.y<a.y+a.h){
          if(a.x===b.x+b.w)peers[i][0]|=1<<j;
          if(b.x===a.x+a.w)peers[i][1]|=1<<j;
        }
        if(a.x<b.x+b.w&&b.x<a.x+a.w){
          if(a.y===b.y+b.h)peers[i][2]|=1<<j;
          if(b.y===a.y+a.h)peers[i][3]|=1<<j;
        }
      }
    }
    return {id:pic.id,latest:pic.id,ids:Array(n).fill(pic.id),rects,peers};
  }
  function advance(pic,member,time){
    if(!rolling||!front||front.generation!==generation||!front.grid||!pic.surface)return;
    const g=front.grid,id=pic.id,n=pic.members.length;
    if(n!==g.ids.length||g.id>=id||gate!==3&&(id!==g.id+1||g.latest>id))return;
    if(!integer(member.packet.frame.shard.edges))return;
    let pending=0,painted=0;
    for(let i=0;i<n;i++){
      if(g.ids[i]>=id){painted|=1<<i;continue}
      const m=pic.members[i];
      if(m?.readyAt==null)continue;
      const a=m.cut,b=g.rects[i];
      if(a.w!==b.w||a.h!==b.h||a.x!==b.x||a.y!==b.y||a.run!==b.run)return;
      const code=m.packet.frame.shard.edges;
      if(!integer(code)||code<0||code>255)return;
      if(m.deps==null){
        let required=0;
        for(let side=0;side<4;side++)if(((code>>>(2*side))&3)>gate)required|=g.peers[i][side];
        m.deps=required;
      }
      pending|=1<<i;
    }
    // Greatest subset whose unsafe edges all have a current neighbour.
    // Atomic display of a connected component is enough. An isolated
    // change in the sky never holds a disconnected cockpit update.
    for(let lost=1;lost&&pending;){
      const prior=pending;
      for(let i=0;i<n;i++)if(pending&(1<<i)){
        if(pic.members[i].deps&~(painted|pending))pending&=~(1<<i);
      }
      lost=prior^pending;
    }
    if(!pending)return;
    const target=front.contexts[0],source=pic.surface.canvases[0];
    for(let i=0;i<n;i++)if(pending&(1<<i)){
      const m=pic.members[i],{x,y,w,h}=m.cut;
      target.drawImage(source,x,y,w,h,x,y,w,h);
      g.ids[i]=id;
      light.step(front,id,m);
      m.earlyAt=time;
      m.earlyGroup=pending;
      stats.patched++;
      stats.pixels+=w*h;
    }
    g.latest=Math.max(g.latest,id);
    stats.groups++;
  }
  // Copy every strip while the decoder still owns the surface. Keep only canvas pixels until presentation.
  Object.assign(stats,{lateCopies:0,earlyCopies:0,unusedCopies:0,peakImages:0,peakPixels:0,lateDrawMs:0});
  function free(surface){
    if(!surface||surface===front)return;
    light.release(surface);
    surface.node.remove();
    if(surface.generation===generation&&pool.length<3)pool.push(surface);
    else for(const c of surface.canvases)c.width=0;
  }
  function release(pic){
    if(!pic)return;
    overlaps.release(pic);
    pictures.delete(pic.id);
    clearTimeout(pic.timer);
    for(const member of pic.members)member?.bitmap?.close();
    free(pic.surface);
  }
  function unclog(){
    overlaps.reset();
    edges.clear();
    light.clear();
    generation++;
    between?.clear();
    claims.length=0;newest=-1;
    if(probe){clearTimeout(probe);probe=0}
    for(const ch of channels.values()){
      if(ch.decoder.state!=='closed')ch.decoder.close();
      if(ch.waiting.size)countRef('discarded',ch.stream,ch.waiting.size);
      ch.waiting.clear();serving.delete(ch);
    }
    channels.clear();
    for(const pic of pictures.values())release(pic);
    for(const presenter of staged)presenter.close();
    for(const surface of pool)for(const c of surface.canvases)c.width=0;
    pool.length=0;
    layout=null;
  }
  function reset(){
    edges.release();
    unclog();
    failed=false;epoch=null;watermark=shown=-1;
    stats.run=null;stats.count=0;
  }
  function hide(){
    edges.clear();
    light.clear();
    between?.clear();
    observer?.disconnect();observed=null;
    if(front){
      const old=front;front=null;
      free(old);
    }
    stats.frame=null;
  }
  // Keep the last bounded diagnostic across a successful retry. Use
  // only our own invariant labels, small integers and known DOM names.
  // Never send a native error message, packet body, ticket or address.
  function diagnose(error,source,packet,phase,detail){
    const number=x=>integer(x)&&x>=-1&&x<2**32?x:null;
    const native=['AbortError','DataError','EncodingError','InvalidStateError',
      'NotSupportedError','OperationError','QuotaExceededError','RangeError','TypeError'];
    const f=packet?.frame,cut=f?.shard,ix=number(cut?.index??detail?.index);
    const ch=channels.get(ix),id=number(packet?.id??detail?.id??ch?.last);
    const picture=pictures.get(id);
    const shape=s=>s?[s.x??0,s.y,s.w??layout?.w,s.h,s.left??0,s.top??0,s.right??0,s.bottom??0].map(number):null;
    const code=violations.get(error)||(native.includes(error?.name)?error.name:'unknown');
    return {source,code,phase,run:number(stats.run),id,index:ix,count:stats.count,
      frame:number(shown),complete:number(watermark),last:number(ch?.last),
      pending:pictures.size,ready:picture?.ready??null,queued:ch?.waiting.size??null,
      submitted:stats.received,decoded:stats.decoded,shown:stats.shown,
      moving:!!movingColumns,key:!!f?.key,repair:!!packet?.repaired,shape:shape(cut),initial:shape(ch?.cut),
      image:detail?.image?.map(number)??null,
      seen:picture?Array.from(picture.members,m=>m?.readyAt!=null?2:m?1:0):null};
  }
  function fail(error,source='presentation',packet,phase=source,detail){
    if(failed)return;
    failed=true;
    stats.errors++;
    stats.lastFault=diagnose(error,source,packet,phase,detail);
    unclog();
    onError(error instanceof Error?error:Error(String(error)),source,stats.lastFault);
  }
  // Round each shared edge once in physical pixels. No gap can open up
  // between adjacent bands on fractional zoom or a portrait viewport.
  function fit(s){
    if(!useLayers)return;
    s.vw=width;s.vh=height;s.dpr=ratio;
    const scale=Math.max(width/s.w,height/s.h);
    const px=x=>Math.round(x*ratio)/ratio;
    const column=x=>px((width-s.w*scale)*.5+x*scale);
    const edge=y=>px((height-s.h*scale)*.5+y*scale);
    for(let i=0;i<s.cuts.length;i++){
      const {x=0,w=s.w,y,h}=s.cuts[i],top=edge(y),bottom=edge(y+h);
      const left=column(x),right=column(x+w);
      s.canvases[i].style.cssText='position:absolute;display:block;left:'+left+'px;top:'+top+
        'px;width:'+(right-left)+'px;height:'+(bottom-top)+'px';
    }
  }
  function mount(surface,view,id){
    valid(view?.parentElement,'missing display');
    if(useLayers&&observed!==view){
      observed=view;
      width=view.clientWidth||innerWidth;
      height=view.clientHeight||innerHeight;
      ratio=devicePixelRatio||1;
      if(typeof ResizeObserver==='function'){
        observer?.disconnect();
        observer=new ResizeObserver(([entry])=>{
          if(!front||entry.target!==observed||!entry.contentRect.width||!entry.contentRect.height)return;
          width=entry.contentRect.width;height=entry.contentRect.height;ratio=devicePixelRatio||1;
          fit(front);
        });
        observer.observe(view);
      }
    }
    if(useLayers)ratio=devicePixelRatio||1;
    if(useLayers&&(surface.vw!==width||surface.vh!==height||surface.dpr!==ratio))fit(surface);
    const old=front;
    if(immediateFront()){
      // The completed metadata may have sat in the presentation queue
      // while several newer patches arrived. A staging surface from the
      // very first exposure may still need to contribute uncovered areas.
      if(surface!==old){
        paintLatest(id,0,0,surface.w,surface.h,surface.canvases[0],0,0);
        light.inherit(old,surface,id);
        free(surface);
      }
      claims=claims.filter(c=>c[0]>id);
      newest=Math.max(newest,id);
      stats.frame=shown=id;
      stats.shown++;
      return;
    }
    if(rolling&&old?.generation===generation&&old.grid?.latest>=id&&surface.grid){
      // A late complete-camera presentation must not regress a newer
      // fragment. Fill only its unpainted rectangles, then release the
      // staging surface. The logical clock still follows complete views.
      for(let i=0;i<old.grid.ids.length;i++)if(old.grid.ids[i]<id){
        const {x,y,w,h}=old.grid.rects[i];
        old.contexts[0].drawImage(surface.canvases[0],x,y,w,h,x,y,w,h);
        old.grid.ids[i]=id;
      }
      old.grid.id=id;
      light.inherit(old,surface,id);
      free(surface);
      stats.frame=shown=id;
      stats.shown++;
      return;
    }
    if(surface.halfAt){
      const t=performance.now(),q=surface.wait,ms=x=>Math.round(10*(x-surface.halfAt))/10;
      late.waits.push(ms(t));if(late.waits.length>240)late.waits.shift();
      // The five longest waits, by stage, ms after half of the strips had arrived: half decoded, joined, shown.
      late.slowest.push({id,all:q.all,part:surface.part,decoded:ms(q.decoded),joined:ms(q.joined),shown:ms(t)});
      late.slowest.sort((a,b)=>b.shown-a.shown).splice(5);
      surface.halfAt=0;
    }
    if(surface.part&&old?.generation===generation){
      for(const [x,y,w,h] of areas(surface,0,0,surface.gw,surface.gh,k=>surface.stamp[k]<old.stamp[k]))
        surface.contexts[0].drawImage(old.canvases[0],x,y,w,h,x,y,w,h);
      for(let k=0;k<surface.stamp.length;k++)if(surface.stamp[k]<old.stamp[k])surface.stamp[k]=old.stamp[k];
      for(let i=0;i<surface.views.length;i++)surface.views[i]??=old.views[i];
    }
    if(!independent&&!rolling)edges.present(surface,id);else edges.clear();
    light.mount(surface);
    // The usual path swaps one complete surface per displayed view.
    if(old?.node.parentElement===view.parentElement)old.node.replaceWith(surface.node);
    else view.after(surface.node);
    front=surface;
    if(!useLayers)between?.picture(surface,id);
    if(independent){
      claims.length=0;newest=id;
      // The first complete surface anchors a generation. Reveal already
      // decoded regions that arrived while its display callback was pending.
      if(!layout?.packed)for(const pic of pictures.values()){
        if(pic.id<=id||!pic.surface)continue;
        for(const m of pic.members){
          if(m?.readyAt==null)continue;
          const {x=0,y,w=pic.w,h}=m.cut;
          m.placed=true;                 // already at full size on this surface
          paintLatest(pic.id,x,y,w,h,pic.surface.canvases[0],x,y,m);
        }
        free(pic.surface);
        pic.surface=front;
      }
    }
    free(old);
    stats.frame=shown=id;
    stats.shown++;
  }
  function allocate(pic){
    const cached=pool.pop();
    if(cached){
      // Reusing a surface across decoder banks can change the cuts even
      // when the viewport is unchanged. Refit before displaying the bitmaps.
      if(useLayers){
        cached.cuts=pic.members.map(m=>m.cut);
        cached.vw=-1;
      }
      cached.stamp.fill(-1);cached.part=false;cached.coherent=true;
      cached.views=Array(pic.members.length).fill(null);
      return cached;
    }
    const {w,h}=pic;
    const node=document.createElement('div'),canvases=[],contexts=[];
    node.dataset.periTiles=stats.mode;
    node.setAttribute('aria-hidden','true');
    node.style.cssText='position:absolute;inset:0;overflow:hidden;pointer-events:none;contain:strict';
    const cuts=useLayers?pic.members.map(m=>m.cut):[{y:0,h}];
    for(const cut of cuts){
      const c=canvas(cut.w||w,cut.h);
      const ctx=c.getContext(useLayers?'bitmaprenderer':'2d',{alpha:false,...(rgba?{willReadFrequently:true}:{})});
      valid(ctx,'display context unavailable');
      if(!useLayers){
        ctx.imageSmoothingEnabled=false;
        c.style.cssText='position:absolute;inset:0;width:100%;height:100%;display:block;object-fit:cover';
      }
      canvases.push(c);contexts.push(ctx);node.append(c);
    }
    const gw=Math.ceil(w/CELL),gh=Math.ceil(h/CELL);
    return {node,canvases,contexts,cuts,w,h,generation,gw,gh,coherent:true,stamp:new Int32Array(gw*gh).fill(-1),part:false,views:Array(pic.members.length).fill(null)};
  }
  function presenter(surface,id){
    let active=true;
    const result={
      layer:surface.node,
      show(view){
        if(!active||id<=shown||surface.generation!==generation)return false;
        // Nothing in front that could lend the missing strips: never show a hole.
        if(surface.part&&front?.generation!==generation)return false;
        const now=performance.now();
        try{mount(surface,view,id)}
        catch(error){fail(error,'presentation',null,'mount',{id});return false}
        stats.swapMs=performance.now()-now;
        active=false;staged.delete(result);
        return true;
      },
      close(){
        if(!active)return;
        active=false;
        staged.delete(result);
        free(surface);
      }
    };
    staged.add(result);
    return result;
  }

  function merge(pic){
    const members=pic.members;
    // The full header travels with strip 0. If just that one is missing: the last full one, with this picture's own number, time and camera.
    let master=members[0]?.packet;
    if(!master){
      const own=members.find(Boolean).packet,f=own.frame,v=viewOf(f);
      for(const k of Object.keys(v))if(v[k]===undefined)delete v[k];
      master={...own,frame:{...lastFull,...v,batch:f.batch,t:f.t,seq:f.seq,codec:f.codec,avc:f.avc,key:f.key,merged:f.merged,native:f.native,shard:f.shard}};
    }
    const rows=members.filter(m=>m?.readyAt!=null).sort((a,b)=>a.cut.y-b.cut.y||(a.cut.x||0)-(b.cut.x||0));
    const rectangles=rows.some(m=>m.cut.w);
    if(rectangles){
      let area=0;
      const visible=rows.flatMap(({cut})=>cut.atlas?cut.atlas.map(([x,y,w,h])=>({x,y,w,h})):[cut]);
      for(let i=0;i<visible.length;i++){
        const a=visible[i];
        valid(a.w>0,'mixed column and row stream');
        for(let j=0;j<i;j++){
          const b=visible[j];
          valid(a.x+a.w<=b.x||b.x+b.w<=a.x||a.y+a.h<=b.y||b.y+b.h<=a.y,'overlapping windows');
        }
        area+=a.w*a.h;
      }
      valid(pic.part||area===pic.w*pic.h,'incomplete frame');
    }
    let bottom=0,bytes=0,headerBytes=0,packed=0,start=Infinity,first=Infinity,last=-Infinity,ms=0;
    const workers=new Map(),strips=[],shards=[],issues=new Set();
    let codecMs=0,linkMin=Infinity,linkMax=-Infinity;
    for(const {packet:p,cut,queuedAt,decodedAt,composeAt,readyAt,earlyAt,earlyPixels,earlyGroup,trace:request} of rows){
      const f=p.frame;
      valid(rectangles||pic.part||cut.y===bottom,'overlap or missing scanline');
      bottom+=cut.h;
      bytes+=p.bytes||0;
      headerBytes+=p.headerBytes||0;
      if(p.metadata===1)packed++;
      ms=Math.max(ms,f.ms||0);
      start=Math.min(start,p.started);
      first=Math.min(first,p.receivedAt);
      last=Math.max(last,p.receivedAt);
      for(const w of f.workers||[]){
        // Every band of one worker command carries the same stats. Count
        // that command once, even when it contains several pilots' cuts.
        // A second command (e.g. a rescue) has a separate issue ordinal.
        const job=w.id+'/'+(f.shard.issue||0);
        if(issues.has(job))continue;
        issues.add(job);
        const prior=workers.get(w.id);
        if(!prior){workers.set(w.id,w);continue}
        const players=new Map((prior.players||[]).map(p=>[p.id,p]));
        for(const p of w.players||[]){
          const a=players.get(p.id);
          players.set(p.id,a?{...a,rows:a.rows+p.rows,strips:[...(a.strips||[]),...(p.strips||[])]}:p);
        }
        workers.set(w.id,{...w,ms:prior.ms+w.ms,rtt:Math.max(prior.rtt||0,w.rtt||0),players:[...players.values()]});
      }
      strips.push(...(f.strips||[]));
      const codec=decodedAt-queuedAt;
      codecMs=Math.max(codecMs,codec);
      // Workers share a camera start. Subtract each worker's elapsed
      // server time and take a range to cancel the two clocks' offset.
      // This residual includes dispatch on both sides as well as the link.
      const residual=p.receivedAt-(f.ms||0);
      linkMin=Math.min(linkMin,residual);linkMax=Math.max(linkMax,residual);
      shards.push({...cut,bytes:p.bytes,headerBytes:p.headerBytes,metadata:p.metadata,worker:f.strips?.[0]?.worker,receivedAt:p.receivedAt,
        key:f.key,race:f.shard.race,rescueStart:f.shard.rescueStart,rescuedFrom:f.strips?.[0]?.rescuedFrom,
        repaired:p.repaired,tx:f.shard.tx,queued:f.shard.queued,orderMs:p.orderMs,
        serviceMs:f.workers?.[0]?.ms,workerRTT:f.workers?.[0]?.rtt,
        pilots:f.workers?.[0]?.players?.length,reply:f.shard.reply,replies:f.shard.replies,
        serverMs:f.ms,queuedAt,decodedAt,readyAt,codecMs:codec,
        ...(request?{request}:null),
        ...(earlyPixels?{earlyAt,earlyPixels}:null),
        ...(f.shard.edges!=null?{edges:f.shard.edges,earlyAt,earlyGroup}:null),
        decodeMs:decodedAt-p.started,convertMs:readyAt-composeAt});
    }
    valid(rectangles||pic.part||bottom===pic.h,'incomplete frame');
    stats.spread=last-first;
    stats.convertMs=Math.max(...shards.map(s=>s.convertMs));
    const frame={...master.frame,ms,workers:[...workers.values()],strips,shards};
    // A speculative winner can own more than one visible cut. The
    // controller's planned count is distinct from this frame's result.
    if(frame.elastic&&frame.elastic.active!==workers.size)
      frame.elastic={...frame.elastic,planned:frame.elastic.active,active:workers.size};
    return {...master,frame,bytes,headerBytes,metadata:packed===rows.length?1:packed?-1:0,receivedAt:first,lastReceivedAt:last,started:start,shardSpread:last-first,
      arrivalMs:last-first,linkMs:linkMax-linkMin,codecMs};
  }
  function ready(pic,member){
    member.readyAt=performance.now();
    if(rolling)advance(pic,member,member.readyAt);
    if(pic.surface?.stamp&&!useLayers){stampCut(pic.surface,member.cut,pic.id);pic.surface.views[member.cut.index]=viewOf(member.packet.frame)}
    pic.lastReady=member;
    if(pic.ready+1===enough(pic))pic.decodedAt=performance.now();
    if(++pic.ready!==pic.need&&!(pic.expired&&pic.ready>=enough(pic)&&canShowPart(pic)&&inDecoder(pic)<=0))return;
    finish(pic,member);
  }
  function finish(pic,member){
    clearTimeout(pic.timer);
    // Strips left out by the gateway but nothing in front to lend them: no picture yet.
    pic.part=pic.ready!==pic.members.length;
    if(pic.part&&!canShowPart({...pic,all:false}))return;
    const packet=merge(pic);
    valid(!overlaps.displaced(pic),'displaced decoded overlap');
    if(pic.surface){pic.surface.halfAt=pic.halfAt;pic.surface.wait={all:pic.all,decoded:pic.decodedAt,joined:performance.now()}}
    if(pic.part){pic.surface.part=true;pic.surface.coherent=null;late.shown++;late.missing+=pic.members.length-pic.ready}
    if(useLayers){
      pic.surface=allocate(pic);
      for(let i=0;i<pic.members.length;i++){
        const part=pic.members[i];
        pic.surface.contexts[i].transferFromImageBitmap(part.bitmap);
        part.bitmap=null;
      }
    }
    if(rolling)pic.surface.grid=proof(pic);
    if(pic.surface&&pic.surface!==front)light.stage(pic.surface,pic);
    if(pic.surface)pic.surface.frame=packet.frame;
    const handle=presenter(pic.surface,pic.id);
    pictures.delete(pic.id);
    watermark=pic.id;
    for(const old of pictures.values()){
      if(old.id<=watermark){stats.dropped++;release(old)}
    }
    stats.ready++;
    packet.assemblyMs=performance.now()-member.readyAt;
    packet.composeMs=stats.convertMs+packet.assemblyMs;
    stats.codecMs=packet.codecMs;stats.linkMs=packet.linkMs;stats.composeMs=packet.composeMs;
    onReady(packet,handle);
  }
  async function decoded(ch,image){
    ch.converting++;
    const decodedAt=performance.now();
    let member,phase='output',closed=false;
    try{
      if(ch.generation!==generation)return;
      // A newer independent key can supersede an output still owned by the decoder.
      // Neither a late callback nor a repeated callback may rewind this chain.
      if(Number.isSafeInteger(image.timestamp)&&image.timestamp>=0&&image.timestamp%1000===0&&image.timestamp<=ch.out*1000){
        stats.stale++;
        return;
      }
      member=ch.waiting.get(image.timestamp);
      if(!member||(!member.packet.frame.key&&ch.waiting.keys().next().value!==image.timestamp)){
        countRef('outputGaps',ch.stream);
        fail(Error('AVC output discontinuity'),'reference',member?.packet,'output',{index:ch.cut.index});
        return;
      }
      ch.waiting.delete(image.timestamp);usual+=.05*(Math.min(2000,decodedAt-ch.movedAt)-usual);ch.movedAt=decodedAt;
      if(!checkRef(ch,member,true))return;
      ch.out=member.packet.id;
      if(member.packet.frame.key){
        for(const [stamp,old] of ch.waiting){
          if(old.packet.id>=ch.out)continue;
          ch.waiting.delete(stamp);
          countRef('discarded',ch.stream);
          // Only a key OUTPUT proves this queued member will never arrive.
          // An output already being converted is no longer in ch.waiting.
          const pic=pictures.get(old.packet.id);
          if(!independent&&!rolling&&pic?.all&&pic.need===pic.members.length&&
             pic.members[old.cut.index]===old){
            stats.dropped++;release(pic);
          }
        }
      }
      const {packet:p,cut}=member;
      const {left=0,right=0,x=0,w=p.frame.w}=cut;
      const part=cut.half?2:1;
      member.decodedAt=decodedAt;
      if(trace){
        const request=member.trace;
        request.format=image.format??null;
        request.overlapMs=trace.drawMs-request.overlapMs;
        request.queuedAtOutput=ch.decoder.decodeQueueSize??null;
        request.loopMs=trace.loopMs;
      }
      stats.decoded++;
      // Transport credit never waits for siblings. Stale output still
      // advances its own H.264 reference chain and frees that worker.
      phase='credit';
      onAck(p);
      const pic=pictures.get(p.id);
      if(ch.generation!==generation||!pic||pic.members[cut.index]!==member){
        stats.stale++;
        return;
      }
      phase='output';
      valid(image.displayWidth*part===left+w+right&&image.displayHeight*part===cut.top+cut.h+cut.bottom,'wrong decoded dimensions');
      // Native strips have square pixels and carry no display transform.
      // Allow coded padding and an offset crop. Scaling, a rotated frame or
      // a reflected crop cannot safely be combined with adjacent views.
      const visible=image.visibleRect??{x:0,y:0,width:image.displayWidth,height:image.displayHeight};
      valid(!image.rotation&&!image.flip&&(
        visible.width===image.displayWidth&&visible.height===image.displayHeight&&
        integer(visible.x)&&integer(visible.y)&&visible.x>=0&&visible.y>=0&&
        (image.codedWidth==null||visible.x+visible.width<=image.codedWidth)&&
        (image.codedHeight==null||visible.y+visible.height<=image.codedHeight)
      ),'unexpected display crop');
      phase='compose';
      member.composeAt=performance.now();
      if(!rolling&&!independent)overlaps.capture(pic,cut,image);
      if(useLayers){
        // The ImageBitmap algorithm takes a snapshot before resolving its
        // promise. Release this decoder's output while its bitmap is queued.
        const pending=createImageBitmap(image,left,cut.top,w,cut.h);
        image.close();closed=true;
        const bitmap=await pending;
        if(ch.generation!==generation||pictures.get(p.id)!==pic){bitmap.close();return}
        member.bitmap=bitmap;
        valid(bitmap.width===w&&bitmap.height===cut.h,'incomplete display band');
      }else if(immediateFront()){
        if(pic.surface&&pic.surface!==front)free(pic.surface);
        pic.surface=front;
        paintLatest(pic.id,x,cut.y,w,cut.h,image,left,cut.top,member);
      }else{
        if(!pic.surface)pic.surface=allocate(pic);
        const ctx=pic.surface.contexts[0];
        if(cut.atlas){
          for(const [x,y,w,h,u,v] of cut.atlas)drawCut(ctx,image,u,v,w,h,x,y);
        }else{
          // One scratch buffer per reference chain. Never wait for a busy
          // buffer or sample across cut boundaries. A retry uses the very
          // same VideoFrame and the normal guard-cropped canvas draw.
          let pixels=null;
          if(rgba?.active&&!cut.half&&!ch.copying&&image.format==='I420'&&typeof image.copyTo==='function'&&
              image.visibleRect?.width===image.displayWidth&&image.visibleRect.height===image.displayHeight&&
              !(image.rotation||image.flip)){
            ch.copying=true;
            try{
              if(ch.scratch?.width!==w||ch.scratch.height!==cut.h)ch.scratch=new ImageData(w,cut.h);
              const rect={x:image.visibleRect.x+left,y:image.visibleRect.y+cut.top,width:w,height:cut.h};
              const planes=await image.copyTo(ch.scratch.data,{rect,format:'RGBA',colorSpace:'srgb',
                layout:[{offset:0,stride:w*4}]});
              if(planes.length!==1||planes[0].offset!==0||planes[0].stride!==w*4)throw Error('Unsupported crop');
              pixels=ch.scratch;
            }catch{
              if(ch.generation===generation){rgba.failures++;rgba.active=false}
              ch.scratch=null;
            }finally{ch.copying=false}
            // A newer camera or a reset can retire the entire surface
            // during copyTo, including while the direct path stays active.
            if(ch.generation!==generation||pictures.get(p.id)!==pic){stats.stale++;return}
          }
          if(pixels){ctx.putImageData(pixels,x,cut.y);rgba.copied++}
          else{
            stats.earlyCopies++;
            if(rgba)rgba.direct++;
            stretch(ctx,image,left,cut.top,w,cut.h,x,cut.y,cut.half);
          }
        }
      }
      if(trace&&!useLayers&&!rgba)trace.drawMs+=performance.now()-member.composeAt;
      phase='assemble';
      ready(pic,member);
    }catch(error){
      if(ch.generation===generation)fail(error,'presentation',member?.packet,phase,
        {index:ch.cut.index,image:[image.displayWidth,image.displayHeight]});
    }
    finally{
      if(!--ch.converting&&!ch.waiting.size)serving.delete(ch);
      if(!closed)image.close();
    }
  }
  function openChannel(cut,packet,key){
    const f=packet.frame;
    const ch={generation,cut,stream:key,waiting:new Map(),converting:0,last:-1,out:-1,codec:f.avc||'avc1.42C02A'};
    ch.decoder=new VideoDecoder({
      output:image=>decoded(ch,image),
      error:error=>{if(ch.generation===generation)fail(error,'decode',null,'asynchronous',{index:ch.cut.index})}
    });
    channels.set(key,ch);
    if(trace)ch.decoder.ondequeue=()=>observeQueue(ch);
    configure(ch,cut,f);
    return ch;
  }
  function configure(ch,cut,f){
    const part=cut.half?2:1;
    ch.decoder.configure({codec:ch.codec,codedWidth:(cut.w?cut.left+cut.w+cut.right:f.w)/part,codedHeight:(cut.top+cut.h+cut.bottom)/part,
      colorSpace:{fullRange:true,matrix:'smpte170m',primaries:'bt709',transfer:'bt709'},optimizeForLatency:true,...(acceleration?{hardwareAcceleration:acceleration}:{})});
  }
  function push(packet,payload){
    if(failed)return false;
    let source='packet';
    try{
      const {id,frame:f}=packet;
      const {index,count,y,h,top=0,bottom=0,run,x,w,left=0,right=0,atlas,half}=f.shard;
      valid(integer(id)&&Number.isSafeInteger(id*1000)&&id===f.frame&&id>=0&&integer(run),'invalid frame tag');
      valid(integer(index)&&integer(count)&&count>=1&&count<=32&&index>=0&&index<count,'invalid shard index');
      valid(integer(f.w)&&integer(f.h)&&f.w>0&&f.h>0&&integer(y)&&integer(h)&&integer(top)&&integer(bottom)&&
        top>=0&&bottom>=0&&y>=0&&h>0&&y+h<=f.h,'invalid band geometry');
      if(layout&&epoch!==packet.epoch){stats.stale++;return false}
      if(layout&&run<layout.run){stats.stale++;return false}
      if(layout&&run!==layout.run)unclog();
      if(!layout){
        layout={run,w:f.w,h:f.h,count,packed:atlas!==undefined};
        useLayers=canLayer&&!layout.packed;
        stats.mode=useLayers?'layers':'canvas';
        epoch=packet.epoch;stats.run=run;stats.count=count;
      }
      valid(layout.w===f.w&&layout.h===f.h&&layout.count===count,'layout changed inside a run');
      valid(layout.packed===(atlas!==undefined),'mixed packed and plain surfaces');
      const cut={index,count,y,h,top,bottom,run};
      if(w!==undefined||x!==undefined||left||right){
        valid([x,w,left,right].every(integer)&&x>=0&&w>0&&x+w<=f.w&&left>=0&&right>=0&&
          left<=x&&x+w+right<=f.w&&top<=y&&y+h+bottom<=f.h,'invalid column geometry');
        Object.assign(cut,{x,w,left,right});
        if(half!==undefined){
          valid(half===1&&!useLayers&&!canLayer&&!atlas&&f.w===1920&&f.h===1080&&[x,w,y,left,right,top].every(k=>k%32===0)&&
            (h%32===0||y+h===1080)&&bottom%4===0&&w>=128&&h>=128,'invalid half strip');
          cut.half=1;
        }
      }
      if(layout.packed){
        valid(Array.isArray(atlas)&&atlas.length>=2&&atlas.length<=8&&x===0&&y===0&&w>0&&
          !left&&!right&&!top&&!bottom,'invalid packed surface');
        let edge=0;
        for(const patch of atlas){
          valid(Array.isArray(patch)&&patch.length===6&&patch.every(integer),'invalid patch');
          const [px,py,pw,ph,u,v]=patch;
          valid(px>=0&&py>=0&&pw>0&&ph>0&&px+pw<=f.w&&py+ph<=f.h&&u>=0&&v>=edge&&u+pw<=w&&v+ph<=h,'invalid patch geometry');
          edge=v+ph;
        }
        cut.atlas=atlas;
      }
      const bank=f.shard.bank??0;
      valid(bank===0||bank===1,'invalid camera bank');
      const stream=32*bank+index;
      source='decode';
      const ch=channels.get(stream)||openChannel(cut,packet,stream);
      if(id<=ch.last){countRef('duplicates',stream);return false}
      if(!checkRef(ch,{packet},false))return false;
      source='packet';
      let move=false;
      if(resizeRegions&&resizeRun===run&&!useLayers&&!atlas&&cut.w&&ch.cut.w&&f.key&&(layout.count===6||layout.count===12||layout.count===24)&&
        layout.w===1920&&layout.h===1080){
        // A reconfiguration is ordered after any already submitted chunks.
        // Never reset the decoder or release a preceding member here.
        valid(x%16===0&&w%16===0&&y%16===0&&(h%16===0||y+h===1080)&&w>=64&&h>=64&&
          left%16===0&&right%16===0&&top%16===0&&bottom%2===0&&
          Math.max(top,left,right,bottom)<=64,'invalid resize geometry');
        move=['x','w','left','right','y','h','top','bottom','half'].some(k=>ch.cut[k]!==cut[k]);
      }else if(movingColumns&&!useLayers&&!atlas&&cut.w&&ch.cut.w){
        // A different crop is safe only when the encoded reference plane
        // stays fixed. The complete-picture coverage test still applies.
        const base=ch.cut;
        valid(['y','h','top','bottom','half'].every(k=>base[k]===cut[k])&&
          base.x-base.left===cut.x-cut.left&&
          base.x+base.w+base.right===cut.x+cut.w+cut.right&&
          !(cut.x%16||cut.w%16||cut.left%16||cut.right%16),'worker plane changed inside a run');
      }else valid(['x','w','left','right','y','h','top','bottom','half'].every(k=>ch.cut[k]===cut[k]),'worker cut changed inside a run');
      if(atlas)valid(JSON.stringify(ch.cut.atlas)===JSON.stringify(atlas),'patch layout changed inside a run');
      valid(ch.last>=0||f.key,'missing initial keyframe');
      valid(ch.waiting.size<MAX_WAITING,'decoder backlog');
      valid(ch.codec===(f.avc||'avc1.42C02A'),'H.264 profile changed');
      if(move){
        configure(ch,cut,f);
        ch.cut=cut;
        stats.reconfigured++;
      }
      ch.last=id;
      if(!index)lastFull=f;
      if(!Number.isFinite(packet.started))packet.started=performance.now();
      const member={packet,cut,bitmap:null,channel:ch,after:false,checkOutput:referenceRun===run};
      let skipPicture=false;
      if(!independent&&!rolling&&id>watermark){
        // A submitted key makes an absent older slot impossible: ch.last
        // rejects it. Keep queued members until the decoder chooses an output.
        const newestKey=layout.newestKey??=[-1,-1];
        if(f.key){
          newestKey[bank]=Math.max(newestKey[bank],id);
          for(const old of pictures.values()){
            if(old.bank===bank&&old.id<id&&old.all&&old.need===old.members.length&&
               !old.members[index]){
              stats.dropped++;release(old);
            }
          }
        }
        // A late sibling cannot start a picture behind a required key in
        // its bank. Still decode and credit it. Other banks keep their place.
        skipPicture=id<newestKey[bank]&&!pictures.has(id);
      }
      if(id>watermark&&!skipPicture){
        let pic=pictures.get(id);
        if(!pic){
          pic={id,bank,w:f.w,h:f.h,me:f.me,seq:f.seq,t:f.t,batch:f.batch,members:new Array(count),ready:0,came:0,timer:0,expired:false,part:false,generation,
            need:count,all:true};
          pictures.set(id,pic);
        }
        valid(pic.seq===f.seq&&pic.t===f.t&&pic.batch===f.batch&&pic.me===f.me,'conflicting camera tags');
        // The first strip may be a compact header. Both header formats
        // preserve these numbers exactly, including the body-relative position.
        const eye=pic.eye??(pic.eye=viewOf(f));
        if(eye.tanHalf!==undefined||f.tanHalf!==undefined||
           eye.pos!==undefined||f.pos!==undefined||eye.forward!==undefined||f.forward!==undefined||
           eye.up!==undefined||f.up!==undefined||eye.right!==undefined||f.right!==undefined){
          valid(Number.isFinite(f.tanHalf)&&f.tanHalf>0&&eye.tanHalf===f.tanHalf,'conflicting projection');
          for(const axis of ['pos','forward','up','right']){
            const a=eye[axis],b=f[axis];
            valid(Array.isArray(a)&&Array.isArray(b)&&a.length===3&&b.length===3&&
              Number.isFinite(b[0])&&Number.isFinite(b[1])&&Number.isFinite(b[2])&&
              a[0]===b[0]&&a[1]===b[1]&&a[2]===b[2],'conflicting camera pose');
          }
        }
        valid(pic.bank===bank&&!pic.members[index],'conflicting camera banks');
        if(move&&!rolling&&!independent)overlaps.arm();
        pic.members[index]=member;member.after=pic.expired;      // came after the wait: the picture does not wait for it any more
        if(++pic.came===enough(pic)){
          pic.halfAt=performance.now();
          if(!pic.all)pic.timer=setTimeout(()=>expire(pic),PATIENCE);
        }
        if(pictures.size>MAX_CAMERAS){
          watermark=Math.min(...pictures.keys());
          stats.dropped++;release(pictures.get(watermark));
        }
      }
      source='decode';
      payload=light.read(packet,payload);
      const chunk=new EncodedVideoChunk({type:f.key?'key':'delta',timestamp:id*1000,data:payload});
      if(trace){
        const prior=ch.waiting.size,queue=ch.decoder.decodeQueueSize??null;
        trace.peakPrior=Math.max(trace.peakPrior,prior);
        trace.peakQueue=Math.max(trace.peakQueue,queue??0);
        trace.calls++;
        member.trace={prior,queue,first:ch.lastConfigured==null,reconfigured:move,
          bank,overlapMs:trace.drawMs,dequeueMs:null};
        ch.lastConfigured=id;
        // One nonblocking timer for a burst of submissions. Its delay
        // bounds what a subsequent task on this thread can observe.
        if(!probe){
          const begin=performance.now();
          probe=setTimeout(()=>{probe=0;trace.loopMs=performance.now()-begin},0);
        }
      }
      if(!ch.waiting.size)ch.movedAt=performance.now();
      ch.waiting.set(chunk.timestamp,member);serving.add(ch);
      stats.received++;
      member.queuedAt=performance.now();
      ch.decoder.decode(chunk);
      if(trace)member.trace.submitMs=performance.now()-member.queuedAt;
      return true;
    }catch(error){fail(error,source,packet,'push');return false}
  }
  function setAcceleration(preference){
    if(preference===acceleration)return;
    acceleration=preference;
    reset();
  }
  const permitResize=run=>{resizeRun=integer(run)?run:null};
  // The presentation clock can lag pixels already mounted by advance().
  // A cumulative patch count cannot say when the front is coherent again.
  function frontFrame(){
    if(front?.generation!==generation)return null;
    if(immediateFront()&&newest>stats.frame)return null;
    const g=front.grid,id=stats.frame;
    // The logical presentation can contain older regions. A late
    // output can also reach the front before the next swap.
    if(!g&&!independent&&!rolling&&!useLayers&&!layout?.packed&&front.stamp){
      if(front.coherent===null){
        const a=front.stamp;
        front.coherent=true;
        for(let i=0;i<a.length;i++)if(a[i]!==id){front.coherent=false;break}
      }
      if(!front.coherent)return null;
    }
    return !g||g.id===id&&g.latest===id&&g.ids.every(v=>v===id)?id:null;
  }
  // Copy the currently mounted surface on demand, in source pixels. Layout
  // rectangles are CSS-scaled and cropped, so use the decoder cuts instead.
  function copyShown(dest,w,h){
    if(!front?.node?.isConnected||front.w!==w||front.h!==h)
      throw Error('View changed');
    if(!edges.copy(dest,w,h,front.node))for(let i=0;i<front.canvases.length;i++){
      const cut=front.cuts[i];
      dest.drawImage(front.canvases[i],cut.x||0,cut.y);
    }
    light.copy(dest,w,h);
  }
  return {readLight:light.read,showLight:(p,anchor)=>light.whole(p,edges.whole(p,anchor)),
    clearLight:()=>{edges.clear();light.clear()},copyLight:(dest,w,h)=>{edges.copy(dest,w,h,null);light.copy(dest,w,h)},
    between,push,reset,hide,copyShown,setAcceleration,permitResize,strips:()=>front?.views??null,stats:()=>({...stats,overlap:overlaps.counts(),light:light.stats(),aa:edges.stats(),...(between?{between:between.stats()}:null),late:{...late,waits:late.waits.slice(),slowest:late.slowest.slice(),strips:front?.views?.map(v=>v?.frame??-1)??null},...(rgba?{rgba:{...rgba}}:{}),fragments:rolling||independent?fragments:null,
    refs:{...refs,parts:Object.fromEntries(Object.entries(refs.parts).map(([k,v])=>[k,{...v}]))},
    ...(independent?{newest,claims:claims.length}:null),pending:pictures.size,staged:staged.size,
    ...(trace?{decoder:{...trace,contexts:channels.size,preference:acceleration??'no-preference'}}:null),
    heldImages:0,heldPixels:0,slowCopies:0,frontFrame:frontFrame(),waiting:[...channels.values()].map(ch=>ch.waiting.size)})};
};
})();

// ---- Pictures in between (turning). Between two drawn pictures the newest drawn ones are turned to where the player looks now, on every refresh the graphics card can follow.
// Around one eye point this is exact for near and far without distances; a step of the eye is not corrected here. Always from pictures as they were drawn, sampled once, at full size.
// Moved pictures are never counted as drawn ones (stats: moved apart from shown). At rest, with a whole picture in front, nothing of this is visible: the drawn picture itself is shown.
;(()=>{
'use strict';
const KEEP=4,TURN=1.45,TILT=1.35;      // pictures kept; radians per second of a held arrow key, as in flight.mjs
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
const unit=a=>{const l=Math.hypot(a[0],a[1],a[2])||1;return [a[0]/l,a[1]/l,a[2]/l]};
const spin=(v,k,a)=>{const c=Math.cos(a),s=Math.sin(a),d=dot(k,v)*(1-c),x=cross(k,v);return [v[0]*c+x[0]*s+k[0]*d,v[1]*c+x[1]*s+k[1]*d,v[2]*c+x[2]*s+k[2]*d]};
// Pictures of one place lend to one another. How far the eye went between them is no reason to leave a strip unturned: turned is always nearer to the truth than standing still.
const ground=f=>(f.sector??'')+'|'+(f.deck?'deck':'')+'|'+(f.following??'');
const good=v=>Array.isArray(v)&&v.length===3&&v.every(Number.isFinite);
// Three rows: a direction in the camera now (right, up, ahead) in the axes of an older camera.
function link(now,old){const o=[old.right,old.up,old.forward],n=[now.right,now.up,now.forward];return o.map(a=>n.map(b=>dot(a,b)))}
// Where the player looks now: the newest picture's camera plus every look the server had not yet used for it, and the arrow keys held since.
function look(){
  const queue=[],log=[{at:0,yaw:0,tilt:0,a:0,b:0}],offsets=[],room=[0,0];let roomAt=0,behind=0;
  let frame=null,from=0,axis=null;
  const sum=at=>{let i=log.length-1;while(i>0&&log[i].at>at)i--;const e=log[i],t=Math.max(0,at-e.at)/1000;return [e.yaw+e.a*t,e.tilt+e.b*t]};
  return {
    input(seq,dx,dy){if(dx||dy){queue.push([seq,dx,dy]);if(queue.length>512)queue.shift()}},
    keys(at,a,b){const e=log.at(-1);if(e.a===a&&e.b===b)return;const [yaw,tilt]=sum(at);log.push({at,yaw,tilt,a,b});if(log.length>64)log.shift()},
    // captured: the server's clock of the picture, ms; sent: when the newest input in it left this page
    see(f,captured,sent){
      while(queue.length&&queue[0][0]<=f.seq)queue.shift();
      if(frame&&(f.mode==='habitat'||f.sector!=null)){
        const s=['right','up','forward'].reduce((a,k)=>{const c=cross(frame[k],f[k]);return [a[0]+c[0],a[1]+c[1],a[2]+c[2]]},[0,0,0]),l=Math.hypot(...s)/2;
        if(l>.01){let a=unit(s);if(dot(a,f.up)<0)a=a.map(v=>-v);if(dot(a,f.up)>.4&&Math.abs(dot(a,f.right))<.03)axis=a}
      }else axis=null;
      if(Number.isFinite(captured)&&Number.isFinite(sent)){offsets.push(sent-captured);if(offsets.length>40)offsets.shift();from=captured+Math.max(...offsets)}else from=0;
      frame=f;
    },
    // The axis a sideways look turns about: the vertical where the horizon is held level, else the camera's own up.
    behind:()=>behind,
    camera(now,dx,dy,reach){
      const f=frame;if(!f)return null;
      let yaw=0,tilt=0;
      if(!(f.zoom>1.01)){
        yaw=dx;tilt=dy;for(const [,a,b] of queue){yaw+=a;tilt+=b}
        if(from){const a=sum(now),b=sum(Math.min(now,from));yaw+=a[0]-b[0];tilt+=a[1]-b[1]}
      }
      if(!yaw&&!tilt){behind=0;return f}
      let k=f.up;const body=f.sector==null&&f.bodies?.find(b=>b.id===f.near);
      if(body&&good(body.pos)){const n=unit([0,1,2].map(i=>f.pos[i]-body.pos[i]));if(Math.abs(dot(n,f.right))<.01&&dot(n,f.up)>.2)k=n}
      else if(axis&&Math.abs(dot(axis,f.right))<.03&&dot(axis,f.up)>.2)k=axis;
      // The view follows the hand as far as pictures lie on that side, the sharp one or patches of the surround. Where nothing lies it levels off: at most a quarter of the screen past the last one. (atan(t)-atan(t/2): the turn that uncovers a quarter.) The room grows and shrinks at 4 rad/s, so that a patch that comes or goes moves nothing by a jump.
      const step=4*Math.min(.1,Math.max(0,(now-roomAt)/1000));roomAt=now;
      const soft=(x,t,i,axis)=>{const quarter=Math.atan(t)-Math.atan(t/2),free=Math.abs(x)>.3*quarter&&reach?reach(f,axis,Math.sign(x),Math.atan(t)):room[i];
        room[i]+=Math.max(-step,Math.min(step,free-room[i]));const most=quarter+room[i];return x/Math.pow(1+Math.pow(x/most,4),.25)};
      const wantYaw=yaw,wantTilt=tilt;
      yaw=soft(yaw,f.tanHalf*(f.w>0&&f.h>0?f.w/f.h:16/9),0,k);tilt=soft(tilt,f.tanHalf,1,unit(cross(f.up,f.forward)));behind=Math.hypot(wantYaw-yaw,wantTilt-tilt)*180/Math.PI;
      let a=spin(f.forward,k,yaw),u=spin(f.up,k,yaw);const r=unit(cross(u,a));
      a=unit(spin(a,r,tilt));u=unit(cross(a,r));
      return {...f,forward:a,up:u,right:r};
    },
    reset(){queue.length=0;frame=axis=null;from=0;offsets.length=0;room[0]=room[1]=behind=0;log.splice(0,log.length,{at:0,yaw:0,tilt:0,a:0,b:0})}
  };
}
const HEAD='#version 300 es\nprecision highp float;precision highp int;\n';
const VERTEX=HEAD+'void main(){vec2 p=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);gl_Position=vec4(p,0.,1.);}';
const FRAGMENT=HEAD+`uniform sampler2D c0,c1,c2,c3,m0,m1,m2,m3;uniform mat3 turn[4];uniform float focal[4];uniform int count;uniform vec2 size;uniform float tanNow,rim;uniform sampler2D edge;uniform int fresh;uniform mat3 world;uniform float evening;uniform samplerCube far,alive;out vec4 color;
vec3 sharp(sampler2D c,vec2 p){                                   // cubic, a = -1, in five smooth reads (the curve of smooth-r7)
  vec2 s=p-.5,i=floor(s)+.5,f=s-i+.5;vec2 a=f*(-1.+f*(2.-f)),b=1.+f*f*(-2.+f),e=f*(1.+f*(1.-f)),g=f*f*(f-1.),m=b+e,o=i+e/m;
  vec2 l=(i-1.)/size,h=(i+2.)/size,q=o/size;
  vec3 v=textureLod(c,vec2(q.x,l.y),0.).rgb*m.x*a.y+textureLod(c,vec2(l.x,q.y),0.).rgb*a.x*m.y+textureLod(c,q,0.).rgb*m.x*m.y+textureLod(c,vec2(h.x,q.y),0.).rgb*g.x*m.y+textureLod(c,vec2(q.x,h.y),0.).rgb*m.x*g.y;
  float w=m.x*a.y+a.x*m.y+m.x*m.y+g.x*m.y+m.x*g.y;return clamp(v/w,0.,1.);
}
bool there(sampler2D m,vec2 p){return texelFetch(m,ivec2(p)/8,0).r>.5;}
// room 2: also what the smooth reads touch must be this picture's own, so that no line of foreign pixels stands along a strip.
bool find(int k,sampler2D m,vec3 ray,float room,out vec2 p){
  vec3 q=ray*turn[k];if(q.z<=1e-4)return false;                  // rows: right, up, ahead of that picture
  p=.5*size+focal[k]*vec2(q.x,-q.y)/q.z;
  if(p.x<.5||p.y<.5||p.x>size.x-.5||p.y>size.y-.5)return false;
  if(!there(m,p))return false;if(room==0.)return true;
  vec2 a=max(p-room,vec2(0)),b=min(p+room,size-1.);
  return there(m,a)&&there(m,b)&&there(m,vec2(a.x,b.y))&&there(m,vec2(b.x,a.y));
}
// Unknown sides: no shapes and no copy, only the mean colour around this height, taken wide (96 reads over half the newest picture and a third of its height). Every pixel reads other places, so that no line can show.
vec3 calm(vec2 at,vec3 ray){
  vec3 q=ray*turn[0],s=vec3(0);vec2 raw=.5*size+focal[0]*vec2(q.x,-q.y)/max(q.z,.05),e=clamp(raw,vec2(8.),size-8.);float way=raw.x>.5*size.x?-1.:1.,w=0.;
  float r=fract(52.9829189*fract(dot(floor(at),vec2(.06711056,.00583715)))),o=fract(r*7.13+.37);
  for(int i=0;i<96;i++){float u=(float(i)+o)/96.,j=fract(float(i)*.61803+r)*2.-1.;vec2 p=clamp(vec2(e.x+way*.5*size.x*u,e.y+.17*size.y*j),vec2(1.),size-1.);
    if(there(m0,p)){float g=exp(-1.2*u)*(1.-j*j);s+=g*textureLod(c0,p/size,0.).rgb;w+=g;}}
  return w>0.?s/w:textureLod(c0,at/size,0.).rgb;
}
// The surround in this direction: rgb, evened to the brightness of the sharp picture, and how surely something lies there.
vec4 around(vec3 ray){vec3 d=world*ray;vec4 c=textureLod(far,d,0.);float a=c.a*textureLod(alive,d,0.).r;return c.a>.004?vec4(min(c.rgb/c.a*evening,1.),smoothstep(0.,1.,a)):vec4(0);}
#define TRY(k,c,m,room,read) if(k>=from&&k<to&&find(k,m,ray,room,p)){v=read;return true;}
bool drawn(vec3 ray,int from,int to,out vec3 v){
  vec2 p;v=vec3(0);
  TRY(0,c0,m0,2.,sharp(c0,p)) TRY(1,c1,m1,2.,sharp(c1,p)) TRY(2,c2,m2,2.,sharp(c2,p)) TRY(3,c3,m3,2.,sharp(c3,p))
  TRY(0,c0,m0,0.,textureLod(c0,p/size,0.).rgb) TRY(1,c1,m1,0.,textureLod(c1,p/size,0.).rgb) TRY(2,c2,m2,0.,textureLod(c2,p/size,0.).rgb) TRY(3,c3,m3,0.,textureLod(c3,p/size,0.).rgb)
  return false;
}
void main(){
  vec2 at=vec2(gl_FragCoord.x,size.y-gl_FragCoord.y),d=(at-.5*size)*2.*tanNow/size.y;vec3 ray=vec3(d.x,-d.y,1.),v;
  bool ok=drawn(ray,0,fresh,v);float n=0.;if(ok){n=1.;if(rim>0.){n=textureLod(edge,at/size,0.).r;}}
  if(n<.996){                                                      // the sharp pictures end here: the surround behind them, then an older sharp one, then plain colours
    vec4 a=around(ray);vec3 u=a.rgb;
    if(a.a<.996){vec3 o;if(!drawn(ray,fresh,count,o))o=calm(at,ray);u=mix(o,u,a.a);}
    v=mix(u,v,n);
  }
  color=vec4(v,1.);
}`;
function create({document}){
  const eye=look(),shares={sharp:0,coarse:0,none:0,n:0,none10:0,noneMost:0,behind:0,behindMost:0},stats={moved:0,shown:0,waits:0,errors:0,lost:0,pieces:0,layers:0,turned:0,holes:0,checked:0,unturned:0,unturnedPictures:0,drawnOut:0,drawnOutMost:0,ms:0,jumps:0},missing=new Map;
  let edge=null;const EX=96,EY=54,ER=3,EB=1,known=new Float32Array(EX*EY),half=new Float32Array(EX*EY),faded=new Uint8Array(EX*EY);
  let far=null,alive=null,source=null,sourceW=0,sourceH=0,target=null,main=null,inlay=null,into=null,evening=1,wanted=1,eveningAt=0,checkedAt=0,waiting=new Map,newestOf=new Map,early=[],fresh_=1,canvas=null,gl=null,uniforms=null,w=0,h=0,layers=[],spare=[],fence=null,dirty=false,fresh=false,view=null,visible=false,last='',times=[],proven=-1,painted=null,sentAt=0,slow=0,unready=0;
  function start(){
    canvas=document.createElement('canvas');
    canvas.style.cssText='position:absolute;inset:0;width:100%;height:100%;display:none;object-fit:cover;pointer-events:none';
    gl=canvas.getContext('webgl2',{failIfMajorPerformanceCaveat:true,alpha:false,antialias:false,depth:false,stencil:false,powerPreference:'high-performance'});
    if(!gl){stats.why='no graphics card: pictures stand as they were drawn';return false}      // computed by the processor this drawing would hold the whole page back
    const info=gl.getExtension('WEBGL_debug_renderer_info'),name=info?String(gl.getParameter(info.UNMASKED_RENDERER_WEBGL)):'';stats.card=name.slice(0,80);
    if(/swiftshader|llvmpipe|softpipe|software|basic render/i.test(name)){stats.why='no graphics card: pictures stand as they were drawn';gl.getExtension('WEBGL_lose_context')?.loseContext();gl=null;return false}
    canvas.addEventListener('webglcontextlost',e=>{e.preventDefault();stats.lost++;conceal();gl=uniforms=null;layers=[];spare=[];fence=null;w=h=0;far=null;empty()});
    canvas.addEventListener('webglcontextrestored',()=>{gl=canvas.getContext('webgl2');build()});
    return build();
  }
  function build(){
    const program=gl.createProgram();
    for(const [type,source] of [[gl.VERTEX_SHADER,VERTEX],[gl.FRAGMENT_SHADER,FRAGMENT]]){const s=gl.createShader(type);gl.shaderSource(s,source);gl.compileShader(s);gl.attachShader(program,s)}
    gl.linkProgram(program);
    if(!gl.getProgramParameter(program,gl.LINK_STATUS)){stats.errors++;stats.why=gl.getShaderInfoLog(gl.getAttachedShaders(program)[1])||gl.getProgramInfoLog(program);gl=null;return false}
    gl.useProgram(program);gl.bindVertexArray(gl.createVertexArray());gl.pixelStorei(gl.UNPACK_ALIGNMENT,1);
    const u=n=>gl.getUniformLocation(program,n);uniforms={turn:u('turn'),focal:u('focal'),count:u('count'),size:u('size'),tanNow:u('tanNow'),rim:u('rim'),fresh:u('fresh'),world:u('world'),evening:u('evening')};gl.uniform1i(u('edge'),14);gl.uniform1i(u('far'),13);gl.uniform1i(u('alive'),12);edge=null;main=program;sphere();
    for(let k=0;k<KEEP;k++){gl.uniform1i(u('c'+k),2*k);gl.uniform1i(u('m'+k),2*k+1)}
    return true;
  }
  const texture=(format,a,b,filter)=>{const t=gl.createTexture();gl.activeTexture(gl.TEXTURE15);gl.bindTexture(gl.TEXTURE_2D,t);gl.texStorage2D(gl.TEXTURE_2D,1,format,a,b);
    for(const [k,v] of [[gl.TEXTURE_MIN_FILTER,filter],[gl.TEXTURE_MAG_FILTER,filter],[gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE],[gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE]])gl.texParameteri(gl.TEXTURE_2D,k,v);return t};
  function drop(){for(const l of [...layers,...spare]){gl?.deleteTexture(l.color);gl?.deleteTexture(l.mask)}layers=[];spare=[]}
  function load(t,source){gl.activeTexture(gl.TEXTURE15);gl.bindTexture(gl.TEXTURE_2D,t);gl.texSubImage2D(gl.TEXTURE_2D,0,0,0,gl.RGBA,gl.UNSIGNED_BYTE,source)}
  function mask(l){gl.activeTexture(gl.TEXTURE15);gl.bindTexture(gl.TEXTURE_2D,l.mask);gl.texSubImage2D(gl.TEXTURE_2D,0,0,0,l.gw,l.gh,gl.RED,gl.UNSIGNED_BYTE,l.valid);l.whole=l.valid.every(v=>v===255)}
  function conceal(){if(canvas)canvas.style.display='none';visible=false;last=''}
  // Places the gateway says it had no content for: {frame, cells}, cell = row * 60 + column, 32 x 8 pixels in 1920 x 1080. They count as not drawn: an older picture lends there, and they lend to none.
  function pierce(l){
    const cells=missing.get(l.frame);if(!cells||l.gw!==240||l.gh!==135)return;
    for(const c of cells)if(c>=0&&c<8100){const o=(c/60|0)*240+(c%60)*4;l.valid.fill(0,o,o+4)}
  }
  function holes(m){
    if(!m||!Number.isInteger(m.frame)||!Array.isArray(m.cells))return;
    const cells=m.cells.filter(Number.isInteger),had=missing.get(m.frame);stats.holes+=cells.length;
    missing.set(m.frame,had?had.concat(cells):cells);while(missing.size>16)missing.delete(missing.keys().next().value);
    const l=layers.find(l=>l.frame===m.frame);if(l&&gl){pierce(l);mask(l);last='';fresh=true}
  }
  // The proof, once per picture, every 32 pixels, by the same steps as the shader: unturned = places left with the newest picture's own filling (copied without being turned); drawnOut = places no kept picture looked at.
  function check(turn,focal){
    let left=0,out=0;const n=layers.length,z=2*view.tanHalf/h,at=(l,x,y)=>l.valid[(y>>3)*l.gw+(x>>3)]>0;
    for(let y=16;y<h;y+=32)for(let x=16;x<w;x+=32){
      const a=(x-w/2)*z,b=(h/2-y)*z,p=[];let ok=false;
      for(let k=0;k<n&&!ok;k++){const m=9*k,q=turn[m+6]*a+turn[m+7]*b+turn[m+8],d=Math.max(q,1e-3);
        const px=w/2+focal[k]*(turn[m]*a+turn[m+1]*b+turn[m+2])/d,py=h/2-focal[k]*(turn[m+3]*a+turn[m+4]*b+turn[m+5])/d,inside=q>1e-3&&px>=.5&&py>=.5&&px<=w-.5&&py<=h-.5;
        p.push([Math.min(w-.5,Math.max(.5,px)),Math.min(h-.5,Math.max(.5,py))]);ok=inside&&at(layers[k],px,py)}
      if(ok)continue;out++;
      if(p.some((c,k)=>at(layers[k],...c)))continue;
      left++;
    }
    stats.checked++;stats.unturned+=left;stats.drawnOut+=out;stats.places=(w/32|0)*Math.round(h/32);stats.drawnOutMost=Math.max(stats.drawnOutMost,out);if(left)stats.unturnedPictures++;
  }
  // The surround: one map of all directions (a cube, axes of the world), into which every coarse picture is drawn once, the newest on top, its outer rim blended over some degrees. So turning on adds to what is known, and a view costs one reading a pixel however many came.
  // A part of it goes with another place or mode, after a jump, after 10 s, and on foot once the eye is 12 m away. (Without distances a near thing stands wrong by then; a real picture is still nearer to the truth than plain colours.)
  const METRE=1e-6,SIDE=768,GRID=16,PARTS=6*GRID*GRID,home=f=>ground(f)+'|'+(f.mode??'');
  const away=(p,f)=>Math.hypot(p.pos[0]-f.pos[0],p.pos[1]-f.pos[1],p.pos[2]-f.pos[2]);
  // Direction of a place on a side of the cube, s and t from -1 to 1, as the card counts them; and back.
  const FACE=[(s,t)=>[1,-t,-s],(s,t)=>[-1,-t,s],(s,t)=>[s,1,t],(s,t)=>[s,-1,-t],(s,t)=>[s,-t,1],(s,t)=>[-s,-t,-1]];
  const cell=d=>{const [x,y,z]=d,a=Math.abs(x),e=Math.abs(y),c=Math.abs(z);let f,s,t,m;if(a>=e&&a>=c){m=a;f=x>0?0:1;s=x>0?-z:z;t=-y}else if(e>=c){m=e;f=y>0?2:3;s=x;t=y>0?z:-z}else{m=c;f=z>0?4:5;s=z>0?x:-x;t=-y}
    const g=v=>Math.min(GRID-1,(v/m+1)/2*GRID|0);return (f*GRID+g(t))*GRID+g(s)};
  const toward=[],seen=new Uint8Array(PARTS),lively=new Uint8Array(PARTS),light=new Float32Array(PARTS),cameAt=new Float64Array(PARTS),cameFrom=new Array(PARTS).fill(null);
  for(let i=0;i<PARTS;i++)toward.push(unit(FACE[i/GRID/GRID|0](((i%GRID)+.5)/GRID*2-1,((i/GRID|0)%GRID+.5)/GRID*2-1)));
  const small=(()=>{let x=null;return ()=>x??=new OffscreenCanvas(96,64).getContext('2d',{willReadFrequently:true})})();
  function empty(){seen.fill(0);lively.fill(0);cameFrom.fill(null);waiting.clear();newestOf.clear();evening=wanted=1;checkedAt=0;
    if(gl&&target){gl.bindFramebuffer(gl.FRAMEBUFFER,target);gl.disable(gl.SCISSOR_TEST);gl.clearColor(0,0,0,0);for(let f=0;f<6;f++){gl.framebufferTexture2D(gl.FRAMEBUFFER,gl.COLOR_ATTACHMENT0,gl.TEXTURE_CUBE_MAP_POSITIVE_X+f,far,0);gl.clear(gl.COLOR_BUFFER_BIT)}gl.bindFramebuffer(gl.FRAMEBUFFER,null);tellAlive()}}
  function tellAlive(){gl.activeTexture(gl.TEXTURE12);gl.bindTexture(gl.TEXTURE_CUBE_MAP,alive);for(let f=0;f<6;f++)gl.texSubImage2D(gl.TEXTURE_CUBE_MAP_POSITIVE_X+f,0,0,0,GRID,GRID,gl.RED,gl.UNSIGNED_BYTE,lively,f*GRID*GRID)}
  // Built with the drawing itself (start, and again after a lost graphics context).
  function sphere(){
    const cube=(unitOf,format,n,name)=>{const t=gl.createTexture();gl.activeTexture(unitOf);gl.bindTexture(gl.TEXTURE_CUBE_MAP,t);gl.texStorage2D(gl.TEXTURE_CUBE_MAP,1,format,n,n);
      for(const [k,v] of [[gl.TEXTURE_MIN_FILTER,gl.LINEAR],[gl.TEXTURE_MAG_FILTER,gl.LINEAR],[gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE],[gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE]])gl.texParameteri(gl.TEXTURE_CUBE_MAP,k,v);return t};
    far=cube(gl.TEXTURE13,gl.RGBA8,SIDE);alive=cube(gl.TEXTURE12,gl.R8,GRID);source=null;sourceW=sourceH=0;target=gl.createFramebuffer();
    const p=gl.createProgram();
    for(const [type,text] of [[gl.VERTEX_SHADER,VERTEX],[gl.FRAGMENT_SHADER,HEAD+`uniform sampler2D piece;uniform mat3 face,cam;uniform vec4 part,form;uniform vec2 full;out vec4 color;
vec3 broad(vec2 uv){                                                // its own points, a little sharpened (cubic, a = -0.5, in five smooth reads); never brighter or darker than the four points around, so that no edges are drawn
  vec2 z=vec2(textureSize(piece,0)),s=uv*z-.5,i=floor(s)+.5,f=s-i+.5,a=f*(-.5+f*(1.-.5*f)),b=1.+f*f*(-2.5+1.5*f),e=f*(.5+f*(2.-1.5*f)),g=f*f*(-.5+.5*f),m=b+e,lo=.5/z,hi=full-.5/z;
  vec2 o=clamp((i+e/m)/z,lo,hi),l=clamp((i-1.)/z,lo,hi),h=clamp((i+2.)/z,lo,hi),p=clamp(i/z,lo,hi),q=clamp((i+1.)/z,lo,hi);
  vec3 v=textureLod(piece,vec2(o.x,l.y),0.).rgb*m.x*a.y+textureLod(piece,vec2(l.x,o.y),0.).rgb*a.x*m.y+textureLod(piece,o,0.).rgb*m.x*m.y+textureLod(piece,vec2(h.x,o.y),0.).rgb*g.x*m.y+textureLod(piece,vec2(o.x,h.y),0.).rgb*m.x*g.y;
  vec3 A=textureLod(piece,p,0.).rgb,B=textureLod(piece,vec2(q.x,p.y),0.).rgb,C=textureLod(piece,vec2(p.x,q.y),0.).rgb,D=textureLod(piece,q,0.).rgb;
  return clamp(v/(m.x*a.y+a.x*m.y+m.x*m.y+g.x*m.y+m.x*g.y),min(min(A,B),min(C,D)),max(max(A,B),max(C,D)));
}
// part: tangents of the half angles, tangent of the middle height, brightness. form: whether top and bottom are outer rims; else the next band follows there and overlaps by a few rows.
void main(){
  vec3 q=(face*vec3(gl_FragCoord.xy/${SIDE}.*2.-1.,1.))*cam;if(q.z<=.05)discard;
  vec2 e=vec2(q.x/q.z,q.y/q.z-part.z)/part.xy;float a=1.-abs(e.x),o=1.-e.y,u=1.+e.y;if(min(a,min(o,u))<=0.)discard;
  float n=smoothstep(0.,.1,a)*(form.x>0.?smoothstep(0.,.2,o):smoothstep(0.,.06,o))*(form.y>0.?smoothstep(0.,.2,u):1.);
  color=vec4(min(broad(vec2(.5+.5*e.x,.5-.5*e.y)*full)*part.w,1.),1.)*n;
}`]]){const s=gl.createShader(type);gl.shaderSource(s,text);gl.compileShader(s);gl.attachShader(p,s)}
    gl.linkProgram(p);if(!gl.getProgramParameter(p,gl.LINK_STATUS)){stats.errors++;stats.why='surround: '+(gl.getShaderInfoLog(gl.getAttachedShaders(p)[1])||gl.getProgramInfoLog(p))}
    gl.useProgram(p);const u=n=>gl.getUniformLocation(p,n);into={face:u('face'),cam:u('cam'),part:u('part'),form:u('form'),full:u('full')};gl.uniform1i(u('piece'),11);inlay=p;gl.useProgram(main);empty();
  }
  // Pieces of one picture come together within moments; they get one brightness and are drawn in at once, after the eighth or 60 ms.
  async function patch(f,bytes){
    let image=null;
    try{
      const y=f.y??0,rows=f.rows??f.h;
      if(f.surround!==1||f.codec!=='jpeg'||!Number.isInteger(f.n)||f.n<0||f.n>=64||!Number.isFinite(f.frame)||![f.pos,f.forward,f.up,f.right].every(good)||!(f.tanHalf>0)||!(f.w>0&&f.h>0&&f.w<=2048&&f.h<=2048&&y>=0&&rows>0&&y+rows<=f.h))return;
      image=await createImageBitmap(new Blob([bytes],{type:'image/jpeg'}));
      if(image.width!==f.w||image.height!==rows){stats.refused=(stats.refused??0)+1;image.close();return}
      // After a change of place or mode the surround may be here before the first sharp picture of the new one: it waits for that, and is not thrown away.
      if(!layers.length||home(f)!==layers[0].home&&f.frame>layers[0].frame){early.push([f,image]);if(early.length>48)early.shift()[1].close();return}
      known_(f,image);
    }catch(e){image?.close();stats.errors++;stats.why=String(e?.message??e).slice(0,200)}
  }
  function waited(){for(const [f,image] of early.splice(0)){if(home(f)===layers[0]?.home)known_(f,image);else image.close()}}
  function known_(f,image){
    try{
      const y=f.y??0,rows=f.rows??f.h;
      if(!gl||!inlay||!layers.length||home(f)!==layers[0].home||(newestOf.get(f.n)??-1)>=f.frame){image.close();return}
      newestOf.set(f.n,f.frame);
      const top=f.tanHalf*(1-2*y/f.h),low=f.tanHalf*(1-2*(y+rows)/f.h),x=small();x.drawImage(image,0,0,96,16);
      const p={image,rows,w:f.w,pos:f.pos,right:f.right,up:f.up,forward:f.forward,x:f.tanHalf*f.w/f.h,y:(top-low)/2,mid:(top+low)/2,over:y===0?1:0,under:y+rows===f.h?1:0,dots:x.getImageData(0,0,96,16).data};
      stats.patches=(stats.patches??0)+1;
      const key=f.frame+'|'+f.forward.map(v=>v.toFixed(4)),g=waiting.get(key);
      if(g){g.pieces.push(p);if(g.pieces.length*rows>=f.h){clearTimeout(g.timer);inlaid(key)}}
      else{waiting.set(key,{pieces:[p],timer:setTimeout(()=>inlaid(key),60)});if(rows>=f.h){clearTimeout(waiting.get(key).timer);inlaid(key)}}
    }catch(e){image?.close();stats.errors++;stats.why=String(e?.message??e).slice(0,200)}
  }
  const inside=(p,d,more)=>{const z=dot(d,p.forward);if(z<=.05)return null;const a=dot(d,p.right)/z/p.x,b=(dot(d,p.up)/z-p.mid)/p.y;return Math.abs(a)<1+more/p.x&&Math.abs(b)<1+more/p.y?[a,b]:null};
  function inlaid(key){
    const g=waiting.get(key);if(!g)return;waiting.delete(key);
    try{
      if(!gl||!layers.length)return;
      const now=performance.now(),ratios=[],own=[];
      for(const p of g.pieces)for(let i=0;i<PARTS;i++){
        const q=inside(p,toward[i],0);if(!q)continue;
        const o=4*(Math.min(15,(.5-.5*q[1])*16|0)*96+Math.min(95,(.5+.5*q[0])*96|0)),v=.3*p.dots[o]+.59*p.dots[o+1]+.11*p.dots[o+2];own.push([i,v]);
        if(seen[i]&&v>12&&light[i]>12)ratios.push(light[i]/v);
      }
      // One factor for the whole picture, so that it stands in the map as bright as what is already there: the middle ratio of all directions both show. The sharp picture's own brightness is reached by one factor for the whole map, eased over some 300 ms.
      ratios.sort((a,b)=>a-b);let gain=ratios.length>=8?ratios[ratios.length>>1]:1/wanted;
      const ahead=dot(g.pieces[0].forward,layers[0].forward)>.7;      // looks where the sharp picture looks: metered the same way
      if(ratios.length>=8&&Math.abs(Math.log(gain*wanted))>.14&&!ahead){stats.uneven=(stats.uneven??0)+1;return}
      if(ahead){
        if(Math.abs(Math.log(gain))>.35){empty();gain=1;stats.anew=(stats.anew??0)+1}      // day has become night: what was known is no use
        wanted=1/gain;
      }
      for(const [i,v] of own)light[i]=v*gain;
      gl.useProgram(inlay);gl.bindFramebuffer(gl.FRAMEBUFFER,target);gl.viewport(0,0,SIDE,SIDE);gl.enable(gl.BLEND);gl.blendFunc(gl.ONE,gl.ONE_MINUS_SRC_ALPHA);gl.enable(gl.SCISSOR_TEST);
      for(const p of g.pieces){
        if(!source||sourceW!==p.w||sourceH<p.rows){if(source)gl.deleteTexture(source);sourceW=p.w;sourceH=Math.ceil(p.rows/16)*16;source=texture(gl.RGBA8,sourceW,sourceH,gl.LINEAR)}
        gl.activeTexture(gl.TEXTURE11);gl.bindTexture(gl.TEXTURE_2D,source);gl.texSubImage2D(gl.TEXTURE_2D,0,0,0,p.w,p.rows,gl.RGBA,gl.UNSIGNED_BYTE,p.image);
        gl.uniformMatrix3fv(into.cam,false,[...p.right,...p.up,...p.forward]);gl.uniform4f(into.part,p.x,p.y,p.mid,gain);gl.uniform4f(into.form,p.over,p.under,0,0);gl.uniform2f(into.full,1,p.rows/sourceH);
        for(let f=0;f<6;f++){
          let l=GRID,r=-1,b=GRID,t=-1;
          for(let i=f*GRID*GRID;i<(f+1)*GRID*GRID;i++)if(inside(p,toward[i],.18)){lively[i]=255;cameAt[i]=now;cameFrom[i]=p;const x=i%GRID,y=(i/GRID|0)%GRID;l=Math.min(l,x);r=Math.max(r,x);b=Math.min(b,y);t=Math.max(t,y)}
          if(r<0)continue;const s=SIDE/GRID;
          gl.framebufferTexture2D(gl.FRAMEBUFFER,gl.COLOR_ATTACHMENT0,gl.TEXTURE_CUBE_MAP_POSITIVE_X+f,far,0);gl.scissor(Math.max(0,l-1)*s,Math.max(0,b-1)*s,(Math.min(GRID,r+2)-Math.max(0,l-1))*s,(Math.min(GRID,t+2)-Math.max(0,b-1))*s);
          const m=FACE[f],c=m(0,0),a=m(1,0),d=m(0,1);gl.uniformMatrix3fv(into.face,false,[0,1,2].map(i=>a[i]-c[i]).concat([0,1,2].map(i=>d[i]-c[i]),c));gl.drawArrays(gl.TRIANGLES,0,3);
        }
      }
      for(const [i] of own)seen[i]=1;
      tellAlive();fresh=true;stats.wide=(stats.wide??0)+1;
    }catch(e){stats.errors++;stats.why=String(e?.message??e).slice(0,200)}
    finally{for(const p of g.pieces){p.image.close();p.dots=null}if(gl){gl.disable(gl.SCISSOR_TEST);gl.disable(gl.BLEND);gl.bindFramebuffer(gl.FRAMEBUFFER,null);gl.useProgram(main)}}
  }
  const covers=d=>seen[cell(d)]===1;
  // How far, in radians past the edge of the newest picture, the surround reaches on the side of the turn without a gap, at three heights.
  function reach(f,axis,way,half){
    let s=0;for(;s<Math.PI;s+=.1){const a=spin(f.forward,axis,way*(half+s+.05));for(const e of [-.35,0,.35])if(!covers([0,1,2].map(i=>a[i]+e*axis[i])))return s}
    return s;
  }
  // What is out of date leaves the map; then the map to the card, for the view now.
  function lay(cam,l,now){
    if(now-checkedAt>200){checkedAt=now;let gone=false;
      for(let i=0;i<PARTS;i++)if(cameFrom[i]&&(now-cameAt[i]>10000||l.mode==='habitat'&&away(cameFrom[i],l)>12*METRE)){cameFrom[i]=null;seen[i]=lively[i]=0;gone=true}
      if(gone)tellAlive()}
    evening+=(wanted-evening)*(1-Math.exp(-Math.min(200,Math.max(0,now-eveningAt))/120));eveningAt=now;
    gl.uniformMatrix3fv(uniforms.world,false,[...cam.right,...cam.up,...cam.forward]);gl.uniform1f(uniforms.evening,evening);
    gl.activeTexture(gl.TEXTURE13);gl.bindTexture(gl.TEXTURE_CUBE_MAP,far);gl.activeTexture(gl.TEXTURE12);gl.bindTexture(gl.TEXTURE_CUBE_MAP,alive);
  }
  // How many of the kept sharp pictures lie on top of the surround: the newest always; the others while the eye is within 0.3 m of them, up to a second in any case, but on foot no longer than 3 m of way.
  function young(l){
    let n=1;for(;n<layers.length;n++){const o=layers[n],way=away(o,l),age=l.t-o.t;if(!(way<=.3*METRE||age<=1&&(l.mode!=='habitat'||way<=3*METRE)))break}
    return n;
  }
  // Shares of the screen, on every turned refresh, every fourth place each way: sharp, coarse, nothing.
  function count(miss){
    let a=0,b=0,c=0;if(!miss)a=1;else{const z=2*view.tanHalf/h;for(let y=2;y<EY;y+=4)for(let x=2;x<EX;x+=4){if(known[y*EX+x]){a++;continue}
      const u=((x+.5)*w/EX-w/2)*z,v=(h/2-(y+.5)*h/EY)*z;covers([0,1,2].map(i=>view.forward[i]+u*view.right[i]+v*view.up[i]))?b++:c++}}
    const s=a+b+c,none=c/s;shares.n++;shares.sharp+=a/s;shares.coarse+=b/s;shares.none+=none;if(none>.1)shares.none10++;shares.noneMost=Math.max(shares.noneMost,none);
    const g=eye.behind();shares.behind+=g;shares.behindMost=Math.max(shares.behindMost,g);
  }
  // Which places of the screen some kept picture saw, 96 x 54, and how far each lies inside that (0 at the border, 255 from some 80 pixels on). The rim of the screen itself is no border. False: all is known.
  function fade(turn,focal){
    const z=2*view.tanHalf/h;let miss=false;
    for(let y=0;y<EY;y++)for(let x=0;x<EX;x++){
      const a=((x+.5)*w/EX-w/2)*z,b=(h/2-(y+.5)*h/EY)*z;let ok=0;
      for(let k=0;k<fresh_&&!ok;k++){const m=9*k,l=layers[k],q=turn[m+6]*a+turn[m+7]*b+turn[m+8];if(q<1e-3)continue;
        const px=w/2+focal[k]*(turn[m]*a+turn[m+1]*b+turn[m+2])/q,py=h/2-focal[k]*(turn[m+3]*a+turn[m+4]*b+turn[m+5])/q;if(px>=.5&&py>=.5&&px<=w-.5&&py<=h-.5&&l.valid[(py>>3)*l.gw+(px>>3)])ok=1}
      known[y*EX+x]=ok;if(!ok)miss=true}
    count(miss);if(!miss)return false;
    const at=(v,n)=>v<0?0:v>=n?n-1:v,N=2*EB+1;
    for(let y=0;y<EY;y++)for(let x=0;x<EX;x++){let s=1;for(let i=-ER;i<=ER&&s;i++)s=known[y*EX+at(x+i,EX)];half[y*EX+x]=s}
    for(let x=0;x<EX;x++)for(let y=0;y<EY;y++){let s=1;for(let i=-ER;i<=ER&&s;i++)s=half[at(y+i,EY)*EX+x];known[y*EX+x]=s}
    for(let y=0;y<EY;y++)for(let x=0;x<EX;x++){let s=0;for(let i=-EB;i<=EB;i++)s+=known[y*EX+at(x+i,EX)];half[y*EX+x]=s/N}
    for(let x=0;x<EX;x++)for(let y=0;y<EY;y++){let s=0;for(let i=-EB;i<=EB;i++)s+=half[at(y+i,EY)*EX+x];known[y*EX+x]=s/N}
    for(let y=0;y<EY;y++)for(let x=0;x<EX;x++){let s=0;for(let i=-EB;i<=EB;i++)s+=known[y*EX+at(x+i,EX)];half[y*EX+x]=s/N}
    for(let x=0;x<EX;x++)for(let y=0;y<EY;y++){let s=0;for(let i=-EB;i<=EB;i++)s+=half[at(y+i,EY)*EX+x];faded[y*EX+x]=255*s/N}
    edge??=texture(gl.R8,EX,EY,gl.LINEAR);gl.activeTexture(gl.TEXTURE14);gl.bindTexture(gl.TEXTURE_2D,edge);gl.texSubImage2D(gl.TEXTURE_2D,0,0,0,EX,EY,gl.RED,gl.UNSIGNED_BYTE,faded);
    return true;
  }
  // A picture has come to the front. stamp: for every 8 x 8 pixels the picture they were drawn for; only this one's own count as its pixels.
  function picture(surface,id){
    const f=surface.frame;fresh=true;last='';
    if(!f||!good(f.forward)||!good(f.up)||!good(f.pos)||!(f.tanHalf>0)){conceal();return}
    try{
      if(!canvas&&!start())return;
      if(!gl)return;
      if(w!==surface.w||h!==surface.h){drop();w=surface.w;h=surface.h;canvas.width=w;canvas.height=h}
      const l=layers.length>=KEEP?layers.pop():spare.pop()??{color:texture(gl.RGBA8,w,h,gl.LINEAR),mask:texture(gl.R8,surface.gw,surface.gh,gl.NEAREST),valid:new Uint8Array(surface.gw*surface.gh),gw:surface.gw,gh:surface.gh};
      l.id=id;l.right=good(f.right)?f.right:cross(f.up,f.forward);l.up=f.up;l.forward=f.forward;l.tanHalf=f.tanHalf;
      for(let i=0;i<l.valid.length;i++)l.valid[i]=surface.stamp[i]===id?255:0;
      load(l.color,surface.canvases[0]);
      l.frame=f.frame;l.ground=ground(f);l.sector=f.sector;l.deck=f.deck;l.following=f.following;l.mode=f.mode;l.home=home(f);if(layers[0]&&layers[0].home!==l.home)empty();l.pos=f.pos;l.t=Number.isFinite(f.t)?f.t:performance.now()/1000;l.speed=Number.isFinite(f.speed)?f.speed:0;
      // A jump is a way the eye cannot have gone in that time: three times its own speed, or that of the picture before, and 5 m (pos counts in 1,000 km). After it, and in another place, nothing older lends.
      const o=layers[0],way=o?Math.hypot(...o.pos.map((v,i)=>v-f.pos[i])):0,dt=o?Math.min(5,Math.max(.02,l.t-o.t)):1;
      l.pace=way/dt;if(o&&(o.ground!==l.ground||way>5e-6+3*dt*Math.max(l.speed,o.speed,o.pace))){spare.push(...layers);layers=[];empty();stats.jumps++}
      pierce(l);mask(l);layers.unshift(l);stats.layers=layers.length;if(early.length)waited();
      // The canvas travels with the picture in front, so that everything done to that one (binoculars) holds for it too.
      surface.node.append(canvas);
    }catch(e){stats.errors++;stats.why=String(e?.message??e).slice(0,200);conceal()}
  }
  // Pieces of picture id that came after it was shown, already painted on the surface in front.
  function late(surface,rects,id){
    if(!gl||!layers.length||surface.w!==w||surface.h!==h)return;
    try{
      // Only the piece itself goes to the card, not the whole picture.
      const own=layers.find(l=>l.id===id);
      for(const l of new Set([own,layers[0]])){
        if(!l)continue;
        gl.activeTexture(gl.TEXTURE15);gl.bindTexture(gl.TEXTURE_2D,l.color);
        for(const [x,y,a,b] of rects){
          gl.pixelStorei(gl.UNPACK_SKIP_PIXELS,x);gl.pixelStorei(gl.UNPACK_SKIP_ROWS,y);
          gl.texSubImage2D(gl.TEXTURE_2D,0,x,y,a,b,gl.RGBA,gl.UNSIGNED_BYTE,surface.canvases[0]);stats.pieces++;
          if(l===own)for(let r=y>>3;r<Math.ceil((y+b)/8);r++)l.valid.fill(255,r*l.gw+(x>>3),r*l.gw+Math.ceil((x+a)/8));
        }
        gl.pixelStorei(gl.UNPACK_SKIP_PIXELS,0);gl.pixelStorei(gl.UNPACK_SKIP_ROWS,0);
        if(l===own){pierce(l);mask(l)}
      }
      last='';fresh=true;
    }catch(e){if(gl){gl.pixelStorei(gl.UNPACK_SKIP_PIXELS,0);gl.pixelStorei(gl.UNPACK_SKIP_ROWS,0)}stats.errors++;stats.why=String(e?.message??e).slice(0,200);conceal()}
  }
  // One refresh. Answers true if the view on the screen has changed.
  function paint(now,dx,dy){
    // How long the card took for one view, looked at on every refresh. One that needs over 150 ms eight times more often than not would only hold the page back.
    if(gl&&fence&&sentAt&&gl.clientWaitSync(fence,0,0)===gl.TIMEOUT_EXPIRED)unready=now-sentAt;
    else if(gl&&fence&&sentAt){
      sentAt=0;stats.cardMs=Math.round(unready);slow=unready>150?slow+1:Math.max(0,slow-1);unready=0;
      if(slow>=8){stats.why='this card needs over 150 ms a view: pictures stand as they were drawn';conceal();drop();gl=null}
    }
    const cam=view=eye.camera(now,dx,dy,reach),l=layers[0];let changed=fresh;
    if(gl&&cam&&l&&canvas.parentElement){
      const m=link(cam,l),angle=Math.acos(Math.min(1,Math.max(-1,(m[0][0]+m[1][1]+m[2][2]-1)/2))),same=angle<2e-5&&Math.abs(cam.tanHalf/l.tanHalf-1)<1e-6;
      if(same&&l.whole){if(visible){conceal();changed=true}}
      else{
        const key=[...cam.forward,...cam.up].map(v=>v.toFixed(6)).join()+l.id;
        if(key!==last||fresh){
          // The card still draws the refresh before: this one is left out. Fewer pictures in between, never a smaller one.
          const busy=!!fence&&gl.clientWaitSync(fence,0,0)===gl.TIMEOUT_EXPIRED;
          if(visible&&busy)stats.waits++;   // what stands there is turned as a whole; a picture not yet turned never waits
          else{
            if(fence)gl.deleteSync(fence);
            const began=performance.now(),turn=new Float32Array(9*KEEP),focal=new Float32Array(KEEP);
            layers.forEach((o,k)=>{const a=link(cam,o);for(let i=0;i<3;i++)for(let j=0;j<3;j++)turn[9*k+3*i+j]=a[i][j];focal[k]=.5*h/o.tanHalf;
              gl.activeTexture(gl.TEXTURE0+2*k);gl.bindTexture(gl.TEXTURE_2D,o.color);gl.activeTexture(gl.TEXTURE1+2*k);gl.bindTexture(gl.TEXTURE_2D,o.mask)});
            gl.uniformMatrix3fv(uniforms.turn,false,turn);gl.uniform1fv(uniforms.focal,focal);gl.uniform1i(uniforms.count,layers.length);fresh_=young(l);gl.uniform1i(uniforms.fresh,fresh_);lay(cam,l,now);gl.uniform2f(uniforms.size,w,h);gl.uniform1f(uniforms.tanNow,cam.tanHalf);gl.uniform1f(uniforms.rim,fade(turn,focal)?1:0);
            gl.viewport(0,0,w,h);gl.drawArrays(gl.TRIANGLES,0,3);
            fence=gl.fenceSync(gl.SYNC_GPU_COMMANDS_COMPLETE,0);gl.flush();
            if(l.id!==proven){proven=l.id;check(turn,focal)}
            stats.ms+=performance.now()-began;last=key;sentAt=now;painted=cam;stats.moved++;stats.turned=angle*180/Math.PI;changed=true;
            if(!visible){canvas.style.display='block';visible=true}
          }
        }
      }
    }
    fresh=false;
    if(changed){times.push(now);while(times.length&&now-times[0]>1000)times.shift()}
    return changed;
  }
  return {holes,patch,input:eye.input,see:eye.see,picture,late,paint,
    keys:(now,held)=>eye.keys(now,TURN*((held('ArrowRight')?1:0)-(held('ArrowLeft')?1:0)),TILT*((held('ArrowDown')?1:0)-(held('ArrowUp')?1:0))),
    camera:f=>visible&&painted?.frame===f.frame?painted:f,      // what stands on the screen, for the labels too
    // Changes of the view on the screen in the last second, drawn and moved together. Never to be called drawn pictures.
    rate:now=>{while(times.length&&now-times[0]>1000)times.shift();return times.length},
    clear(){conceal();canvas?.remove();spare.push(...layers);layers=[];empty();fresh=false},
    reset(){missing.clear();empty();proven=-1;eye.reset();view=null;times.length=0;conceal()},
    stats:()=>({...stats,visible,around:seen.reduce((a,v)=>a+v,0)/seen.length,evening,shares:{...shares}})};
}
// One for the page's whole life: a new connection must not bring a new graphics context and leave the old one behind.
let one=null;
globalThis.periBetween=Object.freeze({create,look,link,shared:o=>one??=create(o)});
})();
