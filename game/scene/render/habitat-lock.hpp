// The machinery uses the same dimensions, stop planes and world
// clock in an immutable urban lot, the camera and the contact module.
// Called inside peri::metropolis::tenancy.
struct QuayBank {
    static bool enabled(){
        static const bool result=[]{
            const char* p="1";
            return p&&std::atoi(p)>0;
        }();return result;
    }
    static constexpr double lower=.042,upper=.066;
    static constexpr double centre=1.7655,offset=1.456;
    static constexpr double rim=1.194,tongue=1.121;
    static constexpr double head=2.392,opening=2.309;
    static constexpr double inboard=.785,passage=1.756;
    static constexpr double west=9.027,clear=1.855,edge=10.015;
    static constexpr double room=.974,between=1.118;
    double rise;
    bool rail;
    double half;
    unsigned line;
    int end;
    double stroke()const{return rise+upper-lower;}
    double sweep()const{
        double h=stroke();
        // Quintic speed curve. Limit the peak speed, acceleration and
        // jerk independently so the highest lunar viaducts remain usable.
        auto speed=std::min(11.25,2.4+.84*std::sqrt(h));
        return std::max({1.875*h/speed,std::sqrt(5.77351*h/1.26),std::cbrt(60.*h/2.624)});
    }
    static constexpr double hold=7.85,drawTime=1.43,caution=1.26;
    static double blend(double t){
        t=std::clamp(t,0.,1.);return t*t*t*(10.+t*(6.*t-15.));
    }
    struct Beat {
        double floor,door[2],elapsed;
        int stop;
        double left;
        int downward=0;
    };
    Beat at(int side,double t)const{
        const double run=sweep(),interval=run+hold;
        auto seed=architecture::choice(line,347+5*int(rail)+end);
        auto u=std::fmod(t+double(seed>>8)*(2.*interval/16777216.)+(side<0?interval:0.),2.*interval);
        if(u<0.)u+=2.*interval;
        const int down=u>=interval;
        if(down)u-=interval;
        auto h=blend((u-hold)/run);
        Beat result{lower+(down?1.-h:h)*stroke(),{},u,u<=hold?down:-1,interval-u,down};
        if(result.stop>=0)result.door[down]=blend(std::min(u,hold-u)/drawTime);
        return result;
    }
    // X is along the bridge into the island, +Z is the outside.
    template<class Emit> void mobile(Emit&& shape,int side,const Beat& state,int grade)const{
        const auto level=state.floor;
        const double axis=half-offset;
        auto box=[&](int mat,double x,double y,double z,double w,double h,double d){
            shape(mat,Pt{x,y,(axis+z)*side},Pt{w,h,d});
        };
        // The birdcage surrounds a fully independent car. Pressure
        // partitions live outside the car's own moving envelope.
        auto door=[&](int k){
            double floor=k?rise+upper:lower;
            const double clear=state.door[k]*opening;
            double height=head-clear;
            double y=floor+clear+.5*height;
            bool axial=k&&rail;
            auto leaf=[&](int mat,double width,double d,double z,double y,double h){
                if(axial)box(mat,inboard-z,y,0,d,h,width);
                else box(mat,centre,y,rim+z,width,h,d);
            };
            leaf(gunmetal,passage,.056,0,y,height);
            if(grade>=2){
                // The relay illuminates a recessed indicator above
                // the aperture before the safety roller starts down.
                const bool present=state.stop==k;
                const bool warn=present&&state.elapsed>=hold-drawTime-caution;
                int signal=warn?warm:present&&clear>2.065?cool:bronze;
                double depth=axial?.267:.066;
                leaf(iron,1.598,.043,depth,floor+head+.099,.111);
                leaf(signal,1.451,.017,depth+.029,floor+head+.099,.056);
            }
            if(grade>=1){
                leaf(bronze,passage,.079,0,floor+clear+.037,.074);
                leaf(saffron,passage-.093,.011,.043,floor+clear+.044,.026);
                if(grade>=3){
                    // The linked slats roll up into the drum overhead.
                    for(double h=.287;h<height-.006;h+=.231)
                        leaf(iron,passage-.062,.081,0,floor+h+clear,.017);
                    // A continuous live countdown travels with the sill.
                    if(height>.602)leaf(cool,passage-.176,.018,-.036,floor+.158+clear,.013);
                }
            }
        };
        door(0);door(1);
        // The floor is 34 mm thick over a damped tray which parks flush
        // with the 42 mm island paving. A narrow pressure roof above it
        // never crosses the upper landing shoe.
        box(footway,centre,level-.017,0,1.832,.034,2.172);
        box(iron,centre,level+2.555,0,1.825,.151,2.169);
        // A 350 mm opal diffuser, mounted on a ribbed acoustic
        // cassette. The emitting face is 48 mm below the reflector.
        box(enameled,centre,level+2.464,0,1.326,.048,1.577);
        box(warm,centre,level+2.416,0,.35,.048,1.212);
        box(waterglass,centre,level+1.251,-1.059,1.827,2.494,.052);
        box(enameled,centre+.89,level+1.244,0,.052,2.50,2.136);
        if(!rail)box(iron,centre-.89,level+1.244,0,.052,2.50,2.136);
        if(grade<2)return;
        for(double turn:{-1.,1.}){
            // The outside side is always the street door.
            if(turn>0.){
                box(footway,centre+turn*.843,level+.038,0,.042,.076,2.117);
                box(bronze,centre+turn*.808,level+1.011,0,.036,.048,1.932);
                for(double u:{-.887,.887})
                    box(iron,centre+turn*.834,level+1.011,u,.069,.042,.048);
            }
            box(iron,centre+turn*.823,level+2.398,0,.076,.188,2.085);
            box(warm,centre+turn*.767,level+2.321,0,.041,.046,1.771);
        }
        box(iron,centre,level+.431,-1.036,1.777,.86,.059);
        box(bronze,centre,level+.993,-.934,1.471,.053,.048);
        for(double i:{-1.,1.})box(iron,centre+.461*i,level+.993,-.98,.036,.048,.075);
        if(grade<3)return;
        // A warm, removable acoustic back and bronze slide rails
        // on the unbroken vertical face, outside the two door swings.
        box(heartwood,centre,level+1.661,-1.024,1.711,1.521,.024);
        for(double direction:{-1.,1.}){
            box(bronze,centre+.644*direction,level+1.666,-1.009,.028,1.528,.011);
            box(iron,centre+.851*direction,level+1.289,-.982,.075,2.352,.083);
            box(bronze,centre+.33*direction,level+2.423,0,.049,.036,1.524);
        }
        // The small instrument gives actual time to the next landing,
        // updated from the same stroke law as the door safety relay.
        box(gunmetal,centre,level+1.621,-1.001,1.241,.439,.054);
        box(iron,centre,level+1.609,-.964,1.123,.367,.028);
        const int remaining=int(std::clamp(std::ceil(state.left),0.,99.));
        int ink=state.stop<0?cool:warm;
        if(grade>3){
            constexpr unsigned bits[]={63,6,91,79,102,109,125,7,127,111};
            auto face=[&](double u,double y,double w,double h,int m){
                box(m,centre-u*side,level+1.628+y,-.946,w,h,.017);
            };
            for(int j:{0,1}){
                const int digit=j?remaining%10:remaining/10;
                const double u=j?.188:-.056;
                for(int i=0;i<7;++i){
                    bool lit=bits[digit]&(1u<<i);
                    if(i==0||i==3||i==6)face(u,i==6?0.:i==0?.113:-.113,.113,.016,lit?ink:gunmetal);
                    else face(u+(i<=2?.066:-.066),i==1||i==5?.056:-.056,.017,.089,lit?ink:gunmetal);
                }
            }
            double direction=state.downward?-1.:1.;
            face(-.333,-.011*direction,.024,.193,ink);
            for(double s:{-1.,1.})for(int i=0;i<4;i++)
                face(-.333+s*(.013+.018*i),(.106-.021*i)*direction,.024,.027,ink);
            for(int j=0;j<5;j++)face(.366+j*.028,-.106,.013,.032,j==0?ink:bronze);
        }
        // A physically recessed gauge on the unbroken return wall.
        const double progress=std::clamp((level-lower)/stroke(),0.,1.);
        box(gunmetal,centre+.844,level+1.533,.242,.077,.762,.597);
        box(iron,centre+.804,level+1.573,.243,.015,.583,.523);
        box(enameled,centre+.785,level+1.563,.461,.018,.5,.026);
        box(saffron,centre+.771,level+1.327+.471*progress,.461,.016,.047,.064);
        for(int k=0;k<2;k++){
            const double mid=level+1.467+k*.187;
            box(k==state.stop?warm:bronze,centre+.791,mid,.103,.015,.101,.099);
            box(footway,centre+.791,mid,.278,.015,.033,.171);
        }
    }
    void moving(Kit& out,const Axes& axes,double t,unsigned grade)const{
        if(!grade)return;
        const auto keep=out.identity;
        out.identity=int(1+(architecture::choice(line,58+end)&32767u));
        for(int s:{-1,1}){
            auto state=at(s,t);
            mobile([&](int m,Pt p,Pt size){
                out.box(axes,m,p,size);
                out.parts.back().origin=m==warm&&size.y==.048&&size.x==.35?5925363.f:5300020.f;
            },s,state,int(grade));
        }
        out.identity=keep;
    }
};
