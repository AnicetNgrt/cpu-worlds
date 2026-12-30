#pragma once
#include "ephemeris.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace peri::meter {
// The axial pupil receives power in proportion to the intensity of the
// visible photosphere. When a companion has already removed part of a
// disk, count only the remaining light behind a crossing planetary limb.
// All angles and directions below are in the same inertial sky.
struct Photospheres {
    using D=ephemeris::Vector;
    static constexpr double pi=ephemeris::tau*.5;
    static constexpr double limb=.55;
    static constexpr double mean=1.-limb/3.;
    struct Cone {
        double arc=0.,scale=0.,sinD=0.,cosD=0.,delta=0.,inner=1.,outer=1.;
        D tangent{};
        void prepare(double q,double d,double r,D axis,D blocker){
            arc=r;scale=std::sin(q);
            sinD=std::sin(d);cosD=std::cos(d);
            const D projected=blocker-axis*blocker.dot(axis);
            const double n=projected.length();
            tangent=n>1.e-16?projected*(1./n):D{};
            // cos(r)-cos(d) remains accurate even near an axial event.
            delta=2.*std::sin(.5*(d+r))*std::sin(.5*(d-r));
            auto radial=[&](double angle){
                if(angle>=q)return 1.;
                double a=std::sin(angle)/scale;
                return a*a;
            };
            inner=radial(std::abs(d-r));outer=radial(d+r);
        }
        // The chord of this cone on a ring obeys
        // dot(p, tangent) = line(s), where dot(p,p) = s.
        double line(double s)const{
            const double rr=s*scale*scale;
            return (delta+cosD*rr/(1.+std::sqrt(1.-rr)))/(sinD*scale);
        }
        double slope(double s)const{
            return cosD*scale/(2.*sinD*std::sqrt(1.-s*scale*scale));
        }
        // Half of the blocked azimuth on the photosphere at projected
        // area s = r^2/R^2. The cone itself stays spherical.
        double half(double s)const{
            if(s<inner)return delta<0.?pi:0.;
            if(s>outer)return 0.;
            double rr=s*scale*scale;
            double offset=delta+cosD*rr/(1.+std::sqrt(std::max(0.,1.-rr)));
            double width=sinD*std::sqrt(rr);
            if(offset>=width)return 0.;
            if(offset<=-width)return pi;
            return std::acos(offset/width);
        }
    };
    struct Passage {
        bool enabled=false;
        Cone cover;
        double fraction=0.;
    };
    Passage a,b;
    int mode=0;
    static int policy(){
        static const int setting=[](){
            const char *disk="1",*joint="2";
            return disk&&disk[0]=='1'&&!disk[1]&&joint&&(joint[0]=='1'||joint[0]=='2')&&!joint[1]?joint[0]-'0':0;
        }();
        return setting;
    }
    void prepare(D eye,const ephemeris::Binary& pair,D key,D amber,double ra,double rb,int setting=policy()){
        mode=setting;
        if(mode<2)return;
        D offset=key-amber;
        const double reach=ra+rb+1.e-6,sep2=offset.dot(offset);
        if(sep2>=reach*reach)return;
        const bool behind=(pair.a-eye).length()>(pair.b-eye).length();
        auto& p=behind?a:b;
        const double d=2.*std::asin(.5*std::sqrt(sep2));
        if(d>=ra+rb)return;
        const double source=behind?ra:rb,cover=behind?rb:ra;
        p.enabled=true;
        p.fraction=ephemeris::irradiance(source,cover,d);
        p.cover.prepare(source,d,cover,behind?key:amber,behind?amber:key);
    }
    // Two arcs on one ring can meet both here and across 0/2pi.
    static double open(double left,double right,double distance){
        auto overlap=[&](double d){return std::clamp(left+right-d,0.,2.*std::min(left,right));};
        const double joint=overlap(distance)+overlap(ephemeris::tau-distance);
        return std::max(0.,1.-(left+right-.5*joint)/pi);
    }
    static double swept(const Cone& planet,const Cone& companion){
        // Integrate over projected area with separate limits at grazing and
        // containment. The change s = low + span sin²(theta) gives the arc
        // endpoints finite slope in theta. Ten-point Gauss-Legendre on that
        // interval avoids visibility steps from a finite angular tap grid.
        struct Point { double t,w; };
        struct Rule {
            Point points[10];
            Rule(){
                constexpr double nodes[]={.1488743389816312,.4333953941292472,.6794095682990244,.8650633666889845,.9739065285171717};
                constexpr double weights[]={.2955242247147529,.2692667193099963,.2190863625159820,.1494513491505806,.0666713443086881};
                for(int j=0;j<5;++j){
                    const double theta=.25*pi*(1.-nodes[j]);
                    const double s=std::sin(theta),w=weights[j]*.25*pi*std::sin(2.*theta);
                    points[2*j]={s*s,w};points[2*j+1]={1.-s*s,w};
                }
            }
        };
        static const Rule rule;
        const double d=std::acos(std::clamp(planet.tangent.dot(companion.tangent),-1.,1.));
        auto volume=[](double s){
            const double r=std::max(0.,1.-s);
            return r*((1.-limb)+(2.*limb/3.)*std::sqrt(r));
        };
        double cuts[9]={0.,planet.inner,planet.outer,companion.inner,companion.outer,1.};
        int count=6;
        // A second kind of contact occurs where the two foreground
        // chords intersect on the same ring. Split there as well as at
        // each individual tangency. In coordinates along the two normals,
        // squared distance to their intersection is
        // (x-c*y)^2 / (1-c*c) + y*y. Multiply through by the denominator
        // so nearly parallel chords remain well conditioned.
        const double left=std::max(planet.inner,companion.inner);
        const double right=std::min(planet.outer,companion.outer);
        if(left<right&&planet.sinD>1e-14&&companion.sinD>1e-14){
            const double c=std::clamp(planet.tangent.dot(companion.tangent),-1.,1.);
            const double g=std::max(0.,1.-c*c);
            auto error=[&](double s){
                const double x=planet.line(s),y=companion.line(s),v=x-c*y;
                return v*v+g*(y*y-s);
            };
            auto derivative=[&](double s){
                const double x=planet.line(s),y=companion.line(s),v=x-c*y;
                const double dx=planet.slope(s),dy=companion.slope(s);
                return 2.*v*(dx-c*dy)+g*(2.*y*dy-1.);
            };
            double a=left,b=right;
            for(int j=0;j<20;++j){
                double m=.5*(a+b);
                if(derivative(m)<0.)a=m;else b=m;
            }
            const double m=.5*(a+b),gap=error(m);
            if(gap<=1e-12){
                if(gap>=0.)cuts[count++]=m;
                else for(double outer:{left,right}){
                    double x=m,y=outer;
                    for(int j=0;j<20;++j){
                        const double h=.5*(x+y);
                        if(error(h)<0.)x=h;else y=h;
                    }
                    cuts[count++]=.5*(x+y);
                }
            }
        }
        std::sort(cuts,cuts+count);
        double total=0.;
        for(int i=1;i<count;++i){
            const double start=cuts[i-1],stop=cuts[i];
            if(!(stop>start))continue;
            const double mid=.5*(start+stop);
            const bool x=mid<planet.inner,y=mid<companion.inner;
            if((x&&planet.delta<0.)||(y&&companion.delta<0.))continue;
            if((x||mid>planet.outer)&&(y||mid>companion.outer)){
                total+=volume(start)-volume(stop);
                continue;
            }
            double sum=0.;
            for(auto p:rule.points){
                const double s=std::clamp(start+(stop-start)*p.t,0.,1.);
                sum+=p.w*open(planet.half(s),companion.half(s),d)*((1.-limb)+limb*std::sqrt(1.-s));
            }
            total+=(stop-start)*sum;
        }
        return std::clamp(total/mean,0.,1.);
    }
    template<class Disk>
    double visible(const Disk& disk,D dir,double scale,bool secondary)const{
        if(!mode)return disk.star(dir,scale);
        const double gap=-disk.n.dot(dir)-disk.c;
        const double margin=disk.s*scale+scale*scale*.5;
        if(gap<-margin)return 1.;
        if(gap>margin)return 0.;
        const double angle=std::acos(std::clamp(-disk.n.dot(dir),-1.,1.));
        const double planet=std::asin(disk.s);
        const auto& p=secondary?b:a;
        if(!p.enabled)return ephemeris::irradiance(scale,planet,angle);
        if(p.fraction<=1.e-12||planet>=angle+scale)return 0.;
        if(planet+scale<=angle)return 1.;
        Cone body;
        body.prepare(scale,angle,planet,dir,disk.n*(-1.));
        // The beam passed by ephemeris::observe already includes the
        // companion. Divide by the remaining power to avoid counting its
        // shadow twice. A fully obscured source has no incident power.
        return std::clamp(swept(body,p.cover)/p.fraction,0.,1.);
    }
};
}
