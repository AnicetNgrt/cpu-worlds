// The Solenne industrial loop. Local axes and all lengths below are in metres.
// Four transfer lanes, each with a returning insulated tank and a tender.
// Time is the shared simulation clock. Clamps close only at zero relative speed.
export const lanes=[468,548,628,708]
export const tank=[6.058,2.591,2.438]
export const cycle=190
//     t     trolley   lift     ship rail     ship lift   fuel   feed   receiver
export const keys=[
  [  0,       153,    2.4,      153,           0,         0,     0,     0],
  [  7,       153,    8.4,      153,           0,         0,     0,     0],
  [ 20,       120,    8.4,      153,           0,         0,     0,     0],
  [ 27,       120,    2.4,      153,           0,         0,     0,     0],
  [ 29,       120,    2.4,      153,           0,         0,     1,     0],
  [ 46,       120,    2.4,      153,           0,         1,     1,     0],
  [ 48,       120,    2.4,      153,           0,         1,     0,     0],
  [ 55,       120,    8.4,      153,           0,         1,     0,     0],
  [ 68,       153,    8.4,      153,           0,         1,     0,     0],
  [ 75,       153,    2.4,      153,           0,         1,     0,     0],
  [ 82,       153,    8.4,      153,           0,         1,     0,     0],
  [121,       153,    8.4,     1088,         224,         1,     0,     0],
  [123,       153,    8.4,     1088,         224,         1,     0,     1],
  [142,       153,    8.4,     1088,         224,         0,     0,     1],
  [144,       153,    8.4,     1088,         224,         0,     0,     0],
  [183,       153,    8.4,      153,           0,         0,     0,     0],
  [190,       153,    2.4,      153,           0,         0,     0,     0]
]
export function transfer(t,i){
  const u=((t+i*cycle/lanes.length)%cycle+cycle)%cycle
  const j=keys.findIndex(k=>k[0]>u)
  const a=keys[j-1],b=keys[j]
  const phase=(u-a[0])/(b[0]-a[0])
  const s=phase*phase*(3-2*phase)
  const [,z,y,v,travel,level,feed,receiver]=a.map((n,k)=>n+(b[k]-n)*s)
  // Tangentially level at both endpoints. Loft over the receiving deck
  // on approach so feet and tank never cross its lip.
  const fraction=(v-153)/935
  const h=travel+400*fraction*(1-fraction)
  const x=lanes[i]
  return {x,u,level,feed,receiver,
    spreader:[x,y+tank[1],z],tender:[x,h,v],
    crate:u<75?[x,y,z]:[x,h+2.4,v]}
}

