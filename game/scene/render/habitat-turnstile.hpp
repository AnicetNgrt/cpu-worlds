// Upper side gallery over the wet margin. The public walk from
// the bridge reaches the two opposite lifts past the private turns.
inline void quayWing(Kit& out,const Axes& bank,double half,double rise,int side,
                     double grade,unsigned level,int body,int trim,int dark){
    using E=QuayBank;
    const auto rolled=bank.shift({0,rise,0}).roll(std::atan(grade));
    const auto top=bank.shift({0,rise,0});
    auto section=[&](const Axes& frame,double x,double length){
        const double edge=side*(half+2.087);
        out.box(frame,footway,{x,-.065,side*(half+.949)},{length,.262,2.351});
        out.box(frame,body,{x,.528,edge},{length,1.188,.132});
        if(level){
            out.box(frame,trim,{x,1.109,edge},{length,.092,.164});
            out.box(frame,dark,{x,-.222,side*(half+.957)},{length,.155,2.184});
            if(level>1){
                out.box(frame,iron,{x,.297,edge-side*.068},{length,.271,.067});
                out.box(frame,warm,{x,.426,edge-side*.114},{length-.058,.022,.027});
            }
        }
    };
    section(rolled,-.5*E::edge,E::edge+.034);
    section(top,1.559,3.151);
    auto cap=[&](const Axes& frame,double x){
        out.box(frame,body,{x,.523,side*(half+.918)},{.121,1.18,2.409});
        if(level)out.box(frame,trim,{x,1.103,side*(half+.918)},{.139,.093,2.463});
    };
    cap(rolled,-E::edge);cap(top,3.086);
    // The upper return turns the vertical working load back into
    // the bridge haunch. Its outer surface is not a walking surface.
    auto cantilever=rolled.shift({-.5*E::edge,0.,side*half});
    auto a=cantilever.yaw(side<0?pi:0.);
    out.loft(a,body,{-.753,0,-.741,.486*E::edge,.689,.167},
                  {1.845,0,-.321,.473*E::edge,.073,.021});
    if(level>1)out.box(top,trim,{1.581,-.183,side*(half+1.628)},{3.097,.41,.388});
}
inline void quayHouse(Kit& kit,const Axes& bank,const Parcel& lot,
                const Demand& use,int end,bool train,double half,
                double rise,double grade){
    using E=QuayBank;
    Booth foot(kit,bank,lot,5137+(end>0),station,use);
    foot.sealed=lot.world!=0;
    const BlockClimate climate(bank,lot,use);
    const bool wet=climate.method==BlockClimate::coast;
    const bool clay=climate.method==BlockClimate::clay;
    const int body=clay?(lot.world?rust:brick):wet?(lot.world?iron:patina):limestone;
    const int trim=clay?bronze:wet?enameled:lot.world?bronze:heartwood;
    const int weather=lot.world?gunmetal:bronze;
    const auto level=lot.detail;
    const double tip=rise+3.027+.384*climate.head,axis=half-E::offset;
    terminus(foot,climate,train,half,rise,body,trim,weather);
    // The original monolithic pier is cut through twice. The narrow
    // full-depth bearing between hoists takes the load of both motors.
    foot.fold(body,{-.949,-.938,0.,1.723,half-.526,.258},
                   {rise-1.42,-.95,0.,1.716,half-.484,.186});
    foot.fold(foot.dark,{rise-1.61,-2.36,0.,3.111,half-.419,.15},
                       {rise-.561,-2.76,0.,3.489,half-.426,.131});
    const double band=axis-1.139;
    foot.box(foot.dark,{1.865,.5*(tip-.884),0},{2.418,tip+.884,2.*band});
    foot.box(body,{2.919,.5*(tip-.894),0},{.302,tip+.894,2.*half-.029});
    foot.box(foot.dark,{1.947,rise+2.849,0},{2.554,.347,2.*half+.046});
    foot.fold(body,{rise+2.964,1.982,0.,1.458,half+.154,.297},
                   {tip+.576,2.111,0.,1.178,half-.091,.377});
    if(level){
        foot.box(trim,{3.119,.5*(rise+1.386+rise-1.458),0.},{.172,2.883,2.*half-.201});
        foot.box(foot.dark,{3.205,rise+.957,0.},{.027,.761,2.*half-1.376});
        if(level>1)foot.box(foot.lit,{3.234,rise+.656,0.},{.041,.033,2.*half-1.531});
    }
    for(int sign:{-1,1}){
        double s=double(sign);
        double lo=E::lower,hi=rise+E::upper;
        // Front edges at x=0.85 and x=2.686 stay clear of both
        // travel and platform. Main rolling blinds are separate actors.
        auto panel=[&](int mat,double x,double y,double z,double w,double h,double d){
            if(w>.001&&h>.001&&d>.001)foot.box(mat,{x,y,(axis+z)*s},{w,h,d});
        };
        auto vertical=[&](int mat,double x,double z,double w,double d,double a,double b){
            panel(mat,x,.5*(a+b),z,w,b-a,d);
        };
        vertical(iron,2.738,.011,.061,2.458,-.06,hi+2.773);
        vertical(foot.dark,1.752,-1.131,2.008,.076,-.073,hi+2.777);
        // Long shaft window facing the tideway. Its internal lining
        // keeps the cabin sealed between the two independent entrance bays.
        vertical(waterglass,E::centre,1.197,1.914,.087,lo+E::head,
                 train?hi+E::head:hi);
        kit.parts.back().origin=colonies::pressureTag;
        // Split the bowed seal at the pressure bearings. The same
        // width remains when the observer passes from the street into
        // the cabin. Only the safely recessed mullions interrupt light.
        if(level){
            const auto floor=lo+E::head,roof=train?hi+E::head:hi;
            const int bays=std::max(1,int(std::ceil((roof-floor)/3.48)));
            for(int i=1;i<bays;i++){
                double centre=floor+(roof-floor)*double(i)/bays;
                panel(trim,E::centre,centre,1.231,1.843,.046,.128);
            }
        }
        vertical(iron,E::centre,1.187,2.113,.113,hi+E::head,hi+2.827);
        vertical(foot.dark,.782,0,.116,2.482,-.17,train?hi:hi+2.764);
        for(double x:{.799,2.737})
            vertical(body,x,1.247,.157,.316,-.721,hi+2.806);
        // The level landing lip aligns exactly with the car's floor.
        panel(footway,E::centre,lo-.019,1.259,1.871,.038,.378);
        if(train){
            // Train-side exit opens onto the rolled track-side pavement,
            // not into the path of a through-running vehicle.
            panel(footway,.417,hi-.156,0,.87,.312,2.381);
            panel(iron,.701,hi+E::head+.153,0,.329,.312,2.435);
            for(double z:{-1.058,1.058}){
                panel(foot.dark,.373,hi+1.22,z,.83,2.448,.236);
                if(level)panel(trim,.154,hi+1.204,z,.227,2.421,.298);
            }
            if(!level)panel(gunmetal,E::inboard,hi+.5*E::head,0,.064,E::head,E::passage);
        }else{
            panel(footway,E::centre,hi-.076,1.239,1.967,.152,.337);
            quayWing(kit,bank,half,rise,sign,grade,level,body,trim,foot.dark);
            if(!level)panel(gunmetal,E::centre,hi+.5*E::head,E::rim,E::passage,E::head,.062);
        }
        if(!level)panel(gunmetal,E::centre,lo+.5*E::head,E::rim,E::passage,E::head,.062);
        auto b=foot;b.a=bank.shift({0.,0.,s*half}).yaw(sign<0?pi:0.);
        double x=E::centre*s;
        auto head=[&](double floor){
            b.box(body,{x,floor+E::head+.324,.04},{2.689,.661,.673});
            if(!level)return;
            b.box(trim,{x,floor+2.481,.166},{2.337,.148,.316});
            b.box(iron,{x,floor+2.736,.377},{1.932,.371,.086});
            b.imprint(train?transit:lift,x,floor+2.736,.431,1.734,.295);
            b.box(warm,{x,floor+2.401,.205},{1.772,.038,.292});
            kit.parts.back().origin=5925360.f;
        };
        head(lo);if(!train)head(hi);
        if(!level)continue;
        // The side wall remains a working facade, with twin buttresses,
        // inspection platforms and an illuminated drum under the lintel.
        auto shoe=[&](double elevation,double h,double wide){
            b.fold(body,{elevation-.632,-1.167*s,.067,wide,.341,.23},
                        {elevation+h,-1.105*s,.053,wide-.212,.438,.194});
        };
        shoe(.028,2.97,1.591);
        if(rise>6.)shoe(3.43,rise-4.17,1.507);
        b.box(office,{-1.114*s,1.53,.418},{2.583,1.411,.17});
        b.box(foot.dark,{-1.11*s,.774,.318},{2.436,.077,.494});
        if(level<2)continue;
        for(double i:{-1.,1.}){
            b.box(trim,{x+1.016*i,1.231,.043},{.125,2.558,.344});
            b.box(weather,{x+1.015*i,1.355,.188},{.081,2.252,.077});
            b.box(iron,{x+1.021*i,.131,.189},{.171,.229,.105});
        }
        b.box(foot.dark,{x-1.249*s,1.298,.13},{.287,.752,.27});
        b.box(bronze,{x-1.249*s,1.262,.277},{.173,.541,.061});
        b.oval(foot.lit,{x-1.249*s,1.147,.294},{.107,.11,.058});
        const int joints=std::min(16,int(rise/4.592));
        for(int i=1;i<=joints;++i){
            const auto y=3.279+(rise-3.85)*(double(i)/(joints+1));
            b.box(trim,{x,y,-.041},{2.128,.089,.492});
        }
        if(level<3)continue;
        for(int i=0;i<5;i++){
            b.box(foot.dark,{-1.092*s+(i-2)*.505,1.524,.529},{.047,1.384,.078});
        }
        b.box(warm,{-1.092*s,.791,.569},{2.414,.027,.059});
        b.box(foot.dark,{-1.043*s,2.319,.39},{3.033,.143,.517});
    }
}
