#pragma once
#include "cylinder-projection.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <utility>
#include <vector>

namespace peri::civcitydraw::samples {
// Only a spatial index. A bound locates queries of the actual light
// source. It never supplies opacity, visibility, radiance or colour.
// All ordinates within one cell increase toward the camera's up axis.
struct Aperture {
    float x0=1,y0=1,x1=-1,y1=-1,half=std::numeric_limits<float>::max();
    bool valid()const{return x1>x0&&y1>y0;}
    void include(float l,float b,float r,float t,float radius){
        if(!(r>l&&t>b&&r>-.5f&&t>-.5f&&l<.5f&&b<.5f))return;
        x0=std::min(x0,std::max(-.5f,l));x1=std::max(x1,std::min(.5f,r));
        y0=std::min(y0,std::max(-.5f,b));y1=std::max(y1,std::min(.5f,t));
        half=std::min(half,radius);
    }
    // A wide, resolved source needs only the primary ray. Crossfade
    // the two quadratures, both tracing the native nearer surface.
    float weight()const{
        const float u=std::clamp(2.f-half,0.f,1.f);
        return u*u*(3.f-2.f*u);
    }
};

// An affine box projected through the pinhole. Vertices are normalized
// to the screen-space enclosing rectangle. Use that rectangle only to
// find the body. The polygon supplies the area and centroid.
struct Outline {
    struct P {
        double x,y;
        P operator-(P q)const{return {x-q.x,y-q.y};}
        double cross(P q)const{return x*q.y-y*q.x;}
    };
    float x[8]{},y[8]{};
    unsigned char face[3][4]{};
    unsigned char count=0;
    // The visible faces partition the true perspective silhouette.
    // Preserve each face even when the complete light fits inside one
    // pixel. Its projected area multiplies its own emitted radiance.
    void project(const P (&v)[8],const double* du,const double* dv,const double* dd){
        const double det=dd[0]*(du[1]*dv[2]-du[2]*dv[1])+
                         dd[1]*(du[2]*dv[0]-du[0]*dv[2])+
                         dd[2]*(du[0]*dv[1]-du[1]*dv[0]);
        for(int i=0;i<8;++i){x[i]=float(v[i].x);y[i]=float(v[i].y);}
        for(int i=0;i<3;++i){
            const int j=(i+1)%3,k=(i+2)%3;
            // Under orthographic projection either consistent handedness
            // partitions the same image. Perspective also fixes which
            // of the two opposite faces every physical ray first meets.
            for(int side:{-1,1}){
                const int a=side>0?1<<i:0,b=a|(1<<j),d=a|(1<<k),c=b|d;
                const double cross=(v[b]-v[a]).cross(v[d]-v[a]);
                if(!(cross*side*(det<0.?-1.:1.)<0.))continue;
                auto& f=face[count++];
                f[0]=a;f[1]=cross>0.?b:d;f[2]=c;f[3]=cross>0.?d:b;
                break;
            }
        }
    }
    bool inside(double u,double v)const{
        for(int k=0;k<count;++k){
            const auto& f=face[k];bool in=true;
            for(int e=0;e<4;++e){
                const int a=f[e],b=f[(e+1)%4];
                if((x[b]-x[a])*(v-y[a])<(y[b]-y[a])*(u-x[a])){in=false;break;}
            }
            if(in)return true;
        }
        return false;
    }
    template<class Part> Part piece(double u,double v,double w,double h,
                                    double l,double b,double r,double t,int which)const{
        P src[12],dst[12];int n=4;
        for(int i=0;i<n;++i){const int j=face[which][i];src[i]={u+w*x[j],v+h*y[j]};}
        for(int edge=0;edge<4&&n>=3;++edge){
            const auto distance=[&](P a){
                return edge==0?a.x-l:edge==1?r-a.x:edge==2?a.y-b:t-a.y;
            };
            P a=src[n-1];double p=distance(a);int k=0;
            for(int i=0;i<n;++i){
                const P z=src[i];const double q=distance(z);
                if((p<0&&q>0)||(p>0&&q<0)){
                    const double f=p/(p-q);
                    dst[k++]={a.x+(z.x-a.x)*f,a.y+(z.y-a.y)*f};
                }
                if(q>=0.)dst[k++]=z;
                a=z;p=q;
            }
            n=k;std::copy_n(dst,n,src);
        }
        if(n<3)return {};
        double area=0.,mx=0.,my=0.;
        for(int i=1;i+1<n;++i){
            const P a=src[i]-src[0],z=src[i+1]-src[0];
            const double f=a.cross(z);
            area+=f;mx+=f*(a.x+z.x);my+=f*(a.y+z.y);
        }
        if(!(area>0.))return {};
        return {std::clamp(src[0].x+mx/(3.*area),l,r),
                std::clamp(src[0].y+my/(3.*area),b,t),area*.5};
    }
};


// An affine image of a sphere in the camera tangent plane. A detector
// clips it to a rectangle. Transform the four edges into unit-disk
// space and integrate each straight chord or circular arc analytically.
// The first moment puts a real unoccluded ray inside every retained
// piece, even if a subpixel ellipsoid crosses a detector corner.
struct Ellipse {
    double x,y,w,h,rho;
    const Outline* hull=nullptr;
    const footprint::CylinderProjection* tube=nullptr;
    unsigned rate=1;
    float light=0;
    unsigned order=0;
    struct Part {double x=0,y=0,area=0;};
    bool round()const{return std::abs(rho)<1.;}
    bool inside(double u,double v)const{
        if(tube)return tube->inside((u-x)/w,(v-y)/h);
        if(hull)return hull->inside((u-x)/w,(v-y)/h);
        if(!round())return true;
        const double a=(u-x)/w,b=(v-y)/h;
        return a*a+b*b-2*rho*a*b<=1.-rho*rho;
    }
    Part piece(double l,double b,double r,double t,int which=0)const{
        if(!(r>l&&t>b&&w>0.&&h>0.))return {};
        if(tube){
            const auto part=tube->clipped((l-x)/w,(b-y)/h,(r-x)/w,(t-y)/h);
            if(!(part.area>0.))return {};
            const double a=x+w*part.first.x/part.area,c=y+h*part.first.y/part.area;
            if(!(a>=l&&a<=r&&c>=b&&c<=t))return {};
            return {a,c,part.area*w*h};
        }
        if(hull)return hull->piece<Part>(x,y,w,h,l,b,r,t,which);
        if(!round())return {(.5*(l+r)),(.5*(b+t)),(r-l)*(t-b)};
        const double k=std::sqrt(1.-rho*rho),jac=w*h*k;
        if(l<=x-w&&r>=x+w&&b<=y-h&&t>=y+h)
            return {x,y,3.14159265358979323846*jac};
        if(inside(l,b)&&inside(l,t)&&inside(r,b)&&inside(r,t))return {(.5*(l+r)),(.5*(b+t)),(r-l)*(t-b)};
        struct P {
            double u,v;
            double dot(P q)const{return u*q.u+v*q.v;}
            double cross(P q)const{return u*q.v-v*q.u;}
        };
        const auto turn=[&](double u,double v){
            const double a=(u-x)/w;
            return P{a,((v-y)/h-rho*a)/k};
        };
        const P corner[4]={turn(l,b),turn(r,b),turn(r,t),turn(l,t)};
        double area=0.,mx=0.,my=0.;
        for(int i=0;i<4;++i){
            const P a=corner[i],z=corner[(i+1)&3],d{z.u-a.u,z.v-a.v};
            const double length=d.dot(d),along=a.dot(d);
            if(!(length>0.))continue;
            // Equivalent to along² - length*(a.a-1), with better
            // conditioning when the line grazes the unit circle.
            const double det=length-a.cross(d)*a.cross(d);
            double split[4]{0.,0.,0.,1.};
            if(det>0.){
                const double sq=std::sqrt(det);
                split[1]=std::clamp((-along-sq)/length,0.,1.);
                split[2]=std::clamp((-along+sq)/length,0.,1.);
            }
            const auto at=[&](double u){return P{a.u+u*d.u,a.v+u*d.v};};
            for(int j=1;j<4;++j){
                if(!(split[j]>split[j-1]))continue;
                const P p=at(split[j-1]),q=at(split[j]),m=at(.5*(split[j-1]+split[j]));
                if(m.dot(m)<1.){
                    const double contribution=.5*p.cross(q);
                    area+=contribution;mx+=contribution*(p.u+q.u)/3.;my+=contribution*(p.v+q.v)/3.;
                }else{
                    area+=.5*std::atan2(p.cross(q),p.dot(q));
                    const double a0=1./std::sqrt(p.dot(p)),a1=1./std::sqrt(q.dot(q));
                    mx+=(q.v*a1-p.v*a0)/3.;my+=(p.u*a0-q.u*a1)/3.;
                }
            }
        }
        if(!(area>1e-13))return {};
        return {std::clamp(x+w*mx/area,l,r),std::clamp(y+h*(rho*mx+k*my)/area,b,t),area*jac};
    }
};


class Apertures {
    struct Cell : Aperture { unsigned first=0; };
    struct Fragment { float x,y,w,h,rho; unsigned previous,shape,rate; float light; bool left,above; };
    struct Tile { Cell cell[256]; };
    std::vector<Fragment> parts;
    std::vector<Outline> outlines;
    std::vector<footprint::CylinderProjection> cylinders;
    static constexpr unsigned Tube=1u<<31;
    // A diagonal filament can cross hundreds of rows without filling a
    // single pixel. Its projected support in the transverse direction,
    // rather than the width of its image-aligned box, controls resolution.
    struct Strip {
        double x=0,y=0,offset=0,radius=1.e30;
        void offer(double a,double b,double lo,double hi){
            const double n=std::sqrt(a*a+b*b);
            if(!(n>0.&&hi>=lo&&hi-lo<2.*radius*n))return;
            x=a/n;y=b/n;offset=(hi+lo)/(2.*n);radius=(hi-lo)/(2.*n);
        }
        // Principal direction of the shorter axis of a projected disk.
        template<class F> static void ellipse(double xx,double xy,double yy,const F& test){
            const double d=.5*std::atan2(-2*xy,yy-xx);
            test(std::cos(d),std::sin(d));
        }
        void disk(double rx,double ry,double rho){
            ellipse(rx*rx,rx*ry*rho,ry*ry,[&](double a,double b){
                const double u=a*rx,v=b*ry;
                const double r=std::hypot(u+rho*v,v*std::sqrt((1-rho)*(1+rho)));
                offer(a,b,-r,r);
            });
        }
        void box(const Outline::P (&p)[8]){
            for(int j=0;j<8;++j)for(int e:{1,2,4})if(!(j&e)){
                const auto edge=p[j|e]-p[j];
                double lo=edge.cross(p[0]),hi=lo;
                for(int i=1;i<8;++i){
                    const double h=edge.cross(p[i]);
                    lo=std::min(lo,h);hi=std::max(hi,h);
                }
                offer(-edge.y,edge.x,lo,hi);
            }
        }
        void shaft(const footprint::CylinderProjection& shape,double hx,double hy){
            // The common tangents and both projected end disks bound
            // the shaft, including an end-on view or an oblique rim.
            const auto test=[&](double a,double b){
                const double l=a*hx,m=b*hy;
                const auto at=[&](const auto& rim){
                    const double c=l*rim.centre.x+m*rim.centre.y;
                    const double r=std::hypot(l*rim.xx+m*rim.yx,m*rim.yy);
                    return std::pair<double,double>{c-r,c+r};
                };
                const auto lo=at(shape.lower),hi=shape.turn?at(shape.upper):lo;
                offer(a,b,std::min(lo.first,hi.first),std::max(lo.second,hi.second));
            };
            const auto rim=[&](const auto& s){
                const double a=hx*s.xx,b=hy*s.yx,c=hy*s.yy;
                ellipse(a*a,a*b,b*b+c*c,test);
            };
            rim(shape.lower);
            if(shape.turn){
                rim(shape.upper);
                for(const auto side:{shape.high0-shape.low0,shape.high1-shape.low1,
                                    shape.upper.centre-shape.lower.centre})
                    test(-hy*side.y,hx*side.x);
            }
        }
    };
    static constexpr unsigned Long=1u<<30;
    struct Line { double x,y,rx,ry,rho;unsigned shape; };
    std::vector<Line> lines;

