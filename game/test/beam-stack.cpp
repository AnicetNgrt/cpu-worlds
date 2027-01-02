// Standalone C++17. Tests use actual solid angles, including at the limb.
#include "../scene/render/beam-stack.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

using namespace peri::footprint;
using H=BeamHull<14>;
struct RGB {
    double r=0.,g=0.,b=0.;
    RGB operator+(RGB q)const{return {r+q.r,g+q.g,b+q.b};}
    RGB operator*(RGB q)const{return {r*q.r,g*q.g,b*q.b};}
    RGB operator*(double q)const{return {r*q,g*q,b*q};}
    double delta(RGB q)const{return std::max({std::abs(r-q.r),std::abs(g-q.g),std::abs(b-q.b)});}
};
using Colour=Layer<RGB,double,RGB>;
using Aggregate=Cluster<RGB,double,RGB>;
constexpr Colour openPath{{},{1.,1.,1.}};
static double error(Colour a,Colour b){
    return std::max(a.power.delta(b.power),a.clear.delta(b.clear));
}
struct Prism {
    double x,y,z,t,u,v,r;
    RGB pigment,clear;
    // Twelve sloping sides in the aperture, and tilted front/rear caps.
    H hull(Aperture lens)const{
        H h;
        const auto add=[&](double a,double b,double c,double k){
            h.put(a*lens.x+b*lens.y+c,a*lens.pitch,b*lens.pitch,k);
        };
        add(u,v,-1.,u*x+v*y-z);
        add(-u,-v,1.,z+t-u*x-v*y);
        for(int i=0;i<12;++i){
            const auto theta=i*3.14159265358979323846/6;
            const auto a=std::cos(theta),b=std::sin(theta);
            add(a,b,0.,a*x+b*y+r);
        }
        return h;
    }
    Colour shade(unsigned face)const{
        return {pigment*(1.+face*.025),clear};
    }
};
struct Source {
    const Prism* body;
    unsigned plane;
};
using Stack=BeamStack<14,Source>;
static H::Plane background(Aperture a){
    return {.101+.008*a.x-.004*a.y,.008*a.pitch,-.004*a.pitch,0.};
}
static Aggregate draw(const std::vector<Prism>& parts,Aperture beam){
    Stack stack;
    for(const auto& part:parts)stack.append(part.hull(beam),[&](unsigned i){return Source{&part,i};},.01);
    const auto shade=[](Source s,Aperture::Portion omega,double t){
        assert(omega.area>0.&&t>=.01&&t<12.);
        assert(std::abs(omega.u)<.5000001&&std::abs(omega.v)<.5000001);
        return s.body->shade(s.plane);
    };
    return stack.resolve(beam,background(beam),shade,openPath);
}
// An independent full ray through the original 14 half-spaces.
// No polygon clipping, depth sort of fragments or centroid reduction.
static Colour direct(const std::vector<Prism>& parts,Aperture beam,int n){
    std::vector<H> shapes;
    for(const auto& part:parts)shapes.push_back(part.hull(beam));
    struct Hit {double t;Colour layer;};
    std::vector<Hit> order;
    Colour sum{};double total=0.;
    const auto rear=background(beam);
    for(int v=0;v<n;++v)for(int u=0;u<n;++u){
        const Aperture::Point p{(u+.5)/n-.5,(v+.5)/n-.5};
        order.clear();
        for(unsigned j=0;j<shapes.size();++j){
            double lo=.01,hi=1./rear.at(p);int face=-1;
            const auto& s=shapes[j];
            for(unsigned k=0;k<s.count;++k){
                const auto& f=s.plane[k];const double z=f.at(p);
                if(z<0.){if(f.h/z>lo){lo=f.h/z;face=int(k);}}
                else if(z>0.)hi=std::min(hi,f.h/z);
                else if(f.h<0.){hi=0.;break;}
            }
            if(face>=0&&hi>lo)order.push_back({lo,parts[j].shade(unsigned(face))});
        }
        std::stable_sort(order.begin(),order.end(),[](const Hit& a,const Hit& b){return a.t<b.t;});
        Colour path=openPath;
        for(auto& hit:order)path=path.over(hit.layer);
        const double x=beam.x+beam.pitch*p.u,y=beam.y+beam.pitch*p.v;
        const double k=1.+x*x+y*y,w=1./(k*std::sqrt(k));
        total+=w;sum=sum+path*w;
    }
    return sum*(1./total);
}
static Aggregate quarters(const std::vector<Prism>& parts,Aperture beam){
    const auto piece=[&](double u,double v){
        return draw(parts,{beam.x+beam.pitch*u,beam.y+beam.pitch*v,beam.pitch*.5});
    };
    return (piece(-.25,-.25)+piece(.25,-.25))+(piece(-.25,.25)+piece(.25,.25));
}
static void mutation(){
    const Aperture a{.03,.04,.32};
    std::vector<Prism> scene;
    const auto empty=draw(scene,a).value();
    scene.push_back({.2,.3,7.,.1,.19,.1,.25,{1,0,0},{.4,.2,.1}});
    const auto added=draw(scene,a).value();
    assert(added.power.r>0&&added.clear.r<1);
    scene.back().pigment={0,1.3,0};
    const auto edited=draw(scene,a).value();
    assert(edited.power.r==0.&&edited.power.g>0&&edited.clear.delta(added.clear)<1.e-13);
    scene.push_back({.17,.23,5.,.025,.25,-.1,.25,{.22,.04,.1},{.2,.3,.1}});
    const auto covered=draw(scene,a).value();
    assert(covered.power.g<edited.power.g&&covered.power.r>edited.power.r);
    assert(error(covered,quarters(scene,a).value())<1.e-10);
    scene.pop_back();assert(error(edited,draw(scene,a).value())<1.e-14);
    scene.clear();assert(error(empty,draw(scene,a).value())==0.);
}
static void stripes(){
    const Aperture a{.02,-.04,.001};
    H h;h.put(-1,0,0,-1);
    BeamStack<14,double> stack;
    constexpr int n=1024;
    for(int i=0;i<n;++i){
        H q=h;
        q.put(double(i)/n-.5,-1.,0.,0.);
        q.put(.5-double(i+1)/n,1.,0.,0.);
        stack.append(q,[i](unsigned){return double(i&1);});
    }
    const auto f=[](double x,Aperture::Portion,double t){
        assert(t==1.);
        return Layer<double,double>{x,0.};
    };
    const auto q=stack.resolve(a,{},f).value();
    assert(std::abs(q.power-.5)<1.e-6&&std::abs(q.clear)<1.e-11);
    double sum=0.;
    stack.visit(a,{},[&](double x,Aperture::Portion s,double){sum+=x*s.area;});
    assert(std::abs(sum/a.area()-q.power)<1.e-12);
}
// Many separated masks cut one continuous receiver. The uncut cells
// must survive a later transverse occluder, insertion and removal.
static void screen(){
    const Aperture lens{.21,-.37,.68};
    const auto at=[&](int i,int n){return double(i)/n-.5;};
    constexpr int n=64;
    const auto barrier=[](double t,double lo,double hi,bool x){
        H q;
        q.put(-1,0,0,-t);
        if(x){q.put(lo,-1.,0.,0.);q.put(-hi,1.,0.,0.);}
        else {q.put(lo,0.,-1.,0.);q.put(-hi,0.,1.,0.);}
        return q;
    };
    for(int omit:{-1,18,-1}){
        BeamStack<14,int> stack;
        H wall;wall.put(-1.,.04,-.05,-8.);
        stack.append(wall,[](unsigned){return 1;});
        for(int i=0;i<n;i+=2){
            if(omit!=i)stack.append(barrier(3.,at(i,n),at(i+1,n),true),[](unsigned){return 2;});
            stack.append(barrier(1.,at(i,n),at(i+1,n),false),[](unsigned){return 3;});
        }
        double seen[4]{},expected[4]{};
        stack.visit(lens,{},[&](int id,Aperture::Portion a,double t){
            assert(id>=1&&id<=3&&t>=1.&&a.area>0.);
            seen[id]+=a.area;
        });
        for(int i=0;i<n;i++)for(int j=0;j<n;j++){
            const double x=at(i,n),u=at(i+1,n),y=at(j,n),v=at(j+1,n);
            const auto value=lens.angle({x,y},{u,y},{u,v})+lens.angle({x,y},{u,v},{x,v});
            expected[j%2==0?3:i%2==0&&omit!=i?2:1]+=value;
        }
        for(int i=1;i<=3;i++)assert(std::abs(seen[i]-expected[i])<1.e-12*lens.area());
    }
}

