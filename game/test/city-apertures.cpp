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
    // Orthographic affine box. Its silhouette is a two-dimensional
    // zonotope, with area four times the sum of the generators' minors.
    for(int grid:{1,2,4,8})for(int j=0;j<300;++j){
        const double a[3]={radius(engine),-radius(engine),radius(engine)};
        const double b[3]={radius(engine),radius(engine),-radius(engine)};
        const double d[3]={};
        const double expected=4*(std::abs(a[0]*b[1]-a[1]*b[0])
                             +std::abs(a[0]*b[2]-a[2]*b[0])
                             +std::abs(a[1]*b[2]-a[2]*b[1]));
        const double x=12.+where(engine),y=8.+where(engine);
        Apertures m(32,32,grid);m.box(x,y,1.,1.,a,b,d,0.);
        double s=0.,u=0.,v=0.;
        for(int p=11;p<=13;++p)for(int q=7;q<=9;++q){
            const auto part=m.at(p+.5,q+.5,1.);
            m.sparse(p+.5,q+.5,1.,part,[&](float i,float k,float,float weight){
                s+=weight;u+=weight*(p+.5+i-x);v+=weight*(q+.5-k-y);
            });
        }
        assert(std::abs(s-expected)<1.e-7);
        assert(std::abs(u)+std::abs(v)<1.e-7);
    }

    using peri::civcitydraw::samples::Ellipse;
    constexpr double pi=3.14159265358979323846;
    // Thin at any orientation. A long diagonal crosses many cells and
    // both sides of index seams. Rotation, shift, shape and deletion must
    // all propagate to every enclosing detector.
    for(const int view:{0,1,2,3,4,5,6,7,8,9,10}){
        const double a=view*.161,b=std::cos(a),c=std::sin(a);
        const double x=16.+std::sin(view)*.163,y=16.+std::cos(view)*.7;
        for(int shape=0;shape<3;++shape)for(const int g:{1,8}){
            constexpr double h=8.4,r=.023;
            const double u[3]={-r*c,h*b,0},v[3]={r*b,h*c,0},d[3]={};
            const double w=std::hypot(u[0],u[1]),height=std::hypot(v[0],v[1]);
            Apertures index(32,32,g);
            if(shape==0)index.box(x,y,1.,1.,u,v,d,0.,0);
            if(shape==1)index.add(x,y,w,height,(u[0]*v[0]+u[1]*v[1])/(w*height),0,0);
            if(shape==2){
                const double depth[3]={0.,0.,r};
                index.tube(x,y,(std::abs(u[0])+std::abs(u[1]))/(1.-r/1000),
                               (std::abs(v[0])+std::abs(v[1]))/(1.-r/1000),
                           1000.,1000.,u,v,depth,0);
            }
            const double truth=(shape==1?pi:4.)*r*h;
            for(const int n:{1,3,5}){
                const double size=1./n;
                double power=0,mx=0,my=0;
                for(int i=-10*n;i<10*n;++i)for(int j=-10*n;j<10*n;++j){
                    const double px=16.+(i+.5)*size,py=16.+(j+.5)*size;
                    const auto aperture=index.at(px,py,size);
                    if(!aperture.valid())continue;
                    assert(aperture.weight()==1.f);
                    int count=0;
                    index.sparse(px,py,size,aperture,[&](float dx,float dy,float,float weight){
                        const double da=weight*size*size;
                        power+=da;mx+=(px-x+dx*size)*da;my+=(y-py+dy*size)*da;
                        ++count;
                    });
                    assert(count<=1);
                }
                assert(std::abs(power-truth)<truth*5.e-5);
                assert(std::abs(mx)+std::abs(my)<truth*2.e-4);
            }
            index=Apertures(32,32,g);
            assert(!index.at(x,y,1.).valid());
        }
    }
    // An independent support reference. Project both ends of a densely
    // tessellated physical cylinder and take the convex hull. Every
    // scale must give the same total emission and its first moment.
    for(int view=0;view<81;++view){
        const double a=view*.021,b=view*2.479,h=.26,r=.009;
        const double u[3]={-r*std::sin(b),h*std::sin(a)*std::cos(b),r*std::cos(a)*std::cos(b)};
        const double v[3]={r*std::cos(b),h*std::sin(a)*std::sin(b),r*std::cos(a)*std::sin(b)};
        const double d[3]={0,h*std::cos(a),-r*std::sin(a)};
        const double x=15.99+.07*std::sin(view),y=15.98+.09*std::cos(view);
        const double reach=std::hypot(d[0],d[2])+std::abs(d[1]);
        const auto half=[&](const double* q){return (std::hypot(q[0],q[2])+std::abs(q[1]))/(1.-reach);};
        struct P {double x,y;};
        std::vector<P> points,hull;
        for(int z:{-1,1})for(int i=0;i<1024;++i){
            const auto at=[&](const double* q){
                return std::cos(i*pi/512)*q[0]+z*q[1]+std::sin(i*pi/512)*q[2];
            };
            points.push_back({at(u)/(1+at(d)),at(v)/(1+at(d))});
        }
        std::sort(points.begin(),points.end(),[](P p,P q){return p.x!=q.x?p.x<q.x:p.y<q.y;});
        const auto cross=[](P p,P q){return p.x*q.y-p.y*q.x;};
        for(int side=0;side<2;++side){
            const auto left=hull.size();
            for(auto p:points){
                while(hull.size()>=left+2){
                    const P l=hull[hull.size()-2],m=hull.back();
                    if(cross({m.x-l.x,m.y-l.y},{p.x-m.x,p.y-m.y})>0.)break;
                    hull.pop_back();
                }
                hull.push_back(p);
            }
            hull.pop_back();
            std::reverse(points.begin(),points.end());
        }
        double truth=0,tx=0,ty=0;
        for(size_t j=0;j<hull.size();++j){
            const P l=hull[j],m=hull[(j+1)%hull.size()];
            const double area=.5*cross(l,m);
            truth+=area;tx+=area*(l.x+m.x)/3.;ty+=area*(l.y+m.y)/3.;
        }
        for(const int g:{1,4,8})for(const unsigned rate:{0u,1u,3u}){
            Apertures index(32,32,g);
            index.tube(x,y,half(u),half(v),1.,1.,u,v,d,rate);
            for(const int n:{1,2,4,8}){
                const double size=1./n;
                double power=0,mx=0,my=0;
                for(int i=-n;i<n;++i)for(int j=-n;j<n;++j){
                    const double px=16.+(i+.5)*size,py=16.+(j+.5)*size;
                    const auto aperture=index.at(px,py,size);
                    if(!aperture.valid())continue;
                    index.sparse(px,py,size,aperture,[&](float dx,float dy,float,float weight){
                        const double da=weight*size*size;
                        power+=da;mx+=(px-x+dx*size)*da;my+=(y-py+dy*size)*da;
                    });
                }
                assert(std::abs(power-truth)<truth*2.e-5+2.e-9);
                assert(std::abs(mx-tx)+std::abs(my-ty)<truth*1.e-5+2.e-9);
            }
        }
    }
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
        double energy=0,all=0;
        bool visited[300]{};
        const auto accepted=crowd.sparse(16.5,16.5,1.,crowd.at(16.5,16.5,1.),
            [&](float x,float y,float,float w){
                if(x>.3&&y<-.1)energy+=w;
                else{
                    const int j=int(std::lround((double(x)+.4)/.002));
                    assert(j>=0&&j<300);
                    visited[j]=true;
                    all+=w;
                }
            });
        for(bool seen:visited)assert(seen);
        assert(accepted==1.f&&std::abs(energy-pi*.015*.02)<1e-7);
        assert(std::abs(all-300*pi*.0002*.0002*std::sqrt(.99))<1e-7);
    }
    // The true scene contains 32 x 32 independent unoccluded disks, with
    // one socket empty. A new light of either kind in that socket must come
    // through every detector, also when the number of visibility queries is
    // much smaller than the number of contributing surfaces.
    for(const int grid:{1,2,4,8})for(const int n:{1,2,4,8}){
        const auto solve=[&](float edited,double reach,double shift){
            struct Disk {double x,y,r;float light;};
            std::vector<Disk> scene;
            Apertures index(32,32,grid);
            double exact=0.,area=0.;
            for(int j=0;j<32;++j)for(int i=0;i<32;++i){
                const bool changed=i==11&&j==19;
                const float light=changed?edited:31.25f;
                if(light==0.f)continue;
                const double r=changed?reach:.00013;
                const double u=16.+(i+.5)/32+(changed?shift:0.);
                const double v=16.+(j+.5)/32;
                scene.push_back({u,v,r,light});
                area+=pi*r*r;
                exact+=pi*r*r*light;
                index.add(u,v,r,r,0.,0,0,light);
            }
            double measured=0.,angular=0.,left=0.;
            int rays=0;
            for(int j=0;j<n;++j)for(int i=0;i<n;++i){
                const double u=16.+(i+.5)/n,v=16.+(j+.5)/n;
                const auto overlap=index.at(u,v,1./n);
                index.sparse(u,v,1./n,overlap,[&](float x,float y,float,float w){
                    assert(w>0.f);
                    const double px=u+x/n,py=v-y/n;
                    int hits=0;
                    for(const auto& disk:scene){
                        const double dx=px-disk.x,dy=py-disk.y;
                        if(dx*dx+dy*dy>=disk.r*disk.r)continue;
                        const double a=double(w)/(n*n);
                        angular+=a;
                        measured+=a*disk.light;
                        if(u<16.5)left+=a*disk.light;
                        ++hits;
                    }
                    assert(hits==1);
                    ++rays;
                });
            }
            assert(std::abs(measured-exact)<exact*2.e-6);
            assert(std::abs(angular-area)<area*2.e-6);
            if(n==1)assert(rays>0&&rays<128);
            return std::pair<double,double>(measured,left);
        };
        const auto vacant=solve(0.f,0.,0.);
        const auto added=solve(31.25f,.00013,0.);
        const auto bright=solve(750.f,.00013,0.);
        const auto wider=solve(750.f,.00023,0.);
        const auto moved=solve(750.f,.00023,.507);
        assert(vacant.first<added.first&&added.first<bright.first&&bright.first<wider.first);
        assert(std::abs(wider.first-moved.first)<wider.first*2.e-6);
        if(n>1)assert(wider.second>moved.second&&std::abs(vacant.second-moved.second)<vacant.first*2.e-6);
        assert(solve(0.f,0.,0.)==vacant);
    }
    // A row of partially screened lamps crosses the detector boundary.
    // The full reference traces every visible interval. A small motion
    // must not flip one stratum wholesale from shadow into light.
    for(const int grid:{1,4})for(const int count:{128,257,512,1024})
    for(const double separation:{.01,.25})for(int period:{2,13,137}){
        const double r=.2/count;
        double previous=0.;
        for(int k=0;k<=256;++k){
            const auto render=[&](float light){
                Apertures index(32,32,grid);
                const double pan=r*(2.*k/256.-1);
                for(int i=0;i<count;++i){
                    const bool upper=period==2?(i%2!=0):period==13?i%13<3:(i*73+9)%137<50;
                    const double x=16.+double(i)/count+pan;
                    index.add(x,16.5+(upper?-separation:separation),r,r,0.,0,0,light);
                }
                const auto aperture=index.at(16.5,16.5,1.);
                double total=0.,visible=0.;
                index.sparse(16.5,16.5,1.,aperture,[&](float,float y,float,float w){
                    assert(w>0.f);
                    if(y>0.f)visible+=w;
                    total+=w;
                });
                return std::pair<double,double>(total,visible);
            };
            const auto full=render(0.f),reduced=render(31.25f);
            assert(std::abs(full.first-reduced.first)<full.first*2.e-6);
            const double error=(reduced.second-full.second)/full.first;
            // Each of the two well-separated rows lies entirely in
            // its own sectors. Interlaced rows share visibility samples.
            if(separation>.2)assert(std::abs(error)<2.e-6);
            if(k)assert(std::abs(error-previous)<.002);
            previous=error;
        }
    }
}
