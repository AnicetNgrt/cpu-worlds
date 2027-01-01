#include "../scene/render/city-apertures.hpp"
#include <cassert>
#include <cmath>
#include <limits>
#include <random>
using peri::civcitydraw::samples::Apertures;

int main(){
    const auto close=[](double a,double b){return std::abs(a-b)<1.e-5;};
    std::mt19937 engine(31);
    std::uniform_real_distribution<double> where(.1,.9),radius(.0001,.05);
    for(int grid:{1,2,4,8}){
        // A ray to the centre misses this emitter entirely. There is no
        // area outside its bounds, even if it is in a negative quadrant.
        Apertures index(32,32,grid);
        assert(!index.at(16.5,16.5,1).valid());
        index.add(16.2,16.7,.02,.03);
        const auto first=index.at(16.5,16.5,1.);
        assert(first.valid()&&close(first.x0,-.32)&&close(first.x1,-.28));
        assert(close(first.y0,-.23)&&close(first.y1,-.17)&&first.weight()==1.f);
        // Any omitted part of a clipped light remains empty in the child.
        assert(!index.at(16.625,16.625,.25).valid());
        auto child=index.at(16.2,16.7,.04);
        assert(child.valid()&&close(child.x0,-.5)&&close(child.y1,.5));
        assert(!index.at(16.2,16.7,0.).valid());
        assert(!index.at(16.2,16.7,std::numeric_limits<float>::quiet_NaN()).valid());
        // A real source in another quadrant changes both the parent and
        // its corresponding child and disappears again after removal.
        index.add(16.8,16.2,.04,.05);
        assert(close(index.at(16.5,16.5,1.).x1,.34));
        assert(index.at(16.75,16.25,.25).valid());
        index=Apertures(32,32,grid);
        assert(!index.at(16.75,16.25,.25).valid());
        for(int i=0;i<800;++i){
            const double x=15.+where(engine),y=15.+where(engine);
            const double w=radius(engine),h=radius(engine);
            Apertures field(32,32,grid);field.add(x,y,w,h);
            // Across a tile boundary, each subcell receives precisely its
            // intersected area. Area in all descendants closes at the root.
            for(int n:{1,2,4,8}){
                double area=0.;
                for(int yy=0;yy<n;++yy)for(int xx=0;xx<n;++xx){
                    const auto a=field.at(15.+(xx+.5)/n,15.+(yy+.5)/n,1./n);
                    if(a.valid())area+=(a.x1-a.x0)*(a.y1-a.y0)/(n*n);
                }
                assert(close(area,4*w*h));
            }
        }
        for(int copies:{1,2,3}){
            Apertures beacons(32,32,grid);
            for(int j=0;j<copies;++j){
                beacons.add(16.22,16.22,.005,.005);
                beacons.add(16.80,16.75,.005,.005);
            }
            const auto a=beacons.at(16.5,16.5,1.);
            double area=0.;
            const auto count=beacons.sparse(16.5,16.5,1.,a,
                [&](float,float,float,float w){area+=w;});
            assert(count>.999f&&std::abs(area-.0002)<1.e-7);
        }
        Apertures seam(32,32,grid);seam.add(16.,16.,.2,.2);
        for(double x:{15.5,16.5})for(double y:{15.5,16.5}){
            const auto one=seam.at(x,y,1.);
            assert(close((one.x1-one.x0)*(one.y1-one.y0),.04));
        }
    }
    using peri::civcitydraw::samples::Ellipse;
    constexpr double pi=3.14159265358979323846;
    // True centroids, area conservation and correlation through every
    // subdivision, including highly eccentric ellipses and tiny sources.
    std::uniform_real_distribution<double> phase(-.3,.3),shape(-.99,.99);
    for(int trial=0;trial<1024;++trial){
        const Ellipse e{phase(engine),phase(engine),3*radius(engine),3*radius(engine),shape(engine)};
        const double truth=pi*e.w*e.h*std::sqrt(1-e.rho*e.rho);
        for(int n:{1,2,4,8,16}){
            double area=0,mx=0,my=0;
            for(int j=0;j<n;++j)for(int i=0;i<n;++i){
                const double l=-.5+double(i)/n,b=-.5+double(j)/n;
                const auto p=e.piece(l,b,l+1./n,b+1./n);
                if(p.area<=0)continue;
                assert(e.inside(p.x,p.y)||p.area<truth*1e-8);
                assert(p.x>=l&&p.x<=l+1./n&&p.y>=b&&p.y<=b+1./n);
                area+=p.area;mx+=p.area*p.x;my+=p.area*p.y;
            }
            assert(std::abs(area-truth)<truth*1.e-9);
            assert(std::abs(mx/area-e.x)<1.e-8 && std::abs(my/area-e.y)<1.e-8);
        }
    }
    for(int grid:{1,2,4,8}){
        for(int repeats:{1,2,3}){
            Apertures index(32,32,grid);
            for(int i=0;i<repeats;++i)index.add(16.375,16.75,.143,.029,.55);
            const double truth=pi*.143*.029*std::sqrt(1-.55*.55);
            for(int n:{1,2,4,8}){
                double got=0;
                for(int j=0;j<n;++j)for(int i=0;i<n;++i){
                    const double u=16+(i+.5)/n,v=16+(j+.5)/n;
                    const auto box=index.at(u,v,1./n);
                    if(!box.valid())continue;
                    const float owns=index.sparse(u,v,1./n,box,
                        [&](float x,float y,float a,float w){
                            assert(x>=-.5f&&x<=.5f&&y>=-.5f&&y<=.5f&&a>0&&w>0);
                            got+=w/(n*n);
                        });
                    assert(owns==1.f);
                }
                assert(std::abs(got-truth)<2.e-6);
            }
        }
        Apertures crowd(32,32,grid);
        for(int i=0;i<300;++i)crowd.add(16.1+.002*i,16.12,.0002,.0002,.1);
        crowd.add(16.87,16.64,.015,.02,0.);
        double energy=0;
        const auto accepted=crowd.sparse(16.5,16.5,1.,crowd.at(16.5,16.5,1.),
            [&](float x,float y,float,float w){if(x>.3&&y<-.1)energy+=w;});
        assert(accepted==1.f&&std::abs(energy-pi*.015*.02)<1e-7);
    }

}
