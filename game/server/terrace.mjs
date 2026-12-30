// The same three balanced tangent planes as render/terrace.hpp.
export const terraces=[
  {
    "id": 2,
    "radius": 1420000,
    "x": [
      -0.9248004327417395,
      0.03151691789802711,
      -0.3791448845585297
    ],
    "up": [
      -0.36062477230608236,
      0.2449032003160807,
      0.8999845532419587
    ],
    "z": [
      0.12121853488587427,
      0.9690351419639799,
      -0.2151208042913828
    ],
    "index": 157542,
    "center": 6542.485,
    "wx": 1510,
    "wz": 745,
    "sx": 0,
    "sz": 0,
    "feather": 500
  },
  {
    "id": 3,
    "radius": 14000000,
    "x": [
      -0.19233717794298702,
      -0.9508084260100639,
      -0.24283687324867426
    ],
    "up": [
      -0.5484413229786665,
      -0.10105462412114652,
      0.830060285878769
    ],
    "z": [
      -0.8137681028587553,
      0.29283322894097713,
      -0.5020260698386724
    ],
    "index": 16621,
    "center": 8584.156,
    "wx": 1135,
    "wz": 860,
    "sx": 0,
    "sz": 0,
    "feather": 500
  },
  {
    "id": 4,
    "radius": 11000000,
    "x": [
      0.9768018958051893,
      0.16070993578924228,
      -0.14152869988099787
    ],
    "up": [
      -0.023534858422278544,
      0.7374627808758671,
      0.6749775976000064
    ],
    "z": [
      0.21284775495746075,
      -0.6559885390473301,
      0.7241373280311671
    ],
    "index": 34794,
    "center": 8202.716,
    "wx": 776,
    "wz": 465,
    "sx": 0,
    "sz": 0,
    "feather": 500
  }
]
const dot=(v,a,b,c)=>a*v[0]+b*v[1]+c*v[2]
export function terraceWeight(id,a,b,c,margin=0){
  if(id<2||id>4)return 0
  const q=terraces[id-2],r=q.radius+q.center
  if(Math.abs(a-q.up[0])*r>3840+margin*2||Math.abs(b-q.up[1])*r>3840+margin*2||
     Math.abs(c-q.up[2])*r>3840+margin*2)return 0
  const x=Math.max(0,Math.abs(r*dot(q.x,a,b,c))-q.wx-margin)
  const z=Math.max(0,Math.abs(r*dot(q.z,a,b,c))-q.wz-margin)
  const t=Math.max(0,Math.min(1,1-Math.sqrt(x*x+z*z)/q.feather))
  return t*t*(3-2*t)
}
export function terraceHeight(id,a,b,c,ground,texture){
  const w=terraceWeight(id,a,b,c)
  if(!w)return ground
  const q=terraces[id-2],r=q.radius+q.center
  const x=r*dot(q.x,a,b,c),z=r*dot(q.z,a,b,c)
  const cosine=Math.sqrt(1-(x*x+z*z)/(r*r))
  const plane=q.center+(x*x+z*z)/(r*cosine*(1+cosine))
  const small=Math.max(-.338,Math.min(.338,texture))*.518
  return ground+w*(plane+small-ground)
}
