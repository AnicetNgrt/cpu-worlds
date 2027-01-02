// Build with game.build.SCENE from game/scene plus -DPART_ALL -O1,
// -ffunction-sections -fdata-sections -Wl,--gc-sections. Run with
// the same game data and resolved environment as the drawing worker.
// Seed the same patch through the true per-root and packet charts.
// The camera is free to change the origin of the metre coordinates.
#define PERI_ROOTS_ONLY 1
#include "core.h"
#include "terrain.hpp"
#include "habitat-window.hpp"
#include "aurelia.hpp"
#include "iris.hpp"
#include "ring-path.hpp"
#include "bounds.hpp"
#include "garden.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>

// The native unit fixture runs a wilderness patch without the optional
// city dynamic library. Full-frame tests keep the published city index.
namespace civcity {
bool ready(){return false;}
bool placeAt(int,int&,double(&)[3],double&){return false;}
}
int main(){
    using namespace peri;
    constexpr double x=-2.1623114656466456;
    constexpr double y=-4.9534446344188225;
    constexpr double z= 8.422824235576563;

    const double r=1.e7/std::sqrt(x*x+y*y+z*z);
    const double eye[3]={x*r,y*r,z*r};
    const double shifted[3]={eye[0]+53.75,eye[1]+13.11,eye[2]-14.82};
    double diff=0.,drift=0.,total=0.,old=0.;
    size_t tested=0,sloping=0;
    for(int row=0;row<128;++row)for(int col=0;col<128;col+=16){
        double x[16],y[16],z[16];
        V n(0),dp(0),dp2(0);
        for(int i=0;i<16;++i){
            const double a=eye[0]+(row-64)*1.21,b=eye[1]+(col+i-64)*1.57,c=eye[2];
            const double s=1.e7/std::sqrt(a*a+b*b+c*c);
            x[i]=a*s;y[i]=b*s;z[i]=c*s;
            n.x.v[i]=x[i]*1.e-7;n.y.v[i]=y[i]*1.e-7;n.z.v[i]=z[i]*1.e-7;
            dp.x.v[i]=x[i]-eye[0];dp.y.v[i]=y[i]-eye[1];dp.z.v[i]=z[i]-eye[2];
            dp2.x.v[i]=x[i]-shifted[0];dp2.y.v[i]=y[i]-shifted[1];dp2.z.v[i]=z[i]-shifted[2];
        }
        geo::ecology::Field f{},q{},angular{};
        geo::isles::settle(n,f,eye,dp);
        geo::isles::settle(n,q,shifted,dp2);
        geo::isles::settle(n,angular);
        for(int i=0;i<16;++i){
            float island[3]={};
            if(!geo::isles::Chart::living(x[i],y[i],z[i],island))continue;
            geo::ecology::Pools<double> exact{};
            const double w=island[1],green=island[0]/w;
            if(biosphere::islandCool){
                const double latitude=biosphere::latitude(x[i],y[i],z[i]);
                geo::isles::settleCool<double>(exact,green,w,latitude*latitude);
            }else geo::isles::settle<double>(exact,green,w);
            const double err=std::max(std::abs(f.tree().v[i]-exact.tree()),std::abs(f.shrubs().v[i]-exact.shrubs()));
            diff=std::max(diff,err);
            drift=std::max(drift,double(std::abs(f.tree().v[i]-q.tree().v[i])));
            total+=err;old+=std::abs(angular.tree().v[i]-exact.tree());
            if(green>0.01&&green<.99)sloping++;
            tested++;
        }
    }
    assert(tested>1000&&sloping>100);
    std::printf("rooted contacts %zu, transition %zu, max error %.9g, shifted %.9g, mean %.9g, unit-direction mean %.9g\n",
                tested,sloping,diff,drift,total/tested,old/tested);
    std::fflush(stdout);
    assert(diff<.001&&drift<.001);
    assert(total<old*.1);
}
