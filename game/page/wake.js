// peri-flight-shell/v1. One visible flight and, briefly, one inert document with no socket.
// The two game documents call each other directly at cutover.
(()=>{
  'use strict';
  const base='index.html'+location.hash;
  if(window!==window.top||!['/','/index.html'].includes(location.pathname)){
    location.replace(base);
    return;
  }
  const direct=document.getElementById('direct');
  direct.href=base;
  let active=document.getElementById('deck'),pending,previous,paintTimer,missed,retry=0;
  direct.hidden=true;
  const fallback=setTimeout(()=>{direct.hidden=false},12000);
  function reveal(frame){
    if(frame!==active||!previous)return;
    clearTimeout(paintTimer);
    frame.removeAttribute('class');
    frame.inert=false;
    if(!document.hidden)frame.focus({preventScroll:true});
    previous.remove();
    previous=null;
    if(!document.hidden)frame.contentWindow.focus();
  }
  function cancel(missing=false){
    // Twice in vain: the same version gets its next chance in ten minutes, it is never given up.
    const again=missing&&missed===pending.version;
    if(missing)missed=pending.version;
    clearTimeout(pending.timer);
    pending.frame.remove();
    pending=null;
    retry=performance.now()+(again?600000:5000);
  }
  function stage(version,commit){
    if(previous||pending||performance.now()<retry)return;
    const frame=document.createElement('iframe');
    frame.title=active.title;
    frame.allowFullscreen=true;
    frame.className='preparing';
    frame.inert=true;
    register(frame);
    pending={frame,version,commit,timer:setTimeout(()=>cancel(true),12000)};
    frame.addEventListener('load',()=>{
      if(pending?.frame===frame&&!pending.ready)cancel(true);
    },{once:true});
    frame.src='wake-stage.html?v='+encodeURIComponent(version)+location.hash;
    document.body.append(frame);
  }
  function register(frame){
    let issued=false;
    Object.defineProperty(frame,'preparingFlight',{get:()=>pending?.frame===frame});
    Object.defineProperty(frame,'beginPeriFlight',{value(doc){
      if(issued||doc!==frame.contentDocument||frame!==active&&frame!==pending?.frame||
         doc.location.pathname!==(frame===active?'/index.html':'/wake-stage.html'))return;
      issued=true;
      return {
        prepare(version,commit){
          if(frame===active&&doc===frame.contentDocument)stage(version,commit);
        },
        ready(start){
          if(frame!==pending?.frame||pending.ready)return;
          pending.ready=true;
          frame.addEventListener('load',()=>{
            if(frame!==pending?.frame)return;
            clearTimeout(pending.timer);
            const commit=pending.commit;
            pending.commit=null;
            if(doc!==frame.contentDocument||!commit(start))cancel();
          },{once:true});
        },
        install(){
          if(frame!==pending?.frame||doc!==frame.contentDocument||pending.commit)return false;
          // Never twice within ten minutes.
          retry=performance.now()+600000;
          pending=null;
          previous=active;
          previous.removeAttribute('id');
          previous.inert=true;
          active=frame;
          frame.id='deck';
          // Keep the previous complete picture until the new one arrives.
          // If the return path stalls, expose the ordinary reconnect UI.
          paintTimer=setTimeout(()=>reveal(frame),1800);
          return true;
        },
        painted(){
          if(frame!==active)return;
          clearTimeout(fallback);
          direct.hidden=true;
          reveal(frame);
        }
      };
    }});
  }
  register(active);
  // The game page is asked for in wake.html itself and may be here before this script: it asks for its relay with every picture until it has one.
  const front=()=>{if(document.hasFocus())active.contentWindow?.focus()};
  if(active.contentDocument?.readyState==='complete'&&active.contentWindow.location.pathname==='/index.html')front();
  else active.addEventListener('load',front,{once:true});
  // Opened behind others and brought to the front later, or come back to: the keys belong to the game without a click.
  window.addEventListener('focus',()=>{if(!document.hidden)active.contentWindow?.focus()});
  if(!active.getAttribute('src'))active.src=base;
})();
