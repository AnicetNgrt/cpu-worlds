// The one place where the server gets the added height of new landforms. Same files and same C++ code as the picture (land.node, which game/build.py makes from land/ and the ground in scene/).
// The sediment budget is compiled into both the native module and renderer.
import {createRequire} from 'node:module'
import {readFileSync,openSync,readSync,closeSync,fstatSync} from 'node:fs'
const say=(k,w)=>{console.error(`landforms: ${k} left out: ${w}`);delete process.env[k]}
// Looked at before the module opens the file itself: a broken file must never stop a running server
if(process.env.PERI_RANGES)try{const f=openSync(process.env.PERI_RANGES,'r');try{const h=new Uint32Array(16);readSync(f,h,0,64,0);const size=fstatSync(f).size,r=new Uint32Array(32);if(h[0]!==0x31474e52||h[1]!==1||h[2]<1||h[2]>65535||size%4||size<64+128*h[2])throw Error('not a PERI_RANGES file');
  for(let k=0;k<h[2];k++){readSync(f,r,0,128,64+128*k);const n=r[1],l=r[2];if(n<64||n>8192||l<1||l>13||(n>>l-1)<4)throw Error('bad square '+k);let used=0;for(let i=0;i<l;i++)used+=(n>>i)**2;if(4*r[3]+2*used>size)throw Error('cut off in square '+k)}}finally{closeSync(f)}}catch(e){say('PERI_RANGES',e.message)}
const native=createRequire(import.meta.url)('./land.node')
export const landforms=native.state()
// PERI_RANGES_BROOKS=1 only together with a picture that has the brook rule for new land (a3639's brooks-patch): new islands get brooks of their own, and brooks on new land cut less deep
export const brooks=landforms.squares>0&&true
const solved=landforms.squares>0,valleys=landforms.valleys>0,pits=landforms.craters>0,dry=landforms.deserts>0,p=new Float64Array(18),RADIUS=[1e7,1.6e7,1.42e6,1.4e7,1.1e7]
function place(body,x,y,z){const k=RADIUS[body]/Math.sqrt(x*x+y*y+z*z);p[0]=body;p[1]=x*k;p[2]=y*k;p[3]=z*k}
// Metres of solved land at this direction; `inside` afterwards: 0 outside, 1 well inside a solved square, where other rules of relief stay out
export let inside=0
export function rise(body,x,y,z){if(!solved&&!(valleys&&body===0)&&!(pits&&body===2)){inside=0;return 0}place(body,x,y,z);native.rise(p);inside=p[5];return p[4]}
// Metres of the ground of Glacia, from the older land there
export function glacia(x,y,z,older){place(4,x,y,z);p[4]=older;native.glacia(p);return p[4]}
// Third fjord version: brooks on land cut by ice, from the picture's own ranges.hpp (land.node). Exactly 1 everywhere else and without PERI_RANGES_JOINTS=1
export const jointed=solved&&true&&brooks
if(jointed&&typeof native.brook!=='function')throw Error('landforms: PERI_RANGES_JOINTS=1 needs the land.node of the third fjord version')
// Borrowed scratch valid until the next landforms call, as for terrainContact.
export function drainageNode(face,i,j){
  p[0]=face;p[1]=i;p[2]=j;native.drainageNode(p)
  return Number.isFinite(p[3])?p:null
}
export function soaked(x,y,z){if(!jointed)return 1;place(0,x,y,z);native.brook(p);return p[4]}
export function gathered(x,y,z){if(!jointed)return 1;place(0,x,y,z);native.brook(p);return p[5]}
// Metres of sand on the land so far. land: metres above the water
export function sand(body,x,y,z,land,lake=0,margin=1e6,cover=0){if(!dry)return 0;place(body,x,y,z);p[6]=land;p[8]=lake;p[9]=margin;p[10]=cover;native.sand(p);return p[7]}
// One seed of a wild tree as the picture plants it: the cell of its lattice, the direction of its root, its rank, key and dice. Null: no tree
export function wildTree(cell,unit,rank,key,dice){
  p[0]=cell[0];p[1]=cell[1];p[2]=cell[2];p[3]=unit[0];p[4]=unit[1];p[5]=unit[2];p[6]=rank;p[7]=key;p[8]=dice;native.tree(p)
  return p[0]?{ground:p[1],height:p[2],girth:p[3],amount:p[4],type:p[5],leaning:p[6],turn:p[7],pine:p[8]===1}:null
}
// Borrowed scratch, valid only until the next landforms call.
// Frame already ran the river, settled bed, scree, island and sand rules.
export function terrainContact(x,y,z,range=0){
  place(0,x,y,z)
  p[6]=Number.isFinite(range)?range:0
  native.footing(p)
  return Number.isFinite(p[4])?p:null
}

// The solved shore replaces the seafloor by degrees. Seeds also need
// the climate and growth of the same patch of ground.
const islands=Boolean(process.env.PERI_ISLES)
export function raiseIsle(x,y,z,head){
  if(!islands)return {head,share:0}
  place(0,x,y,z);p[4]=head;native.island(p)
  return {head:p[4],share:p[5]}
}
export function islandAt(x,y,z){
  place(0,x,y,z);p[0]=1;native.island(p)
  return p[5]>.5?{head:p[4],share:p[5],green:p[6],cool:Boolean(p[7])}:null
}
