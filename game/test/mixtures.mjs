// Independent oracle. Compare every possible split of every palette pair
// and triangle against the optimized compiler, including distant colors.
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {runInNewContext} from 'node:vm'
const window={}
runInNewContext(readFileSync(new URL('../page/mixtures.js',import.meta.url),'utf8'),{window,Math})
const {printer,swatch,display,count}=window.periMixtures
let price
function score(t,p,q,r,u,v,w){
  const dl=t.l-(p.l*u+q.l*v+r.l*w)/16
  const da=t.a-(p.a*u+q.a*v+r.a*w)/16
  const db=t.b-(p.b*u+q.b*v+r.b*w)/16
  const dist=(p,q)=>(p.l-q.l)**2+(p.a-q.a)**2+(p.b-q.b)**2
  const variance=(u*v*dist(p,q)+u*w*dist(p,r)+v*w*dist(q,r))/256
  return dl*dl+da*da+db*db+variance*price
}
function brute(t,inks){
  let best=Infinity
  for(let i=0;i<inks.length;i++){
    const a=inks[i]
    best=Math.min(best,score(t,a,a,a,16,0,0))
    for(let j=i+1;j<inks.length;j++){
      const b=inks[j]
      for(let u=1;u<16;u++)best=Math.min(best,score(t,a,b,b,u,16-u,0))
      for(let k=j+1;k<inks.length;k++){
        const c=inks[k]
        for(let u=1;u<15;u++)for(let v=1;v<16-u;v++)
          best=Math.min(best,score(t,a,b,c,u,v,16-u-v))
      }
    }
  }
  return best
}
let seed=37
const rgb=()=>((seed=(Math.imul(1664525,seed)+1013904223)>>>0)>>>8).toString(16).padStart(6,'0')
let dual=0,triple=0,multi=0
function test(colors,tries,screen=false){
  const ink=printer(colors,screen),out=new Uint32Array(count*16)
  const transform=screen?display:p=>p
  price=ink.price
  const stock=ink.stock.map(transform),byPixel=new Map(ink.stock.map((p,i)=>[p.pixel,stock[i]]))
  for(let n=0;n<tries;n++){
    const target=swatch(rgb()),t=transform(target)
    ink.fit(target,out,0)
    const expected=brute(t,stock),patterns=new Set()
    for(let i=0;i<count;i++){
      const tile=out.subarray(16*i,16*i+16)
      patterns.add(tile.join(','))
      const amounts=new Map()
      for(const ink of tile){
        assert(byPixel.has(ink))
        amounts.set(ink,1+(amounts.get(ink)||0))
      }
      if(amounts.size===2)dual++
      if(amounts.size===3)triple++
      assert(amounts.size>=1&&amounts.size<=3)
      const [a,b=a,c=a]=Array.from(amounts.keys(),k=>byPixel.get(k))
      const [u,v=0,w=0]=amounts.values()
      const actual=score(t,a,b,c,u,v,w)
      assert(Math.abs(actual-expected)<1e-10,JSON.stringify({colors,t,actual,expected}))
    }
    if(patterns.size>=3)multi++
  }
}
for(const screen of [false,true])
  for(const n of [1,2,3,4,8,12,21])test(Array.from({length:n},rgb),n<12?36:9,screen)
test(['000000','eeeeee','121212','121212','fefefe','010101','999999'],36)
test(['ff0000','00ff00','0000ff','ffff00','ff00ff','00ffff','000000','ffffff'],50)
assert(dual&&triple&&multi)
console.log('Exact agreement with exhaustive mixtures. Tiles using two and three colors',dual,triple)
