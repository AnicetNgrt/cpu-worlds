#pragma once
#include "habitat-watch.hpp"
#include "habitat-rays.hpp"
#include "metal.hpp"

namespace peri::metropolis {
// White side channel of a prismatic road head. The existing longitudinal
// optic remains visible at nadir. Fit its crossing channel to a set of
// public rights of way, including standing-height vertical receivers.
// The ratio multiplies the cut-off already applied to the luminous face.
struct CrossBeam {
    static F light(F mu,F across){
        F core=2.2753f+mu*(-6.6675f+mu*9.127f);
        F slope=5.9714f-mu*(2.1278f+mu*6.4592f);
        F slope2=4.9311f+mu*(7.8086f+mu*2.0165f);
        return .93f*sq(1.f-mu)*hi(0.f,core+across*(slope+across*slope2));
    }
    template<class Lamp> static V tint(const Lamp& lamp){
        return lamp.power.x>lamp.power.z?V(.884f,.851f,.793f):V(.613f,.846f,1.f);
    }
    template<class Lamp> static V power(const Lamp& lamp,F mu,F across){
        return V(lamp.power)+tint(lamp)*(std::max(lamp.power.x,lamp.power.z)*light(mu,across));
    }
};

// Public lighting. A photometric receiver sees the underside of an
// installed luminaire. The same casing participates in visibility,
// reflections and self-shadowing even when the circuit is off.
struct Causeway {
    static constexpr float marker=996400.f;
    static constexpr float reach=22.5f,pitch=24.f;
    // Road optics spread light in two broad lobes along the street.
    // mu is the cosine from nadir. Across is positive over the road,
    // negative over the footway. There is no upward emission.
    static constexpr float opal=.031f;
    static F optics(F mu,F across){
        F along2=hi(0.f,1.f-sq(mu)-sq(across));
        // A two-lobed fan aimed along the road, with an independent
        // spread across the curb. Fit the angular intensity against
        // staggered pairs over 3.4 to 4.7 m half-widths and 4.7 to 6.7 m masts.
        // Both profiles stay positive out to the cutoff. The common
        // factor preserves the rated hemispherical flux.
        F lateral=sq(across);
        F base=.58f-.052f*across+lateral*(.373f+.664f*lateral);
        F fan=.741f-.642f*across+2.736f*lateral+along2*(2.176f+4.263f*along2);
        // The cover mixes a small Lambertian escape lobe into the
        // main optic. Fit both azimuth-integrated moments, I and
        // I*CrossBeam, so neither the white nor tinted flux changes.
        F intensity=.781f*mu*(base+along2*fan)*smooth(.107f,.375f,mu);
        constexpr float leak=opal;
        return intensity*(1.f-leak*(1.0665654f-.29937935f*mu))+leak*mu;
    }
    using Pt=colonies::Pt;
    struct Mast {
        Pt base,arm;
        double height,length;
        int kind;
        bool valid=true;
    };
    struct Lamp{ Vec aperture,axis,power; };
    std::vector<Lamp> sources;
    std::vector<unsigned> spans,items;
    int x0=0,z0=0,nx=0,nz=0;
    float low=1e9f,high=-1e9f;
    static bool active(){
        static const bool result=[](){
            const char* p="1";
            return Watch::active()&&(!p||(p[0]=='1'&&!p[1]));
        }();
        return result;
    }
    static void survey(std::vector<Mast>& poles,const std::vector<colonies::Form>& parts,int body){
        using colonies::alongY;
        unsigned index=0;
        for(const auto& q:parts){
            int id=q.skin&63;
            if(id!=highway||q.type||q.half.z<9.5||q.half.x<2.8||q.half.x>11.||q.v.y<.96)continue;
            double height=body==2?5.89:body==0?7.34:7.97;
            int n=std::max(1,int(.5+2*q.half.z/(3.91*height)));
            for(int j=0;j<n;++j){
                double z=q.half.z*((2.*j+1.)/n-1.);
                double k=index++%2?-1.:1.;
                Pt deck=q.mid+q.v*q.half.y+q.w*z+q.u*(k*(q.half.x-.267));
                Pt arm=q.w.cp(alongY).unit()*k;
                poles.push_back({deck,arm,height,std::min(2.13,q.half.x*.381),body==2?1:0});
            }
        }
        // Reject bodies inside a pressure wall, guideway or overpass.
        // Check the whole arm and mast in the physical oriented frame.
        std::sort(poles.begin(),poles.end(),[](auto& a,auto& b){
            if(a.base.x!=b.base.x)return a.base.x<b.base.x;
            if(a.base.z!=b.base.z)return a.base.z<b.base.z;
            return a.base.y<b.base.y;
        });
        for(const auto& q:parts){
            auto box=yard::paths::Range::of(q);
            auto first=std::lower_bound(poles.begin(),poles.end(),box.low.x-3.,
                [](const auto& a,double x){return a.base.x<x;});
            for(auto it=first;it!=poles.end()&&it->base.x<box.high.x+3.;++it){
                auto& r=*it;
                if(!r.valid||r.base.z<box.low.z-3.||r.base.z>box.high.z+3.||
                   r.base.y+.26>box.high.y||r.base.y+r.height+.41<box.low.y)continue;
                auto overlap=[&](Pt p,Pt d,double slack){
                    Pt a=p-q.mid;
                    double near=0.,far=1.;
                    auto interval=[&](Pt u,double half){
                        double x=u.dp(a),v=u.dp(d);
                        half+=slack;
                        if(std::abs(v)<1e-10)return std::abs(x)<half;
                        double y=(-half-x)/v,z=(half-x)/v;
                        near=std::max(near,std::min(y,z));
                        far=std::min(far,std::max(y,z));
                        return near<=far;
                    };
                    return interval(q.u,q.half.x)&&interval(q.v,q.half.y)&&interval(q.w,q.half.z);
                };
                if(overlap(r.base+alongY*.37,alongY*(r.height-.25),.119)||
                   overlap(r.base+alongY*r.height,r.arm*(r.length+.41),.374))r.valid=false;
            }
        }
    }
    void install(yard::Kit& kit,int body){
        if(!active())return;
        using colonies::alongY;
        std::vector<Mast> poles;
        survey(poles,kit.parts,body);
        const int keep=kit.identity;
        for(size_t i=0;i<poles.size();++i){
            auto& m=poles[i];
            if(!m.valid)continue;
            for(size_t j=i;j;){
                const auto& prev=poles[--j];
                Pt delta=m.base-prev.base;
                if(delta.x>8.3)break;
                if(prev.valid&&delta.dp(delta)<68.89){m.valid=false;break;}
            }
            if(!m.valid)continue;
            kit.identity=571+int(i%37);
            auto frame=yard::Axes{m.base,m.arm,alongY,m.arm.cp(alongY)};
            double h=m.height,l=m.length;
            kit.shaft(frame,iron,{0,-.041,0},{0,h+.026,0},.0688);
            kit.shaft(frame,gunmetal,{0,.013,0},{0,.71,0},.0798);
            kit.shaft(frame,iron,{0,h-.134,0},{l-.25,h+.11,0},.066);
            kit.box(frame,basalt,{l,h+.095,0},{.955,.147,.497});
            kit.box(frame,warm,{l,h+.022,0},{.846,.066,.401});
            kit.parts.back().origin=marker+m.kind;
            auto p=frame.at({l,h-.016,0});
            Pt power=m.kind?Pt{.927,.925,1.}:Pt{1.,.648,.347};
            sources.push_back({p.f(),m.arm.f(),(power*(.091*h*h)).f()});
            low=std::min(low,float(p.y)-reach);
            high=std::max(high,float(p.y));
        }
        kit.identity=keep;
        if(sources.empty())return;
        auto at=[](float x){return int(std::floor(x/pitch));};
        x0=100000;z0=100000;int x1=-100000,z1=-100000;
        for(auto& q:sources){
            x0=std::min(x0,at(q.aperture.x-reach));
            z0=std::min(z0,at(q.aperture.z-reach));
            x1=std::max(x1,at(q.aperture.x+reach));
            z1=std::max(z1,at(q.aperture.z+reach));
        }
        nx=x1-x0+1;nz=z1-z0+1;
        auto visit=[&](auto fn){
            for(unsigned i=0;i<sources.size();++i){
                auto p=sources[i].aperture;
                for(int z=at(p.z-reach);z<=at(p.z+reach);++z)
                    for(int x=at(p.x-reach);x<=at(p.x+reach);++x)
                        fn((z-z0)*nx+x-x0,i);
            }
        };
        spans.resize(nx*nz+1);
        visit([&](unsigned cell,unsigned){++spans[cell];});
        unsigned count=0;
        for(auto& n:spans){count+=n;n=count;}
        items.resize(count);
        visit([&](unsigned cell,unsigned i){items[--spans[cell]]=i;});
    }
    template<bool leaf=false,class Test>
    __attribute__((noinline)) V lighting(const yard::paths::Scene& scene,V p,V n,Metal& m,Test test,V* back=nullptr)const{
        auto live=(p.y<high)&(p.y>low);
        if(!any(live))return V(0);
        F x=floorF(p.x*(1.f/pitch))-x0,z=floorF(p.z*(1.f/pitch))-z0;
        F id=x+z*float(nx);
        auto valid=live&(x>-.5f)&(z>-.5f)&(x<float(nx))&(z<float(nz));
        unsigned pending=yard::umbra::Table::bits(valid);
        V result(0);
        while(pending){
            unsigned lane=unsigned(__builtin_ctz(pending)),key=unsigned(id.v[lane]);
            auto selected=valid&(absF(id-float(key))<.5f);
            pending&=~yard::umbra::Table::bits(selected);
            for(unsigned k=spans[key];k<spans[key+1];k++){
                const auto& l=sources[items[k]];
                V off=V(l.aperture)-p;
                F d2=dot(off,off);
                auto support=selected&(off.y>.006f)&(d2<reach*reach);
                if constexpr(!leaf)support=support&(dot(n,off)>0);
                if(!any(support))continue;
                F d=sqrtF(hi(.00001f,d2));
                V ray=off*(1/d);
                F cosine=optics(sat(ray.y),-dot(V(l.axis),ray));
                auto inside=support&(cosine>.0001f);
                if constexpr(!leaf)inside=inside&(dot(m.n,ray)>0);
                if(!any(inside))continue;
                F visible=test(scene,p,ray,d,l,items[k],mask(1.f,inside));
                if(!any(visible>0))continue;
                F gain=smooth(reach,reach*.716f,d)*cosine/(d2+.116f);
                F mu=sat(ray.y),across=-dot(V(l.axis),ray);
                V power=CrossBeam::power(l,mu,across)*(visible*gain);
                if constexpr(leaf){
                    F front=dot(n,ray);
                    result=result+power*sat(front);
                    *back=*back+power*sat(-front);
                }else{
                    F previous=m.alpha2;
                    m.alpha2=lo(1.f,previous+.01826f/(d2+.219f));
                    result=result+m.light(ray)*power;
                    m.alpha2=previous;
                }
            }
        }
        return result;
    }
};
}