    int grid,cols,rows,across;
    std::vector<std::unique_ptr<Tile>> tiles;
    size_t block(int x,int y)const{return size_t(y/16)*across+x/16;}
    static int within(int x,int y){return (y&15)*16+(x&15);}
    template<class F> void visit(double x,double y,double dx,double dy,F fn)const{
        if(!(dx>0.&&dy>0.&&x+dx>0.&&x-dx<cols&&y+dy>0.&&y-dy<rows))return;
        const int x0=int(std::floor(std::max(0.,x-dx))),x1=int(std::ceil(std::min(double(cols),x+dx)));
        const int y0=int(std::floor(std::max(0.,y-dy))),y1=int(std::ceil(std::min(double(rows),y+dy)));
        for(int j=y0;j<y1;++j)for(int i=x0;i<x1;++i)fn(i,j);
    }
public:
    Apertures(int w,int h,int subdivisions):
        grid(subdivisions),cols(w*grid),rows(h*grid),across((cols+15)/16){}
    bool empty()const{return tiles.empty();}
    void box(double u,double v,double scale,double distance,
             const double* du,const double* dv,const double* dd,double depth,unsigned rate=1,float light=0){
        double hx=0.,hy=0.;
        for(int j=0;j<3;++j){hx+=std::abs(du[j]);hy+=std::abs(dv[j]);}
        hx*=scale/(distance-depth);hy*=scale/(distance-depth);
        if(u+hx<=0||v+hy<=0||grid*(u-hx)>=cols||grid*(v-hy)>=rows)return;
        Outline::P corners[8];double l=hx,r=-hx,b=hy,t=-hy;
        for(int i=0;i<8;++i){
            const auto sum=[&](const double* q){
                return (i&1?q[0]:-q[0])+(i&2?q[1]:-q[1])+(i&4?q[2]:-q[2]);
            };
            const double f=scale/(distance+sum(dd));
            const double a=f*sum(du),c=f*sum(dv);
            corners[i]={a,c};l=std::min(l,a);r=std::max(r,a);b=std::min(b,c);t=std::max(t,c);
        }
        hx=(r-l)*.5;hy=(t-b)*.5;
        if(!(hx>0.&&hy>0.))return;
        const double x=(r+l)*.5,y=(t+b)*.5;
        for(auto& q:corners){q.x=(q.x-x)/hx;q.y=(q.y-y)/hy;}
        Outline poly;poly.project(corners,du,dv,dd);
        if(!poly.count)return;
        outlines.push_back(poly);
        add(u+x,v-y,hx,hy,2.,unsigned(outlines.size()),rate,light);
    }


