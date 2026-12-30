#pragma once
#include "polar.hpp"
#include <algorithm>
#include <vector>

// The water sees the same capsules and projected terminal area as a
// distant observer. Geometry covers the complete neighbourhood, including
// stems behind the primary lens or outside a particular worker's crop.
namespace peri::geo {
struct ShoreForest {
    struct Leaf {
        Vec center,axis;
        float radius2,edge2,top2,extent;
        Vec sky,primary,companion;
        float density,foot;
        int id;
    };
    struct Sphere {
        Vec center;
        float radius;
        int begin,end,skip;
    };
    std::vector<Leaf> leaf;
    std::vector<Sphere> node;
    Vec up{};
    float strength=0;
    void clear(float active){leaf.clear();node.clear();strength=active;}
    void emit(Vec center,Vec axis,float radius,float height,float edge,float top,
              Vec sky,Vec primary,Vec companion,float density,float foot){
        // A unit cubic in squared radius has integral pi/2. Enlarge
        // both supports by sqrt(2), preserving the measured projected
        // area of a crown at every view inclination.
        if(radius<=.001f||height<=.001f||density<=0.f)return;
        float r=2.f*radius*radius,e=2.f*(height*edge)*(height*edge),t=r*(top*top);
        float extent=std::sqrt(std::max({r,e,t}));
        leaf.push_back({center,axis,r,e,t,extent,sky,primary,companion,density,foot,int(leaf.size())});
    }
    void split(int begin,int end){
        Vec low{1.e9f,1.e9f,1.e9f},high{-1.e9f,-1.e9f,-1.e9f};
        for(int i=begin;i<end;i++){
            const auto& c=leaf[i].center;
            low={std::min(c.x,low.x),std::min(c.y,low.y),std::min(c.z,low.z)};
            high={std::max(c.x,high.x),std::max(c.y,high.y),std::max(c.z,high.z)};
        }
        Vec p{(high.x+low.x)*.5f,(high.y+low.y)*.5f,(high.z+low.z)*.5f};
        float r=0;
        for(int i=begin;i<end;i++){
            const auto& c=leaf[i].center;
            float x=c.x-p.x,y=c.y-p.y,z=c.z-p.z;
            r=std::max(r,std::sqrt(x*x+y*y+z*z)+leaf[i].extent);
        }
        int j=int(node.size());
        node.push_back({p,r+.015f,begin,end,0});
        if(end-begin>4){
            float x=high.x-low.x,y=high.y-low.y,z=high.z-low.z;
            int k=x>y&&x>z?0:y>z?1:2;
            auto at=[&](const Leaf& q){return k==0?q.center.x:k==1?q.center.y:q.center.z;};
            int mid=(begin+end)/2;
            std::nth_element(leaf.begin()+begin,leaf.begin()+mid,leaf.begin()+end,[&](const Leaf& a,const Leaf& b){
                return at(a)<at(b)||(at(a)==at(b)&&a.id<b.id);
            });
            node[j].end=begin;
            split(begin,mid);split(mid,end);
        }
        node[j].skip=int(node.size());
    }
    void finish(){if(!leaf.empty())split(0,int(leaf.size()));}
    // Integrate light in linear units. A local light cannot contribute
    // energy if neither roof of the current atmospheric column is lit.
    V observe(V source,V origin,V reflected,F range,F cosine,F roughness,F pixel,
              F support,V sky,V primary,V companion)const{
        if(node.empty())return source;
        F mixIn=strength*support*smooth(.87f,.52f,cosine)*smooth(127.f,79.f,range);
        if(!any(mixIn>0.f))return source;
        // Split the projected slope distribution into vertical beams
        // with the same second moment. Visibility is nonlinear in
        // a stand of overlapping leaves. Accumulate each elevation
        // separately so adjacent crowns share the same clear sky.
        V ray=norm(reflected),radial(up);
        F sinElevation=dot(radial,ray);
        V side=cross(ray,radial);
        side=side*(1.f/sqrtF(hi(1.e-10f,dot(side,side))));
        V vertical=cross(side,ray);
        // One compact cubic has variance .15 along each screen axis.
        F spread=lo(.45f,hi(.009f,roughness*2.581989f));
        F lateral=.042f+.958f*sq(cosine);
        F width=lo(1.05f,hi(0.f,pixel))*.745356f;
        // Two equal side beams and a central beam. Preserve
        // both total energy and the full projected second moment.
        constexpr float weight=0.2500000000f,amount=0.4898980000f;
        constexpr float residual=.15f-2.f*weight*amount*amount;
        F dy=amount*spread;
        F waist=1.95f*std::sqrt(residual)*spread;
        F core=ease(sat(.5f+.5f*sinElevation/waist));
        F near=ease(sat(.5f+.5f*(sinElevation-dy)/waist));
        F far=ease(sat(.5f+.5f*(sinElevation+dy)/waist));
        // A ray directed below the physical surface re-enters the
        // water long before it can reach an emergent tree.
        if(!any((mixIn>0.f)&(far>0.f)))return source;
        V flux(0.f);
        F total=0.f,clearLow=1.f,clearHigh=1.f,clearCore=1.f;
        // The entire tapered beam is bounded by these two slopes.
        // For each component the farthest valid leaf's projected
        // radius plus the largest longitudinal offset fits inside:
        // sqrt(r^2 + w^2 + (s*d)^2) <= r + w + s*d.
        F spreadX=spread*sqrtF(lateral);
        F spreadY=spread*(amount+std::sqrt(residual/.15f));
        for(int id=0;id<int(node.size());){
            const auto& part=node[id];
            V q=V(part.center)-origin;
            F t=dot(ray,q);
            F back=t+part.radius;
            F margin=part.radius+width;
            auto active=(mixIn>0.f)&(far>0.f)&(back>0.f)&(t-part.radius<172.f)&
                (absF(dot(side,q))<margin+spreadX*back)&(absF(dot(vertical,q))<margin+spreadY*back);
            if(!any(active)){id=part.skip;continue;}
            for(int j=part.begin;j<part.end;j++){
                const auto& tree=leaf[j];
                V c=V(tree.center)-origin;
                F distance=dot(c,ray);
                F beam=hi(0.f,distance)*spread;
                F x=dot(c,side),y=dot(c,vertical);
                F g=sq(tree.extent)+sq(width);
                F sx=sq(beam)*lateral,sy=sq(beam)*(residual/.15f);
                F shift=distance*dy;
                auto valid=(distance>0.f)&(distance<172.f)&(mixIn>0.f)&(far>0.f)&
                           (x*x<g+sx)&(sq(hi(0.f,absF(y)-shift))<g+sy);
                if(!any(valid))continue;
                // Rotate the directional crown covariance into the
                // horizontal and vertical axes of this particular beam.
                V pole(tree.axis);
                F u=sat(sq(dot(pole,ray)));
                F projected=mix(tree.edge2,tree.top2,u);
                F a=dot(pole,side),b=dot(pole,vertical);
                F k=(projected-tree.radius2)/hi(.00001f,sq(a)+sq(b));
                F xx=tree.radius2+k*a*a+sq(width)+sx;
                F yy=tree.radius2+k*b*b+sq(width)+sy;
                F xy=k*a*b;
                F inv=1.f/hi(1.e-13f,xx*yy-xy*xy);
                F X=yy*inv*x*x,Y=xx*inv,C=-2.f*xy*x*inv;
                F normArea=lo(1.f,sqrtF(tree.radius2*projected*inv));
                F tau=mask(normArea*tree.density,valid)*smooth(.02f,.43f,distance)*smooth(172.f,106.f,distance);
                // Clip each reflected footprint at the true bed of its
                // stem. Use the same beam's vertical spread for the bank.
                F clip=.03f+sqrtF(.6f*(sq(width)+sy));
                auto cover=[&](F z,F air){
                    F shape=ease(sat(1.f-X-z*(Y*z+C)));
                    return sat(tau*shape*air*ease(sat(.5f+.5f*(tree.foot-z)/clip)));
                };
                F low=cover(y+shift,near),high=cover(y-shift,far);
                F mid=cover(y,core);
                F alpha=weight*(low+high)+(1.f-2.f*weight)*mid;
                clearCore=clearCore*(1.f-mid);
                if(!any(alpha>0.f))continue;
                F w=alpha/sq(sq(1.f+.042f*hi(0.f,distance)));
                V color=V(tree.sky)*sky+V(tree.primary)*primary+V(tree.companion)*companion;
                flux=flux+color*w;
                total=total+w;
                clearLow=clearLow*(1.f-low);clearHigh=clearHigh*(1.f-high);
            }
            id++;
        }
        F clear=weight*(clearLow+clearHigh)+(1.f-2.f*weight)*clearCore;
        F power=mixIn*(1.f-clear);
        if(!any(power>0.f))return source;
        V e=source*source*(1.f-power)+flux*(power/hi(.0000001f,total));
        return sel(power>0.f,V(sqrtF(hi(0.f,e.x)),sqrtF(hi(0.f,e.y)),sqrtF(hi(0.f,e.z))),source);
    }
};
}
