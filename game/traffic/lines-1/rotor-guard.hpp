// Included inside each craft namespace. The two physical screens lie in the
// local x,z plane at +/-H. A round wire projects to a band whose width in
// that plane grows with the inclination normal to the wire. The opening is
// the common clear area of both families, clipped to the actual rotor rim.
struct RotorGuard {
    double pitch,diameter;
    P tint;
    double rough,metal;
    void read(std::istream& line) {
        std::string tag;
        if(!(line>>tag))return;                  // original disc record
        if(tag!="mesh"||!(line>>pitch>>diameter)||
           !std::isfinite(pitch)||!(diameter>=0&&diameter<=pitch))
            throw std::runtime_error("invalid rotor mesh");
    }
    struct Bands {
        double period,width;
        // Width of the gaps from the centre of a wire to x, x >= 0.
        double gaps(double x)const {
            const double n=std::floor(x/period);
            return n*(period-width)+std::clamp(x-n*period-.5*width,0.,period-width);
        }
        double clear(double a,double b)const {
            return std::copysign(gaps(std::abs(b)),b)-std::copysign(gaps(std::abs(a)),a);
        }
        template<class F> void each(double a,double b,F take)const {
            if(!(width<period))return;
            for(double edge=std::floor(a/period)*period;edge<b;){
                const double end=edge+period;
                if(!(end>edge))break;
                const double lo=std::max(a,edge+width*.5),hi=std::min(b,end-width*.5);
                if(lo<hi)take(lo,hi);
                edge=end;
            }
        }
    };
    struct DiscArea {
        double r;
        double arc(double x)const {return std::sqrt(std::max(0.,(r-x)*(r+x)));}
        // Integral of sqrt(r*r-x*x)-low from a to b. Use the angle between
        // endpoints to avoid subtracting two nearly equal circular sectors.
        double cap(double a,double b,double low)const {
            const double za=arc(a),zb=arc(b);
            return .5*(b*zb-a*za+r*r*std::atan2(b*za-a*zb,a*b+za*zb))-low*(b-a);
        }
        double edge(double a,double b,double c,double d)const {
            const double left=std::clamp(arc(d),a,b),right=std::clamp(arc(c),left,b);
            return (left-a)*(d-c)+cap(left,right,c);
        }
        // Positive quadrant. Count all whole gaps at once. Only those that
        // intersect the arc need individual integrals, linear in perimeter.
        double wires(double a,double b,double c,double d,Bands x,Bands z)const {
            b=std::min(b,arc(c));
            if(!(a<b))return 0;
            const double full=std::clamp(arc(d),a,b);
            double covered=(full-a)*(d-c)-x.clear(a,full)*z.clear(c,d);
            if(full<b){
                covered+=cap(full,b,c);
                x.each(full,b,[&](double l,double h){
                    const double low=std::clamp(arc(h),c,d),high=std::clamp(arc(l),low,d);
                    covered-=(h-l)*z.clear(c,low);
                    z.each(low,high,[&](double u,double v){covered-=edge(l,h,u,v);});
                });
            }
            return covered;
        }
    };
    // A tangent detector of linear width foot in the plane normal to v.
    // The local-axis rectangle has the same area as its foreshortened
    // footprint, preserving the ratio of the two projected widths.
    struct Detector {
        double a,b,c,d,area,sx,sz;
        Detector(P x,P v,double foot) {
            const double y=std::abs(v.y);
            sx=std::sqrt(1+(v.x/v.y)*(v.x/v.y));
            sz=std::sqrt(1+(v.z/v.y)*(v.z/v.y));
            const double half=.5*foot/std::sqrt(y*sx*sz);
            a=x.x-half*sx;b=x.x+half*sx;c=x.z-half*sz;d=x.z+half*sz;
            area=(b-a)*(d-c);
        }
        template<class F> void quadrants(F f)const {
            for(int i:{-1,1})for(int j:{-1,1}){
                const double l=std::max(0.,i<0?-b:a),h=i<0?-a:b;
                const double u=std::max(0.,j<0?-d:c),w=j<0?-c:d;
                if(l<h&&u<w)f(l,h,u,w,i,j);
            }
        }
    };
    double cover(P x,P v,double radius,double foot)const {
        if(!(diameter>0&&radius>0&&std::abs(v.y)>0))return 0;
        const Detector q(x,v,foot);
        if(q.a>=radius||q.b<=-radius||q.c>=radius||q.d<=-radius)return 0;
        const Bands first{pitch,std::min(pitch,diameter*q.sx)},second{pitch,std::min(pitch,diameter*q.sz)};
        if(!(q.area>0))return x.x*x.x+x.z*x.z<=radius*radius&&
            (2*std::abs(std::remainder(x.x,pitch))<=first.width||
             2*std::abs(std::remainder(x.z,pitch))<=second.width);
        if(std::max(q.a*q.a,q.b*q.b)+std::max(q.c*q.c,q.d*q.d)<=radius*radius)
            return std::clamp(1-first.clear(q.a,q.b)*second.clear(q.c,q.d)/q.area,0.,1.);
        double blocked=0;
        q.quadrants([&](double a,double b,double c,double d,int,int){
            blocked+=DiscArea{radius}.wires(a,b,c,d,first,second);
        });
        return std::clamp(blocked/q.area,0.,1.);
    }
    template<class Add> void project(P q,P v,double radius,double halfHeight,
                                    double start,double end,double angle,Add add,double delta=0)const {
        if(!(diameter>0&&std::abs(v.y)>0))return;
        for(int side:{-1,1}){
            const double t=(side*halfHeight-q.y)/v.y;
            if(!(t>start&&t<end))continue;
            const double share=cover(q+v*t,v,radius,(t+delta)*angle);
            if(share>0)add(share,t);
        }
    }
};