    void tube(double u,double v,double hx,double hy,double scale,double distance,
              const double* du,const double* dv,const double* dd,unsigned rate=1,float light=0){
        if(!(hx>0.&&hy>0.))return;
        if(u+hx<=0||v+hy<=0||grid*(u-hx)>=cols||grid*(v-hy)>=rows)return;
        using Cylinder=footprint::CylinderProjection;
        const auto axis=[&](int i){return Cylinder::Axis{du[i]*scale/hx,dv[i]*scale/hy,dd[i]};};
        const Cylinder body({0.,0.,distance},axis(0),axis(1),axis(2));
        unsigned shape=0;
        if(body.valid){
            shape=Tube|unsigned(cylinders.size());
            cylinders.push_back(body);
        }
        add(u,v,hx,hy,2.,shape,rate,light);
    }
    Strip measure(double hx,double hy,double rho,unsigned shape)const{
        Strip strip;
        if(std::abs(rho)<1.)strip.disk(hx,hy,rho);
        else if(shape&Tube)strip.shaft(cylinders[shape^Tube],hx,hy);
        else if(shape){
            const auto& box=outlines[shape-1];
            Outline::P corners[8];
            for(int i=0;i<8;++i)corners[i]={hx*box.x[i],hy*box.y[i]};
            strip.box(corners);
        }
        return strip;
    }
    void add(double u,double v,double hx,double hy,double rho=2.,unsigned shape=0,unsigned rate=1,float light=0){
        // A source already narrower than a single index cell will be
        // sampled fully by every larger detector. Finer queries measure
        // its true transverse span on demand in at().
        const Strip strip=grid*std::min(hx,hy)>=1.?measure(hx,hy,rho,shape):Strip{};
        const double half=std::min({hx,hy,strip.radius});
        if(!(half<2.))return;
        const double x=grid*u,y=grid*v,dx=grid*hx,dy=grid*hy;
        const bool thin=std::min(hx,hy)>=1.&&strip.radius<std::min(hx,hy);
        if(thin){
            lines.push_back({x,y,dx,dy,rho,shape});
            shape=Long|unsigned(lines.size()-1);
        }
        const auto append=[&](int i,int j){
            if(tiles.empty())tiles.resize(size_t(across)*((rows+15)/16));
            auto& m=tiles[block(i,j)];
            if(!m)m=std::make_unique<Tile>();
            const float a=float(x-i-.5),b=float(j+.5-y),w=float(dx),h=float(dy);
            auto& cell=m->cell[within(i,j)];
            cell.include(a-w,b-h,a+w,b+h,float(grid*half));
            parts.push_back({a,b,w,h,float(rho),cell.first,shape,rate,light,x-dx<i,y-dy<j});
            cell.first=unsigned(parts.size());
        };
        if(!thin){visit(x,y,dx,dy,append);return;}
        // Clip the index to the narrow strip. This keeps memory linear
        // in the length, even for a wire slanting across the entire view.
        const auto bound=[](double q,int n){return int(std::clamp(q,0.,double(n)));};
        const int from=bound(std::floor(y-dy),rows),end=bound(std::ceil(y+dy),rows);
        const double pad=grid*strip.radius+.5*std::abs(strip.y)+
                         4.e-7*(dx+dy+1.);
        for(int j=from;j<end;++j){
            double l=x-dx,r=x+dx;
            const double mid=grid*strip.offset-strip.y*(y-j-.5);
            if(std::abs(strip.x)>1.e-14){
                const double centre=x+mid/strip.x,reach=pad/std::abs(strip.x);
                l=std::max(l,centre-reach);
                r=std::min(r,centre+reach);
            }else if(std::abs(mid)>pad+dx*std::abs(strip.x))continue;
            if(r>l){
                const int start=bound(std::floor(l),cols),last=bound(std::ceil(r),cols);
                for(int i=start;i<last;++i)append(i,j);
            }
        }
    }
    // Each clipped fragment belongs to its own detector cell. Integrate
    // disjoint luminous islands over their actual support rather than
    // spending a whole detector's light on a hit in one tiny rectangle.
    template<bool shapes=false,class Visit> void each(double u,double v,double span,const Visit& read)const{
        const double x=grid*u,y=grid*v,side=grid*span;
        unsigned first=Long;
        std::vector<unsigned> rest;
        visit(x,y,side*.5,side*.5,[&](int i,int j){
            const auto& m=tiles[block(i,j)];
            if(!m)return;
            const auto& cell=m->cell[within(i,j)];
            const float a=float(i+.5-x),c=float(y-j-.5),inv=float(1./side);
            for(unsigned k=cell.first;k;k=parts[k-1].previous){
                const auto& q=parts[k-1];
                if constexpr(shapes){
                    if(q.shape&Long){
                        // This shape has row-dependent support. A detector
                        // crossing index cells still owns it only once.
                        const auto index=q.shape^Long;
                        if(first==index)continue;
                        if(first==Long)first=index;
                        else{
                            if(std::find(rest.begin(),rest.end(),index)!=rest.end())continue;
                            rest.push_back(index);
                        }
                        const auto& p=lines[index];
                        const double h=(p.x-x)/side,ky=(y-p.y)/side;
                        const double w=p.rx/side,height=p.ry/side;
                        const double l=std::max(-.5,h-w),r=std::min(.5,h+w);
                        const double b=std::max(-.5,ky-height),t=std::min(.5,ky+height);
                        if(r>l&&t>b)
                            read(l,b,r,t,Ellipse{h,ky,w,height,p.rho,
                                 p.shape&&!(p.shape&Tube)?&outlines[p.shape-1]:nullptr,
                                 p.shape&Tube?&cylinders[p.shape^Tube]:nullptr,q.rate,q.light,k});
                        continue;
                    }
                    // The grid accelerates the search. If the detector
                    // straddles several cells, the first intersection of
                    // source and query owns the entire clipped ellipse.
                    // Grid refinement cannot split one light into many.
                    if((q.left&&i>std::max(0.,x-side*.5))||
                       (q.above&&j>std::max(0.,y-side*.5)))continue;
                    const float l=std::max(-.5f,(a+q.x-q.w)*inv),r=std::min(.5f,(a+q.x+q.w)*inv);
                    const float b=std::max(-.5f,(c+q.y-q.h)*inv),t=std::min(.5f,(c+q.y+q.h)*inv);
                    if(r>l&&t>b)
                        read(l,b,r,t,Ellipse{double(a+q.x)*inv,double(c+q.y)*inv,
                                            double(q.w)*inv,double(q.h)*inv,q.rho,
                                            q.shape&&!(q.shape&Tube)?&outlines[q.shape-1]:nullptr,
                                            q.shape&Tube?&cylinders[q.shape^Tube]:nullptr,q.rate,q.light,k});
                }else{
                    const float l=std::max(-.5f,(a+std::max(-.5f,q.x-q.w))*inv);
                    const float r=std::min(.5f,(a+std::min(+.5f,q.x+q.w))*inv);
                    const float b=std::max(-.5f,(c+std::max(-.5f,q.y-q.h))*inv);
                    const float t=std::min(.5f,(c+std::min(+.5f,q.y+q.h))*inv);
                    if(r>l&&t>b)read(l,b,r,t);
                }
            }
        });
    }
    template<class Sample> float sparse(double u,double v,double span,const Aperture& outer,const Sample& emit)const{
        if(tiles.empty()||!outer.valid()||!(span>0.))return 0.f;
        struct Point { double x,y,pitch,area;unsigned density=0;float light=0;unsigned order=0;int group=-1;double share=0.; };
        Point local[12];int n=0;std::vector<Point> spill;
        const auto add=[&](Ellipse::Part p,double weight,float light=0,unsigned order=0){
            if(!(p.area>0.&&weight>0.))return;
            const Point ray{p.x,p.y,p.area,p.area*weight,0,light,order};
            if(n<12)local[n]=ray;
            else{
                if(n==12)spill.insert(spill.end(),local,local+12);
                spill.push_back(ray);
            }
            ++n;
        };
        // Every clipped source contributes quadrature points. Resolution
        // changes the number and weight of the points, never their owner.
        int sources=0;
        each<true>(u,v,span,[&](double l,double b,double r,double t,const Ellipse& shape){
            ++sources;
            // A uniform source has one measure on the detector. The
            // projected faces of a convex solid do not overlap. Sum
            // their moments before asking for visibility at the centroid.
            if(!shape.rate){
                if(!shape.hull)add(shape.piece(l,b,r,t),1.,shape.light,shape.order);
                else{
                    Ellipse::Part sum;
                    for(int i=0;i<shape.hull->count;++i){
                        const auto face=shape.piece(l,b,r,t,i);
                        sum.x+=face.x*face.area;
                        sum.y+=face.y*face.area;
                        sum.area+=face.area;
                    }
                    if(sum.area>0.){
                        sum.x/=sum.area;
                        sum.y/=sum.area;
                        add(sum,1.,shape.light,shape.order);
                    }
                }
                return;
            }
            if(shape.rate>1){
                // Partition the source, not the output image. Refining a
                // camera can clip a cell but never shifts its sampling grid.
                const double sx=2.*shape.w/shape.rate,sy=2.*shape.h/shape.rate;
                const double x=shape.x-shape.w,y=shape.y-shape.h;
                const int n=int(shape.rate);
                const int a=std::clamp(int(std::floor((l-x)/sx)),0,n);
                const int b0=std::clamp(int(std::floor((b-y)/sy)),0,n);
                for(int j=b0;j<n&&y+j*sy<t;++j)for(int i=a;i<n&&x+i*sx<r;++i)
                    for(int face=0;face<(shape.hull?shape.hull->count:1);++face)
                        add(shape.piece(std::max(double(l),x+i*sx),std::max(double(b),y+j*sy),
                                        std::min(double(r),x+(i+1)*sx),std::min(double(t),y+(j+1)*sy),face),1.);
                return;
            }
            if(shape.hull){
                for(int face=0;face<shape.hull->count;++face)
                    add(shape.piece(l,b,r,t,face),1.);
                return;
            }
            const double extent=std::max(r-l,t-b);
            const double a=std::clamp(shape.round()?8.*extent-.5:2.*extent-1.,0.,1.);
            const double fine=a*a*(3.-2.*a);
            if(fine<1.)add(shape.piece(l,b,r,t),1.-fine);
            if(fine>0.){
                const double x=.5*(l+r),y=.5*(b+t);
                add(shape.piece(l,b,x,y),fine);add(shape.piece(x,b,r,y),fine);
                add(shape.piece(l,y,x,t),fine);add(shape.piece(x,y,r,t),fine);
            }
        });
        Point* rays=spill.empty()?local:spill.data();
        // Allocate coverage to only one layer at each detector location.
        // Overlapping proposals share a ray's weight. The ray returns the
        // real nearest material, including opaque surfaces in front.
        if(sources>1&&n){
            if(n>12)std::sort(rays,rays+n,[](const Point& a,const Point& b){return a.x<b.x;});
            each<true>(u,v,span,[&](double l,double b,double r,double t,const Ellipse& shape){
                const auto mark=[&](Point& p){p.density+=b<=p.y&&p.y<=t&&shape.inside(p.x,p.y);};
                if(n>12){
                    auto* p=std::lower_bound(rays,rays+n,l,[](const Point& a,double x){return a.x<x;});
                    while(p!=rays+n&&p->x<=r)mark(*p++);
                }else for(int i=0;i<n;++i)if(l<=rays[i].x&&rays[i].x<=r)mark(rays[i]);
            });
        }
        // Integrate an angular measure for each emitted radiance.
        // Every clipped source contributes its actual energy even when it
        // subtends a minute fraction of a detector.
        constexpr int subdivisions=16,degree=2,sectors=degree*degree;
        constexpr int perSector=subdivisions/sectors;
        struct Sector {double area=0.,seen=0.,integral=0.;};
        struct Group {
            float light;
            double area=0.,roots=0.,pool=0.,spread=0.;
            Sector lobe[sectors];
        };
        Group groups[8]{};
        int groupCount=0;
        const auto smooth=[](double t){t=std::clamp(t,0.,1.);return t*t*(3.-2.*t);};
        const auto measure=[](const Point& q){return q.area/std::max(q.density,1u);};
        // A smooth partition of unity localizes the visibility integral.
        // Spatial separation prevents a blind on one side of the detector
        // from turning off an unobstructed lamp at the other side.
        const auto partsOf=[&](const Point& q,double area,const auto& read){
            const auto part=[](double x){
                return std::clamp(degree*(x+.5)-.5,0.,double(degree-1));
            };
            const double x=part(q.x),y=part(q.y);
            const int i=std::min(int(x),degree-2),j=std::min(int(y),degree-2);
            const double dx=smooth(x-i),dy=smooth(y-j);
            const int k=i+j*degree;
            if(dy<1.){
                if(dx<1.)read(k,area*(1.-dx)*(1.-dy));
                if(dx>0.)read(k+1,area*dx*(1.-dy));
            }
            if(dy>0.){
                if(dx<1.)read(k+degree,area*(1.-dx)*dy);
                if(dx>0.)read(k+degree+1,area*dx*dy);
            }
        };
        // A patch whose own unoccluded response reaches a code value
        // gets a separate visibility test. A smooth shoulder protects the
        // transition and a zero or unknown profile remains fully traced.
        if(n>subdivisions)for(int i=0;i<n;++i){
            auto& q=rays[i];
            if(!(q.light>0.f))continue;
            const double area=measure(q),power=area*q.light;
            const double join=1.-smooth(512.*power-1.);
            if(!(join>0.))continue;
            int k=0;
            while(k<groupCount&&groups[k].light!=q.light)++k;
            if(k==groupCount){
                if(k==8)continue;
                groups[groupCount++].light=q.light;
            }
            q.group=k;q.share=join;
            auto& g=groups[k];
            g.area+=area*join;
            g.roots+=std::sqrt(area*join);
            partsOf(q,area*join,[&](int h,double w){g.lobe[h].area+=w;});
        }
        // The inverse concentration of the square roots of the clipped
        // areas counts equally sized sources exactly. The number varies
        // continuously as a light crosses the edge of a pixel.
        bool combined=false;
        for(int k=0;k<groupCount;++k){
            auto& g=groups[k];
            const double effective=g.roots*g.roots/g.area;
            g.pool=smooth((effective-subdivisions)/subdivisions);
            g.spread=1.0*std::sqrt(effective);
            combined|=g.pool>0.;
        }
        // Restore source order after the x sort for the overlap search.
        // All fragments of a single source are appended together, so even
        // the owner changing cells cannot reorder two lights as they move.
        if(combined)std::sort(rays,rays+n,[](const Point& a,const Point& b){
            return a.order<b.order;
        });
        for(int i=0;i<n;++i){
            const auto& q=rays[i];
            const double area=measure(q);
            double weight=area;
            if(q.group>=0){
                auto& g=groups[q.group];
                if(g.pool>0.){
                    double assigned=0.;
                    partsOf(q,q.share*area,[&](int k,double w){
                        if(!(w>0.))return;
                        auto& l=g.lobe[k];
                        // Integrate a smooth kernel over the clipped
                        // interval of a real light. These differences
                        // telescope to the true area of the sector.
                        l.seen+=w;
                        const double at=l.seen*perSector/l.area;
                        const double bin=std::floor(at);
                        const auto phase=[](int index){
                            int bits=0;
                            for(int m=1;m<subdivisions;m*=2,index/=2)bits=2*bits+(index&1);
                            return (bits+.5)/subdivisions;
                        }(k*perSector+int(bin));
                        const double centre=.5+(phase-.5)*(1.-1./g.spread);
                        const double acc=(bin+smooth(.5+(at-bin-centre)*g.spread))*l.area/perSector;
                        assigned+=acc-l.integral;
                        l.integral=acc;
                    });
                    weight+=g.pool*(assigned-q.share*weight);
                }
            }
            if(weight>0.)emit(float(q.x),float(q.y),float(q.pitch),float(weight));
        }
        return sources?1.f:0.f;
    }


