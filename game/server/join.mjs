// The gateway's side of game/stream: hands the pieces of every picture to the joiner and gets one H.264 stream per player back.
// The joiner is a program of its own, so coding never holds up the gateway and a crash in it costs a few pictures, not the game.
import {spawn} from 'node:child_process';

const HEAD=28,CODED=32,PIECE=1,LEAVE=2,KEY=3,BEGIN=4,DROP=5;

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

  #tell(kind,player,picture=0,at=[],crf=0,data){
    const to=this.child?.stdin;if(!to?.writable)return false;
    const b=Buffer.alloc(HEAD);b.writeUInt32LE(HEAD-4+(data?.length??0),0);b.writeUInt16LE(kind,4);b.writeUInt16LE(Math.round(crf*10),6);b.writeUInt32LE(player,8);b.writeUInt32LE(picture,12);
    at.forEach((v,k)=>b.writeUInt16LE(v,16+2*k));
    to.cork();to.write(b);if(data)to.write(data);to.uncork();return true;
  }
  // Every picture begins here, in the order in which they are to be shown. Up to three of a player may be under way, a fourth pushes the oldest out.
  begin(player,picture,{w,h,crf}){return this.#tell(BEGIN,player,picture,[0,0,w,h],crf);}
  // A piece of any even size, in any order, from any machine. Of two for the same place the first counts. The picture is whole when they cover it.
  // left, top: where its place begins in what the worker drew. data: what the worker sent (worker/server/strip.hpp), or nothing: the pixels of the picture before stay.
  piece(player,picture,{x,y,w,h,left=0,top=0},data){return this.#tell(PIECE,player,picture,[x,y,w,h,left,top],0,data);}
  drop(player,picture){this.#tell(DROP,player,picture);}      // it will not be finished: those after it wait no longer
  leave(player){this.#tell(LEAVE,player);}
  key(player){this.#tell(KEY,player);}
  close(){this.ended=true;this.child?.kill();}
}
