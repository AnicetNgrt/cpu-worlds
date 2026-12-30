#pragma once
#include "habitat-craft.hpp"
#include "metal.hpp"

namespace peri::yard {
// The gravity vector points outwards. A room has 3.575 m floor pitch,
// 4.91125 m frontage, an exterior pressure pane and a shaded reveal.
// Ray coordinates start on the hull. +x runs along the ring, +y points
// to the axis, +z penetrates the room. All architectural sizes are metres.
struct WheelBay {
    static constexpr float dx=78.58f/16.f,dy=28.6f/8.f;
    F site,footprint,sx,sy,duty,phase,role;
    V front,d,iv;
    F t,kind;
    V n;
    enum : int {Back,Panel,Floor,Ceiling,Console,Steel,Desk,Shelf,Leaf,Luminaire,Bunk,Glass,Rail,Seat,Painting,Coat,Person,Hair,Airlock};
    static F ink(F a,F b){
        return rand(addi(muli(toI(a),7919),muli(toI(b),213781)));
    }
    static F stripe(F x,F span,float half){
        return sat((lo(half,x+.5f*span)-hi(-half,x-.5f*span))/span);
    }
    static F repeat(F x,F span,float period,float half){
        F count=floorF(span*(1.f/period));
        F rem=hi(0,span-count*period);
        F dist=absF(frac(x*(1.f/period)+(.5f-.5f*count))-.5f)*period;
        F reach=.5f*rem+half,limit=lo(2.f*half,rem);
        return sat((count*(2*half)+lo(limit,hi(0,reach-dist))+
                       lo(limit,hi(0,reach-period+dist)))/span);
    }
    // Area of a repeated interval on the pressure plane. The coaming and
    // both glazing bars exist on the same ray: integrate their intersection
    // as one interval set. Multiplying separately filtered masks would dim
    // partially covered panes twice and relight them at the next scale.
    static F interval(F p,F width,float period,F left,F right){
        F half=hi(0.f,(right-left)*.5f);
        F count=floorF(width*(1.f/period));
        F rem=hi(.0f,width-count*period);
        F dist=absF(frac((p-(left+right)*.5f)*(1.f/period)+(.5f-.5f*count))-.5f)*period;
        F reach=.5f*rem+half,limit=lo(2.f*half,rem);
        return sat((count*(2.f*half)+lo(limit,hi(0.f,reach-dist))+
                     lo(limit,hi(0.f,reach-period+dist)))/width);
    }
    static F aperture(F x,F width,float period,F a,F b,float left,float right){
        return sat(interval(x,width,period,a,b)-
              interval(x,width,period,hi(a,left),lo(b,right)));
    }
    static F sine(F a){
        F q=frac(a+.5f)*4.f-2.f;
        F x=signCopy(lo(absF(q),2.f-absF(q)),q)*1.570796327f;
        F u=x*x;
        return x*(1.f+u*(-.166666564f+u*(.008332952f+u*(-.000198299f+u*.000002623f))));
    }
    // Project the external key onto the moving pressure aperture. Wheel
    // compartments on opposite staves have opposite outward normals.
    V lampRay()const{
        auto base=meridianAxes({}).roll(tau*::ephemeris::time()/60.);
        V s=base.local(key());
        F sector=floorF((site-512.f)*.5f)*(1.f/64.f);
        F sn=sine(sector),cs=sine(sector+.25f);
        return V(s.y*cs-s.x*sn,-s.x*cs-s.y*sn,-absF(s.z));
    }
    F daytime(V p,V light,F width){
        F reach=p.z/hi(.028f,-light.z);
        F spread=hi(.004f,width+reach*.0093f);
        V window=p+light*reach;
        F panel=lo(stripe(window.x,spread,1.988f),stripe(window.y-.114f,spread,1.087f));
        F bar=sat(stripe(window.x,spread,.033f)+stripe(window.y-.631f,spread,.029f));
        return sat(panel-bar)*sat(dot(n,light));
    }
    // Three angular transfer terms from a deterministic sweep of the
    // resolved rooms. A grid vertex stores the projected sky light,
    // sun, and task light in three unsigned ten-bit channels. Local
    // occupancy and colour temperature remain per-room inputs.
    static V transfer(V glide,V lamp,F direct){
        static constexpr int table[33*17]={
    0x00a00010,0x00a00010,0x00a00010,0x00a00010,0x00a00010,0x00a00010,0x00a00010,0x00a00010,0x00a00010,0x00a00010,0x00a00010,0x00a00010,0x00a00010,0x00a00010,0x00a00012,0x00d00017,0x01300025,
    0x00a02010,0x00a01c10,0x00a01c10,0x00a01c10,0x00a01c10,0x00a01c10,0x00a01410,0x00a01410,0x00a01010,0x00a00c11,0x00b01412,0x00c01415,0x00e01019,0x01100420,0x0160142b,0x01f0103f,0x03200466,
    0x0171b026,0x0171b026,0x0171ac26,0x0161a425,0x01619c25,0x01619825,0x01619025,0x01618825,0x01717827,0x01817429,0x0191642c,0x01c16831,0x01f14838,0x02413c43,0x02b10c53,0x0380e86f,0x053040aa,
    0x02836c42,0x02836841,0x02836041,0x02735441,0x02734440,0x02734040,0x02733441,0x02832443,0x02a31446,0x02b3044a,0x02d2e84e,0x0312dc56,0x0342b05f,0x03a2986d,0x04424c83,0x0531f8a6,0x073090ea,
    0x03646857,0x03545856,0x03544456,0x03543855,0x03443055,0x03442855,0x03642858,0x0374145b,0x0394005e,0x03b3e864,0x03e3e06a,0x0423b074,0x04738880,0x04d36091,0x058340aa,0x06c2c0d7,0x08b0dd19,
    0x0474e86e,0x0474cc6e,0x0464b06e,0x0464ac6d,0x0454a46d,0x04649c6e,0x04749071,0x04848475,0x04a48079,0x04c47880,0x05045889,0x05643c96,0x05b418a3,0x0623e4b7,0x06f3ccd7,0x08433d04,0x09c1053a,
    0x05a5d087,0x0595cc87,0x0595c887,0x0595a887,0x05958087,0x05a56089,0x05a54c8d,0x05c56c93,0x05e5609a,0x062530a3,0x066508af,0x06d4f8be,0x0734d4ce,0x079494e0,0x085464ff,0x0953ad26,0x0a812151,
    0x06b6b89d,0x06b6bc9d,0x06b6c09d,0x06b6909e,0x06c65ca0,0x06c63ca3,0x06d644a8,0x06f654af,0x072624b8,0x0755e4c3,0x07b5b8d2,0x084598e5,0x08a574f6,0x08f53105,0x0974e51f,0x0a33fd3f,0x0b212962,
    0x07f774b2,0x07e760b2,0x07d74cb2,0x07e734b5,0x07f718b8,0x07f700bc,0x07f710c2,0x0816e4cb,0x0846a4d5,0x087678e2,0x08d644f3,0x09960d0a,0x09e5f517,0x0a05bd22,0x0a654139,0x0af43553,0x0b913570,
    0x09489cce,0x09486cce,0x093838ce,0x093828d1,0x09481cd4,0x0937e0d8,0x0927bcde,0x092758e8,0x094718f5,0x0986f102,0x09e6c513,0x0ab6892a,0x0b167934,0x0af6353b,0x0b25914e,0x0b844d63,0x0bf1457a,
    0x0a9aecf4,0x0a8aacf3,0x0a8a64f3,0x0a8a1cf4,0x0a99ccf7,0x0a7954fa,0x0a08f4fd,0x09d84106,0x0a07d512,0x0a478d1d,0x0ab75d2e,0x0ba71544,0x0c16f14c,0x0bc6794e,0x0bd5d95f,0x0bf45570,0x0c414d83,
    0x0c6b9d0e,0x0c3b610e,0x0c0b210d,0x0c4acd0e,0x0c9a7111,0x0c59ed12,0x0b297916,0x0a48f51d,0x0a585125,0x0aa7e92f,0x0b57a541,0x0c776959,0x0ce7355f,0x0c76cd5f,0x0c55e56c,0x0c54757a,0x0c81598a,
    0x0e0b7d11,0x0dfb290f,0x0ddac50e,0x0e1ab511,0x0e5aad15,0x0e0a4d19,0x0c29bd1c,0x0ad91d25,0x0ae8912f,0x0b27fd39,0x0c47f94d,0x0d47bd67,0x0d97756e,0x0d16f16d,0x0cc5f177,0x0ca48d83,0x0cb15991,
    0x101b1d10,0x100ab90f,0x0fea490f,0x103a2d12,0x109a1517,0x1049fd1a,0x0de98d1f,0x0bb90528,0x0c586d35,0x0ca8193f,0x0d082957,0x0e17c573,0x0e57697b,0x0d96e579,0x0d25f181,0x0ce4998b,0x0ce16596,
    0x11cab117,0x11fa7116,0x122a2915,0x129a2119,0x130a191f,0x1299bd23,0x0fe97d28,0x0db92d32,0x0d78b540,0x0db8254a,0x0e484163,0x0f17ed81,0x0f077988,0x0e270d86,0x0d95f98c,0x0d449194,0x0d21699d,
    0x145a7d23,0x14ba5920,0x151a311d,0x14ea2123,0x149a0d2a,0x1459d530,0x11c9d936,0x0ee9313f,0x0ec8b94d,0x0ea83156,0x0f484d71,0x1007e98f,0x0fa77194,0x0ea6f991,0x0df5ed96,0x0d84759c,0x0d615da4,
    0x177b2130,0x180af52d,0x189ac92a,0x184a6530,0x17d9f538,0x1719e53d,0x1439c143,0x10d9494b,0x10389d57,0x0fb7dd5e,0x1078317b,0x10d7e599,0x1047619e,0x0f17019b,0x0e45e19f,0x0dd46da4,0x0d9165aa,
    0x1b5b9d34,0x1beb4531,0x1c7ae52d,0x1bfa8d33,0x1b5a293a,0x1a29e540,0x1679d547,0x1349614f,0x11f87558,0x1087c961,0x1128017e,0x1187ad9d,0x10b74da4,0x0f76f9a4,0x0ea5e5a7,0x0e1465ab,0x0dd159b1,
    0x226bb54f,0x22eb594d,0x237af14b,0x227aa94e,0x213a5953,0x1f89f957,0x1b79c95b,0x17a93d60,0x14e84d67,0x1257a16d,0x1207cd86,0x124781a3,0x113731ab,0x0fd6d5ac,0x0ef5c1af,0x0e544db3,0x0e014db7,
    0x289bd97b,0x28cb917a,0x290b3d78,0x277ae97a,0x258a8d7d,0x230a297d,0x1ef9d97e,0x1a49157f,0x16b82581,0x13c76182,0x12f77595,0x12d73dac,0x11a6f1b3,0x103691b3,0x0f458db7,0x0ea41dba,0x0e4145bd,
    0x2b3c49b5,0x2b1c05b3,0x2aebb9b1,0x291b59b1,0x26fae9b1,0x241a89b0,0x20aa11ab,0x1b7921a7,0x17c811a2,0x14a7359e,0x13c721a9,0x1366f9ba,0x1206a1bb,0x107639b9,0x0f8551bc,0x0ed3e9bf,0x0e613dc2,
    0x2bdca5f6,0x2bbc5df3,0x2b9c09f0,0x29fbc5ed,0x280b79ea,0x260b0de3,0x237a61da,0x1ec981d1,0x1a783dc6,0x162775bc,0x149731be,0x13d6edca,0x124685c7,0x10a5fdbf,0x0fa509bf,0x0ef3b5c2,0x0e812dc5,
    0x2c6c3a3a,0x2c0c3237,0x2bac2a34,0x2a1bea2e,0x284b9a28,0x25eb361f,0x22ca9a14,0x1f09c208,0x1a78d5f8,0x1647e9e6,0x150739db,0x1436d5db,0x129661d4,0x10e5e1c9,0x0fb4c9c2,0x0f037dc2,0x0e9125c6,
    0x279bd27d,0x273bba7a,0x26db9e77,0x25db6e6f,0x24ab3a66,0x230afa5b,0x20da664e,0x1e19aa3f,0x1a69262c,0x16c84216,0x15177601,0x1436c1f3,0x12a61de4,0x1115b9d6,0x0fd4a5ca,0x0f1365c4,0x0e911dc5,
    0x1d4bcaad,0x1d3bc6aa,0x1d1bc2a8,0x1cab96a0,0x1c3b6696,0x1b8b128b,0x1aca9e7e,0x1999f66e,0x18496a5c,0x1678a245,0x1507b62b,0x1406a610,0x1295c5f7,0x112555e2,0x100455d3,0x0f2331c9,0x0e9115c4,
    0x178ad6b6,0x177acab5,0x176abab3,0x173a9ead,0x170a7aa5,0x16ba529c,0x1669ee91,0x16098284,0x15892675,0x14e88663,0x14279e4c,0x13467a2f,0x1255620f,0x1134c1f3,0x1023d9de,0x0f52e5d0,0x0e9109c4,
    0x153a3eb6,0x152a1eb6,0x1529f6b5,0x1509deb0,0x14e9c2aa,0x14b9a2a3,0x1499569b,0x14590690,0x1408a284,0x13b82675,0x13477e64,0x12a6824c,0x11f5622d,0x1124560a,0x104355ee,0x0f728dd8,0x0ea0f1c7,
    0x13f946b6,0x13f926b6,0x13f8feb6,0x13d8fab3,0x13c8f6af,0x13a8d6a9,0x13888aa3,0x1368669b,0x13380291,0x12f77e85,0x12a70676,0x12465665,0x11c54e4c,0x11142229,0x1052e203,0x0f91f5e5,0x0ec0cdcc,
    0x1326ceb6,0x1326cab6,0x1326cab6,0x1316b6b4,0x1306a2b2,0x12f692ae,0x12e66aa9,0x12c636a3,0x12a6129c,0x1285d292,0x12456686,0x1204e678,0x11a45665,0x11338a4a,0x10724e22,0x0fb16df8,0x0ee099d4,
    0x12b3f6b6,0x12b402b6,0x12b40eb6,0x12b402b5,0x12a3f2b4,0x1293eeb2,0x1283eeaf,0x1273d2aa,0x1263aea4,0x12437a9d,0x12134a94,0x11e2f289,0x11a2c27a,0x11526666,0x10c1ba48,0x0ff0d616,0x0f1061e4,
    0x12710eb6,0x12710eb6,0x12710eb6,0x12710eb6,0x12710eb6,0x126106b5,0x12510ab3,0x124106b0,0x1230feac,0x1220e6a7,0x1200dea1,0x11e0da99,0x11b0c28e,0x1170b67f,0x1110966a,0x10704a44,0x0f701e06,
    0x12400eb6,0x12400eb6,0x12400eb6,0x12400eb6,0x12400eb6,0x12400eb6,0x12400eb6,0x12300eb4,0x12200eb2,0x12100eaf,0x12000eac,0x11f00ea6,0x11d00aa0,0x11a00a96,0x11600a86,0x10f0066e,0x1020023d,
    0x122002b6,0x122002b6,0x122002b6,0x122002b6,0x122002b6,0x122002b6,0x122002b6,0x122002b6,0x122002b6,0x121002b5,0x121002b4,0x120002b1,0x11e002ae,0x11d002a8,0x11a002a0,0x11600291,0x10e00275,
        };
        F x=lo(15.999f,hi(0.f,19.f*absF(glide.x)/(1.f+absF(glide.x))));
        F y=lo(31.999f,hi(0.f,16.f+19.f*glide.y/(1.f+absF(glide.y))));
        // Every index must be valid, including lanes with no bay hit.
        x=sel((x>0.f)&(x<16.f),x,F(0));
        y=sel((y>0.f)&(y<32.f),y,F(0));
        I offset=addi(toI(x),muli(toI(y),17));
        auto get=[&](int loc){
#ifdef __AVX512F__
            I t=_mm512_i32gather_epi32(addi(offset,ivec(loc)),table,4);
#else
            I t=_mm512_i32gather_epi32(table,addi(offset,ivec(loc)),4);
#endif
            I a=shr(t,10),b=shr(t,20);
            return V(toF(xori(t,muli(a,1024))),toF(xori(a,muli(b,1024))),toF(b));
        };
        V q=mix(mix(get(0),get(1),frac(x)),mix(get(17),get(18),frac(x)),frac(y));
        V sky=mix(V(.899f,1.022f,1.154f),V(.662f,1.027f,1.499f),smooth(-.898f,.0f,glide.y));
        return (sky*q.x+V(1.055f,1.f,.84f)*(direct*q.y)+lamp*q.z*8.f)*(.001f/31.25f);
    }
    void oval(int material,V center,V inverse,F lean=0){
        V p=front-center,w=d;
        p.x=p.x+p.y*lean;w.x=w.x+w.y*lean;
        p=p*inverse;w=w*inverse;
        F A=dot(w,w),B=dot(p,w);
        F C=dot(p,p)-1.f;
        F D=B*B-A*C;
        F near=(-B-sqrtF(hi(0.f,D)))/hi(A,.0001f);
        auto hit=(D>.0f)&(near>.001f)&(near<t);
        if(!any(hit))return;
        V normal=(p+w*near)*inverse;
        normal.y=normal.y+normal.x*lean;
        n=sel(hit,unitOrZero(normal),n);
        t=sel(hit,near,t);
        kind=sel(hit,float(material),kind);
    }
    // Ellipsoid between two anatomical landmarks. Work directly in
    // the axial and transverse projectors so a vertical arm does not
    // need a special case or a second basis around its long axis.
    void limb(int material,V start,V stop,float radius){
        V axis=stop-start;
        F length=hi(.00001f,dot(axis,axis));
        F axial=1.f/sq(.5f*sqrtF(length)+radius*.68f);
        float radial=1.f/(radius*radius);
        V w=axis*((axial-radial)/length);
        V p=front-(start+stop)*.5f;
        V u=d*radial+w*dot(axis,d),v=p*radial+w*dot(axis,p);
        F A=dot(u,d),B=dot(p,u),C=dot(p,v)-1.f;
        F D=B*B-A*C;
        F near=(-B-sqrtF(hi(0.f,D)))/hi(A,.0001f);
        auto hit=(D>.0f)&(near>.001f)&(near<t);
        if(!any(hit))return;
        n=sel(hit,unitOrZero(v+u*near),n);
        t=sel(hit,near,t);
        kind=sel(hit,float(material),kind);
    }
    void box(int material,V center,V extents){
        V a=(center-front)*iv,b=absV(iv)*extents;
        V loSide=a-b,hiSide=a+b;
        F near=hi(loSide.x,hi(loSide.y,loSide.z));
        auto hit=(near>.001f)&(near<t)&(near<lo(hiSide.x,lo(hiSide.y,hiSide.z)));
        if(!any(hit))return;
        V normal=sel(loSide.x>hi(loSide.y,loSide.z),V(-signCopy(1.f,d.x),0,0),
                     sel(loSide.y>loSide.z,V(0,-signCopy(1.f,d.y),0),V(0,0,-1)));
        n=sel(hit,normal,n);
        t=sel(hit,near,t);
        kind=sel(hit,float(material),kind);
    }
    __attribute__((noinline)) V interior(V warm,F direct){
        iv=V(1/signCopy(hi(.00001f,absF(d.x)),d.x),1/signCopy(hi(.00001f,absF(d.y)),d.y),1/hi(.001f,d.z));
        F depth=4.21f+phase*.93f;
        F x=(signCopy(2.31f,d.x)-front.x)*iv.x;
        F y=(signCopy(1.61f,d.y)-front.y)*iv.y;
        F z=depth*iv.z;
        t=lo(x,lo(y,z));
        auto lateral=x<lo(y,z),vertical=y<lo(x,z);
        kind=sel(lateral,F(Panel),sel(vertical,sel(d.y>0,F(Ceiling),F(Floor)),F(Back)));
        n=sel(lateral,V(-signCopy(1.f,d.x),0,0),sel(vertical,V(0,-signCopy(1.f,d.y),0),V(0,0,-1)));
        F orientation=sel(phase<.5f,-1.f,1.f);
        // Study, bunk and galley share a service chase and under-sill
        // table. Opposing layouts place the storage against a party wall.
        F study=1-smooth(.294f,.301f,role);
        F sleeping=smooth(.301f,.312f,role)*(1-smooth(.601f,.621f,role));
        F garden=smooth(.722f,.731f,role);
        // Each compartment has a corresponding desk task, a service
        // access and either a reading bench, plant shelf or foldaway berth.
        F side=orientation*1.854f;
        F yaw=0,height=0,focus=0,blink=0;
        F desk=-orientation*.716f,chair=desk+orientation*.065f;
        box(Steel,V(side,-.11f,3.54f),V(.415f,1.52f,.513f));
        box(Shelf,V(side,-.24f,2.966f),V(.375f,1.343f,.081f));
        box(Desk,V(orientation*.32f,-.827f,1.16f),V(1.713f,.046f,.472f));
        box(Panel,V(orientation*1.601f,-1.23f,1.16f),V(.261f,.407f,.431f));
        box(Steel,V(-orientation*1.18f,-1.217f,1.18f),V(.033f,.409f,.369f));
        box(Steel,V(chair,-1.338f,1.81f),V(.065f,.27f,.098f));
        box(Seat,V(chair,-1.172f,1.81f),V(.281f,.062f,.288f));
        oval(Seat,V(chair,-.852f,2.033f),V(3.84f,1.949f,11.23f));
        box(Steel,V(desk,-.531f,1.169f),V(.254f,.202f,.036f));
        box(Console,V(desk,-.531f,1.127f),V(.241f,.188f,.006f));
        box(Rail,V(desk,-.72f,1.175f),V(.052f,.129f,.053f));
        // Restrict the seated figure to the visible volume behind the
        // desk. The same 44 s clock drives reaching, reading and typing.
        // sine() takes turns, so every channel wraps continuously.
        V center=(V(chair,-.862f,1.623f)-front)*iv,extent=absV(iv)*V(.464f,.758f,.486f);
        V a=center-extent,b=center+extent;
        auto resident=(duty>.63f)&(role<.45f)&
                      (hi(a.x,hi(a.y,a.z))<lo(t,lo(b.x,lo(b.y,b.z))));
        if(any(resident)){
            F time=F(float(std::fmod(::ephemeris::time(),44.)/44.));
            F offset=sel(resident,.0f,7.f);
            focus=smooth(.184f,.744f,sine(5.f*time+phase));
            yaw=.33f*sine(time+phase)+.112f*sine(3.f*time+phase)-.161f*orientation*focus;
            height=.012f*sine(11.f*time+role)-.032f*focus;
            blink=sat(1.f-44.f*absF(frac(time*13.f+phase)-.5f));
            F cx=chair+.069f*yaw+offset,lean=1.761f-.061f*focus;
            V head(cx+yaw*.043f,-.352f+height,lean-.068f);
            oval(Coat,V(cx,-.859f,1.805f),V(5.33f,3.291f,7.09f),-.093f*yaw);
            oval(Coat,V(cx,-.674f+.41f*height,lean),V(4.309f,6.181f,7.36f),-.061f*yaw);
            oval(Person,head,V(11.77f,8.24f,9.446f));
            oval(Hair,head+V(-.04f*yaw,.053f,.036f),V(10.72f,10.945f,10.214f));
            oval(Person,head+V(.104f*yaw,-.019f,-.099f),V(71.f,32.02f,61.76f));
            oval(Person,head+V(.0f,-.149f,.051f),V(17.11f,7.833f,15.77f));
            for(float q:{-1.f,1.f}){
                F beat=sine(time*(q<0.f?92.f:89.f)+role);
                F reach=sine(time*(q<0.f?24.f:21.f)+q*role);
                V shoulder(cx+q*.196f,-.648f+.42f*height,lean);
                V elbow(cx+.226f*q,-.862f-.009f*focus,1.754f+.012f*reach);
                V hand(desk+offset+q*(.139f+.028f*reach),-.722f+.016f*beat,
                       1.409f+.034f*focus+.013f*reach);
                V wrist=hand+V(.036f*q,.006f,.079f);
                limb(Coat,shoulder,elbow,.072f);
                limb(Coat,elbow,wrist,.054f);
                oval(Coat,elbow,V(16.1f,16.3f,16.7f));
                oval(Person,hand,V(20.64f,31.61f,10.58f));
                oval(Hair,head+V(q*.082f,.018f,.036f*q*yaw),V(76.f,18.79f,19.86f));
                V knee(chair+offset+q*.117f,-1.021f,1.397f);
                limb(Seat,V(chair+offset+q*.099f,-1.01f,1.811f),knee,.099f);
                limb(Seat,knee,knee+V(.016f*q,-.471f,-.057f),.068f);
                oval(Steel,knee+V(.016f*q,-.512f,-.096f),V(15.94f,13.707f,6.88f));
            }
        }
        box(Bunk,V(-side,-1.296f+.113f*sleeping,3.16f),V(.493f,.319f,1.163f));
        oval(Bunk,V(-side,-.963f+.115f*sleeping,3.91f),V(2.311f,7.36f,3.723f));
        box(Glass,V(-side,.411f+.136f*study,3.48f),V(.412f,.041f,1.103f));
        // The rear fire door sits in the service wall. A framed piece,
        // partition light and lamp wash define the depth of the room.
        box(Steel,V(.909f*orientation,-.422f,depth-.037f),V(.599f,1.2f,.067f));
        box(Airlock,V(.909f*orientation,-.445f,depth-.104f),V(.562f,1.166f,.054f));
        box(Glass,V(.912f*orientation,.172f,depth-.161f),V(.224f,.243f,.023f));
        box(Steel,V(-.626f*orientation,.207f,depth-.048f),V(.771f,.561f,.076f));
        box(Painting,V(-.626f*orientation,.209f,depth-.116f),V(.731f,.521f,.029f));
        // A low planter on the sill and an overhead climbing trellis.
        oval(Steel,V(orientation*1.442f,-.676f,.921f),V(5.327f,7.029f,7.75f));
        for(float q:{-1.f,1.f}){
            oval(Leaf,V(orientation*1.44f+.09f*q,-.466f,.914f+.023f*q),
                 V(14.728f,5.211f+1.611f*q,10.87f),-.672f*q);
            oval(Leaf,V(orientation*1.516f+.22f*q,-.504f,.953f),V(15.73f,12.7f,13.8f),-1.833f*q);
        }
        box(Steel,V(0,-2.14f+garden*.748f,2.611f),V(1.36f,.42f,.611f));
        if(any(garden>.001f)){
            for(float q:{-.83f,-.3f,.21f,.796f}){
                oval(Leaf,V(q,-2.71f+garden*(1.901f+.151f*q),2.725f),V(4.62f,1.81f-.511f*q,5.14f),q*.52f);
                oval(Leaf,V(q+.11f,-2.44f+garden*(1.559f-.371f*q),2.27f),V(4.83f,2.38f+.533f*q,6.41f),-.448f);
            }
        }
        V p=front+d*t;
        auto at=[&](int k){return absF(kind-float(k))<.5f;};
        F w=hi(.001f,footprint+.00094f*t);
        F u=sel(absF(n.y)>.5f,p.x,sel(absF(n.x)>.5f,p.z,p.x));
        F v=sel(absF(n.y)>.5f,p.z,p.y);
        F divisions=repeat(u,w,.617f,.008f),gap=repeat(v,w,.428f,.019f);
        V ash(.445f,.479f,.46f),albedo=ash*(1.f-.26f*divisions);
        albedo=sel(at(Ceiling),V(.7f,.712f,.748f),albedo);
        albedo=sel(at(Steel),V(.093f,.122f,.149f),albedo);
        albedo=sel(at(Floor)|at(Desk),V(.403f,.22f,.114f)*(1.f-.21f*repeat(u,w,.132f,.003f)),albedo);
        albedo=sel(at(Seat),mix(V(.103f,.162f,.228f),V(.418f,.168f,.072f),phase),albedo);
        albedo=sel(at(Bunk),V(.745f,.688f,.61f)*(.52f+.48f*sleeping),albedo);
        albedo=sel(at(Painting),mix(V(.114f,.201f,.226f),V(.748f,.386f,.136f),sat(.5f+(v-.112f+.195f*sine(.85f*u+phase)+.187f*sine(.37f*u+phase))/w)),albedo);
        albedo=sel(at(Glass),V(.141f,.229f,.24f),albedo);
        if(any(at(Coat)|at(Hair)|at(Person))){
            V color=mix(V(.109f,.349f,.38f),V(.832f,.483f,.109f),smooth(.256f,.336f,phase));
            V cloth=mix(V(.076f,.108f,.131f),color,smooth(-.779f,-.674f,p.y));
            F band=stripe(p.x-chair-.069f*yaw+.127f,w,.014f)*stripe(p.y+.661f,w,.113f);
            F lock=stripe(absF(p.x-chair-.069f*yaw)-.082f,w,.011f);
            albedo=sel(at(Coat),mix(cloth,V(.049f,.078f,.098f),lock)+V(.361f,.431f,.413f)*band,albedo);
            V skin=mix(V(.136f,.064f,.041f),V(.628f,.32f,.187f),phase);
            V hair=mix(V(.036f,.023f,.019f),V(.361f,.219f,.118f),smooth(.247f,.433f,role));
            albedo=sel(at(Hair),hair,albedo);
            auto face=at(Person)&(w<.061f)&(p.y>-.481f);
            if(any(face)){
                F hy=p.y+.352f-height,hz=p.z-1.693f+.061f*focus;
                F hx=p.x-chair-.112f*yaw+hz*yaw;
                F u=absF(hx),x=u-.033f,y=hy-.007f+.009f*focus-.139f*x;
                F almond=sat(1.f-sq(x*64.f));
                F lid=stripe(y-.005f*(1.f-blink)*almond,w,.0018f)*stripe(x,w,.016f);
                F eyes=stripe(y,w,.0054f)*stripe(x,w,.016f)*almond*(1.f-blink);
                F pupil=stripe(absF(hx-.008f*yaw)-.033f,w,.006f);
                F brow=stripe(hy-.031f+12.f*sq(x)+.041f*x,w,.0041f)*stripe(x,w,.021f);
                F lip=stripe(hy+.054f-7.f*sq(hx),w,.0044f)*stripe(hx,w,.024f);
                F socket=stripe(y,w,.016f)*stripe(x,w,.023f);
                V paint=skin*(1.f-.198f*socket+.117f*sat(.5f+n.y));
                paint=mix(paint,V(.676f,.714f,.644f),eyes*(1.f-pupil));
                paint=mix(paint,V(.015f,.014f,.012f),hi(.823f*lid,eyes*pupil));
                paint=mix(paint,hair,brow);
                paint=mix(paint,skin*V(.893f,.483f,.411f),lip);
                skin=sel(face,mix(skin,paint,smooth(.061f,.019f,w)*smooth(-.019f,-.065f,hz)),skin);
            }
            albedo=sel(at(Person),skin,albedo);
        }
        F shaft=repeat(u-.659f*orientation,w,1.264f,.005f);
        F handle=stripe(p.y+.547f,w,.031f)*stripe(p.x-1.331f*orientation,w,.088f);
        albedo=sel(at(Airlock),mix(V(.244f,.263f,.278f),V(.589f,.469f,.171f),handle)*(.98f-.72f*shaft),albedo);
        F row=floorF((v+.012f)*2.336f);
        F gid=floorF(u*13.f);
        F fill=ink(gid+33.f*phase,row);
        F cover=smooth(.153f,.537f,fill);
        V books=mix(V(.509f,.114f,.049f),V(.059f,.215f,.265f),cover);
        books=mix(books,V(.491f,.397f,.264f),smooth(.701f,.856f,fill));
        F volume=repeat(u,w,.076923f,.0027f);
        F crack=hi(volume,gap);
        F res=repeat(v-.053f*fill,w,.428f,.011f);
        F boards=repeat(v-.058f,w,.428f,.061f);
        V bookshelf=mix(books,V(.772f,.55f,.34f),res*.52f);
        bookshelf=mix(bookshelf,V(.093f,.082f,.067f),sat(crack+.38f*boards));
        albedo=sel(at(Shelf),bookshelf,albedo);
        F stem=repeat(u+v*.45f,w,.077f,.004f);
        albedo=sel(at(Leaf),mix(V(.029f,.105f,.033f),V(.161f,.417f,.087f),stem*.238f+.389f+.23f*n.y),albedo);
        // The soft ceiling strip and wall wash act as extended emitters.
        // Clamp to the luminous segment before evaluating the cosine and
        // projected solid angle. The blue desktop source reaches the face,
        // desk and seat long before the opposite wall.
        V wallSource=V(.219f*orientation,lo(.861f,hi(-.782f,p.y)),depth-.224f)-p;
        F distWall=hi(.086f,dot(wallSource,wallSource));
        F wash=sat(dot(n,wallSource)/sqrtF(distWall))/(1.f+2.031f*distWall);
        V display=V(desk,-.531f,1.255f)-p;
        F rangePanel=hi(.009f,dot(display,display));
        F screen=sat(-display.z*2.88f)*sat(dot(n,display)/sqrtF(rangePanel))/(1.f+5.52f*rangePanel);
        V source=V(.366f*orientation+hi(-1.22f,lo(1.22f,p.x)),1.396f,depth-.98f)-p;
        F range=hi(.18f,dot(source,source));
        F lambert=sat(dot(n,source)/sqrtF(range));
        F low=smooth(-.733f,-.939f,p.y)*sat((1.788f-p.z)*4.67f);
        F shield=1-.93f*low;
        F upper=sat((-p.x*orientation-1.339f)*4.61f)*smooth(.437f,.08f,p.y)*sat((p.z-2.191f)*2.8f);
        F wallJoin=lo(2.313f-absF(p.x)+absF(n.x),1.613f-absF(p.y)+absF(n.y));
        F edge=lo(wallJoin,depth-p.z+absF(n.z));
        F crease=.59f+.41f*smooth(.0f,.207f,edge);
        F foot=sat(1.f-absF((p.y+.789f)*10.33f));
        F under=foot*sat(1.f-2.84f*absF(p.x-desk))*sat(1.f-3.68f*absF(p.z-1.184f));
        F plant=foot*sat(1.f-3.22f*absF(p.x-orientation*1.442f))*sat(1.f-3.16f*absF(p.z-.941f));
        crease=crease*(1.f-.78f*sat(under+plant));
        F directFill=F(0);
        if(any(direct>.0f)){
            V sun=lampRay();
            directFill=direct*daytime(p,sun,w)/hi(.21f,-sun.z);
        }
        F lamps=.096f+.45f*lambert/(1.f+.311f*range)+.29f*wash;
        lamps=lamps*(1-.82f*upper)+.15f*upper*sat(.28f+n.y);
        V energy=V(.022f,.032f,.049f)+warm*(duty*lamps)+V(.031f,.194f,.252f)*(screen*duty);
        V linear=albedo*(energy*shield+V(.34f,.33f,.281f)*directFill)*crease;
        F device=repeat(v,w,.021f,.005f);
        F rear=smooth(.109f,.121f,absF(p.x-desk));
        V louver=mix(V(.042f,.052f,.061f),V(.158f,.169f,.173f),.73f+.22f*device);
        F dial=stripe(p.y+.604f,w,.004f)*stripe(p.x-desk+.211f,w,.008f);
        linear=sel(at(Console),louver*energy*(.47f+.485f*rear)+V(.127f,.692f,.824f)*dial*duty,linear);
        // Project the luminous strips at their actual depths. The local
        // spread includes the additional ray footprint from the outer
        // pressure pane to the lamp. This preserves fractional power as
        // individual fittings cross an image sample.
        auto panel=[&](V at,float x,float y){
            F lane=at.z*iv.z;
            V rel=front+d*lane-at;
            F beam=1.f+lane*.00094f/footprint;
            F widen=1.43f*beam;
            return mask(stripe(rel.x,sx*widen,x)*stripe(rel.y,sy*widen,y),lane<t);
        };
        F sconce=panel(V(.219f*orientation,.039f,depth-.189f),.041f,.811f);
        F dome=panel(V(.23f*orientation,1.495f,depth-.801f),1.54f,.063f);
        F reading=panel(V(-1.51f*orientation,.368f+.136f*study,2.623f),.168f,.031f);
        return mix(linear,warm*(.836f*duty),sat(sconce+dome+reading));
    }
    __attribute__((noinline)) V trace(const Surface& hit,F span,F direct,F view,F enabled,V& paint,F& metal,F& rough){
        F u=hit.coordinates.y,v=-hit.coordinates.x;
        V incident=hit.incident;
        d=V(incident.y,-incident.x,absF(incident.z));
        V glide=d*(1.f/hi(.15f,d.z));
        footprint=hi(.00041f,span);
        sx=footprint*sqrtF(1+sq(glide.x));
        sy=footprint*sqrtF(1+sq(glide.y));
        F column=floorF(u/dx),floor=floorF(v/dy);
        F x=u-(column+.5f)*dx,y=v-(floor+.5f)*dy;
        site=hit.origin;
        F code=site*37.f+column;
        phase=ink(code+17.f,floor);
        role=ink(code,floor+31.f);
        duty=.033f+.95f*smooth(.36f,.672f,ink(code-133.f,floor+19.f));
        V warm=mix(V(1.46f,.812f,.369f),V(.621f,.861f,1.231f),smooth(.31f,.81f,role));
        F width=hi(sx,sy);
        F openingX=0,openingY=0;
        F left=hi(-1.988f,-2.041f-.26f*glide.x),right=lo(1.988f,2.041f-.26f*glide.x);
        F low=hi(-.973f,-1.020f-.26f*glide.y),high=lo(1.201f,1.248f-.26f*glide.y);
        // For footprints smaller than the inter-pane solid, evaluate
        // just the local aperture. A packet straddling a scale boundary
        // still filters each lane according to its own projected support.
        F near=1.f-smooth(.049f,.184f,width);
        F far=smooth(.72f,4.1f,width);
        auto local=(width<.689f)|(enabled<.5f);
        F clearX=0,clearY=0;
        if(any(local)){
            openingX=stripe(x,sx,1.988f);
            openingY=stripe(y-.114f,sy,1.087f);
            clearX=sat((lo(right,x+.5f*sx)-hi(left,x-.5f*sx))/sx-stripe(x,sx,.033f));
            clearY=sat((lo(high,y+.5f*sy)-hi(low,y-.5f*sy))/sy-stripe(y-.631f,sy,.029f));
        }
        if(any((width>.688f)&(enabled>.5f))){
            openingX=sel(local,openingX,repeat(u-.5f*dx,sx,dx,1.988f));
            openingY=sel(local,openingY,repeat(v-.5f*dy-.114f,sy,dy,1.087f));
            clearX=sel(local,clearX,aperture(u-.5f*dx,sx,dx,left,right,-.033f,.033f));
            clearY=sel(local,clearY,aperture(v-.5f*dy,sy,dy,low,high,.602f,.66f));
        }
        F glass=clearX*clearY;
        F uBlind=repeat(v+.029f,sy,.124f,.019f);
        F shutter=.66f*mix(smooth(.37f,.8f,phase)*(1.f-duty*.996f),F(.188f),far)*uBlind;
        front=V(x,y,0);
        V interiorColor(0);
        if(any((glass*enabled*near)>0.f))interiorColor=interior(warm,direct);
        if(any((glass*enabled*(1.f-near))>0.f)){
            V apertureLamp=mix(warm*duty,V(.528f,.417f,.400f),far);
            V mean=transfer(glide,apertureLamp,direct);
            interiorColor=sel(near<1.f,mix(mean,interiorColor,near),interiorColor);
        }
        F strip=repeat(v+.063f,sy,dy,.034f);
        F contourX=repeat(u-.5f*dx,sx,dx,2.053f);
        F contourY=repeat(v-.5f*dy-.114f,sy,dy,1.15f);
        F rebate=sat(contourX*contourY-openingX*openingY);
        F channel=repeat(v+.168f,sy,dy,.079f);
        F gasket=repeat(v+.581f,sy,dy,.018f);
        F anchors=repeat(u+.016f,sx,dx/8.f,.013f)*channel;
        F seam=repeat(u,sx,dx,.036f);
        V seal=mix(V(.381f,.412f,.45f),V(.278f,.301f,.337f),smooth(.634f,.938f,phase));
        V wall=seal*hi(.074f,1.f-.53f*seam-.24f*strip-.18f*channel-.214f*anchors-.52f*gasket);
        V trim=V(.083f,.097f,.129f);
        V pane=mix(trim,V(.022f,.041f,.058f),glass/hi(.00001f,openingX*openingY));
        pane=mix(pane,V(.531f,.57f,.597f),shutter*glass);
        V cover=mix(wall,pane,openingX*openingY)-wall*(.764f*rebate);
        paint=mix(paint,cover,enabled);
        rough=mix(rough,.458f-.31f*glass+.19f*seam,enabled);
        metal=mix(metal,.528f-.401f*glass,enabled);
        F angular=.763f*(1.f-pow5(1.f-view));
        return mask(interiorColor*(angular*glass*(1.f-shutter)),enabled>.5f);
    }
};
}
