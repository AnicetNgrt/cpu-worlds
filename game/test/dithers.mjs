// Regenerate the texture atlas in game/page/mixtures.js with
// node game/test/dithers.mjs --print. Ordinarily check the shipped atlas.
// Ink numbers run from dark to light. Boundary conditions are periodic.
import {readFileSync} from 'node:fs'
import assert from 'node:assert/strict'
const binary=2**16-2,ternary=3**16-3*2**16+3
const bit=(x,y)=>1<<((x&3)+4*(y&3)),full=65535
const population=new Uint8Array(65536)
const metrics=Array.from({length:6},()=>new Int16Array(65536))
// Each description rewards a different arrangement of the same area.
// The first 16 numbers are the preferred positions of increasing light.
// The remaining weights reward contact along x, y and the two diagonals,
// then penalize loose ends. They act on all three shapes, including the
// middle one, so a threshold matrix alone cannot make the decision.
const targets=[
  [[0,12,3,15, 8,4,11,7, 2,14,1,13, 10,6,9,5],-3,-5,2,2,0],
  [[2,7,12,10, 6,13,14,3, 15,11,1,5, 9,0,4,8],3,2,0,5,5],
  [[2,0,3,1, 9,11,8,10, 7,6,4,5, 12,13,15,14],8,-5,1,1,3],
  [[2,9,7,12, 0,11,6,13, 3,8,4,15, 1,10,5,14],-5,8,1,1,3],
  [[0,3,5,1, 4,11,13,7, 6,12,15,9, 2,8,10,14],4,4,1,1,5],
  [[2,11,5,15, 1,8,4,13, 7,14,3,10, 6,12,0,9],1,2,1,1,6]
]
const tone=targets.map(()=>new Int16Array(65536))
for(let m=1;m<=full;m++){
  population[m]=population[m&(m-1)]+1
  let h=0,v=0,up=0,down=0,stray=0
  for(let i=0;i<16;i++)if(m&(1<<i)){
    const x=i&3,y=i>>2
    h+=+(!!(m&bit(x+1,y)))
    v+=+(!!(m&bit(x,y+1)))
    up+=+(!!(m&bit(x+1,y-1)))
    down+=+(!!(m&bit(x+1,y+1)))
    if(!(m&(bit(x+1,y)|bit(x-1,y)|bit(x,y+1)|bit(x,y-1))))stray++
  }
  for(let k=0;k<targets.length;k++){
    const [r,a,b,c,d,e]=targets[k]
    metrics[k][m]=a*h+b*v+c*up+d*down-e*stray
    tone[k][m]=tone[k][m&(m-1)]+r[31-Math.clz32(m&-m)]
  }
}
const atlas=[]
let pairs=0,triples=0
for(let k=0;k<targets.length;k++){
  const merit=metrics[k],r=tone[k],best=new Int16Array(289).fill(-32768)
  const first=new Uint16Array(289),last=first.slice()
  // A and C are disjoint nonempty sets. The complement B may be empty.
  // This visits each labeled binary and ternary 4 x 4 tile exactly once.
  for(let a=1;a<full;a++){
    const rest=full^a,base=merit[a]-r[a]*3,offset=population[a]*17
    for(let c=rest;c;c=(c-1)&rest){
      const b=rest^c,index=offset+population[c]
      if(!k){if(b)triples++;else pairs++}
      const score=base+merit[b]+merit[c]+r[c]*3
      if(score>best[index]){best[index]=score;first[index]=a;last[index]=c}
    }
  }
  const hex=x=>x.toString(16).padStart(4,'0')
  let data=''
  for(let a=1;a<16;a++)for(let c=1;c<=16-a;c++){
    const i=17*a+c
    assert(first[i]&&last[i]&&!(first[i]&last[i]))
    data+=hex(first[i])+hex(last[i])
  }
  atlas.push(data)
}
assert.equal(pairs,binary)
assert.equal(triples,ternary)
const literal='const atlas=[\n'+atlas.map(r=>"  '"+r+"'").join(',\n')+'\n]'
if(process.argv.includes('--print'))console.log(literal)
else assert(readFileSync(new URL('../page/mixtures.js',import.meta.url),'utf8').includes(literal))
console.error(pairs,'binary and',triples,'ternary tiles per lighting profile')
