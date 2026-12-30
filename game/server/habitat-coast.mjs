// Pelagos. The quay lies on the sea geoid, with +z directed offshore.
// Basis derived in lab/tandem/habitat/survey.mjs. The same normal and
// tangent vectors are used for tree roots, camera motion and geometry.
export const shoreUp=[-0.5952848253336052, 0.6133398817011537, 0.5190858948597564]
export const shoreX=[-0.7651284953298113, -0.6299742284498497, -0.1330821442694533]
export const shoreZ=[-0.24538614949071244, 0.4763891906874371, -0.8442979193592096]
export const seaRadius=10007790
export const shoreNames=['Haven Reach','Ferry landing','Breakwater']
export function shorePoint(x,z){
  return [seaRadius*shoreUp[0]+x*shoreX[0]+z*shoreZ[0],
          seaRadius*shoreUp[1]+x*shoreX[1]+z*shoreZ[1],
          seaRadius*shoreUp[2]+x*shoreX[2]+z*shoreZ[2]]
}
export function urbanFootprint(x,z){
  return z>-742&&z<211&&x>-1070&&x<686
}
export function clearedCoast(u,v,w){
  if(Math.abs(u-shoreUp[0])>.00021||Math.abs(v-shoreUp[1])>.00021||Math.abs(w-shoreUp[2])>.00021)return false
  return urbanFootprint(seaRadius*(u*shoreX[0]+v*shoreX[1]+w*shoreX[2]),
                        seaRadius*(u*shoreZ[0]+v*shoreZ[1]+w*shoreZ[2]))
}
