#pragma once
// Local irradiance cache for a material point in an eruption column.
// Distances here are in metres, relative to the vent. The compact
// kernel is ellipsoidal. Transforming the solar ray to its unit sphere
// permits an exact optical integral to the outside of each cloudlet.
    struct SolarChord {
        D center,axis;
        D beam;
        double shift,scale,tau;
        void init(const Thermal& b,D light){
            center=b.center;
            axis=b.velocity.unit();
            shift=1./b.stretch-1.;
            scale=1./b.radius;
            beam=light+axis*shift*axis.scalar(light);
            double inverse=1./beacons::magnitude(beam);
            beam=beam*inverse;
            tau=b.density*inverse;
        }
        double optical(D p)const{
            D v=p-center;
            D s=(v+axis*(v.scalar(axis)*shift))*scale;
            double z=beam.scalar(s);
            double a=1.-s.scalar(s)+z*z;
            if(a<=0||(z>=0&&z*z>=a))return 0.;
            double chord=std::sqrt(a);
            double q=std::max(-1.,z/chord);
            return tau*(a*a*chord)*(.5-q*(.9375+q*q*(-.625+.1875*q*q)));
        }
    };
    struct Shadow {
        Vec linear,diagonal,product;
        float center;
        static inline double alpha(double depth){return 1./(1.+.5*depth);}
        static inline F value(F t){return sq(transmit(.5f/sat(hi(.003f,t))-.5f));}
        template<class Sample>
        void fit(Sample f,double h=.63){
            const double b=.5773502691896258*h;
            const double x=f({h,0,0}),y=f({0,h,0}),z=f({0,0,h});
            const double u=f({-h,0,0}),v=f({0,-h,0}),w=f({0,0,-h});
            const double p=f({b,b,b}),q=f({-b,b,b}),r=f({b,-b,b}),s=f({-b,-b,b});
            const double t=f({b,b,-b}),j=f({-b,b,-b}),k=f({b,-b,-b}),l=f({-b,-b,-b});
            const double o=f({});
            center=float(o);
            double norm=1./(8*b*b);
            product=(D{p-q-r+s+t-j-k+l,p+q-r-s-t-j+k+l,p-q+r-s-t+j-k+l}*norm).single();
            D diag{.5*(x+u)-o,.5*(y+v)-o,.5*(z+w)-o};
            // Blend two estimates on the surrounding sphere. The six
            // face and eight diagonal samples share their isotropic term.
            double m=((p+q+r+s+t+j+k+l)*.125-(x+y+z+u+v+w)/6.);
            diagonal=((diag+D{m,m,m}*.5714285714285714)*(1./(h*h))).single();
            D slope=D{x-u,y-v,z-w}*(.5/h);
            D outer=D{p-q+r-s+t-j+k-l,p+q-r-s+t+j-k-l,p+q+r+s-t-j-k-l}*(.125/b);
            linear=(slope*.42857142857142857+outer*.5714285714285714).single();
        }
        inline F at(V position)const{
            V comb=position*V(position.y,position.z,position.x);
            return value(center+dot(V(linear)+V(diagonal)*position,position)+dot(V(product),comb));
        }
    };
    struct Irradiance {
        Shadow shadow;
        Vec tint,beam,flash,melt;
        float gain=0,falloff=0,ember=0,near=0,dim=0;      // the glow of the open melt on the smoke above it
        float shift,invBeam,invRadius,cosTilt,sinTilt;
        float daylight,shutter;
        void illuminant(D p,D light){
            // Integrate Vesper's gas and aerosol scale heights toward
            // the star. Include curvature in grazing paths and allow
            // high ash to remain illuminated after local sunset.
            double r=beacons::magnitude(p);
            double z=r*1.e-6-planets[3][0],mu=p.scalar(light)/r;
            double dip=std::sqrt(std::max(0.,2*z/planets[3][0]));
            daylight=fade(float((mu+dip+.037)*13.07));
            double x=std::max(0.,z-.0079);
            double m=21.*std::exp(-90*x)/90.+48.*std::exp(-248*x)/248.;
            m+=69.*std::max(0.,.0079-z);
            double cosine=std::sqrt(std::max(0.,mu)*std::max(0.,mu)+.0018);
            double optical=m/cosine;
            tint=D{std::exp(-.331*optical),std::exp(-.447*optical),std::exp(-.52*optical)}.single();
        }
        // Clear air over water: molecules take the blue first, a thin haze all colours.
        void overSea(D p,D light){
            const double r=beacons::magnitude(p),R=planets[0][0]*1.e6,z=std::max(0.,r-R),mu=p.scalar(light)/r,dip=std::sqrt(std::max(0.,2*z/R));
            daylight=fade(float((mu+dip+.037)*13.07));
            const double way=1./(std::max(0.,mu)+.15*std::pow(std::max(.02,93.885-std::acos(std::clamp(mu,-1.,1.))*57.2958),-1.253)),air=std::exp(-z/8000.),haze=std::exp(-z/1500.);
            tint=D{std::exp(-.5*way*(.045*air+.045*haze)),std::exp(-.5*way*(.105*air+.05*haze)),std::exp(-.5*way*(.235*air+.055*haze))}.single();
        }
        template<class Sample>
        void init(const Thermal& a,D sun,float sky,Sample sample,double h=.63){
            D axis=a.velocity.unit();
            daylight=sky;
            shadow.fit([&](D s){
                D p=a.center+(s+axis*((a.stretch-1.)*s.scalar(axis)))*a.radius;
                return Shadow::alpha(sample(p));
            },h);
            shift=float(1./a.stretch-1.);
            D light=sun+axis*((1./a.stretch-1.)*sun.scalar(axis));
            beam=light.unit().single();
            invBeam=float(1./beacons::magnitude(light));
            invRadius=float(1./a.radius);
            shutter=float(beacons::magnitude(a.velocity)*0.008333333333333333/a.radius);
            double angle=(random(a.seed+7)-.5)*a.age/a.life*8.416;
            cosTilt=float(std::cos(angle));
            sinTilt=float(std::sin(angle));
        }
    };
    std::vector<Irradiance> lighting;
