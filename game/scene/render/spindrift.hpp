#pragma once
// Inside loft::Air. Blowing snow starts at terrain sites. A saltating
// layer provides mass to the puffs and larger wind-driven aggregates.
    struct SnowLight {
        D fog{};
        double direct=1;
        double clearance=0;
        void init(const Frame& f){
            V n(f.up);
            V sky=f.dome?f.dome->ambient(n):V(.143f,.233f,.334f);
            V bounce=skylight::display(sky);
            D color{lane(bounce.x),lane(bounce.y),lane(bounce.z)};
            double day=smoothD((point(f.up).scalar(shadeworld::solar)+.126)*4.2);
            fog=color*.814+D{.147,.18,.216}*(.11+.89*day);
            direct=lane(skylight::direct(f,n,F(f.altitude),V(0)));
            clearance=f.clearance;
        }
    } snow;
    void spindrift(const Source& s,D origin,double cell,double fade){
        constexpr double gravity=8.18,rho=1.27;
        D up=s.up;
        auto air=transport::Wind::read(4,up,s.slope,cell,view.preciseTime());
        double speed=length(air.speed);
        double stress=.405*speed/(air.shear*std::log1p(1600/.0027));
        double loose=sample01(s.seed+41);
        double threshold=.201+.139*loose+.044*smoothD((air.moisture-.658)*3.);
        if(stress<=threshold)return;
        // Pomeroy / Gray saltation flux (kg m^-1 s^-1). The threshold
        // changes with the cohesion of the local bed and wetness.
        double salt=.68*rho*threshold*(stress*stress-threshold*threshold)/(gravity*stress);
        double supply=salt;
        // Erosion requires loose material. Airborne snow from an upwind
        // glacier can still cross bare ground after the local bed clears.
        if(glaciology::valid()){
            const auto bed=glaciology::sample(V(up.single()),view.preciseTime());
            double snowMass=lane(bed.snow),drift=lane(bed.drift);
            double looseCover=snowMass/(snowMass+.38);
            double carried=drift/(drift+.014);
            supply*=looseCover+(1.-looseCover)*carried;
        }
        double lift=.5*std::pow(1.37*stress,2)/gravity;
        const double z0=.05628*stress;
        const double profile=(.8412/.544)*std::pow(z0,-.544);
        D forward=air.speed.unit(),side=up.cross(forward);
        double ridge=s.slope.scalar(forward);
        double cross=s.slope.scalar(side);
        double exposure=.32+.76*smoothD(.516+1.79*ridge+1.01*std::abs(cross));
        // A shared advancing shear front, with an eddy scale set by the
        // surrounding landform. Phase is anchored in body coordinates.
        double front=.47+.353*std::sin((s.root.scalar({.267,-.968,.19})+8.78*view.preciseTime())*
                (shadeworld::tau/(11.83*std::sqrt(cell))))+
                .294*std::sin((s.root.scalar({-.39,.12,.713})-4.9*view.preciseTime())*
                (shadeworld::tau/(4.81*std::sqrt(cell))));
        double gust=.37+1.09*smoothD(front);
        double flux=s.strength*fade*exposure*supply*gust;
        if(flux<=0.)return;
        double daylight=driftMode()?0.:driftLight(s,cell);
        D albedo{.928,.983,1.};
        double reference=14.73*air.shear;
        double life=cell*1.24/reference;
        constexpr int packets=7;
        // A packet samples one saltation stream. Use a bed strip one
        // saltation diameter across and its actual residence time.
        // kg/(m s) * m * s * m^2/kg = projected area, using the same
        // 67 micrometre ice as the mobile bed in glacial.hpp.
        constexpr double grainRadius=67.e-6,section=11.91;
        constexpr double kernel=7./shadeworld::tau;
        double interval=life/packets;
        double streamArea=section*flux*(2.*lift)*interval;
        double epoch=view.preciseTime()*packets/life+73.638*sample01(s.seed+83);
        double serial=std::floor(epoch),phase=epoch-serial;
        ++vents;
        for(int i=0;i<packets;++i){
            unsigned tag=s.seed+uint32_t(int64_t(serial)-i)*0xa5da94fdu;
            auto rnd=[&](unsigned q){return sample01(tag+q);};
            double t=(i+phase)/packets;
            double age=t*life;
            double span=life*(.127+.189*rnd(2));
            double inertia=-span*std::expm1(-age/span);
            double drive=std::min(1.38*reference,speed)*(.727+.31*rnd(3));
            double distance=drive*(age-.52*inertia);
            double curling=(.38+.58*rnd(5))*std::sin((.67+.55*rnd(6))*t*4.7);
            constexpr double spread=.217;
            double drift=distance*(spread*(rnd(1)-.5)+.086*curling);
            // Pomeroy (1989), eqs 5-9. Above the saltation layer,
            // d(log density)/d(log z) = -.8412 z^(-.544), z in metres.
            // Neutral diffusion K = k u* z can reach order k u* age.
            // Integrate mass and vertical moments in log height. The
            // parcel radius is three standard deviations for loft's
            // compact kernel. Large cells can no longer throw snow up
            // a fixed fraction of their width in a horizontal wind.
            constexpr double h[12]={
                0.00921968287664038,0.0479413718147626,0.115048662902848,
                0.206341022856691,0.31608425050091,0.437383295744266,
                0.562616704255734,0.68391574949909,0.793658977143309,
                0.884951337097152,0.952058628185237,0.99078031712336,
            },w[12]={
                0.023587668193256,0.0534696629976594,0.0800391642716731,
                0.101583713361533,0.116746268269177,0.124573522906701,
                0.124573522906701,0.116746268269177,0.101583713361533,
                0.0800391642716731,0.0534696629976594,0.023587668193256,
            };
            const double extent=std::log1p(.405*stress*age/z0);
            double m0=0,m1=0,m2=0;
            for(int j=0;j<12;++j){
                const double u=h[j]*extent;
                const double z=z0*std::exp(u);
                const double dm=w[j]*z*std::exp(profile*std::expm1(-.544*u));
                m0+=dm;m1+=dm*z;m2+=dm*z*z;
            }
            const double mean=m1/m0;
            const double variance=std::max(0.,m2/m0-mean*mean);
            double terrain=std::clamp(ridge,-.221,.514)*distance/(1.+3.7*t);
            double vertical=terrain+mean;
            vertical+=air.vertical*inertia*.317;
            D center=origin+forward*distance+up*vertical+side*drift;
            double roll=std::clamp(ridge,-.24,.32)*(.64-.67*t)+(.136+.093*curling)*(1.-1.21*t);
            D tangent=forward+up*roll+side*(.143*curling);
            double radial=lift*lift+9.*variance;
            // The compact volume kernel has variance radius^2/9.
            // Packet transport over one interval adds travel^2/12.
            double travel=drive*(1.-.52*std::exp(-age/span))*interval;
            // The interval and lateral drift have independent uniform
            // offsets. Their product adds (travel*spread)^2/144 to the
            // crosswind variance. Share it over the two transverse
            // dimensions of this axisymmetric kernel (radius^2/9).
            double spreadDistance=travel*spread;
            double size=std::sqrt(radial+spreadDistance*spreadDistance/32.);
            double lengthwise=std::sqrt(size*size+.75*travel*travel);
            double area=streamArea*smoothD(t*10.4)*smoothD((1.-t)*3.27)*(1.-.624*t);
            // Three resolved chains detach from each fine stream.
            // Subtract their geometric area before drawing the veil.
            if(cell<=8.)for(int j=0;j<3;++j){
                double rise=lift*(.41+4.92*rnd(22+j))+.048*cell*rnd(25+j);
                double launch=std::sqrt(2*gravity*rise);
                double upper=launch*age-.5*gravity*age*age;
                if(upper<0)continue;
                double lateral=reference*(.2+.49*rnd(28+j));
                double across=(rnd(31+j)-.5)*.216*reference;
                D position=origin+forward*(age*lateral)+up*(upper+terrain)+side*(age*across);
                D velocity=forward*lateral+up*(launch-gravity*age)+side*across;
                // A strand one grain deep with half-length wire contains
                // wire/grainRadius grains, not a solid disk of radius wire.
                double wire=.0011+.00378*rnd(34+j);
                double radius2=wire*grainRadius;
                double projected=.5*shadeworld::tau*radius2*smoothD(upper/(.011+wire));
                projected=std::min(projected,area);
                area-=projected;
                D driftV=apparent(position,velocity,1./120.);
                double defocus=.00317*std::exp(-length(position)*2.8);
                double disk=std::sqrt(radius2+defocus*defocus);
                double streak=std::sqrt(disk*disk+.75*driftV.scalar(driftV)/(120.*120.));
                add(position,driftV,disk,streak,kernel*projected/(disk*streak),
                    albedo,snow.fog,daylight,0,0,0);
            }
            // Integral of (1-r^2)^(5/2) over a unit disk is 2*pi/7.
            // Air::cloud integrates the slanted path and clips at solids.
            double mass=kernel*area/(size*lengthwise);
            double fill=.91+.144*rnd(8)+.127*t;
            add(center,tangent,size,lengthwise,mass,albedo,snow.fog*fill,daylight,
                .981+1.13*rnd(9),rnd(12),t);
        }
    }