static void crossing(int n,int samples){
    std::mt19937_64 g(220417);
    const auto u=[&]{return double(g()>>11)*0x1p-53;};
    const auto r=[&]{return u()-.5;};
    double worst=0.,peak=0.,sq=0.;
    for(int i=0;i<n;++i){
        const Aperture a{1.8*r(),1.7*r(),.004+.28*u()};
        std::vector<Prism> parts;
        const int body=i%11?3:8;
        const double front=7.+3.*u();
        for(int j=0;j<body;++j){
            const double z=front+a.pitch*8*r();
            const auto x=(a.x+r()*a.pitch*.85)*z,y=(a.y+r()*a.pitch*.85)*z;
            parts.push_back({x,y,z,z*a.pitch*.08*u(),.65*r(),.40*r(),z*a.pitch*(.001+.35*u()),
                {u(),u(),u()},{u(),u(),u()}});
        }
        const auto p=draw(parts,a);
        const auto q=quarters(parts,a);
        const double err=error(p.value(),q.value());
        if(!(err<1.e-10)){
            std::fprintf(stderr,"angular disagreement at %d: %.14g, relative area %.15g %.15g\n",
                         i,err,p.measure.area/a.area(),q.measure.area/a.area());
            std::abort();
        }
        worst=std::max(worst,err);
        if(i<samples){
            const double v=error(p.value(),direct(parts,a,128));
            peak=std::max(v,peak);sq+=v*v;
        }
    }
    std::printf("%d scenes. Maximum child residual %.3g. %d direct 128x128 tests, RMS %.6g, peak %.6g\n",
        n,worst,samples,std::sqrt(sq/samples),peak);
    assert(peak<.01);
}
int main(){
    mutation();stripes();screen();crossing(1000,60);
}
