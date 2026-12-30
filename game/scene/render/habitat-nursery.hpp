#pragma once
#include "parts.hpp"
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
// Primary leaf sweeps borrow the queue only while assembling their
// contacts. A packet with no leaf needs no heap object or destructor.
struct Ordered {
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
    explicit Ordered(F width):slope(width){}
    // Layers are sorted only where two visible contacts share a ray.
    // The primary sweep owns its scratch storage only until the contact
    // moments and the area behind a pressure pane have been resolved.
    using Stack=std::vector<Record>;
    bool divided=false;
    F transmitted;
    static inline bool order(Record& a,Record& b){
        auto exchange=b.depth<a.depth;
        if(!any(exchange))return false;
        auto swap=[&](auto& x,auto& y){
            auto old=x;
            x=sel(exchange,y,x);
            y=sel(exchange,old,y);
        };
        swap(a.depth,b.depth);
        swap(a.opacity,b.opacity);
        swap(a.tone,b.tone);
        swap(a.n,b.n);
        swap(a.unresolved,b.unresolved);
        return true;
    }
    inline void extend(const Record& q){
        F through=(1.f-front.opacity)*q.opacity;
        F area=front.opacity+through;
        F fraction=through/hi(1.e-19f,area);
        // Conditional first intersection of the plant branch. A tiny
        // new blade cannot take the entire older canopy's distance.
        front.depth=mix(front.depth,q.depth,fraction);
        front.tone=mix(front.tone,q.tone,fraction);
        front.n=mix(front.n,q.n,fraction);
        front.unresolved=mix(front.unresolved,q.unresolved,fraction);
        front.opacity=area;
    }
    inline F split(const Stack& layers,F panel)const{
        if(layers.empty())return mask(1.f,(panel<front.depth)&(front.opacity>0.f));
        F through=1.f,visible=0.f;
        for(const auto& q:layers){
            F amount=through*q.opacity;
            visible=visible+mask(amount,panel<q.depth);
            through=through-amount;
        }
        return sat(visible/hi(1.e-19f,front.opacity));
    }
    inline F behind(F panel)const{
        return divided?transmitted:mask(1.f,(panel<front.depth)&(front.opacity>0.f));
    }
    void finish(const Stack& layers){
        if(layers.empty())return;
        front=layers.front();
        for(size_t j=1;j<layers.size();++j)extend(layers[j]);
        if(glazed){
            transmitted=split(layers,screen);
            divided=true;
        }
    }
    void add(const Record& q,V normal,float gain,Stack* batch,bool immediate=false){
        F cover=sat(q.opacity*gain);
        Record next{sel(cover>0.f,q.depth,F(1.e20f)),cover,q.tone,normal,q.unresolved};
        if(!started){front=next;started=true;return;}
        Stack& layers=*batch;
        if(layers.empty()){
            if(!any((cover>0.f)&(front.opacity>0.f))){
                order(front,next);
                return;
            }
            layers.push_back(front);
        }
        const auto& first=layers.front();
        if(!any((cover>0.f)&((next.depth<first.depth)|(first.opacity<1.f))))return;
        // A strict backward insertion preserves the original order of
        // earlier coplanar sheets when a nearer object arrives.
        layers.push_back(next);
        for(size_t j=layers.size()-1;j>0;--j)if(!order(layers[j-1],layers[j]))break;
        if(!any(layers.back().opacity>0.f))layers.pop_back();
        if(immediate)finish(layers);
    }
};
// Direct users can add contacts incrementally and query arbitrary
// panel depths after the traversal. Keep their full ordering.
struct Filter:Ordered {
    using Ordered::Ordered;
    Stack direct;
    void add(const Record& q,V normal,float gain,Stack* batch=nullptr){
        Ordered::add(q,normal,gain,batch?batch:&direct,!batch);
    }
    inline F behind(F panel)const{
        return divided?transmitted:split(direct,panel);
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
    struct Row {
        float level,curve,halfX,halfY,inverseX,inverseY,radius2,inverseRadius;
        unsigned address;
        Vec axis,across;
        float spacingX,spacingY,threshold;
    };
    struct Station {
        Basis basis;
        float su,sv,projection,slope,pinScale;
        Row row[4];
    };
    struct Lattice {
        Vec scale;
        unsigned seed;
        float torque;
        Station frame[3];
    };
    static inline const Lattice& lattice(Vec scale,unsigned seed,float size,bool planted=false){
        static thread_local Lattice cache[32]{};
        unsigned address=seed|(planted?1u<<24:0u);
        auto& e=cache[(address*2654435761u)>>27];
        // Store the exact pressure sample with the frame. The first
        // new ray after any wind change rebuilds the orientation,
        // never the number of leaf pairs or their root assignment.
        float torque=.0143f*flex.slow+.0087f*flex.beat+.0021f*flex.flutter;
        if(e.seed==address&&e.torque==torque&&e.scale.x==scale.x&&e.scale.y==scale.y&&e.scale.z==scale.z)return e;
        e.seed=address;e.scale=scale;e.torque=torque;
        float dx=(float(seed&255u)-127.5f),dz=(float((seed>>8)&255u)-127.5f);
        float ir=1.f/std::sqrt(dx*dx+dz*dz);
        dx*=ir;dz*=ir;
        auto turn=[&](Vec r){return Vec{r.x*dx-r.z*dz,r.y,r.z*dx+r.x*dz};};
        bool small=std::max({scale.x,scale.y,scale.z})<2.2567f*size;
        for(unsigned j=0;j<3;j++){
            Basis b{turn(cut[j].a),turn(cut[j].b),turn(cut[j].c)};
            // Low basal growth has its own vertical leader. The two
            // lateral fans stay oblique, while this axis runs through
            // the plant centre down to the physical soil tangent.
            if(planted&&j==2)b={turn({1,0,0}),turn({0,0,-1}),{0,1,0}};
            float slope=(float((seed>>(1+2*j))&7u)-3.5f)*(1.f/3.5f);
            float shift=float(((seed*15485863u+j*877u)>>8)&127u)*(.146f/127.f);
            auto& at=e.frame[j];
            at.basis=b;
            at.su=distance(b.a,scale)/size;
            at.sv=distance(b.b,scale)/size;
            // The product of incidence and the physical separation
            // of adjacent planes gives the projected chart area. The
            // normal-axis radius alone overestimates this separation
            // on a thin, slanted canopy. Use the volume Jacobian.
            float chart=at.su*at.sv;
            float volume=scale.x*scale.y*scale.z;
            float thickness=volume/(chart*size*size);
            at.projection=.38f/std::max(.019f,thickness);
            at.slope=slope;
            at.pinScale=std::min(1.63f,1.f/std::sqrt(std::max(.01f,chart)));
            // Each bent whorl still ends on the circle at rest height.
            // Count whole shoots on this disk, in the physical metric.
            // Neither the lattice nor a sprig's root moves in the wind.
            for(unsigned k=0;k<4;k++){
                float level=(float(k)-1.5f)*.446f+shift-.073f;
                float radius2=1.f-level*level,radius=std::sqrt(radius2);
                auto half=[&](float length){
                    return std::max(1.5f,.5f+std::floor(.88622692f*radius*length));
                };
                // Successive ranks turn by the golden angle, avoiding
                // repeated files of leaflets through the crown.
                constexpr float cosine[]={1.f,-.737368878f,.087425725f,.608438861f};
                constexpr float sine[]={0.f,.675490294f,-.996171041f,.793600751f};
                auto rotate=[&](float ca,float sa){
                    return Vec{ca*b.a.x+sa*b.b.x,ca*b.a.y+sa*b.b.y,ca*b.a.z+sa*b.b.z};
                };
                Vec axis=rotate(cosine[k],sine[k]),across=rotate(-sine[k],cosine[k]);
                float nx=small?1.5f:half(distance(axis,scale)/size);
                float ny=small?1.5f:half(distance(across,scale)/size);
                // Bend each tier about its own attachment without
                // moving the common pin or its enclosing volume.
                float turn=torque*(.297f+.91f*b.c.x-.66f*b.c.z+.487f*slope)*
                           (.41f+.237f*k)*((seed>>16u)==0x54u?.36f:1.f);
                float rate=2.f/(1.f+turn*turn);
                float ca=(rate-1.f)*cosine[k]-turn*rate*sine[k];
                float sa=(rate-1.f)*sine[k]+turn*rate*cosine[k];
                axis=rotate(ca,sa);across=rotate(-sa,ca);
                unsigned gene=seed*5741u+547*k+107*j;
                unsigned phase=gene*2654435761u;
                float px=float(phase&255u)*(.698f/255.f)-(small?.458f:.349f);
                float py=float((phase>>8)&255u)*(.698f/255.f)-(small?.458f:.349f);
                // One growth front per rank. Each step inward can only
                // increase the margin, so every shoot has a living
                // path to the leader. A new rank keeps its terminal bud.
                float age=float(phase>>16)*(1.f/65536.f);
                float threshold=std::min(.973f,
                    small?(age-.084f)/(1.224f*radius2):(age-.141f)/(1.342f*radius2));
                at.row[k]={level,1.f-.53f*std::abs(level),
                    nx,ny,1.f/nx,1.f/ny,radius2,1.f/radius,
                    gene,axis,across,px,py,threshold};
            }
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
        F centre=-r*(.134f+.10845f*r),position=centre;
        F opacity=sat(r*(1.079f+r*(.26565f-.54174f*r)));
        auto cutShort=alive&((middle-reach<low)|(middle+reach>high));
        V normal=offset-w*(.573f*reach);
        F tone=.411f+.352f*hue;
        // A footprint can cover many leaflets but still resolve each
        // branch of a multi-metre crown. Sample its clumping at the
        // optical centroid in local metres. The three bands follow the
        // spread of a lateral branch, one sprig and one leaflet pair.
        // Remove each independently as the beam encompasses it.
        float fork=.221f*std::max({scale.x,scale.y,scale.z})+1.314f*size;
        if(any(alive&(radius<fork*.974f))){
            // The sprig field is attached to the whole chord. A wall
            // can trim a branch but cannot shift the pattern of holes
            // in the part still in front of it.
            V point=(offset+w*(reach*centre))*V(scale);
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
            // The threshold can saturate at zero. Even in a dense
            // pocket the projected area must vanish continuously as
            // a tangent chord loses its last material.
            contrast=contrast*smooth(0.f,.083f,opacity);
            opacity=mix(opacity,clump,contrast*.67f);
            tone=tone+.145f*(branch-.721f*stem)+.119f*tip;
            V curl(branch-tip,stem+.53f*tip,tip-stem);
            normal=normal+(curl-w*(dot(curl,w)*inverse))*.534f;
        }
        if(any(cutShort)){
            // The first-hit density is proportional to
            // (1-.75 z²)*(1-k z) over the normalized chord. Its mean
            // is -11 k / 45, matching the uncut projected depth. The
            // profile remains nonnegative even along the central ray.
            F inv=1.f/hi(.000001f,reach);
            F start=lo(1.f,hi(-1.f,(low-middle)*inv));
            F end=lo(1.f,hi(-1.f,(high-middle)*inv));
            F h=mask(.5f*(end-start),alive),x=.5f*(end+start);
            F x2=x*x,h2=h*h;
            F k=(-45.f/11.f)*centre;
            F a0=1.f-.75f*(x2+h2*(1.f/3.f));
            F a1=x*(1.f-.75f*(x2+h2));
            F mass=hi(0.f,a0-k*a1);
            // The second interval is conditioned on transmission
            // through the first. Its union with the near sample exactly
            // reproduces the area of the unsplit chord.
            F v=start*start;
            F before=(.75f+start*(1.f-.25f*v)+k*(.3125f-v*(.5f-.1875f*v)))*(2.f/3.f);
            F visible=sat(opacity*(h*(4.f/3.f))*mass/hi(.000001f,1.f-opacity*before));
            opacity=sel(cutShort,visible,opacity);
            if constexpr(!cover){
                F a2=x2+h2*(1.f/3.f)-.75f*(x2*(x2+2.f*h2)+h2*h2*.2f);
                position=sel(cutShort,(a1-k*a2)/hi(.00001f,mass),centre);
            }
        }
        F depth=lo(b,hi(a,middle+reach*position));
        if constexpr(cover)return {high,mask(opacity,alive),F(0),V(0)};
        return {sel(alive,depth,high),mask(opacity,alive),tone,mask(normal,alive),F(1)};
    }
    // A shadow only consumes coverage. Retain the same geometric cuts
    // and filtering while omitting the unseen normal and pigment.
    template<bool filtered,bool cover=false,bool projection=false>
    static Record trace(Vec scale,float tag,V p,V w,F epsilon,F t,F radius)
#ifdef PART_GLAZE
    {
        static_assert(filtered||!cover);
        Record hit{t,F(0),F(0),V(0)};
        F dot2=hi(1.e-23f,dot(w,w));
        F axial=-dot(p,w);
        F denominator=1.f/dot2;
        F middle=axial*denominator;
        V offset=p+w*middle;
        F impact=1.f-dot(offset,offset);
        if(!any((impact>0)&(middle+sqrtF(denominator)>epsilon)&(middle-sqrtF(denominator)<t)))return hit;
        // A primary cone is given by its angular width. Keep its exact
        // physical projection, but do the divide only for a live chord.
        if constexpr(projection)radius=hi(.00001f,(axial/dot2)*radius);
        float address=tag<0?-1.f-tag:tag;
        unsigned seed=unsigned(address);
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
        // A projected spray can be seen through more than one whorl.
        // Retire only rays already obscured by a fully closed blade.
        Frond::Layers contacts;
        F seal=t;
        bool planted=address>float(seed);
        const auto& cell=lattice(scale,seed,size,planted);
        float habit=(float((seed>>9u)&7u)-3.5f)*.145f;
        bool crown=(seed>>16u)==0x54u;
        // Broad leaves and slender pinnae allocate the same growing
        // interval between different numbers of successive nodes.
        float pairs=3.f+float((seed>>5)&3u);
        float pitch=.756f/pairs;
        float sweep=.303f+.397f*float((seed>>2)&7u)*(1.f/7.f);
        // The chord can meet a sheet only if its projected span reaches
        // the attachment plane after allowing for the maximum leaf sag.
        // Include the residual longitudinal offset left by subtraction.
        F longitudinal=absF(dot(offset,w))*sqrtF(denominator);
        // In the usual near-centred case the two half chords satisfy
        // |jump| <= sqrt(denominator) * (sqrt(max(impact,0)) + 2e),
        // e = |offset . direction| / |direction|. Bypass the test on
        // imperfectly centred rays and pad the remaining span for both
        // the determinant and the endpoint rounding at a tangent.
        F span=(sqrtF(hi(0.f,impact))+.004f)*sqrtF(denominator);
        auto uncertain=longitudinal>.00075f;
        for(unsigned j=0;j<3;j++){
            const auto& basis=cell.frame[j].basis;
            V c(basis.c);
            F rise=dot(c,w);
            // The common axis intersects each of the four living
            // hubs. Its shadow and silhouette share the same width.
            bool leader=planted&&j==2;
            F side=dot(offset,c);
            F col=hi(.000001f,1.f-sq(rise)*denominator);
            // The projected infinite leader lies at squared
            // distance 1-impact-side²/col on a centred ray. Even
            // at full blur its radius is below .088. Allow a
            // further .0015 in squared distance for the longitudinal
            // residual and bypass the bound on ill-centred rays.
            auto meets=uncertain|((.9903f-impact)*col<sq(side));
            if constexpr(filtered)meets=meets&(far<1.f);
            if(any(meets)){
                F pin=hi(leader?-1.f:-.831f,lo(.831f,side/col));
                F jump=pin*rise*denominator,d=middle+jump;
                auto pass=(d>epsilon)&(d<t);
                if constexpr(!filtered)pass=pass&(d<hit.depth);
                else if constexpr(!cover)pass=pass&(d<seal);
                else pass=pass&(hit.opacity<1.f);
                float rate=cell.frame[j].pinScale;
                float width=.0127f*rate;
                V sample=offset+w*jump;
                if(leader)pass=pass&(dot(sample,sample)<1.f);
                V from=sample-c*pin;
                F distance2=dot(from,from);
                F blur=0;
                if constexpr(filtered)blur=lo(.133f,radius*(rate/size));
                pass=pass&(distance2<sq(width+.5f*blur));
                if(any(pass)){
                    F opacity=mask(1.f,pass&(distance2<width*width));
                    if constexpr(filtered){
                        F x=sqrtF(hi(0.f,distance2));
                        F scale=1.f/hi(.000001f,blur);
                        opacity=mask(sat(.5f+(width-x)*scale)-sat(.5f-(width+x)*scale),pass);
                    }
                    if constexpr(!cover){
                        V n=from*(.69f/sqrtF(hi(width*width,distance2)))-w*sqrtF(denominator);
                        F tone=.153f+.317f*hue;
                        if constexpr(filtered){
                            contacts.add(d,opacity,tone,n);
                            seal=sel(opacity<1.f,seal,d);
                        }else{
                            auto first=opacity>0.f;
                            hit.n=sel(first,n,hit.n);
                            hit.tone=sel(first,tone,hit.tone);
                            hit.depth=sel(first,d,hit.depth);
                        }
                    }
                    hit.opacity=hit.opacity+opacity*(1.f-hit.opacity);
                }
            }
            auto clear=absF(rise)>1.e-6f;
            if constexpr(filtered)clear=clear&(far<1.f);
            if(!any(clear))continue;
            F inv=1.f/sel(clear,rise,F(1));
            float slope=cell.frame[j].slope;
            float brush=crown?.231f*slope+.014f*(flex.slow+slope*flex.beat)
                                      -.018f*flex.load*basis.c.y:.0f;
            F spread=absF(rise)*span+std::abs(brush)*hi(0.f,impact)+.0017f;
            for(const auto& row:cell.frame[j].row){
                float level=row.level;
                if(!any(uncertain|(absF(F(level)-side)<spread)))continue;
                // An enclosing branch has an inward sag between its
                // attachment and tips. Solve c.q = level + a(1-q.q).
                // A centred quadratic keeps the grazing roots stable.
                float bend=brush*row.curve;
                F jump;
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
                }else jump=(level-side)*inv;
                F d=middle+jump;
                auto pass=cuts&(d>epsilon)&(d<t);
                if constexpr(!filtered)pass=pass&(d<hit.depth);
                else if constexpr(!cover)pass=pass&(d<seal);
                else pass=pass&(hit.opacity<1.f);
                if(!any(pass))continue;
                V q=offset+w*jump;
                F r=1.f-dot(q,q);
                pass=pass&(r>0);
                if(!any(pass))continue;
                if constexpr(filtered){
                    float project=cell.frame[j].projection;
                    F broad=crown?project/hi(incidence,.000001f):project*absF(inv);
                    blur=radius*(1.f/size)*lo(6.4f,.69f+broad);
                }
                // Invert the smooth disk map x=u sqrt(1-v²/2),
                // y=v sqrt(1-u²/2). Each complete square contains a
                // rachis and both files of blades. The same cell owns
                // a branch all the way to its tips, even on the rim.
                V a(row.axis),b(row.across);
                F qa=dot(q,a)*row.inverseRadius,qb=dot(q,b)*row.inverseRadius;
                F a2=sq(qa),b2=sq(qb),delta=a2-b2;
                // The four roots are independent. Clamp only the
                // roundoff at a corner of the inscribed square.
                auto inverse=[](F p,F d){
                    F span=2.82842712474619f*p;
                    return .5f*(sqrtF(hi(0.f,d+span))-sqrtF(hi(0.f,d-span)));
                };
                F tx0=inverse(qa,2.f+delta),ty0=inverse(qb,2.f-delta);
                // Vary the internode spacing in both directions. This
                // odd map fixes centre and rim and stays monotone.
                F u=(1.f+tx0*(1.f+row.spacingX*(1.f-sq(tx0))))*row.halfX;
                F v=(1.f+ty0*(1.f+row.spacingY*(1.f-sq(ty0))))*row.halfY;
                F x=floorF(u),y=floorF(v),s=u-x-.5f,h=v-y-.5f;
                F dx=x+.5f-row.halfX,dy=y+.5f-row.halfY;
                auto vigour=[](F p,float scale,float bias){
                    F q=p*scale;
                    return hi(0.f,1.f-sq(q+absF(q)*bias));
                };
                float sx=.574f*row.spacingY,sy=-.574f*row.spacingX;
                F gx=vigour(dx,row.inverseX,sx),gy=vigour(dy,row.inverseY,sy);
                pass=pass&(gx*gy>row.threshold);
                if(!any(pass))continue;
                // The longer index points home, vertical first on a
                // diagonal. Each side of a joint checks the same
                // outer shoot before drawing its share of the twig.
                F tx=absF(s),ty=absF(h);
                F ix=dx+signCopy(.5f,s),iy=dy+signCopy(.5f,h);
                F aX=vigour(ix+signCopy(.5f,ix),row.inverseX,sx);
                F aY=vigour(iy+signCopy(.5f,iy),row.inverseY,sy);
                auto branchX=(absF(ix)<row.halfX)&(absF(ix)>absF(dy))&(aX*gy>row.threshold);
                auto branchY=(absF(iy)<row.halfY)&(absF(iy)+1.f>absF(dx))&(gx*aY>row.threshold);
                F edgeX=(frac(.673f*ix+.376f*dy+hue*19.817f)-.5f)*.493f;
                F edgeY=(frac(.719f*iy-.527f*dx+hue*61.387f)-.5f)*.493f;
                F spine=lo(sel(branchX,absF(h-tx*(2.f-2.f*tx)*edgeX),F(2)),
                           sel(branchY,absF(s-ty*(2.f-2.f*ty)*edgeY),F(2)));
                // A terminal still owns its junction on either side
                // of the centreline, even with no child in that half.
                spine=lo(spine,hi(tx,ty));
                F thick=.0041f+.0051f*r;
                F wood=mask(1.f,spine<thick);
                if constexpr(filtered){
                    F line=1.f/hi(.00013f,blur);
                    wood=sat(.5f+(thick-spine)*line)-sat(.5f-(thick+spine)*line);
                }
                I index=addi(muli(toI(x),433381701),muli(toI(y),718396007));
                I code=hash(addi(index,ivec(int(row.address))));
                F key=toF(shr(code,16))*(1.f/65536.f);
                F roll=toF(code&ivec(65535))*(1.f/65536.f);
                F tilt=2.f*roll-1.f;
                F turn=2.f/(1.f+sq(tilt));
                F cs=signCopy(turn-1.f,key-.5f),sn=tilt*signCopy(turn,key-.5f);
                F X=s*cs+h*sn,Y=h*cs-s*sn;
                X=X+Y*Y*(roll-.5f)*.271f;
                // Every terminal lies within a radius .461. Both files
                // shorten at the ends. Their outer tips rise towards
                // the terminal bud without truncating the top pair.
                F shaft=absF(X);
                F side=shaft/sqrtF(hi(.11f,1.f-4.9f*sq(Y)));
                F lift=lo(.5f,side*sweep);
                F along=(Y-.403f*lift)/(1.f-lift);
                F order=(along+.378f)*(1.f/pitch);
                F sideHue=sel(X<0,F(.159f),F(.643f));
                F dye=frac(key*127.671f+sideHue);
                // The two flanks unfold at different rates. A taper
                // continuous along the stalk keeps each blade margin
                // unchanged when a footprint spans two adjacent pairs.
                F tip=sq(sat((order-.5f)*(1.f/pairs)));
                F extent=(.261f+.124f*dye+.052f*habit)*(1.053f-.217f*tip);
                F width=frac(dye*9.671f);
                F height=pitch*(.309f+.083f*width-.035f*habit);
                F U=side/hi(.043f,extent);
                F fall=.194f*U*(2.f*U-1.f)*(2.f*key-1.f);
                F node=order+signCopy(.021f,X)+fall*height*(1.f/pitch);
                F phase=frac(node)-.5f;
                F Vv=phase*pitch/height;
                F line=hi(.00013f,blur),edgeScale=1.f/line;
                F lateral=.8f+.294f*U;
                F shore=1.f-sq(2*U-1)-sq(Vv*lateral);
                F gap=lo(shore*(height*.49f),lo(order,pairs-order)*pitch);
                F branch=lo(.012f-.016f*Y-shaft,.392f-absF(Y));
                F edge=hi(gap,branch);
                F opacity=mask(1.f,pass&(edge>0));
                if constexpr(filtered){
                    // Integrate both margins. A clipped ramp at each
                    // side preserves area even below the blade width.
                    F w=sqrtF(hi(0.f,4.f*U*(1.f-U)))*height/lateral;
                    F shift=absF(Vv)*height;
                    F leaf=sat(.5f+(w-shift)*edgeScale)-sat(.5f-(w+shift)*edgeScale);
                    F row=smooth(.214f,.661f,line*(1.f/pitch));
                    leaf=mix(leaf,sat((2.f/pitch)*w),row);
                    F length=sat(.5f+lo(order,pairs-order)*pitch*edgeScale);
                    F twig=hi(0.f,sat(.5f+branch*edgeScale)-sat(.5f-(.012f-.016f*Y+shaft)*edgeScale));
                    F wing=smooth(.5f,.445f,hi(tx,ty));
                    opacity=mask((twig+(1.f-twig)*leaf*length)*wing,pass);
                }
                F show=opacity;
                opacity=mask(show+(1.f-show)*wood,pass);
                auto first=(opacity>0.f)&(d<hit.depth);
                if constexpr(!cover)if(any(opacity>0.f)){
                    // A convex fold along each midrib and individual
                    // rachis angle. Derivatives are in normalised space.
                    V chord=a*cs+b*sn;
                    V stem=b*cs-a*sn;
                    F rib=smooth(.187f,.014f,absF(Vv))*smooth(.073f,.009f,blur);
                    F collar=smooth(.009f,.033f,shaft);
                    F sweep=1.f-sq(2.f*phase);
                    F tilt=Vv*sweep;
                    F mixTone=frac(dye*7.923f+floorF(node)*.579f);
                    dye=mix(dye,mixTone,.773f*sweep);
                    F fold=.28f*tilt+.158f*rib*hi(-1.f,lo(1.f,27.f*tilt));
                    F convex=hi(-1.f,lo(1.f,X*69.f))*.33f;
                    V n=(c+q*(2.f*bend))+chord*mix(convex,.44f*signCopy(1.f,X)*(1.f-U)+fold,collar)
                         +stem*(collar*(.373f*(dye-.5f)+.37f*tilt+fold*.217f));
                    F layer=show/hi(.000001f,opacity);
                    n=mix(c+q*(2.f*bend),n,layer);
                    n=sel(dot(n,w)>0,-n,n);
                    F tone=.157f+.352f*hue+mix(F(.116f),.294f*dye+.076f*rib,collar)+.208f*key;
                    tone=mix(F(.153f+.317f*hue),tone,layer);
                    if constexpr(filtered){
                        contacts.add(d,opacity,tone,n);
                        seal=sel(opacity<1.f,seal,d);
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
            if constexpr(!cover){
                // Directional visibility uses the same accumulation
                // order for projected area, even at grazing incidence.
                F opacity=hit.opacity;
                contacts.blend(hit);
                hit.opacity=opacity;
            }
            if(any(far>0)){
                auto avg=integral<cover>(offset,w,middle,impact,denominator,epsilon,t,hue,scale,size,radius);
                F area=hit.opacity*(1.f-far)+avg.opacity*far;
                if constexpr(cover){hit.opacity=area;return hit;}
                F fraction=avg.opacity*far/hi(.000001f,area);
                // An unresolved lane must agree with the chord-only
                // return, even when another lane still resolves a sprig.
                auto detail=far<1.f;
                hit.depth=sel(detail&(hit.opacity>0.f),mix(hit.depth,avg.depth,fraction),avg.depth);
                hit.tone=sel(detail,mix(hit.tone,avg.tone,fraction),avg.tone);
                hit.n=sel(detail,mix(hit.n,avg.n,fraction),avg.n);
                hit.unresolved=sel(detail,fraction,F(1));
                hit.opacity=area;
            }
        }
        return hit;
    }
#else
    ;
#endif
};
}
