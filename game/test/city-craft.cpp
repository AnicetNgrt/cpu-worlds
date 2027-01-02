#include <atomic>
#include <algorithm>
#include <cassert>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <vector>
#include "craft-form.hpp"

using namespace craft;
using Record=std::array<double,15>;
using Feed=std::vector<Record>;

static Feed projected(const Standing& form,double angle,double x,bool dark=true){
    Feed feed;
    const auto gather=[](void* dst,const double* support){
        auto& next=*static_cast<Feed*>(dst);
        Record r;
        std::copy_n(support,r.size(),r.begin());
        next.push_back(r);
    };
    form.emitters({&feed,gather,{x,-4.,11.},{std::cos(angle),0.,std::sin(angle)},{0.,1.,0.},
                   {-std::sin(angle),0.,std::cos(angle)}},dark);
    return feed;
}
static Standing build(const char* body){
    std::ofstream out("study.craft");
    out<<"craft 1 study 1 age 0.05 flies dust solids "<<(body?2:1)<<"\n";
    out<<"box 6 .1 .1 .1 0 170 0 0 0 1 0 0 0 1 0 0 0 1 .3 .3 .3 .05\n";
    if(body)out<<body<<'\n';
    out.close();
    return Standing("study.craft");
}
static int checked=0;
static void check(const char* line,double x,double dx,int shape,double power){
    auto form=build(line);
    assert(form.sources.size()==1);
    const auto index=form.sources.front();
    assert(index>=0&&index<int(form.c.piece.size()));
    const auto& p=form.c.piece[size_t(index)];
    for(int k=-60;k<=60;++k){
        const double a=.013*k,u=2.5+.125*k;
        const auto feed=projected(form,a,u);
        assert(feed.size()==1);
        const auto& r=feed.front();
        assert(std::abs(r[0]-u-std::cos(a)*x)<1e-10);
        assert(std::abs(r[1]+4.)<1e-10);
        assert(std::abs(r[2]-11.-std::sin(a)*x)<1e-10);
        assert(std::abs(std::hypot(r[3],r[5])-dx)<1e-10);
        assert(r[12]==shape&&std::abs(r[14]-power)<1.e-10);
        if(p.kind==Screen)assert(r[13]==dotPitch);
        else assert(r[13]==0.);
        ++checked;
    }
    civcity::lens.dark=true;
    civcity::FormHit h;
    const bool axial=p.shape==RoundBox||p.shape==Exact;
    const P ray= axial?P{0.,0.,-1.}:P{-1.,0.,0.};
    const P start=P{x,0.,0.}-ray*4.;
    assert(form.trace(start,ray,.01,10.,.0004,h));
    civcity::FormHit direct;
    assert(form.direct(start,ray,.01,10.,.0004,direct));
    assert(direct.t==h.t&&(direct.glow-h.glow).size()<1.e-10);
    civcity::FormHit surface;
    assert(form.reflectance(start,ray,.01,10.,.0004,surface));
    assert(surface.t==h.t&&surface.spread==h.spread&&(surface.colour-h.colour).size()==0.);
    assert((surface.flat-h.flat).size()==0.&&(surface.normal-h.normal).size()==0.);
    if(power){
        assert(std::abs(power-std::max({h.glow.x,h.glow.y,h.glow.z}))<1e-9);
        // Fire the same emitter through a change in daylight occupancy.
        form.dayPiece.assign(form.c.piece.size(),0);
        form.dayPiece[size_t(index)]=1;
        assert(projected(form,0.,1.,false).empty());
        auto night=projected(form,0.,1.,true);
        assert(night.size()==1&&night.front()[14]==power);
        civcity::lens.dark=false;
        assert(form.trace(start,ray,.01,10.,.0004,h));
        assert(h.glow.size()==0.);
        assert(form.direct(start,ray,.01,10.,.0004,direct));
        assert(direct.t==h.t&&direct.glow.size()==0.);
    }
    if(p.kind==Screen){
        double worst=0.;
        for(int i=-160;i<=160;++i)for(double width:{.0009,.006,.013,.047,.18}){
            const P at{.001*i,.09*std::cos(i*.1),0.};
            double q=0.;
            for(int j=0;j<4;++j)
                q+=.25*display(p,at+P{(j&1?.25:-.25)*width,(j&2?.25:-.25)*width,0.},.5*width);
            worst=std::max(worst,std::abs(display(p,at,width)-q));
            ++checked;
        }
        assert(worst<1e-11);
    }
}
int main(){
    const auto original=projected(build(nullptr),0.,0.);
    assert(original.empty());
    {
        auto body=build("box 24 .8 .9 .3 4 171 2 0 0 1 0 0 0 1 0 0 0 1 .3 .3 .3 .05");
        civcity::FormHit foreground;
        for(double scale:{.0000001,.00001,.001,.1}){
            assert(body.direct({-1.,0.,0.},{1.,0.,0.},.01,10.,scale,foreground));
            assert(foreground.t<1.&&foreground.glow.size()==0.);
        }
    }
    check("box 24 .8 .9 .3 4 171 2 0 0 1 0 0 0 1 0 0 0 1 .3 .3 .3 .05",2.,.3,0,4*.9*.72*4);
    check("box 24 .8 .9 .3 2 171 3 0 0 1 0 0 0 1 0 0 0 1 .4 .3 .3 .05",3.,.4,0,2*.9*.72*4);
    check("egg 24 .8 .9 .3 2 171 2 0 0 1 0 0 0 1 0 0 0 1 .24 .31 .38",2.,.24,1,2*.9*.72*4);
    check("rod 24 .8 .9 .3 2 171 2 -.6 0 2 .6 0 .025 .025",2.,.025,2,2*.9*.72*4);
    check("rod 24 .8 .9 .3 2 171 2 -.6 0 2 .6 0 .012 .012",2.,.012,2,0.);
    check("box 25 .8 .9 .3 1 171 2 0 0 1 0 0 0 1 0 0 0 1 .3 .3 .3 .05",2.,.3,0,0.);
    // The emitter flag is part of the physical solid, even for an
    // ordinary wall material with no built-in fixture type.
    check("box 2 1 1 1 1 171 2 0 0 1 0 0 0 1 0 0 0 1 .3 .3 .3 .05",2.,.3,0,4*kinds[2].bare.x);
    check("shell 24 .8 .9 .3 2 171 2 0 0 1 0 0 0 1 0 0 0 1 0 .025 -.5 .5 0 0 0 .35 .35 .35 2",2.,.375001,0,2*.9*.72*4);
    check("rib 24 .8 .9 .3 2 171 2 0 0 1 0 0 0 1 0 0 0 1 0 .025 0 0 0 .35 .35 .35 2",2.,.375001,0,2*.9*.72*4);
    check("hull 24 .8 .9 .3 2 171 2 0 0 1 0 0 0 1 0 0 0 1 0 .025 0 2 -.8 0 0 .35 .35 .35 2 .8 0 0 .35 .35 .35 2",2.,.353,0,2*.9*.72*4);
    assert(projected(build(nullptr),0.,0.)==original);
    std::printf("craft projection and display coverage %d checks\n",checked);
}
