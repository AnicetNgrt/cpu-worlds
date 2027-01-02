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
  '00010200000102080001024800010a4800014a4800014a4a00015a4a00015a5a00015ada00017ada0001fada0001fade0001fbde0001fbfe0001fffe04010008040102080101024801010a4801014a4801014a4a01015a4a04015a5a04015ada04017ada0401fada0401fade0401fafe0401fbfe04210008042108080121084801210a4801214a4801214a4a01215a4a04215a5a04215ada05017ada0501fada0501fade0501fafe05210008052108080521084804251a0805214a4805214a4a05215a4a05215a5a05215ada05217ada0521fada0521fade25210008252108082521084825210a4825214a4885214a4a85215a4a85215a5a05255ada05257ada0525fada25250008252508082525084825250a4825251a4885251a4a85255a4a85255a5a85255ada85257adaa5250008a5250808a5250848a5250a48a5251a48a5251a4a85a55a4aa5255a5aa5255adaa5a50008a5a50208a5a50248a5a50a48a5a51a48a5a51a4aa5a55a4aa5a55a5aa5b50008a5b50208a5b50a08a5b50a48a5b51a48a5b51a4aa5b55a4ae5b50008e5b50208e5b50a08e5b50a48e5b50a4ae5b51a4ae5b70008f5b50208f5b50a08f5b50a48f5b50a4af5b70008f5b70208f5b70a08f5b70a48f5f70008f5f70208f5f70a08fdf70008fdf70208fff70008',
  '20000100040000602000032004000360200003642000036620001366200003fc200003fe200043fe20001bfe20001bff20009bff2000dbff2000dfff6000010060000300600003200c00036060000364600003666000037c600003fc600003fe600013fe20011bfe600093ff60009bff2400dbff6400010064000300640003206400036064000364640003666400037c640003fc640003fe64009b6e6400937f64009bfe64009bff6c0001006c000300640103206c000360648003646480036c6480037c6480037e6401137e6401937e64019b7e64019bfe6c8001006c8003006c8001446c8003606c8003646490036c6c80037c6c80037ee401137e6c80937e6c80937fbc010100e403006064910320649103606c9003646c90036c6491036e6491136e6c81137e6c81937efc010100bc030060fc010320fc01036064930364fc0103666c9113666c91136eec81137efc810100fc030060fc030064fc030360fc030364fc03036cec911366ec91136efc830100fc830060fc910320fc9103607c930364fc83036cfc83037cfc990100fc990300fc990320fc930360fc930364fc93036cfe990100fc9b0300fc9b0064fc9b0360fc9b0364fc9f0100fc9f0060fc9f0160fc9f0360fe9f0100fe9f0060fe9f0160febf0100ff9f0060feff0100',
  '000240000002c0000002d0000002f0000002f0800002f0900002f0b00002f0f00002f1f00002f3f00400fbf00002fff00002fff40002fffc0002fffd000340000003c0000003e0000003f0000003f0800003f0c00003f0e00003f0f00003f1f00003f3f00003fbf00003fff00003fff40003fffc000b4000000bc000000be000000bf000000bf020000bf030000bf0b0000bf0f0000bf0f4000bf3f0000bfbf0000bfff0000bfff4000f4000000fc000000fe000000ff000000ff020000ff030000ff0b0000ff0f0000ff1f0000ff3f0000ffbf0000ffff0040f8000040fc000040fe000040ff000040ff020040ff030004ff0b0040ff0f0040ff2f0040ff3f0040ffbf00c0f4000060fc0000c0fe0000c0ff0000c0ff0200c0ff0300c0ff0b00c0ff0f00c0ff1f00c0ff3f00e0f40000e0fc0000d0fe0000e0ff0000e0ff1000e0ff0300e0ff0b00e0ff0f00e0ff1f00f0f40000f0fc0000f0fe0000f0ff0000f0ff0200f0ff0300f0ff0b00f0ff0f00f4f40000f4fc0001f0fe0000f4ff0000f4ff0200f4ff0300f4ff0b00fcf40000fcfc0000fcfe0000fcff0000fcff0200fcff0300fdf00200fdfc0000fdfe0000fdff0000fdff0200fff40000fffc0000fffe0000ffff0001fff80001fffc0001fffe0003fff40003fffc000bfff4000',
  '001008000010880000108808001088880010a8880010a88a0010a8aa0010aaaa0010aaae0010aaee0400eaee0010eeee0010efee0010ffee0010ffef001108000011880000118880001188880011a8880011aa880011aaa80011aaaa0011aaae0011aaee0011eaee0011eeee0011efee0011ffee10110800101188001011888010118888101188a8101188aa1011a8aa1011aaaa1011abaa1011aaee1011eaee1011eeee1011efee11110800111188001111888011118888111188a8111188aa1111a8aa1111aaaa1111aaae1111aaee1111eaee1111eeee15118000151188001511888015118888151188a8151188aa1311a8aa1511aaaa1511aaea1511aaee1511eaee55110800155188005511888055118888551188a8551188aa5511a8aa5511aaaa5511aaae5511aaee555108005551880055158880555188885551888c555188aa5551a8aa5551aaaa5551aaae55550800555588005555888055558888555588a8555588aa5555a8aa5555aaaa5755080057558800555d888057558888575588a8575588aa5755a8aa77550800775588007755888077558888775588a8775588aa77570020775788007757888077578888775788a877770800777788007777888077778888777f8000777f8800777f888077ff080077ff8800f7ff0800',
  '000104000001044000010640000106600008c6400008c6600008ce600008cee01000ef600008eee40008efe40008eff40008eff60001fff60001fffe00098000000904400009c400000906600009c6400009c6600009ce600009cee01001ef600009cff01001eff00009fff00009eff60009fff610098000100904401009c4001009c4401009c6401009c6601009ce601009ee601009ef60000beee41009eff01009eff41009eff6100b8000100b0440100bc400100b0660100b8660000fc660000fe660100be664100bee64100beee4100befe4100beff4100f8000100f0440100fc400100fc440100fc460100fe640100fe660100fee60100feee0101befe0101befe4101f8000101f0440300fc400101f0660300fc640300fc660101fe660110fee60101feee0101fefe0109f8000109f0440109f0460109f0660109fcc40301fc660111fe660111fee60111feee0119f8000119f0440119f0460119f0660119fcc40119f8e60119fce60119fee60319f8000319f0440199fc400319f0660319fcc40319fc660319fce60399f8000399f0440399fc400399f0660399fc640399fc660799f800033bf044039bf0640799f0660799f8660f99f0400f99f044079bf0640f99f06607bbf80007bbf0440f9bf06407bff0400fbbf0440fbff0400',
  '400000084000008840000288400022884000228a40002a8a4000aa8a4000aaaa4000bb8a4000bbaa4000bbae4000bbee4000bfee4000bfef4000bfff001100080011008800110288001122880011228a00112a8a4400aa8a0011aaaa0011bb8a0011bbaa0011bbae0011bbee0011bfee0011ffee401100084011008840110288401122884011228a40112a8a4011aa8a4011aaaa4011bb8a4011bbaa4011bbae4011bbee4011bfee441100084411008844110288441122884411228a44112a8a4411aa8a4411aaaa4411bb8a4411bbaa4411bbae4411bbee445100084451008844510288445122884415228a4451aa884415aa8a4451aaaa4451aaae4451bbaa4451bbae4455000844550088445502884455228844552a88445522aa44552aaa4455aaaa4455abaa4455bbaa545500085455008844750288545522884475228a44752a8a4475aa8a5455aaaa5455abaa555500085555008855550288555522885475228a5555aa885555aa8a5555aaaa557500085575008855750288557522885575228a55752a8a5575aa8ad5750008dd550088d575088855772288d575228ad5752a8ad5770008dd750088dd750288dd752288dd75228addf50008dd770088dd770288dd772288ddf70008fd770088fd770288fdf70008ff770088fff70008'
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

// All palette pairs and triples, with 16 indivisible places to fill.
// Score = squared color error of the mixture + a small price for ink
// contrast. This favors quiet mixtures over unrelated bright specks.
// If x is the vector from target to ink, q its share of the tile:
// score = (1-price) * |sum(q*x)|^2 + price * sum(q*|x|^2).
const price=.046,weight=1-price
function printer(colors){
  const stock=[...new Set(colors.map(x=>x.toLowerCase()))].map(swatch).sort((a,b)=>a.l-b.l)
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
      const p=stock[i]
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
  function fit(t,out,offset,solid){
    solve(t)
    if(solid)solid[offset/(16*count)]=stock[nearest].pixel
    const a=stock[u].pixel,b=stock[v].pixel,c=stock[w].pixel
    if(!aw){out.fill(a,offset,offset+count*16);return}
    const start=16*(17*au+aw)
    for(let m=0;m<count;m++){
      const mask=screens[m]
      for(let k=start;k<start+16;k++)out[offset++]=mask[k]===0?a:mask[k]===1?b:c
    }
  }
  return {fit,stock}
}
const root=typeof window==="undefined"?self:window
root.periMixtures={lab,swatch,blend,printer,count,brush,price}
})()
