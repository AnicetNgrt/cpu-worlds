#pragma once
// CIRCUIT. Endless laps on a closed route through the city. A lap is a whole number of cycles, so nobody ever starts, stops or begins again: the pose
// depends on the game time only, and the end of a lap is the same moment as its beginning. Every step has one place on the ROUTE (not on a straight line
// ahead of the body), so a planted foot stands still in bends and on slopes too. Everybody on a route has the same speed: they never meet.
#include "walk.hpp"
#include <array>
#include <memory>
#include <vector>
namespace civ::life {
struct Circuit {
    struct At {double x,y,z,turn;};                                                    // form axes: x, y up, z; turn: the way it looks is (sin, cos)
    std::vector<double> p[3];double length=0,step=0,speed=1.2,steep=0;
    // points: a closed row, about .5 to 1 m apart, on the ground; the last joins the first. The way is a soft curve along them (a cubic spline by weights: never outside its points).
    Circuit(const std::vector<std::array<double,3>>& q,double v):speed(v){const int n=int(q.size());if(n<8)return;
        const auto soft=[&](double u,double (&o)[3]){const double f=std::floor(u),t=u-f;const int i=int(f)%n;const double w[4]={(1-t)*(1-t)*(1-t)/6,(3*t*t*t-6*t*t+4)/6,(-3*t*t*t+3*t*t+3*t+1)/6,t*t*t/6};for(int k=0;k<3;++k){o[k]=0;for(int j=0;j<4;++j)o[k]+=w[j]*q[size_t((i+j+n-1)%n)][size_t(k)];}};
        const int fine=n*32;std::vector<double> far(size_t(fine)+1,0.);double a[3],b[3];soft(0,a);for(int i=1;i<=fine;++i){soft(double(i%fine)/32,b);far[size_t(i)]=far[size_t(i-1)]+std::sqrt((b[0]-a[0])*(b[0]-a[0])+(b[1]-a[1])*(b[1]-a[1])+(b[2]-a[2])*(b[2]-a[2]));for(int k=0;k<3;++k)a[k]=b[k];}
        length=far[size_t(fine)];const int m=std::max(16,int(std::ceil(length/.25)));step=length/m;int i=0;for(int j=0;j<m;++j){const double s=j*step;while(i+1<fine&&far[size_t(i+1)]<=s)++i;const double t=(s-far[size_t(i)])/std::max(1e-12,far[size_t(i+1)]-far[size_t(i)]);soft((i+t)/32,b);for(int k=0;k<3;++k)p[k].push_back(b[k]);}
        for(int j=0;j<m;++j)steep=std::max(steep,std::abs(p[1][size_t((j+1)%m)]-p[1][size_t(j)])/step);}
    double lap(double s)const{s=std::fmod(s,length);return s<0?s+length:s;}
    At at(double s)const{const int m=int(p[0].size());const double u=lap(s)/step,f=std::floor(u),t=u-f;const int i=int(f)%m;double o[3],d[3];for(int k=0;k<3;++k){const double a=p[k][size_t((i+m-1)%m)],b=p[k][size_t(i)],c=p[k][size_t((i+1)%m)],e=p[k][size_t((i+2)%m)],A=(-a+3*b-3*c+e)*.5,B=(2*a-5*b+4*c-e)*.5,C=(c-a)*.5;o[k]=((A*t+B)*t+C)*t+b;d[k]=(3*A*t+2*B)*t+C;}return {o[0],o[1],o[2],same::atan2(d[0],d[2])};}
    double cycleOf(const Who& w)const{const double c=stride(speed,sizeOf(w,steep));return length/std::max(1.,std::round(length/c));}      // metres
};
// s: metres along the route. Own axes as in people.hpp, origin at the route's point at s: turned to the route there.
inline Stance lapping(const Who& w,const Circuit& r,double s,double clock,bool rough=false){
    const double c=r.cycleOf(w),v=r.speed;const Circuit::At o=r.at(s);const double g=r.lap(s)/c;const float H=w.tall,k=H/1.72f,yaw=float(o.turn),go=ease(0,.41f,float(v)),old=ease(62,84,w.age),phase=float(g-std::floor(g));
    const auto on=[&](double ahead,double side,double up,float* turned){const Circuit::At a=r.at(s+ahead);const double sn=same::sin(a.turn),cs=same::cos(a.turn);if(turned){double d=o.turn-a.turn;d-=6.283185307179586*std::round(d/6.283185307179586);*turned=float(d);}
        return V{-float(a.x-side*cs-o.x),float(a.y-o.y+up),-float(a.z+side*sn-o.z)};};      // side: to the right
    const V look=on(4.5,0,1.45,nullptr);Stance q=walking(w,{0,0,0},yaw,phase,float(v),look);const Turn t({0,0,0},yaw);float late[2],turn[2],toe[2],raw[2];V land[2];
    for(int i=0;i<2;++i){const float e=i?-1.f:1.f,wide=e*mix(.062f,.046f,go)*k;const auto foot=[&](double g_,float* up,float* heel){const double u=g_+(i?.5:0.),n=std::floor(u);const float x=float(u-n),sw=sat((x-.6f)/.4f),lift=same::sin(sw*3.14159265f);if(up)*up=.080f*lift*lift*H/1.81f;if(heel)*heel=x>.6f?.53f-.751f*ease(.14f,.946f,sw):-.221f*(1-ease(0,.087f,x))+.53f*ease(.413f,.600f,x);return (n-(i?.5:0.)+.268+ease(.07f,.93f,sw)-g_)*c;};
        float up,heel,by;const double a=foot(g,&up,&heel);q.foot[i]=on(a,wide,up,&by);q.toe[i]+=by;q.heel[i]=raw[i]=heel;turn[i]=turnOf(phase+(i?.5f:0.f));late[i]=float(foot(g-.035,nullptr,nullptr));land[i]=on(.268*c,wide,0,nullptr);
        toe[i]=-.221f;}
    q.hips.y=Person::hips(w)-.004f*H-.012f*go*k*(1+same::cos(2*6.2831853f*phase-.63f))*.5f;q.twist=.24f*std::clamp((late[0]-late[1])/.6f,-1.f,1.f);
    for(int i=0;i<2;++i){const float e=i?-1.f:1.f,sw=(late[1-i]-late[i])*.36f*(1-.35f*old);q.hand[i]=rest(t(e*(.215f-.05f*std::max(0.f,sw))*k,q.hips.y-.050f*H+.42f*sw*sw+.10f*std::max(0.f,sw),.03f+sw),t.dir(-e*.10f,-1,.18f+1.1f*sw),t.dir(-e,0,-.2f),.42f);q.hand[i].pole=t.dir(e*.28f,-.1f,-1);}
    carry(w,q,turn,land,toe);if(rough)return q;const Stance a=q;float high=0;for(int j=-3;j<=3;++j){static constexpr float part[4]={20/64.f,15/64.f,6/64.f,1/64.f};const double s_=s+v*j*.022;high+=part[std::abs(j)]*(j?lapping(w,r,s_,clock,true).hips.y+float(r.at(s_).y-o.y):a.hips.y);}
    q=living(a,w,clock);q.hips=a.hips;q.roll=a.roll;for(int i=0;i<2;++i)q.foot[i]=a.foot[i],q.heel[i]=raw[i];carry(w,q,turn,land,toe,high);return q;}
// All walkers of a place. A line of the crowd's file asks for walker number n; the engine makes it anew for every picture.
struct Lap {std::shared_ptr<const Circuit> way;double start;unsigned seed;};
inline std::vector<Lap>& laps(){static std::vector<Lap> all;return all;}
inline Who lapper(unsigned seed,const Place& at){Who w=someone(seed,at,-1,Leisure);return w.age<18||w.age>66?someone(seed,at,20+44*rnd(int(faceOf(seed)),83),Leisure):w;}
}
