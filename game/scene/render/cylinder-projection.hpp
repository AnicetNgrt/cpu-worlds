#pragma once
#include <algorithm>
#include <cmath>

namespace peri::footprint {
// Perspective silhouette of a finite shaft. The projection is the
// convex hull of two projected disks. Common tangents and their two
// chords partition it into a quadrilateral and two elliptical segments.
// Clipping those against a detector window integrates area and first
// moments. The returned centroid is inside the solid's projection.
struct CylinderProjection {
    struct Point {
        double x=0,y=0;
        Point operator+(Point b)const{return {x+b.x,y+b.y};}
        Point operator-(Point b)const{return {x-b.x,y-b.y};}
        Point operator*(double k)const{return {x*k,y*k};}
        double dot(Point b)const{return x*b.x+y*b.y;}
        double cross(Point b)const{return x*b.y-y*b.x;}
    };
    struct Moment {
        Point first{};
        double area=0.;
        void triangle(Point a,Point b){
            const double w=.5*a.cross(b);
            area+=w;first=first+(a+b)*(w/3.);
        }
        void sector(Point a,Point b){
            const double ra=std::sqrt(a.dot(a)),rb=std::sqrt(b.dot(b));
            if(!(ra>0.&&rb>0.))return;
            area+=.5*std::atan2(a.cross(b),a.dot(b));
            first=first+Point{b.y/rb-a.y/ra,a.x/ra-b.x/rb}*(1./3.);
        }
        // Integrate an oriented polygon edge against the unit disk.
        void disk(Point a,Point b){
            const auto v=b-a;
            const double len=v.dot(v),cross=a.cross(b),det=len-cross*cross;
            if(!(len>0.))return;
            if(!(det>0.))return sector(a,b);
            const double mid=-a.dot(v)/len,half=std::sqrt(det)/len;
            const double l=std::clamp(mid-half,0.,1.),r=std::clamp(mid+half,0.,1.);
            if(!(r>l))return sector(a,b);
            const Point left=a+v*l,right=a+v*r;
            if(l>0.)sector(a,left);
            triangle(left,right);
            if(r<1.)sector(right,b);
        }
        void positive(){if(area<0.){area=-area;first=first*(-1.);}}
    };
    struct Polygon {
        Point p[12];
        Polygon(double l,double b,double r,double t):p{{l,b},{r,b},{r,t},{l,t}}{}
        int n=4;
        void cut(Point a,Point b,double sign){
            if(!n)return;
            Point out[12];int m=0;
            const Point e=b-a;
            auto at=[&](Point c){return sign*e.cross(c-a);};
            Point prev=p[n-1];double before=at(prev);
            for(int j=0;j<n;++j){
                const Point now=p[j];const double after=at(now);
                if((before<0.&&after>0.)||(before>0.&&after<0.))
                    out[m++]=prev+(now-prev)*(before/(before-after));
                if(after>=0.)out[m++]=now;
                prev=now;before=after;
            }
            n=m;for(int j=0;j<n;++j)p[j]=out[j];
        }
        Moment surface()const{
            Moment m;
            for(int j=1;j+1<n;++j){
                const double w=.5*(p[j]-p[0]).cross(p[j+1]-p[0]);
                m.area+=w;m.first=m.first+(p[0]+p[j]+p[j+1])*(w/3.);
            }
            m.positive();return m;
        }
    };
    struct Axis {
        double x,y,z;
        Axis operator+(Axis b)const{return {x+b.x,y+b.y,z+b.z};}
        Axis operator-(Axis b)const{return {x-b.x,y-b.y,z-b.z};}
        Axis operator*(double k)const{return {x*k,y*k,z*k};}
        double dot(Axis b)const{return x*b.x+y*b.y+z*b.z;}
        Axis cross(Axis b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
        Point project()const{return {x/z,y/z};}
    };
    struct Rim {
        Point centre{};
        double xx=0.,yx=0.,yy=0.;
        bool make(Axis c,Axis u,Axis v){
            const double reach=std::hypot(u.z,v.z);
            if(!(c.z>reach))return false;
            const double inv=1./((c.z-reach)*(c.z+reach));
            const Point mid=c.project();
            const double x=u.x-mid.x*u.z,w=v.x-mid.x*v.z;
            const double y=u.y-mid.y*u.z,h=v.y-mid.y*v.z;
            const Point dc{-(x*u.z+w*v.z)*inv,-(y*u.z+h*v.z)*inv};
            centre=mid+dc;
            xx=std::sqrt((x*x+w*w)*inv+dc.x*dc.x);
            if(xx>0.){
                yx=((x*y+w*h)*inv+dc.x*dc.y)/xx;
                // The conic determinant avoids subtracting two nearly
                // equal second moments for almost edge-on end disks.
                yy=std::abs(c.dot(u.cross(v)))*inv*std::sqrt(inv)/xx;
            }
            return std::isfinite(xx+yx+yy+centre.x+centre.y);
        }
        bool inside(Point p)const{
            if(!(xx>0.&&yy>0.))return false;
            const double a=(p.x-centre.x)/xx,b=(p.y-centre.y-yx*a)/yy;
            return a*a+b*b<=1.;
        }
        // Classify the complete conic before clipping. A projected shaft
        // normally passes through a detector between its two ends.
        enum Relation { Away, Partial, Within };
        Relation compare(double l,double b,double r,double t)const{
            if(centre.x+xx<=l||centre.x-xx>=r)return Away;
            const double rise=std::sqrt(yx*yx+yy*yy);
            if(centre.y+rise<=b||centre.y-rise>=t)return Away;
            return centre.x-xx>=l&&centre.x+xx<=r&&centre.y-rise>=b&&centre.y+rise<=t?Within:Partial;
        }
        // Integral of the unit disk on the positive side of an oriented
        // chord. If the detector contains the rim there is only one cut.
        void segment(Moment& total,Point a,Point b,double sign)const{
            const Point edge=(b-a)*sign;
            const Point inward{edge.x*yx-edge.y*xx,edge.x*yy};
            const double length=std::sqrt(inward.dot(inward));
            const double jac=xx*yy;
            if(!(jac>0.))return;
            double area=3.14159265358979323846;
            Point first{};
            if(length>0.){
                const double c=-edge.cross(centre-a)/length;
                if(c>=1.)return;
                if(c> -1.){
                    const double h=std::sqrt((1.-c)*(1.+c));
                    area=std::acos(c)-c*h;
                    first=inward*((2./3.)*h*h*h/length);
                }
            }
            total.area+=jac*area;
            total.first=total.first+(centre*area+Point{xx*first.x,yx*first.x+yy*first.y})*jac;
        }
        void accumulate(Moment& total,const Polygon& region)const{
            if(region.n<3||!(xx>0.&&yy>0.))return;
            const auto inverse=[&](Point p){
                const double u=(p.x-centre.x)/xx;
                return Point{u,(p.y-centre.y-yx*u)/yy};
            };
            Moment m;
            Point prev=inverse(region.p[region.n-1]);
            for(int i=0;i<region.n;++i){
                const Point cur=inverse(region.p[i]);m.disk(prev,cur);prev=cur;
            }
            m.positive();
            const double jac=xx*yy;
            total.first=total.first+(centre*m.area+Point{xx*m.first.x,yx*m.first.x+yy*m.first.y})*jac;
            total.area+=m.area*jac;
        }
    };
    Rim lower{},upper{};
    Point low0{},low1{},high1{},high0{};
    double turn=0.;
    bool valid=false;
    // In the camera basis, x and z span the two transverse radii of
    // the middle disk and y points from the centre to the top disk.
    // Taper is (top radius - bottom radius) / (top radius + bottom radius).
    // Projected coordinates have unit focal length. An affine transform of
    // the same real shape, including a reflection, need not be orthogonal.
    CylinderProjection()=default;
    CylinderProjection(Axis at,Axis x,Axis y,Axis z,double taper=0.){
        if(!(std::abs(taper)<=1.))return;
        const double lo=1.-taper,hi=1.+taper;
        if(!lower.make(at-y,x*lo,z*lo)||!upper.make(at+y,x*hi,z*hi))return;
        // Express the camera position in the solid's own frame. For
        // a tangent at (u,w), the lateral plane is u X + w Z = 1+t Y.
        const double det=x.dot(y.cross(z));
        if(!(std::abs(det)>0.))return;
        const double U=-at.dot(y.cross(z)),V=-at.dot(z.cross(x)),W=-at.dot(x.cross(y));
        const double r2=U*U+W*W,k=det+taper*V;
        if(!(r2>k*k)){
            // Seen from within the extended cone, one end masks the other.
            if(upper.xx*upper.yy>lower.xx*lower.yy)lower=upper;
            valid=true;
            return;
        }
        const double s=std::sqrt(r2-k*k);
        const Axis e=x*((U*k-W*s)/r2)+z*((W*k+U*s)/r2);
        const Axis f=x*((U*k+W*s)/r2)+z*((W*k-U*s)/r2);
        low0=(at-y+e*lo).project();low1=(at-y+f*lo).project();
        high1=(at+y+f*hi).project();high0=(at+y+e*hi).project();
        turn=((low1-low0).cross(high1-low0)+(high1-low0).cross(high0-low0))>=0.?1.:-1.;
        valid=true;
    }
    bool inside(double x,double y)const{
        if(!valid)return false;
        const Point p{x,y};
        if(lower.inside(p))return true;
        if(!turn)return false;
        return upper.inside(p)||((low1-low0).cross(p-low0)*turn>=0.&&(high1-low1).cross(p-low1)*turn>=0.
            &&(high0-high1).cross(p-high1)*turn>=0.&&(low0-high0).cross(p-high0)*turn>=0.);
    }
    Moment clipped(double left,double bottom,double right,double top)const{
        Moment m;
        if(!valid||!(right>left&&top>bottom))return m;
        const auto lo=lower.compare(left,bottom,right,top);
        if(!turn){
            if(lo==Rim::Within)lower.segment(m,{},{},0.);
            else if(lo==Rim::Partial)lower.accumulate(m,Polygon(left,bottom,right,top));
            return m;
        }
        const auto hi=upper.compare(left,bottom,right,top);
        if(lo==Rim::Within&&hi==Rim::Within){
            const auto part=[&](Point a,Point b,Point c){
                const double w=.5*std::abs((b-a).cross(c-a));
                m.area+=w;m.first=m.first+(a+b+c)*(w/3.);
            };
            part(low0,low1,high1);
            part(low0,high1,high0);
        }else{
            Polygon middle(left,bottom,right,top);
            middle.cut(low0,low1,turn);middle.cut(low1,high1,turn);
            middle.cut(high1,high0,turn);middle.cut(high0,low0,turn);
            m=middle.surface();
            if(m.area>=(right-left)*(top-bottom))return m;
        }
        const auto cap=[&](const Rim& rim,Rim::Relation relation,Point a,Point b){
            if(relation==Rim::Within)rim.segment(m,a,b,-turn);
            else if(relation==Rim::Partial){
                Polygon polygon(left,bottom,right,top);
                polygon.cut(a,b,-turn);
                rim.accumulate(m,polygon);
            }
        };
        cap(lower,lo,low0,low1);
        cap(upper,hi,high1,high0);
        return m;
    }
    // In a detector aligned with the shaft the transverse axes already
    // are (k,0,-sn), (0,1,0). Those zeros eliminate the full 3D inverse
    // transform for each subpixel. The tangent condition is identical to
    // the general affine construction above, including the two apex cases.
    void aligned(double x,double y,double z,double sn,double k,double half,
                 double lo,double hi){
        const auto cap=[&](Rim& rim,double at,double r){
            const double X=x+at*sn,Z=z+at*k,b=r*sn;
            if(!(Z>b))return false;
            const double inv=1./((Z-b)*(Z+b));
            rim.centre={(X*Z+r*k*b)*inv,y*Z*inv};
            const double slope=k*Z+sn*X;
            rim.xx=std::abs(slope)*r*inv;
            rim.yx=(slope<0.?-1.:1.)*y*b*inv;
            rim.yy=r*std::sqrt(inv);
            return std::isfinite(rim.centre.x+rim.centre.y+rim.xx+rim.yx+rim.yy);
        };
        if(!cap(lower,-half,lo)||!cap(upper,half,hi))return;
        const double U=sn*z-k*x,W=-y,V=-sn*x-k*z;
        const double radius=.5*(lo+hi),g=radius+.5*(hi-lo)*(V/half);
        const double r2=U*U+W*W;
        if(!(r2>g*g)){
            if(upper.xx*upper.yy>lower.xx*lower.yy)lower=upper;
            valid=true;
            return;
        }
        const double h=std::sqrt(r2-g*g),a=g/r2,b=h/r2;
        const Point e{U*a-W*b,W*a+U*b},f{U*a+W*b,W*a-U*b};
        const auto project=[&](double at,double r,Point p){
            const double u=r*p.x,inv=1./(z+at*k-u*sn);
            return Point{(x+at*sn+u*k)*inv,(y+r*p.y)*inv};
        };
        low0=project(-half,lo,e);low1=project(-half,lo,f);
        high0=project(half,hi,e);high1=project(half,hi,f);
        turn=((low1-low0).cross(high1-low0)+(high1-low0).cross(high0-low0))>=0.?1.:-1.;
        valid=true;
    }
    template<class P> struct Beam {
        double share;
        P ray;
        bool precise;
    };
    template<class P> static Beam<P> section(P delta,P d,P axis,P across,double radius,
                  double h,double taper,double pixel,double from,double far){
        const auto centre=Beam<P>{1.,d,false};
        const auto empty=Beam<P>{0.,d,true};
        if(!(radius>0.&&h>0.&&pixel>0.)||std::abs(taper)>1.)return centre;
        const double norm=d.size();
        if(!(norm>0.))return empty;
        const P aim=d*(1./norm);
        const auto normal=aim.cross(axis);
        const double sn=normal.size(),k=std::clamp(axis.dot(aim),-1.,1.);
        const double z=delta.dot(aim),r=radius*(1.+std::abs(taper));
        const double depth=h*std::abs(k)+r*sn;
        if(z+depth<=from||z-depth>=far)return empty;
        if(std::abs(delta.dot(normal))>(r+.5*pixel*(z+depth))*sn)return empty;
        const P v=sn>1.e-12?normal*(1./sn):across;
        const P u=v.cross(aim);
        const double x=delta.dot(u),y=delta.dot(v);
        // Tighten the axis interval against a conservative detector cone.
        // Clipping here only removes portions outside the detector.
        double l=-h,b=h;
        const auto trim=[&](double value,double slope){
            if(slope>0.)l=std::max(l,-value/slope);
            else if(slope<0.)b=std::min(b,-value/slope);
            else if(value<0.)return false;
            return b>l;
        };
        const double half=.51*pixel,base=half*(z+r*sn)+r*std::abs(k);
        if(!trim(base-x,half*k-sn)||!trim(base+x,half*k+sn)
            ||!trim(half*(z+r*sn)+r-std::abs(y),half*k))return empty;
        const double offset=.5*(l+b),length=.5*(b-l);
        // Reparameterize by the radii at the two *clipped* ends.
        // This keeps an exact apex and cannot produce |taper| > 1
        // after rounding when the visible segment is extremely short.
        const double lo=std::max(0.,radius*(1.+taper*(l/h)));
        const double hi=std::max(0.,radius*(1.+taper*(b/h)));
        const double middle=.5*(lo+hi);
        if(!(middle>0.))return empty;
        CylinderProjection hull;
        hull.aligned(x+offset*sn,y,z+offset*k,sn,k,length,lo,hi);
        if(!hull.valid)return centre;
        const double p=.5*pixel;
        const auto m=hull.clipped(-p,-p,p,p);
        if(!(m.area>0.))return empty;
        const double a=m.area/(pixel*pixel);
        if(a>=1.-1.e-10)return centre;
        const auto shift=m.first*(1./m.area);
        if(!(std::abs(shift.x)<=p&&std::abs(shift.y)<=p))return empty;
        return {a,(aim+u*shift.x+v*shift.y).unit(),true};
    }
};
} // namespace peri::footprint
