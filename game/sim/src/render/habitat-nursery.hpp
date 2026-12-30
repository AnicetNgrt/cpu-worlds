#pragma once
// Veneer and shadows query the same metre-scale branches in the local
// leaf envelope. No texture, clock, eye direction or renderer identity
// participates in plant generation.
namespace peri::colonies::nursery {
inline bool leaves(float tag){
    tag=tag<0?-1.f-tag:tag;
    // 0x54 high canopy, 0x57 understory. Both optics operate in metres.
    return (tag>=5505024.f&&tag<5570560.f)||(tag>=5701632.f&&tag<5767168.f)
        ||(tag>=6291456.f&&tag<6356992.f);
}
struct Record {
    F depth,opacity,tone;
    V n;
    F unresolved=0;
};
// In one synoptic cell the cultivated crowns share their driving
// pressure. The two bands are evaluated once for every worker view.
// Flexible shoots respond in local coordinates inside the static
// conservative bound. An attachment has zero displacement.
struct Flexion {
    float load=0,slow=0,beat=0,flutter=0,latitude=-.966f;
    float current=0,wave=0;
    void set(double time,float pressure,float rain,float axial=-.966f){
        latitude=axial;
        load=rain/(rain+2.2f);
        float gain=pressure/(pressure+9.4f)/(1.f+.29f*load);
        slow=gain*float(std::sin(1.034*time));
        beat=gain*float(std::cos(3.367*time));
        flutter=gain*float(std::sin(8.887*time));
        current=float(std::sin(2.31*time));
        wave=float(std::cos(3.76*time));
    }
};
inline thread_local Flexion flex;
struct Filter {
    F slope;
    float gain=1.f;
    bool started=false;
    Record front;
    bool glazed=false;
    F screen,travel;
    V facing;
    inline void panel(F distance,F length,V normal,decltype(F(0)<F(1)) admit){
        if(!glazed){
            screen=sel(admit,distance,F(1.e20f));
            facing=normal;
            travel=length;
            glazed=true;
        }else{
            auto first=admit&(distance<screen);
            screen=sel(first,distance,screen);
            facing=sel(first,normal,facing);
            travel=sel(first,length,travel);
        }
    }
    explicit Filter(F width):slope(width){}
    void add(const Record& q,V normal,float gain){
        F cover=sat(q.opacity*gain);
        if(!started){
            started=true;
            front={sel(cover>0,q.depth,F(1.e20f)),cover,q.tone,normal,q.unresolved};
            return;
        }
        auto first=(cover>0)&(q.depth<front.depth);
        front.depth=sel(first,q.depth,front.depth);
        F remaining=1.f-front.opacity;
        front.opacity=front.opacity+cover*remaining;
        F fraction=cover*sel(first,F(1.f),remaining)/hi(.00001f,front.opacity);
        front.tone=mix(front.tone,q.tone,fraction);
        front.n=mix(front.n,normal,fraction);
        front.unresolved=mix(front.unresolved,q.unresolved,fraction);
    }
};
#include "habitat-frond.hpp"
struct Spray {
    // Orthogonal cutter frames. Inclination differs at every tier,
    // even on branches sharing the upright of one sidewalk.
    struct Basis {Vec a,b,c;};
    static constexpr Basis cut[]={
        {{.8f,-.6f,0},{.48f,.64f,.6f},{-.36f,-.48f,.8f}},
        {{0,.8f,-.6f},{.8f,-.36f,-.48f},{-.6f,-.48f,-.64f}},
        {{.6f,0,.8f},{.64f,.6f,-.48f},{-.48f,.8f,.36f}}};
    static inline float distance(Vec d,Vec scale){
        float x=d.x*scale.x,y=d.y*scale.y,z=d.z*scale.z;
        return std::sqrt(x*x+y*y+z*z);
    }
    // Rays across adjacent pixels of a crown and its light probes all
    // cut the same three frames. Cache those frames and their physical
    // scales, never the bent heights or any result of an intersection.
    struct Station {
        Basis basis;
        float su,sv,di,slope,shift;
    };
    struct Lattice {
        Vec scale;
        unsigned seed;
        Station frame[3];
    };
    static inline const Lattice& lattice(Vec scale,unsigned seed,float size){
        static thread_local Lattice cache[32]{};
        auto& e=cache[(seed*2654435761u)>>27];
        if(e.seed==seed&&e.scale.x==scale.x&&e.scale.y==scale.y&&e.scale.z==scale.z)return e;
        e.seed=seed;e.scale=scale;
        float dx=(float(seed&255u)-127.5f),dz=(float((seed>>8)&255u)-127.5f);
        float ir=1.f/std::sqrt(dx*dx+dz*dz);
        dx*=ir;dz*=ir;
        auto turn=[&](Vec r){return Vec{r.x*dx-r.z*dz,r.y,r.z*dx+r.x*dz};};
        for(unsigned j=0;j<3;j++){
            Basis b{turn(cut[j].a),turn(cut[j].b),turn(cut[j].c)};
            float slope=(float((seed>>(1+2*j))&7u)-3.5f)*(1.f/3.5f);
            float shift=float(((seed*15485863u+j*877u)>>8)&127u)*(.146f/127.f);
            e.frame[j]={b,distance(b.a,scale)/size,distance(b.b,scale)/size,distance(b.c,scale),slope,shift};
        }
        return e;
    }
    // Radial moments of the resolved sprigs, including their open
    // spaces. A wall, floor or another surface can truncate either end
    // of a chord. Integrate the remaining parabolic density rather
    // than snapping its apparent depth onto the front of the envelope.
    template<bool cover> static inline Record integral(V offset,V w,F middle,F impact,F inverse,
                                  F low,F high,float hue,Vec scale,float size,F radius){
        F r=sat(impact),reach=sqrtF(r*inverse);
        F a=hi(low,middle-reach),b=lo(high,middle+reach);
        auto alive=(b>a)&(r>0);
        F mass=1.f,position=-r*(.134f+.10845f*r);
        F opacity=sat(r*(1.079f+r*(.26565f-.54174f*r)));
        if(any(alive&((middle-reach<low)|(middle+reach>high)))){
            F inv=1.f/hi(.000001f,reach);
            F window=mask(.5f*(b-a)*inv,alive);
            F mid=mask(((a-middle)+(b-middle))*.5f*inv,alive);
            F variance=sq(window)*(1.f/3.f);
            F density=hi(.063f,1.f-.84f*(sq(mid)+variance));
            mass=sat(window*density*(1.f/.72f));
            opacity=opacity*mass/(1.f-.611f*opacity*(1.f-mass));
            position=mid*(1.f-1.68f*variance/density)+position*sq(window);
        }
        F depth=lo(b,hi(a,middle+reach*position));
        V normal=offset-w*(.573f*reach);
        F tone=.411f+.352f*hue;
        // A footprint can cover many leaflets but still resolve each
        // branch of a multi-metre crown. Sample its clumping at the
        // optical centroid in local metres. The three bands follow the
        // spread of a lateral branch, one sprig and one leaflet pair.
        // Remove each independently as the beam encompasses it.
        float fork=.221f*std::max({scale.x,scale.y,scale.z})+1.314f*size;
        if(any(alive&(radius<fork*.974f))){
            V point=(offset+w*(reach*position))*V(scale);
            V p=V(dot(point,V(cut[0].a)),dot(point,V(cut[0].b)),dot(point,V(cut[0].c)));
            V seed=V(41.373f*hue,73.514f*hue,107.137f*hue);
            F broad=smooth(.974f,.219f,radius*(1.f/fork));
            F branch=noise(p*(1.f/fork)+seed)*broad;
            F stem=0,tip=0;
            if(any(alive&(radius<1.17f*size))){
                V q=point*(1.f/size)+seed;
                stem=noise(q)*smooth(1.17f,.247f,radius*(1.f/size));
                if(any(alive&(radius<.576f*size)))
                    tip=noise(p*(2.524f/size)-seed)*smooth(.576f,.121f,radius*(1.f/size));
            }
            // A symmetric threshold opens gaps without eroding the
            // mean projected area at a change of filtration scale.
            F channel=.733f*branch+.987f*stem+tip;
            F limit=sat(.5f+.611f*channel);
            F margin=hi(.00001f,lo(.251f,1.9f*lo(opacity,1.f-opacity)));
            F clump=sat(.5f+(opacity-limit)/margin);
            F contrast=broad*smooth(1.386f,.343f,radius*(1.f/size));
            opacity=mix(opacity,clump,contrast*.67f);
            tone=tone+.145f*(branch-.721f*stem)+.119f*tip;
            V curl(branch-tip,stem+.53f*tip,tip-stem);
            normal=normal+(curl-w*(dot(curl,w)*inverse))*.534f;
        }
        if constexpr(cover)return {high,mask(opacity,alive),F(0),V(0)};
        return {sel(alive,depth,high),mask(opacity,alive),tone,mask(normal,alive),F(1)};
    }
    // A shadow only consumes coverage. Retain the same geometric cuts
    // and filtering while omitting the unseen normal and pigment.
    template<bool filtered,bool cover=false>
    __attribute__((noinline)) static Record trace(Vec scale,float tag,V p,V w,F epsilon,F t,F radius){
        static_assert(filtered||!cover);
        Record hit{t,F(0),F(0),V(0)};
        F denominator=1.f/hi(1.e-23f,dot(w,w));
        F middle=-dot(p,w)*denominator;
        V offset=p+w*middle;
        F impact=1.f-dot(offset,offset);
        if(!any((impact>0)&(middle+sqrtF(denominator)>epsilon)&(middle-sqrtF(denominator)<t)))return hit;
        unsigned seed=unsigned(tag<0?-1.f-tag:tag);
        if((seed>>16)==0x60u)return Frond::trace<filtered,cover>(scale,seed,offset,w,middle,epsilon,t,radius,denominator,impact);
        float hue=float(seed&65535u)*(1.f/65536.f);
        float size=.287f+.113f*float((seed>>3)&15u)*(1.f/15);
        if((seed>>16)==0x57u)size*=.288f;
        F far=0;
        if constexpr(filtered){
            far=smooth(.081f,.284f,radius*(1.f/size));
            if(!any((impact>0)&(far<1.f)))
                return integral<cover>(offset,w,middle,impact,denominator,epsilon,t,hue,scale,size,radius);
        }
        const auto& cell=lattice(scale,seed,size);
        float habit=(float((seed>>9u)&7u)-3.5f)*.145f;
        bool crown=(seed>>16u)==0x54u;
        // Broad leaves and slender pinnae allocate the same growing
        // interval between different numbers of successive nodes.
        float pairs=3.f+float((seed>>5)&3u);
        float pitch=.811f/pairs;
        float sweep=.319f+.219f*float((seed>>2)&7u)*(1.f/7.f);
        for(unsigned j=0;j<3;j++){
            const auto& basis=cell.frame[j].basis;
            V a(basis.a),b(basis.b),c(basis.c);
            F rise=dot(c,w);
            auto clear=absF(rise)>1.e-6f;
            if(!any(clear))continue;
            F inv=1.f/sel(clear,rise,F(1));
            F side=dot(offset,c);
            float su=cell.frame[j].su,sv=cell.frame[j].sv,di=cell.frame[j].di;
            float slope=cell.frame[j].slope;
            float brush=crown?.231f*slope+.014f*(flex.slow+slope*flex.beat)
                                      -.018f*flex.load*basis.c.y:.0f;
            float shift=cell.frame[j].shift;
            for(unsigned k=0;k<4;k++){
                float level=(float(k)-1.5f)*.446f+shift-.073f;
                // An enclosing branch has an inward sag between its
                // attachment and tips. Solve c.q = level + a(1-q.q).
                // A centred quadratic keeps the grazing roots stable.
                float bend=brush*(1.f-.53f*std::abs(level));
                F jump=(level-side)*inv;
                F blur=0;
                F incidence=absF(rise);
                auto cuts=clear;
                if(crown){
                    F rhs=level-side+bend*impact;
                    F discr=sq(rise)+(4.f*bend)*rhs/denominator;
                    incidence=sqrtF(hi(0.f,discr));
                    F root=rise+signCopy(incidence,rise);
                    cuts=cuts&(discr>0);
                    jump=mask((2.f*rhs)/signCopy(hi(absF(root),1.e-10f),rise),cuts);
                }
                if constexpr(filtered)
                    blur=radius*(1.f/size)*lo(4.5f,1.f+.44f/(hi(incidence,.000001f)*std::max(di,.019f)));
                F d=middle+jump;
                auto pass=cuts&(d>epsilon)&(d<t);
                if constexpr(!filtered)pass=pass&(d<hit.depth);
                if(!any(pass))continue;
                V q=offset+w*jump;
                F r=1.f-dot(q,q);
                pass=pass&(r>0);
                if(!any(pass))continue;
                // The stem and two opposed files of leaflets are actual
                // intersections. The cosine / sine pair below is selected
                // independently in every branch cell on the cutting plane.
                F u=dot(q,a)*su+(hue*7.762f+k*.289f+j*.512f);
                F v=dot(q,b)*sv+(hue*17.273f-k*.443f-j*.109f);
                F x=floorF(u),y=floorF(v),s=u-x-.5f,h=v-y-.5f;
                I index=addi(muli(toI(x),433381701),muli(toI(y),718396007));
                I code=hash(addi(index,ivec(int(seed*5741u+547*k+107*j))));
                F key=toF(shr(code,16))*(1.f/65536.f);
                F roll=toF(code&ivec(65535))*(1.f/65536.f);
                F mx=2.f*roll-1.f,my=2.f*frac(roll*37.53f)-1.f;
                F norm=1.f/sqrtF(hi(.003f,mx*mx+my*my));
                F cs=mx*norm,sn=my*norm;
                F X=s*cs+h*sn,Y=h*cs-s*sn;
                X=X-(frac(key*18.739f)-.5f)*.133f+Y*Y*(roll-.5f);
                Y=Y-(frac(key*97.321f)-.5f)*.143f;
                F side=absF(X);
                F order=(Y+.394f-side*sweep)*(1.f/pitch)+sel(X<0,F(.314f),F(0));
                F leaf=floorF(order);
                F dye=frac(key*127.671f+leaf*.579f+sel(X<0,F(.159f),F(.643f)));
                F tip=leaf*(1.f/pairs);
                F extent=(.244f+.139f*dye+.073f*habit)*(1.08f-.243f*tip*tip);
                F height=pitch*(.241f+.129f*frac(dye*9.671f)-.093f*habit);
                F U=side/hi(.043f,extent),Vv=(order-leaf-.5f)*pitch/height;
                // A curved, tapering midrib. Vv is measured on its
                // cross-section, never from a camera projection.
                Vv=Vv+.316f*U*(2.f*U-1.f)*(2.f*key-1.f);
                F shore=1.f-sq(2*U-1)-sq(Vv*(.8f+.294f*U));
                F gap=lo(shore*(height*.49f),lo(order,pairs-order)*pitch);
                F branch=lo(.012f-.016f*Y-side,.379f-absF(Y));
                F edge=hi(gap,branch);
                F chance=hi(0.f,lo(1.f,.124f+1.236f*r));
                auto occupied=frac(key*73.15f)<chance;
                F opacity=mask(1.f,pass&occupied&(edge>0));
                if constexpr(filtered){
                    F line=hi(.00013f,blur);
                    // Integrate both margins. A clipped ramp at each
                    // side preserves area even below the blade width.
                    F lateral=.8f+.294f*U;
                    F w=sqrtF(hi(0.f,4.f*U*(1.f-U)))*height/lateral;
                    F shift=absF(Vv)*height;
                    F leaf=sat(.5f+(w-shift)/line)-sat(.5f-(w+shift)/line);
                    F row=smooth(.214f,.661f,line*(1.f/pitch));
                    leaf=mix(leaf,sat((2.f/pitch)*w),row);
                    F length=sat(.5f+lo(order,pairs-order)*pitch/line);
                    F twig=hi(0.f,sat(.5f+branch/line)-sat(.5f-(.012f-.016f*Y+side)/line));
                    opacity=mask(twig+(1.f-twig)*leaf*length,pass&occupied);
                }
                auto first=(opacity>.0001f)&(d<hit.depth);
                if constexpr(!cover)if(any(opacity>.0001f)){
                    // A convex fold along each midrib and individual
                    // rachis angle. Derivatives are in normalised space.
                    V chord=a*cs+b*sn;
                    V stem=b*cs-a*sn;
                    F rib=smooth(.187f,.014f,absF(Vv))*smooth(.073f,.009f,blur);
                    F fold=.28f*Vv+signCopy(.158f*rib,Vv);
                    V n=(c+q*(2.f*bend))+chord*(.44f*signCopy(1.f,X)*(1.f-U)+fold)
                         +stem*(.373f*(dye-.5f)+.37f*Vv+fold*.217f);
                    n=sel(dot(n,w)>0,-n,n);
                    F tone=.141f+.352f*hue+.294f*dye+.208f*key+.076f*rib;
                    if constexpr(filtered){
                        F weight=opacity*sel(first,F(1.f),1.f-hit.opacity)
                            /hi(.00001f,hit.opacity+opacity*(1.f-hit.opacity));
                        hit.n=mix(hit.n,n,weight);
                        hit.tone=mix(hit.tone,tone,weight);
                        hit.depth=sel(opacity>.0001f,d*weight+hit.depth*(1.f-weight),hit.depth);
                    }else{
                        hit.n=sel(first,n,hit.n);
                        hit.tone=sel(first,tone,hit.tone);
                        hit.depth=sel(first,d,hit.depth);
                    }
                }
                hit.opacity=hit.opacity+opacity*(1.f-hit.opacity);
            }
        }
        if constexpr(filtered){
            if(any(far>0)){
                auto avg=integral<cover>(offset,w,middle,impact,denominator,epsilon,t,hue,scale,size,radius);
                F area=hit.opacity*(1.f-far)+avg.opacity*far;
                if constexpr(cover){hit.opacity=area;return hit;}
                F fraction=avg.opacity*far/hi(.000001f,area);
                hit.depth=sel(hit.opacity>.0001f,mix(hit.depth,avg.depth,fraction),avg.depth);
                hit.tone=mix(hit.tone,avg.tone,fraction);
                hit.n=mix(hit.n,avg.n,fraction);
                hit.unresolved=fraction;
                hit.opacity=area;
            }
        }
        return hit;
    }
};
}
