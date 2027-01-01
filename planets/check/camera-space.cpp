// c++ -std=c++17 -O3 planets/check/camera-space.cpp -o /tmp/camera-space
#include "../../game/scene/render/camera-space.hpp"
#include <cassert>
#include <limits>
#include <initializer_list>

using namespace peri::camera_space;

static void check(Point a,Point b){
    // At most a tenth of a micrometre after a change of origin.
    assert(std::abs(a.x-b.x)<1.e-13);
    assert(std::abs(a.y-b.y)<1.e-13);
    assert(std::abs(a.z-b.z)<1.e-13);
}

int main(){
    for(int id=0;id<5;++id){
        const Vec origin=world[id].pos;
        const double radius=world[id].radius;
        for(double h:{1.699996,1.69999999,1.70000001,1.700004,2.80000001,30.00000001}){
            // A non-axial approach with subpixel residuals on all axes.
            const double r=radius+h;
            const Point eye{r*.48,r*.64,-r*.60},p{eye.x+origin.x,eye.y+origin.y,eye.z+origin.z};
            Camera c{};
            c.pos=p.packed();
            c.nearBody=id;
            c.nearEye[0]=eye.x;c.nearEye[1]=eye.y;c.nearEye[2]=eye.z;
            check(relative(c,id),eye);
            c.nearEye[0]=p.x;c.nearEye[1]=p.y;c.nearEye[2]=p.z;
            for(int chart:{-1,-16,-17,-18,-19,-20,-21}){
                c.nearBody=chart;
                check(sector(c),p);
                check(relative(c,id),eye);
                const Camera local=onBody(c,id);
                assert(local.nearBody==id);
                check(relative(local,id),eye);
            }
            const Point stored{c.pos.x,c.pos.y,c.pos.z};
            c.nearBody=5; // a station uses a local eye
            check(sector(c),stored);
            c.nearBody=-16;
            c.nearEye[2]+=1.; // stale position from a different chart
            check(sector(c),stored);
            c.nearEye[2]=std::numeric_limits<double>::quiet_NaN();
            check(sector(c),stored);
            c.nearBody=-1;
            for(auto& d:c.nearEye)d=0.; // old recording
            check(sector(c),stored);
        }
    }
}
