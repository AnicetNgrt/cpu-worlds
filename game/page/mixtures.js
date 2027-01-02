// Compile a palette into small prints. Everything in this file runs when
// choosing colors, independently of screen size and frame rate.
;(()=>{
'use strict'
// Run a flat brush across the paper once, with a narrow broken tip.
// Reuse the marks in each orientation. No random choices during a flight.
let strokes
function brush(){
  if(strokes)return strokes
  const marks=new Int16Array(128*128)
  let seed=237891
  function draw(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296}
  function layer(count,length,thickness,amount){
    for(let i=0;i<count;i++){
      const x=draw()*128|0,y=draw()*128|0,n=length*(.6+.84*draw())|0
      const width=1+(draw()*thickness|0),slope=draw()*.32-.16
      const p=Math.round((draw()-.5)*amount)
      for(let j=0;j<n;j++){
        const top=y+Math.round(j*slope),tip=j>n*.68
        for(let k=0;k<width;k++){
          if(tip&&k&&k+j>=n)break
          const at=((top+k)&127)*128+((x+j)&127)
          marks[at]+=tip?p>>1:p
        }
      }
    }
  }
  layer(440,14,5,21)
  layer(1740,6,2,31)
  layer(1300,3,1,16)
  return strokes=marks
}
// All binary and ternary 4 x 4 layouts reduced by coverage. Equal
// coverage has identical color. Keep the best arrangement for each type
// of light. game/test/dithers.mjs generates and verifies these masks.
const atlas=[
  '00011000000110400001504000015050000152500001525800015a5800015a5a00017a5a00017ada0001fada0001fafa0001fbfa0001fbfe0001fffe04011000040110400401504004015050040152500401525804015a5804015a5a04017a5a04017ada0401fada0401fafa0401fbfa0401fbfe04051000040510400405504004055050040552500405525804055a5804055a5a04057a5a04057ada0405fada0405fafa0405fbfa05051000050510400505504005055050050552500505525805055a5805055a5a05057a5a05057ada0505fada0505fafa05251000052510400525504005255050052552500525525805255a5805255a5a05257a5a05257ada0525fada85251000852510408525504085255050852552508525525885255a5885255a5a85257a5a85257ada85a5100085a5104085a5504085a5505085a5525085a5525885a55a5885a55a5a85a57a5aa5a51000a5a51040a5a55040a5a55050a5a55250a5a55258a5a55a58a5a55a5aa5a71000a5a71040a5a75040a5a75050a5a75250a5a75258a5a75a58ada71000ada71040ada75040ada75050ada75250ada75258adaf1000adaf1040adaf5040adaf5050adaf5250afaf1000afaf1040afaf5040afaf5050afbf1000afbf1040afbf5040efbf1000efbf1040efff1000',
  '00014000000160000001608000016084000161840001618c0001698c0001699c0001699e0001799e000179de00017bde0001fbde0001ffde0001fffe00214000002160000021408400216084002161840021618c0021698c0021699c0021699e0021799e002179de00217bde0021fbde0021ffde0421400004216000042160800421608404216184042169848401698c0421699c0421699e8401799e042179de04217bde0421fbde8421400084216000842160808421608484216184842169848421698c8421699c8421799c8421799e842179de84217bde8621400086216000862160808621608486216184862169848621619c8621699c8621799c8621799e862179de8661400086616000866160808661608486616184866169848661698c8661699c8661699e8661799e8663400086636000866360048663608486636184966169849661698c9661699c9661699e9663400096636000966360049663608496636184966369849663698c9663699c9673400096736000967360809673608496736184967369849673698c967b4000967b6000967b6004967b6084967b6184967b69849e7b40009e7b60009e7b40849e7b60849e7b61849f7b40009f7b60009f7b60809f7b6084bf7b40009f7f60009f7f6080bf7f4000bf7f4080bfff4000',
  '0001400000014008000140180001401c0001403c0001c03c0001c13c0001e13c0001f13c0001f1bc0001f1fc0001f3fc0001f3fe0001fffc0001fffe0003400000034008000340180003401c0003c01c0003c11c0003c13c0003e13c0003f13c0003f1bc0003f1fc0003f3fc0003fbfc0003fffc0403400004034008040340180403401c0403c01c0403c11c0403c13c0403e13c0403f13c0403f1bc0403f3bc0403f3fc0403fbfc0c0340000c0340100c0340180c03401c0c03411c0c03413c0c03c13c0c03e13c0c03f13c0c03f33c0c03f3bc0c03f3fc0e0340000e0341000e0341080e03410c0e03411c0e03c11c0e03c13c0e03e13c0e03f13c0c43f1bc0c43f3bc0e4340000e4341000e4341080e43410c0e43411c0e43413c0e43c13c1e03e13c0e43e1bc0e43f1bc0ec340000ec340100ec341100ec341180ec3411c0ec3413c0ec3c13c1e43e13c1e43e1bc1ec340001ec340101ec340181ec3c1101ec3411c1ec3c11c1ec3c13c1ec3e13c3ec340003ec340103ec340183ec3c1103ec3411c3ec3c11c3ec3c13cbec340003ee340103ee341103ee3c1103ee3411c3ee3c11cbfc34000bee34010bee34110bee3401cbee3411cbfe34000bfe34010bee74018bfe3401cbfe74000bfe74010bfe74018bfef4000bfef4010bfff4000',
  '00010800000118000001180200011902000119220001992200019926000199a60001b9a60001b9ae0001bbae0001bbee0001bbfe0001ffee0001fffe00110800001118000011180200111902001199020011992200119926001199a60011b9a60011b9ae0011bbae0011bbee0011fbee0011ffee04110800041118000411180204111902041199020411992204119926041199a60211b9a60411b9e60411b9ee0411bbee0411fbee44110800441118004411180244111902441119064411192644119926441199a64411b9a64411b9e64411b9ee4411bbee44510800445118004451180244511902445119064451990644519926441999a64611b9a64611b9e64611b9ee46510800465118004651180446511904465119064651192644599986445999a64619b9a64619b9e646590800465918006651180266511902665119066651192646599926465999a64659b9a666590800665908026659180266591902665919066659990666599926665999a6e659080066790802667918026679190266d9190666d9990666d99926e6d90800e679080266f9180266f9190266f9190666f99906e6dd0800e6f90802e6f91802e6f91902e6f91906e6fd0800e6fd0802e6fd1802e6fd1902e7fd0800e7fd0802e7fd1802f7fd0800f7fd0802f7ff0800',
  '00011000000150000001500800015808000158180001581a00015a1a00015a5a0001da5a0001da5e0001db5e0001dbde0001dbfe0001fbfe0001fffe04011000040150000401500804015808040158180401581a04015a1a04015a5a0401da5a0401da5e0401db5e0401dbde0401dbfe0401fbfe24011000240150002401500824015808240158182401581a24015a1a24015a5a2401da5a2401da5e2401db5e2401dbde2401dbfe24211000242150002421500824215808242158182421581a24215a1a24215a5a2421da5a2421da5e2421db5e2421dbde24a1100024a1500024a1500824a1580824a1581824a1581a24a15a1a24a15a5a24a1da5a24a1da5e24a1db5e25a1100025a1500025a1500825a1580825a1581825a1581a25a15a1a25a15a5a25a1da5a25a1da5e25a5100025a5500025a5500825a5580825a5581825a5581a25a55a1a25a55a5a25a5da5aa5a51000a5a55000a5a55008a5a55808a5a55818a5a5581aa5a55a1aa5a55a5aa5e51000a5e55000a5e55008a5e55808a5e55818a5e5581aa5e55a1aa7e51000a7e55000a7e55008a7e55808a7e55818a7e5581aa7e71000a7e75000a7e75008a7e75808a7e75818a7f71000a7f75000a7f75008a7f75808aff71000aff75000aff75008afff1000afff5000efff1000',
  '0001004000010240000100c8001002c8001003c8001013c800101bc800019bc800019bca0001bbca0001bbce0001bbee0001ffce0001ffee0001fffe0011004000110240001100c8001102c8001103c8001113c8001193c800119bc800119bca0011bbca0011bbce0011bbee0011bfee0011ffee003102000031024000310248003102c8003103c8003113c8003193c800319bc800319bca0031bbca0031bbce4011bbee4011bfee441102004411024044110248441102c8441103c8441113c8441193c844119bc804319bca0431bbca4411bbce4411bbee443102004431024044310248443102c8443103c8443113c8443193c844319bc84431bbc84431bbca4431bbce443500404435024044350248443502c8443503c8443513c8443593c844359bc844359bca4435bbca643502006435024064350248643502c8643503c8643513c8643513ca64359bc864359bca643700406437024064370248643702c8643703c8643713c8643793c864379bc86c3700406c370240e43702486c3702c86c3703c86c3713c86c3793c8ec370040ec370240ec3700c8ec3702c8ec3703c8ec3713c8fc370040ed370240ecb70248ed3702c8ed3712c8fd370200fd370240edb70248fd3702c8fdb70040fdb70240fdb70248fdbf0040fdbf0240ffbf0040'
]
const count=atlas.length
const screens=atlas.map(row=>{
  const out=new Uint8Array(17*17*16)
  let at=0
  for(let a=1;a<16;a++)for(let c=1;c<=16-a;c++){
    const dark=parseInt(row.slice(at,at+4),16),light=parseInt(row.slice(at+4,at+8),16)
    for(let i=0;i<16;i++)out[16*(17*a+c)+i]=dark>>i&1?0:light>>i&1?2:1
    at+=8
  }
  return out
})
// Binary masks for either side of a band, indexed by dark coverage.
const pairs=screens.map(mask=>[4,8,12].map(dark=>{
  const start=16*(17*dark+16-dark)
  return mask.subarray(start,start+16)
}))
function lab(r,g,b){
  const linear=x=>x<10.315?x/3294.6:((x/255+.055)/1.055)**2.4
  const x=linear(r),y=linear(g),z=linear(b)
  const l=Math.cbrt(.41222147*x+.53633254*y+.05144599*z)
  const m=Math.cbrt(.21190350*x+.68069955*y+.10739696*z)
  const s=Math.cbrt(.08830246*x+.28171884*y+.62997870*z)
  return [.21045426*l+.79361779*m-.00407205*s,
    1.97799850*l-2.42859221*m+.45059371*s,
    .02590404*l+.78277177*m-.80867577*s]
}
function swatch(hex){
  const n=parseInt(hex,16),r=n>>16,g=n>>8&255,b=n&255
  const [l,a,v]=lab(r,g,b)
  return {l,a,b:v,pixel:new Uint32Array(new Uint8Array([r,g,b,255]).buffer)[0]}
}
const diff=(x,y,z)=>x*x+y*y+z*z
function blend(p,q,f){
  return {l:p.l+(q.l-p.l)*f,a:p.a+(q.a-p.a)*f,b:p.b+(q.b-p.b)*f}
}

// Imported colors aim at the light seen across a small group of screen
// pixels. A 1.44 power lies between averaging their sRGB numbers and
// averaging radiance. Weight errors in brightness above chroma errors.
function display(p){
  const x=(p.l+.3963377774*p.a+.2158037573*p.b)**3
  const y=(p.l-.1055613458*p.a-.0638541728*p.b)**3
  const z=(p.l-.0894841775*p.a-1.291485548*p.b)**3
  const channel=c=>c<0?0:c>1?1:(c<=.0031308?12.92*c:1.055*c**(1/2.4)-.055)**1.44
  const r=channel( 4.0767416621*x-3.3077115913*y+.2309699292*z)
  const g=channel(-1.2684380046*x+2.6097574011*y-.3413193965*z)
  const b=channel(-.0041960863*x-.7034186147*y+1.707614701*z)
  return {l:.24*r+.6*g+.16*b,a:.38*(r-g),b:.32*(b-g)}
}
// All palette pairs and triples, with 16 indivisible places to fill.
// Score = squared color error of the mixture + a small price for ink
// contrast. This favors quiet mixtures over unrelated bright specks.
// If x is the vector from target to ink, q its share of the tile:
// score = (1-price) * |sum(q*x)|^2 + price * sum(q*|x|^2).
function printer(colors,screen=false){
  const price=screen?.083:.046,weight=1-price
  const stock=[...new Set(colors.map(x=>x.toLowerCase()))].map(swatch).sort((a,b)=>a.l-b.l)
  const coords=screen?stock.map(display):stock
  const n=stock.length,xd=new Float64Array(n),yd=xd.slice(),zd=xd.slice(),sq=xd.slice()
  const g=xd.slice(),id=new Uint32Array(n)
  let best,u,v,w,au,av,aw,nearest
  function take(a,b,c,i,j,k){
    const d=weight*diff(xd[a]*i+xd[b]*j+xd[c]*k,yd[a]*i+yd[b]*j+yd[c]*k,zd[a]*i+zd[b]*j+zd[c]*k)/256+
      price*(sq[a]*i+sq[b]*j+sq[c]*k)/16
    if(d<best){
      best=d;u=a;v=b;w=c;au=i;av=j;aw=k
    }
  }

  // A tangent to the convex score gives a lower bound valid for every
  // combination. Tightening it is optional. Even a loose tangent cannot
  // reject an ink that could improve the result.
  // Move the tangent to the closest point of the lifted color hull.
  // Our coordinates have three dimensions, so at most four inks are
  // needed for the bound. This is not a restriction on the search below.
  const support=new Uint32Array(4),next=support.slice(),face=support.slice()
  const matrix=new Float64Array(12)
  function bound(first){
    let x=xd[first],y=yd[first],z=zd[first],lo=0,used=1
    support[0]=first
    for(let step=0;;step++){
      let min=Infinity,to=first
      for(let i=0;i<n;i++){
        const d=g[i]=price*sq[i]+2*weight*(x*xd[i]+y*yd[i]+z*zd[i])
        if(d<min){min=d;to=i}
      }
      lo=min-weight*diff(x,y,z)
      if(step===20||best-lo<1e-12)break
      let present=false
      for(let i=0;i<used;i++)if(support[i]===to)present=true
      if(present)break
      const a=xd[to],b=yd[to],c=zd[to]
      let score=sq[to],newSize=1
      next[0]=to
      x=a;y=b;z=c
      // Test the faces containing the new point. Minimize the quadratic
      // on their affine span and accept only interior barycentric weights.
      faces:for(let bits=1;bits<(1<<used)&&bits<15;bits++){
        let d=0
        for(let j=0;j<used;j++)if(bits&(1<<j))face[d++]=support[j]
        for(let i=0;i<d;i++){
          const u=face[i],l=xd[u]-a,h=yd[u]-b,k=zd[u]-c
          for(let j=0;j<d;j++){
            const v=face[j]
            matrix[4*i+j]=l*(xd[v]-a)+h*(yd[v]-b)+k*(zd[v]-c)
          }
          matrix[4*i+3]=-(l*a+h*b+k*c)-price*(sq[u]-sq[to])/(2*weight)
        }
        for(let i=0;i<d;i++){
          const pivot=matrix[5*i]
          if(pivot<1e-14)continue faces
          for(let k=i+1;k<=3;k++)matrix[4*i+k]/=pivot
          for(let j=0;j<d;j++)if(j!==i){
            const f=matrix[4*j+i]
            for(let k=i+1;k<=3;k++)matrix[4*j+k]-=f*matrix[4*i+k]
          }
        }
        let remaining=1,xx=a,yy=b,zz=c,s=sq[to]
        for(let j=0;j<d;j++){
          const index=face[j],q=matrix[4*j+3]
          remaining-=q
          if(q<=0||remaining<=0)continue faces
          xx+=q*(xd[index]-a);yy+=q*(yd[index]-b);zz+=q*(zd[index]-c)
          s+=q*(sq[index]-sq[to])
        }
        const cost=weight*diff(xx,yy,zz)+price*s
        if(cost<score){
          score=cost;newSize=d+1
          x=xx;y=yy;z=zz
          for(let i=0;i<d;i++)next[i+1]=face[i]
        }
      }
      used=newSize;support.set(next)
    }
    return lo
  }
  function solve(t){
    best=Infinity
    for(let i=0;i<n;i++){
      const p=coords[i]
      const d=sq[i]=diff(xd[i]=p.l-t.l,yd[i]=p.a-t.a,zd[i]=p.b-t.b)
      if(d<best){best=d;u=i}
    }
    nearest=u
    v=w=u;au=16;av=aw=0
    if(n===1||best===0)return
    // Every participating ink costs at least 1/16 of its gap above the
    // supporting plane. Order by gap, never by proximity or palette size.
    const floor=bound(u)-1e-12
    let min=Infinity
    for(let i=0;i<n;i++)min=Math.min(min,g[i])
    let size=0
    for(let i=0;i<n;i++){
      g[i]-=min
      if(g[i]>=16*(best-floor))continue
      let j=size++
      while(j>0&&g[id[j-1]]>g[i]){id[j]=id[j-1];j--}
      id[j]=i
    }
    for(let i=0;i<size-1;i++){
      const a=id[i],gap=g[a]
      if(gap>=best-floor)break
      for(let j=i+1;j<size;j++){
        const b=id[j],paid=15*gap+g[b]
        if(paid>=16*(best-floor))break
        // At a fixed amount of the third ink, the split of the other
        // two has a quadratic cost. Rounding its vertex is the exact
        // minimum over every integer split, including all binary ones.
        const x=xd[b]-xd[a],y=yd[b]-yd[a],z=zd[b]-zd[a]
        const norm=diff(x,y,z)
        const q=-16*(xd[a]*x+yd[a]*y+zd[a]*z+price*(sq[b]-sq[a])/(2*weight))/norm
        const h=Math.max(1,Math.min(15,Math.round(q)))
        take(a,a,b,16-h,0,h)
        for(let k=j+1;k<size;k++){
          const c=id[k],extra=g[c]-gap
          if(paid+extra>=16*(best-floor))break
          const slope=((xd[a]-xd[c])*x+(yd[a]-yd[c])*y+(zd[a]-zd[c])*z)/norm
          for(let r=1;r<=14&&paid+r*extra<16*(best-floor);r++){
            const s=Math.min(15-r,Math.max(1,Math.round(q+slope*r)))
            take(a,b,c,16-s-r,s,r)
          }
        }
      }
    }
    if(u>w){let t=u;u=w;w=t;t=au;au=aw;aw=t}
    if(av&&u>v){let t=u;u=v;v=t;t=au;au=av;av=t}
    if(av&&v>w){let t=v;v=w;w=t;t=av;av=aw;aw=t}
  }
  function fit(t,out,offset,solid,ends){
    solve(screen?display(t):t)
    if(solid)solid[offset/(16*count)]=stock[nearest].pixel
    const a=stock[u].pixel,b=stock[v].pixel,c=stock[w].pixel
    if(ends){
      const i=offset/(8*count)
      ends[i]=a
      ends[i+1]=c
    }
    if(!aw){out.fill(a,offset,offset+count*16);return}
    const start=16*(17*au+aw)
    for(let m=0;m<count;m++){
      const mask=screens[m]
      for(let k=start;k<start+16;k++)out[offset++]=mask[k]===0?a:mask[k]===1?b:c
    }
  }
  return {fit,stock,price}
}
const root=typeof window==='undefined'?self:window
root.periMixtures={lab,swatch,blend,printer,count,brush,display,pairs}
})()
