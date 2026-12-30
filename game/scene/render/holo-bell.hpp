#pragma once
// A guild calls its fair: a slowly swinging bell with the guild's picture on its flanks, a ring of writing turning round it and a smaller ring with the day, turning against it.
// Everything is a body or a ring, so there is no side from which it is a flat picture. Writing: our own script (n2/script.hpp), read from outside.
#include "holo-work.hpp"
namespace civ::glow {
struct Bell {
    static constexpr int sheets=5;static constexpr double up=1.15,flux=.55,rim=1.6,R=.94,r2=.60;P lo{-.97,-.74,-.97},hi{.97,.66,.97};Tone tone;unsigned id;double c1,s1,c2,s2,cs,ss,ck,sk,pulse;
    struct Row {std::vector<n2::Mark> marks;std::vector<double> from,to;double size=1;};Row words,day,sign;
    static void close(Row& r,const std::vector<n2::Text>& t,double size,double round){        // set once round without a seam: what is left over goes into the gaps
        double w=0;for(const auto& q:t)w+=q.w*size;const double gap=std::max(0.,(round-w)/double(t.size()));double x=0;r.size=size;
        for(const auto& q:t){std::vector<n2::Mark> m;n2::place(m,q.marks,float((x+gap*.5)/size),0,1);for(const auto& k:m){const double a=k.arc?k.ax-k.bx:std::min(k.ax,k.bx),b=k.arc?k.ax+k.bx:std::max(k.ax,k.bx);r.marks.push_back(k);r.from.push_back(a*size);r.to.push_back(b*size);}x+=q.w*size+gap;}}
    Bell(unsigned id_,double now,double,Tone t):tone(t),id(id_){
        const double a=now*.085,b=-now*.060,g=.17*std::sin(now*1.05),k=.30*std::sin(now*1.05-.7);c1=std::cos(a);s1=std::sin(a);c2=std::cos(b);s2=std::sin(b);cs=std::cos(g);ss=std::sin(g);ck=std::cos(k);sk=std::sin(k);pulse=.5+.5*std::cos(now*1.05);
        const int trade=int(id%unsigned(n2::TRADES_DRAWN));const n2::Script how=id/29%2?n2::Script::Cord:n2::Script::Rings;const auto fill=[&](Row& r,double size,double round,bool number){std::vector<n2::Text> t;double w=0;for(int i=0;i<40;++i){n2::Text q=number?n2::writeNumber(1+(id/7+unsigned(i))%60):n2::write(how,i%3==0?n2::tradeWord(trade):n2::invent(uint64_t(id)*31+unsigned(i)));if(q.marks.empty())continue;const double more=(q.w+.75)*size;if(!t.empty()&&w+more>round)break;w+=more;t.push_back(std::move(q));}close(r,t,size,round);};
        fill(words,.235,tau_*R,false);fill(day,.105,tau_*r2,true);sign.marks=n2::picture(trade);}
    unsigned meets(P,P,double)const{return ~0u;}
    static double radius(double t){return .175+.075*(1-t)+.235*std::pow(std::max(0.,1-t),3.2);}                           // t 0 the lip, 1 the shoulder
    P hung(P q,double c,double s)const{const double y=q.y-.50;return {q.x*c+y*s,y*c-q.x*s+.50,q.z};}
    void field(P q,double* f,unsigned)const{
        const P p=hung(q,cs,ss);const double t=(p.y+.38)/.74,r=std::hypot(p.x,p.z);double b=(r-radius(std::clamp(t,0.,1.)))*.72;if(t>1)b=std::hypot(r,(p.y-.36)*1.35)-.175;const double open=std::max(0.,-(p.y+.38));
        f[0]=b+open;f[1]=t>1?std::abs(b)+.03:b+.030+open;
        const P k=hung(q,ck,sk);const double rod=std::max(std::hypot(k.x,k.z)-.011,std::max(k.y-.34,-.40-k.y));f[2]=std::min(rod,(k-P{0,-.40,0}).size()-.060);
        const double h=std::hypot(q.x,q.z);f[3]=h-R;f[4]=h-r2;}
    // Light of a row of strokes, u metres-of-the-motif along it, y above its foot.
    static double ink(const Row& r,double u,double y,double half,double px){double v=0;const double e=half+px;for(size_t i=0;i<r.marks.size();++i){if(u<r.from[i]-e||u>r.to[i]+e)continue;v=std::max(v,band(n2::away(r.marks[i],float(u/r.size),float(y/r.size))*r.size,half,px));}return v;}
    P ring(const Row& w,P q,double c,double s,double R_,double foot,double high,double px,double& dense,P hue)const{
        const double y=q.y-foot;if(y<-.30*high||y>1.30*high)return {0,0,0};const double x=q.x*c-q.z*s,z=q.x*s+q.z*c;double u=std::atan2(x,z)*R_;if(u<0)u+=tau_*R_;
        const double v=ink(w,u,y,.055*high,px),edge=band(y+.24*high,.012*high,px)+band(y-1.24*high,.012*high,px),veil=.055;dense=std::clamp(.16+v+edge,.05,1.);return hue*(2.5*v+.9*edge+veil);}
    P paint(int i,P q,double px,double& dense)const{
        dense=1;if(i==3)return ring(words,q,c1,s1,R,-.60,.235,px,dense,mix(tone.main,tone.pale,.45));if(i==4)return ring(day,q,c2,s2,r2,.44,.105,px,dense,tone.spark);
        if(i==2)return tone.spark*(1.1+1.3*pulse);
        const P p=hung(q,cs,ss);const double t=(p.y+.38)/.74,a=std::atan2(p.x,p.z),r=std::hypot(p.x,p.z);if(t<-.01||r<.012)return {0,0,0};
        if(i==1){dense=.7;return tone.deep*(.18+.5*band(t-.03,.012,px*1.35)+.12*keep(.05,px)*std::cos(a*24));}
        double v=.15+.30*soft((.30-t)/.3);for(double y:{.045,.085,.300,.330,.800,.835})v+=.95*band((t-y)*.74,.0035,px);v+=.40*band(wave_(a/tau_*40)*tau_*r/40,.0022,px)*soft((t-.835)/.02)*soft((1.02-t)/.05);
        P o=mix(tone.main,tone.deep,.55*(1-t))*v;const double side=wave_(a/tau_*4+.5)*tau_/4*r,y=(t-.565)*.74;if(std::abs(side)<.17&&std::abs(y)<.17){double k=0;for(const auto& m:sign.marks)k=std::max(k,band(n2::away(m,float(side/.27),float(y/.27))*.27,.0075,px));o=o+tone.pale*(2.2*k);}
        const double teeth=.9*band(t*.74-.143,.020,px)*band(wave_(a/tau_*32)*tau_*r/32,.011,px);return o+tone.main*teeth;}
};
}
