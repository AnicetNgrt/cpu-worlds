// The encoder advances even when its answer loses a race. Bind its request
// to this connection before dispatch, and publish only a chain whose actual
// preceding request reached the same browser decoder.
const streams=new WeakMap(), requests=new WeakMap(), published=new WeakMap()
export const references={issued:0,keys:0,deltas:0,unknown:0,departed:0,broken:0,stale:0,skipped:0}
export function encoderOrder(node,views,tiles,direct){
  const sock=node.sock
  let table=streams.get(sock)
  if(!table)streams.set(sock,table=new Map())
  for(let i=0;i<tiles.length;i++){
    const tile=tiles[i],setting=direct[i],stream=setting.stream
    const frame=views[tile.view].frame
    const before=table.get(stream),token={frame}
    // Forgetting an idle stream forces a key picture, never a guess.
    if(!before&&table.size>=4096)table.delete(table.keys().next().value)
    table.set(stream,token)
    requests.set(tile,{node,sock,stream,before,token})
    ++references.issued
  }
}
function skip(s,why){
  ++references[why]
  s.reset=s.broken=true
  s.handoff=null
  return null
}
export function sourceOf(tile,live,s,frame,stream){
  const q=requests.get(tile)
  if(!q||q.token.frame!==frame||q.stream!==stream)return skip(s,'unknown')
  if(!live||q.node!==live||q.sock!==live.sock||q.sock.destroyed)return skip(s,'departed')
  return q
}
export function referenceHeader(s,q,header){
  const last=published.get(s)
  if(last&&last.frame>=q.token.frame)return skip(s,'stale')
  if(header.key){
    header.shard.ref=0
  }else{
    if(!last||last!==q.before||!Number.isSafeInteger(last.frame)||last.frame<=0)return skip(s,'broken')
    header.shard.ref=last.frame
  }
  return true
}
export function committed(s,q,header){
  published.set(s,q.token)
  if(header.key)++references.keys
  else ++references.deltas
}
export function abandoned(s){skip(s,'skipped')}
