// Elevator cars in the camera packet: free pilot slots 12, 11, 10, three cars each. The packet keeps its size; slots 15 (clock), 14 (next moment) and 13 (exposure view) belong to pool.mjs.
// id "CAR1"; per car three floats: code = 1 + lane + 8*type + 32*seed + 2048*own + 4096*waiting; height in metres; rest of the height + 16*k, k = roll/pi*4096.
export const TAG=0x31524143,FIRST=68,SHIP=40
export function putCars(b,at,pilots,cars){
  for(let n=0,slot=12;n<cars.length&&slot>=10&&pilots<=slot;n+=3,slot--){
    const q=at+FIRST+SHIP*slot
    cars.slice(n,n+3).forEach((c,i)=>{
      const high=Math.fround(c.height),k=Math.round(c.roll/Math.PI*4096)
      b.writeFloatLE(1+c.lane+8*c.type+32*c.seed+2048*Number(!!c.own)+4096*Number(!!c.waiting),q+12*i)
      b.writeFloatLE(high,q+12*i+4);b.writeFloatLE(c.height-high+16*k,q+12*i+8)
    })
    b.writeUInt32LE(TAG,q+36)
  }
}
// Up to fifteen other pilots can be in a picture. The rider's own car needs one slot: with more than twelve others, a rider's picture leaves out those farthest away, never his car.
export function seated(c){
  if(!(c.cars?.[0]?.own&&c.peers.length>12))return c
  const far=q=>Math.hypot(q.pos[0]-c.pos[0],q.pos[1]-c.pos[1],q.pos[2]-c.pos[2]),near=new Set([...c.peers].sort((a,b)=>far(a)-far(b)).slice(0,12))
  return {...c,peers:c.peers.filter(q=>near.has(q))}
}
