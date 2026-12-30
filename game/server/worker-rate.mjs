
// Static calibration belongs to a renderer connection. Worker ordinals
// are reusable, including after a replacement with a different CPU.
// Keep only counters here so disconnected workers and old configurations
// can be reclaimed. A newly supplied table binds to the current fleet.
const current=new Map()
const identity=new WeakMap()
const tables=new WeakMap()

export function noteRateOwner(node){
  if(identity.has(node))return
  const serial=(current.get(node.id)??0)+1
  current.set(node.id,serial)
  identity.set(node,serial)
}

export function bindStaticRates(cfg){
  const rates=cfg.elasticSpeed
  if(rates&&typeof rates==='object'&&!tables.has(rates))tables.set(rates,new Map(current))
}

export function staticRate(node,cfg){
  if(Number.isFinite(node.renderBaseline))return node.renderBaseline
  const rates=cfg.elasticSpeed,value=rates?.[node.id]
  if(!Number.isFinite(value)||value<=0)return
  const table=tables.get(rates)
  // Offline fixtures may use plain worker descriptions with no connection.
  if(!table)return value
  const serial=identity.get(node)
  if(serial===current.get(node.id)&&serial===(table.get(node.id)??1))return value
}
