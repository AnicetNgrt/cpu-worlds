import {spawn} from 'node:child_process'
import {existsSync} from 'node:fs'
import {performance} from 'node:perf_hooks'

export function avcAvailable(cfg){
  return cfg.video===true&&cfg.w===1920&&cfg.h===1080&&existsSync('./encoder')
}

// One sequential encoder per AVC pilot. Keep no input backlog. A dropped or
// obsolete prediction chain is discarded before an IDR resumes presentation.
export class Encoder {
  constructor(cfg,onError){
    this.proc=spawn('./encoder',[String(cfg.w),String(cfg.h),cfg.preset||'ultrafast',
      String(cfg.threads||2),String(cfg.crf||16),String(cfg.maxKbps??40000)],{stdio:['pipe','pipe','inherit']})
    this.closed=false
    this.busy=false
    this.force=true
    const err=()=>{
      if(!this.closed){this.close();onError()}
    }
    this.proc.on('error',err)
    this.proc.stdin.on('error',err)
    this.proc.stdout.on('error',err)
    this.proc.on('exit',err)
    let header=Buffer.allocUnsafe(20),payload=null,offset=0
    this.proc.stdout.on('data',data=>{
      for(let pos=0;pos<data.length;){
        if(!this.busy||this.closed)return err()
        const target=payload||header
        const n=Math.min(target.length-offset,data.length-pos)
        data.copy(target,offset,pos,pos+n)
        pos+=n
        offset+=n
        if(offset<target.length)continue
        offset=0
        if(!payload){
          const bytes=header.readUInt32LE(0)
          if(!bytes||bytes>12e6||this.frame!==header.readUInt32LE(4))return err()
          payload=Buffer.allocUnsafe(bytes)
        }else{
          this.busy=false
          clearTimeout(this.timer)
          const send=this.done
          this.done=null
          const avcMs=Math.round((performance.now()-this.begin)*1000)/1000
          const key=!!header.readUInt32LE(8)
          send(payload,{codec:'h264',avc:'avc1.42C02A',key,avcMs,jpegDecode:header.readUInt32LE(12)/1e3,avcEncode:header.readUInt32LE(16)/1e3})
          payload=null
        }
      }
    })
    this.err=err
  }
  put(frame,bytes,done){
    if(this.closed||this.busy)return false
    this.frame=frame
    this.busy=true
    this.done=done
    this.begin=performance.now()
    const header=Buffer.allocUnsafe(12)
    header.writeUInt32LE(bytes.length)
    header.writeUInt32LE(frame,4)
    header.writeUInt32LE(+this.force,8)
    this.force=false
    this.timer=setTimeout(this.err,1500)
    this.proc.stdin.cork()
    this.proc.stdin.write(header)
    this.proc.stdin.write(bytes)
    this.proc.stdin.uncork()
    return true
  }
  close(){
    this.closed=true
    this.done=null
    clearTimeout(this.timer)
    this.proc.kill()
  }
}
