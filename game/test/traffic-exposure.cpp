// Standalone native traffic target. Uses the real fleet reader, detector,
// lighting and spatial index with an in-memory untagged fixture.
#include "traffic-draw.cpp"
#include <cassert>
#include <cstdio>

namespace tr=peri::traffic;
enum Change { Original, Repainted, Moved, Removed, Glowing };

static tr::Body model(Change change){
    const bool present=change!=Removed;
    std::stringstream file;
    file<<"craft 1 test 1 age .4 flies moon pieces "<<(2+present)<<"\n";
    file<<"rod 0 .30 .30 .30 0 1 -1 -.1 -.1 -1 .1 .1 .02 .02\n";
    file<<"rod 0 .30 .30 .30 0 2 1 -.1 -.1 1 .1 .1 .02 .02\n";
    if(present){
        const double y=change==Moved?.72:0.;
        file<<"rod "<<(change==Glowing?int(craft::Lamp):0)<<' '
            <<(change==Repainted?".1 .85 .1 ":".85 .1 .1 ")
            <<(change==Glowing?3.:0.)<<" 3 -.86 "<<y<<" 0 .86 "<<y<<" 0 .008 .008\n";
    }
    auto c=craft::Craft::read(file,"angular-test");
    assert(c.hairs.size()==size_t(2+present));
    return {std::move(c),{},1.42};
}

static std::vector<std::array<float,3>> frame(const tr::Body& hull,int diameter,int k,int factor){
    tr::Picture p{};
    const int size=2*int(std::max(3.,std::ceil(diameter/2.+2)))+1;
    p.cam.w=p.cam.h=size*factor;
    p.f={0,0,1};p.r={1,0,0};p.u={0,1,0};
    const double phase=(k+.5)*.24,theta=.8427+k*.193;
    p.cam.time=13.7+phase*.1;p.key[13]=p.cam.time;p.pixel=.00025/factor;
    const double co=std::cos(theta),si=std::sin(theta);
    tr::Seen s{};s.body=&hull;
    s.pose.right={co,0.,si};s.pose.ahead={-si*std::cos(.65),-std::sin(.65),co*std::cos(.65)};
    s.pose.up=s.pose.ahead.cross(s.pose.right).unit();
    s.up=s.pose.up;s.day=1;s.air=.8;s.soil={.14,.12,.1};
    s.light={tr::V3{-.2,.91,-.73}.unit(),{0,0,0},1.6,0,.005};
    const double dist=hull.reach/(diameter*.00025);
    s.mid={phase*.0005*dist,phase*phase*.0005*dist,dist};
    s.pose.at=s.mid;s.away=s.mid.size();
    s.support=tr::coverage::Support::sphere(s.mid.x,s.mid.y,s.mid.z,hull.reach,
                         .5/p.pixel,.5*(p.cam.w-1),.5*(p.cam.h-1));
    s.box={0,p.cam.w,0,p.cam.h};s.frequency=s.support.density();
    p.ship.push_back(s);p.index();
    std::vector<std::array<float,3>> output(size_t(p.cam.h)*p.cam.w);
    for(int y=0;y<p.cam.h;++y)for(int x=0;x<p.cam.w;++x){
        auto& rgb=output[size_t(y)*p.cam.w+x];float depth=1.e4;
        p.receiver(x,y,rgb[0],rgb[1],rgb[2],depth);
        for(float channel:rgb)assert(std::isfinite(channel));
    }
    return output;
}
int main(){
    // The projected area is that of an axial rectangle and both caps
    // together. Translating the detector must redistribute that energy.
    for(double a:{0.,.04,.35,.80,.999,1.})for(double radius:{.008,.34,1.6})
    for(double w:{.85,1.2,2.4})for(double phase:{.07,.38,.84}){
        const double h=2.*std::sqrt(1.-a*a);
        double area=0.;
        for(int i=-6;i<=6;++i)for(int j=-6;j<=6;++j){
            area+=w*w*craft::Craft::cylinder((i+phase)*w,(j+phase*.8)*w,radius,h,a,w);
        }
        const double integral=4.*radius*h+M_PI*a*radius*radius;
        assert(std::abs(area-integral)<1.e-10);
    }
    const auto base=model(Original),paint=model(Repainted),move=model(Moved),
               gone=model(Removed),lamp=model(Glowing),back=model(Original);
    for(int w:{1,4,16,40,96})for(int k=0;k<4;++k)for(int scale:{1,w<20?9:3}){
        auto before=frame(base,w,k,scale);
        for(const auto* change:{&paint,&move,&gone,&lamp})
            assert(frame(*change,w,k,scale)!=before);
        assert(frame(back,w,k,scale)==before);
    }
    std::puts("162 analytic areas and 40 moving exposures passed, including edits and restoration");
}
