// The clouds and rain of Pelagos as the game plays them: hours of weather that planets/live/weather.cpp has computed and stored, and between two hours their mixture.
// The folder holds one file for each hour of air, <second of the game>.air packed with zstd, and may grow while it is played. After the last file the same days come again.
// Every machine with the same files makes the same clouds for the same step, to the bit. Where the weather does not go on by itself, after the last file,
// when new files come after that, or when no step came for a while, it changes slowly over ten minutes and never jumps.
import {readdirSync,readFileSync} from 'node:fs'
import {zstdDecompressSync} from 'node:zlib'
const HEAD=32,SIZE=6563872,W=640,H=320,LAYERS=8,ALL=W*H*LAYERS,DAY=494.3,FADE=600,STEP=6.4 // seconds of the game: from noon to noon on Pelagos, a change of weather that nobody sees as a jump, and one volume
function mix(a,b,part){ // part: 0 to 1 of b
  const out=Buffer.allocUnsafe(SIZE),share=Math.round(256*part),keep=256-share
  for(let i=HEAD;i<SIZE;i++)out[i]=a[i]*keep+b[i]*share+128>>8
  return out
}
const ease=t=>t*t*(3-2*t)
export class StoredWeather {
  constructor(folder,origin){Object.assign(this,{folder,origin,bad:new Set(),open:new Map(),last:null,from:null,then:0,changed:-Infinity});this.look()}
  look(){
    this.hours=readdirSync(this.folder).filter(f=>/^\d+\.air$/.test(f)&&!this.bad.has(f)).map(f=>[Number.parseInt(f,10),f]).sort((a,b)=>a[0]-b[0])
    if(!this.hours.length)throw Error('No stored weather')
  }
  read([second,name]){
    let raw=this.open.get(second)
    if(!raw){
      const file=zstdDecompressSync(readFileSync(this.folder+'/'+name),{maxOutputLength:SIZE})
      if(file.length!==HEAD+4*ALL||file.readUInt32LE()!==0x32524941)throw Error('Not an hour of weather')
      raw=Buffer.allocUnsafe(SIZE)      // the file has first all drops, then all ice, rain and snow; the game has the four side by side, and the first column once more at the end of a row
      for(let n=0;n<4;n++)for(let y=0,o=HEAD+n;y<LAYERS*H;y++){const row=HEAD+n*ALL+y*W;for(let x=0;x<=W;x++,o+=4)raw[o]=file[row+(x<W?x:0)]}
    }
    this.open.delete(second);this.open.set(second,raw) // the one used last is the last to go
    if(this.open.size>3)this.open.delete(this.open.keys().next().value)
    return raw
  }
  at(second){
    for(;;){
      const n=this.hours.findIndex(h=>h[0]>=second),i=n<0?this.hours.length-1:n,b=this.hours[i],a=i&&b[0]>second?this.hours[i-1]:b
      let hour=a
      try{
        const p=this.read(a),q=this.read(hour=b)
        return mix(p,q,a===b?0:Math.min(1,(second-a[0])/(b[0]-a[0])))
      }catch(e){
        console.warn('Stored weather',hour[1],e.message);this.bad.add(hour[1]);this.look()
      }
    }
  }
  // The weather of this second of the game
  sky(now){
    const first=this.hours[0][0],last=this.hours.at(-1)[0]
    if(now>=first&&now<=last)return this.at(now)
    const span=last-first,loop=span>DAY?Math.floor(span/DAY)*DAY:span
    if(!loop)return this.at(first)
    const past=((now-last)%loop+loop)%loop,here=this.at(last-loop+past)
    return past<FADE?mix(this.at(last),here,ease(past/FADE)):here
  }
  // The volume for this step of the simulation, which left its machine at `sent` (ms). It is seen one step later.
  volume(sequence,sent){
    const now=(sent-this.origin)/1000+STEP
    const end=this.hours.at(-1)[0];if(sequence%8===0)this.look()
    if(this.last&&(Math.abs(now-this.then)>3*STEP||now>end&&this.hours.at(-1)[0]!==end)){this.from=this.last;this.changed=now}
    let out=this.sky(now)
    const t=(now-this.changed)/FADE
    if(t<1)out=mix(this.from,out,ease(Math.max(0,t)));else this.from=null
    this.last=out;this.then=now
    out.writeUInt32LE(0x31524941);out.writeUInt32LE(sequence,4);out.writeUInt16LE(1,8);out[10]=4;out[11]=8;out.writeUInt16LE(640,12);out.writeUInt16LE(320,14)
    out.writeDoubleLE(256*(sequence-1),16);out.writeUInt32LE((SIZE-HEAD)/4,24);out.writeUInt32LE(190741,28)
    return out
  }
}
