    // The quiet walk is also a working street. Full-height stepped doors
    // admit service carts. Houses instead bring the common laundry and
    // reading room out to the pavement. Depth is the measured space left
    // behind the load-bearing plinth, not an extension into a public alley.
    void mews(double x,double w){
        const double held=Z+back;
        const bool works=use.shift>.49||b.lot.family==6;
        const bool homes=use.residents>.39;
        const double width=2.*w-.172;
        const int count=std::clamp(int(width/((works?16.:11.)+5.*district(527))+.61),2,8);
        const int core=std::min(count-1,int(u(26206)*count));
        const int glazing=works?vertical:homes?residence:meeting;
        // Keep an inset ribbon in the backing wall under all the
        // individual bays. The fire stair is on the parcel line.
        C a{x,back+.063,.39,.961*w,.109};
        cut(glazing,a,at(a,base-.29),.099);
        if(!b.level)return;
        const auto frame=b.a.shift({x,0.,back}).yaw(Builder::pi);
        auto boundary=[&](int i){
            double shift=(i&&i<count)?.163*vary(26210+i):0.;
            return width*((i+shift)/count-.5);
        };
        for(int i=0;i<count;++i){
            double l=boundary(i),r=boundary(i+1);
            double width=r-l-.086;
            double reach=held*(.521+.183*u(26230+i));
            unsigned key=26370+i*21;
            bool service=i==core;
            bool receive=service||works;
            unsigned trade=receive?tenancy::dispatch:homes?tenancy::domestic:tenancy::medicine;
            auto at=frame.shift({.5*(l+r),0.,0.});
            tenancy::Booth booth(b.out,at,b.lot,key,trade,use);
            double height=std::min(base-.491,3.073+.394*use.capital+.691*works);
            double jamb=std::min(.211*width,receive?1.417:.867);
            double s=u(key+7)>.49?1.:-1.;
            double bend=std::min(reach*.211,.413);
            // The jamb stands outside the foundation at grade and steps
            // back into the room above. Keep the two sole faces disjoint.
            double x0=s*(.5*width-.5*jamb);
            booth.fold(service?trim:clay,
                 {0.,x0,.5*reach+.007,.469*jamb,.5*reach+.004,.149},
                 {base-.093,x0-s*.139*jamb,.411*reach-.131,.582*jamb,.467*reach+.147,.231});
            if(b.level<2)continue;
            int ceramic=service?trim:homes?limestone:tiles;
            double side=-s*.5*jamb;
            double length=width-jamb-.071;
            double z=std::max(.064,.31*reach);
            double base0=receive?.12:.695;
            // A service aperture has two independently meeting leaves. On the
            // housing side the upper splay looks down the sheltered walk.
            booth.fold(receive?vertical:homes?lounge:galleria,
                 {base0,side,.5*z-.116,.491*length,.5*z+.124,.079},
                 {height+.142,side+s*.027*length,.5*(z+bend)-.125,.461*length,
                     .5*(z+bend)+.15,.143});
            double lintel=std::min(base-.194,height+.693);
            double face=std::min(.863*held,reach+.153);
            booth.fold(ceramic,{height-.031,side,.5*face-.104,.487*length,.5*face+.112,.176},
                               {lintel,side,.359*face-.131,.50*length,.362*face+.141,.243});
            if(!receive){
                // A solid sill caps the room and catches the end of the
                // open window. The outer bench rests directly on grade.
                booth.fold(shell,{.0,side,.291*reach+.007,.493*length,.291*reach+.003,.133},
                                  {base0+.047,side,.341*reach-.103,.466*length,.341*reach+.133,.113});
            }else{
                // Project the tread beyond the door at every setback,
                // even when the cart entrance is very shallow.
                double edge=std::max(.6255*reach,z+bend+.127);
                booth.box(iron,{side,.068,.5*(edge+.004)},{.969*length,.136,edge-.004});
            }
            if(b.level<3)continue;
            // One loading hatch or lobby per section. Secondary openings
            // are ribbed or shade the lower windows with a return shutter.
            const double tangent=side+s*.143*length;
            if(receive){
                double door=std::min(length*.629,works?4.279:2.914);
                double high=std::min(height-.199,works?3.162:2.48);
                double front=z+bend+.094;
                // Socket the reveal in the wall. A fixed depth can put
                // its back plane at the inner edge of the tread below.
                booth.relief(booth.dark,tangent,.5*high+.117,front,door,high,
                             front+.071,.137,.986);
                booth.relief(works?vent:office,tangent,.5*high+.117,front+.037,
                             door-.212,high-.214,.142,.093,.956);
                booth.box(bronze,{tangent,.511*high+.103,front+.049},
                          {.061,high-.195,.077});
                if(b.level>3){
                    double half=.176*door;
                    for(int s:{-1,1})
                        booth.box(works?gunmetal:bronze,{tangent+.493*s*half,1.114,front+.119},
                                  {.068,.581,.189});
                }
            }else{
                double seat=std::min(.61*length,4.117);
                double centre=side-s*.124*length;
                double radius=std::min(.416*held,.491);
                double rear=std::max(.43*held-.617*radius,.582*reach+.014);
                double edge=.43*held+.617*radius;
                booth.fold(ceramic,{.0,centre,.5*(edge+rear),.449*seat,.5*(edge-rear),.198},
                                   {.421,centre,.44*held,.49*seat,.866*radius,.257});
                booth.box(heartwood,{centre,.435,.46*held},{.873*seat,.067,1.723*radius});
                if(b.level>3){
                    int n=std::clamp(int(.6*length),1,6);
                    for(int j=1;j<=n;++j){
                        double x=side+.893*length*(double(j)/(n+1)-.5);
                        booth.fold(booth.dark,
                            {base0+.041,x,z,.041,.092,.146},
                            {height+.041,x+s*.031*length,z+bend,.066,.132,.193});
                    }
                }
            }
            if(service&&held>1.174&&length>3.1){
                // The luminous face is below its horizontal backing and
                // beyond the glazing and moving door hardware.
                double width=std::min(.573*length,3.18);
                double out=face-.189;
                if(out>z+bend+.367){
                    booth.box(iron,{side,height-.041,out},{width+.119,.081,.217});
                    booth.box(night,{side,height-.086,out},{width,.038,.112});
                    b.out.parts.back().origin=night==warm?5925363.f:5925362.f;
                }
            }
        }
    }
