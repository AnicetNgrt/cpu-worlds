#pragma once
// Screens of the city: a coarse grid of lamps behind round lenses in a deep frame on two rails, with a hood, a grille, a cable and a junction box.
// The picture is a small bitmap made once per state; faults (dim modules, dead rows, single dark points) are part of it, so near and far agree.
// Near: lenses on black. Beyond the lens: the point's mean. Beyond the point: means of 2, 4, 8 ... points, in the end the mean of the whole.
// Axes as in glow.hpp: x along the wall, y up from the middle, wall z = 0, street z > 0.
#include "glow.hpp"
namespace civ::glow {
struct Screen final:Sign {
    enum What {Arrivals,Tide};static constexpr int W=128,H=64;static constexpr double lens=.29,lit=300;      // lens: radius in points; lit: cd/m2 of a full point, averaged over its cell
    double pitch,A,B,Z=.20;unsigned id;std::vector<std::vector<P>> level;std::vector<std::pair<int,int>> size;P mean;
    static double fill(double d,double half){return std::clamp(half+.5-d,0.,1.);}
    // The content, 0..1 per colour, y from the bottom. Minutes are beads that go out one by one; the row of a tram that stands there glows green.
    static P content(What what,unsigned id,double now,int i,int j,const std::vector<Stroke>& sign){
        const double x=i+.5,y=j+.5;const P amber{1.,.46,.05},green{.10,.95,.35},blue{.04,.34,.95},pale{.75,.85,.9};
        if(what==Arrivals){
            const int row=j/16;const double cycle=9+3*row,left=cycle-std::fmod(now/60+4.7*row+rnd(int(id),row,851)*9,cycle);const bool here=left<.6;const P c=here?green:amber;
            double e=1e9;for(const Stroke& s:sign)if(int(std::floor(s.at(.5).y/16))==row)e=std::min(e,s.off(x,y)-s.tube*.8);double v=fill(e,.55);
            const double cy=row*16+7.5;if(here){const double a=std::max(std::abs(x-92)-13,std::abs(y-cy)-4),wire=std::abs(y-cy-6);v=std::max(v,fill(std::max(a,0.),0)*(std::fmod(x-79,9)>7&&y>cy-1?.0:1));if(std::abs(x-92)<26)v=std::max(v,fill(wire,.5));}
            else for(int k=0;k<std::min(12,int(std::ceil(left)));++k)v=std::max(v,fill(std::hypot(x-62-5.4*k,y-cy),1.9));
            if(j%16==15)v=std::max(v,.16);return c*v;}
        const double t=x/W*2-.6,level=32+15*std::sin(6.2832*(t+now/44700.))+5*std::sin(12.566*(t+now/44700.)+1+id%7),d=y-level;P c=blue*(d<0?.20+.18*std::exp(d/6):0)+pale*fill(std::abs(d)*.75,.7);
        if(std::abs(x-38.5)<1)c=mix(c,amber,.9);if(j%8==4&&i<5)c=c+amber*.6;double e=1e9;for(const Stroke& s:sign)e=std::min(e,s.off(x,y)-s.tube*.8);return mix(c,amber,fill(e,.75));
    }
    // What years outside did to it: modules of 32 x 16 points that aged unlike each other, a row without contact, single dead points.
    static double age(unsigned id,int i,int j){
        const int m=i/32,n=j/16;double v=.80+.20*rnd(m+7*n,int(id),852);if(rnd(m+7*n,int(id),853)<.13)v*=.45;if(rnd(m+7*n,int(id),854)<.16&&j%16==int(rnd(m+7*n,int(id),855)*15.99))v=0;if(rnd(i,j,int(id)%9973+856)<.004)v=0;return v;}
    // The rope script as a coarse grid can show it: deep slack, two to four cords well apart, knots as thick beads.
    static void coarse(std::vector<Stroke>& o,double x,double y,double w,double h,unsigned id){
        const double top=y+h/2,sag=.34*h,R=(w*w/4+sag*sag)/(2*sag),half=std::asin(w/2/R),cy=top-sag+R;const auto q=[&](int k){return rnd(int(id),k,861);};o.push_back(bow(x,cy,R,-M_PI/2-half,-M_PI/2+half,0,0));const int n=2+int(q(1)*2.6);
        for(int i=0;i<n;++i){const double a=std::round(x+w*((i+.5+.5*(q(2+i)-.5))/n-.5))+.5,t=cy-std::sqrt(R*R-(a-x)*(a-x)),low=y-h/2+(t-y+h/2)*(q(8+i)<.4?.42:.06);o.push_back(line(a,t,a,low,0,0));const double k=t-(t-low)*(.45+.2*q(14+i));o.push_back(line(a-1,k,a+1,k,0,1));if(q(20+i)<.6)o.push_back(line(a-1,low,a+1,low,0,1));}}
    Screen(unsigned id_,double now,What what,double p):pitch(p),A(W*p/2),B(H*p/2),id(id_){
        std::vector<Stroke> sign;int n=0;if(what==Arrivals)for(int r=0;r<4;++r)coarse(sign,25,r*16+7,44,12,id*11+unsigned(r));else coarse(sign,106,55,32,13,id*11);(void)n;
        level.push_back(std::vector<P>(W*H));size.push_back({W,H});for(int j=0;j<H;++j)for(int i=0;i<W;++i)level[0][size_t(j)*W+i]=content(what,id,now,i,j,sign)*(lit*age(id,i,j));
        while(size.back().second>1){const auto [w,h]=size.back();const auto& a=level.back();std::vector<P> b(size_t(w/2)*(h/2));for(int j=0;j<h/2;++j)for(int i=0;i<w/2;++i)b[size_t(j)*(w/2)+i]=(a[size_t(2*j)*w+2*i]+a[size_t(2*j)*w+2*i+1]+a[size_t(2*j+1)*w+2*i]+a[size_t(2*j+1)*w+2*i+1])*.25;size.push_back({w/2,h/2});level.push_back(std::move(b));}
        mean=(level.back()[0]+level.back()[1])*.5;
        const Body::Skin iron{Hull,id%2?P{.050,.058,.060}:P{.085,.080,.070}},steel{Dark},rubber{Dark,{.02,.02,.021},{},.6};const double e=.028,f=.022;
        body.id=id;body.box({-A,-B,Z-.10},{A,B,Z},{Dark,{.016,.016,.018},{},.5});                                                    // solid 0: the points, set back in the frame
        body.box({-A-e,-B-e,Z-.12},{-A,B+e,Z+f},iron);body.box({A,-B-e,Z-.12},{A+e,B+e,Z+f},iron);body.box({-A-e,-B-e,Z-.12},{A+e,-B,Z+f},iron);body.box({-A-e,B,Z-.12},{A+e,B+e,Z+f},iron);
        body.box({-A-e,B+e,Z-.10},{A+e,B+e+.004,Z+.17},iron);for(double x:{-A-e,A+e-.004})body.box({x,B-.02,Z+f},{x+.004,B+e,Z+.13},iron);                 // hood against rain and suns
        for(double x:{-.62*A,.62*A}){body.box({x-.022,-B-.10,Z-.16},{x+.022,B+.12,Z-.12},steel);for(double y:{-B-.05,B+.07}){body.rod({x,y,0},{x,y,Z-.16},.013,steel);body.box({x-.045,y-.045,0},{x+.045,y+.045,.010},steel);}}
        for(int k=0;k<4;++k)for(double x:{-.31*A,.31*A})body.box({x-.12,-B-e-.004,Z-.10+.022*k},{x+.12,-B-e+.001,Z-.090+.022*k},{Dark,{.01,.01,.01}});           // slots below, where the warm air comes in
        for(double x:{-A-e/2,A+e/2})for(double y:{-B*.8,0.,B*.8})body.rod({x,y,Z+f-.001},{x,y,Z+f+.004},.007,steel);
        body.box({A*.25-.09,-B-.32,0},{A*.25+.09,-B-.14,.07},iron);body.cable({A*.25,-B-.14,.035},{A*.40,-B-.02,Z-.13},.03,.008,rubber);body.close();bounds();
        // The lamp keeps the mean of a usual state, so that a bead going out does not move the light of the street.
        P usual{0,0,0};for(int s=0;s<3;++s)for(int j=0;j<H;j+=2)for(int i=0;i<W;i+=2)usual=usual+content(what,id,1000.*s,i,j,sign)*(lit*age(id,i,j));usual=usual*(4./(3*W*H));
        Spot q;q.at={0,0,Z+.05};q.aim={0,0,1};q.size=.5*B+.3*A;q.edge=-.06;q.full=.75;q.reach=what==Arrivals?18:30;q.power=usual*(4*A*B/250);spots.push_back(q);
    }
    P get(int k,double u,double v)const{                              // u, v in points; level k smoothly between its cells
        const auto [w,h]=size[size_t(k)];const auto& a=level[size_t(k)];const double s=1./(1<<k),x=std::clamp(u*s-.5,0.,w-1.),y=std::clamp(v*s-.5,0.,h-1.);const int i=std::clamp(int(x),0,std::max(0,w-2)),j=std::clamp(int(y),0,std::max(0,h-2)),I=std::min(i+1,w-1),J=std::min(j+1,h-1);return mix(mix(a[size_t(j)*w+i],a[size_t(j)*w+I],x-i),mix(a[size_t(J)*w+i],a[size_t(J)*w+I],x-i),y-j);}
    P shown(double x,double y,double px)const{                          // cd/m2 at a place of the face
        const double u=x/pitch+W/2.,v=y/pitch+H/2.,p=px/pitch;const int i=std::clamp(int(u),0,W-1),j=std::clamp(int(v),0,H-1);const double sharp=1-soft((p-.35)/.9);P c{0,0,0};
        if(sharp>0){const P a=level[0][size_t(j)*W+i];const double r=std::hypot(u-i-.5,v-j-.5),k=keep(1,p),area=M_PI*lens*lens,dome=1.25-.5*sq_(std::min(1.,r/lens));c=a*(k*inkAt(r-lens,std::max(p,.04))/area*dome+1-k);}
        if(sharp<1){const double q=std::clamp(std::log2(std::max(p,1.)),0.,double(level.size()-1));const int k=std::min(int(q),int(level.size())-2);c=mix(mix(get(k,u,v),get(k+1,u,v),q-k),c,sharp);const double all=soft((p-24)/40);c=mix(c,mean,all);}return c;
    }
    bool trace(P o,P d,double from,double far,double pixel,Shine& s)const override{
        int i=-1;if(!body.trace(o,d,from,far,pixel,s,i))return false;if(i||s.flat.z<.9)return true;
        const P p=o+d*s.t;const double px=s.t*pixel/std::max(.15,std::abs(s.flat.dot(d))),q=px/pitch,k=keep(1,q),u=p.x/pitch,v=p.y/pitch,a=u-std::floor(u)-.5,b=v-std::floor(v)-.5,r=std::hypot(a,b),in=k*inkAt(r-lens,std::max(q,.04))+(1-k)*M_PI*lens*lens;
        s.colour=mix(P{.018,.018,.020},P{.10,.10,.095},in)*(1+.25*(noise(p.x/.11,p.y/.3,857)-.5));s.rough=.55-.33*in;if(k>0&&r<lens)s.normal=(s.flat+P{a/lens,b/lens,0}*(.55*k)).unit();s.glow=shown(p.x,p.y,px)*unit_;return true;
    }
};
}
