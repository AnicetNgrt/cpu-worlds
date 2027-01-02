// Shows the video of a flight. The gateway sends one H.264 stream of whole pictures. Every one of them is shown, in order, one per refresh of the screen.
// Pictures come whenever they are drawn, so nothing here assumes a rate and none waits for the next.
(()=>{
'use strict';
const cover='position:absolute;inset:0;width:100%;height:100%;display:block;object-fit:cover;pointer-events:none';
// view: the element that takes the pointer. The pictures lie on it.
window.periVideo=function(view){
  const {light,edges}=window.periFinish(),canvas=document.createElement('canvas'),draw=canvas.getContext('2d',{alpha:false});
  const inside=new Map(),ready=[];          // packets in the decoder, decoded pictures that wait for the screen
  const stats={received:0,decoded:0,shown:0,keys:0,skipped:0,restarts:0,most:0};
  canvas.dataset.periVideo='';canvas.style.cssText=cover;
  let decoder=null,wantsKey=true,on=null,hardware;
  function stop(){
    if(decoder){stats.restarts++;if(decoder.state!=='closed')decoder.close()}
    decoder=null;wantsKey=true;
    stats.skipped+=inside.size+ready.length;inside.clear();
    for(const {image} of ready.splice(0))image.close();
  }
  function open({avc,w,h},description){
    stop();
    const mine=decoder=new VideoDecoder({
      output(image){
        const packet=decoder===mine&&inside.get(image.timestamp);
        if(!packet){image.close();return}
        inside.delete(image.timestamp);
        if(image.displayWidth!==packet.frame.w||image.displayHeight!==packet.frame.h){image.close();on.failed('dimensions');return}
        const time=performance.now();
        packet.codecMs=time-packet.queuedAt;stats.decoded++;
        ready.push({packet,image,time});stats.most=Math.max(stats.most,ready.length);
        on.decoded(packet,time);
      },
      error(){if(decoder===mine)on.failed('decoder')}
    });
    mine.configure({codec:avc,description,codedWidth:w,codedHeight:h,optimizeForLatency:true,
      colorSpace:{fullRange:true,matrix:'smpte170m',primaries:'bt709',transfer:'bt709'},...(hardware?{hardwareAcceleration:hardware}:{})});
  }
  return {
    canvas,
    // on: {decoded(packet,time), failed(reason), key()}, of the connection that the next packets come from.
    use(listener){stop();on=listener},
    // Decoder description (key pictures only), then the lights, then the picture.
    push(packet,payload){
      const {frame}=packet,lights=payload.subarray(frame.config,frame.config+frame.light);
      stats.received++;
      if(frame.key){
        stats.keys++;
        // A new decoder only for a new size or after a fault: a key picture alone would push out what still waits in the old one.
        if(!decoder||frame.w!==canvas.width||frame.h!==canvas.height)open(frame,payload.slice(0,frame.config));
        wantsKey=false;
      }else if(wantsKey){stats.skipped++;on.key();return}
      light.prepare(packet,lights);
      packet.started=packet.queuedAt=performance.now();
      const timestamp=packet.id*1000;
      inside.set(timestamp,packet);
      try{decoder.decode(new EncodedVideoChunk({type:frame.key?'key':'delta',timestamp,data:payload.subarray(frame.config+frame.light)}))}
      catch{on.failed('decoder')}
    },
    waiting:()=>ready.length,
    oldest:()=>inside.values().next().value?.receivedAt,
    // Puts the next picture on the screen. Returns it, or nothing if none waits.
    show(painted=false){
      const next=ready.shift();
      if(!next)return;
      const {packet,image}=next,{w,h}=packet.frame;
      edges.clear();
      if(canvas.width!==w||canvas.height!==h){canvas.width=w;canvas.height=h}
      try{
        draw.drawImage(image,0,0);
        if(!canvas.isConnected)view.after(canvas);
        light.whole(packet,painted?canvas:edges.whole(packet,canvas,image));
      }finally{image.close()}
      stats.shown++;
      return next;
    },
    // Pixel art keeps the radiance and the glow. Skip display anti-aliasing
    // because it would soften geometry before the discrete color pass.
    copyLit(dest,w,h){dest.drawImage(canvas,0,0,w,h);return light.copy(dest,w,h)},
    copy(dest,w,h){dest.drawImage(canvas,0,0,w,h);edges.copy(dest,w,h,null);light.copy(dest,w,h)},
    restart:stop,
    accelerate(preference){hardware=preference},
    hide(){if(canvas.isConnected){edges.clear();light.clear();canvas.remove()}},
    stats:()=>({...stats,waiting:ready.length,decoding:inside.size,light:light.stats(),aa:edges.stats()})
  };
};
})();
