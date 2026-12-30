#pragma once
#include "parts.hpp"
#include "retirement.hpp"
#include "spindle-live.hpp"
#include "spindle-gallery.hpp"
#include "spindle-camera.hpp"
#include "spindle-yard.hpp"
#include <vector>
#include <mutex>
#include <memory>
#include <algorithm>
#include <array>
#include <limits>
#include <optional>

// The space elevator lives in the same rotating frame as its force solve.
// Use doubles once per support. The packet kernels then work around the
// closest point on each axis, even at either end of the ten-million-metre span.
namespace peri::lift {
using D=spindle::Vec;
inline D vec(Vec p){return {p.x,p.y,p.z};}
inline V packet(D p){return V(float(p.x),float(p.y),float(p.z));}
inline D basis(D v){return {v.dot(spindle::side),v.dot(spindle::up),v.dot(spindle::pole)};}
inline V frame(V v){
    return {dot(v,packet(spindle::side)),dot(v,packet(spindle::up)),dot(v,packet(spindle::pole))};
}
// Shared by the cable and the settlement projection. Their coverage
// tests use the actual lens. A narrow, finite field remains a real view.
inline bool projects(const Camera& c){
    return c.w>=1&&c.w<=4096&&c.h>=1&&c.h<=8192&&c.tanHalf>0&&
           std::isfinite(c.tanHalf)&&std::isfinite(.5f*c.h/c.tanHalf);
}
inline D observer(const Camera& c){
    D p=vec(c.pos);
    if(c.nearBody==0||c.nearBody==2){
        auto& b=world[c.nearBody];
        p=vec(b.pos)+D{c.nearEye[0],c.nearEye[1],c.nearEye[2]};
    }else if(c.nearBody==-1||c.nearBody==-16){
        D q{c.nearEye[0],c.nearEye[1],c.nearEye[2]};
        if(float(q.x)==c.pos.x&&float(q.y)==c.pos.y&&float(q.z)==c.pos.z)p=q;
    }
    return spindle::local(p*1.e6);
}
constexpr double tiny=.016;
inline double track(int id,double t){
    const double phase=std::fmod(t+14080.*id/spindle::shuttles,14080.);
    const double u=std::clamp((std::fmod(phase,7040.)-6860.)/120.,0.,1.);
    return (phase<7040.?9.4:-9.4)*(1-2*u*u*u*(10+u*(6*u-15)));
}
enum Style : int { Strand, Line, Shield, Frame, Ceramic, Copper, Cab, Beacon, Flange, Spine };
struct Tube {
    D u,nearest;
    float start,end,radius,phase,weight;
    int style;
    float bore=0;
};
struct Contact {
    F t,opacity,u,style,range,beam;
    V normal;
    explicit Contact(F depth):t(depth*1.e6f),opacity(0),u(0),style(0),range(0),beam(0),normal(0){}
};
// Intersection with a capped finite swept disk. The closest-line distance
// does not subtract two large squared lengths as a quadratic root would.
template<bool offset=false,bool shadeOnly=false>
inline void trace(const Tube& a,V d,F width,Contact& hit,V origin=V(0),F valid=1.f){
    V u=packet(a.u),r=packet(a.nearest);
    F move(0);
    if constexpr(offset){
        move=dot(u,origin);
        r=r-origin+u*move;
    }
    const F y=dot(u,d);
    const V c=cross(d,u);
    const F h=1.f/sqrtF(hi(1.e-16f,dot(c,c)));
    const F at=dot(r,d)*h*h;
    const F q=dot(r,c)*h;
    const F span=sqrtF(a.radius*a.radius-sq(q))*h;
    const F inv=1.f/sel(absF(y)>1.e-10f,y,sel(y<0,-1.e-10f,1.e-10f));
    const F l=inv*(a.start-move),b=inv*(a.end-move);
    const F loT=lo(l,b),endT=hi(l,b);
    const F nearT=hi(loT,at-span),farT=lo(endT,at+span);
    F t=sel(nearT>tiny,nearT,farT);
    // At 32768 m the old tolerance rounded away before comparison,
    // silently dropping every strip whose centre misses a pixel. Test
    // overlap in local differences, including zero-width tangencies.
    auto choose=(valid>0)&(t>tiny)&(t<hit.t)&((farT-nearT)>-1.e-3f);
    F sleeve=0;
    if(a.bore>0&&any(choose)){
        // Difference of two finite circular cylinders. A moving car
        // travels through the bearing, not through its solid end caps.
        // Keep both intervals for reflections beginning inside the gap.
        F gap=sqrtF(hi(0,a.bore*a.bore-sq(q)))*h;
        F left=lo(farT,at-gap),right=hi(nearT,at+gap);
        auto first=(left>tiny)&(left>nearT);
        F front=sel(first,nearT,right),back=sel(first,left,farT);
        F cut=sel(front>tiny,front,back);
        auto inside=absF(q)<a.bore;
        sleeve=mask(1.f,inside&(absF(cut-t)>.00001f));
        t=sel(inside,cut,t);
        choose=choose&((absF(q)>a.bore)|((back>front)&(t>tiny)&(t<hit.t)));
    }
    if(!any(choose))return;
    const F physical=hi(.00008f,width*hi(0,t));
    const F alpha=lo(sat((a.radius-absF(q))/physical+.5f),sat((2*a.radius)/physical))*a.weight;
    choose=choose&(alpha>.00001f);
    if(!any(choose))return;
    if constexpr(shadeOnly){
        hit.opacity=hi(hit.opacity,mask(alpha,choose));
        return;
    }
    F c0=(lo(a.radius,q+.5f*physical)+hi(-a.radius,q-.5f*physical))*(.5f/a.radius);
    c0=lo(1,hi(-1,c0));
    V n=c*(-h*c0)+cross(c,u)*(sel(nearT>tiny,h,-h)*sqrtF(1-sq(c0)));
    const auto cap=((loT>at-span)&(nearT>tiny))|((at+span>endT)&(F(tiny)>nearT));
    n=sel(cap,u*sel(y>0,-1.f,1.f)*sel(nearT>tiny,1.f,-1.f),n);
    if(a.bore>0){
        V bore=unitOrZero((d-u*y)*t-r);
        n=sel(sleeve>0,bore*sel(dot(bore,d)>0,-1.f,1.f),n);
    }
    hit.normal=sel(choose,n,hit.normal);
    hit.opacity=sel(choose,alpha,hit.opacity);
    hit.t=sel(choose,t,hit.t);
    hit.u=sel(choose,t*y+(move+a.phase),hit.u);
    hit.style=sel(choose,F(float(a.style)),hit.style);
    hit.range=sel(choose,physical,hit.range);
    hit.beam=sel(choose,F(a.radius),hit.beam);
}
#include "spindle-gantry.hpp"
inline F stripes(F s,float period,float fracOn,F spread){
    // Integrate an exact periodic box over the axial pixel footprint.
    auto energy=[&](F u){return floorF(u)*fracOn+lo(frac(u),fracOn);};
    F x=s*(1.f/period);
    x=frac(x);
    F w=hi(.00012f,lo(32,spread*(1.f/period)));
    return mix(sat((energy(x+.5f*w)-energy(x-.5f*w))/w),fracOn,smooth(1.5f,4.f,w));
}
inline auto is(F k,int value){return absF(k-float(value))<.25f;}
inline F visibility(V s,F y){
    // Local sea and lunar radii already include the endpoint relief.
    const F r=sqrtF(sq(s.x)+sq(s.z));
    const F nearPlanet=(float(spindle::sea)+y)*r-float(spindle::sea);
    const F moon=(float(spindle::D-spindle::sea)-y)*r-float(spindle::moon);
    return sel(s.y>0,smooth(-5000,5000,moon),smooth(-40000,40000,nearPlanet));
}
inline V bounce(V n,V d,V source,V base,F rough,F glossy,F power,V tint){
    const F incidence=sat(dot(n,source)),mu=sat(-dot(n,d));
    const V b=source-d;
    const V h=b*(1/sqrtF(hi(1.e-10f,dot(b,b))));
    const F a=sq(rough),k=sq(rough+1)*.125f;
    const F dist=sq(a)/sq(1+(sq(a)-1)*sq(sat(dot(n,h))));
    const F denom=(mu*(1-k)+k)*(incidence*(1-k)+k);
    const F v=1-sat(dot(h,source));
    const F F0=.042f+glossy*.31f;
    const F schlick=F0+(1-F0)*sq(sq(v))*v;
    return tint*(incidence*power)*(base*(1-glossy*.64f)+V(1)*(dist*schlick*(.25f/denom)));
}
inline V shade(const Contact& h,V d,F height,F realKey,F realFill,V echo=V(0),F shadeMix=0.f){
    const V n=h.normal;
    const F mu=sat(-dot(n,d)),s=h.u;
    const F f=h.range/hi(.10f,mu);
    const F seam=stripes(s,12,.016f,f);
    const F rib=stripes(s,1.5f,.087f,f);
    const F rim=stripes(s,48,.065f,f);
    const F ochre=stripes(s+F(41.8f),384,.052f,f);
    const F warning=stripes(s,12,.45f,f);
    const F edge=smooth(.74f,.91f,absF(n.x));
    const F glazing=(1-rim)*(1-rib*.95f)*(1-seam);
    const F screened=sel(is(h.style,Shield),glazing*sat((1-edge)*1.17f),0);
    const F cab=sel(is(h.style,Cab),stripes(s,6,.47f,f)*(1-edge)*(1-rib),0);
    const F polish=sat(screened+cab);
    const F along=stripes(s+F(.15f),1.5f,.024f,f);
    const F tracks=stripes(s+F(1.48f),12,.032f,f);
    const F jointBands=stripes(s+F(.12f),6,.22f,f);
    V metal=mix(V(.075f,.098f,.117f),V(.52f,.526f,.492f),.108f+.52f*rim+.11f*rib+.258f*jointBands);
    metal=sel(is(h.style,Spine),V(.135f,.163f,.25f),metal);
    metal=sel(is(h.style,Line),V(.07f,.096f,.11f),metal);
    metal=sel(is(h.style,Strand),V(.038f,.050f,.059f),metal);
    V ceramic=mix(V(.53f,.52f,.47f),V(.29f,.30f,.29f),jointBands)*(1.f-.55f*rib);
    metal=sel(is(h.style,Ceramic)|is(h.style,Cab),ceramic,metal);
    metal=mix(metal,V(.67f,.152f,.032f),ochre*(.55f+warning*.45f));
    metal=sel(is(h.style,Copper),V(.51f,.126f,.042f),metal);
    metal=sel(is(h.style,Flange),V(.185f,.232f,.25f),metal);
    metal=mix(metal,V(.014f,.039f,.05f),polish);
    metal=metal*(1-.67f*seam-.25f*along)*(1-.73f*tracks);
    F micro=sat(stripes(s+.1f,1.5f,.16f,f)-.16f);
    metal=metal*(1-.34f*micro);
    const F rough=lo(.68f,.36f-.2f*polish+.12f*rim+sat(f*.29f)*.16f);
    const F conductive=.48f+.31f*polish;
    const V primary=frame(key()),secondary=frame(sunlight());
    V radiance=bounce(n,d,primary,metal,rough,conductive,realKey,V(1,.944f,.843f));
    radiance=radiance+bounce(n,d,secondary,metal,rough,conductive,realFill*.112f,V(1.33f,.863f,.527f));
    // Earthshine plus reflected light from the illuminated lunar cap.
    const F grazing=sq(1-mu);
    const F moonView=sat(.5f+.5f*n.y);
    const F moonOmega=sq(float(spindle::moon)/hi(float(spindle::moon),float(spindle::D-spindle::sea)-height));
    const V surround=V(.027f,.055f,.093f)*(1.02f-moonView)+V(.22f,.18f,.15f)*(moonOmega*moonView);
    const F spec=.072f+grazing*.59f+.11f*polish;
    radiance=radiance+metal*(surround+V(.009f,.013f,.02f))+mix(surround*grazing,echo,sat(shadeMix))*(spec*conductive);
    const F wrap=sq(sat(.66f-.28f*n.y-.19f*n.z));
    radiance=radiance+metal*V(.096f,.194f,.31f)*(wrap*stripes(s+2,48,.295f,f));
    const F guide=stripes(s,48,.035f,f);
    const F joint=stripes(s,384,.042f,f);
    const F lit=sel(is(h.style,Beacon),.96f,sel(is(h.style,Line),.58f*guide,0.f));
    radiance=radiance+V(.19f,.8f,1.15f)*(lit*(1-joint))+V(1.7f,.28f,.06f)*(joint*lit);
    radiance=radiance+V(1.04f,.618f,.284f)*(cab*.74f);
    radiance=radiance+V(.087f,.304f,.534f)*(screened*(.019f+.075f*edge));
    return V(sqrtF(radiance.x),sqrtF(radiance.y),sqrtF(radiance.z));
}
// An all-direction second-hit tree. Keep casters outside the field of
// view too. The screen bins alone would drop their shadows as we pan.
struct Spatial {
    struct Extent {
        D lo,hi;
        unsigned object;
    };
    struct Block {
        D low,high;
        int from,to,escape;
    };
    std::vector<Extent> bounds;
    std::vector<Block> nodes;
    static D minimum(D a,D b){return {std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)};}
    static D maximum(D a,D b){return {std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)};}
    void include(unsigned id,D p,D q,double r){
        const double wide=r+.015;
        D margin{wide,wide,wide};
        bounds.push_back({minimum(p,q)-margin,maximum(p,q)+margin,id});
    }
    void split(int first,int last){
        auto lo=bounds[first].lo,hi=bounds[first].hi;
        for(int i=first+1;i<last;i++){lo=minimum(lo,bounds[i].lo);hi=maximum(hi,bounds[i].hi);}
        int self=nodes.size();
        nodes.push_back({lo,hi,first,last,0});
        if(last-first>5){
            const auto v=hi-lo;
            int k=v.x>v.y?0:1;
            if(v.z>std::max(v.x,v.y))k=2;
            auto c=[&](const Extent& t){
                const auto p=t.lo+t.hi;
                return k==0?p.x:k==1?p.y:p.z;
            };
            const int mid=(first+last)/2;
            std::nth_element(bounds.begin()+first,bounds.begin()+mid,bounds.begin()+last,
                [&](const Extent& a,const Extent& b){
                    return c(a)<c(b)||(c(a)==c(b)&&a.object<b.object);
                });
            nodes[self].to=first;
            split(first,mid);
            split(mid,last);
        }
        nodes[self].escape=int(nodes.size());
    }
    void build(){
        if(!bounds.empty()){nodes.reserve(bounds.size());split(0,int(bounds.size()));}
    }
    // A clipped cone follows the reflected or solar direction. Direct
    // tests integrate the visible width of each member over the source disk.
    template<bool shadow> void cast(const std::vector<Tube>& geometry,V p,V d,F width,Contact& best,F eligible)const{
        auto inv=[](F a){return 1.f/sel(absF(a)>1.e-9f,a,sel(a<0,-1.e-9f,1.e-9f));};
        const V step={inv(d.x),inv(d.y),inv(d.z)};
        int i=0;
        while(i<int(nodes.size())){
            const auto& box=nodes[i];
            const V a=(packet(box.low)-p)*step,b=(packet(box.high)-p)*step;
            const F in=hi(lo(a.x,b.x),hi(lo(a.y,b.y),lo(a.z,b.z)));
            const F out=lo(hi(a.x,b.x),lo(hi(a.y,b.y),hi(a.z,b.z)));
            auto live=(hi(.002f,in)<lo(best.t,out))&(eligible>0);
            if constexpr(shadow)live=live&(best.opacity<.995f);
            if(!any(live)){i=box.escape;continue;}
            if(box.to==box.from){++i;continue;}
            for(int j=box.from;j<box.to;j++)
                trace<true,shadow>(geometry[bounds[j].object],d,width,best,p,eligible);
            ++i;
        }
    }
    F shadowed(const std::vector<Tube>& geometry,V p,V n,F h,V s,F size,F weight)const{
        F power=visibility(s,h);
        F on=mask(weight,(dot(n,s)>.002f)&(power>0));
        if(!any(on>0))return power;
        Contact disk(F(.00026f));
        cast<true>(geometry,p,s,size,disk,on);
        return power*(1-weight*disk.opacity);
    }
};

