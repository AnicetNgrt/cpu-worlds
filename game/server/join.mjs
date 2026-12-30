// The gateway's side of game/stream: hands the strips of every picture to the joiner and gets one H.264 stream per player back.
// The joiner is a program of its own, so coding never holds up the gateway and a crash in it costs a few pictures, not the game.
import {spawn} from 'node:child_process';

const HEAD=36,CODED=32;

export class Joiner {
  // picture(player,{picture,key,gather,code,config,lights,units}): a coded picture, in order. lost(): it stopped, what it held is gone.
  constructor(program,{picture,lost}){this.program=program;this.picture=picture;this.lost=lost;this.ended=false;this.#start();}

  #start(){
    const child=this.child=spawn(this.program,[],{stdio:['pipe','pipe','inherit']});
    let parts=[],have=0,want=4;
    child.stdout.on('data',chunk=>{
      parts.push(chunk);have+=chunk.length;if(have<want)return;
      let all=parts.length===1?chunk:Buffer.concat(parts,have);
      for(want=4;all.length>=4;){
        want=4+all.readUInt32LE(0);if(all.length<want)break;
        const n=k=>all.readUInt32LE(4*k),config=CODED+n(6),lights=config+n(7);
        this.picture(n(1),{picture:n(2),key:!!n(3),gather:n(4)/1000,code:n(5)/1000,config:all.subarray(CODED,config),lights:all.subarray(config,lights),units:all.subarray(lights,want)});
        all=all.subarray(want);want=4;
      }
      parts=all.length?[all]:[];have=all.length;
    });
    const over=why=>{
      if(this.child!==child)return;this.child=null;if(this.ended)return;
      console.error('Joiner stopped:',why);this.lost();setTimeout(()=>{if(!this.ended)this.#start();},250);
    };
    child.on('error',e=>over(e.message));child.on('exit',(code,signal)=>over(signal??code));child.stdin.on('error',()=>{});
  }

  #tell(kind,player,at={},data){
    const to=this.child?.stdin;if(!to?.writable)return false;
    const b=Buffer.alloc(HEAD);b.writeUInt32LE(HEAD-4+(data?.length??0),0);b.writeUInt32LE(kind,4);b.writeUInt32LE(player,8);b.writeUInt32LE(at.picture??0,12);
    [at.count,at.x,at.y,at.w,at.h,at.left,at.top,at.width,at.height,Math.round((at.crf??0)*10)].forEach((v,k)=>b.writeUInt16LE(v??0,16+2*k));
    to.cork();to.write(b);if(data)to.write(data);to.uncork();return true;
  }
  // at: {picture,count,x,y,w,h,left,top,width,height,crf}. data: what the worker sent for the strip (stream/strip.hpp).
  strip(player,at,data){return this.#tell(1,player,at,data);}
  leave(player){this.#tell(2,player);}
  key(player){this.#tell(3,player);}
  close(){this.ended=true;this.child?.kill();}
}
