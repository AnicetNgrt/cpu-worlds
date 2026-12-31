#pragma once
// The same compact ellipsoids used for the visible ejecta cast a
// filtered, directional shadow on the analytic terrain. No shadow data
// is shared between views. All inputs are in camera-relative metres.
struct Caster {
    Vec center,u,v,w;
    float low,high,limit,depth,su,sv;
};
struct Mark {
    Vec center,up,east,north,glow;
    float inverse,radius,phase,flux,age;
};
struct Exposure {
    struct Span {
        const Caster** first=nullptr;
        unsigned length=0;
        bool empty()const{return !length;}
        size_t size()const{return length;}
        auto begin()const{return first;}
        auto end()const{return length?first+length:first;}
    } dust;
    std::vector<const Mark*> marks;
};
struct Footprint {
    int x0,x1,y0,y1;
    // The projected convex hull of two spheres contains the entire
    // shadow interval and the solar penumbra through its cut-off plane.
    bool window(const Camera& view,D a,D b,double radius){
        D f=from(view.forward);
        double h=a.scalar(f),k=b.scalar(f);
        if(std::max(h,k)+radius<0.)return false;
        double lens=.5*view.h/view.tanHalf;
        auto support=[&](D axis,int size,int& lower,int& upper){
            double x=a.scalar(axis),y=b.scalar(axis);
            double edge=(.5*size+2.)/lens;
            double unit=radius*std::sqrt(1.+edge*edge);
            if(std::min(x-edge*h,y-edge*k)>unit||
               std::min(-x-edge*h,-y-edge*k)>unit)return false;
            lower=0;upper=size;
            if(std::min(h,k)<=radius)return true;
            auto wide=[&](double u,double z){
                double inv=lens/(z*z-radius*radius);
                double center=.5*size+z*u*inv;
                double spread=radius*inv*std::sqrt(u*u+z*z-radius*radius)+2.;
                return std::pair<double,double>(center-spread,center+spread);
            };
            auto l=wide(x,h),r=wide(y,k);
            double left=std::min(l.first,r.first);
            double right=std::max(l.second,r.second);
            if(right<0||left>size)return false;
            lower=int(std::max(0.,left));
            upper=int(std::min(double(size),right+1.));
            return true;
        };
        return support(from(view.right),view.w,x0,x1)&&support(from(view.up)*(-1.),view.h,y0,y1);
    }
};
struct Fallout {
    struct Cast {Caster data;Footprint span;};
    struct Trace {Mark data;Footprint span;};
    std::vector<Cast> shadows;
    std::vector<Trace> scars;
    bool empty()const{return shadows.empty()&&scars.empty();}
    void deposit(const Camera& c,D center,D up,double radius,double elapsed,
                 double phase,double amount,D emission){
        Footprint span;
        if(!span.window(c,center,center,3.717*radius))return;
        D right=up.cross(std::abs(up.y)<.861?D{0,1,0}:D{1,0,0}).unit();
        D side=up.cross(right);
        double turn=6.28318530718*phase;
        D tangent=right*std::cos(turn)+side*std::sin(turn);
        double sweep=std::min(3.6,.781+2.408*std::pow(elapsed,.517));
        double rim=std::min(1.24,std::pow(elapsed/.327,.291));
        Mark stain{center.single(),up.single(),tangent.single(),up.cross(tangent).single(),
                   emission.single(),float(1./radius),float(sweep),float(phase),float(amount),float(rim)};
        scars.push_back({stain,span});
    }
    void cast(const Camera& c,D center,D a,D b,D axis,double ra,double rb,double rc,
              double crossSection,double range){
        if(range<=0||crossSection<=0)return;
        D light=shadeworld::solar;
        double width=std::max({ra,rb,rc});
        D far=center-light*range;
        Footprint bounds;
        if(!bounds.window(c,center,far,width+.009*range))return;
        double z=magnitude(center);
        double prefilter=std::max(0.,z-range-width)*c.tanHalf/c.h;
        // Project the 3D quadratic into two principal axes on the
        // Sun's tangent plane. The third coordinate gives optical depth
        // between a receiver inside the cloud and the lit boundary.
        D x=a*(1./ra),y=b*(1./rb),w=axis*(1./rc);
        D beam{x.scalar(light),y.scalar(light),w.scalar(light)};
        double unit=1./magnitude(beam);
        beam=beam*unit;
        auto world=[&](D n){return x*n.x+y*n.y+w*n.z;};
        D right=beam.cross(std::abs(beam.y)<.81?D{0,1,0}:D{1,0,0}).unit();
        D u=world(right),v=world(beam.cross(right));
        double phi=.5*std::atan2(2*u.scalar(v),u.scalar(u)-v.scalar(v));
        double sn=std::sin(phi),cs=std::cos(phi);
        D across=u*cs+v*sn,along=v*cs-u*sn;
        double uu=across.scalar(across),vv=along.scalar(along);
        double density=crossSection*unit*(3.5/3.141592653589793)/(ra*rb*rc);
        double smooth=std::sqrt((1+uu*prefilter*prefilter)*(1+vv*prefilter*prefilter));
        if(density<0.00116*smooth)return;
        double edge=std::clamp((density/smooth-0.00116)/0.0016588,0.,1.);
        density*=edge*edge*(3.-2.*edge);
        double support=width+.009*range;
        double start=magnitude(center-light*std::clamp(center.scalar(light),0.,range));
        Caster q{center.single(),across.single(),along.single(),world(beam).single(),
                 float(start-support),float(std::max(z,magnitude(far))+support),float(1./range),
                 float(density),float(uu),float(vv)};
        shadows.push_back({q,bounds});
    }
};
[[gnu::noinline]] inline F eclipse(const Exposure& cast,V p,F range,F pixel){
    if(cast.dust.empty())return 1;
    F optical=0;
    V sun=key();
    for(const Caster* rec:cast.dust){
        const auto& d=*rec;
        auto overlap=(range>d.low)&(range<d.high);
        if(!any(overlap))continue;
        V offset=p-V(d.center);
        F flight=-dot(offset,sun);
        F fade=smooth(1,.714f,flight*d.limit);
        if(!any(fade>0))continue;
        F variance=sq(flight*.0054f)+sq(.647f*pixel);
        F au=1+d.su*variance,av=1+d.sv*variance;
        F area=au*av;
        F distance2=sq(dot(offset,V(d.u)))*av+sq(dot(offset,V(d.v)))*au;
        if(!any(distance2<area))continue;
        F edge=sat(1-distance2/area);
        F h=sqrtF(hi(.000001f,edge));
        F u=hi(-1,lo(1,dot(offset,V(d.w))/h));
        F section=.5f-u*(.9375f+sq(u)*(-.625f+.1875f*sq(u)));
        F tau=edge*edge*h*section;
        optical=optical+mask(tau*(d.depth*fade)/sqrtF(area),overlap);
    }
    return sq(sq(transmit(optical*.25f)));
}

