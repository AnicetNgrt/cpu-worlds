#pragma once
// Included in peri::geo::showers. Incoming angles are measured along
// rays from the observer into the sky. Each droplet acts as an
// unresolved curved aperture with an isotropic azimuthal distribution.
struct WaterLens {
    // For an impact parameter u/r the pupil measure is d(u/r)^2.
    // Split each annulus into external reflection, transmission and
    // internal reflections, using Snell and unpolarized Fresnel weights.
    // A table row stores the visible fraction of the sky and its first
    // two projected moments. Only the optics are preintegrated.
    static constexpr int bins=192;
    struct Sample {
        double sky,vertical,along;
        Sample mix(Sample y,double a)const{
            return {sky+a*(y.sky-sky),vertical+a*(y.vertical-vertical),along+a*(y.along-along)};
        }
    };
    Sample sky[bins+1]{},bias[bins+1]{};
    double sun[bins+1]{};
    WaterLens(){
        constexpr double pi=3.14159265358979323846,n=1.333;
        constexpr int rays=192;
        auto annulus=[&](double angle,double weight,double sign=1.){
            double c=std::cos(angle),s=std::abs(std::sin(angle));
            // Integrate over azimuth where the sampled height
            // A + B*cos(phi) is positive. Other rays see the ground.
            for(int i=0;i<=bins;i++){
                double mu=2.*i/bins-1.,v=std::sqrt(std::max(0.,1.-mu*mu));
                double a=c*mu,b=s*v;
                if(a+b<=0)continue;
                double fraction=1.,forward=0.;
                if(a<b){
                    fraction=std::acos(std::clamp(-a/b,-1.,1.))/pi;
                    forward=std::sqrt(std::max(0.,1.-(a/b)*(a/b)))/pi;
                }
                auto& cell=sky[i];
                // A finite pixel can intercept the upper or lower part
                // of the pupil. The dipole term is the same integral with
                // an extra cos(phi), keeping zero mean across a drop.
                double square=.5*(fraction-(b>0?a/b*forward:0.));
                double gain=weight*sign;
                auto& edge=bias[i];
                edge.sky+=gain*forward;
                edge.vertical+=gain*(a*forward+b*square);
                edge.along+=gain*(c*forward-(v>0?s*mu*square/v:0.));
                cell.sky+=weight*fraction;
                cell.vertical+=weight*(a*fraction+b*forward);
                cell.along+=weight*(c*fraction-(v>0?s*mu*forward/v:0.));
            }
            // The incident stellar disc is blurred by a small spread
            // of transient surface slopes. Reflect the endpoint bins
            // so the angular quadrature conserves integrated power.
            double index=(c+1.)*(.5*bins);
            double radius=1.36+3.19*s;
            double normalizer=0.;
            auto kernel=[&](int i){
                double k=(index-i)/radius;
                double a=std::max(0.,1.-k*k);
                return a*a;
            };
            for(int i=int(index)-5;i<=int(index)+5;i++)normalizer+=kernel(i);
            for(int i=int(index)-5;i<=int(index)+5;i++){
                int k=i<0?-i:i>bins?2*bins-i:i;
                double factor=k==0||k==bins?2.:1.;
                sun[k]+=weight*kernel(i)*(factor*.25*bins/normalizer);
            }
        };
        for(int i=0;i<rays;i++){
            double r=std::sqrt((i+.5)/rays),a=std::asin(r),b=std::asin(r/n);
            double l=std::cos(a),m=std::cos(b);
            double rs=(l-n*m)/(l+n*m),rp=(n*l-m)/(n*l+m);
            double F=.5*(rs*rs+rp*rp);
            annulus(pi-2.*a,F/rays,-1.);
            double w=(1.-F)/rays;
            for(int order=0;order<7;order++){
                double angle=order*pi+2.*a-2.*(order+1.)*b;
                annulus(angle,order==6?w:w*(1.-F),std::sin(angle)<0?-1.:1.);
                w*=F;
                if(w<1.e-12)break;
            }
        }
    }
    inline Sample sample(double z,bool slope=false)const{
        double y=std::clamp((z+1.)*(.5*bins),0.,double(bins));
        auto i=std::min(bins-1,int(y));
        if(slope)return bias[i].mix(bias[i+1],y-i);
        return sky[i].mix(sky[i+1],y-i);
    }
    inline double phase(double z)const{
        double y=std::clamp((z+1.)*(.5*bins),0.,double(bins));
        auto i=std::min(bins-1,int(y));
        return sun[i]+(y-i)*(sun[i+1]-sun[i]);
    }
};
// Local, directionally varying illumination of one cell of drops.
// Six directions in each hemisphere measure the two-sided pressure
// column. Two additional rays retain both direct stellar paths.
struct DropLight {
    const WaterLens* lens=nullptr;
    P up{},east{},north{},star{},binary{};
    P horizon{},vertical{},right{},front{},floor{},solar{},amber{};
    P nadir{},bottomEast{},bottomNorth{};
    static inline P extract(V a,int i){return {a.x.v[i],a.y.v[i],a.z.v[i]};}
    static inline P square(P p){return {p.x*p.x,p.y*p.y,p.z*p.z};}
    static inline Vec encode(P p){
        auto v=[](double x){return float(std::sqrt(std::max(0.,x)));};
        return {v(p.x),v(p.y),v(p.z)};
    }
    void prepare(const Weather& air){
        static const WaterLens kernel;
        lens=&kernel;
        up=point(air.weather.up).norm();
        east=P{up.z,0,-up.x}.norm();north=up.cross(east);
        star=point(air.weather.primary).norm();
        binary=extract(sunlight(),0).norm();
        // Two Gauss ordinates times three azimuths. Keep their base
        // tied to the planet, never the moving frame of the camera.
        constexpr double low=.2113248654051871,high=1.-low;
        constexpr double dx[]={1.,-.5,-.5},dy[]={0.,.8660254037844386,-.8660254037844386};
        P dirs[8];
        for(int i=0;i<6;i++){
            double z=i<3?low:high,t=std::sqrt(1.-z*z);
            dirs[i]=up*z+east*(t*dx[i%3])+north*(t*dy[i%3]);
        }
        dirs[6]=up.dot(star)>.001?star:up;dirs[7]=up.dot(binary)>.001?binary:up;
        V d;
        for(int i=0;i<int(sizeof(F)/4);i++){
            auto sample=dirs[i&7].single();
            d.x.v[i]=sample.x;d.y.v[i]=sample.y;d.z.v[i]=sample.z;
        }
        const float R=air.R;
        V p=air.p;
        F t=-dot(p,d),r2=dot(p+d*t,p+d*t);
        const pelagic::Radial ray(R,air.altitude,t);
        F path=hi(0,ray.exit(air.outer,ray.root(air.outer,r2)));
        F end=hi(0,t+sqrtF(sq(R+air.air)-r2));
        V clouds(0);
        F trans=1,moment=0;
        pelagic::Medium column{R,air.tau,air.seconds,p,air.light,&air.eclipse,nimbus::Stack(air.seconds),air.pressure,air.altitude};
        column.column(d,0,path,F(.001f),clouds,trans,moment);
        V water=daylight::root(clouds*(1-trans));
        V sky=daylight::scatter(R,air.altitude,p,air.light,d,t,r2,0,end,1,0,
                          V(.007f,.012f,.026f),water,trans,moment,air.particles(p));
        auto a=ephemeris::sun();
        auto power=[&](P dir,double scale,int lane,bool second){
            double z=up.dot(dir);
            if(z<=.001)return P{};
            V clear=daylight::sun(10.f).light(air.altitude-.00779f,float(z),second);
            auto v=extract(clear,0)*(scale*trans.v[lane]*smoothf(.001f,.017f,float(z)));
            return second?P{v.x*1.33,v.y*.863,v.z*.527}:P{v.x,v.y*.944,v.z*.843};
        };
        solar=power(star,a.mainFlux,6,false);
        amber=power(binary,.112*a.amberFlux,7,true);
        // Ephemeris power already covers a mutual binary eclipse. The
        // drop also sees any intervening worlds or rings along its two
        // local rays. Apply spectral visibility once, in linear light.
        static const bool transit=[](){
            const char* p="1";
            return p&&std::atoi(p)==1;
        }();
        if(transit)if(auto* path=radiometry::AtmosphereTransit::get(air.seconds)){
            const auto beam=path->at(p);
            auto pass=[](P q,V t){return P{q.x*t.x.v[0],q.y*t.y.v[0],q.z*t.z.v[0]};};
            solar=pass(solar,beam.key);
            amber=pass(amber,beam.rim);
        }
        P lo{},hi{};
        for(int i=0;i<6;i++){
            auto rgb=square(extract(sky,i));
            if(i<3)lo=lo+rgb*(1./3.);
            else hi=hi+rgb*(1./3.);
            double z=i<3?low:high,weight=1./(3.*std::sqrt(1.-z*z));
            right=right+rgb*(dx[i%3]*weight);
            front=front+rgb*(dy[i%3]*weight);
        }
        vertical=(hi-lo)*(1./(high-low));
        horizon=lo-vertical*low;
        // A drop above snow sees a bright lower hemisphere. Over
        // water integrate the grazing reflection of the atmosphere
        // with a Fresnel-weighted two-point quadrature. The pigment
        // field is the same one as the ground and orbital passes.
        P irradiance=lo*low+hi*high+solar*std::max(0.,up.dot(star))+amber*std::max(0.,up.dot(binary));
        auto land=terrestrial::sample(V(up.single()));
        P albedo=square(extract(land.albedo,0));
        P returned{albedo.x*irradiance.x,albedo.y*irradiance.y,albedo.z*irradiance.z};
        auto fresnel=[](double z){
            double x=1.-z;
            return .0204+.9796*x*x*x*x*x;
        };
        P reflected=(lo*fresnel(low)+hi*fresnel(high))*.5;
        // A spectrally neutral diffuse component accounts for
        // small-breaking waves in the water return.
        reflected=reflected+irradiance*0.045;
        double dry=smoothf(-1.5f,3.8f,land.elevation.v[0]);
        floor=returned*dry+reflected*(1.-dry);

        // A drop within a storm often sees another cloud below, even
        // when there is a dark ocean beneath it. Trace the matching
        // lower hemisphere to the local mean receiving shell. Use the
        // rationalized chord for near-surface paths shorter than 1 m.
        float height=air.altitude-.00779f-1.e-6f*std::max(0.f,land.elevation.v[0]);
        if(height>0.f){
            V n(up.single());
            F cosine=dot(d,n);
            V down=sel(cosine>.20f,d-n*(2.f*cosine),-n);
            F pivot=-dot(p,down);
            F radius2=dot(p+down*pivot,p+down*pivot);
            float drop=height*(2.f*(R+air.altitude)-height);
            F stop=drop/(pivot+sqrtF(sq(pivot)-drop));
            V flux(0);
            F clear=1,center=0;
            column.column(down,0,stop,F(.001f),flux,clear,center);
            V veil=daylight::root(flux*(1.f-clear));
            V ground=daylight::scatter(R,air.altitude,p,air.light,down,pivot,radius2,
                0,stop,0,0,V(encode(floor)),veil,clear,center,air.particles(p));
            P nearHorizon{},nearNadir{};
            for(int i=0;i<6;i++){
                auto rgb=square(extract(ground,i));
                if(i<3)nearHorizon=nearHorizon+rgb*(1./3.);
                else nearNadir=nearNadir+rgb*(1./3.);
                double z=i<3?low:high,weight=1./(3.*std::sqrt(1.-z*z));
                bottomEast=bottomEast+rgb*(dx[i%3]*weight);
                bottomNorth=bottomNorth+rgb*(dy[i%3]*weight);
            }
            nadir=(nearNadir-nearHorizon)*(1./(high-low));
            floor=nearHorizon-nadir*low;
        }
    }
    inline Vec radiance(P view,double glint,float sparkle,bool snow,Vec& slope)const{
        double z=up.dot(view);
        auto q=lens->sample(z),ground=lens->sample(-z);
        const double e=east.dot(view),n=north.dot(view);
        P side=right*e+front*n,lower=bottomEast*e+bottomNorth*n;
        P ambient=horizon*q.sky+vertical*q.vertical+side*q.along;
        ambient=ambient+floor*ground.sky+nadir*ground.vertical+lower*ground.along;
        P direct=solar*lens->phase(star.dot(view))+amber*lens->phase(binary.dot(view));
        if(snow){
            P scattered=(horizon+floor+(vertical+nadir)*.5)*.5+(solar+amber)*.25;
            return encode(scattered*.844+direct*.092);
        }
        auto m=lens->sample(z,true),base=lens->sample(-z,true);
        P slopeSky=horizon*m.sky+vertical*m.vertical+side*m.along;
        slopeSky=slopeSky-(floor*base.sky+nadir*base.vertical+lower*base.along);
        slope=(slopeSky*1.2).single();
        // The entire angular sky illuminates a drop. Only the direct
        // stellar paths form a narrow caustic. The dipole above already
        // carries the directional contrast of the diffuse hemisphere.
        // Both unresolved factors have unit expectation over the pupil.
        double square=double(sparkle)*sparkle;
        double gain=.78+1.10*square*square;
        double focus=.65+1.75*glint*glint*glint*glint;
        return encode(ambient*gain+direct*focus);
    }
};