#include "spindle-film.hpp"
struct View {
    static constexpr int cw=Film::cw,ch=Film::ch;
    D eye,right,up,forward;
    Camera cam;
    int nx,ny;
    double zoom,clock;
    // Length swept during a 1/120 s shutter in the in-game clock.
    // It is nonzero only for an observer aboard a scheduled car.
    double swept=0.,lugWeight=1.;
    D seated{};
    int direction=0;
    std::array<D,spindle::count+1> point{};
    std::vector<Tube> tubes;
    Spatial spatial;
    std::vector<std::vector<unsigned>> table;
    Truss truss;
    std::vector<std::array<uint64_t,4>> used;
    Film film;
    struct Room {
        D eye;
        int x0,y0,x1,y1;
        std::shared_ptr<Gallery::Journey> trip;
        float detail;
        bool inside()const{
            double r=eye.x*eye.x+eye.z*eye.z;
            double y=eye.y< -1.88?eye.y+Gallery::pitch:eye.y;
              return !trip->landing&&r>1.38&&r<12.97&&y> -1.59&&y<1.836;
        }
    };
    std::vector<Room> rooms;
    int occupied=-1;
    bool cabinClear=false;
    CabinLens lens;
    std::unique_ptr<Camera> offboard;
    struct Dock {
        D eye;
        int x0,y0,x1,y1,type;
        float weight;
        std::array<const Gallery::Journey*,2> people{};
    };
    std::vector<Dock> docks;
    D project(D p)const{return {p.dot(right),-p.dot(up),p.dot(forward)};}
    bool bounds(D a,D b,double r,int& x0,int& y0,int& x1,int& y1)const{
        auto p=project(a),q=project(b);
        if(p.z>q.z)std::swap(p,q);
        if(q.z+r<tiny)return false;
        // Clip the centreline only where its whole enclosing cube misses
        // the eye halfspace. Retain the cap facing into the field of view.
        if(p.z+r<tiny)p=p+(q-p)*((tiny-r-p.z)/(q.z-p.z));
        // Project both ends of a conservative enclosing box. Extrema of
        // linear fractional projection are attained at one of its vertices.
        auto axis=[&](double l,double h,int n,int block,int& first,int& last){
            const auto fix=[&](double u,double z){
                return u/std::max(tiny,z-std::copysign(r,u));
            };
            const double lo=.5*n-zoom*std::max(fix(r-l,p.z),fix(r-h,q.z))-2;
            const double hi=.5*n+zoom*std::max(fix(r+l,p.z),fix(r+h,q.z))+2;
            if(lo>n||hi<0)return false;
            first=int(std::max(0.,lo))/block;last=int(std::min(double(n-1),hi))/block;
            return first<=last;
        };
        return axis(p.x,q.x,cam.w,cw,x0,x1)&&axis(p.y,q.y,cam.h,ch,y0,y1);
    }
    template<class Output> inline void segment(D a,D b,double rad,int type,double origin,double weight,double bore,
                                               Output output)const{
        a=a-eye;b=b-eye;
        D r=b-a;
        double len=r.length();
        if(!(len>1.e-6&&rad>0&&weight>1.e-4))return;
        D u=r*(1./len);
        double h=a.dot(u);
        D lateral=a-u*h;
        double front=std::max({0.,h,-h-len});
        double away=std::sqrt(lateral.dot(lateral)+front*front);
        // Keep subpixel rail coverage physically proportional to width.
        // Taper only below 1/1000 of a display sample.
        const double diameter=2*rad*zoom/std::max(.01,away);
        if(diameter<.00015)return;
        weight*=std::clamp((diameter-.00015)/.00085,0.,1.);
        int x0=0,x1=0,y0=0,y1=0;
        const bool draws=bounds(a,b,rad,x0,y0,x1,y1);
        const bool casts=away<6300.;
        if(!draws&&!casts)return;
        const float phase=float(std::remainder(origin-h,384.));
        output(Tube{u,lateral,float(h),float(h+len),float(rad),phase,float(weight),type,float(bore)},
               a,b,casts,draws,x0,y0,x1,y1);
    }
    void add(D a,D b,double rad,int type,double origin=0.,double weight=1.,double bore=0.){
        segment(a,b,rad,type,origin,weight,bore,[&](Tube tube,D p,D q,bool casts,bool draws,int x0,int y0,int x1,int y1){
            const unsigned id=unsigned(tubes.size());
            tubes.push_back(tube);
            if(casts)spatial.include(id,p,q,rad);
            if(!draws)return;
            for(int j=y0;j<=y1;j++)for(int i=x0;i<=x1;i++){
                table[j*nx+i].push_back(id);
                used[j][i>>5]|=uint64_t(3)<<((2*i)&63);
            }
        });
    }
    D axis(double s)const{
        int a=0,b=spindle::count;
        while(b-a>1){
            int i=(a+b)>>1;
            if(point[i].y<s)a=i;else b=i;
        }
        D p=point[a],step=point[b]-p;
        return p+step*((s-p.y)/step.y);
    }
    void dock(D center,int type){
        D at=eye-center;
        double diameter=type?126.:68.;
        double footprint=at.length()/zoom;
        double ratio=std::clamp(2.-footprint/(type?diameter*.39:diameter*.071),0.,1.);
        if(ratio<=0)return;
        D low=type?D{0,-51.,0}:D{0,-19.5,0};
        D high=type?D{0,66.,0}:D{0,17.,0};
        if(type==2){low.y=-66.;high.y=51.;}
        int x0,x1,y0,y1;
        if(!bounds(low-at,high-at,48.,x0,y0,x1,y1))return;
        docks.push_back({at,x0,y0,x1,y1,type,float(ratio*ratio*(3.-2.*ratio)*(type?1.:lugWeight))});
        for(int j=y0;j<=y1;++j)for(int k=x0;k<=x1;++k)
            used[j][k>>5]|=uint64_t(3)<<((2*k)&63);
    }
    // Long members are attached to the displaced nodes. A split in a
    // support does not change the texture coordinate of a duct or a joint.
    void supports(const spindle::Segment& sample,bool bare=false){
        for(int i=1;i<=spindle::count;i++){
            // Both tracks terminate before the translating crosshead.
            const D a=!bare&&i==1?axis(116.):point[i-1];
            const D b=!bare&&i==spindle::count?axis(spindle::span-116.):point[i];
            const double closest=std::min(b.y,std::max(a.y,eye.y));
            const D delta=axis(closest)-eye;
            double range=delta.length();
            int x0,x1,y0,y1;
            if(range>6300.&&!bounds(a-eye,b-eye,24,x0,y0,x1,y1))continue;
            const double area=sample.a->f.p[i].area+sample.u*(sample.b->f.p[i].area-sample.a->f.p[i].area);
            const double taper=std::sqrt(area/(8*spindle::pi));
            Ribbon rails[32];
            int n=0;
            auto rail=[&](double x,double z,double r,int type){
                rails[n++]={{x,0,z},r,type};
            };
            const bool atmosphere=b.y<218000.||a.y>spindle::span-48000.;
            for(double s:{-1.,1.}){
                const double x=9.4*s;
                // A sealed car rides through an open guide. Wind shoes
                // sit behind the load paths, leaving the viewing bays clear.
                rail(x,0,1.08,Spine);
                rail(x+5.33*s,0,.51,Line);
                rail(x-5.33*s,0,.44,Frame);
                for(double l:{-1.,1.}){
                    rail(x,l*5.41,.295,Line);
                    if(atmosphere){
                        rail(x,l*6.28,.85,Shield);
                        rail(x+6.17*s,l*.47,.61,Ceramic);
                    }
                    rail(x+4.02*s,l*4.02,taper,Strand);
                    rail(x-4.02*s,l*4.02,taper,Strand);
                }
            }
            rail(-.91,0,.47,Copper);
            rail(.91,0,.47,Copper);
            // Use one physical bundle at every distance. The optical
            // transition is tied to projected width, not a loaded node.
            auto span=[&](D p,D q){
                if(q.y<=p.y+.00001)return;
                D ab=q-p;
                double f=std::clamp((eye-p).dot(ab)/ab.dot(ab),0.,1.);
                double away=(p+ab*f-eye).length();
                double t=std::clamp((away/zoom-1.6)/3.2,0.,1.);
                double w=t*t*(3.-2.*t);
                if(w>0&&!film.resolve(*this,p-eye,q-eye,rails,n,w))w=0.;
                if(w<1.)for(int j=0;j<n;++j){
                    const auto& m=rails[j];
                    add(p+m.shift,q+m.shift,m.r,m.style,p.y,1.-w);
                }
            };
            const double e=zoom*5.;
            if(a.y<eye.y+e&&b.y>eye.y-e){
                const D first=axis(std::clamp(eye.y-e,a.y,b.y));
                const D last=axis(std::clamp(eye.y+e,a.y,b.y));
                span(a,first);span(first,last);span(last,b);
            }else span(a,b);
        }
    }
    // Both guides and the outer wind shoes seat on a hollow end collar.
    // The translating carriage passes below it at each end of the run.
    void anchor(bool lunar){
        const double turn=lunar?-1.:1.;
        const D at=axis(lunar?spindle::span-118.:118.);
        auto pos=[&](double x,double y,double z){return at+D{x,y*turn,z};};
        for(double sign:{-1.,1.}){
            double x=sign*9.4;
            add(pos(x,-2.71,0),pos(x,1.04,0),6.79,Flange,0.,1.,4.71);
            add(pos(x,-2.81,0),pos(x,-2.27,0),6.94,Copper,0.,1.,4.72);
            add(pos(x,.65,0),pos(x,1.46,0),6.19,Ceramic,0.,1.,4.72);
            add(pos(x,-.86,0),pos(x,-.61,0),6.93,Beacon,0.,1.,6.72);
            // The central pickup ends in a free nose inside the 1.174 m
            // trunk. Send the fixed tie and power supply around the
            // annulus so the two decks can pass through its centre.
            add(pos(x,-3.28,0),pos(x,-1.92,0),1.093,Frame);
            add(pos(x,-3.58,0),pos(x,-3.26,0),.871,Copper);
            add(pos(x,-3.86,0),pos(x,-3.56,0),.469,Ceramic);
            const double foot=x-5.67*sign;
            add(pos(foot,-3.,0),pos(.91*sign,-3.,0),.68,Frame);
            for(double z:{-1.,1.}){
                add(pos(foot,-3.,0),pos(foot,-1.19,6.12*z),.462,Frame);
                add(pos(foot,-3.51,0),pos(foot,-1.66,6.12*z),.157,Copper);
                add(pos(x,-3.,5.42*z),pos(x,-3.,6.51*z),.52,Frame);
            }
            add(pos(.91*sign,-3.67,0),pos(.91*sign,1.07,0),.76,Copper);
            add(pos(-15.,-.45,6.12*sign),pos(15.,-.45,6.12*sign),.62,Frame);
        }
    }
    template<class Emit> static void clamp(int k,D a,D brace,D top,double range,double weight,Emit emit){
        const bool gate=k%16==0;
        auto fade=[&](double limit){
            double u=std::clamp((limit-range)*3./limit,0.,1.);
            return u*u*(3.-2.*u);
        };
        auto run=[&](D delta,D stop,double r,int type,double gain=1.){
            emit(a+delta,a+stop,r,type,weight*gain,0.);
        };
        auto stack=[&](double x,double z,double y,double length,double r,int type,double gain=1.){
            // Large collars around either track leave the travel
            // envelope open. Outboard service pods remain solid.
            double gap=std::abs(x)==9.4&&z==0&&r>5?4.71:0.;
            emit(a+D{x,y,z},a+D{x,y+length,z},r,type,weight*gain,gap);
        };
        for(double z:{-5.82,5.82}){
            run({-15.,0,z},{15.,0,z},.37,Frame);
            if(range<10.)run({-15.,-.94,z},{15.,-.94,z},.106,Copper,fade(10.));
            for(double s:{-1.,1.}){
                run({0.,0,z},brace+D{4.07*s,0,0},.23,Frame);
                if(range<6.)run({0.,-.94,z},{14.7*s,0,z},.075,Line,fade(6.));
            }
        }
        for(double sign:{-1.,1.}){
            const double x=9.4*sign;
            stack(x,0,-1.23,2.1,5.83,Flange);
            stack(x,0,-.8,.24,5.98,k%4==0?Beacon:Copper);
            stack(x,0,.8,.42,5.71,Ceramic);
            if(range<11.){
                run({x,0,5.8},{x,8,5.4},.27,Copper,fade(11.));
                run({x,0,-5.8},{x,8,-5.4},.27,Copper,fade(11.));
                for(double dx:{3.6,-3.6})for(double dz:{-4.4,4.4})
                    stack(x+dx,dz,-2.16,4.36,.41,Frame,fade(11.));
            }
            if(!gate)continue;
            // Shielded service galleries are spaced in material length.
            stack(x,0,-10,8.7,6.7,Ceramic);
            stack(x,0,-11,1.9,6.92,Flange);
            stack(x,0,-5,.56,6.96,Copper);
            run({x+5.25*sign,-7.,0},{sign*26,-7.,0},2.4,Frame);
            stack(24*sign,0,-19,26,4.3,Ceramic);
            stack(24*sign,0,-13,4,4.55,Copper);
            stack(24*sign,0,-8,2,4.51,Flange);
            stack(24*sign,0,7,9,2.9,Frame);
            stack(24*sign,0,16,10,.5,Frame);
            stack(24*sign,0,26,1.2,.72,Beacon);
            for(double side:{-1.,1.}){
                D socket=top+D{x+4.02*sign,0,side*4.02};
                run(socket-D{0,.97,0},socket+D{0,.98,0},.71,Flange);
                run(socket+D{0,.51,0},socket+D{0,.72,0},.745,Copper);
                run({x+4.02*sign,-7.,side*4.02},{24*sign,-16.,side*3.62},.45,Flange);
                run(socket,{24*sign,-2.,side*3.62},.52,Frame);
                run({24*sign,-7.,0},{24*sign,-7.,side*18},1.6,Frame);
                stack(24*sign,side*16,-12,16,3.8,Flange);
                stack(24*sign,side*16,1.5,2,4.1,Ceramic);
            }
        }
    }
    // A distant band contains no secondary casters. Prepare its original
    // subpixel shapes with the same bands, indices, endpoints and weights
    // as the close representation. The ray test uses the same tile bounds.
    void clamps(int k,std::vector<Truss::Part>& pieces)const{
        const double h=k*192.+32.;
        const D a=axis(h),brace=axis(h+6.6)-a,top=k%16==0?axis(h+12.)-a:D{};
        const double range=(a-eye).length()/zoom;
        const double weight=std::clamp((40.-range)*.15,0.,1.)*lugWeight;
        clamp(k,a,brace,top,range,weight,[&](D p,D q,double rad,int type,double w,double bore){
            segment(p,q,rad,type,0.,w,bore,[&](Tube tube,D,D,bool,bool draws,int x0,int y0,int x1,int y1){
                if(draws)pieces.emplace_back(tube,x0,y0,x1,y1);
            });
        });
    }
    void hoops(){
        if(lugWeight<=0.)return;
        const double pitch=192.;
        // The cutoffs are established by the diameter of the smallest
        // unresolved component, and use the same physical station index.
        const double start=std::max(0.,eye.y-zoom*41.);
        const double end=std::min(spindle::span,eye.y+zoom*41.);
        int low=std::max(0,int(std::floor(start/pitch)));
        int high=int(std::floor(end/pitch));
        int next=low,node=1;
        const bool longView=high-low>=1024;
        if(longView&&std::abs(forward.y)>.94&&std::max(cam.w,cam.h)<.2*zoom)
            truss.reserve(high-low);
        for(int k=low;k<=high;k++){
            const double h=k*pitch+32;
            // Each pair of adjacent solver knots defines a straight
            // segment. The full station footprint fits in a 72 m projected
            // expansion, including both 48 m exchange coverage tests.
            // Keep every nearby emitter, shadower and secondary shape.
            if(longView&&k>=next){
                while(node<spindle::count&&point[node].y<h)++node;
                int last=std::min(high,int(std::floor((point[node].y-32.)/pitch)));
                next=std::max(k,last)+1;
                double endHeight=last*pitch+32.;
                if(last>=k&&(h>eye.y+6400.||eye.y>endHeight+6400.)){
                    int x0,x1,y0,y1;
                    if(!bounds(axis(h)-eye,axis(endHeight)-eye,72.,x0,y0,x1,y1)){
                        k=last;continue;
                    }
                }
            }
            if(h>=spindle::span-116.)break;
            if(h<116.)continue;
            const D a=axis(h);
            const double range=(a-eye).length()/zoom;
            if(range>40.)continue;
            const bool gate=k%16==0;
            if(gate)dock(a,0);
            const double weight=std::clamp((40.-range)*.15,0.,1.)*lugWeight;
            int x0,x1,y0,y1;
            if(range*zoom>6300.&&!bounds(a-eye,a-eye,gate?45.:23.,x0,y0,x1,y1))continue;
            // End each tie on the displaced guide, including over a
            // knot. A free end inside the 4.71 m bore would catch a car.
            const D brace=axis(h+6.6)-a;
            const D top=gate?axis(h+12.)-a:D{};
            if(truss.bands&&std::abs(h-eye.y)>6500.){
                // Bound all drawing tiles including brace displacement
                // and tube radii in camera coordinates. Exact projection
                // and taper still run per part when preparing this band.
                const D p=a-eye;
                const double r=42.+std::max(brace.length(),top.length());
                if(bounds(p,p,r,x0,y0,x1,y1))
                    truss.mark(k,p,brace,top,x0,y0,x1,y1);
                continue;
            }
            clamp(k,a,brace,top,range,weight,[&](D p,D q,double rad,int type,double w,double bore){
                add(p,q,rad,type,0.,w,bore);
            });
        }
    }
    // Close pilot offsets are carried in metres after conversion from
    // the packed camera. The two decks have sixteen exact window poses.
    // Recognise them before preparing either space or street traffic.
    static bool rider(D p){
        if(std::min(std::abs(p.y),std::abs(p.y+Gallery::pitch))>.025)return false;
        if(std::abs(p.x*p.x+p.z*p.z-3.1*3.1)>.16)return false;
        const double a=(std::floor(std::atan2(p.z,p.x)*(4./spindle::pi))+.5)*spindle::pi*.25;
        double dx=p.x-3.10*std::cos(a),dz=p.z-3.10*std::sin(a);
        return dx*dx+dz*dz<.025*.025;
    }
    void cabins(){
        unsigned manifest=0;
        auto attach=[&](int site,float x){
            auto& trip=*rooms.back().trip;
            trip.station=&Exchange::get(site).tree;
            trip.side=site==2?-1.f:1.f;
            trip.shift=x;
            for(auto& d:docks)if(d.type==site)d.people[trip.landing?1:0]=&trip;
        };
        for(int i=0;i<spindle::shuttles;i++){
            auto cart=spindle::schedule(i,clock);
            const double s=std::clamp(cart.s,55.,spindle::span-55.);
            const D base=axis(s);
            D car=base+D{track(i,clock),0,0};
            // Keep the cut through the observation decks at all scales.
            // Below six projected pixels, integrate the pressure shell
            // over the covered sample instead of tracing each armrest.
            const double range=(car-eye).length();
            const double pixel=range/zoom;
            const double s0=std::clamp((6.4-pixel)/5.1,0.,1.);
            const float detail=float(s0*s0*(3-2*s0));
            std::vector<Gallery::Rider> riders;
            const Gallery::Release lock(i,clock);
            const bool stopped=lock.plate>0;
            double envelope=stopped?5.67:4.51;
            if(range<67012.)for(int j=0;j<cam.count;++j){
                const Ship& other=cam.ships[j];
                if(!(other.id&colonies::portRelative)||(manifest&(1u<<j)))continue;
                // The first free step still receives the open gate's
                // light. Never bind a flying pilot to an old seat.
                const bool free=(other.id&colonies::walkCycle)&&other.up.x>=4.f&&other.up.x<=5.f;
                const bool apron=free&&stopped&&detail>0;
                if((other.id&colonies::walkCycle)&&other.up.x>=2.f&&other.up.x<=9.f&&!apron)continue;
                D p=(eye-car)+basis(vec(other.pos))*1.e6;
                bool landed=apron||(stopped&&(other.id&colonies::walkCycle)&&-other.up.x>65548.f&&-other.up.x<65549.f);
                bool walking=landed||((other.id&colonies::walkCycle)&&-other.up.x>=65536.f+i&&-other.up.x<65537.f+i);
                if(walking){
                    const double r=p.x*p.x+p.z*p.z;
                    if(apron&&(r<4.67*4.67||std::abs(p.z)<4.03))continue;
                    if(r<6.97||r>(landed?61.:27.64)||
                       std::min(std::abs(p.y),std::abs(p.y+Gallery::pitch))>(apron?1.81:.095))continue;
                    envelope=std::max(envelope,std::sqrt(r)+.76);
                }else if(!rider(p))continue;
                manifest|=1u<<j;
                D f=basis(vec(other.forward));
                if(f.x*f.x+f.z*f.z<1.e-7)f=p;
                double floor=apron?p.y:(p.y< -2.?-Gallery::pitch:0.);
                double face=walking&&other.up.y>.02?other.up.z:std::atan2(f.x,f.z);
                const double support=landed?lock.support(p.x,p.z):Gallery::carpet;
                riders.push_back({unsigned(other.id)&65535u,{p.x,floor-support,p.z},face,
                    walking?other.up.y:0,apron?other.up.x-4.f:walking?colonies::passengerPhase(other,65536u+(landed?12:i)):0});
            }
            // A close pass through the annular aisle draws the elbows
            // in on both pilots. Include the observing passenger in the
            // same local arrangement from every occupied window.
            if(!riders.empty()){
                const D p=eye-car;
                const double r2=p.x*p.x+p.z*p.z;
                const bool onFloor=std::min(std::abs(p.y),std::abs(p.y+Gallery::pitch))<.095&&
                                   r2>6.97&&r2<11.;
                const colonies::Pt observer{p.x,p.y-Gallery::carpet,p.z};
                for(auto& rider:riders){
                    double gap=onFloor?(rider.feet-observer).size():2.;
                    for(auto& q:riders)if(&q!=&rider)gap=std::min(gap,(rider.feet-q.feet).size());
                    rider.sharing=float(metropolis::ease01((1.21-gap)/.56));
                }
            }
            if(detail>0){
                int x0,y0,x1,y1;
                if(bounds(car-eye+D{0,Gallery::low,0},car-eye+D{0,Gallery::high,0},envelope,x0,y0,x1,y1)){
                    rooms.push_back({eye-car,x0,y0,x1,y1,std::make_shared<Gallery::Journey>(i,clock,riders),detail});
                    if(rooms.back().inside())occupied=int(rooms.size())-1;
                    if(stopped)attach(s<spindle::span*.5?1:2,float(car.x-base.x));
                    for(int j=y0;j<=y1;j++)for(int k=x0;k<=x1;k++)
                        used[j][k>>5]|=uint64_t(3)<<((2*k)&63);
                }
            }else add(car+D{0,Gallery::low,0},car+D{0,Gallery::high,0},Gallery::radius,Cab);
            auto tube=[&](double begin,double length,double r,int style,double x=0.,double z=0.){
                D from=car+D{x,begin,z};
                D end=from+D{0,length,0};
                if(x==0&&z==0){
                    const double a=Gallery::low,b=Gallery::high;
                    if(begin<a)add(from,from+D{0,std::min(length,a-begin),0},r,style);
                    if(begin+length>b)add(end-D{0,std::min(length,begin+length-b),0},end,r,style,std::max(0.,b-begin));
                }else add(from,end,r,style);
            };
            tube(-49,98,2.93,Frame);
            tube(-48,12,3.7,Flange);
            for(int j=0;j<5;j++){
                double t=-36.+j*14.;
                tube(t,13.,4.18,j==0?Copper:Cab);
                tube(t+12.6,.8,4.27,Flange);
                tube(t+.41,.22,4.24,Beacon);
            }
            tube(34,7,3.94,Ceramic);
            tube(41,5,3.68,Ceramic);
            tube(46,4,3.24,Frame);
            for(double l:{-1.,1.}){
                tube(-46,90,.38,Flange,l*4.);
                tube(-43,85,.22,Copper,0,l*4.18);
                tube(-49,1,.43,Beacon,l*3.35);
            }
        }
        // Keep one group per fixed landing once the plate has retracted.
        // People on the same apron still cast shadows on each other.
        for(int site:{1,2}){
          const auto berth=axis(site==1?55.:spindle::span-55.);
          std::vector<Gallery::Rider> visitors;
          int l=nx,b=ny,r=-1,t=-1;
          for(int j=0;j<cam.count;++j){
            const auto& guest=cam.ships[j];
            if((manifest&(1u<<j))||!(guest.id&colonies::portRelative)||!(guest.id&colonies::walkCycle))continue;
            const bool free=guest.up.x>=4.f&&guest.up.x<=5.f;
            if(!free&&(guest.up.x> -65548.f||guest.up.x<= -65549.f))continue;
            auto global=eye+basis(vec(guest.pos))*1.e6;
            auto p=global-berth;
            if(free&&std::abs(p.z)<4.03)continue;
            if(std::abs(p.x)>(free?15.7:14.7)||std::abs(p.z)>(free?6.9:5.9)||
               std::min(std::abs(p.y),std::abs(p.y+Gallery::pitch))>(free?1.81:.095))continue;
            manifest|=1u<<j;
            auto f=basis(vec(guest.forward));
            const double level=free?p.y:(p.y< -2.?-Gallery::pitch:0.);
            const double yaw=guest.up.y>.02?guest.up.z:std::atan2(f.x,f.z);
            visitors.push_back({unsigned(guest.id)&65535u,
                {p.x,level-Gallery::shoe,p.z},yaw,guest.up.y,free?guest.up.x-4.f:colonies::passengerPhase(guest,65548u)});
            int x0,y0,x1,y1;
            if(!bounds(global-eye+D{0,-1.62,0},global-eye+D{0,.57,0},.76,x0,y0,x1,y1))continue;
            l=std::min(l,x0);b=std::min(b,y0);r=std::max(r,x1);t=std::max(t,y1);
          }
          if(r>=l){
            rooms.push_back({eye-berth,l,b,r,t,std::make_shared<Gallery::Journey>(0,clock,visitors,true),1.f});
            attach(site,0);
            for(int y=b;y<=t;y++)for(int x=l;x<=r;x++)
                used[y][x>>5]|=uint64_t(3)<<((2*x)&63);
          }
        }
        if(manifest){
            // Keep non-riders and the original motion/time payload.
            // A full camera has no spare slot, so clear the newly freed
            // last entry before any consumer tests for an optional tag.
            offboard=std::make_unique<Camera>(cam);
            offboard->count=0;
            for(int i=0;i<cam.count;++i)if(!(manifest&(1u<<i)))
                offboard->ships[offboard->count++]=cam.ships[i];
            if(cam.count==16)offboard->ships[15]={};
        }
    }
    IN_LIFT View(const Camera& c,D origin,spindle::Segment snapshot)
#ifdef PART_LIFT
    :
        eye(origin),right(basis(vec(c.right))),up(basis(vec(c.up))),forward(basis(vec(c.forward))),
        cam(c),nx((c.w+cw-1)/cw),ny((c.h+ch-1)/ch),
        zoom(.5*c.h/c.tanHalf),clock(snapshot.time()),table(nx*ny),used(ny),film(nx*ny){
        for(int i=0;i<=spindle::count;i++)point[i]=snapshot.at(i);
        // Keep the live bent cable all the way to both surveyed anchors.
        // No cars, crossheads, trusses, stations or riders survive this branch.
        if(::peri::retirement::active().mask&64u){
            supports(snapshot,true);
            spatial.build();
            return;
        }
        for(int i=0;i<spindle::shuttles;i++){
            auto car=spindle::schedule(i,clock);
            D p=eye-(axis(std::clamp(car.s,55.,spindle::span-55.))+D{track(i,clock),0,0});
            if(p.x*p.x+p.z*p.z>12.97||p.y< -5.7||p.y>1.8)continue;
            seated=p;
            direction=track(i,clock)>0?1:-1;
            swept=std::abs(car.v)*(spindle::si/120.);
            double u=std::clamp((swept-2.)/23.,0.,1.);
            lugWeight=1.-u*u*(3.-2.*u);
            break;
        }
        tubes.reserve(2048);
        supports(snapshot);
        anchor(false);
        anchor(true);
        dock(axis(55.),1);
        dock(axis(spindle::span-55.),2);
        hoops();
        cabins();
        truss.chart(docks,nx,ny,used);
        if(occupied>=0){
            auto f=[](D p){return Vec{float(p.x),float(p.y),float(p.z)};};
            const auto& room=rooms[occupied];
            room.trip->indexed=true;
            lens.build(cam.w,cam.h,zoom,f(room.eye),f(right),f(up),f(forward),
                       {&room.trip->cabin.tree,&room.trip->passengers});
        }
        cabinClear=isolated();
        spatial.build();
    }
#else
    ;
#endif
    void cover(uint64_t* out,int y)const{
        for(int i=0;i<4;i++)out[i]|=used[y/ch][i];
    }
    bool matches(const Camera& c,D at,double stamp)const{
        const auto eq=[](Vec a,Vec b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
        // Film stores the illuminated radiance of unresolved strands.
        const auto left=::ephemeris::solarFrame(cam),right=::ephemeris::solarFrame(c);
        return left.offset==right.offset&&left.rate==right.rate&&
           clock==stamp&&cam.count==c.count&&cam.preciseTime()==c.preciseTime()&&
           (!c.count||(cam.nearBody==c.nearBody&&eq(cam.pos,c.pos)&&
             std::memcmp(cam.ships,c.ships,sizeof(cam.ships))==0))&&
           cam.w==c.w&&cam.h==c.h&&cam.tanHalf==c.tanHalf&&eye.x==at.x&&eye.y==at.y&&eye.z==at.z
           &&eq(c.forward,cam.forward)&&eq(c.right,cam.right)&&eq(c.up,cam.up);
    }
    IN_LIFT static std::shared_ptr<const View> get(const Camera& c)
#ifdef PART_LIFT
    {
        if(!spindle::history.samples||!lift::projects(c))return {};
        const auto s=spindle::sample(c.preciseTime());
        if(!s)return {};
        const D eye=observer(c);
        const double dy=std::max({-eye.y,eye.y-spindle::span,0.});
        const double d2=eye.x*eye.x+eye.z*eye.z+dy*dy;
        if(!std::isfinite(d2))return {};
        const auto f=basis(vec(c.forward));
        // Loaded knots can bow far outside the chord through the
        // terminals. The archive bounds each displacement by 200 km.
        if(-eye.dot(f)+std::max(0.,spindle::span*f.y)<-600000.)return {};
        static thread_local std::weak_ptr<View> recent;
        if(auto v=recent.lock();v&&v->matches(c,eye,s.time()))return v->empty()?nullptr:v;
        static std::array<std::shared_ptr<View>,4> views;
        static std::mutex guard;
        static unsigned head=0;
        std::shared_ptr<View> v;
        {
            std::lock_guard<std::mutex> hold(guard);
            for(const auto& candidate:views)if(candidate&&candidate->matches(c,eye,s.time())){v=candidate;break;}
            if(!v){v=std::make_shared<View>(c,eye,s);views[head++%views.size()]=v;}
        }
        recent=v;
        return v->empty()?nullptr:v;
    }
#else
    ;
#endif
    bool empty()const{return !offboard&&!truss.count&&tubes.empty()&&!film.active&&rooms.empty()&&docks.empty();}
    inline void wires(int x,int y,V dir,F width,V& color,F& depth)const{
        int tile=(y/ch)*nx+x/cw;
        film.draw(tile,x,y,color,depth);
        const auto& group=table[tile];
        if(group.empty()&&!truss.covered(tile))return;
        V d=frame(dir);
        Contact best(depth);
        for(unsigned id:group)trace(tubes[id],d,width,best);
        if(truss.covered(tile))truss.scan(tile,x/cw,y/ch,d,width,best,
            [&](int k,std::vector<Truss::Part>& parts){clamps(k,parts);});
        finish(d,best,color,depth);
    }
    inline void finish(V d,Contact& best,V& color,F& depth)const{
        if(!any(best.opacity>0))return;
        F height=float(eye.y)+d.y*best.t;
        V k=frame(key()),b=frame(sunlight());
        F shadowWeight=smooth(5200.f,3400.f,best.t);
        F seeA=visibility(k,height),seeB=visibility(b,height);
        V echo(0);
        F reflected(0);
        if(any((shadowWeight>0)&(best.opacity>0))){
            const V p=d*best.t+best.normal*.024f;
            seeA=spatial.shadowed(tubes,p,best.normal,height,k,.011f,shadowWeight);
            seeB=spatial.shadowed(tubes,p,best.normal,height,b,.0058f,shadowWeight);
            F gloss=shadowWeight*smooth(3600,2400,best.t);
            if(any(gloss>0)){
                V ray=d-best.normal*(2*dot(d,best.normal));
                Contact indirect(F(.00026f));
                spatial.cast<false>(tubes,p,ray,F(.063f),indirect,gloss);
                reflected=indirect.opacity*gloss;
                if(any(reflected>0)){
                    F y=height+ray.y*indirect.t;
                    V q=p+ray*indirect.t+indirect.normal*.024f;
                    F aLight=spatial.shadowed(tubes,q,indirect.normal,y,k,.011f,gloss);
                    F bLight=spatial.shadowed(tubes,q,indirect.normal,y,b,.0058f,gloss);
                    V bounce=shade(indirect,ray,y,aLight,bLight);
                    echo=bounce*bounce;
                }
            }
        }
        if(swept>0)best.range=hi(best.range,float(swept));
        V signal=shade(best,d,height,seeA,seeB,echo,reflected);
        V energy=mix(color*color,signal*signal,best.opacity);
        color=sel(best.opacity>0,V(sqrtF(energy.x),sqrtF(energy.y),sqrtF(energy.z)),color);
        depth=sel(best.opacity>.50f,best.t*1.e-6f,depth);
    }
    // The highest-speed climb passes several clamps during one shutter.
    // Integrate the repeated annuli over *relative* displacement. Retain
    // the exact projected gap, end elevations and period, even at oblique
    // angles. The virtual detector never blurs the occupied deck itself.
    inline void sweptClamps(V d,F width,V& color,F& depth)const{
        if(lugWeight>=1.)return;
        V eyeLocal=packet(seated);
        F den=hi(.000001f,sq(d.x)+sq(d.z));
        F ax=eyeLocal.x*d.x+eyeLocal.z*d.z;
        F off=sq(eyeLocal.x)+sq(eyeLocal.z);
        auto travel=[&](float radius){return (sqrtF(sq(ax)+den*(radius*radius-off))-ax)/den;};
        F t=travel(4.71f);
        auto open=(t<depth*1.e6f)&(t<20.f);
        if(!any(open))return;
        const F phase=float(std::remainder(eye.y-32.,3072.));
        auto cover=[&](F a,F b,F from,F to,float period){
            F size=lo(period,to-from+absF(b-a));
            F u=phase+hi(a,b)-from;
            auto primitive=[&](F v){
                F k=floorF(v*(1.f/period));
                return k*size+lo(size,v-k*period);
            };
            const float dx=.5f*float(swept);
            return sat((primitive(u+dx)-primitive(u-dx))/float(swept));
        };
        F a=t*d.y,b=travel(5.83f)*d.y,c=travel(6.7f)*d.y;
        F clamp=cover(a,b,-1.23f,1.22f,192.f);
        // At an incline the line of sight can cover both rings of
        // a single guide. Subtract the foreground silhouette once.
        F nearLo=-1.23f-hi(a,b),nearHi=1.22f-lo(a,b);
        F gateLo=-11.f-hi(a,c),gateHi=hi(nearHi,-1.23f-lo(a,c));
        F gate=hi(0.f,cover(0,0,gateLo,gateHi,3072.f)-cover(0,0,nearLo,nearHi,3072.f));
        F light=cover(a,b,-.8f,-.56f,768.f);
        // A fast climb exposes a succession of distinct radial levels
        // on the outboard service tower. Project each along the actual
        // shutter interval. A single flat 32 m stripe here would draw a
        // vertical seam across the planet at the tower's silhouette.
        F drum=0;
        V tower(0);
        V p=eyeLocal+V(-14.6f*direction,0,0);
        F base=-(p.x*d.x+p.z*d.z)/den;
        F impact=sqrtF(sq(p.x+base*d.x)+sq(p.z+base*d.z));
        F pixel=hi(.00001f,width*base);
        auto facing=(base>0)&(base<depth*1.e6f)&(impact<4.88f+.5f*pixel)&open;
        F middle=base*d.y;
        F centre=phase+middle;
        F axial=absF(d.y)*sqrtF(1.f/den);
        F margin=27.2f+4.88f*axial;
        F sweepDistance=absF(centre-3072.f*floorF(centre*(1.f/3072.f)+.5f));
        facing=facing&(sweepDistance<margin+float(.5*swept));
        if(any(facing)){
            const bool outer=any(facing&((middle+margin>192.f-nearHi)|(middle-margin< -192.f-nearLo)));
            auto visible=[&](F low,F high){
                auto blocked=[&](F enter,F leave){
                    F start=hi(low,middle+enter);
                    F stop=lo(high,middle+leave);
                    return cover(middle,middle,start,hi(start,stop),3072.f);
                };
                F shadow=blocked(gateLo,gateHi);
                if(outer)shadow=shadow+blocked(nearLo-192.f,nearHi-192.f)+blocked(nearLo+192.f,nearHi+192.f);
                return hi(0.f,cover(middle,middle,low,high,3072.f)-shadow);
            };
            auto edge=[&](float radius){
                return mask(sat(.5f+(radius-impact)/pixel),facing);
            };
            auto half=[&](float radius){
                return sqrtF(hi(0.f,radius*radius-impact*impact)/den);
            };
            // Project the stepped silhouette along the velocity. A
            // wider collar can extend past its support under a steep
            // viewing angle. Count overlapping parts of that outline
            // once, assigning the foremost tiers first.
            F tilt=absF(d.y),main=tilt*half(4.3f);
            F bezel=tilt*half(4.88f),rim=tilt*half(4.55f);
            F band=tilt*half(4.51f);
            F top=6.57f+bezel,bottom=5.55f-bezel;
            F lip=visible(bottom,top);
            F line=lo(bottom,2.02f-rim);
            F glass=visible(line,bottom);
            F collar=lo(line,-13.f-rim);
            F copper=visible(collar,lo(line,-9.f+rim));
            F from=lo(line,hi(-9.f+rim,-8.f-band));
            F flange=visible(from,hi(from,lo(line,-6.f+band)));
            F skyline=hi(7.f+main,top);
            F body=visible(lo(collar,-19.f-main),skyline);
            F ivory=hi(0.f,body-lip-glass-copper-flange)*edge(4.3f)+lip*edge(4.88f);
            F pole=hi(skyline,16.f+tilt*half(2.9f));
            F mast=visible(skyline,pole)*edge(2.9f);
            F cap=tilt*half(.72f),start=hi(pole,26.f-cap);
            F antenna=visible(pole,start)*edge(.5f);
            F tip=visible(start,hi(start,27.2f+cap))*edge(.72f);
            glass=glass*edge(4.55f);
            copper=copper*edge(4.55f);
            flange=flange*edge(4.51f);
            F steel=mast+antenna;
            drum=ivory+glass+copper+flange+steel+tip;
            if(any(drum>0)){
                // Solving the front normal before illumination keeps
                // the dark side of the mast in planetary shadow. Average
                // the surfaces in linear light over the exposed length.
                F front=base-half(4.3f);
                V n=unitOrZero(V(p.x+front*d.x,0,p.z+front*d.z));
                V area=V(.48f,.47f,.424f)*ivory+V(.049f,.073f,.096f)*glass+
                       V(.51f,.126f,.042f)*copper+V(.185f,.232f,.25f)*flange+
                       V(.115f,.135f,.16f)*steel;
                V mainLight=frame(key()),other=frame(sunlight());
                F h=float(eye.y);
                F sky=visibility(mainLight,h)*sat(dot(n,mainLight));
                F red=visibility(other,h)*sat(dot(n,other));
                V light=V(.023f,.041f,.067f)+V(.766f,.723f,.646f)*sky+V(.114f,.074f,.045f)*red;
                tower=area*light+V(.19f,.8f,1.15f)*tip+V(.039f,.028f,.017f)*glass;
            }
        }
        F weight=mask(float(1.-lugWeight),open);
        F alpha=weight*sat(clamp+gate+drum);
        V signal=V(.018f,.024f,.029f)*clamp+V(.041f,.047f,.051f)*gate+
                 V(.15f,.407f,.604f)*light+tower;
        color=sel(alpha>0,sqrt3(color*color*(1-alpha)+signal*weight),color);
    }
    inline void exterior(int x,int y,V dir,F width,V& color,F& depth)const{
        wires(x,y,dir,width,color,depth);
        if(lugWeight<1.)sweptClamps(frame(dir),width,color,depth);
        auto station=[&](const Dock& site){
            if(!site.type&&!any(depth*1.e6f>float(std::abs(site.eye.y)-128.)))return;
            V k=frame(key()),a=frame(sunlight());
            F height=float(eye.y-site.eye.y);
            float s=site.type==2?-1.f:1.f;
            V sign(1,s,s);
            Exchange::get(site.type).draw(packet(site.eye)*sign,frame(dir)*sign,k*sign,a*sign,
                visibility(k,height),visibility(a,height),width,site.weight,color,depth,site.people);
        };
        if(!truss.rooms.empty()){
            for(unsigned id:truss.rooms[(y/ch)*nx+x/cw])station(docks[id]);
        }else for(const auto& site:docks){
            if(x/cw<site.x0||x/cw>site.x1||y/ch<site.y0||y/ch>site.y1)continue;
            station(site);
        }
    }
    // The short-ray path below is intentionally stricter than occupancy.
    // Keep the live decks during boarding, free flight near the working
    // line, and when other pilots prevent the closed-cabin optimization.
    static bool livePassage(const Camera& c,const View* view){
        if(::peri::retirement::active().mask&64u)return false;
        if(view&&view->occupied>=0)return true;
        if(!spindle::history.samples)return false;
        const D p=observer(c);
        // Keep a clear corridor through the replacement's central bundle
        // (2.9 km at the root), including its outer guideways. The working
        // line can bow separately and carries the moving service platforms.
        if(p.y< -4096.||p.y>spindle::span+4096.)return false;
        if(p.x*p.x+p.z*p.z<=4096.*4096.)return true;
        if(!view)return false;
        const D delta=p-view->axis(std::clamp(p.y,0.,spindle::span));
        return delta.dot(delta)<=512.*512.;
    }
    bool aboard()const{return cabinClear;}
    bool isolated()const{
        if(occupied<0)return false;
        // A pressure shell terminates all closed rays within 16 m.
        // Reserve 128 m around all local bodies. Keep the full
        // ordering around every local vessel and unattached walker.
        // Relative offsets use the same metre conversion as Exposure.
        const auto& others=offboard?*offboard:cam;
        if(others.nearBody==-2&&others.count)return false;
        for(int i=0;i<others.count;++i){
            const auto& guest=others.ships[i];
            D delta=vec(guest.pos);
            if(!(guest.id&colonies::portRelative))delta=delta-vec(others.pos);
            if(!(delta.dot(delta)>128.e-6*128.e-6))return false;
        }
        return true;
    }
    bool inVacuum()const{return eye.y>256000.&&eye.y<spindle::span-64000.;}
    // The test stores the same analytic first contact used by the
    // regular path. The whole segment lies inside the car, including at a
    // stop in its reserved berth. No ray can terminate behind the pane.
    void first(int x,int y,Gallery::Hit& hit,V eyeLocal,V d)const{
        if(lens.accepts(x,y))lens.primary(x,y,hit,d);
        else rooms[occupied].trip->cabin.first(*rooms[occupied].trip,hit,eyeLocal,d);
    }
    IN_LIFT bool enclosed(V dir,F width,V& color,Gallery::Hit& hit,int x=-1,int y=-1)const
#ifdef PART_LIFT
    {
        if(occupied<0)return false;
        const auto& room=rooms[occupied];
        const auto& gallery=room.trip->cabin;
        V d=frame(dir),eyeLocal=packet(room.eye);
        hit=Gallery::Hit(F(16));
        first(x,y,hit,eyeLocal,d);
        if(!all(hit.skin>0))return false;
        V p=eyeLocal+d*hit.t;
        if(!all((sq(p.x)+sq(p.z))<float(Gallery::radius*Gallery::radius-.0001)))return false;
        V k=frame(key()),a=frame(sunlight());
        F height=float(eye.y-room.eye.y);
        color=displayMetal(gallery.diffuse(*room.trip,hit,p,d,width*hit.t,k,a,visibility(k,height),
                           visibility(a,height),height,false));
        return true;
    }
#else
    ;
#endif
    IN_LIFT void draw(int x,int y,V dir,F width,V& color,F& depth,const Gallery::Hit* prior=nullptr)const
#ifdef PART_LIFT
    {
        auto paint=[&](const Room& room,const Gallery::Hit* shot){
            if(x/cw<room.x0||x/cw>room.x1||y/ch<room.y0||y/ch>room.y1)return;
            V k=frame(key()),a=frame(sunlight());
            F height=float(eye.y-room.eye.y);
            V shell=color;
            F priorDepth=depth;
            room.trip->cabin.draw(*room.trip,packet(room.eye),frame(dir),width,height,k,a,
                visibility(k,height),visibility(a,height),color,depth,[](){},shot);
            if(room.detail<1){
                const double y=Gallery::low-room.eye.y;
                Tube hull{{0,1,0},{-room.eye.x,0,-room.eye.z},float(y),float(Gallery::high-room.eye.y),
                          float(Gallery::radius),float(std::remainder(-y,384.)),1,Cab};
                Contact sample(priorDepth);
                V d=frame(dir);
                trace(hull,d,width,sample);
                finish(d,sample,shell,priorDepth);
                color=sqrt3(mix(shell*shell,color*color,F(room.detail)));
                if(room.detail<.5f)depth=priorDepth;
            }
        };
        // A cached hit belongs to one rigid frame. Composite the exterior
        // and any other cars once, then the pilot's own laminated pane.
        // An opaque packet in vacuum already exited through enclosed().
        std::optional<Gallery::Hit> local;
        if(occupied>=0&&!prior){
            const auto& room=rooms[occupied];
            V eyeLocal=packet(room.eye),d=frame(dir);
            local.emplace(hi(0,depth*1.e6f));
            first(x,y,*local,eyeLocal,d);
            V p=eyeLocal+d*local->t;
            if(all((local->skin>0)&((sq(p.x)+sq(p.z))<float(Gallery::radius*Gallery::radius-.0001)))){
                paint(room,&*local);return;
            }
            prior=&*local;
        }
        exterior(x,y,dir,width,color,depth);
        for(int i=0;i<int(rooms.size());++i)if(i!=occupied)paint(rooms[i],nullptr);
        if(occupied>=0)paint(rooms[occupied],prior);
    }
#else
    ;
#endif
};
}
