#pragma once
#include <array>
#include "habitat-causeway.hpp"
#include "metal.hpp"

namespace peri::metropolis {
// First diffuse return of a practical light. The lamp, its projected
// footprint and its receivers all use metres in the same local chart.
// A projected disc stores integrated power, never a screen-space sample.
struct LampReturn {
    using Scene=yard::paths::Scene;
    using Surface=colonies::Surface;
    using Pt=colonies::Pt;
    struct Record {
        Vec center,normal,power;
        float area;
        V gather(V p,V n)const{
            V q=p-V(center),plane(normal);
            F h=dot(q,plane);
            // The complete disc behind the receiving tangent plane
            // cannot contribute, even at grazing incidence.
            F offset=-dot(n,q);
            F chord=area*hi(0.f,1.f-sq(dot(n,plane)))-sq(offset);
            auto partial=chord>0.f;
            auto clear=(h>.001f)&((offset>0.f)|partial);
            if(!any(clear))return V(0);
            // Exact vector solid angle divided by pi, from the line
            // integral around the circle. h measures the receiving
            // point above the reflector, independent of eye position.
            F r2=dot(q,q),k=area+r2,s=r2-area;
            F disc=sqrtF(hi(1.e-10f,s*s+4.f*area*sq(h)));
            F z=.5f*(1.f-s/disc);
            F w=(2.f*area*h)/(disc*(k+disc));
            V e=plane*z+(q-plane*h)*w;
            F a=-dot(n,e);
            if(!any(clear&partial))
                return V(power)*mask(hi(0.f,a)*smooth(.001f,.066f,h),clear);
            F b=sat(len(e));
            // A disc crossing the tangent still lights an upright
            // face. On-axis the exact segment subtends
            // (asin(sqrt(b))-sqrt(b*(1-b)))/pi. Divide by b^(3/2)
            // and match both limits plus the slope at a hemisphere.
            // Close the segment continuously as its chord disappears.
            F extent=b*sqrtF(b);
            F exposed=hi(0,extent-absF(a));
            F r=sqrtF(1.f-b);
            F norm=1.f+r*(1.27324f+.082955f*r);
            F support=hi(0.f,chord);
            F weight=support+sq(offset)*(1.f-b);
            F cap=exposed*mix(exposed,extent,sq(b)*b);
            F out=hi(0.f,a)+(.5f*cap*support)/hi(1.e-14f,extent*norm*weight);
            return V(power)*mask(out*smooth(.001f,.066f,h),clear);
        }
    };
    struct Cluster {
        Pt center{},normal{},flux{};
        double weight{},radial{},spread{};
        void add(Pt p,Pt n,Pt power,double footprint){
            double w=.2126*power.x+.7152*power.y+.0722*power.z;
            center=center+p*w;normal=normal+n*w;
            radial+=w*p.dp(p);weight+=w;spread+=w*footprint;
            flux=flux+power;
        }
        void finish(std::vector<Record>& out)const{
            if(weight<.009)return;
            Pt c=center*(1./weight),n=normal.unit();
            // Add the finite area of each traced cone to the spatial
            // second moment. A one-ray cluster stays a finite source.
            double radius2=std::max(.029,spread/weight+
                       1.42*std::max(0.,radial/weight-c.dp(c)));
            double peak=std::max({flux.x,flux.y,flux.z})/radius2;
            if(peak<.00035)return;
            double select=std::clamp((weight-.009)/.012,0.,1.)*std::clamp((peak-.00035)/.00055,0.,1.);
            out.push_back({c.f(),n.f(),(flux*(select/radius2)).f(),float(radius2)});
        }
    };
    std::vector<unsigned> address;
    std::vector<Record> patches;
    static float ease(float v){v=std::clamp(v,0.f,1.f);return v*v*(3.f-2.f*v);}
    static Pt point(Vec v){return {v.x,v.y,v.z};}
    static Pt lane(V t,int j){return {t.x.v[j],t.y.v[j],t.z.v[j]};}
    // Integrate with projected solid angle. Uniform disk coordinates
    // have density cos(theta)/pi, so a diffuse reflector divides the
    // emitted intensity by that cosine and by the total sample count.
    // The azimuth, axial offset and number of rays do not depend on
    // SIMD width or on which crop first encountered the fixture.
    struct Tap {
        F x,y,z,t;
    };
    template<int count> static const Tap* directions(){
        constexpr int width=sizeof(F)/4;
        static const auto rays=[]{
            std::array<Tap,count/width> points{};
            for(int k=0;k<count;k++){
                int a=k/(count/8),b=k%(count/8);
                float r=(b+(a*3%8+.5f)*.125f)/(count/8);
                float angle=6.28318530718f*(a+.5f+(.3125f*((b*3)%5)-.625f))/8.f;
                auto& tap=points[k/width];
                tap.x.v[k%width]=std::sqrt(r)*std::cos(angle);
                tap.y.v[k%width]=std::sqrt(r)*std::sin(angle);
                tap.z.v[k%width]=std::sqrt(1.f-r);
                tap.t.v[k%width]=(((a*7+b*11)%16)-7.5f)*.125f;
            }
            return points;
        }();
        return rays.data();
    }
    template<class Lamp> void cast(const Scene& scene,const Lamp& l,Vec(*pigment)(int),float scale,bool coast){
        if(l.focus>0.f||l.dipped)return;
        Cluster bins[6]{};
        constexpr int width=sizeof(F)/4;
        int count=l.road?96:l.peak>.45f?32:16;
        V axis(l.tangent),normal(l.normal);
        V along=cross(normal,axis);
        V start=V(l.at)+normal*(l.depth+.002f);
        const auto* samples=count==96?directions<96>():count==32?directions<32>():directions<16>();
        for(int i=0;i<count;i+=width){
            auto& tap=samples[i/width];
            F x=tap.x,z=tap.z;
            V d=axis*x+along*tap.y+normal*z;
            V from=start+axis*(l.half*tap.t);
            Surface hit(F(l.reach));
            scene.trace<false>(hit,from+scene.eye,d);
            V n=unitOrZero(hit.n),p=from+d*hit.t;
            F w=l.road?Causeway::optics(z,x)/z:l.focus<0?smooth(l.edge,-l.focus,z):F(1);
            w=w*smooth(l.reach,.64f*l.reach,hit.t)*smooth(.032f,.275f,hit.t);
            V source=l.road?CrossBeam::power(l,z,x):V(l.power);
            for(int j=0;j<width;j++){
                if(hit.skin.v[j]<.5f||w.v[j]<=0.f)continue;
                int skin=int(hit.skin.v[j])-1;
                Vec pigment0=pigment(skin);
                // The walk is tiled above the base slab. Its measured
                // area average differs from the edge and underside.
                float tag=hit.origin.v[j];
                if((skin&63)==footway&&tag>6029311.f&&tag<6291456.f)
                    pigment0=coast?Vec{.30f,.271f,.218f}:Vec{.119f,.096f,.074f};
                Pt color{source.x.v[j]*pigment0.x,source.y.v[j]*pigment0.y,source.z.v[j]*pigment0.z};
                Pt u=lane(n,j);
                double incidence=-lane(d,j).dp(u);
                if(incidence<.013)continue;
                double ax=std::abs(u.x),ay=std::abs(u.y),az=std::abs(u.z);
                unsigned bin=ax>ay&&ax>az?(u.x>0?0:1):ay>az?(u.y>0?2:3):(u.z>0?4:5);
                double area=std::min(double(l.reach*l.reach),double(hit.t.v[j]*hit.t.v[j])/std::max(.05,incidence*z.v[j]))/count;
                bins[bin].add(lane(p,j),u,color*(w.v[j]*scale/count),area);
            }
        }
        for(const auto& b:bins)b.finish(patches);
    }

