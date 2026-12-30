// An active volume lives inside the renderer after the corresponding
// disk file and receipt expire. It remains a valid interpolation endpoint
// for that one connected worker. A new connection has an empty activeFields.
export function resident(node,image,recorded){
  return !image||node.activeFields?.[image.channel]===image.id||recorded(node,image)
}

// Freshest common state, in descending receipt order. Workers outside
// the admitted set stay in the normal synchronizing path. All active
// renderers are given the same *two* endpoints, even after a long gap.
export function chooseEpoch(nodes,records,last,stamp,recorded){
  const quorum=Math.ceil(.68*nodes.length)
  if(!nodes.length)return
  const allowed=(ready,age)=>ready===nodes.length||ready>=quorum&&age>2100
  let restart
  for(const image of records){
    if(last&&(image.id===last.id||image.received<=last.received))continue
    const age=stamp-image.received
    const ready=nodes.filter(n=>recorded(n,image))
    if(!allowed(ready.length,age))continue
    if(!last)return {image,previous:null,mode:'initial'}
    const overlap=ready.filter(n=>resident(n,last,recorded)).length
    if(allowed(overlap,age))return {image,previous:last,mode:'advance'}
    // A partition can outlive the seven stored receipts. In that case
    // use a fresher consecutive pair, verified in full on each recipient.
    // Wait long enough for an ordinary late transfer to catch up first.
    const interval=Math.max(1000,last.interval)
    const gap=stamp-last.at
    if(!(gap>=interval*2.5))continue
    const previous=records.find(p=>p.id!==image.id&&p.received<image.received&&
      p.step+8===image.step&&p.size===image.size&&p.channel===image.channel)
    if(previous&&allowed(ready.filter(n=>resident(n,previous,recorded)).length,age))
      return {image,previous,mode:'rebase'}
    // A single complete image is a valid degenerate pair if no two
    // consecutive common snapshots survive. No individual VM may mix
    // that image with its own former state.
    if(!restart&&gap>=interval*4&&overlap<quorum)restart={image,previous:null,mode:'reset'}
  }
  return restart
}
