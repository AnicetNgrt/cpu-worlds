#pragma once
// Local finite light transport. The renderer works in display values
// except for irradiance sums. All positions are relative metres.
namespace beacons {
using shadeworld::D;
inline double magnitude(D d){return std::sqrt(d.scalar(d));}
inline D from(Vec p){return {p.x,p.y,p.z};}
struct Seed {
    uint32_t key;
    D pos;
    double radius;
    D radiance;
};
// Collapse only the unresolved spread of one jet. Preserve spectral
// power, luminous centroid and the projected second radial moment.
// A uniformly bright disk of radius r has mean squared radius r^2/2.
struct Fountain {
    D center{},energy{};
    double power=0,moment=0;
    D origin;
    explicit Fountain(D base):origin(base){}
    void add(D p,double radius,D display,double opacity){
        D q=p-origin;
        D flux=D{display.x*display.x,display.y*display.y,display.z*display.z}*(opacity*radius*radius);
        double y=.2126*flux.x+.7152*flux.y+.0722*flux.z;
        energy=energy+flux;
        center=center+q*y;
        moment+=y*(2*q.scalar(q)+radius*radius);
        power+=y;
    }
    void submit(std::vector<Seed>& emit,uint32_t key,double limit){
        if(power<=1.e-12)return;
        D c=center*(1/power);
        double area=std::min(limit*limit,std::max(1.e-12,moment/power-2*c.scalar(c)));
        emit.push_back({key,origin+c,std::sqrt(area),energy*(1/area)});
    }
};
// A clipped sphere projects to an ellipse and a piece of the unit
// circle. Integrate their boundary by Green's theorem. For incidence
// cosine u and sine of the half angle s, the partly eclipsed segment
// contributes [atan(v/c)-cv-s^2 |u| atan(v/(c |u|))]/pi,
// v=sqrt(s^2-u^2), c=sqrt(1-s^2). Rationalize small partial arcs.
inline F arc(F t){
    F q=sq(t);
    return q*(-.33333145f+q*(.19993551f+q*(-.14208899f+q*(.10656264f+
        q*(-.07528964f+q*(.04290961f+q*(-.01616574f+q*.00286623f)))))));
}
inline F incidence(F u,F area){
    F cosine=sat(u);
    if(!any(sq(u)<area))return cosine;
    F b=absF(u),v=sqrtF(hi(0,area-sq(u)));
    F q=sqrtF(sat(1-sq(u))),c=sqrtF(sat(1-area));
    F t=v/hi(1.e-13f,q+c);
    F phi=v/hi(1.e-13f,q*sqrtF(area)+c*b);
    F segment=t*(area*(1+1/(1+c))+c*sq(u)/(1+q)+2*arc(t));
    return cosine+.318309886f*hi(0,segment/hi(1.e-13f,area)-2*b*phi*(1+arc(phi)));
}
inline F transfer(F separation){
    // Cubic approximation to the visible area of the emitter's disk.
    F s=hi(-1,lo(1,separation));
    return .5f+s*(.67739f-.17739f*sq(s));
}
// Sweep a small set of rays on the displaced planet out from each
// emitter. For receiver j and blocker i at elevations h_j, h_i the
// projected cutoff on the luminous disk is (j h_i - i h_j)/(j-i).
// Keep its upper envelope as a continuous fraction of visible disk.
struct Chart {
    static constexpr int sectors=32,steps=24,pitch=sectors+1;
    static constexpr float scale=steps/16.51f;
    float cut[(steps+1)*pitch];
    Vec east,north,axis;
    float inverse;
    void build(D source,double radius,int body){
        using shadeworld::load;
        using shadeworld::store;
        Frame f;f.init(body,source.x*1.e-6,source.y*1.e-6,source.z*1.e-6);
        D up=source.unit();
        D x=(std::abs(up.y)<.861?D{0,1,0}:D{1,0,0}).cross(up).unit();
        D y=up.cross(x);
        inverse=float(1./radius);
        axis=up.single();east=x.single();north=y.single();
        alignas(64) float u[sectors],v[sectors];
        constexpr int per=sectors/4;
        for(int i=0;i<per;++i){
            double a=per-i,b=i;
            double m=1./std::sqrt(a*a+b*b);
            u[i]=v[per+i]=float(a*m);
            v[i]=u[3*per+i]=float(b*m);
            u[2*per+i]=v[3*per+i]=float(-a*m);
            v[2*per+i]=u[per+i]=float(-b*m);
        }
        for(int k=0;k<sectors;k+=shadeworld::lanes){
            V radial=V(east)*load(u+k)+V(north)*load(v+k);
            F ordinate[steps+1];
            ordinate[0]=-f.clearance*inverse;
            store(cut+k,transfer(-ordinate[0]));
            auto distance=[](float j){return j*(.361f+.639f*j/steps);};
            for(int j=1;j<=steps;++j){
                float s=float(distance(j)*radius/scale);
                float z=.5f*s*s/f.r;
                V dp=(radial*s-V(axis)*z)*(f.r/f.eye);
                F h=evaluate<false>(f,dp,s,float(radius*0.126)).bed;
                ordinate[j]=(h-(f.clearance+z))*inverse;
                F peak=ordinate[0];
                for(int i=1;i<j;++i){
                    float slope=distance(i)/(distance(j)-distance(i));
                    peak=hi(peak,ordinate[i]+slope*(ordinate[i]-ordinate[j]));
                }
                store(cut+j*pitch+k,transfer(-peak));
            }
        }
        for(int j=0;j<=steps;++j){
            cut[j*pitch+sectors]=cut[j*pitch];
        }
    }
    inline F visibility(V toLight)const{
        F x=-dot(toLight,V(east)),y=-dot(toLight,V(north));
        F fraction=absF(y)/hi(.000001f,absF(x)+absF(y));
        F u=sel(x<0,2-fraction,fraction);
        u=sel(y<0,4-u,u)*float(sectors/4);
        F v=lo(steps,sqrtF(sq(x)+sq(y))*(inverse*scale));
        constexpr float A=steps*.361f/(2*.639f);
        v=lo(steps,sqrtF(A*A+v*(steps/.639f))-A);
        // Inactive lanes may cross the origin or contain a miss.
        u=sel(u>0,lo(sectors,u),0.f);
        v=sel(v>0,lo(steps,v),0.f);
        F i=lo(sectors-1,floorF(u)),j=lo(steps-1,floorF(v));
        auto row=[&](F cell){
            auto project=[&](F index){
                return Horizon::gather(cut,index);
            };
            return mix(project(cell),project(cell+1),u-i);
        };
        F s=i+j*pitch;
        return mix(row(s),row(s+pitch),v-j);
    }
};
struct Profile {
    std::once_flag ready;
    std::atomic<bool> active{false};
    D pos;
    double radius;
    std::unique_ptr<Chart> chart;
    int body;
    Profile(D p,double r,int id):pos(p),radius(r),body(id){}
    [[gnu::noinline]] F visibility(V delta){
        if(!active.load(std::memory_order_acquire))std::call_once(ready,[&]{
            chart.reset(new Chart);
            chart->build(pos,radius,body);
            active.store(true,std::memory_order_release);
        });
        return chart->visibility(delta);
    }
};



struct Profile;
struct Light {
    Profile* shadow;
    Vec position,radiance;
    float r2,support,near,far;
};
struct Footprint {
    int x0,x1,y0,y1;
    // The projected convex hull of two spheres contains the entire
    // reach of the light.
    bool window(const Camera& view,D a,D b,double radius){
        D f=from(view.forward);
        double h=a.scalar(f),k=b.scalar(f);
        if(std::max(h,k)+radius<0.)return false;
        double lens=.5*view.h/view.tanHalf;
        auto support=[&](D axis,int size,int& lower,int& upper){
            double x=a.scalar(axis),y=b.scalar(axis);
            double edge=(.5*size+2.)/lens;
            double unit=radius*std::sqrt(1.+edge*edge);
            if(std::min(x-edge*h,y-edge*k)>unit||
               std::min(-x-edge*h,-y-edge*k)>unit)return false;
            lower=0;upper=size;
            if(std::min(h,k)<=radius)return true;
            auto wide=[&](double u,double z){
                double inv=lens/(z*z-radius*radius);
                double center=.5*size+z*u*inv;
                double spread=radius*inv*std::sqrt(u*u+z*z-radius*radius)+2.;
                return std::pair<double,double>(center-spread,center+spread);
            };
            auto l=wide(x,h),r=wide(y,k);
            double left=std::min(l.first,r.first);
            double right=std::max(l.second,r.second);
            if(right<0||left>size)return false;
            lower=int(std::max(0.,left));
            upper=int(std::min(double(size),right+1.));
            return true;
        };
        return support(from(view.right),view.w,x0,x1)&&support(from(view.up)*(-1.),view.h,y0,y1);
    }
};
#include "radiator.hpp"
struct EmitterList {
    const Light** first=nullptr;
    unsigned count=0;
    bool empty()const{return count==0;}
    size_t size()const{return count;}
    auto begin()const{return first;}
    auto end()const{return count?first+count:first;}
};
struct Bin {EmitterList lights;Target target;};
struct Grid {
    static constexpr int gw=32,gh=24;
    std::vector<std::unique_ptr<Profile>> shadows;
    std::vector<Bin> bins;
    int pitch=0;
    Heat heat;
    std::vector<Light> emitters;
    std::vector<const Light*> beams;
    void prepare(const Camera& c,std::vector<Seed>& sources){
        if(sources.empty()&&heat.list.empty())return;
        pitch=(c.w+gw-1)/gw;
        bins.resize(pitch*((c.h+gh-1)/gh));
        heat.partition(bins,pitch,gw,gh);
        std::sort(sources.begin(),sources.end(),[](const Seed& a,const Seed& b){return a.key<b.key;});
        double lens=.5*c.h/c.tanHalf;
        // A broad source can reach thousands of tiles. Build one
        // ordered stream and scatter references into exact-length
        // ranges, retaining the original floating-point sum order.
        std::vector<Footprint> projected;
        projected.reserve(sources.size());
        emitters.reserve(sources.size());shadows.reserve(sources.size());
        auto walk=[&](Footprint b,auto apply){
            for(int y=b.y0/gh;y*gh<b.y1;++y)
                for(int x=std::max(0,b.x0-15)/gw;x*gw<b.x1;++x)
                    apply(bins[y*pitch+x].lights);
        };
        for(auto& q:sources){
            double z=q.pos.scalar(from(c.forward));
            double r=q.radius*std::min(13.5,2.4+4.41*std::sqrt(q.radiance.x));
            if(z+r<=0)continue;
            double a=z*z-r*r;
            int x0=0,x1=c.w,y0=0,y1=c.h;
            if(z<=r){
                // When a sphere crosses z=0 its usual angular bounds
                // have a pole. Reject it against the actual side planes
                // instead of treating every offscreen jet as full-screen.
                double w=(.5*c.w+3)/lens,h=(.5*c.h+3)/lens;
                double reach=1.00001*r+.00001;
                if(std::abs(q.pos.scalar(from(c.right)))>w*z+reach*std::sqrt(1+w*w)||
                   std::abs(q.pos.scalar(from(c.up)))>h*z+reach*std::sqrt(1+h*h))continue;
            }else{
                auto cover=[&](double u,int n,int& low,int& high){
                    double x=.5*n+lens*z*u/a;
                    double w=1.5+lens*r*std::sqrt(u*u+a)/a;
                    if(x+w<0||x-w>n)return false;
                    low=int(std::max(0.,x-w));
                    high=int(std::min(double(n),x+w+1));
                    return true;
                };
                if(!cover(q.pos.scalar(from(c.right)),c.w,x0,x1)||
                   !cover(-q.pos.scalar(from(c.up)),c.h,y0,y1))continue;
            }
            double d=magnitude(q.pos);
            D eye{c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
            shadows.emplace_back(new Profile(q.pos+eye,q.radius,c.nearBody));
            Light l{shadows.back().get(),q.pos.single(),q.radiance.single(),float(q.radius*q.radius),float(1./(r*r)),
                    float(d-r-.001*d),float(d+r+.001*d)};
            emitters.push_back(l);
            projected.push_back({x0,x1,y0,y1});
            walk(projected.back(),[](EmitterList& b){++b.count;});
        }
        size_t length=0;
        for(auto& b:bins)length+=b.lights.count;
        beams.resize(length);
        size_t cursor=0;
        for(auto& b:bins){
            auto& target=b.lights;
            if(!target.count)continue;
            target.first=beams.data()+cursor;
            cursor+=target.count;
            target.count=0;
        }
        for(unsigned j=0;j<projected.size();j++)
            walk(projected[j],[&](EmitterList& b){b.first[b.count++]=&emitters[j];});
    }
    const Bin* lookup(int x,int y)const{
        if(!pitch)return nullptr;
        const auto& bin=bins[(y/gh)*pitch+x/gw];
        return !bin.target.count&&bin.lights.empty()?nullptr:&bin;
    }
};
[[gnu::noinline]] inline V illuminate(const Frame& f,V wo,V n,F distance,F pixel,V albedo,F rough){
    V energy(0);
    V p=-wo*distance;
    if(f.emitters->target.count)energy=radiated(f.emitters->target,p,wo,n,distance,pixel,albedo,rough);
    for(const auto* beam:f.emitters->lights){
        const auto& l=*beam;
        if(!any((distance>l.near)&(distance<l.far)))continue;
        V delta=V(l.position)-p;
        F d2=dot(delta,delta);
        F r2=l.r2;
        F scale=d2*l.support;
        if(!any(scale<1))continue;
        F area=r2/hi(r2,d2+.19f*sq(pixel));
        V wi=delta*(1/sqrtF(hi(1.e-15f,d2)));
        F nl=dot(n,wi);
        F s=sqrtF(area);
        F weight=area*smooth(1,.327f,scale);
        weight=weight*smooth(.000073f,.000327f,weight*l.radiance.x);
        if(!any((nl> -s)&(weight>0)))continue;
        F cosine=incidence(nl,area);
        F spec=skylight::solar(wi,wo,n,rough,.647f*area,.046f);
        F vis=l.shadow->visibility(delta);
        V light=V(l.radiance)*(weight*vis);
        energy=energy+light*(albedo*(.954f*cosine)+V(1)*spec);
    }
    return energy;
}
} // namespace beacons
