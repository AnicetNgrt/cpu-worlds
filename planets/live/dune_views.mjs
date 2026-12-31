// Puts the cameras of "Dune field" on the crests of new sand. Runs beside the game's server on a VM, with its settings, after land.node was built.
// PERI_DUNES=<file> PERI_RAIN=<file> GAME_SERVER=<folder of the server> node dune_views.mjs <more-places.json>     changes the file
// A camera stands 15 m over the highest crest within 1200 m of where it stood and looks 245 m ahead, where slopes near and far differ most.
// The server picks between the cameras by light, from a survey: from 15 m and from 1.7 m, nine looks each: the slope they meet, how far, and the skyline round it.
import {readFileSync,writeFileSync} from 'node:fs'
const server=process.env.GAME_SERVER,{surfaceHeight}=await import(server+'/surface.mjs'),{sand}=await import(server+'/landforms.mjs')
const path=process.argv[2],lines=readFileSync(path,'utf8').split('\n'),mine=lines.findIndex(l=>l.includes('"id": "dune-field"')),field=JSON.parse(lines[mine].replace(/,$/,'')),R=1e7,rad=Math.PI/180
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],unit=a=>{const n=Math.hypot(...a);return a.map(v=>v/n)},cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
const round=(v,n)=>Math.round(v*10**n)/10**n
function camera(o,k){
  const up=unit(o.eye),aim=unit(o.aim.map((v,i)=>v-o.eye[i])),east=unit(aim.map((v,i)=>v-dot(aim,up)*up[i])),north=cross(up,east)
  const at=(x,y)=>unit(up.map((v,i)=>v+(east[i]*x+north[i]*y)/R)),depth=(x,y)=>sand(0,...at(x,y),900)      // metres on a plane round the old spot, its old view along x
  const step=20,n=60,grid=[];for(let y=-n;y<=n;y++)for(let x=-n;x<=n;x++)grid.push(depth(x*step,y*step))
  let best=-1e9,X=0,Y=0;for(let y=-n+15;y<=n-15;y++)for(let x=-n+15;x<=n-15;x++){
    const h=(a,b)=>grid[(b+n)*(2*n+1)+a+n];let round=0;for(let a=0;a<16;a++)round+=h(x+Math.round(14*Math.cos(a*Math.PI/8)),y+Math.round(14*Math.sin(a*Math.PI/8)))/16
    const s=h(x,y)-.6*round-Math.hypot(x,y)*step/200;if(s>best){best=s;X=x*step;Y=y*step}}
  for(let s=10;s>=1;s/=2)for(let go=true;go;){go=false;for(const [a,b] of [[s,0],[-s,0],[0,s],[0,-s]])if(depth(X+a,Y+b)>depth(X,Y)+1e-3){X+=a;Y+=b;go=true}}
  const top=depth(X,Y),normal=(x,y)=>[(depth(x-1,y)-depth(x+1,y))/2,(depth(x,y-1)-depth(x,y+1))/2]
  // where a look from the eye meets the sand: turned to the right by `turn`, `down` radians down
  const meet=(high,turn,down)=>{for(let r=3;r<900;r+=Math.max(2,r*.02)){const x=X+r*Math.cos(turn),y=Y-r*Math.sin(turn);if(depth(x,y)>=top+high-r*Math.tan(down))return [x,y,r]}return null}
  const rays=[];for(const down of [8.5,6.5,4])for(const side of [-22,0,22])rays.push([side*rad,down*rad])
  let turn=0,most=-1e9;for(let a=0;a<36;a++){const t=a*10*rad,seen=rays.map(([s,d])=>meet(15,t+s,d)).filter(Boolean),g=seen.map(p=>normal(p[0],p[1]))
    const mean=[0,1].map(i=>g.reduce((s,v)=>s+v[i],0)/(g.length||1)),spread=Math.sqrt(g.reduce((s,v)=>s+(v[0]-mean[0])**2+(v[1]-mean[1])**2,0)/(g.length||1)),near=seen.filter(p=>p[2]<45).length
    const s=spread+.04*seen.length-.08*near;if(s>most){most=s;turn=t}}
  const front=east.map((v,i)=>v*Math.cos(turn)-north[i]*Math.sin(turn)),right=east.map((v,i)=>-v*Math.sin(turn)-north[i]*Math.cos(turn)),here=at(X,Y)
  const ground=surfaceHeight(0,...here)*1e6,eye=here.map(v=>v*(R+ground+15)),down=4*rad,look=eye.map((v,i)=>v+245*(front[i]*Math.cos(down)-here[i]*Math.sin(down)))
  const facets=[];for(const high of [15,1.7])for(const [s,d] of rays){const p=meet(high,turn+s,high>9?d:d/3);if(!p){facets.push(null);continue}
    const [gx,gy]=normal(p[0],p[1]),slope=unit(up.map((v,i)=>v+gx*east[i]+gy*north[i])),sky=[]
    for(let a=0;a<20;a++){const t=turn+a*Math.PI/10,z=depth(p[0],p[1])+.5;let rise=0;for(let r=4;r<700;r*=1.12)rise=Math.max(rise,(depth(p[0]+r*Math.cos(t),p[1]-r*Math.sin(t))-z)/r);sky.push(Math.round(200*rise/Math.hypot(1,rise)))}
    facets.push([...slope.map(v=>round(v,4)),Math.round(p[2]),...sky])}
  console.log(k,'crest of',top.toFixed(0),'m,',Math.hypot(X,Y).toFixed(0),'m from the old spot, looks that meet sand',facets.filter(Boolean).length)
  return {eye:eye.map(v=>round(v,4)),aim:look.map(v=>round(v,4)),facets}
}
const kept=field.days.map((o,k)=>k).filter(k=>{const u=unit(field.days[k].eye);let most=0;for(let i=0;i<400;i++){const r=30*Math.sqrt(i),e=unit([u[2],0,-u[0]]),n=cross(u,e);most=Math.max(most,sand(0,...unit(u.map((v,j)=>v+(e[j]*r*Math.cos(i*2.4)+n[j]*r*Math.sin(i*2.4))/R)),900))}return most>8})
console.log('spots with dunes',kept.length,'of',field.days.length)
const all=kept.map(k=>camera(field.days[k],k))
Object.assign(field,{sand:kept.map(k=>field.sand[k]),eye:all[0].eye,aim:all[0].aim,days:all.map(({eye,aim})=>({eye,aim})),more:all.map(({eye,aim})=>[eye,aim]),facets:all.map(c=>c.facets)})
lines[mine]=JSON.stringify(field).replace(/^{"id":/,'{"id": ')+(lines[mine].endsWith(',')?',':'')
writeFileSync(path,lines.join('\n'));process.exit(0)
