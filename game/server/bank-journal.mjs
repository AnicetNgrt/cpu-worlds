// A crash can leave an unused temporary file. Only "current.json" names a
// routed generation. Every change records the fallback generation as well.
import {constants,openSync,closeSync,writeFileSync,fstatSync,readFileSync,
        renameSync,fsyncSync,mkdirSync,unlinkSync,realpathSync,lstatSync} from 'node:fs'
import {randomUUID} from 'node:crypto'
import {join,resolve} from 'node:path'

export class Journal {
  #dir
  #path
  #ordinal
  constructor(dir) {
    this.#dir=resolve(dir)
    mkdirSync(this.#dir,{recursive:true,mode:0o700})
    const meta=lstatSync(this.#dir)
    if (!meta.isDirectory() || meta.uid!==process.getuid() ||
        (meta.mode&0o077)!==0 || realpathSync(this.#dir)!==this.#dir)
      throw Error('private release directory required')
    this.#path=join(this.#dir,'current.json')
    this.#ordinal=this.read()?.ordinal??0
  }
  read(){return this.#read(this.#path)}
  #read(path){
    let fd
    try {
      fd=openSync(path,constants.O_RDONLY|constants.O_NOFOLLOW)
      const st=fstatSync(fd)
      if(!st.isFile() || st.uid!==process.getuid() || st.nlink!==1 ||
          (st.mode&0o077)!==0 || st.size>65536)throw Error('journal identity changed')
      const record=JSON.parse(readFileSync(fd,'utf8'))
      if (!Number.isSafeInteger(record.ordinal) || record.ordinal<=0 ||
          record.format!==1 || !record.to?.image)throw Error('journal format')
      return record
    } catch (e) {
      if(e.code==='ENOENT') return null
      throw e
    } finally { if(fd!==undefined)closeSync(fd) }
  }
  extend(epoch,prior,to,deployment,reserve=null) {
    const old=this.read()
    if(!old || old.ordinal!==this.#ordinal || old.epoch!==epoch || old.why!=='publish' ||
       !old.from || old.to.image!==to.image || old.to.revision!==to.revision ||
       old.to.members.length!==prior.members.length ||
       old.to.members.some((id,i)=>prior.members[i]!==id))throw Error('active roster changed')
    if(reserve && old.from.image!==reserve.replace)throw Error('previous roster changed')
    const record={...old,to,deployment,from:reserve?.plan??old.from}
    const backup={...record,from:to,to:record.from,why:'rollback',epoch:epoch+1,ordinal:epoch+1}
    this.#write(join(this.#dir,'restore-'+(epoch%2)+'.json'),backup)
    this.#sync()
    this.#write(this.#path,record)
    try{this.#sync()}catch(e){this.warning=e.code||'directory sync failed'}
  }
  commit({to,from,why,epoch,highest,deployment}) {
    const current=this.read()
    if((current?.ordinal??0)!==this.#ordinal ||
       (current?.to.image??null)!==(from?.image??null) ||
       (current?.to.revision??null)!==(from?.revision??null) ||
       epoch!==this.#ordinal+1)
      throw Error('active revision changed')
    const record={format:1,ordinal:this.#ordinal+1,at:Date.now(),epoch,highest,why,to,from,deployment}
    // Prepare the reversal in the same directory and filesystem before
    // publishing. Alternate slots protect the previous fallback when a
    // later publication cannot finish. No fresh allocation is necessary
    // to restore the earlier version after disk exhaustion.
    const spare=n=>join(this.#dir,'restore-'+(n%2)+'.json')
    if(from&&why==='publish'){
      const backup={...record,from:to,to:from,why:'rollback',epoch:epoch+1,ordinal:epoch+1}
      this.#write(spare(epoch),backup)
      this.#sync()
    }
    try{this.#write(this.#path,record)}
    catch(e){
      if(!['ENOSPC','EDQUOT'].includes(e.code)||why==='publish'||why==='drain')throw e
      const path=spare(epoch-1),saved=this.#read(path)
      if(!saved||saved.epoch!==epoch||saved.ordinal!==epoch||saved.why!=='rollback'||
        saved.from?.image!==from?.image||saved.to?.image!==to?.image||
        saved.highest!==highest||JSON.stringify(saved.deployment)!==JSON.stringify(deployment))
        throw e
      renameSync(path,this.#path)
      this.warning=e.code+' used reserved rollback'
    }
    this.#ordinal++
    try{this.#sync()}catch(e){this.warning=e.code||'directory sync failed'}
  }
  #sync(){
    const d=openSync(this.#dir,constants.O_RDONLY|constants.O_DIRECTORY)
    try{fsyncSync(d)}finally{closeSync(d)}
  }
  #write(target,record) {
    const encoded=JSON.stringify(record)+'\n'
    if(Buffer.byteLength(encoded)>65536)throw Error('release journal too large')
    const tmp=join(this.#dir,'.'+randomUUID())
    const fd=openSync(tmp,'wx',0o600)
    try{
      try {
        writeFileSync(fd,encoded)
        fsyncSync(fd)
      } finally {closeSync(fd)}
      renameSync(tmp,target)
    } catch (e){
      try{unlinkSync(tmp)}catch{}
      throw e
    }
  }
}
