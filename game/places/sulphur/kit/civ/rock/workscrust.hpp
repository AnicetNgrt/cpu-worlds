#pragma once
// THE GROUND UNDER A WORKS ON VESPER, and by the same rule under any place on a lava plain: cooled crust between channels. The lava comes out of a few springs above the
// place and runs down the measured slope, round every pillar; it builds its own banks; between the channels the skin froze to plates, black and glassy beside the melt,
// grey with ash where it is old. Round a gas vent sulphur has grown in the crust. Where people come down, the ground lies level.
// What stands there is told by the maker (LIST works ... in a picture run, place.py bed): GROUND.works, lines `leg x z r`, `vent x z r`, `foot x z r`.
#include "crust.hpp"
#include "domehill.hpp"
namespace civ::rock {
struct WorksPlan {
    struct Mark {double x,z,r;};std::vector<Mark> leg,vent,foot,dust,hill;std::vector<DomeHill> dome;struct Point {double x,z,w;};std::vector<std::vector<Point>> run;Record g;double half=430;unsigned seed;
    static constexpr int M=288;std::vector<float> flow,gas,step,work;double cell;      // distance to the edge of the nearest channel; to a vent in its own radii; to a foot's rim
    explicit WorksPlan(unsigned s):seed(s*53+29){
        if(!Record::near_(g))g=Record::open();const Record far=Record::open();std::FILE* f=std::fopen((site().ground+".works").c_str(),"r");char k[16];double x,z,r;
        if(f){while(std::fscanf(f,"%15s %lf %lf %lf",k,&x,&z,&r)==4){const std::string w=k;if(w=="dome"){dome.push_back({});dome.back().cx=x;dome.back().cz=z;dome.back().R=r;hill.push_back({x,z,r*1.16+18});}else if(w=="doma"){dome.back().y0=x;dome.back().gap=z;dome.back().rise=r;}else if(w=="domb"){dome.back().a0=x;dome.back().turns=z;dome.back().way=r;}else if(w=="domd"){dome.back().td=x;dome.back().dent=z;}else if(w=="domc"){dome.back().va=x;dome.back().vh=z;dome.back().seed=r;}else (w=="leg"?leg:w=="vent"?vent:w=="dust"?dust:foot).push_back({x,z,r});}std::fclose(f);}
        // Which way the plain falls, by a plane laid through it; the springs lie on the upper side.
        double ax=0,az=0,n=0;for(double a=-half;a<=half;a+=20)for(double b=-half;b<=half;b+=20){const double h=far.at(a,b);ax+=a*h;az+=b*h;n+=a*a;}ax/=n;az/=n;const double up=std::atan2(az,ax);
        const auto r01=[&](unsigned i,unsigned j){return noise3(i*3.71+.5,j*5.13+.5,.5,seed);};
        const int springs=4;for(int i=0;i<springs;++i){const double a=up+(i-(springs-1)*.5)*.62+.35*(r01(i,1)-.5);trace(far,std::cos(a)*half*1.02,std::sin(a)*half*1.02,4.5+6.5*r01(i,2),-std::cos(up),-std::sin(up),i,0);}
        cell=2*half/(M-1);flow.resize(M*M);gas.resize(M*M);step.resize(M*M);work.resize(M*M);
        const auto part=[&](int a,int e){for(int j=a;j<e;++j)for(int i=0;i<M;++i){const double X=-half+i*cell,Z=-half+j*cell;double d=400,v=16,t=400,l_=900;for(const auto* list:{&leg,&foot,&vent,&hill})for(const Mark& q:*list)l_=std::min(l_,std::hypot(X-q.x,Z-q.z)-q.r);for(const auto& c:run)for(size_t q=1;q<c.size();++q){const Point &A=c[q-1],&B=c[q];const double ux=B.x-A.x,uz=B.z-A.z,k_=std::clamp(((X-A.x)*ux+(Z-A.z)*uz)/std::max(1e-9,ux*ux+uz*uz),0.,1.);d=std::min(d,std::hypot(X-A.x-ux*k_,Z-A.z-uz*k_)-(A.w+(B.w-A.w)*k_));}
            for(const auto* list:{&vent,&dust})for(const Mark& q:*list)v=std::min(v,std::hypot(X-q.x,Z-q.z)/q.r);for(const Mark& q:foot)t=std::min(t,std::hypot(X-q.x,Z-q.z)-q.r);const size_t o=size_t(j)*M+i;flow[o]=float(d);gas[o]=float(v);step[o]=float(t);work[o]=float(l_);}};
        std::vector<std::thread> t;for(int q=0;q<8;++q)t.emplace_back(part,M*q/8,M*(q+1)/8);for(auto& q:t)q.join();
        std::fprintf(stderr,"rock: lava bed, %zu channels, %zu pillars, %zu vents, ground every %.0f m\n",run.size(),leg.size(),vent.size(),g.step);
    }
    // One channel: down the slope with inertia, winding, pushed aside by whatever stands there, for whoever builds there chose dry crust.
    void trace(const Record& far,double x,double z,double w,double dx,double dz,int id,int deep){
        std::vector<Point> c;const double t=4;for(int i=0;i<420;++i){if(std::max(std::abs(x),std::abs(z))>half*1.06)break;const double e=12,hx=(far.at(x+e,z)-far.at(x-e,z))/(2*e),hz=(far.at(x,z+e)-far.at(x,z-e))/(2*e);
            const double wind_=2.6*(noise3(i*t/46.,id*7.3+deep*3.1,1.5,seed)-.5);double fx=dx-hx*2.4-dz*wind_*.24,fz=dz-hz*2.4+dx*wind_*.24;
            for(const auto* list:{&leg,&foot,&vent,&hill})for(const Mark& q:*list){const double ox=x-q.x,oz=z-q.z,l=std::hypot(ox,oz),near_=q.r+w+(list==&leg?5:12);if(l<near_*1.7&&l>1e-6){const double k=.55*(1-l/(near_*1.7));fx+=ox/l*k;fz+=oz/l*k;}}
            const double l=std::hypot(fx,fz);dx=fx/l;dz=fz/l;x+=dx*t;z+=dz*t;const double W=w*(.75+.7*noise3(i*t/31.,id*4.7,8.5,seed))*std::min(1.,.35+i/60.);c.push_back({x,z,W});
            if(deep==0&&i==60+id*17){const double turn=id&1?.75:-.75;trace(far,x,z,w*.55,dx*std::cos(turn)-dz*std::sin(turn),dx*std::sin(turn)+dz*std::cos(turn),id+9,1);}}
        if(c.size()>8)run.push_back(std::move(c));
    }
    double read(const std::vector<float>& m,double x,double z)const{const double a=std::clamp((x+half)/cell,0.,M-1.001),b=std::clamp((z+half)/cell,0.,M-1.001);const int i=int(a),j=int(b);const double u=a-i,v=b-j;const float* p=&m[size_t(j)*M+i];return (p[0]*(1-u)+p[1]*u)*(1-v)+(p[M]*(1-u)+p[M+1]*u)*v;}
    // How far the old crust reaches: round the works, further in tongues, and along the channels that made it. 1 inside, 0 on the open plain; never a line of the map's own square.
    double rim(double x,double z)const{
        const auto soft=[](double t){t=std::clamp(t,0.,1.);return t*t*(3-2*t);};const double l=read(work,x,z),d=std::max(0.,read(flow,x,z)),out=std::max(std::abs(x),std::abs(z));
        const double reach=55+215*std::pow(noise3(x/118,z/118,11.5,seed),1.4)+46*(noise3(x/31,z/31,12.5,seed)-.5)+16*(noise3(x/9,z/9,13.5,seed)-.5);
        const double beside=(34+30*noise3(x/43,z/43,14.5,seed)-d)*soft((half*.93-out)/70);return std::max(soft((reach-l)/75),soft(beside/40))*soft((half*.97-out)/24);
    }
    double height(double x,double z,double& age)const{
        const auto soft=[](double t){t=std::clamp(t,0.,1.);return t*t*(3-2*t);};const double land=g.at(x,z),d=read(flow,x,z)+1.7*(noise3(x/5.5,z/5.5,2.5,seed)-.5),foot_=read(step,x,z),v=read(gas,x,z);
        const double broad=noise3(x/64,z/64,3.5,seed),mid=noise3(x/17,z/17,4.5,seed),dry=soft((d-1)/34);age=std::clamp(.08+.62*dry*(.45+.9*broad)+.12*(mid-.5),0.,1.);
        double T=.85+.95*(broad-.3)+.35*(mid-.5)+1.15*std::exp(-std::pow((d-3.2)/2.5,2))*(.6+.8*mid);      // a channel builds its own banks
        const Skin a=skinAt(x,z,17+9*0,2.4,seed+3),b=skinAt(x,z,6.1,1.1,seed+4);const Skin wide=skinAt(x,z,58,3.6,seed+5);const double slab_=soft((noise3(x/73,z/73,9.5,seed)-.42)*5),small=soft((noise3(x/37,z/37,10.5,seed)-.5)*5);double r=.8*(a.h*(1-slab_)+1.5*wide.h*slab_)+.62*b.h*(.35+.95*small);      // broad slabs where it pooled, rubble where it was pushed
        if(v<3.4)T+=.55*std::exp(-v*v*.5)*(.5+noise3(x/2.1,z/2.1,6.5,seed));
        const double level_=1-soft(foot_/9);T+=(.02-T)*level_;r*=1-.85*level_;
        const double rim=this->rim(x,z);age=std::min(1.,age+.5*(1-rim));      // at its rim the field breaks into floes and the open plain begins
        const double bank=soft((d+.4)/1.7);double h=T+r;h=-2.6+(h+2.6)*bank;if(rim<1){const Skin q=skinAt(x,z,19,1.9,seed+9),q2=skinAt(x,z,7.3,1.2,seed+10);const double here=this->rim(x-q.x,z-q.z),there=this->rim(x-q2.x,z-q2.z),up=std::max(q.pick<here*1.25-.12?rimUp(q.edge-.5-2.2*(1-here),1.5):0,q2.pick<there*.95-.04?rimUp(q2.edge-.3-.8*(1-there),1.1):0);      // whole floes, there or not; between big ones small ones
            h=-2.6+(h+2.6)*std::max(up*(rim>0),rim>.98?1.:0.);}
        for(const DomeHill& q:dome){double rough;const double top=q.rock(x,z,rough);if(top<-1e8)continue;const double y=top+rough*(1.5*r+2.6*(mid-.5)+1.1*(noise3(x/6.1,z/6.1,16.5,seed)-.5)),lie=land+h,k=std::clamp((y-lie)/2.4+.5,0.,1.);h=(lie+(y-lie)*(rough>.9?k*k*(3-2*k):y>lie?1:0))-land;if(y>lie)age=std::min(1.,.55+.4*broad);}      // the hill stands out of the crust
        return land+h;
    }
    // How much of the ground round a point is open melt (0..1): for the map of the lava's own light.
    double open(double x,double z)const{double age;return height(x,z,age)<g.at(x,z)+.02;}
};
inline std::shared_ptr<const WorksPlan> worksPlan(unsigned seed){static std::mutex one;static std::map<std::string,std::shared_ptr<const WorksPlan>> all;std::lock_guard<std::mutex> hold(one);auto& q=all[siteKey(seed)];if(!q)q=std::make_shared<WorksPlan>(seed);return q;}
}
