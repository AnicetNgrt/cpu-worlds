#pragma once
// Included after landcover9.hpp inside peri::geo. What the side of a cut shows: turf with a ragged edge that hangs over, dark topsoil with roots, stony subsoil, beds a hand to a metre thick that follow the land above, rock with cracks below, fallen earth at the foot.
// One rule for every place that cuts into the land. All patterns are fixed to the planet and to the depth below the edge; what a pixel cannot resolve fades to the mean.
#include "fine-beds.hpp"
namespace cutearth {
inline F slide(F a,F b,F x){return ease(sat((x-a)/(b-a)));}      // smooth() with edges that change from ray to ray
// Height above the planet's radius, the same from every camera.
inline F tall(const Frame& f,V at){const auto& c=f.crust.xyz;const double r=std::sqrt(c[0]*c[0]+c[1]*c[1]+c[2]*c[2]);const V u(Vec{float(c[0]/r),float(c[1]/r),float(c[2]/r)});const F m=dot(at,u);return F(float(r-1.e7))+m+(dot(at,at)-m*m)*float(.5/r);}
// One stone or none in each cell of a grid, wholly inside its cell, so stones never run together. Angular, each with its own size, turn and tone. inside: how far within (1 at the middle, 0 at the rim, below 0 outside); off: from its middle to the point, in cells.
struct Pebble {F inside,tone;V off;};
inline Pebble pebble(const Frame& f,V at,double metres,int salt,F many){
    F part[3];I id=ivec(salt*0x3d4d51cb);const F p[3]={at.x,at.y,at.z};static constexpr int MUL[3]={0x1f123bb5,0x5a3b9c71,0x2c8f1d49};
    for(int k=0;k<3;k++){const double o=f.crust.xyz[k]/metres,whole=std::floor(o);const F x=p[k]*float(1./metres)+F(float(o-whole)),c=floorF(x);part[k]=x-c;id=addi(id,muli(addi(toI(c),ivec(int(int64_t(whole)&0xfffffff))),MUL[k]));}
    const auto draw=[&](int more){I h=addi(id,ivec(more*0x7c1d5+0x51ab3));h=muli(addi(h,shr(h,15)),0x5bd1e995);h=muli(addi(h,shr(h,13)),0x2545f491);h=addi(h,shr(h,14));return toF(shr(muli(h,0x5bd1e995),12))*(1.f/1048575.f);};
    const F r=.13f+.19f*sq(draw(1)),room=1.f-2.f*r*1.12f;const V off(part[0]-(r*1.12f+room*draw(2)),part[1]-(r*1.12f+room*draw(3)),part[2]-(r*1.12f+room*draw(4)));
    const V a=norm(V(draw(5)-.5f,draw(6)-.5f,draw(7)-.48f)),b=norm(cross(a,V(draw(8)-.5f,draw(9)-.47f,draw(5)-.5f))),c=cross(a,b);
    const F x=absF(dot(off,a))*1.30f,y=absF(dot(off,b))*1.08f,z=absF(dot(off,c)),box=hi(hi(x,y),z),cut=(x+y+z)*.64f,round=sqrtF(x*x+y*y+z*z);
    Pebble o;o.inside=mask(1.f-mix(hi(box,cut),round*.94f,F(.35f))/r,draw(10)<many);o.inside=sel(draw(10)<many,o.inside,F(-1.f));o.tone=2.f*draw(11)-1.f;o.off=off;return o;
}
struct Face {F share=F(0.f);V colour=V(0.f),tilt=V(0.f);F light=F(1.f);};
// at: the true point of the wall; side: level, into the bank; down: metres below the edge; foot: metres above the floor; lean: slope of the uncut land above (rise over run), because steep land carries no soil: there the cut starts in rock; width: metres of a pixel on the wall. Colours are roots of reflectance.
inline Face wall(const Frame& f,V at,V side,V up,F down,F foot,F lean,F width,V soil,V bedrock,V herb){
    using landcover9::field;using landcover9::beds;using landcover9::block;using landcover9::hump;using landcover9::Grain;
    Face o;o.share=smooth(0.f,.05f,down);
    // A wall cuts the cells of one noise at a slant and shows them as a weave. The two finest are the mean of two noises on axes turned against each other.
    const F far=field(f,at,9.,301,width),mid=field(f,at,2.3,302,width);
    struct {struct {double xyz[3];} crust;} turned;static constexpr double AX[3][3]={{.36,.48,-.8},{-.8,.6,0.},{.48,.64,.6}};
    for(int k=0;k<3;k++)turned.crust.xyz[k]=f.crust.xyz[0]*AX[k][0]+f.crust.xyz[1]*AX[k][1]+f.crust.xyz[2]*AX[k][2];
    const auto row=[&](int k){return at.x*float(AX[k][0])+at.y*float(AX[k][1])+at.z*float(AX[k][2]);};const V other(row(0),row(1),row(2));
    const auto fine=[&](double m,int salt){const F seen=smooth(float(m)*.45f,float(m)*.12f,width);if(!any(seen>0.f))return F(0.f);return .72f*(field(f,at,m,salt,width)+hump(turned,other,m*1.13,salt+40).value*seen);};
    const F near=fine(.55,303),small=fine(.14,304);
    // Upright joints first: every block between them has sunk or tilted a little, so a bed breaks off at the joint and goes on higher or lower.
    // Six directions fixed to the planet; a wall shows those that meet it square on, so the lines stand upright.
    const F high=tall(f,at);const V flat=at-up*high;      // the point without its height: what is asked there runs straight down the wall
    const V along=cross(up,side);const F bare=smooth(.50f,1.0f,lean),q=4.2f*bare+down+.16f*far+.03f*mid,rock=smooth(3.0f,4.1f,q+.9f*far);
    F gap(0.f),own(0.f),flank(0.f),cellBig(0.f),cellSmall(0.f);
    if(any(rock>.01f)){
        constexpr double a=.525731,b=.850651;static constexpr double AXIS[6][3]={{0,a,b},{0,a,-b},{a,b,0},{a,-b,0},{b,0,a},{-b,0,a}};
        const F firmHere=smooth(-.45f,.25f,field(f,at,1.4,307,width)),wide=.28f+.50f*sq(sat(.5f+.7f*mid));
        for(int k=0;k<6;k++){
            const F way=dot(along,V(Vec{float(AXIS[k][0]),float(AXIS[k][1]),float(AXIS[k][2])})),square=smooth(.70f,.90f,absF(way));if(!any(square>0.f))continue;
            const V rough=flat+along*(.24f*mid+.11f*near+.03f*small);
            const auto big=block(f,rough,AXIS[k],2.6+.4*k,341+k,width,wide),little=block(f,rough,AXIS[k],.8+.13*k,351+k,width,F(1.f));
            gap=hi(gap,square*hi(big.gap,.75f*little.gap*(.35f+.65f*firmHere)));cellBig=cellBig+big.own*sel(square>.5f,F(float(1+k)),F(0.f));cellSmall=cellSmall+(big.own+little.own)*sel(square>.5f,F(float(1+k)),F(0.f));own=own+square*(big.own+.45f*little.own*firmHere);flank=flank+square*sel(way>0.f,F(1.f),F(-1.f))*(big.flank+.7f*little.flank*firmHere);
        }
    }
    // Soil layers follow the land right above. The rock below does not know that land: its beds lie as they lie in the whole region. Beds of uneven thickness: the height is stretched and squeezed before it is cut into beds, never folded over.
    const auto wave=[](F x){const F t=x-floorF(x),h=t-.5f;return sel(h<0.f,16.f*t*(.5f-t),16.f*h*(h-.5f));};
    const auto plain=finebeds::strata(f,at,high);const auto level=plain+(.35f*wave(finebeds::turns(plain,5.7))+.12f*wave(finebeds::turns(plain,2.3)+.31f)+.07f*far+.035f*near+.16f*own);
    const F turf=.06f+.05f*near+.03f*small,top=slide(.52f+.16f*mid,.30f+.16f*mid,q),deep=smooth(1.05f,1.45f,q+.2f*mid);
    const auto both=[&](float metres,int salt){return mix(beds(q,metres,salt,width),finebeds::beds(level,metres,salt,width),rock);};
    const F huge=finebeds::beds(level,3.1,310,width)*rock,big=both(.92f,311),thin=both(.33f,312)*mix(F(1.f),smooth(-.5f,.3f,field(f,at,3.7,308,width)),rock),hand=both(.12f,313),kind=both(.92f,314),gravel=smooth(.05f,.50f,beds(q,.41f,315,width)+.25f*mid)*deep*(1.f-rock);
    const V loam=soil*.60f,sub=mix(soil,bedrock,.30f)*.90f,bed=mix(soil,bedrock,sat(.45f+.45f*kind+.3f*rock))*(.94f+.26f*huge+.32f*big+.22f*thin+.09f*hand);
    // Every block between two joints and two beds has broken with its own flat face: its light and its tone are its own.
    finebeds::Shelf s1,s2,s3;F lean1(0.f),turn1(0.f),lean2(0.f),turn2(0.f);
    if(any(rock>.01f)){s1=finebeds::shelf(level,.92,381,width);s2=finebeds::shelf(level,.33,382,width);s3=finebeds::shelf(level,.12,383,width);
        const F a1=smooth(.15f,.06f,width),a2=smooth(.045f,.018f,width);lean1=finebeds::lot(s1.id,cellBig,391)*a1;turn1=finebeds::lot(s1.id,cellBig,392)*a1;lean2=finebeds::lot(s2.id,cellSmall,393)*a2;turn2=finebeds::lot(s2.id,cellSmall,394)*a2;}
    V c=mix(sub*(1.f+.07f*near+.05f*small),bed*(1.f+.04f*near+.04f*small),deep);// now and then a bed of pale sand or of dark clay
    c=mix(c,mix(soil,V(.70f,.62f,.50f),.62f)*(1.f+.06f*hand),.75f*deep*(1.f-rock)*smooth(.42f,.62f,thin));c=mix(c,soil*V(.60f,.55f,.52f),.60f*deep*smooth(-.45f,-.70f,thin+.4f*hand));
    c=c*mix(V(1.f),V(1.f+.17f*s1.own+.11f*s2.own+.06f*s3.own+.05f*turn1,1.f+.13f*s1.own+.10f*s2.own+.06f*s3.own+.05f*turn1,1.f+.05f*s1.own+.09f*s2.own+.06f*s3.own+.05f*turn1),rock);
    c=mix(c,loam*(1.f+.10f*near+.08f*small),top);
    const V climb=norm(up+side*.35f);
    // a firm bed stands out and catches light on its upper edge
    const auto lip=[&](F here,float metres,int salt){return here-mix(beds(q-.22f*metres,metres,salt,width),finebeds::beds(level+F(.22f*metres),metres,salt,width),rock);};
    const F lipBig=lip(big,.92f,311),lipThin=lip(thin,.33f,312),firm=deep*(.35f+.65f*rock);
    o.tilt=climb*(firm*(.55f*lipBig+.40f*lipThin)*(1.f-.5f*rock)+rock*(1.5f*s1.rim+1.1f*s2.rim+.6f*s3.rim-1.2f*s1.under-.9f*s2.under-.5f*s3.under+.22f*lean1+.20f*lean2))-along*(rock*(1.1f*lo(F(1.f),hi(F(-1.f),flank))+.26f*turn1+.24f*turn2));
    // small breaks in the rock: lumps with an edge between them
    if(any(rock>.01f)){const auto h1=hump(f,at,.62,361),h2=hump(turned,other,.23,362);const F see1=smooth(.28f,.07f,width),see2=smooth(.10f,.028f,width);const V g1=h1.grad*sel(h1.value>0.f,F(1.f),F(-1.f)),t2=h2.grad*sel(h2.value>0.f,F(1.f),F(-1.f));
        const V g2=V(Vec{float(AX[0][0]),float(AX[0][1]),float(AX[0][2])})*t2.x+V(Vec{float(AX[1][0]),float(AX[1][1]),float(AX[1][2])})*t2.y+V(Vec{float(AX[2][0]),float(AX[2][1]),float(AX[2][2])})*t2.z;const V both_=g1*(.05f*see1)+g2*(.045f*see2);o.tilt=o.tilt-(both_-side*dot(both_,side))*(rock*(.55f+.45f*smooth(-.3f,.5f,big)));}
    o.light=1.f+firm*(.12f*lipBig+.09f*lipThin)*(1.f-.4f*rock);
    // stones: many in the subsoil and in gravel beds, few in topsoil, none in rock
    const F nest=smooth(.12f,.62f,beds(q,.55f,316,width)+.45f*mid+.55f*far),many=(1.f-rock)*mix(mix(F(.06f),F(.035f),deep)+1.15f*nest+.70f*gravel,F(.045f),top);      // in rows and nests along the layers, hardly any between them
    static constexpr float size[]={1.05f,.46f,.19f};
    for(int k=0;k<3;k++){
        const float m=size[k];const F seen=smooth(m*.16f,m*.04f,width)*smooth(.02f,.10f,many);if(!any(seen>0.f))continue;
        const Pebble r=pebble(f,at,m,321+k,(k==0?.55f:k==1?1.05f:1.35f)*many);
        const F soft=.02f+width/(m*.2f),body=slide(F(0.f),soft,r.inside)*seen;const V lie=r.off-side*dot(r.off,side);
        // damp earth and shade only below a stone, where it sticks out
        const F under=slide(F(-.38f),F(0.f),r.inside)*(1.f-body)*smooth(.02f,.16f,dot(lie,up)*-1.f)*seen;
        c=mix(c,mix(bedrock,mix(soil,V(.60f,.55f,.48f),.35f),sat(.18f+.30f*r.tone))*(.90f+.20f*r.tone+.07f*small),.92f*body);
        o.tilt=mix(o.tilt,lie*2.6f,body);o.light=mix(o.light,F(1.f),.8f*body)*(1.f-.30f*under);
    }
    o.light=o.light*(1.f-rock*lo(F(.6f),.60f*smooth(.45f,.90f,gap)+.45f*s1.under+.35f*s2.under+.22f*s3.under));c=c*(1.f+.04f*rock*own);
    // roots: thin winding lines, dense under the turf, gone a good metre down
    {
        const F room=(1.f-bare)*smooth(1.15f,.10f,down+.35f*mid)*smooth(-.35f,.25f,field(f,at,.9,371,width))*smooth(.035f,.008f,width);
        if(any(room>0.f)){
            const auto line=[&](double m,int salt,float w){return smooth(w,.35f*w,absF(field(f,flat+up*(.18f*high)+along*(.05f*near),m,salt,width)));};
            const F root=hi(line(.46,372,.075f),.8f*line(.21,373,.085f))*room;c=mix(c,V(.46f,.37f,.27f),.75f*root);o.light=o.light*(1.f+.10f*root);
        }
    }
    // turf: a ragged fringe that hangs over the edge and shades what is right below
    const F fringe=slide(turf+.03f,turf-.02f,down)*(1.f-bare);c=mix(c,herb*(.82f+.16f*small),fringe);o.light=o.light*(1.f-.50f*(1.f-fringe)*(1.f-bare)*slide(turf+.42f,turf,down));
    // fallen earth at the foot: loose, crumbly, leaning outwards
    {
        const F tip=.38f+.24f*mid+.12f*near,heap=slide(tip+.12f,tip-.12f,foot)*smooth(.5f,1.2f,down);const V loose=mix(sub,bed,.4f)*(1.03f+.10f*small+.08f*field(f,at,.05,361,width));
        c=mix(c,loose,.85f*heap);o.tilt=mix(o.tilt,up*1.2f+along*(.25f*small),.8f*heap);o.light=mix(o.light,F(1.f),.6f*heap);
    }
    o.colour=c;o.light=lo(F(1.35f),hi(F(.40f),o.light));return o;
}
}
