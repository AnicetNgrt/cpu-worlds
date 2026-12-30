#pragma once
// THE BROKEN ROCK ROUND THE NICHES OF THE LEE CLIFF CITY. One height field per niche, measured outwards from the wall: a brow that stands out above the mouth,
// jambs with thickness that crumble inwards, heaps of stone on the sill, and stains that run down below it. The mouths are read from the same `hollow`
// lines (PERI_CIV_EXTRA) that open the engine's ground, so rock and hole always belong together.
#include "crust.hpp"
#include <cstring>
namespace civ::rock {
struct Mouth {double x,y,w,h;};
struct Cliff {
    Record g;double in=1;
    explicit Cliff(Record r):g(std::move(r)){double a=0,e=0;for(double x=-300;x<=300;x+=50){a+=g.at(x,-250);e+=g.at(x,250);}in=e>a?1:-1;}
    double most()const{return (g.nz-1)*.5*g.step-g.step;}
    double face(double x,double y)const{double was=-most()*.5;if(g.at(x,in*was)>=y)return was;for(double q=was+4;q<most();q+=4){if(g.at(x,in*q)>=y){double a=q-4,b=q;for(int i=0;i<8;++i){const double m=(a+b)/2;(g.at(x,in*m)>=y?b:a)=m;}return b;}}return 1e9;}      // where the wall reaches height y, going into the rock
};
inline std::vector<Mouth> mouths(){
    std::vector<Mouth> r;const std::string f=site().extra;std::FILE* q=f.empty()?nullptr:std::fopen(f.c_str(),"r");if(!q)return r;char line[512];
    while(std::fgets(line,sizeof line,q)){double v[12];if(!std::strncmp(line,"hollow ",7)&&std::sscanf(line+7,"%lf %lf %lf %lf %lf %lf %lf",v,v+1,v+2,v+3,v+4,v+5,v+6)==7)r.push_back({v[0],v[1],v[5],v[6]});}std::fclose(q);return r;
}
// Distance to the edge of a mouth in the plane of the wall: negative inside. low: how far the stones on the sill reach up.
inline double edgeOf(const Mouth& m,double x,double y,double low){
    const double a=std::abs(x-m.x),r=m.w/2,sp=m.h-r,v=y-m.y,round=v>sp?std::hypot(a,v-sp)-r:a-r,under=low-v;return std::max(round,under);
}
// Broken rock: every block a plane of its own lean and depth; they meet in edges and steps, without the raised rims and open cracks that lava skin has.
inline double broken(double x,double y,double size,unsigned seed){
    const double X=x+size*.7*(noise3(x/size*.6,1.5,y/size*.6,seed)-.5),Y=y*1.35+size*.7*(noise3(x/size*.6,7.5,y/size*.6,seed)-.5);const int I=int(std::floor(X/size)),J=int(std::floor(Y/size));const auto r=[&](int i,int j,unsigned k){return skin::rnd(i,j,seed+k*131);};
    double best=1e9,a=0,b=0;int ci=0,cj=0;for(int j=J-1;j<=J+1;++j)for(int i=I-1;i<=I+1;++i){const double p=X-(i+r(i,j,1))*size,q=Y-(j+r(j,i,2))*size,d=std::max(std::abs(p*.8+q*.6),std::abs(q*.8-p*.6))+.35*std::hypot(p,q);if(d<best){best=d;a=p;b=q;ci=i;cj=j;}}
    return size*.30*(r(ci,cj,5)-.5)+a*.85*(r(ci,cj,3)-.5)+b*.75*(r(cj,ci,4)-.42);
}
struct Lip {std::shared_ptr<Crust> rock;std::vector<Mouth> hole;};
inline std::vector<Lip> lips(const Cliff& c,unsigned seed){
    const auto all=mouths();std::vector<Lip> r;std::vector<int> of(all.size(),-1);int n=0;
    for(size_t i=0;i<all.size();++i){if(of[i]>=0)continue;std::vector<size_t> open{i};of[i]=n;while(!open.empty()){const Mouth a=all[open.back()];open.pop_back();for(size_t j=0;j<all.size();++j)if(of[j]<0&&std::abs(all[j].x-a.x)<(all[j].w+a.w)/2+16&&all[j].y<a.y+a.h+16&&a.y<all[j].y+all[j].h+16){of[j]=n;open.push_back(j);}}++n;}
    for(int k=0;k<n;++k){
        Lip l;double x0=1e9,x1=-1e9,y0=1e9,y1=-1e9;for(size_t i=0;i<all.size();++i)if(of[i]==k){const Mouth& m=all[i];l.hole.push_back(m);x0=std::min(x0,m.x-m.w/2);x1=std::max(x1,m.x+m.w/2);y0=std::min(y0,m.y);y1=std::max(y1,m.y+m.h);}
        const double grow=std::clamp((x1-x0)*.12,5.,12.),down=grow*2.1,half=std::max((x1-x0)/2+grow*1.5,(y1-y0+down+grow*1.5)/2),cx=(x0+x1)/2,cy=(y0-down+y1+grow*1.5)/2;const unsigned s=seed*53+unsigned(k)*17+5;const auto hole=l.hole;const Cliff* wall=&c;
        l.rock=std::make_shared<Crust>(half>60?1024:512,half,cx,cy,s,[=](double x,double y,double& age){
            const double bx=x+1.5*(noise3(x/6,y/5,.5,s)-.5)+4*(noise3(x/19,y/15,1.5,s)-.5),by=y+1.3*(noise3(x/5,y/6,2.5,s)-.5)+3.4*(noise3(x/17,y/14,3.5,s)-.5);double e=1e9,sill=0,wu=0;
            for(const Mouth& m:hole){const double heap=std::min(2.1,m.w*.05)*std::clamp(noise3(x/6.5,4.5,m.y,s+1)*2.4-.9,0.,1.)*(std::abs(x-m.x)<2.6?0:1);e=std::min(e,edgeOf(m,std::abs(y-m.y)<3?x:bx,std::abs(y-m.y)<3?y:by,heap));const double part=std::clamp((m.w*.5+2-std::abs(x-m.x)+6*(noise3(x/9,y/9,12.5,s)-.5))/7,0.,1.)*std::clamp((m.y+1.5-y)/2,0.,1.);if(part>wu){wu=part;sill=std::max(0.,m.y-y);}}
            const double out=std::max(0.,e),fade=out/grow,above=std::clamp((y-(y0+y1)*.5)/(.5*(y1-y0)),-1.,1.);const double run=down*(.55+.75*noise3(x/7,.5,13.5,s));
            // Hard beds stand out, soft ones have gone; the brow is thickest where the vault is widest.
            const double beds=std::floor(y/3.1+.5*noise3(x/23,y/9,5.5,s))-(y/3.1+.5*noise3(x/23,y/9,5.5,s)),thick=(3.2+3.6*std::max(0.,above)+2.6*noise3(x/21,y/17,6.5,s))*std::clamp(grow/14,.55,1.35);const double rock_=broken(x,y,7.5,s+2)+.8*broken(x,y,2.6,s+3)+.6*broken(x,y,.95,s+4);
            const double low=2.1*std::exp(-sill/6)+1.1*noise3(x/4,y/9,7.5,s)-std::pow(sill/run,2)*5.5,round=thick*(1-std::pow(std::min(fade*(1.25-.7*noise3(x/13,y/13,8.5,s)),1.8),2));double T=round*(1-wu)+low*wu;const bool under=wu>.5;
            T+=(.5*beds+rock_+.9*(noise3(x/8,y/6,9.5,s)-.5))*std::clamp(1.3-fade,.25,1.);if(fade>.9)T-=6*(fade-.9)*(1-wu);if(e<0)T-=1.5*-e+1.0*e*e;
            // Inside a mouth there is no broken rock at all, as deep as the hall goes. Until 26 Dec 2026 a bank of it, knee to head high, lay across the street of the foundry, and 70 m in it closed the hall for whoever looked in from outside.
            double open_=0;for(const Mouth& m:hole){const double r_=m.w/2,sp=m.h-r_,v=y-m.y,room=v>sp?r_-std::hypot(x-m.x,v-sp):r_-std::abs(x-m.x);open_=std::max(open_,std::clamp((room+.5)/1.2,0.,1.)*std::clamp((v+.6)/.45,0.,1.));}T-=400*open_;
            age=std::clamp(under?std::clamp(.35+.65*noise3(x/2.2,y/26,3.3,s)*std::exp(-sill/(down*.8))*1.3,0.,1.):std::exp(-out/(grow*.45))*std::max(0.,above)*(.4+.8*noise3(x/9,y/13,2.2,s)),0.,1.);      // how black: streaks below, soot above
            // Where the ground steps, the way to the wall jumps by metres; stretched across the step the field stood out as a row of thorns. So the deeper side reaches 1.5 m further: the jump then lies inside the ground.
            double f=wall->face(x,y);if(f<1e8&&(wu>.2||fade>.3)){const double f0=f;for(const auto& q:{std::array<double,2>{x,y+1.5},std::array<double,2>{x+1.5,y},std::array<double,2>{x-1.5,y}}){const double o=wall->face(q[0],q[1]);if(o<1e8&&o-f0>4.5)f=std::max(f,o);}}
            return (f>1e8?-400.:-f)+std::max(T,-400.);});
        r.push_back(std::move(l));
    }
    return r;
}
}
