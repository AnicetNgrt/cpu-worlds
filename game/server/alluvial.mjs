// Static site chemistry shared with render/alluvial.hpp. Inputs are
// pressure and bed data from the same authoritative surface solve.
const clip=x=>Math.min(1,Math.max(0,x))
const ramp=x=>{x=clip(x);return x*x*(3-2*x)}
export function assemble(p,s){
  const timber=p.conifer+p.deciduous+p.humid+p.savanna
  const dry=clip(.041+p.scrub*1.35+p.grass*.47+p.savanna*1.04-p.humid*.51)
  const seed=ramp(timber*12+p.grass*2.3+p.scrub*1.2)
  const physical=seed*ramp((.67-p.tundra)*2.5)
  const odds=2.6*s.available*physical*(.24+.76*ramp(dry*1.63))
  s.available=odds/(1+odds)
  s.reed*=physical
  const exchanged=.79*s.available
  const bank=clip(1-timber-(p.grass+p.scrub+p.tundra+p.sedges))
  const taken=exchanged*(p.grass+p.scrub+p.savanna+bank*.84)
  const live=1-s.loss,dead=s.loss*timber
  const hot=clip(.11+p.humid*.82+p.savanna*.45)
  const emergent=s.reed*.84
  p.conifer*=live
  p.deciduous=(p.deciduous+taken*(1-hot))*live
  p.humid=(p.humid+taken*hot)*live
  p.savanna*=((1-exchanged)*live)
  p.grass*=1-exchanged
  p.scrub*=1-exchanged
  p.sedges+=emergent*(p.grass+p.scrub+dead)
  p.grass*=1-emergent
  p.scrub*=1-emergent
  return p
}
