#pragma once
#include <algorithm>
#include <array>
#include <memory>
#include <mutex>
#include <vector>
#include <cmath>
#include "habitat-inward.hpp"

namespace peri::colonies {
// The only world subtraction is in double precision. One local coordinate
// unit is a metre, including at the scale of a passenger's hands.
struct Pt {
    double x,y,z;
    Pt operator+(Pt b)const{return {x+b.x,y+b.y,z+b.z};}
    Pt operator-(Pt b)const{return {x-b.x,y-b.y,z-b.z};}
    Pt operator*(double k)const{return {x*k,y*k,z*k};}
    double dp(Pt b)const{return x*b.x+y*b.y+z*b.z;}
    Pt cp(Pt b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    double size()const{return std::sqrt(dp(*this));}
    Pt unit()const{return *this*(1/std::max(1.e-18,size()));}
    Vec f()const{return {float(x),float(y),float(z)};}
    explicit operator V()const{return V(f());}
};
inline Pt point(Vec a){return {a.x,a.y,a.z};}
struct Solid {
    int kind,mat;
    double x,y,z,a,b,c,yaw;
};
}
#include "habitat-layout.hpp"
#include "habitat-promenade.hpp"
#include "terrace.hpp"

namespace peri::colonies {
inline const Pt Forward=East.cp(Up).unit();
inline constexpr Pt alongX{1,0,0},alongY{0,1,0},alongZ{0,0,1};
inline Pt local(Pt a){return {a.dp(East),a.dp(Up),a.dp(Forward)};}
inline Pt coastLocal(Pt p){
    namespace H=civic::haven;
    return {p.dp(H::east),p.dp(H::up),p.dp(H::seaward)};
}
inline V coastLocal(V d){
    namespace H=civic::haven;
    return V(dot(d,V(H::east.f())),dot(d,V(H::up.f())),dot(d,V(H::seaward.f())));
}
inline Pt basis(const double* d){return {d[0],d[1],d[2]};}
inline Pt lotLocal(int id,Pt d){
    const auto& q=geo::terrace::sites[id-2];
    return {d.dp(basis(q.x)),d.dp(basis(q.up)),d.dp(basis(q.z))};
}
inline V lotLocal(int id,V d){
    const auto& q=geo::terrace::sites[id-2];
    return V(dot(d,V(basis(q.x).f())),dot(d,V(basis(q.up).f())),dot(d,V(basis(q.z).f())));
}
inline Pt observer(const Camera& c){
    auto p=c.nearEye;
    if(c.nearBody>=2&&c.nearBody<=4){
        const auto& lot=geo::terrace::sites[c.nearBody-2];
        return lotLocal(c.nearBody,Pt{p[0],p[1],p[2]}*1.e6-basis(lot.up)*(lot.radius+lot.level));
    }
    if(c.nearBody==0)return coastLocal(Pt{p[0],p[1],p[2]}-civic::haven::up*10.00779)*1.e6;
    return local(Pt{p[0],p[1],p[2]}-Up*(16.+altitude))*1.e6;
}
inline V local(V d){return V(dot(d,V(East.f())),dot(d,V(Up.f())),dot(d,V(Forward.f())));}
inline float radius(Vec global,float legacy){
    Pt q=point(global)-point(world[1].pos)-Up*(16.+altitude);
    // Peer appearance follows the same proximity law as flight separation.
    float s=std::clamp(float((q.size()-.017)/.32),0.f,1.f);
    return std::min(legacy,6.1e-6f+shipSize*s*s*(3-2*s));
}
inline constexpr int portRelative=1<<30,walkCycle=1<<28;
inline float passengerPhase(const Ship& person,unsigned tag){
    float phase=(-person.up.x-float(tag)-.25f)*2;
    if(person.id&(1<<27))
        phase+=(int((unsigned(person.id)>>16)&2047u)-1024)*(1.f/65536);
    return phase;
}
inline Pt guest(const Camera& c,const Ship& crew){
    if(c.nearBody>=2&&c.nearBody<=4)return observer(c)+lotLocal(c.nearBody,point(crew.pos))*1.e6;
    return observer(c)+(c.nearBody==0?coastLocal(point(crew.pos)):local(point(crew.pos)))*1.e6;
}
inline bool walking(Pt p){
    return std::abs(p.x)<96.&&p.y>.0&&p.y<2.1&&p.z>215.&&p.z<297.;
}
inline float relativeRadius(Pt p){
    if(std::abs(p.x)>=96.||p.z<=215.||p.z>=297.)return 6.1e-6f;
    float f=std::clamp(float((p.y-2.1)/12),0.f,1.f);
    return 6.e-7f+5.5e-6f*f*f*(3-2*f);
}
// End sections of a pressure hull. Normalised X and Z radii, centre
// slopes across the bay and a chamfer at each corner. The renderer and
// the directional light use the same ten planar distance constraints.
struct Loft {
    float x=1,z=1,dx=0,dz=0,ox=0,oz=0,cut=0,dc=0;
};
}
#include "habitat-cambium.hpp"
#include "habitat-nursery.hpp"
namespace peri::colonies {
struct Form {
    Pt mid,u,v,w,half;
    int type,skin;
    Loft section{};
    float origin=0;
};
// Clear pressure glazing always has the same box at all detail levels.
// The reversible sign also covers a feathered page during a hand-off.
inline constexpr float pressureTag=5925374.f;
inline bool pressurePane(float address){
    return address==pressureTag||address==(-1.f-pressureTag);
}
struct Workshop {
    std::vector<Form> objects;
    void put(int type,int mat,Pt pos,Pt size,double angle=0){
        double s=std::sin(angle),c=std::cos(angle);
        objects.push_back({pos,{c,0,-s},alongY,{s,0,c},size*.5,type,mat});
    }
    void box(int m,Pt p,Pt s,double a=0){put(0,m,p,s,a);}
    void drum(int m,Pt p,Pt s,double a=0){put(1,m,p,s,a);}
    void oval(int m,Pt p,Pt s,double a=0){put(2,m,p,s,a);}
    void strut(int m,Pt a,Pt b,double r){
        Pt h=b-a,n=h.unit();
        if(h.dp(h)<1.e-12)return;
        Pt u=n.cp(std::abs(n.z)<.87?alongZ:alongX).unit();
        objects.push_back({(a+b)*.5,u,n,u.cp(n),{r,h.size()*.5,r},1,m});
    }
    void fixed(){
        objects.reserve(2096);
        for(auto p:layout){
            if(p.kind==3)strut(p.mat,{p.x,p.y,p.z},{p.a,p.b,p.c},p.yaw);
            else put(p.kind,p.mat,{p.x,p.y,p.z},{p.a,p.b,p.c},p.yaw);
        }
        // Detached buoyancy tanks, fuel towers and transfer facilities.
        for(auto& site:sites)if(site[3]){
            Pt p{double(site[0]),double(site[1]),double(site[2])};
            double r=site[3]==1?95.:147.;
            oval(h_shell,p-Pt{0,.23*r,0},{2*r,.46*r,2*r});
            drum(h_keel,p-Pt{0,.06*r,0},{2*r,.09*r,2*r});
            drum(h_amber,p-Pt{0,.04*r,0},{2.008*r,.014*r,2.008*r});
            drum(h_porcelain,p,{1.96*r,.05*r,1.96*r});
            drum(h_brass,p-Pt{0,.56*r,0},{.26*r,.38*r,.26*r});
            for(int i=0;i<8;i++){
                double a=i*(6.28318530718/8.);
                double k=i?r*(.22+.149*(i%4)):1.57*r;
                Pt b=p+Pt{std::sin(a)*(i?.645:0),0,std::cos(a)*(i?.645:0)}*r;
                drum(h_facade,b+Pt{0,k*.5,0},{.28*r,k,.28*r});
                drum(h_porcelain,b+Pt{0,k,0},{.32*r,.11*r,.32*r});
                drum(h_brass,b+Pt{0,k*.37,0},{.315*r,.034*r,.315*r});
                if(!i)strut(h_steel,b+alongY*k,b+alongY*(1.3*k),.72);
            }
        }
    }
};
// Exact first roots of oriented box, cylinder and ellipsoid distance fields.
// Work in a unit frame for the slab tests. Closest-approach coordinates keep
// the discriminant stable for distant, thin structure.
struct Primitive {
    Vec p,u,v,w,size;
    float first;
    int type,skin;
    Loft section{};
    float origin=0;
    // Secondary rays supply their own origins. Store the centre in
    // metres and omit the eye-relative projection and entry estimate.
    explicit Primitive(const Form& s):p(s.mid.f()),size(s.half.f()),first(0),
        type(s.type),skin(s.skin),section(s.section),origin(s.origin){
        u=(s.u*(1/s.half.x)).f();v=(s.v*(1/s.half.y)).f();w=(s.w*(1/s.half.z)).f();
    }
    Primitive(const Form& s,Pt eye):size(s.half.f()),type(s.type),skin(s.skin),section(s.section),origin(s.origin){
        Pt o=eye-s.mid;
        auto& e=s.half;
        u=(s.u*(1/e.x)).f();v=(s.v*(1/e.y)).f();w=(s.w*(1/e.z)).f();
        p=Pt{o.dp(s.u)/e.x,o.dp(s.v)/e.y,o.dp(s.w)/e.z}.f();
        first=float(std::max(0.,o.size()-e.size()-.03));
    }
};
// A wall or a passing person can cut a crown in half. The order of
// the bounding boxes is arbitrary, so shade the candidates in their
// original order only after all opaque cutoffs have been established.
// The immutable pages of this frame own the primitive addresses.
struct LeafPass {
    struct Batch {Vec origin;float gain;};
    struct Entry {const Primitive* shape;Batch page;};
    static constexpr unsigned capacity=12;
    Entry local[capacity];
    unsigned count=0;
    Batch current;
    std::vector<Entry> spill;
    void keep(const Primitive& b){
        if(count<capacity)local[count++]={&b,current};
        else spill.push_back({&b,current});
    }
    template<class Receiver>
    static inline void absorb(Receiver& out,const Primitive& b,V p,V w,F low,F high,float gain,nursery::Filter::Stack* batch=nullptr){
        auto hit=nursery::Spray::trace<true,false,true>(b.size,b.origin,p,w,low,high,out.slope);
        if(!any(hit.opacity>0.f))return;
        V world=V(b.u)*hit.n.x+V(b.v)*hit.n.y+V(b.w)*hit.n.z;
        out.add(hit,world*(1.f/sqrtF(hi(1.e-19f,dot(world,world)))),b.origin<0?gain:1.f,batch);
    }
    template<class Receiver>
    __attribute__((noinline)) void resolve(Receiver& out,V d,F high,F low=.02f)const{
        // The compound trace never recurses. A sweep borrows the
        // worker's scratch vector and releases all entries before the
        // first call to material or atmospheric transport.
        static thread_local nursery::Filter::Stack records;
        auto batch=count>1&&!out.started?&records:nullptr;
        if constexpr(std::is_same_v<Receiver,nursery::Ordered>)batch=&records;
        if(batch)records.clear();
        auto project=[&](const Entry& q){
            const auto& b=*q.shape;
            V rel=V(q.page.origin)-V(b.p);
            auto chart=[&](V r){return V(dot(r,V(b.u)),dot(r,V(b.v)),dot(r,V(b.w)));};
            absorb(out,b,chart(rel),chart(d),low,high,q.page.gain,batch);
        };
        for(unsigned j=0;j<count;++j)project(local[j]);
        for(const auto& q:spill)project(q);
        if(batch){
            out.finish(records);
            records.clear();
            if(records.capacity()>128)nursery::Filter::Stack().swap(records);
        }
    }
};
struct Surface {
    F t,skin=0;
    V n=V(0);
    F h=0,u=0,v=0,bevel=0,curve=0,area=0;
    V coordinates=V(0),extents=V(0),normal=V(0),incident=V(0);
    // Axis of increasing chart v, in the same frame as the hit normal.
    // Keep it unnormalised until a material actually needs a tangent.
    V chartV=V(0);
    F kind=0,origin=0;
    // Keep the side of a dielectric even after the world normal has
    // been flipped to face the eye. The chart normal can be reoriented
    // for a swept or curved section and is unsuitable for this decision.
    F exit=0;
    nursery::Filter* grove=nullptr;
    nursery::Ordered* panels=nullptr;
    explicit Surface(F cutoff):t(cutoff){}
    // Each cap includes its end shift. Both kinds of curved or chamfered section
    // lie in the normalized unit box. A line through that box satisfies
    // the three pairwise cross-product intervals independent of depth.
    // The projected segment must also meet all three coordinate slabs.
    static inline auto support(V p,V w,F limit,float epsilon){
        // Measure the error in local coordinates. The allowance grows
        // with cancellation in a distant ray and includes the tiny
        // slope floor used by the exact plane quotients below.
        F magnitude=maxComp(absV(p));
        F margin=1.000012f+magnitude*1.12e-5f;
        V velocity=absV(w);
        V areas=absV(V(p.y*w.z-p.z*w.y,p.z*w.x-p.x*w.z,p.x*w.y-p.y*w.x));
        F pad=1.e-13f*(1.f+magnitude);
        V tip=p+w*limit;
        auto spans=[&](F a,F b){return (lo(a,b)<margin)&(hi(a,b)>-margin);};
        return (limit>epsilon)&spans(p.x,tip.x)&spans(p.y,tip.y)&spans(p.z,tip.z)&
                (areas.x<margin*(velocity.y+velocity.z)+pad)&
                (areas.y<margin*(velocity.z+velocity.x)+pad)&
                (areas.z<margin*(velocity.x+velocity.y)+pad);
    }
    template<bool secondary=false,bool occlusion=false> static bool hull(const Primitive& b,V p,V w,F limit,F& near,F& far,V& n){
        // Keep only the winning plane indices during the slab tests.
        // Reconstruct its normal once, including a chamfer's taper. A
        // secondary query always seeks an entry, never the exit face.
        near=F(-1.e16f);
        far=F(1.e16f);
        F entering(0),leaving(0);
        auto clip=[&](F slope,F room,float index){
            F meet=room/signCopy(hi(absF(slope),1.e-15f),slope);
            F start=sel(slope<0,meet,-1.e16f);
            F end=sel(slope>0,meet,1.e16f);
            // A parallel ray outside this plane never reaches the solid.
            // Apply this to primary entries and exits too. In particular
            // a ray along the kerb must not reach a window beside it.
            start=sel((absF(slope)<1.e-37f)&(room<0),1.e17f,start);
            if constexpr(!occlusion)entering=sel(start>near,index,entering);
            if constexpr(!secondary)leaving=sel(end<far,index,leaving);
            near=hi(near,start);
            far=lo(far,end);
        };
        const auto& k=b.section;
        // Opposed axial caps share one signed denominator. Keep
        // each room/denominator quotient in its original rounding.
        // Parallel rays outside either cap miss the entire solid,
        // for both primary and secondary intersections.
        F capDen=signCopy(hi(absF(w.y),1.e-15f),w.y);
        F upper=(1-p.y)/capDen,lower=(1+p.y)/-capDen;
        near=hi(near,sel(w.y<0,upper,sel(w.y>0,lower,near)));
        far=lo(far,sel(w.y>0,upper,sel(w.y<0,lower,far)));
        near=sel((absF(w.y)<1.e-37f)&(absF(p.y)>1.f),1.e17f,near);
        auto side=[&](F slope,F offset,float taper,float half,float index){
            clip(slope+w.y*taper,half-(offset+p.y*taper),index);
        };
        side(-w.x,-p.x,-k.dx+k.ox,k.x,-3);
        side(-w.z,-p.z,-k.dz+k.oz,k.z,-1);
        side( w.x, p.x,-k.dx-k.ox,k.x, 3);
        side( w.z, p.z,-k.dz-k.oz,k.z, 1);
        constexpr float bias=secondary?.00072f:.02f;
        // More clipping can only shrink this interval.
        if(!any(lo(far,limit)>hi(near,bias)))return false;
        auto edge=[&](float x,float z){
            float taper=-k.dx-k.dz+k.dc-k.ox*x-k.oz*z;
            clip(x*w.x+taper*w.y+z*w.z,(k.x+k.z-k.cut)-(x*p.x+taper*p.y+z*p.z),3*x+z);
        };
        edge(-1,-1);edge(-1,1);edge(1,-1);edge(1,1);
        // Apply the caller's entry/exit choice before decoding a
        // chamfer normal. Sparse packets can miss every active ray.
        F winner=secondary?near:sel(near>bias,near,far);
        if(!any((winner<limit)&(winner>bias)&(far>near)))return false;
        if constexpr(occlusion)return true;
        F index=secondary?entering:sel(near>bias,entering,leaving);
        F x=floorF((index+1)*F(1.f/3.f)),z=index-3*x;
        F y=sel(absF(z)<.5f,-k.dx-k.ox*x,
                sel(absF(x)<.5f,-k.dz-k.oz*z,(-k.dx-k.dz+k.dc)-k.ox*x-k.oz*z));
        F cap=signCopy(1,w.y);
        n=V(x,sel(absF(index)<.5f,sel(near>bias,-cap,cap),y),z);
        return true;
    }
    // Sources on one stellar disc share a position in the local chart.
    static V relative(const Primitive& b,V start){
        V p=start-V(b.p);
        return V(dot(p,V(b.u)),dot(p,V(b.v)),dot(p,V(b.w)));
    }
    template<bool detail=false,bool secondary=false,bool rebase=false,bool admitted=false,bool rigid=false> void sample(const Primitive& b,V d,V start=V(0)){
        query<detail,secondary,rebase,admitted,false,false,rigid>(b,d,start,t,this);
    }
    // A shadow segment retires once its first valid entry lies between
    // the receiver and the light. It never needs a normal or a material.
    template<bool prepared=false> static F transmit(const Primitive& b,V start,V d,F cutoff){
        if(!any(cutoff>.00072f))return cutoff;
        query<false,true,false,false,true,prepared>(b,d,start,cutoff,nullptr);
        return cutoff;
    }
    template<bool detail,bool secondary,bool rebase,bool admitted,bool segment,bool prepared=false,bool rigid=false>
    static void query(const Primitive& b,V d,V start,F& t,Surface* out){
        nursery::Filter* grove=nullptr;
        if constexpr(!segment)grove=out->grove;
        constexpr float epsilon=secondary?.00072f:.02f;
        if constexpr(!admitted&&!secondary&&!rebase){if(!any(t>b.first))return;}
        V p(b.p),dx(b.u),dy(b.v),dz(b.w);
        if constexpr(prepared)p=start;
        else if constexpr(secondary||rebase){
            V relative=start-p;
            p=V(dot(relative,dx),dot(relative,dy),dot(relative,dz));
        }
        V w(dot(d,dx),dot(d,dy),dot(d,dz));
        V n;
        F near,far;
        const bool leaf=!rigid&&b.type>1&&nursery::leaves(b.origin);
        F plantTone=0.f;
        if(leaf){
            if(grove){
                LeafPass::absorb(*grove,b,p,w,epsilon,t,grove->gain);
                return;
            }
            auto shot=nursery::Spray::trace<false>(b.size,b.origin,p,w,epsilon,t,0.f);
            if(!any(shot.depth<t))return;
            near=shot.depth;far=near+1.f;n=shot.n;
            if constexpr(detail)plantTone=shot.tone;
        }else if(!b.type){
            if constexpr(secondary)if(pressurePane(b.origin))return;
            V inv(1/signCopy(hi(absF(w.x),1.e-14f),w.x),1/signCopy(hi(absF(w.y),1.e-14f),w.y),1/signCopy(hi(absF(w.z),1.e-14f),w.z));
            V center=inv*(-p),side=absV(inv);
            V a=center-side,z=center+side;
            near=hi(a.x,hi(a.y,a.z));far=lo(z.x,lo(z.y,z.z));
            if(!any((near<t)&(far>hi(near,epsilon))))return;
            auto front=near>0;
            V m=sel(front,a,-z);
            n=sel(m.x>hi(m.y,m.z),V(-signCopy(1,w.x),0,0),
                  sel(m.y>m.z,V(0,-signCopy(1,w.y),0),V(0,0,-signCopy(1,w.z))));
            if constexpr(!secondary)if(pressurePane(b.origin)){
                if(auto* panes=out->panels?out->panels:grove){
                    // Integrate the actual chord of the finite panel.
                    // An opaque jamb may arrive later in this packet.
                    F gate=sel(near>epsilon,near,far);
                    auto ok=(gate<t)&(gate>epsilon)&(far>near);
                    V axis=dx*(n.x*b.size.x)+dy*(n.y*b.size.y)+dz*(n.z*b.size.z);
                    panes->panel(gate,lo(.95f,far-hi(near,0.f)),axis,ok);
                }
                return;
            }
        }else if(b.type==4){
            if constexpr(secondary)if(!any(support(p,w,t,epsilon)))return;
            if(!Cambium(b.section).sweep(p,w,t,F(epsilon),near,far,n))return;
        }else if(b.type==3){
            if constexpr(secondary)if(!any(support(p,w,t,epsilon)))return;
            int entry=-1;
            if constexpr(!secondary&&!rebase)entry=LoftEntry::clip(b,w,t,near,far,n);
            if(!entry||(entry<0&&!hull<secondary,segment>(b,p,w,t,near,far,n)))return;
        }else{
            F a=dot(w,w),numerator=dot(w,p);
            if(b.type==1){
                a=w.x*w.x+w.z*w.z;
                numerator=w.x*p.x+w.z*p.z;
            }
            F inv=1/hi(1.e-28f,a),center=-numerator*inv;
            V offset=p+w*center;
            F q=1-(b.type==1?sq(offset.x)+sq(offset.z):dot(offset,offset));
            if(!any(q>0))return;
            F half=sqrtF(q*inv);
            near=center-half;far=center+half;
            if(b.type==1){
                F iv=1/signCopy(hi(1.e-14f,absF(w.y)),w.y);
                F mid=-p.y*iv,l=mid-absF(iv),r=mid+absF(iv);
                near=hi(near,l);far=lo(far,r);
                auto cap=sel(near>0,l-near,far-r)>-.00001f;
                V q=p+w*sel(near>0,near,far);
                n=sel(cap,V(0,-signCopy(1,w.y),0),V(q.x,0,q.z));
            }else n=p+w*sel(near>0,near,far);
        }
        // A secondary ray leaves a surface. Accept only the next entry
        // into a solid. In particular do not reflect the back of a wall
        // the eye ray just hit at a grazing angle.
        F hit=secondary?near:sel(near>epsilon,near,far);
        auto take=(hit<t)&(hit>epsilon)&(far>near);
        if constexpr(segment){
            t=sel(take,F(0),t);
        }else if(any(take))
            out->finish<detail,secondary>(b,d,p,w,n,hit,near,take,plantTone,leaf);
    }
    template<bool detail,bool secondary,class Mask>
    __attribute__((always_inline)) void finish(const Primitive& b,V d,V p,V w,V n,F hit,F near,Mask take,F plantTone,bool leaf){
        constexpr float epsilon=secondary?.00072f:.02f;
        V dx(b.u),dy(b.v),dz(b.w);
        V q=p+w*hit;
        V world=dx*n.x+dy*n.y+dz*n.z;
        // A 32 km or larger half extent can make a genuine face normal
        // shorter than the unitOrZero noise floor. Change its exponent
        // before any material, visibility or reflection ray reads it.
        // Leave the intersection basis and the stored chart axes intact.
        if(b.type==3&&std::max({b.size.x,b.size.y,b.size.z})>31000.f)
            world=world*65536.f;
        if constexpr(secondary&&!detail){
            t=sel(take,hit,t);
            skin=sel(take,float(b.skin+1),skin);
            this->n=sel(take,world,this->n);
            origin=sel(take,b.origin,origin);
            return;
        }
        if constexpr(detail){
            V chart=q*V(b.size),extent(b.size),tangent=w*V(b.size),normalChart=n;
            V axisY=dy,axisZ=dz;
            if(b.type==4){
                Cambium field(b.section);
                V a=field.local(q),t=field.local(w);
                F radius=sqrtF(hi(1.e-7f,sq(a.x)+sq(a.z)));
                auto side=(sq(n.x)+sq(n.z))>0.0000001f;
                V extentAt(b.size.x/field.sx,b.size.y,b.size.z/field.sz);
                normalChart=sel(side,V(a.x/radius,0,a.z/radius),n);
                chart=sel(side,V(a.x/radius,a.y,a.z/radius)*extentAt,chart);
                tangent=sel(side,V(t.x/radius,t.y,t.z/radius)*extentAt,tangent);
                extent=sel(side,extentAt,extent);
            }
            if(b.type==3&&b.skin>=4194304){
                float label=b.origin<0?-b.origin-1.f:b.origin;
                if(label>=4194304.f&&label<4718592.f&&(int(label)&256)){
                    // A continuous cliff is extruded along its tangent.
                    // Order the optical chart as frontage / up / depth.
                    chart={chart.y,chart.z,chart.x};extent={extent.y,extent.z,extent.x};
                    normalChart={n.y,n.z,n.x};tangent={tangent.y,tangent.z,tangent.x};
                    axisY=dz;axisZ=dx;
                }
            }
            coordinates=sel(take,chart,coordinates);
            chartV=sel(take,sel(absF(normalChart.y)>.97f,axisZ,axisY),chartV);
            extents=sel(take,extent,extents);
            normal=sel(take,normalChart,normal);
            incident=sel(take,tangent,incident);
            kind=sel(take,float(b.type),kind);
            if constexpr(!secondary)exit=sel(take,mask(1.f,near<epsilon),exit);
            origin=sel(take,b.origin,origin);
        }
        V absq=absV(q);
        V point=q*V(b.size);
        F u0=point.x;
        F trim=0;
        if(b.type==0){
            u0=sel(absF(n.x)>.5f,point.z,point.x);
            V h=(V(1)-absq)*V(b.size)+absV(n)*1.e5f;
            trim=lo(h.x,lo(h.y,h.z));
        }else if(b.type==4){
            const Cambium field(b.section);
            V section=field.local(q);
            trim=sel((sq(n.x)+sq(n.z))<1.e-7f,
                     hi(0.f,field.inside(section))*(.5f*std::min(b.size.x/field.sx,b.size.z/field.sz)),
                     (1-absq.y)*b.size.y);
        }else if(b.type==3){
            const auto& k=b.section;
            F x=absF(q.x-k.ox*q.y),z=absF(q.z-k.oz*q.y);
            F side=k.x+k.dx*q.y-x,roof=k.z+k.dz*q.y-z;
            F corner=roof+side-k.cut-k.dc*q.y;
            F merge=sel(absF(n.x)+absF(n.z)>1.5f,lo(side*b.size.x,roof*b.size.z),
                        hi(.0f,corner)*std::min(b.size.x,b.size.z));
            trim=sel(absF(n.x)+absF(n.z)<.5f,lo(side*b.size.x,roof*b.size.z),
                     lo(merge,(1-absq.y)*b.size.y));
        }else{
            u0=q.x;
            trim=sel(absF(n.y)>.999f,(1-sqrtF(q.x*q.x+q.z*q.z))*b.size.x,
                      (1-absq.y)*b.size.y);
        }
        t=sel(take,hit,t);
        skin=sel(take,float(b.skin+1),skin);
        n=sel(dot(world,d)>0,-world,world);
        this->n=sel(take,n,this->n);
        h=sel(take,point.y+b.size.y,h);
        // A ray in a window or a bounce sees the same lamina as a
        // primary ray. Its scalar surface chart carries the sampled
        // pigment instead of the envelope's unused longitude.
        if constexpr(detail)if(leaf)u0=plantTone;
        u=sel(take,u0,u);
        v=sel(take,b.type?q.z:point.z,v);
        curve=sel(take,b.type?b.size.x:0.f,curve);
        area=sel(take,(b.size.x+b.size.z)*b.size.y,area);
        bevel=sel(take,trim,bevel);
    }
};
}