// Resolve the same blade stations at every distance. Each annulus contributes
// its exact projected area. Inside it, integrate the varying pitch, shutter
// and paint in polar coordinates. The centre of a detector may miss the disc
// completely and still see a blade through a corner.
template<class Rotor,class Take>
inline void rotorBlades(const Rotor& g,P q,P v,double start,double end,double angle,Take take,double delta=0) {
    if(!(std::abs(v.y)>0))return;
    const double t=-q.y/v.y;
    if(!(t>start&&t<end))return;
    const P x=q+v*t;
    const RotorGuard::Detector box(x,v,(t+delta)*angle);
    const double r=g.at[3][0];
    if(box.a>=r||box.b<=-r||box.c>=r||box.d<=-r)return;
    const auto sample=[&](P p,double area){
        P face;
        const double share=g.cover(p,v,face);
        if(share>0)take(t,area,share,p,face);
    };
    if(!(box.area>0)){
        if(x.x||x.z)sample(x,1);
        return;
    }
    box.quadrants([&](double a,double b,double c,double d,int i,int j){
        const double near2=a*a+c*c,far2=b*b+d*d;
        for(int k=0;k<3;++k){
            const double lo=g.at[k][0],hi=g.at[k+1][0];
            if(!(lo<hi&&lo*lo<far2&&hi*hi>near2))continue;
            const double inside=lo*lo<=near2?0.:RotorGuard::DiscArea{lo}.edge(a,b,c,d);
            const double outside=hi*hi>=far2?(b-a)*(d-c):RotorGuard::DiscArea{hi}.edge(a,b,c,d);
            const double area=(outside-inside)/box.area;
            if(!(area>0))continue;
            // Min/max angle of the overlap, measured from the x axis.
            const double least=std::max({std::atan2(c,b),std::asin(c/hi),lo>b?std::acos(b/lo):0.});
            const double most=std::min({std::atan2(d,a),std::acos(a/hi),lo>d?std::asin(d/lo):M_PI*.5});
            if(!(least<most))continue;
            struct Sector {P dir;double mid,half,w;};
            Sector cells[3];int count=0;double sum=0;
            for(int m=-1;m<=1;++m){
                const double theta=(most+least)*.5+m*.3872983346207417*(most-least);
                const double u=std::cos(theta),w=std::sin(theta);
                const double l=std::max({lo,a/u,c/w}),h=std::min({hi,b/u,d/w});
                if(!(l<h))continue;
                const double mid=(l+h)*.5,half=(h-l)*.2886751345948129,wt=(h-l)*(m?5:8);
                cells[count++]={{i*u,0,j*w},mid,half,wt};
                sum+=2*mid*wt;
            }
            if(!(sum>0))continue;
            for(int m=0;m<count;++m)for(int side:{-1,1}){
                const auto& cell=cells[m];
                const double radius=cell.mid+side*cell.half;
                sample(cell.dir*radius,area*radius*cell.w/sum);
            }
        }
    });
}

template<class Rotor,class Expose,class Add>
inline void rotorImage(const Rotor& g,P q,P v,double start,double end,double angle,
                       Expose expose,double roughness,Add add,double delta=0) {
    double sum=0,t=0;
    P normal{},power{};
    rotorBlades(g,q,v,start,end,angle,[&](double range,double area,double share,P x,P face){
        P paint=g.tint*.92;
        const double weight=area*expose(share,x,paint);
        t=range;sum+=weight;
        power=power+paint*weight;
        normal=normal+face*(face.dot(v)>0?-weight:weight);
    },delta);
    if(sum>0)add(std::min(1.,sum),t,g.f.out(normal*(1/sum)),power*(1/sum),roughness,0);
    g.mesh.project(q,v,g.R,g.H,start,end,angle,[&](double share,double distance){
        add(share,distance,g.f.out(P{0,v.y>0?-1.:1.,0}),g.mesh.tint,g.mesh.rough,g.mesh.metal);
    },delta);
}

template<class Rotor>
inline double rotorClear(const Rotor& g,P q,P v,double start,double end,double angle) {
    double coverage=0;
    rotorBlades(g,q,v,start,end,angle,[&](double,double area,double share,P,P){coverage+=area*share;});
    double clear=std::max(0.,1-coverage);
    g.mesh.project(q,v,g.R,g.H,start,end,angle,[&](double share,double){clear*=1-share;});
    return clear;
}

// Include the complete rotating solid and both stationary screens in the
// standing craft's published extent. Tilted frames need all three axes.
template<class Rotors>
inline P rotorBound(P box,const Rotors& discs,double side) {
    for(const auto& g:discs){
        const auto axis=[&](double limit,double centre,double u,double v,double w){
            const double scale=std::hypot(u,w);
            double radius=scale*g.at[3][0];
            if(g.mesh.diameter>0)radius=std::max(radius,scale*g.R+std::abs(v*g.H));
            return side*std::max(side*limit,side*centre+radius);
        };
        const auto& f=g.f;
        box={axis(box.x,f.b.x,f.x.x,f.y.x,f.z.x),
             axis(box.y,f.b.y,f.x.y,f.y.y,f.z.y),
             axis(box.z,f.b.z,f.x.z,f.y.z,f.z.z)};
    }
    return box;
}
