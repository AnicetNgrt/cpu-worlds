// The gateway's log lines never hold up the game. Imported first by main.mjs.
// Node writes the log to a FILE synchronously: a disk that hangs stops the main thread. To a pipe or socket it keeps every unread line in memory without a limit, and stands too
// as soon as any other process that shares the pipe turns it to "blocking".
// Here the main thread never touches the log: each line goes into a ring in shared memory, SIZE bytes, and a thread of its own writes it out, in order. Only that thread can hang.
// What no longer fits is dropped and counted; the next line written names the count. The oldest lines stay, so the lines of the start are never the ones dropped.
// At a crash and at the planned end the main thread waits for the thread to finish what is left, at most LAST ms.
// Nothing in here may throw or log.
import fs from 'node:fs'
import {Worker,isMainThread,workerData} from 'node:worker_threads'
const SIZE=1<<20,CHUNK=1<<16,LAST=1000,AGAIN=20,HEAD=32,HOT=8192,PUT=0,OUT=1,LOST=2,NAP=3,HOTN=4      // head: bytes put in | bytes written out (both run round at 2^32) | lines the thread could not write | never changes | bytes of the crash that go before everything else
export const lines={dropped:0,most:0,errors:0}
const targets=[],now=()=>performance.now()
class Target{
  constructor(fd,h){this.fd=fd;this.h=h;this.lost=0;this.again=0;const m=new SharedArrayBuffer(HEAD+HOT+SIZE);this.memory=m;this.head=new Int32Array(m,0,8);this.hot=new Uint8Array(m,HEAD,HOT);this.ring=new Uint8Array(m,HEAD+HOT);this.thread()}
  // The thread goes on where the one before it stopped: both counts lie in the shared memory.
  thread(){
    const w=new Worker(new URL(import.meta.url),{workerData:{logLines:this.memory,fd:this.fd},execArgv:[],resourceLimits:{maxOldGenerationSizeMb:32,maxYoungGenerationSizeMb:4}});w.unref();this.alive=true
    w.on('error',()=>{lines.errors++});w.on('exit',()=>{this.alive=false;if(this.again++<100)setTimeout(()=>{try{this.thread()}catch{lines.errors++}},1000).unref()})
  }
  used(){return Atomics.load(this.head,PUT)-Atomics.load(this.head,OUT)>>>0}
  put(b){
    const at=Atomics.load(this.head,PUT)>>>0,i=at%SIZE,n=Math.min(b.length,SIZE-i);this.ring.set(n<b.length?b.subarray(0,n):b,i);if(n<b.length)this.ring.set(b.subarray(n),0)
    Atomics.store(this.head,PUT,at+b.length|0);Atomics.notify(this.head,PUT);const u=this.used();if(u>lines.most)lines.most=u
  }
  // the count of the dropped lines, as a line of its own; `more` bytes must still fit behind it
  name(more){
    const k=Atomics.exchange(this.head,LOST,0);this.lost+=k;lines.dropped+=k;if(!this.lost)return true
    const n=Buffer.from(`Log: ${this.lost} lines dropped here, nobody took them in time\n`);if(this.used()+n.length+more>SIZE)return false
    this.lost=0;this.put(n);return true
  }
  add(b){if(!b.length)return;if(this.used()+b.length>SIZE||!this.name(b.length)){this.lost++;lines.dropped++;return}this.put(b)}
  // At the end: true when all that was left is out, false when `until` is past.
  last(until){
    while(this.alive){      // no thread: nobody can write these lines, and nobody hangs; Node still prints a crash itself
      const o=Atomics.load(this.head,OUT);if(this.name(0)&&this.used()===0)break;const ms=until-now();if(ms<=0)return false;Atomics.wait(this.head,OUT,o,Math.min(ms,20))
    }
    try{this.h?.setBlocking(false)}catch{}      // what Node itself prints behind this (the crash) must not wait either
    return true
  }
}
let ended=-1e9
export function lastLines(ms=LAST){let all=true;try{const until=now()+ms;for(const t of targets)if(!t.last(until))all=false}catch{}ended=now();return all}
// A crash: Node prints it itself once all lines are out. Whoever takes the lines too slowly for that gets the crash first, before what still waits.
function crash(e){
  if(lastLines(LAST*.6))return
  try{
    const t=targets.at(-1),b=Buffer.from('\n'+String(e?.stack??e)+'\n').subarray(0,HOT);t.hot.set(b);Atomics.store(t.head,HOTN,b.length);Atomics.notify(t.head,PUT)
    const until=now()+LAST*.4;while(Atomics.load(t.head,HOTN)&&now()<until)Atomics.wait(t.head,HOTN,b.length,20)
  }catch{}
  ended=now()
}
function take(stream,fd){
  const s=fs.fstatSync(fd),pipe=s.isFIFO()||s.isSocket();if(!pipe&&!s.isFile())return      // a terminal or /dev/null: as before
  const key=s.dev+':'+s.ino;let t=targets.find(t=>t.key===key);if(!t){t=new Target(fd,pipe?stream._handle:null);t.key=key;targets.push(t)}
  stream.write=(chunk,code,done)=>{
    if(typeof code==='function'){done=code;code=undefined}
    try{t.add(typeof chunk==='string'?Buffer.from(chunk,code):Buffer.from(chunk))}catch{lines.errors++}
    if(done)process.nextTick(done)
    return true
  }
}
function writeOut({logLines:m,fd}){
  const head=new Int32Array(m,0,8),ring=new Uint8Array(m,HEAD+HOT)
  for(;;){
    const hot=Atomics.load(head,HOTN)
    if(hot){const b=Buffer.from(new Uint8Array(m,HEAD,hot));for(let k=0;k<b.length;)try{k+=fs.writeSync(fd,b,k)}catch(e){if(e.code==='EAGAIN')Atomics.wait(head,NAP,0,AGAIN);else if(e.code!=='EINTR')break}Atomics.store(head,HOTN,0);Atomics.notify(head,HOTN)}
    const put=Atomics.load(head,PUT),out=Atomics.load(head,OUT)>>>0,n=put-out>>>0;if(!n){Atomics.wait(head,PUT,put);continue}
    const i=out%SIZE,b=Buffer.from(ring.subarray(i,Math.min(i+n,i+CHUNK,SIZE)));let k=0
    try{k=fs.writeSync(fd,b)}catch(e){
      if(e.code==='EAGAIN'){Atomics.wait(head,NAP,0,AGAIN);continue}
      if(e.code==='EINTR')continue
      k=b.length;let l=0;for(let j=b.indexOf(10);j>=0;j=b.indexOf(10,j+1))l++;Atomics.add(head,LOST,l)      // reader gone, disk full: this piece is lost and counted
    }
    Atomics.store(head,OUT,out+k|0);Atomics.notify(head,OUT)
  }
}
if(!isMainThread){if(workerData?.logLines)writeOut(workerData)}
else{
  try{take(process.stdout,1)}catch{lines.errors++}
  try{take(process.stderr,2)}catch{lines.errors++}
  process.on('uncaughtExceptionMonitor',crash)
  // A thread that still hangs in the write would keep the process from ending for as long as the reader or the disk hangs: then it is ended the hard way.
  process.on('exit',()=>{if(!lastLines(now()-ended<100?0:LAST))process.kill(process.pid,'SIGKILL')})
}
