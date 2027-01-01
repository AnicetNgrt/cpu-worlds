#pragma once
#include "garden.hpp"
namespace peri::foliage {
// Fixed-area daylight probes use the same physical trees as the primary
// stand. One immutable block belongs to a world anchor and one shutter.
// Its geometry has no viewpoint, viewing distance or renderer tile.
struct TreeScreen {
    using Tree=geo::Garden;
    using Grove=Tree::TreeRange;
    using D=::ephemeris::Vector;
    static constexpr float reach=62.f;
    struct Crown {
        Vec root,center,axis;
        float radial,axial;
    };
    D anchor{};
    std::vector<Crown> list;
    static Vec dir(D a){return {float(a.x),float(a.y),float(a.z)};}
    static float soft(float x){x=std::clamp(x,0.f,1.f);return x*x*(3.f-2.f*x);}
    static float attenuation(float density,float offset,float variance){
        return soft(1.136f-.673f*offset)*density*variance;
    }
    template<class Retain> void prepare(const Camera& clock,D centre,float radius,Retain keep){
        anchor=centre;
        list.clear();
        const double r=centre.length(),range=reach+std::max(0.f,radius);
        if(!(r>0.)||!Grove::whole().touches(r,range))return;
        const double eye[3]={centre.x,centre.y,centre.z};
        unsigned faces=Grove::charts(eye,range);
        const double scale=Tree::StandOptics::R/(r*Grove::width);
        int delta=1+int((range+3.)/Grove::width);
        for(;faces;faces&=faces-1){
            int axis=__builtin_ctz(faces),i=(axis+1)%3,j=(axis+2)%3;
            int x=int(std::floor(eye[i]*scale)),y=int(std::floor(eye[j]*scale));
            for(int v=y-delta;v<=y+delta;v++)for(int u=x-delta;u<=x+delta;u++){
                double dx=std::max(0.,std::abs(eye[i]*scale-u-.5)-.5);
                double dy=std::max(0.,std::abs(eye[j]*scale-v-.5)-.5);
                if((dx*dx+dy*dy)*Grove::width*Grove::width>(range+3)*(range+3))continue;
                auto tile=Grove::local(axis,eye[axis]<0?-1:1,u,v,dir(::ephemeris::sun().key));
                if(tile->trees.empty())continue;
                auto a=tile->anchor;
                for(unsigned n=0;n<tile->trees.size();n++){
                    const auto* p=tile->positions[n].at;
                    if(!Grove::owns(p,axis))continue;
                    const D root{p[0],p[1],p[2]};
                    const auto& b=tile->trees[n];
                    if((root-centre).dot(root-centre)>=range*range||!keep(root,b.code))continue;
                    Vec base=dir(root-centre);
                    const auto& m=Tree::CrownForms::moments(b.form,b.code,b.family);
                    Vec c=Tree::step(base,b.axis,b.height*((b.pine?.639f:b.fan?.731f:.683f)+m.y));
                    c=Tree::step(c,b.bend,m.x*b.spread);
                    c=Tree::step(c,Tree::cross3(b.axis,b.bend),m.z*b.spread);
                    if(!(m.topOpacity>0.f&&m.edgeOpacity>0.f))continue;
                    constexpr float prior=(1.136f-.5f)/.673f;
                    float ratio=std::sqrt(m.topOpacity/prior);
                    float w=b.spread*m.r*(b.pine?.884f:1.f)*ratio;
                    float h=b.height*m.h*(b.pine?.947f:1.f)*m.edgeOpacity/(ratio*prior);
                    list.push_back({base,c,b.axis,w*w,h*h});
                }
            }
        }
    }
    void prepare(const Camera& c,D centre,float radius){
        prepare(c,centre,radius,[](D,uint32_t){return true;});
    }
    // Query a specific beam or a quadrature ray from a physical point.
    // support is a radius in metres, cone a half angle in radians.
    float beam(D point,Vec ray,float support,float cone)const{
        const Vec p=dir(point-anchor);
        float result=1.f;
        for(const auto& b:list){
            const auto dv=Tree::diff(b.root,p);
            const float d2=Tree::dot3(dv,dv);
            if(!(d2<reach*reach))continue;
            const Vec v=Tree::diff(b.center,p);
            const float t=Tree::dot3(v,ray);
            if(t<=0.f&&t*t>b.axial+b.radial+support*support)continue;
            const float a=Tree::dot3(b.axis,ray);
            const float l=b.axial+(b.radial-b.axial)*a*a;
            const float blur=.5f*support*support+t*t*(cone*cone);
            const float w=b.radial+blur;
            const float z=l+blur;
            const auto diff=Tree::step(v,ray,-t);
            const float delta=Tree::dot3(v,b.axis)-t*a;
            const float x=Tree::dot3(diff,diff)+(b.radial-b.axial)/z*delta*delta;
            if(x>=1.69f*w)continue;
            const float path=soft(.5f+.5f*t/std::sqrt(z));
            const float fade=soft((reach*reach-d2)*.000584f);
            float density=std::sqrt(b.radial*l/(w*z));
            result*=1.f-fade*attenuation(density,x/w,path);
        }
        return result;
    }
    // The lower hemisphere samples a ring of ground positions together.
    // Evaluate the same finite crown and penumbra as beam() at each
    // position. Coordinates are in metres relative to this stand.
    F beamAt(V p,Vec ray,float support,float cone)const{
        F result=1.f;
        for(const auto& b:list){
            V dv=V(b.root)-p;
            F d2=dot(dv,dv);
            Mask active=d2<reach*reach;
            if(!any(active))continue;
            V v=V(b.center)-p;
            F t=dot(v,V(ray));
            active&=(t>0.f)|~(t*t>b.axial+b.radial+support*support);
            if(!any(active))continue;
            float a=Tree::dot3(b.axis,ray);
            float l=b.axial+(b.radial-b.axial)*a*a;
            F blur=.5f*support*support+t*t*(cone*cone);
            F w=b.radial+blur,z=l+blur;
            V offset=v-V(ray)*t;
            F delta=dot(v,V(b.axis))-t*a;
            F x=dot(offset,offset)+(b.radial-b.axial)/z*delta*delta;
            active&=x<1.69f*w;
            if(!any(active))continue;
            F path=ease(sat(.5f+.5f*t/sqrtF(z)));
            F fade=ease(sat((reach*reach-d2)*.000584f));
            F density=sqrtF((b.radial*l)/(w*z));
            F blocked=ease(sat(1.136f-.673f*(x/w)))*density*path;
            result=result*(1.f-mask(fade*blocked,active));
        }
        return result;
    }

