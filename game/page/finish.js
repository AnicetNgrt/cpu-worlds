// What is laid over a decoded picture: smoothed edges, and the glow of bright lights. Used by the player (video.js) and by tiles.js.
(()=>{
'use strict';
// Same single-picture resolve for devices without accelerated WebGL.
// One import-free SIMD module, built from lab/atlas-lod/resolve.c.
function scalarResolve(){
  const data=Uint8Array.from(atob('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'),c=>c.charCodeAt(0));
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
  // The light and edge workers share this script, each with its own
  // queue. The page never waits for a worker to show a decoded frame.
  self.onmessage=({data})=>{
    if(data.light!==true){
      workerResolve();
      self.onmessage({data});
      return;
    }
    const light=cameraLight();
    self.onmessage=({data:{request,w,h,body}})=>{
      try{
        const result=light.spread(w,h,body);
        if(result)self.postMessage({request,result},[result.data.buffer]);
        else self.postMessage({request});
      }catch{self.postMessage({request})}
    };
    self.onmessage({data});
  };
  return;
}
// The production page embeds this source with a script hash. Its
// worker is served separately by the same origin at the same path.
const bundled=!document.currentScript?.src;
const spatialScript=document.currentScript?.src||new URL("finish.js",document.baseURI).href;
function combineFront(finish,fail){
  if(typeof Worker==='undefined'||typeof OffscreenCanvas==='undefined'||
     typeof createImageBitmap==='undefined')throw Error('spatial support');
  let serial=0,busy=null,waiting=null,closed=false;
  let software=false,transferable=true;
  const thread=new Worker(spatialScript,{name:'spatial-aa'});
  function stop(){
    if(closed)return;
    closed=true;
    thread.terminate();
    waiting?.video?.close();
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
      const positions=cuts.map(({x=0,y=0})=>({x,y}));
      // A software filter can read the decoded picture directly. Keep
      // the canvas snapshot for WebGL and browsers without transferable frames.
      if(job.video){
        const video=job.video;
        job.video=null;
        try{
          thread.postMessage({w,h,cuts:positions,images:[video],serial,bundled},[video]);
          sent=true;
          return;
        }catch{video.close();transferable=false}
      }
      await Promise.all(images.map(async(image,i)=>{
        try{snapshots[i]=await createImageBitmap(image)}catch{snapshots[i]=null}
      }));
      if(closed||job.discard)return;
      if(snapshots.includes(null))throw Error('spatial snapshot');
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
    software=backend==='js'||backend==='simd';
    const task=busy;
    busy=null;
    try{
      if(!closed&&task&&!task.discard&&task.serial===serial)finish(task,bitmap,ms,backend);
    }catch{abort()}finally{bitmap.close()}
    pump();
  };
  thread.onmessageerror=thread.onerror=abort;
  function clear(){
    waiting?.video?.close();
    waiting=null;
    if(busy)busy.discard=true;
  }
  function submit(job,frame){
    clear();
    waiting={...job,serial:++serial};
    if(frame&&software&&transferable)try{waiting.video=frame.clone()}catch{transferable=false}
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
  function resolve(w,h,images,cuts,node,anchor,id,frame){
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
      client.submit({w,h,images,cuts,node,anchor,id},frame);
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
  function whole(p,anchor,frame){
    clear();
    if(anchor?.tagName!=='CANVAS'||!anchor.parentElement)return anchor;
    const {w,h}=p.frame;
    resolve(w,h,[anchor],[{x:0,y:0,w,h}],null,anchor,p.id,frame);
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
  const stats={lit:0,prepared:0,packets:0,invalid:0,errors:0,cells:0,frame:null,ms:0};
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
  // The lights of a whole picture as the gateway passes them on: {bytes, block} for every strip, each block with its own place in the picture.
  function records(packet,src){
    const {w,h}=packet.frame,parts=[],at=new DataView(src.buffer,src.byteOffset,src.length);
    for(let i=0;i+4<=src.length;){
      const n=at.getUint32(i,true),part=n<=src.length-i-4&&block(src.subarray(i+4,i+4+n),w,h);
      if(!part){stats.invalid++;return}
      parts.push(part);i+=4+n;
    }
    if(parts.length){packets.set(packet,parts);stats.packets++}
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
  const black=new Uint32Array(Uint8Array.of(0,0,0,255).buffer)[0];
  function litBounds(data,w,h){
    // Screen blending with black leaves the scene unchanged. Keep two
    // extra cells on every side for the bilinear filter and device rounding.
    const words=new Uint32Array(data.buffer,data.byteOffset,w*h);
    let left=w,right=-1,top=h,bottom=-1;
    for(let y=0;y<h;y++){
      const row=y*w;
      let start=0,end=w-1;
      while(start<w&&words[row+start]===black)start++;
      if(start===w)continue;
      while(end>start&&words[row+end]===black)end--;
      left=min(left,start);right=max(right,end);top=min(top,y);bottom=y;
    }
    if(right<0)return 'inset(50%)';
    const edge=(cells,size)=>max(0,100*(cells-2)/size);
    const a=edge(top,h),b=edge(w-1-right,w),c=edge(h-1-bottom,h),d=edge(left,w);
    if(a+b+c+d<5)return '';
    return 'inset('+a+'% '+b+'% '+c+'% '+d+'%)';
  }
  function response(x){
    const l=-Math.expm1(-x);
    return 255*(l<=.0031308?12.92*l:1.055*l**(1/2.4)-.055);
  }
  function convert(f,d){
    curve??=Float32Array.from({length:32769},(_,i)=>response(i/4096));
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
  }
  function spread(w,h,body){
    const packet={frame:{w,h}};
    records(packet,body);
    const blocks=packets.get(packet);
    if(!blocks)return;
    if(grid?.w!==w||grid.h!==h)grid=plan(w,h);
    const f=field(grid,[{blocks,rects:[[0,0,w,h]]}]);
    if(!f)return;
    const data=new Uint8ClampedArray(4*f.a*f.b);
    convert(f,data);
    return {data,a:f.a,b:f.b,cells:grid.cells};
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
      if(!job.ready&&(grid?.w!==w||grid.h!==h))grid=plan(w,h);
      const f=job.ready||field(grid,job.entries);
      if(!f){detach();return}
      if(!flat){
        flat=document.createElement('canvas');
        flat.setAttribute('aria-hidden','true');
        flat.style.cssText='position:absolute;inset:0;width:100%;height:100%;display:block;object-fit:cover;pointer-events:none';
        flat.style.mixBlendMode='screen';
        if(flat.style.mixBlendMode!=='screen'){flat=null;detach();return}
        ctx=flat.getContext('2d',{alpha:false,willReadFrequently:true});
        if(!ctx){flat=null;detach();return}
        window.addEventListener?.('resize',()=>{flat.style.clipPath=''});
      }
      if(flat.width!==f.a||flat.height!==f.b||!pixels){
        flat.width=f.a;flat.height=f.b;
        pixels=ctx.createImageData(f.a,f.b);
      }
      const d=pixels.data;
      if(job.ready)d.set(job.ready.data);
      else convert(f,d);
      ctx.putImageData(pixels,0,0);
      // With object-fit:cover, only crop black cells when each cell
      // occupies the same whole number of screen pixels in both axes.
      const scale=window.innerWidth*window.devicePixelRatio/f.a;
      flat.style.clipPath=job.anchor&&Number.isInteger(scale)&&scale>=2&&
        window.innerHeight*window.devicePixelRatio===f.b*scale?litBounds(d,f.a,f.b):'';
      if(job.anchor){
        if(job.anchor.nextElementSibling!==flat)job.anchor.after(flat);
      }else if(flat.parentElement!==job.node)job.node.append(flat);
      stats.cells=job.ready?.cells??grid.cells;stats.lit++;stats.frame=job.id;
      if(job.ready)stats.prepared++;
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
    return pixels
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
  const prepared=new WeakMap(),waiting=new Map();
  let worker=null,request=0,ended=false;
  function failed(){
    worker?.terminate();worker=null;ended=true;waiting.clear();
  }
  // The decoder and light worker can run together. Bind replies to the
  // packet itself so delayed work can never light a newer camera. When
  // the worker is unavailable, full or late, flush() uses the same filter.
  function prepare(packet,src){
    records(packet,src);
    if(ended||!packets.has(packet)||waiting.size>=3||typeof Worker==='undefined')return;
    try{
      if(!worker){
        worker=new Worker(spatialScript,{name:'camera-light'});
        worker.onerror=worker.onmessageerror=failed;
        worker.onmessage=({data:{request,result}})=>{
          const current=waiting.get(request);
          waiting.delete(request);
          if(current&&!current.shown&&result)current.ready=result;
        };
      }
      const item={request:++request,shown:false};
      const {w,h}=packet.frame,body=src.slice();
      waiting.set(request,item);prepared.set(packet,item);
      worker.postMessage({light:true,request,w,h,body},[body.buffer]);
    }catch{failed()}
  }
  function whole(p,anchor){
    const a=packets.get(p);
    if(!a){clear();return}
    const {w,h}=p.frame;
    const item=prepared.get(p);
    // A missed reply must still count against the worker's queue limit.
    if(item)item.shown=true;
    active={w,h,id:p.id,anchor,ready:item?.ready,entries:[{blocks:a,rects:[[0,0,w,h]]}]};
    dirty=true;flush();
  }
  return {read,records,prepare,spread,whole,stage,mount,step,inherit,clear,copy,release:s=>images.delete(s),stats:()=>({...stats})};
}
window.periFinish=()=>({light:cameraLight(),edges:spatialAA()});
})();
