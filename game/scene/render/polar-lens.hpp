#pragma once
// Tangent-plane angular coverage for high magnification. This is the
// existing world-aligned octahedral chart on a finer dyadic grid. A
// camera chooses an arc. Every old knot remains at its old direction.
namespace peri::geo {
struct PolarLens {
    struct Axis {
        double x,y,z;
        Axis cross(const Axis& q)const{return {y*q.z-z*q.y,z*q.x-x*q.z,x*q.y-y*q.x};}
        double dot(Vec q)const{return x*q.x+y*q.y+z*q.z;}
        Axis operator-()const{return {-x,-y,-z};}
    };
    struct Line {
        float zero,dx,dy;
        inline F at(F x,float y)const{return (F(zero)+x*dx)+F(dy*y);}
        inline float at(float x,float y)const{return (zero+x*dx)+dy*y;}
    };
    int grid=0,base=0,pole=0,width=0,height=0;
    Line tx{},ty{},neg{},pos{};
    float lower=-1,upper=1,ceiling=1,arrival=1;
    // Two cameras with the same world strip need different screen
    // coordinates but exactly the same sampled land and illumination.
    bool sameArc(const PolarLens& q)const{
        return grid==q.grid&&(!grid||(base==q.base&&pole==q.pole&&
               lower==q.lower&&upper==q.upper&&ceiling==q.ceiling&&arrival==q.arrival));
    }
    bool operator==(const PolarLens& q)const{
        if(grid!=q.grid||arrival!=q.arrival)return false;
        if(!grid)return true;
        return lower==q.lower&&upper==q.upper&&ceiling==q.ceiling&&base==q.base&&pole==q.pole&&width==q.width&&height==q.height&&
            !std::memcmp(&tx,&q.tx,sizeof(Line))&&!std::memcmp(&ty,&q.ty,sizeof(Line))&&
            !std::memcmp(&neg,&q.neg,sizeof(Line))&&!std::memcmp(&pos,&q.pos,sizeof(Line));
    }
    static void axes(Vec n,Vec& a,Vec& b){
        const double x=n.x,y=n.y,z=n.z,side=x*x+y*y;
        const double inv=z>=0.?1./(1.+z):side>0.?(1.-z)/side:0.;
        a={float(1.-x*x*inv),float(-x*y*inv),-n.x};
        b={a.y,float(1.-y*y*inv),-n.y};
        if(side==0.&&z<0.)b.y=-1.f;
    }
    static PolarLens view(const Camera& c,Vec n,float seaProjection=0.f){
        if(!(c.tanHalf>0.f&&c.w>0&&c.h>0))return {};
        // Pelagos keeps the same radial ranks in the transmitted and
        // reflected charts. The other bodies have separate ladders.
        if(seaProjection>0.f?1024.*seaProjection>=1.:c.tanHalf>=.38f)return {};
        Vec a,b;axes(n,a,b);
        Axis normal{n.x,n.y,n.z},east{a.x,a.y,a.z},north{b.x,b.y,b.z};
        // The inverse of [a b n] keeps a near-pole chart centered even
        // if the stored float axes differ slightly from orthonormal.
        Axis u=north.cross(normal),v=normal.cross(east);
        double x=u.dot(c.forward),y=v.dot(c.forward);
        int p=std::abs(y)>std::abs(x)?(y<0?3:1):(x<0?2:0);
        Axis U=p==0?u:p==1?v:p==2?-u:-v;
        Axis V=p==0?v:p==1?-u:p==2?-v:u;
        const double scale=double(c.tanHalf)/c.h;
        double X[3]={U.dot(c.forward),U.dot(c.right)*scale,U.dot(c.up)*scale};
        double Y[3]={V.dot(c.forward),V.dot(c.right)*scale,V.dot(c.up)*scale};
        // A projected detector rectangle is affine before normalization.
        // On this forward half-plane, the extrema of y/x, and therefore
        // of y/(x+abs(y)), occur at its corners. Enlarge by one packet.
        double low=1.,high=-1.;
        for(int i:{-1,1})for(int j:{-1,1}){
            double h=i*(double(c.w)+32.),k=j*(double(c.h)+32.);
            double l=X[0]+X[1]*h+X[2]*k,t=Y[0]+Y[1]*h+Y[2]*k;
            if(!(l>1.e-7))return {};
            double q=t/(l+std::abs(t));
            low=std::min(low,q);high=std::max(high,q);
        }
        // Keep two neighbors on both sides. The cap still gives exact
        // float integers for every refined octahedral coordinate.
        int grid=512;
        double arrival=1.;
        if(seaProjection>0.f){
            // The bed filters already know the physical detector pitch.
            // A child spoke adds information only if it resolves that pitch
            // and its arc fits. Keep the whole detector cone in the forward
            // chart, also when the dominant pole changes at a diagonal.
            double cone=scale*std::hypot(double(c.w)+32.,double(c.h)+32.);
            double pitch=std::max(double(seaProjection),cone/(1024.*X[0]));
            while(grid<(1<<21)){
                double demand=(2*grid)*std::max(pitch,(high-low)/(grid==512?2016.:1040.));
                if(!(demand<1.))break;
                grid*=2;
                // Complete a refinement over half an octave. The parent
                // is consequently fully resolved before the next handoff.
                double t=std::min(1.,(1.-demand)/(1.-std::sqrt(.5)));
                arrival=t*t*(3.-2.*t);
            }
        }else while(grid<(1<<21)&&(high-low)*(2*grid)<=(grid==512?2016.:1040.))grid*=2;
        if(grid<1024)return {};
        // Snap the start of the arc, leaving enough room for both
        // translated interpolation endpoints at either extreme.
        const int stride=(high-low)*grid<=1040.?512:16;
        int first=int(std::floor(.5*(low+high)*grid/stride+.5))*stride-1024;
        PolarLens out;
        out.arrival=float(arrival);
        out.grid=grid;out.base=first;out.pole=p;out.width=c.w;out.height=c.h;
        out.tx={float(X[0]),float(X[1]),float(X[2])};
        out.ty={float(Y[0]),float(Y[1]),float(Y[2])};
        // Subtract the large absolute origin in double precision before
        // pixel interpolation. The resulting polynomials stay local.
        auto numerator=[&](int side){
            auto coeff=[&](int k){return float((grid-side*first)*Y[k]-first*X[k]);};
            return Line{coeff(0),coeff(1),coeff(2)};
        };
        out.neg=numerator(-1);out.pos=numerator(1);
        double radius=1.1*scale*std::hypot(double(c.w)+32.,double(c.h)+32.)+2.e-6;
        double axis=.5*radius*std::floor(2.*normal.dot(c.forward)/radius+.5);
        out.lower=float(std::max(-1.,axis-1.25*radius));
        out.upper=float(std::min(1.,axis+1.25*radius));
        // Enclose the rectangular detector in the vertical direction as
        // well as in azimuth. The broad chart still controls sampling.
        // Pad for packet ends, projection support and float normalization.
        const double halfW=(double(c.w)+32.)*scale,halfH=(double(c.h)+32.)*scale;
        auto inner=[](Vec l,Vec r){
            return double(l.x)*r.x+double(l.y)*r.y+double(l.z)*r.z;
        };
        const double f2=inner(c.forward,c.forward);
        const double flip=std::abs(inner(c.forward,c.right))*halfW+std::abs(inner(c.forward,c.up))*halfH;
        const double summit=normal.dot(c.forward)+std::abs(normal.dot(c.right))*halfW+std::abs(normal.dot(c.up))*halfH;
        const double top2=f2+2.*flip+inner(c.right,c.right)*halfW*halfW+inner(c.up,c.up)*halfH*halfH+
                          2.*std::abs(inner(c.right,c.up))*halfW*halfH;
        if(f2>.5&&f2-flip>.5&&top2<16.){
            const double bound=summit>=0.?summit*std::sqrt(f2)/(f2-flip):summit/std::sqrt(top2);
            out.ceiling=std::min(out.upper,float(std::ceil((bound+16.*scale+.0001)*2048.)/2048.));
        }
        return out;
    }
    inline float sample(int index)const{
        return float((pole*grid+base+index)&(4*grid-1))*(1.f/grid);
    }
    inline F global(F az)const{
        // A tiny negative turn can round to 1 after subtracting floor.
        // The last endpoint is spoke zero on this circular chart.
        F spoke=frac((az+float(pole*grid+base))*(.25f/grid))*2048.f;
        return sel(spoke<2048.f,spoke,F(0.f));
    }
    inline F columns(int left,int y)const{
        F lane;
        for(int i=0;i<int(sizeof(F)/sizeof(float));++i)lane.v[i]=float(2*i+1);
        F h=lane+F(2*left-width);
        float k=float(height-2*y-1);
        F u=tx.at(h,k),v=ty.at(h,k);
        return sel(v<0,neg.at(h,k),pos.at(h,k))/(u+absF(v));
    }
    inline float column(int x,int y)const{
        float h=float(2*x+1-width),k=float(height-2*y-1);
        float u=tx.at(h,k),v=ty.at(h,k);
        return (v<0?neg:pos).at(h,k)/(u+std::abs(v));
    }
};
}
