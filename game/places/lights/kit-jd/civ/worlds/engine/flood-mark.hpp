#pragma once
#include "../../structure/nature-on.hpp"
// Flood mark, S3 of ../SIGN-RULES.md: a stone let into the wall, the height of the water cut as a wavy line, the year below it in base six.
// Origin on the wall AT THE HEIGHT THE WATER HAD, z to the street. seed = year*10 + hand: 0 cord script, 1 frame script.
// The year comes from the city's history (history/h2/gorge-2.json); never invent one.
#include "civ-form.hpp"
#include "../n2/script.hpp"
#include <cmath>
#include <memory>
#include <vector>
namespace civcity {
struct FloodMark final:Form {
    static constexpr double A=.33,LOW=-.34,TOP=.11,Z=.045,cut=.0045,deep=.006;std::vector<civ::n2::Mark> year;double age;unsigned id;double X0=0,Y0=-.29,S=.20;
    static double bit(double x,double y,unsigned n){double q=std::sin(x*127.1+y*311.7+n*74.7)*43758.5453;return q-std::floor(q);}
    static double noise(double x,double y,unsigned n){const double i=std::floor(x),j=std::floor(y),u=x-i,v=y-j,a=u*u*(3-2*u),b=v*v*(3-2*v);return (bit(i,j,n)*(1-a)+bit(i+1,j,n)*a)*(1-b)+(bit(i,j+1,n)*(1-a)+bit(i+1,j+1,n)*a)*b;}
    explicit FloodMark(unsigned seed):id(seed){const unsigned when=seed/10u;age=std::min(1.,(497.-std::min(497u,when))/450.);const auto t=seed%10u?civ::n2::writeNumberFrames(when):civ::n2::writeNumber(when);S=std::min(.20,.54/t.w);X0=-t.w*S/2;for(const auto& m:t.marks)year.push_back(civ::n2::turned(m));lo={-A,LOW,0};hi={A,TOP,Z};}
    double off(double x,double y)const{double e=std::abs(y-.012*std::sin(x*2*M_PI/.165))*.93;if(std::abs(x)>.28)e=std::max(e,std::abs(x)-.28);for(const auto& m:year)e=std::min(e,S*double(civ::n2::away(m,float((x-X0)/S),float((y-Y0)/S))));return e;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{
        const double p[3]={o.x,o.y,o.z},q[3]={d.x,d.y,d.z},l[3]={-A,LOW,0},u[3]={A,TOP,Z};double a=-1e30,b=1e30;int side=0;for(int k=0;k<3;++k){if(std::abs(q[k])<1e-12){if(p[k]<l[k]||p[k]>u[k])return false;continue;}double s=(l[k]-p[k])/q[k],e=(u[k]-p[k])/q[k];if(s>e)std::swap(s,e);if(s>a)a=s,side=k;b=std::min(b,e);}
        if(a>=b||a<=from||a>=far)return false;const P at=o+d*a;h=FormHit{};h.t=a;h.flat={side==0?(d.x>0?-1.:1.):0,side==1?(d.y>0?-1.:1.):0,side==2?(d.z>0?-1.:1.):0};h.normal=h.flat;h.rough=.88;
        const double px=std::max(1e-5,a*pixel),k1=std::clamp(1.5-px/.02,0.,1.),grain=(noise(at.x/.012+at.z/.01,at.y/.012,id)-.5)*k1+.8*(noise(at.x/.11,at.y/.09+at.z/.1,id+3)-.5);P c=P{.375,.335,.27}*(1+.22*grain);
        c=c+(P{.16,.17,.13}-c)*(civ::nature::grownToo()*.45*age*std::clamp((noise(at.x/.07,at.y/.06,id+7)-.62)/.12,0.,1.)*k1);      // lichen, more on the older stone
        if(side==2&&d.z<0){const double w=cut*(1+.25*age),e=off(at.x,at.y),in=std::clamp((w-e)/std::max(px,.0012)+.5,0.,1.)*std::min(1.,2*w/px);c=c*(1-.55*in);
            if(px<w){const double g=5e-4,s=in*deep/w*(1-.4*age),gx=(off(at.x+g,at.y)-off(at.x-g,at.y))/(2*g),gy=(off(at.x,at.y+g)-off(at.x,at.y-g))/(2*g);h.normal=P{-gx*s*.5,-gy*s*.5,1}.unit();}}
        h.colour=c;return true;}
};
}