    template<class Lamp> void prepare(const std::vector<Lamp>& lights,const Scene& scene,
                                      Vec(*pigment)(int),bool coast,
                                      size_t begin=0,size_t count=~size_t(0)){
        if(!scene.ready()||lights.empty())return;
        count=std::min(count,lights.size()-begin);
        address.reserve(count+1);
        for(size_t i=begin;i<begin+count;i++){
            const auto& l=lights[i];
            address.push_back(unsigned(patches.size()));
            float weight=ease(float((57.-point(l.at).size())/17.))*ease((l.peak-.107f)/.117f);
            if(weight>0)cast(scene,l,pigment,weight,coast);
        }
        address.push_back(unsigned(patches.size()));
    }
    template<class Lamp,class Mask>
    inline V gather(const Lamp& l,V p,V n,V rel,V axis,F side,Mask selected,unsigned k)const{
        unsigned a=address[k],b=address[k+1];
        if(a==b)return V(0);
        V q=rel-axis*lo(l.half,hi(-l.half,dot(rel,axis)));
        F d2=dot(q,q);
        F reach=smooth(l.reach*l.reach,.42f*l.reach*l.reach,d2);
        // Road and footway reflection can return above the horizon
        // of a downward-facing mast. Recessed indoor lights instead
        // sit inside a wall or a suspended ceiling.
        if(l.focus<0&&!l.road){
            F s=side-l.depth;
            reach=reach*smooth(0.f,.37f,s)*smooth(0.f,.067f,s*s-d2*(l.edge*l.edge));
        }
        auto valid=selected&(reach>0.f);
        if(!any(valid))return V(0);
        V patch(0);
        for(unsigned i=a;i<b;i++)patch=patch+patches[i].gather(p,n);
        return patch*mask(reach,valid);
    }
};
}
