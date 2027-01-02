// Feed the same capture events as the browser. The stick and its arrows
// live in the HUD and have no native button ancestor.
import assert from 'node:assert/strict'
import '../page/zoom.js'

function controls(){
  const handlers={},scene={contains:()=>true},view={},stick={closest:q=>q.includes('#hud')?{}:null}
  let ended=0,held=false,now=0
  const zoom=periZoom.create({
    window:{addEventListener:(name,fn)=>handlers[name]=fn},scene,surface:()=>view,
    menu:()=>false,steering:()=>held,endDrag:()=>ended++,send:()=>{}
  })
  zoom.display({zoom:1})
  function event(type,id,x,target=view){
    handlers[type]({type,pointerType:'touch',pointerId:id,clientX:x,clientY:100,
      timeStamp:now+=16,target,stopPropagation(){},preventDefault(){}})
  }
  return {event,stick,view,hold:v=>held=v,ended:()=>ended,up:()=>zoom.state().up}
}
for(const stickFirst of [true,false]){
  const c=controls()
  const steer=()=>{c.event('pointerdown',1,50,c.stick);c.hold(true)}
  const look=()=>c.event('pointerdown',2,170)
  if(stickFirst){steer();look()}else{look();steer()}
  c.event('pointermove',2,250)
  assert.equal(c.ended(),0)
  assert.equal(c.up(),false)
  c.hold(false)
  c.event('pointercancel',1,50,c.stick)
  c.event('pointerup',2,250)
  c.event('pointerdown',3,50)
  c.event('pointerdown',4,170)
  c.event('pointermove',4,250)
  assert.equal(c.ended(),1)
  assert.equal(c.up(),true)
}
