// Extend file lifetimes independently of visible solver history. Each receiver
// is the sole publisher and remover of files in its own directory.
import {statSync} from 'node:fs'
import {performance} from 'node:perf_hooks'

export const horizon=60_000
export function lifetime(remove, {now=()=>performance.now(), wall=Date.now,
                           metadata=statSync, schedule=setTimeout, cancel=clearTimeout}={}){
  const entries=new Map()
  function publish(name){
    const previous=entries.get(name)
    if(previous?.timer)cancel(previous.timer)
    entries.set(name,{until:now()+horizon})
  }
  function retire(name){
    let prior=entries.get(name)
    if(!prior){
      // An earlier sidecar instance may have published this file. Keep any
      // unexpired hold across rejoin. Never treat a partial file as published.
      if(name.endsWith('.next')||name.endsWith('.tmp'))return remove(name)
      const row=metadata(name,{throwIfNoEntry:false})
      if(!row)return
      const age=Math.max(0,wall()-row.mtimeMs)
      prior={until:now()+horizon-age}
      entries.set(name,prior)
    }
    if(prior.timer)return
    function due(){
      if(entries.get(name)!==prior)return
      const delay=prior.until-now()
      if(delay>0){
        prior.timer=schedule(due,Math.ceil(delay))
        prior.timer.unref()
        return
      }
      entries.delete(name)
      remove(name)
    }
    due()
  }
  return {publish,retire}
}
