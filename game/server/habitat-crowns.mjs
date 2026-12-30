// The same service corridor carries different equipment in each orbit.
// Span, heat rejection area and the root fittings depend on the kind
// of city under it. Distances use the common station plan's units.
// All ribs are pressure lofts with real caps and chamfers. Mirroring
// happens in the keel generator, before collision and solar projection.
export function crown(world,style,append){
  const line=(m,...p)=>append(m,false,...p)
  const pair=(m,...p)=>append(m,true,...p)
  const deck=[105,158,78,94,152][style]
  const shoulder=[102,133,77,114,81][style]
  const arm=[306,269,339,234,296][style]
  const sill=[34,48,20,27,47][style]
  const rail=['cerulean','thermal','oxidized','burnish','brass'][style]
  // Tilt every pressure span towards one of the two longitudinal
  // service corridors. The offset leaves the central sight line open.
  const skew=[12,-29,41,-52,36][style]
  if(world===0){
    // Pelagos. Two ribs carry a transparent circulation gallery over
    // the wet farm. The head houses meet through a covered aqueduct.
    const u=deck+53
    const a=shoulder+21
    pair('shield',[-417,34,sill,27,29,33],[-292,83,deck-15,37,44,31],
      [-212,a,u-8,25,18,37],[128+skew,a+19,u+4,22,18,47],
      [262+skew,91,deck-3,36,36,43],[388+skew,41,sill+10,23,22,41])
    pair('brass',[-262,a-18,u-27,19,10,26],[-221,a+19,u,8,13,31],
      [134+skew,a+37,u+11,8,11,26],[201+skew,a+11,u-7,14,9,24])
    pair('greenhouse',[-254,a-7,u-4,17,14,49],[-191,a,u+13,26,23,63],
      [97+skew,a+18,u+23,23,21,67],[183+skew,a+11,u+4,17,9,38])
    line(rail,[-89,0,u+4,a+8,7,23],[-68,0,u+13,a+37,16,34],[-43,0,u+7,a+12,9,22])
    line('panorama',[-58,0,u+18,a+11,8,11],[-48,0,u+13,a+7,7,17])
    for(let i=0;i<3;i++){
      const z=-198+i*127,x=a+i*7,y=u+15+i*4
      pair(i===1?'thermal':rail,[z,x,y,29,23,55],[z+11,x+1,y+1,29,23,55])
    }
  }else if(world===1){
    // Aurelia. An exposed, crossed-baseline receiver is carried clear
    // of the hot deck. Conductive edge bands brace each reflector.
    const u=deck+41,w=arm+47
    line('graphite',[-347,0,sill,47,19,38],[-241,0,u-39,58,46,32],
      [-109,0,u-14,26,22,41],[79,0,deck-5,21,24,42],[157,0,sill,33,23,34])
    pair(rail,[-286,27,deck-17,24,25,29],[-163,102,u+7,65,21,26],
      [-31,191,u+23,54,24,36],[263+skew,w-19,u-27,22,12,31])
    pair('gold',[-73,166,u+25,32,14,41],[41,223,u+37,70,21,32],
      [167+skew,w-52,u+13,61,17,21],[296+skew,w,u-39,11,6,36])
    pair('cerulean',[-41,175,u+13,37,8,21],[72,254,u+19,79,9,22],
      [233+skew,w-16,u-18,33,7,17])
    // A cooled central receiver and two thinner outriggers.
    line('radiator',[-195,0,u+6,91,16,27],[-139,0,u+27,123,17,21],[-111,0,u+17,98,11,24])
    line('ceramic',[-181,0,u+11,12,13,43],[-112,0,u+52,28,21,34],[247,0,u+49,8,7,33])
    line('brass',[221,0,u+49,11,9,33],[249,0,u+49,12,10,39],[271,0,u+48,5,4,34])
    for(let j=0;j<2;j++){
      const z=5+(114+skew)*j
      pair(j?'thermal':'composite',[z,201+77*j,u+29-8*j,58,24,29],
        [z+7,208+77*j,u+29-8*j,59,24,29])
    }
  }else if(world===2){
    // Cinder. Bermed ore elevators run between pressure caissons. The
    // bridge across the two silos is an offset inspection gallery.
    const u=deck+38,a=shoulder+11
    line('graphite',[-346,0,sill,63,27,32],[-254,0,deck,144,31,16],
      [192+skew,0,deck+8,151,27,13],[294+skew,0,sill+11,51,24,39])
    for(let i=0;i<2;i++){
      const z=-233+(211+skew)*i,h=u+22*i
      pair('ceramic',[z,a-7,deck+9,43,32,26],[z+32,a,h,61,56,28],
        [z+139,a+8,h+3,57,51,24],[z+164,a-5,deck+9,34,32,26])
      pair(i?rail:'cerulean',[z+47,a,h+6,64,59,32],[z+72,a+2,h+6,64,59,30])
      pair('graphite',[z+63,a,h+48,31,22,29],[z+132,a+7,h+48,32,16,21])
      pair('radiator',[z+68,a,h+68,28,6,31],[z+117,a+5,h+63,24,6,29])
    }
    const c=48+skew
    line('shield',[c,0,u+24,a,16,26],[c+38,0,u+38,a+31,20,17],[c+45,0,u+29,a,11,18])
    line('stateroom',[c+35,0,u+37,a,8,18],[c+48,0,u+34,a-7,8,21])
    line('brass',[c-16,-21,u+17,21,9,37],[c+14,-23,u+61,24,12,31],[c+87,-39,u+51,12,8,37])
  }else if(world===3){
    // Short, hot orbit. A folded ceramic sunshade stands off on a
    // ventilated keel. Gold edges turn down to cover the return ducts.
    const u=deck+66,w=arm-22
    line(rail,[-385,0,sill,43,22,32],[-297,0,u-35,65,48,31],
      [-134,0,u-11,49,22,29],[207,0,u+4,35,26,28],[388,0,sill,42,21,31])
    for(let i=0;i<3;i++){
      const z=-344+(211+skew/4)*i,t=w-41*Math.abs(i-1),h=u+9*i
      line('thermal',[z,0,h-6,104,10,19],[z+84,0,h+17,t,14,21],[z+202,0,h+5,t-21,8,18])
      pair('gold',[z+14,124,h-8,14,12,18],[z+82,t-9,h+16,16,18,27],[z+212,t-28,h,11,9,23])
      pair('graphite',[z+22,27,h-21,33,15,29],[z+113,t-15,h-12,11,23,32])
      line(i===1?'brass':'composite',[z+153,0,h+12,t-8,14,18],[z+167,0,h+9,t-11,13,23])
    }
    line('greenhouse',[-307,0,u+7,27,11,18],[-121,0,u+37,21,18,51],[241,0,u+29,31,12,37])
  }else{
    // Cold outer transfer. Four bifacial solar paddles feed the
    // insulated trunk through structural busbars. No free-facing ends
    // rely on an invisible support.
    const u=deck+36,w=arm+54
    line('ceramic',[-434,0,sill,36,21,29],[-376,0,u-17,57,29,23],
      [166,0,u+9,37,17,34],[331,0,sill,62,18,31])
    for(let i=0;i<4;i++){
      const z=-413+i*166,d=(i<2?i:3-i),t=w-67+67*d,h=u+7*i
      pair(i%2?rail:'brass',[z,16,h-33,37,15,21],[z+52,157,h-1,151,13,13],
        [z+98,t-34,h+6,37,8,23])
      pair('solar',[z+17,132,h-1,66,8,13],[z+73,t*.48+37,h+10,t*.47,12,19],
        [z+149+skew/4,t-49,h+23,63,6,19])
      pair('shield',[z+37,99,h+2,38,12,32],[z+143+skew/4,t-32,h+21,13,9,31])
    }
    line('panorama',[-281,0,u+3,44,7,27],[-132,0,u+20,36,17,21],[143,0,u+22,34,11,33])
  }
}
