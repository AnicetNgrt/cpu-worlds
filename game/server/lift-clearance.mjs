// Leave space for a moving return bearing between the two guideways.
// The landing plates and the walking path both start clear of this box.
const half=[14.01,50.28,4.61]
export function outside(a,b){
  let low=0,high=1
  for(let i=0;i<3;i++){
    const u=a[i],d=b[i]-u,h=half[i]
    if(Math.abs(d)<1e-10){
      if(Math.abs(u)>h)return true
      continue
    }
    const p=(-h-u)/d,q=(h-u)/d
    low=Math.max(low,Math.min(p,q))
    high=Math.min(high,Math.max(p,q))
    if(low>=high)return true
  }
  return false
}
export const choices=12,row=3+2*choices
export const lines=[]
for(const s of [-1,1]){
  const x=s*9.4
  lines.push([x,0,1.08],[x+5.33*s,0,.51],[x-5.33*s,0,.44],[s*.91,0,.47])
  for(const z of [-1,1])lines.push([x,z*5.41,.295],[x,z*6.28,.85,1],[x+6.17*s,z*.47,.61,1],
    [x+4.02*s,z*4.02,0,2],[x-4.02*s,z*4.02,0,2])
}
export function doorway(index,site){
  if(index>=8)return [index&2?50:-50,site===1?84:-84,index&1?42:-42]
  const bearing=3*Math.PI/8,r=index&1?5.18:-5.18
  return [(index&2?9.4:-9.4)+r*Math.cos(bearing),index&4?-4.12:0,r*Math.sin(bearing)]
}
