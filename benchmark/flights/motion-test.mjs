// node benchmark/flights/motion-test.mjs GAME [SECOND]
// Check both the 60 Hz driver and the 24 Hz tracks consumed by player.cpp.
import assert from 'node:assert/strict'
import {mkdtempSync,readFileSync,rmSync} from 'node:fs'
import {tmpdir} from 'node:os'
import {join} from 'node:path'
import {routes,survey,catalog,duration,pose,tape,routeName,readCameras} from './motion.mjs'

const [root,second='720']=process.argv.slice(2)
if(!root)throw Error('motion-test.mjs GAME [SECOND]')
const tmp=mkdtempSync(join(tmpdir(),'cpuw-check-'))
const near=(x,y,tolerance=1e-7)=>assert(Math.abs(x-y)<tolerance,x+' != '+y)
const dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0)
const distance=(a,b)=>Math.hypot(...a.map((v,i)=>v-b[i]))
const at=(b,offset,read)=>[0,1,2].map(i=>b[read](offset+i*(read==='readDoubleLE'?8:4)))
function verify(){
  assert.equal(duration,10000)
  assert.equal(routes.length,50)
  assert.equal(new Set(routes.map(r=>r.world)).size,5)
  assert.equal(routes.filter(r=>r.category==='city').length,25)
  assert.equal(routes.filter(r=>r.zoom&&r.category==='city').length,13)
  assert.equal(routes.filter(r=>r.zoom&&r.category==='wild'&&r.world===0).length,12)
  assert.throws(()=>readCameras(Buffer.alloc(799)))
  const html=readFileSync(new URL('../page/index.html',import.meta.url),'utf8')
  const list=JSON.parse(html.split('<template id="registry">')[1].split('</template>')[0]).scenarios
  assert.equal(new Set(list.map(r=>r.id)).size,list.length)
  const file=survey(root,Number(second),tmp)
  assert.throws(()=>catalog([file,file]),/Duplicate/)
  const all=catalog([file]),seen=new Set()
  for(const route of routes){
    const s=all.get(route.id),track=tape(s),fov=s.cam.readFloatLE(12)
    assert.equal(track.length,736*248)
    assert.equal(routeName(s),(route.zoom?'zoom-':'turn-')+route.id)
    const item=list.find(r=>r.id===routeName(s))
    assert.equal(item?.seconds,duration/1000)
    assert(item.title.includes(route.title))
    const key=JSON.stringify([s.seat,s.eye])
    assert(!seen.has(key),key)
    seen.add(key)
    const original=at(s.cam,712,'readDoubleLE')
    const ahead=at(s.cam,28,'readFloatLE')
    if(s.spin){
      assert.equal(s.seat,route.world)
      near(1e6*distance(s.eye,original),route.raise??0,1e-6)
      near(distance(s.fv,ahead),0)
    }else{
      const [range,max,,aim]=route.zoom
      const center=s.eye.map((x,i)=>x+s.fv[i]*range*1e-6)
      const site=s.seat<0?at(s.cam,16,'readFloatLE'):original
      // Only a float position is available for comparison outside the local chart.
      near(1e6*distance(center,site.map((x,i)=>x+aim*ahead[i]*1e-6)),0,s.seat<0?10:.1)
      near(s.max,max)
    }
    let previous
    for(let i=0;i<=600;i++){
      const {forward:f,right:r,up:u,tanHalf,pos,seconds}=pose(s,duration*i/600)
      const leg=Math.min(i,600-i)/300,angle=s.spin?Math.PI*leg:0
      for(const v of [f,r,u])near(dot(v,v),1)
      near(dot(f,u),0)
      near(dot(f,r),0)
      near(dot(r,u),0)
      near(dot(f,s.fv),Math.cos(angle))
      near(dot(f,s.rv),Math.sin(angle))
      near(tanHalf*s.max**leg,fov)
      if(!s.spin&&i>0)assert(i<=300?tanHalf<previous:tanHalf>previous)
      previous=tanHalf
      near(distance(s.pos,pos),0)
      near(seconds,s.t+i/60)
    }
    for(let i=-7;i<=240;i++){
      const b=track.subarray((i+7)*736,(i+8)*736),p=pose(s,i*1000/24)
      near(b.readFloatLE(8)+b.readFloatLE(680)+b.readFloatLE(684),s.t+i/24)
      near(b.readFloatLE(12),p.tanHalf)
      near(distance(at(b,28,'readFloatLE'),p.forward),0)
      near(distance(at(b,40,'readFloatLE'),p.right),0)
      near(distance(at(b,52,'readFloatLE'),p.up),0)
      assert.equal(b.readInt32LE(708),s.seat)
      assert.deepEqual(at(b,712,'readDoubleLE'),s.eye)
    }
  }
  console.log('Verified',seen.size,'distinct locations,',seen.size*601,'driver poses and',seen.size*248,'recorded cameras')
}
try{verify()}finally{rmSync(tmp,{force:true,recursive:true})}