    // Intersect a primary or child aperture with exactly the same support.
    // The local camera in an interplanetary view may not line up with the
    // detector grid. A query can span both sides of any cell boundary.
    Aperture at(double u,double v,double span)const{
        if(tiles.empty()||!(span>0.&&std::isfinite(span)))return {};
        const double x=grid*u,y=grid*v,side=grid*span;
        if(side==1.&&x>=0.&&x<cols&&y>=0.&&y<rows){
            const int i=int(x),j=int(y);
            const auto& m=tiles[block(i,j)];
            if(x==i+.5&&y==j+.5)return m?m->cell[within(i,j)]:Aperture{};
        }
        Aperture out;
        visit(x,y,side*.5,side*.5,[&](int i,int j){
            const auto& m=tiles[block(i,j)];
            if(!m)return;
            const auto& b=m->cell[within(i,j)];
            if(!b.valid())return;
            const float a=float(i+.5-x),c=float(y-j-.5),inv=float(1./side);
            float half=b.half;
            if(side<1.&&half>side){
                for(unsigned k=b.first;k&&half>side;k=parts[k-1].previous){
                    const auto& q=parts[k-1];
                    if(q.shape&Long||std::min(q.w,q.h)>=1.f)continue;
                    const auto strip=measure(q.w,q.h,q.rho,q.shape);
                    half=std::min(half,float(strip.radius));
                }
            }
            out.include((a+b.x0)*inv,(c+b.y0)*inv,(a+b.x1)*inv,(c+b.y1)*inv,half*inv);
        });
        return out;
    }
};
}