// Temporary optical changes in the first few grain layers. Excavated
// material covers the substrate, then the return flow buries the melt.
// This affects albedo and radiance only. No opaque surface is displaced.
[[gnu::noinline]] inline V blanket(const Exposure& cast,V p,F width,F grain,V& stone,F& ejected){
    V emission(0);
    for(const Mark* rec:cast.marks){
        const auto& m=*rec;
        V dp=(p-V(m.center))*m.inverse;
        F extent=dot(dp,dp);
        F cone=width*m.inverse;
        F level=smooth(2.19f,.314f,cone)*smooth(13.47f,8.47f,extent)*m.flux;
        if(!any(level>0))continue;
        F x=dot(dp,V(m.east)),y=dot(dp,V(m.north));
        F dist=sqrtF(hi(.00001f,sq(x)+sq(y)));
        F inv=1/hi(.161f,dist);
        V spoke(x*inv,y*inv,m.phase);
        F ray=noise(spoke*4.716f)*smooth(.466f,.108f,cone*inv);
        F jets=ray+.561f*noise(spoke*12.361f)*smooth(.182f,.041f,cone*inv);
        F cover=smooth(.214f,-.169f,dist-m.radius+.328f*ray);
        F surface=noise(dp*V(2.62f,4.817f,3.924f))*smooth(.417f,.121f,cone);
        F roughness=surface+.418f*grain+.212f*ray;
        F u=dist+.114f*roughness;
        F glass=level*smooth(.976f,.391f,u/hi(.051f,m.age));
        F fresh=sat(.267f+.271f*x*inv+.67f*jets+.363f*roughness);
        F blanket=level*cover*smooth(.421f,.86f,u)*smooth(3.64f,.981f,u)*fresh;
        stone=stone*(1-glass*.284f);
        stone=mix(stone,V(.596f,.561f,.528f),.617f*blanket);
        ejected=sat(ejected+.427f*blanket);
        emission=emission+V(m.glow)*(glass*sq(sat(1-u))*(.937f+.271f*roughness));
    }
    return emission;
}
