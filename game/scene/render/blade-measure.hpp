#pragma once
#include "footprint.hpp"
#include "parts.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <type_traits>
#include <vector>

// The same emitted strips feed both an individual plant and its ground
// response. Values passed to emit are the two sqrt-reflectances of a
// tapered strip. Integrate their square over its true area. A uniform
// average of tip and foot would give a broad tip too much weight.
namespace peri::bladeMeasure {
struct Return {
    double red=0.,green=0.,blue=0.;
    Return operator+(const Return& v)const{return {red+v.red,green+v.green,blue+v.blue};}
    Return operator*(double v)const{return {red*v,green*v,blue*v};}
    double operator[](int c)const{return c==0?red:c==1?green:blue;}
};
// Orthographic rays over one periodic stand in soil coordinates. Trace
// all emitted strips at their true positions before reducing. In particular
// crossed strips do not claim the same patch of ground twice. The support
// width is the physical parent cell in the seed grid, not a camera crop.
struct Aperture {
    static constexpr int side=128;
    using Light=footprint::Layer<Return,double>;
    using Pyramid=footprint::Parents<side>;
    static constexpr unsigned none=~0u;
    struct Sample {float height=0.f,red=0.f,green=0.f,blue=0.f;unsigned next=none;};
    struct Partial {float height;unsigned next;Light layer;};
    std::vector<Sample> samples;
    std::vector<Partial> partials;
    std::vector<Light> parents;
    double span=0.;
    void open(double width){
        span=width;
        samples.assign(side*side,{});
        partials.clear();
        parents.resize(Pyramid::count);
    }
    template<class P,class C> void insert(P a,P b,P strip,double left,double right,C low,C high,double coverage){
        insert(a,b,strip,left,right,low,high,coverage,[](unsigned,double){});
    }
    // A caller can retain the terminal coordinate at each frontmost
    // opaque contact. The same clipping and ordering decide the colour.
    template<class P,class C,class Store> void insert(P a,P b,P strip,double left,double right,C low,C high,double coverage,Store store){

        const double scale=double(side)/span;
        const double ox=double(a.x)*scale+side*.5,oz=double(a.z)*scale+side*.5;
        const double dx=(double(b.x)-a.x)*scale,dz=(double(b.z)-a.z)*scale;
        const double det=dx*strip.z-dz*strip.x;
        if(std::abs(det)<1.e-10)return;
        const double inv=1./det;
        const double spanX=std::max(left,right)*scale*std::abs(strip.x);
        const double spanZ=std::max(left,right)*scale*std::abs(strip.z);
        int x0=int(std::floor(ox+std::min(0.,dx)-spanX)),x1=int(std::floor(ox+std::max(0.,dx)+spanX));
        int z0=int(std::floor(oz+std::min(0.,dz)-spanZ)),z1=int(std::floor(oz+std::max(0.,dz)+spanZ));
        for(int j=z0;j<=z1;j++)for(int i=x0;i<=x1;i++){
            const double x=i+.5-ox,z=j+.5-oz;
            const double u=(x*strip.z-z*strip.x)*inv;
            if(!(u>=0.&&u<1.))continue;
            const double across=(dx*z-dz*x)*inv;
            if(std::abs(across)>scale*(left+u*(right-left)))continue;
            auto& cell=samples[(unsigned(j)%side)*side+(unsigned(i)%side)];
            const float top=float(a.y+u*(b.y-a.y)+strip.y*across/scale);
            if(!(top>cell.height))continue;
            const auto power=[&](float a,float b){float v=float(a+u*(b-a));return v*v;};
            const float r=power(low.x,high.x),g=power(low.y,high.y),b=power(low.z,high.z);
            if(coverage>=1.){
                cell={top,r,g,b,cell.next};
                store((unsigned(j)%side)*side+(unsigned(i)%side),u);
            }else{
                // Only genuinely translucent intersections need a list.
                // Keep it front-to-back, with a stable tie on the first
                // emitted primitive. An opaque hit hides the tail.
                unsigned prev=none,at=cell.next;
                while(at!=none&&partials[at].height>=top){prev=at;at=partials[at].next;}
                const unsigned k=unsigned(partials.size());
                partials.push_back({top,at,{{coverage*r,coverage*g,coverage*b},1.-coverage}});
                if(prev==none)cell.next=k;
                else partials[prev].next=k;
            }
        }
    }
    auto close(){
        Pyramid::build(parents.data(),[&](int x,int y){
            const auto& q=samples[y*side+x];
            Light front{{},1.};
            for(unsigned k=q.next;k!=none&&partials[k].height>q.height;k=partials[k].next)
                front=front.over(partials[k].layer);
            return front.over({{q.red,q.green,q.blue},q.height>0.f?0.:1.});
        });
        const auto result=footprint::integrate(parents.back(),span*span);
        span=0.;
        return result;
    }
};
struct Census {
    Aperture plate;
    void start(double width){plate.open(width);}
    void finish(){sum=sum+plate.close();}
    footprint::Integral<footprint::Layer<Return,double>,double> sum{{{},0.},0.};
    template<class P,class C> void emit(P a,P b,P side,double left,double right,C low,C high,double coverage){
        if(plate.span>0.){
            if(coverage>0.)plate.insert(a,b,side,left,right,low,high,coverage);
            return;
        }
        const double x=double(b.x)-a.x,y=double(b.y)-a.y,z=double(b.z)-a.z;
        const double u=y*side.z-z*side.y,v=z*side.x-x*side.z,w=x*side.y-y*side.x;
        const double area=std::sqrt(u*u+v*v+w*w)*(left+right);
        if(!(area>0.))return;
        // Exact degree-three integral of linearly tapered width
        // times the square of a linearly interpolated amplitude.
        const auto channel=[&](double l,double h){
            return ((3.*left+right)*l*l+2.*(left+right)*l*h+(left+3.*right)*h*h)/(6.*(left+right));
        };
        Return rho{channel(low.x,high.x),channel(low.y,high.y),channel(low.z,high.z)};
        const auto alpha=std::clamp(coverage,0.,1.);
        const footprint::Layer<Return,double> layer{rho*alpha,1.-alpha};
        sum=sum+footprint::integrate(layer,area);
    }
    auto value()const{
        using Response=footprint::Layer<Return,double>;
        return sum.area>0.?sum.value():Response{Return{},1.};
    }
};

// At a fixed moisture the individual leaf amplitudes are affine in
// the incoming tissue colour. Their true area-weighted power is
// therefore quadratic. Measure the coefficients from the unabridged
// generator, once. The table stores no position, camera, date or light.
struct Table {
    static constexpr int bins=32;
    using Curve=float[bins+1];
    Curve power[3][3]{},open{};
    template<class Emit> explicit Table(Emit emit){
        for(int i=0;i<=bins;++i){
            const float water=float(i)/bins;
            auto sample=[&](float value){
                Census q;emit(q,value,water);return q.value();
            };
            auto black=sample(0.f),mid=sample(.5f),one=sample(1.f);
            open[i]=float(black.clear);
            for(int c=0;c<3;c++){
                double a=black.power[c],d=one.power[c]-a,e=mid.power[c]-a;
                power[c][0][i]=float(a);
                power[c][1][i]=float(4.*e-d);
                power[c][2][i]=float(2.*d-4.*e);
            }
        }
    }
    template<class C,class T> C response(C living,T water,T* gap=nullptr)const{
        if constexpr(std::is_same_v<T,float>){
            const float s=std::clamp(water,0.f,1.f)*bins;
            const int i=std::min(bins-1,int(s));
            const auto at=[&](const Curve& q){return q[i]+(q[i+1]-q[i])*(s-i);};
            const float visible=gap?1.f:1.f/std::max(1.e-6f,1.f-at(open));
            const auto channel=[&](int c,float x){
                const auto& p=power[c];
                return std::sqrt(std::max(0.f,visible*(at(p[0])+x*(at(p[1])+x*at(p[2])))));
            };
            if(gap)*gap=at(open);
            return {channel(0,living.x),channel(1,living.y),channel(2,living.z)};
        }else{
            const F s=sat(water)*float(bins),i=lo(F(float(bins-1)),floorF(s)),t=s-i;
            const I k=toI(i);
            const auto at=[&](const Curve& q){
                const F a=_mm512_i32gather_ps(k,q,4),b=_mm512_i32gather_ps(k,q+1,4);
                return a+(b-a)*t;
            };
            const F visible=gap?F(1.f):1.f/hi(1.e-6f,1.f-at(open));
            const auto channel=[&](int c,F x){
                const auto& p=power[c];
                return sqrtF(hi(0.f,visible*(at(p[0])+x*(at(p[1])+x*at(p[2])))));
            };
            if(gap)*gap=at(open);
            return C(channel(0,living.x),channel(1,living.y),channel(2,living.z));
        }
    }
};

IN_SPROUT const Table& runnerExposure();
// Integral on a section through a periodic rooted stand. Its polar axis
// is the normal to the root soil. The extinction curves come from the
// very same unabridged emitter as the top view.
struct Directions {
    static constexpr int bins=12;
    struct Arc {
        float open[bins+1]{},sky=0.f;
        F gap(F cosine)const{
            const F u=sat(cosine)*float(bins),i=lo(F(float(bins-1)),floorF(u));
            const F a=_mm512_i32gather_ps(toI(i),open,4),b=_mm512_i32gather_ps(toI(i),open+1,4);
            return a+(b-a)*(u-i);
        }
    };
    Arc dry,green;
    template<class Emit> explicit Directions(Emit emit){
        for(int k=0;k<2;k++){
            auto& arc=k?green:dry;
            for(int i=1;i<=bins;i++){
                double m=double(i)/bins;
                Census sensor;
                emit(sensor,float(k),float(std::sqrt(1./(m*m)-1.)));
                arc.open[i]=float(sensor.value().clear);
            }
            arc.open[0]=arc.open[1]==1.f?1.f:0.f;
            // Exact cosine-weighted integral of the linear interpolant.
            for(int i=1;i<=bins;++i)
                arc.sky+=((3*i-2)*arc.open[i-1]+(3*i-1)*arc.open[i])/(3*bins*bins);
        }
    }
    F opening(F mu,F water)const{return mix(dry.gap(mu),green.gap(mu),water);}
    F vertical(F water)const{return mix(F(dry.open[bins]),F(green.open[bins]),water);}
    F sky(F water)const{return mix(F(dry.sky),F(green.sky),water);}
};
IN_SPROUT const Directions& directions();
struct RunnerTurn {
    static constexpr float reach=18.4f,leave=.68f,last=.99f,breadth=.3f;
    static constexpr float width=1.f+breadth;
    static F unresolved(F optical){
        // Integrate the exact per-root rank test over all uniform ranks.
        // Clipped ends retain the easing of the actual germ.
        auto primitive=[](F x){const F u=sat(x);return u*u*u*(1.f-.5f*u)+hi(0.f,x-1.f);};
        const F q=sat((optical-leave*reach)/((last-leave)*reach))*width;
        return sat((primitive(q*(1.f/breadth))-primitive((q-1.f)*(1.f/breadth)))*breadth);
    }
};
}