export function refinery({box,egg,drum,rod,bridge,nameplate}){
  const tau=Math.PI*2
  // Trussed utility crossing. Two independent pipes under the protected deck.
  bridge(387,31,412,31,0,17)
  for(const s of [-1,1]){
    rod(s===1?'brass':'steel',387,-7,s*7+33,420,-7,s*7+33,2.7)
    for(let i=0;i<8;i++){
      const t=i/8
      rod('shell',386+33*t,-7,s*7+33,388+33*t,-7,s*7+33,3.2)
    }
  }
  // Hull. An enclosed processing floor just below the rail level.
  box('keel',588,-21,34,358,37,173)
  box('steel',588,-6,39,369,9,180)
  box('shell',588,-2.35,39,374,3.85,181)
  box('roof',588,-.4,39,372,.8,181)
  box('saffron',588,-16,34,362,7.5,174)
  box('amber',588,-12,34,363,.69,175)
  // Two long buoyancy cells with structural ties.
  for(const side of [-1,1]){
    const z=34+side*79
    egg('shell',588,-57,z,371,86,80)
    for(let j=-4;j<=4;j++){
      const x=588+j*35
      const r=Math.sqrt(1-(j*35/185.5)**2)
      rod(j===0?'saffron':'steel',x-2.7,-57,z,x+2.7,-57,z,43.72*r)
      rod('brass',x+2.69,-57,z,x+3.89,-57,z,43.5*r)
      rod('keel',x,-17,z-side*6,x,-54,z+side*41*r,2.3)
    }
    for(let i=0;i<5;i++){
      box('keel',434+77*i,-7,34+side*94,73,4,8)
      box(i%2?'amber':'signal',434+77*i,-6.43,34+side*98,69,.65,1.1)
    }
  }
  // Four collector nacelles. Support and supply risers pass into the
  // hull. Canted bracing terminates at the collector instead of in midair.
  for(const x of [477,699])for(const z of [-18,81]){
    const core=(f,y,w,h)=>drum(f,x,y,z,w,h,w)
    core('keel',-102,56,101)
    core('steel',-137,61,24)
    core('saffron',-131,62,7)
    core('signal',-149,59,1.46)
    core('shell',-170,45,43)
    core('steel',-192,54,9)
    core('keel',-206,62,22)
    core('saffron',-216,68,8)
    core('steel',-222,67,5.1)
    core('signal',-225,61,1.57)
    core('keel',-226,58,1.82)
    core('signal',-227,45,.59)
    for(let k=0;k<8;k++){
      const a=k*tau/8,s=Math.sin(a),c=Math.cos(a)
      rod(k%2?'steel':'brass',x+s*29,-50,z+c*29,x+s*29,-131,z+c*29,2.8)
      rod('keel',x+s*28,-141,z+c*28,x+s*26,-202,z+c*26,1.6)
      rod('steel',x+s*33,-211,z+c*33,x+s*25,-169,z+c*25,1.4)
    }
  }
  for(const z of [1,67]){
    rod('brass',493,-146,z,683,-146,z,3.47)
    rod('steel',494,-142,z,682,-142,z,1.47)
    for(const x of [477,699])for(const s of [-1,1]){
      rod('steel',x,-126,z,588+66*s,-30,z,3.17)
    }
  }
  // Beaded vertical fractionators. Alternating high pressure sections,
  // valve galleries, and a short inspection ladder cage on the front.
  function column(x,z,h,r,shell='porcelain'){
    drum('keel',x,6,z,r*2.35,12,r*2.35)
    drum(shell,x,h*.5,z,r*2,h,r*2)
    egg(shell,x,h,z,r*2,r*1.72,r*2)
    for(let j=12;j<h-3;j+=13){
      drum('steel',x,j,z,r*2+.57,.66,r*2+.57)
    }
    for(let j=20;j<h-4;j+=39){
      drum('steel',x,j,z,r*2+4,2.41,r*2+4)
      drum(j%3?'brass':'saffron',x,j+1.57,z,r*2+4.22,1.63,r*2+4.22)
      drum('amber',x,j-1,z,r*2+4.4,.28,r*2+4.4)
    }
    for(const s of [-1,1]){
      rod('brass',x+s*r*.82,7,z+r*.67,x+s*r*.82,h-3,z+r*.67,r*.107)
      rod('steel',x+s*.63,0,z+r+1.18,x+s*.63,h-3,z+r+1.18,.136)
    }
    drum('keel',x,h+r*.8,z,r*.72,.87,r*.72)
    drum('steel',x,h+r*.8+3,z,r*.23,6,r*.23)
    egg('amber',x,h+r*.8+6,z,1.07,1.4,1.07)
  }
  column(588,18,204,17.4)
  column(548,4,156,10.8,'shell')
  column(628,4,166,10.8,'shell')
  column(536,55,91,9.1)
  column(640,55,94,9.1)
  column(566,69,55,7.35,'shell')
  column(610,69,56,7.35,'shell')
  // An inspection derrick supported at four different feet.
  for(const s of [-1,1])for(const u of [-1,1]){
    const point=(h,a=s,b=u)=>[588+a*(49-h*.146),h,18+b*(54-h*.168)]
    rod('saffron',...point(0),...point(234),2.08)
    for(let i=0;i<9;i++){
      const h=i*26
      rod('steel',...point(h),...point(h+26,s,-u),1.24)
      rod('steel',...point(h),...point(h+26,-s,u),1.24)
      rod('brass',...point(h),...point(h,-s,u),1.36)
    }
  }
  box('keel',588,230,18,41,9,41)
  box('signal',588,232,18,41.4,.64,41.4)
  box('shell',588,235,18,39,3,39)
  box('saffron',588,240,18,27,9,27)
  rod('steel',588,243,18,588,271,18,1.59)
  egg('amber',588,271,18,2,2,2)
  // Paired surge accumulators, support legs and links to the cold boxes.
  for(const side of [-1,1]){
    const x=588+side*115
    for(const z of [12,74]){
      const r=z===12?34:24
      const y=22+r
      egg('porcelain',x,y,z,r*2,r*2,r*2)
      drum('saffron',x,y,z,r*2+.37,r*.22,r*2+.37)
      drum('keel',x,y-r*.149,z,r*2+.31,.88,r*2+.31)
      drum('steel',x,y+r-1,z,14,4,14)
      drum('brass',x,y+r+1.5,z,10,2,10)
      drum('steel',x,y+r+4,z,4,5,4)
      rod('steel',x,y+r+6,z,588+side*52,y+r+6,z,1.79)
      rod('steel',588+side*52,y+r+6,z,588+side*52,0,z,1.79)
      for(let j=0;j<8;j++){
        const a=tau*j/8
        const u=x+Math.sin(a)*r*.72,v=z+Math.cos(a)*r*.72
        rod('keel',u,0,v,u,y,v,1.86)
        rod('brass',u,6,v,x+.77*(u-x),y-6,z+.77*(v-z),1.08)
      }
    }
    // Control block and front maintenance hall.
    box('steel',588+side*163,21,34,28,42,110)
    box('atrium',588+side*163,41,63,29,24,64)
    box('shell',588+side*163,54,63,35,3.1,69)
    box('signal',588+side*163,52,94,30,.57,4)
    for(let j=0;j<6;j++){
      const z=89-j*22
      box('keel',588+side*176,24,z,7,48,3.89)
    }
  }
  box('steel',588,8,98,162,16,19)
  box('shell',588,16.3,98,164,1.43,23)
  box('atrium',588,13.4,106,158,4.7,4.2)
  box('keel',588,13.34,108.7,62,5.36,1.7)
  nameplate('GAS TRANSFER',588,13.38,109.63,3.37,'amber',1.22)
  for(let i=0;i<lanes.length;i++){
    const x=lanes[i]
    // Cavern and catenary rail over the loading tender.
    box('keel',x,-4.37,150,46,6.6,55)
    box('brass',x,-1.59,150,48,1.5,56)
    box('roof',x,-.55,150,47,1.1,56)
    box('steel',x,1.2,120,7.3,2.4,4.3)
    box('brass',x,2.26,120,7.62,.26,4.52)
    box('steel',x-6,1.9,120,3.85,3.8,3.6)
    box('keel',x-6,3.54,120,4.43,.93,3.74)
    rod('brass',x-6,3.4,120,x-6,3.4,104,1)
    rod('steel',x-6,3.4,104,x-6,3.4,83,1)
    for(const s of [-1,1]){
      for(const z of [114,157]){
        box('steel',x+14*s,10,z,1.18,20,1.33)
        box('saffron',x+14*s,1.21,z,2.24,2.42,2.4)
        rod('brass',x+14*s,11,z,x+8*s,19,z,.37)
        box('steel',x,19,z,29.3,1.58,1.3)
      }
      box('saffron',x+s*3.86,19.5,136,1.92,1.96,53)
      box('steel',x+s*3.86,20.72,136,1.55,.59,53.42)
      for(let k=0;k<12;k++)drum(k%3?'signal':'amber',x+s*19,.198,132+k*3.8,.39,.39,.39)
      box('steel',x+s*21,.62,152,.17,1.24,42)
      rod('steel',x+s*13,-54,127,x+s*17,-5,171,1.3)
    }
    box('keel',x,19.64,163.1,11,2.99,.64)
    nameplate('B0'+(i+1),x,19.66,163.45,1.65,'white',1.48)
  }
  // The receiving bunker has four reclaim collars. Its loading apron
  // extends 60 m beyond the cryogenic storage hull.
  box('keel',588,211,1138,316,22,171)
  box('shell',588,222,1138,320,3.5,172)
  box('roof',588,223.75,1138,319,.5,172)
  box('brass',588,217,1138,321,1.65,173)
  box('signal',588,215.5,1138,321,.77,173)
  egg('steel',588,205,1169,340,86,105)
  for(const x of lanes){
    box('steel',x-15,230,1088,2.4,12,2.8)
    box('keel',x-9.57,236,1088,13.43,1.4,2.74)
    rod('brass',x-15,237.07,1088,x-15,237.07,1162,.56)
    rod('brass',x-15,237.07,1088,x-4.29,237.07,1088,.56)
    rod('steel',x-15,228.5,1088,x-9.5,236,1088,.39)
    rod('brass',x-4.29,237.07,1088,x-4.29,234.25,1088,.56)
    rod('shell',x,252,1168,x,252,1222,27.56)
    egg('shell',x,252,1168,55.12,55.12,55.12)
    egg('shell',x,252,1222,55.12,55.12,55.12)
    for(let k=0;k<5;k++)rod(k%2?'brass':'keel',x,252,1164+k*14,x,252,1167+k*14,28.2)
    rod('steel',x,270,1168,x,270,1124,3.7)
    rod('steel',x,270,1124,x,221,1124,3.7)
    rod('steel',x,224,1124,x,224,1109,1.91)
    for(let j=0;j<10;j++){
      const v=x+20*(j%2?1:-1)
      box('amber',v,224.12,1062+11*Math.floor(j/2),.53,.24,7)
    }
  }
  for(const s of [-1,1]){
    const x=588+s*176
    egg('shell',x,235,1158,44,74,236)
    rod('steel',x,235,1216,x,235,1253,19)
    rod('signal',x,235,1253,x,235,1256,15)
    for(let j=0;j<4;j++)rod('saffron',x,235,1117+j*27,x,235,1121+j*27,28)
    rod('steel',x,221,1166,x-s*40,221,1166,21)
  }
  box('steel',588,263,1194,22,111,31)
  box('atrium',588,312,1188,54,12,52)
  box('shell',588,319,1188,62,3.36,54)
  rod('brass',588,320,1192,588,349,1192,1.48)
  egg('red',588,349,1192,2.1,2.1,2.1)
}