    // Upper-hemisphere irradiance relative to the unobstructed value
    // for the same normal. No sources, color, terrain or city shadows.
    template<int az=12,int rings=4>
    float sky(D p,Vec normal,float support)const{
        if(list.empty())return 1.f;
        auto up=p.unit();
        // Blend the two polar charts over the same cap as the sky dome.
        // Rotating a finite ray set abruptly would change the aperture.
        const double cap=std::abs(up.y);
        auto chart=[&](D pole){return skyChart<az,rings>(p,normal,support,up,pole);};
        if(cap<=.981)return chart({0,1,0});
        if(cap>=.999)return chart({1,0,0});
        const float u=soft(float((cap-.981)/.018));
        return (1.f-u)*chart({0,1,0})+u*chart({1,0,0});
    }
    template<int az,int rings>
    float skyChart(D p,Vec normal,float support,D up,D pole)const{
        auto east=pole.cross(up).unit();
        auto north=up.cross(east);
        float visible=0.f,total=0.f;
        const float cone=std::sqrt(.5f/(az*rings));
        for(int i=0;i<az;i++){
            const double a=(i+.5)*::ephemeris::tau/az;
            Vec tangent=dir(east*std::cos(a)+north*std::sin(a));
            for(int k=0;k<rings;k++){
                float h=(k+.5f)/rings;
                Vec d=Tree::step(Tree::scale(dir(up),h),tangent,std::sqrt(1.f-h*h));
                float cosine=Tree::dot3(normal,d);
                if(!(cosine>0))continue;
                total+=cosine;
                visible+=cosine*beam(p,d,support,cone);
            }
        }
        return total>1.e-6f?visible/total:1.f;
    }
};
}
