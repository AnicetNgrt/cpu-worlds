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
// The half tone in a smooth transition is a one-pixel checker. At
// quarter tone the marks sit two pixels apart. The other tips break the
// edges into staggered steps, short strokes and pin lights. They all
// use the same grid and orientation of the underlying half tone.
const targets=[
  [[0,8,2,10, 12,4,14,6, 3,11,1,9, 15,7,13,5],0,0,0,0,0],
  [[0,7,12,9, 8,2,5,14, 11,4,1,10, 6,13,15,3],1,0,1,3,1],
  [[0,2,11,13, 14,9,4,7, 12,6,1,3, 5,8,15,10],3,-2,1,0,1],
  [[0,14,12,5, 2,9,6,8, 11,4,1,15, 13,7,3,10],-2,3,0,1,1],
  [[0,10,6,13, 11,3,8,4, 5,9,1,12, 15,2,14,7],0,-1,1,1,0],
  [[0,8,5,13, 1,4,15,11, 10,14,3,7, 12,6,2,9],1,2,0,2,2]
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
