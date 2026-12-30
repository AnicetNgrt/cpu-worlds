// Flies the live game in Chrome on a VM and measures displayed pictures. Usage: node fly.mjs < input.json   {"url":..., "places":[...], "out":"/dev/shm/dir"}
// Three things are needed, or it fails: SwiftShader flags; every question goes to the inner frame; navigation is not awaited before the frame exists.
import {spawn} from 'node:child_process';import {mkdirSync,writeFileSync,readFileSync,rmSync} from 'node:fs';
const {url,places=[],out:D,arrive=14,walk=8,rest=7}=JSON.parse(readFileSync(0,'utf8'));mkdirSync(D,{recursive:true});
const port=9777,sleep=t=>new Promise(r=>setTimeout(r,t)),t0=Date.now(),say=(...a)=>console.log(((Date.now()-t0)/1000).toFixed(1),...a);
const c=spawn('google-chrome',['--headless=new','--no-sandbox','--disable-dev-shm-usage','--use-angle=swiftshader','--enable-unsafe-swiftshader','--no-first-run','--disable-component-update','--disable-background-networking','--window-size=1920,1080','--remote-debugging-port='+port,'--user-data-dir='+D+'/prof','about:blank'],{stdio:'ignore'});
let page;for(let i=0;i<60&&!page;i++){await sleep(500);try{page=(await(await fetch(`http://127.0.0.1:${port}/json`)).json()).find(p=>p.type==='page')}catch{}}
if(!page)throw Error('Chrome did not open');
const ws=new WebSocket(page.webSocketDebuggerUrl);await new Promise(r=>ws.onopen=r);let id=0;const open=new Map,ctx=new Map;
ws.onmessage=e=>{const m=JSON.parse(e.data);if(m.method==='Runtime.executionContextCreated'){const x=m.params.context;if(x.auxData?.isDefault)ctx.set(x.auxData.frameId,x.id)}else if(m.method==='Runtime.executionContextDestroyed'){for(const[f,k]of ctx)if(k===m.params.executionContextId)ctx.delete(f)}if(m.id){open.get(m.id)?.(m.result??m.error);open.delete(m.id)}};
const cdp=(method,params={})=>new Promise(r=>{open.set(++id,r);ws.send(JSON.stringify({id,method,params}))});
const ask=async x=>{const kid=(await cdp('Page.getFrameTree'))?.frameTree?.childFrames?.map(c=>c.frame).find(f=>ctx.has(f.id));if(!kid)return;return(await cdp('Runtime.evaluate',{expression:x,returnByValue:true,awaitPromise:true,contextId:ctx.get(kid.id)}))?.result?.value};
const shot=async n=>{const r=await cdp('Page.captureScreenshot',{format:'jpeg',quality:88});if(r?.data)writeFileSync(`${D}/${n}.jpg`,Buffer.from(r.data,'base64'))};
const key=t=>cdp('Input.dispatchKeyEvent',{type:t,code:'KeyW',key:'w',windowsVirtualKeyCode:87});
const m=async(p,w,s)=>{const r=await ask(`(async()=>{const P=perihelion,t=performance.now(),a=P.stats().displayed;await new Promise(r=>setTimeout(r,${s*1000}));const u=performance.now(),b=P.stats(),x=P.samples(t).map(x=>x.at).filter(x=>x<=u);let g=0;[t,...x,u].reduce((p,q)=>(g=Math.max(g,q-p),q));return {fps:+((b.displayed-a)/((u-t)/1000)).toFixed(2),longestGapMs:Math.round(g),players:b.pilotCount,size:b.width+'x'+b.height,version:b.version}})()`);say(p,w,JSON.stringify(r))};
const stop=setTimeout(()=>{say('time limit');c.kill();process.exit(3)},400000);
try{await cdp('Page.enable');await cdp('Runtime.enable');cdp('Page.navigate',{url});
 let ok;for(let i=0;i<80&&!ok;i++){await sleep(500);ok=await ask('window.perihelion?.stats()?.displayed>0')}say('first picture',!!ok);await m('start','rest',6);await shot('start');
 for(const p of places){const hit=await ask(`(()=>{const b=[...document.querySelectorAll('#newPlaces button')].find(b=>b.textContent.includes(${JSON.stringify(p)}));b?.click();return !!b})()`);if(!hit){say(p,'not found');continue}await sleep(1500);await m(p,'arrival',arrive);await key('keyDown');await m(p,'walk',walk);await key('keyUp');await sleep(800);await m(p,'rest',rest);await shot(p.replace(/\W/g,'-'))}
}finally{clearTimeout(stop);c.kill();await sleep(800);rmSync(D+'/prof',{recursive:true,force:true})}
process.exit(0)
