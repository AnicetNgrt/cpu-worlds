#pragma once
// Meter-space secondary structures. The terminal straddles the open
// return throat. A different, lighter service pod repeats at fixed
// material stations on the cable. Every instance follows the same axis.
namespace peri::lift {
struct Exchange {
    using Axes=yard::Axes;
    using Kit=yard::Kit;
    using Pt=colonies::Pt;
    using Hit=colonies::Surface;
    enum Skin {coal,ivory,enamel,steel,seal,gold,patina,ceramic,
               glass,warm,cold,red,grate,sunshade,wing,screen,shutter,
               coping,fascia,jacket};
    using Tree=yard::paths::Tree;
    Tree tree;
    int station;
    std::array<float,2*64*8> plates{};
    static constexpr double pi=spindle::pi;
    static void balcony(Kit& q,Axes a,double extent,int lamp,bool platform=false){
        q.box(a,coal,{0,-.17,0},{extent,.34,2.38});
        q.box(a,steel,{0,.02,0},{extent-.043,.06,2.23});
        q.box(a,lamp,{0,-.096,1.204},{extent-.017,.086,.041});
        for(double y:{.48,1.11})q.shaft(a,steel,{-.5*extent,y,1.07},{.5*extent,y,1.07},.034);
        const int n=std::max(2,int(extent/1.76));
        for(int i=0;i<=n;++i){
            double x=(i/double(n)-.5)*(extent-.146);
            q.shaft(a,gold,{x,-.19,1.07},{x,1.14,1.07},.051);
            Pt base=platform?Pt{x,-.56,-1.51}:Pt{x,-1.184,-1.05};
            q.shaft(a,seal,{x,-.189,1.06},base,.093);
            if(!(i%4))q.box(a,lamp,{x,.87,1.121},{.107,.194,.042});
        }
    }
    static void lantern(Kit& q,Axes at,double r,int tint,int lamp){
        q.profile(at,seal,{0,-3.87,0},{0,.157,0},r,r,.97,.99,.049);
        q.profile(at,glass,{0,-3.51,0},{0,-.21,0},r+.14,r+.14,.985,.99,.035);
        q.profile(at,tint,{0,-.39,0},{0,.63,0},r+.47,r+.47,1.,.959,.01);
        q.profile(at,gold,{0,-.54,0},{0,-.39,0},r+.35,r+.35,.97,.99,.05);
        q.profile(at,coal,{0,-3.92,0},{0,-3.43,0},r+.42,r+.42,.98,1.,.05);
        for(int i=0;i<14;++i){
            auto a=at.yaw(i*pi/7.);
            q.box(a,i%3?tint:gold,{0,-1.93,r+.127},{.197,3.126,.21});
            q.box(a,i%3?seal:lamp,{0,-1.098,r+.246},{.068,.959,.042});
            auto bay=a.yaw(pi/14.);
            q.box(bay,lamp,{0,-.715,r+.118},{.246*r,.087,.045});
            q.box(bay,steel,{0,-3.124,r+.089},{.44*r,.118,.123});
            q.shaft(bay,steel,{-.134*r,-3.93,r+.192},{-.134*r,-4.73,r-.012},.083);
        }
    }
    static void service(Kit& q){
        for(int sign:{-1,1}){
            auto root=Axes{}.yaw(sign>0?0:pi);
            const auto body=root.shift({24.,0,0});
            lantern(q,body.shift({0,5.94,0}),4.41,ivory,warm);
            q.profile(body,enamel,{0,7.,0},{0,13.4,0},3.862,3.92,1.,.56,.061);
            q.profile(body,coal,{0,12.76,0},{0,15.78,0},3.19,3.12,.97,.87,.073);
            q.shaft(body,gold,{0,15.74,0},{0,15.94,0},2.97);
            for(double s:{-1.,1.}){
                auto face=body.yaw(s>0?0.:pi);
                auto drum=face.shift({0,1.65,16.});
                lantern(q,drum,3.87,patina,cold);
                q.profile(drum,ceramic,{0,-13.68,0},{0,-11.23,0},3.98,3.96,.79,1.,.095);
                q.profile(drum,seal,{0,-14.5,0},{0,-13.66,0},3.24,3.26,.61,1.,.021);
                q.profile(drum,grate,{0,-11.71,0},{0,-7.38,0},3.927,3.93,.986,.99,.03);
                for(int j=0;j<9;++j){
                    auto fin=drum.yaw((j+(.5*(sign+1)))*(2*pi/9.));
                    q.shaft(fin,seal,{0,-11.92,3.878},{0,-5.22,3.97},.139);
                    q.box(fin,steel,{0,-5.69,3.986},{.34,1.43,.2});
                    q.box(fin,j%3?ivory:red,{0,-5.59,4.102},{.149,.77,.085});
                }
                // Pressurized bridge from each utility drum to the
                // crew's maintenance balcony and equipment access.
                q.skin(face,steel,{{3.4,0,-1.637,1.49,1.667,.39},{5.4,0,-.47,1.29,1.49,.53},
                                  {12.15,0,-.47,1.29,1.49,.53},{13.6,0,-1.33,1.49,1.67,.33}});
                for(int k=0;k<8;++k){
                    double z=5.28+.924*k;
                    q.box(face,enamel,{0,.727,z},{2.838,.413,.832});
                    for(double dx:{-1.28,1.28}){
                        q.box(face,glass,{dx,-.231,z},{.13,1.207,.829});
                        q.box(face,k%3?cold:gold,{dx*1.04,.217,z},{.058,.061,.771});
                    }
                }
                balcony(q,face.shift({0,-2.496,20.87}),5.84,cold);
                // A staggered double radiator and a separate electrical
                // pickup, all hinged clear of the paired travel envelope.
                auto mast=body.shift({0,-7.,16.*s}).yaw(pi*.5);
                q.shaft(mast,steel,{0,0,3.05},{0,0,15.4},.386);
                q.shaft(mast,gold,{0,-.47,3.39},{0,-.47,15.33},.131);
                auto bank=mast.shift({0,0,5.57}).roll(s*.42);
                for(int k=0;k<5;++k){
                    double station=1.03+k*1.92;
                    for(double v:{-1.,1.}){
                        q.box(bank,seal,{0,v*2.85,station},{.18,4.43,1.9});
                        q.box(bank,wing,{0,v*2.85,station},{.21,4.27,1.71});
                        q.box(bank,gold,{0,v*4.974,station},{.231,.063,1.925});
                    }
                    q.shaft(bank,steel,{0,-5.,station-.879},{0,5.,station-.879},.068);
                }
                q.shaft(mast,red,{0,0,15.23},{0,0,15.66},.433);
                q.shaft(root,gold,{14.,-9.,s*3.1},{23.,-9.,s*13.9},.212);
                for(double u:{-1.,1.}){
                    q.shaft(root,seal,{14.,-8.,s*3.2},{23.+u,-.93,s*12.69},.121);
                }
            }
            auto walk=body.yaw(pi*.5);
            balcony(q,walk.shift({0,-9.41,4.86}),7.67,warm);
            for(int j=0;j<8;++j){
                auto pod=body.yaw(j*pi*.25);
                q.shaft(pod,steel,{0,-18.54,4.21},{0,-9.76,4.54},.133);
                q.shaft(pod,gold,{0,-8.22,4.34},{0,2.34,4.41},.176);
                q.box(pod,j%3?patina:ivory,{0,-4.73,4.307},{1.177,3.775,.413});
            }
        }
    }
    // Both rows of platform doors meet the standing eye levels on the
    // passing car. The lower deck is above the other at the lunar end,
    // where the terminal's local vertical is opposite to the car axis.
    static double lowerDeck(bool lunar){return -1.598-(lunar?0.:Gallery::pitch);}
    static void airlock(Kit& q,Axes face,int shell,int light){
        // Pressure sleeve ends outside the swept radius of the car.
        // The gasket, two door leaves and threshold are independent.
        // The narrow end clears the receiving shoe and both arms of
        // a passenger stepping off the angled pressure sill.
        q.skin(face,coal,{{-3.061,0,1.581,1.029,1.77,.13},
                          {-2.132,0,1.581,1.217,1.77,.13},
                          {-.493,0,1.581,1.864,1.77,.16},{.099,0,1.581,1.864,1.77,.16}});
        q.skin(face,shell,{{-2.873,0,1.674,1.076,1.621,.19},
                           {-1.888,0,1.674,1.298,1.621,.19},
                           {-.258,0,1.674,1.755,1.621,.19},{.247,0,1.674,1.755,1.621,.19}});
        q.box(face,seal,{0,1.464,.23},{2.661,2.978,.169});
        q.box(face,steel,{0,1.441,.318},{2.574,2.919,.089});
        q.box(face,coal,{0,1.44,.375},{2.299,2.842,.064});
        q.box(face,steel,{0,.056,.572},{2.614,.108,.793});
        q.box(face,grate,{0,.112,.731},{2.494,.018,.449});
        q.box(face,gold,{0,.127,.953},{2.699,.021,.081});
        q.box(face,coal,{0,3.059,.279},{2.304,.284,.104});
        q.box(face,shutter,{0,3.065,.339},{1.488,.186,.028});
        for(double s:{-1.,1.}){
            double x=s*.561;
            q.box(face,shell,{x,1.453,.411},{1.095,2.643,.069});
            q.box(face,seal,{x,1.751,.447},{.78,.831,.051});
            q.box(face,screen,{x,1.744,.474},{.702,.747,.023});
            q.box(face,steel,{x,.384,.449},{1.081,.42,.019});
            q.box(face,patina,{x,2.438,.449},{1.076,.163,.023});
            q.shaft(face,gold,{s*.124,.895,.482},{s*.124,1.344,.482},.031);
            for(double y:{.907,1.331})q.shaft(face,steel,{s*.124,y,.434},{s*.124,y,.49},.039);
            q.box(face,seal,{s*1.454,1.378,.285},{.283,.579,.134});
            q.box(face,light,{s*1.454,1.471,.367},{.192,.229,.046});
            q.box(face,red,{s*1.454,1.226,.363},{.112,.084,.046});
            q.box(face,light,{s*1.225,1.654,.366},{.04,2.334,.041});
            q.shaft(face,light,{s*1.02,2.962,.363},{s*.849,3.054,.363},.024);
            q.shaft(face,light,{s*1.02,3.146,.363},{s*.849,3.054,.363},.024);
            for(double z:{-.39,-1.91,-2.889}){
                double rib=z< -2.?1.065:z< -1.?1.303:1.864;
                q.box(face,steel,{s*rib,1.595,z},{.13,3.567,.19});
                q.box(face,light,{s*(rib+.071),1.649,z},{.024,2.733,.052});
            }
        }
    }
    // The access gallery carries an insulated supply pipe above the
    // expansion joints. Its saddles are fixed to alternate roof beams.
    static void canopy(Kit& q,Axes hall,bool lunar,int shell,int lamp){
        q.box(hall,coping,{0,6.36,9.96},{42.04,1.22,9.18});
        q.box(hall,steel,{0,5.823,14.558},{41.61,.156,.352});
        q.box(hall,seal,{0,6.806,14.579},{41.87,.303,.267});
        q.box(hall,steel,{0,6.974,14.643},{41.89,.114,.407});
        q.box(hall,grate,{0,6.991,11.917},{40.25,.056,1.106});
        q.shaft(hall,jacket,{-21.,7.388,13.193},{21.,7.388,13.193},.358);
        for(int i=-6;i<=6;++i){
            const double x=2.83*i;
            auto bay=hall.shift({x,0,0});
            q.box(bay,fascia,{0,6.272,14.574},{2.766,.701,.107});
            q.box(bay,coal,{0,6.251,14.627},{1.955,.326,.065});
            q.box(bay,grate,{0,6.251,14.663},{1.847,.269,.031});
            q.box(bay,shell,{0,6.472,14.692},{2.071,.079,.257});
            q.box(bay,lamp,{0,6.731,14.723},{2.424,.062,.047});
            // Raised seams and cable trays on the inboard roof.
            q.box(bay,shell,{0,6.997,8.489},{2.739,.084,5.592});
            q.box(bay,steel,{1.393,7.049,8.476},{.138,.213,5.627});
            q.box(bay,seal,{1.395,7.154,8.461},{.076,.042,5.584});
            for(double s:{-1.,1.}){
                q.box(bay,steel,{s*1.193,6.266,14.661},{.12,.666,.141});
                q.box(bay,i==0?red:lamp,{s*1.193,6.357,14.74},{.083,.184,.033});
                q.box(bay,steel,{s*.967,7.061,13.197},{.314,.219,1.19});
                q.shaft(bay,coal,{s*.863,7.388,13.193},{s*1.071,7.388,13.193},.423);
                q.shaft(bay,lunar?ivory:patina,{s*.902,7.388,13.193},{s*1.032,7.388,13.193},.449);
                for(double z:{12.718,13.668})
                    q.shaft(bay,gold,{s*.967,7.166,z},{s*.967,7.242,z},.061);
            }
        }
    }
    static void terminal(Kit& q,bool lunar){
        // The circular city interchange is at 19.46 m / 22.46 m. The
        // car centre is 55 m above each anchor at the turnaround.
        const double floor=(lunar?22.46:19.46)-55.;
        const int shell=lunar?ceramic:enamel;
        const int light=lunar?warm:cold;
        for(double j:{-1.,1.}){
            auto a=Axes{}.yaw(j>0?0.:pi);
            // Return rails flank the entire swept volume, including
            // both 50 m end bearings while the car slides across.
            for(double y:{-47.,47.}){
                q.shaft(a,steel,{-21.,y,5.78},{21.,y,5.78},.64);
                q.shaft(a,gold,{-21.,y+.51,5.51},{21.,y+.51,5.51},.24);
                q.shaft(a,seal,{-21.,y-.94,6.42},{21.,y-.94,6.42},.56);
                for(int i=-4;i<=4;++i){
                    q.box(a,steel,{4.48*i,y,6.85},{.36,2.59,1.34});
                    q.box(a,i?light:red,{4.48*i,y,7.53},{.27,.461,.106});
                }
            }
            for(double s:{-1.,1.}){
                const double x=20.23*s;
                auto pillar=a.shift({x,0,10.96});
                // Buttress, laminar return, then an open tapered
                // flying shore to the end of the wind shoes.
                q.profile(pillar,coal,{0,floor-3.,0},{0,floor+5.,0},4.06,5.45,.998,.785,.04);
                q.profile(pillar,shell,{0,floor+3.,0},{s*.53,47.78,-1.73},3.57,4.49,.91,.72,.066);
                q.profile(pillar,patina,{0,45.,-1.67},{-s*6.05,64.16,-3.44},2.83,3.41,.99,.38,.003);
                q.shaft(pillar,gold,{s*.9,floor+2.,3.264},{s*1.41,46.94,2.1},.319);
                q.shaft(pillar,steel,{-s*2.9,floor+.29,.37},{-s*2.65,43.58,-.38},.391);
                q.shaft(pillar,steel,{s*.021,43.,-1.601},{-s*11.01,62.94,-4.76},1.176);
                q.shaft(pillar,gold,{s*.55,43.,-1.11},{-s*10.48,63.44,-4.31},.293);
                q.shaft(pillar,red,{-s*6.05,64.02,-3.44},{-s*6.05,64.69,-3.44},.65);
                q.shaft(a,seal,{x,46.,9.2},{x,-48.9,6.83},1.49);
                q.shaft(a,patina,{x,18.,13.4},{s*32.3,floor+.083,18.41},1.17);
                q.shaft(a,gold,{x,24.34,13.9},{s*34.7,floor+.03,20.41},.347);
                q.box(a,coal,{s*32.67,floor+.74,18.92},{7.48,1.62,5.42});
                for(int j=0;j<17;++j){
                    double y=floor+5.23+j*4.58;
                    q.box(pillar,steel,{0,y,3.97-.026*y},{4.32,.42,.83});
                    q.box(pillar,j%5?light:red,{0,y-.401,4.32-.026*y},{2.57,.149,.22});
                }
                lantern(q,pillar.shift({0,2.04,1.01}),4.513,ivory,light);
                lantern(q,pillar.shift({0,35.65,.21}),4.086,ivory,light);
                // Suspended tapering solar fins shade the public
                // vestibule. The occupied floors continue to the drum.
                for(int j=0;j<6;++j){
                    double y=floor+4.3+j*5.412;
                    q.shaft(pillar,steel,{0,y,2.64},{s*3.4,y+2.,9.42},.22);
                    q.profile(pillar,sunshade,{s*3.37,y+1.79,9.43},{s*3.37,y+2.22,9.43},4.13,6.09,.98,.89,.124);
                    q.profile(pillar,wing,{s*3.37,y+2.18,9.43},{s*3.37,y+2.29,9.43},3.89,5.88,.96,.93,.112);
                }
            }
            const double lower=lowerDeck(lunar);
            const Axes hall=a.shift({0,lower+1.598,0});
            // Independent receiving shoes for the two car floors. The
            // brakes lock before a plate extends across the running gap.
            // At the moon the car keeps its local gravity until release,
            // so the shoes hang from the soffit of the opposing hall.
            for(double s:{-1.,1.})for(int deck:{0,1}){
                const double up=lunar?-1.:1.;
                auto ledge=a.shift({s*9.4+up*2.094,-up*(Gallery::shoe+deck*Gallery::pitch),0});
                q.box(ledge,steel,{0,-up*.146,5.118},{1.482,.24,1.391});
                q.box(ledge,grate,{0,-up*.015,5.118},{1.436,.03,1.369});
                // A fixed two-row landing keeps waiting passengers
                // fully clear of both the gate and the moving plate.
                auto wing=ledge.shift({up*1.98,0,0});
                q.box(wing,steel,{0,-up*.149,5.118},{2.54,.244,1.391});
                q.box(wing,grate,{0,-up*.015,5.118},{2.524,.03,1.369});
                q.box(wing,gold,{0,-up*.049,4.432},{2.524,.061,.084});
                for(double x:{-.849,.849})
                    q.shaft(wing,steel,{x,-up*.187,4.569},{x,-up*.404,5.977},.065);
                q.box(ledge,gold,{0,-up*.049,4.432},{1.411,.061,.084});
                for(double v:{-.64,.64}){
                    q.box(ledge,light,{v,-up*.005,4.937},{.028,.012,.893});
                    q.shaft(ledge,steel,{v,-up*.187,4.569},{v,-up*.404,5.977},.065);
                }
            }
            for(double y:{-1.598,2.522}){
                q.box(hall,steel,{0,y-.35,9.621},{41.,.68,8.33});
                q.box(hall,ivory,{0,y-.22,13.53},{39.14,.469,1.15});
                q.box(hall,light,{0,y-.238,14.116},{39.12,.083,.05});
                q.box(hall,grate,{0,y+.004,10.196},{39.06,.023,1.407});
                q.box(hall,gold,{0,y+.012,10.987},{39.06,.024,.12});
                q.box(hall,coal,{0,y+3.256,10.445},{39.06,.211,.41});
                q.box(hall,warm,{0,y+3.139,10.445},{38.93,.058,.232});
                for(double s:{-1.,1.})airlock(q,hall.shift({s*9.4,y,8.334}),shell,light);
                balcony(q,hall.shift({0,y,14.974}),37.71,light,true);
                for(int i=-6;i<=6;++i){
                    double x=2.83*i;
                    q.box(hall,seal,{x,y+1.663,12.04},{.164,3.4,.327});
                    q.box(hall,bracing(i),{x,y+1.62,11.86},{.106,3.261,.09});
                    q.box(hall,warm,{x,y+3.03,12.18},{2.49,.072,.149});
                    q.box(hall,steel,{x,y+3.162,10.241},{.14,.132,3.862});
                    q.box(hall,shell,{x,y+.636,8.358},{.244,1.28,.287});
                    q.box(hall,patina,{x,y+2.32,8.346},{.11,2.34,.173});
                    q.box(hall,steel,{x,y+.759,12.04},{.233,.217,.34});
                    q.box(hall,light,{x,y+.751,12.216},{.158,.071,.061});
                }
            }
            q.box(hall,glass,{0,1.968,8.28},{36.68,7.12,.096});
            q.box(hall,steel,{0,5.63,8.339},{36.68,.46,.461});
            canopy(q,hall,lunar,shell,light);
            for(int j=-2;j<=2;++j){
                const double x=7.6*j;
                q.shaft(hall,steel,{x,-1.96,12.042},{x+2.57,2.336,12.042},.108);
                q.shaft(hall,steel,{x,2.224,12.042},{x+2.57,6.79,12.042},.108);
                q.shaft(a,gold,{x,6.09+lower+1.598,12.042},{x*.62,16.71,9.464},.283);
                q.shaft(a,steel,{x*.62,16.71,9.464},{x,46.84,5.991},.389);
                q.oval(a,patina,{x*.62,16.71,9.464},{.932,.87,.903});
                q.shaft(a,gold,{x*.62,16.71,8.996},{x*.62,16.71,9.963},.296);
            }
        }
    }
    static int bracing(int i){return (i%3)==0?gold:steel;}
    void legend(int floor,const char* text){
        int x=(65-6*int(std::strlen(text)))/2;
        for(;*text;++text,x+=6){
            uint64_t shape=Dial::pattern(*text);
            for(int j=0;j<7;++j)for(int i=0;i<5;++i){
                if((shape>>((6-j)*8+4-i))&1u)plates[(8*floor+j)*64+x+i]=1;
            }
        }
    }
    explicit Exchange(int type):station(type){
        Kit q;
        if(type){
            terminal(q,type==2);
            legend(0,type==2?"CALDERA 01":"ASTER 02");
            legend(1,type==2?"CALDERA 02":"ASTER 01");
        }else service(q);
        tree.build(q.parts,true);
    }
    static const Exchange& get(int type){
        if(type==2){static const Exchange lunar(2);return lunar;}
        if(type==1){static const Exchange sea(1);return sea;}
        static const Exchange gate(0);return gate;
    }
    V pigment(F skin)const{
        auto is=[&](int mat){return absF(skin-(mat+1))<.25f;};
        V paint(.133f,.158f,.169f);
        paint=sel(is(ivory),V(.797f,.779f,.671f),paint);
        paint=sel(is(enamel),V(.678f,.748f,.708f),paint);
        paint=sel(is(steel),V(.398f,.448f,.499f),paint);
        paint=sel(is(ceramic),V(.734f,.484f,.353f),paint);
        paint=sel(is(gold),V(.773f,.467f,.196f),paint);
        paint=sel(is(patina),V(.223f,.457f,.403f),paint);
        paint=sel(is(sunshade),V(.331f,.413f,.406f),paint);
        paint=sel(is(wing),V(.137f,.196f,.272f),paint);
        paint=sel(is(glass)|is(screen)|is(shutter),V(.046f,.109f,.153f),paint);
        paint=sel(is(coping),station==2?V(.662f,.445f,.361f):V(.409f,.541f,.533f),paint);
        paint=sel(is(fascia),station==2?V(.847f,.716f,.575f):V(.783f,.79f,.737f),paint);
        paint=sel(is(jacket),V(.892f,.582f,.267f),paint);
        return paint;
    }
    static V emission(F skin){
        auto is=[&](int mat){return absF(skin-(mat+1))<.25f;};
        return mask(V(2.16f,.966f,.314f),is(warm))+mask(V(.319f,1.17f,1.52f),is(cold))+
               mask(V(2.47f,.085f,.021f),is(red));
    }
    // Trace into the same local hall used for the camera ray. Where
    // the detector sees a substantial arc of a round fitting, transfer
    // its contribution to the broad sky term continuously.
    V returnLight(const Hit& front,V p,V r,F spread,V sky,V sun,F power)const{
        auto is=[&](int mat){return absF(front.skin-(mat+1))<.25f;};
        auto polished=is(glass)|is(jacket)|is(gold)|is(steel);
        F turn=sel((front.kind>.5f)&(front.kind<2.5f),
                   spread/hi(.001f,front.extents.x),0.f);
        F sharp=mask(smooth(.073f,.023f,spread)*smooth(.21f,.028f,turn),polished);
        if(!any(sharp>0))return sky;
        Hit other(mask(46.f,sharp>0));
        tree.intersect(other,p,r);
        auto found=other.skin>.5f;
        if(!any(found))return sky;
        V albedo=pigment(other.skin);
        V n=unitOrZero(other.n);
        F diffuse=mask(sat(dot(n,sun))*power,found);
        if(any(diffuse>.001f)){
            Hit block(mask(116.f,diffuse>.001f));
            tree.intersect(block,p+r*other.t+n*.004f,sun);
            diffuse=mask(diffuse,block.skin<.5f);
        }
        V light=albedo*albedo*(V(.074f,.092f,.117f)+V(1.19f,1.08f,.96f)*diffuse);
        V fixture=emission(other.skin);
        F extent=other.t*(sel(is(glass),.022f,.066f)+turn);
        light=light+fixture*(.86f/(1.f+sq(6.7f*extent)));
        F roll=mask(sharp*smooth(46.f,18.f,other.t)/(1.f+.17f*extent),found);
        return mix(sky,light,roll*.82f);
    }
    void draw(V eye,V d,V sun,V amber,F keyPower,F fillPower,F width,float weight,V& color,F& depth,
              const std::array<const Gallery::Journey*,2>& people={})const{
        Hit hit(depth*1.e6f);
        tree.intersect<true>(hit,eye,d);
        auto visible=hit.skin>0;
        if(!any(visible))return;
        auto is=[&](int mat){return absF(hit.skin-(mat+1))<.25f;};
        V n=unitOrZero(hit.n),p=eye+d*hit.t;
        F mu=sat(-dot(n,d)),f=width*hit.t/hi(.12f,mu);
        V paint=pigment(hit.skin);
        F grooves=stripes(p.y,1.64f,.031f,f);
        F grateF=stripes(sel(absF(n.y)>.67f,p.x,p.y),.071f,.53f,f);
        F solar=stripes(hit.coordinates.z,.448f,.068f,f)+stripes(hit.coordinates.y,.329f,.059f,f);
        paint=sel(is(wing),paint+V(.192f,.184f,.121f)*solar,paint);
        paint=sel(is(grate),paint*(.64f+.89f*grateF),paint);
        paint=paint*(1.f-.34f*grooves-.21f*smooth(.031f,.0005f,hit.bevel));
        F metal=sel(is(steel)|is(gold)|is(coal)|is(jacket),.78f,.127f);
        F rough=sel(is(glass)|is(screen)|is(wing),.216f,isotropic(f));
        if(station&&any(is(jacket)|is(fascia)|is(coping))){
            F band=stripes(p.x+.029f,.7075f,.054f,f);
            F foil=stripes(p.x,.011f,.273f,f);
            F seal=stripes(absF(p.z)+.032f,1.378f,.029f,f);
            F courses=stripes(p.x+.013f,1.415f,.014f,f);
            paint=sel(is(jacket),paint*(1.021f-.41f*band-.079f*foil),paint);
            rough=sel(is(jacket),.217f+.19f*band+.114f*foil,rough);
            paint=sel(is(coping),paint*(1.017f-.49f*courses-.31f*seal),paint);
            paint=sel(is(fascia),paint*(.71f+.29f*smooth(.018f,.052f,hit.bevel)),paint);
        }
        Metal m(n,d,paint,metal,rough,.00073f);
        auto light=[&](V axis,F power,V tint){
            if(!any(visible&(dot(n,axis)>0)&(power>0)))return V(0);
            Hit blocker(116.f);
            tree.intersect(blocker,p+n*.004f,axis);
            for(auto trip:people)if(trip&&!all(blocker.skin>0)){
                V sign(1,trip->side,trip->side);
                V start=(p+n*.004f)*sign-V(trip->shift,0,0);
                trip->passengers.intersect(blocker,start,axis*sign);
            }
            return m.light(axis)*tint*mask(power,blocker.skin<.5f);
        };
        V energy=light(sun,keyPower,V(1.34f,1.26f,1.16f))+light(amber,fillPower,V(.24f,.164f,.088f));
        if(station){
            // Integrate a strip along the nearest ceiling. Distances
            // are tied to the same deck elevations as the pressure doors.
            F lower=float(lowerDeck(station==2));
            // Each valance carries one horizontal lens. Evaluate the
            // closest point on its finite segment and soften the lobe
            // with its apparent angular extent.
            F h=p.y-(lower+1.598f+6.731f);
            F z=absF(p.z)-14.723f;
            auto apron=visible&(absF(h)<1.5f)&(absF(p.x)<19.7f)&(z>-.276f)&(z<1.5f);
            if(any(apron)){
                V tint=station==2?V(1.72f,.789f,.327f):V(.286f,.89f,1.19f);
                F bare=m.alpha2;
                m.alpha2=hi(bare,.075f);
                // Both adjacent segments can reach the same surface.
                // The compact support ends before the next segment.
                F left=floorF(p.x*(1.f/2.83f));
                for(int j=0;j<2;++j){
                    F index=left+float(j),x=p.x-2.83f*index;
                    V from(x-hi(-1.212f,lo(1.212f,x)),h,sel(p.z<0,-z,z));
                    F d2=dot(from,from);
                    auto on=apron&(absF(index)<6.5f)&(d2<2.25f);
                    if(!any(on))continue;
                    F drop=smooth(2.25f,1.f,d2)*smooth(.276f,.023f,-z);
                    energy=energy+m.light(-unitOrZero(from))*tint*mask(drop*.156f/(.227f+d2),on);
                }
                m.alpha2=bare;
            }
            F deck=lower+sel(p.y>lower+3.798f,4.12f,0.f);
            F rise=p.y-deck;
            auto hall=visible&(rise>-.161f)&(rise<3.563f)&(absF(p.x)<19.529f)&
                      (absF(p.z)>8.193f)&(absF(p.z)<16.171f);
            if(any(hall)){
                V beam(F(0),3.12f-rise,sel(p.z<0,-10.445f,10.445f)-p.z);
                F d2=dot(beam,beam);
                m.alpha2=hi(.047f,m.alpha2);
                V wash=m.light(unitOrZero(beam))*V(1.29f,.819f,.495f);
                F fade=smooth(16.171f,13.71f,absF(p.z))*smooth(19.529f,18.3f,absF(p.x));
                energy=energy+wash*mask(fade*2.85f/(1.04f+.51f*d2),hall);
                F dx=2.83f*absF(frac(p.x*(1.f/2.83f)+.5f)-.5f);
                F foot=sqrtF(sq(dx)+sq(absF(p.z)-12.04f));
                F shade=mask(smooth(.74f,.088f,foot)*smooth(.46f,.04f,rise),hall&(n.y>.65f));
                energy=energy*(1-.66f*shade);
            }
        }
        V r=d-n*(2*dot(n,d));
        V env=mix(V(.112f,.221f,.329f),V(.034f,.046f,.053f),sat(.51f+.49f*r.y));
        if(station)env=returnLight(hit,p+n*.004f,r,f,env,sun,keyPower);
        F contact=1.f;
        if(people[0]||people[1]){
            const V sign(1,station==2?-1.f:1.f,station==2?-1.f:1.f);
            const V q=p*sign;
            F level=lo(absF(q.y+float(Gallery::shoe)),absF(q.y+float(Gallery::shoe+Gallery::pitch)));
            auto shoe=visible&(n.y*sign.y>.73f)&(level<.04f)&(absF(q.x)<15.f)&
                      (absF(q.z)>4.39f)&(absF(q.z)<5.86f);
            if(any(shoe)){
                // Project the same open cabin diffusers onto the
                // receiving deck. The actual sliding leaves and the
                // walking occupants obscure both arcs independently.
                if(auto trip=people[0];trip&&trip->lock.gate>0){
                    V at=q-V(trip->shift,0,0);
                    F row=sel(at.y< -1.88f,F(-Gallery::pitch),F(0));
                    F line=sqrtF(sq(at.x)+sq(at.z));
                    Metal deck(n*sign,d*sign,paint,metal,rough,.00073f);
                    V direct=trip->cabin.diffusers(*trip,deck,at,n*sign,row,line,false,V(0));
                    energy=energy+direct*mask(float(trip->lock.gate),shoe);
                }
                // Only the receiving shoes are within reach of a
                // traveller's feet. Integrate the nearby occluded sky
                // over four directions above the support, including
                // the inverted shoes of the lunar interchange.
                for(float x:{-.421f,.421f})for(float z:{-.421f,.421f}){
                    Hit close(mask(.41f,shoe));
                    for(auto trip:people)if(trip){
                        V start=q+V(-trip->shift,.002f,0);
                        trip->passengers.intersect(close,start,V(x,.8034f,z));
                    }
                    contact=contact-mask(.17f*smooth(.41f,.019f,close.t),close.skin>0);
                }
            }
        }
        energy=energy+m.albedo*V(.096f,.137f,.171f)*((.52f+.48f*sat(.5f-.5f*n.y))*contact);
        energy=energy+env*schlick(m.f0,mu);
        if(station&&any(is(shutter))){
            // Read the same station and deck from either platform. The
            // face normal points toward +z in each of the two galleries.
            F x=32.f-32.f*hit.coordinates.x/hi(.001f,hit.extents.x);
            F y=4.f-4.f*hit.coordinates.y/hi(.001f,hit.extents.y);
            F level=sel(p.y>float(lowerDeck(station==2)+Gallery::pitch),8.f,0.f);
            I at=toI(lo(63,hi(0,floorF(x)))+64*(level+lo(7,hi(0,floorF(y)))));
#ifdef __AVX512F__
            F word=_mm512_i32gather_ps(at,plates.data(),4);
#else
            F word=_mm512_i32gather_ps(plates.data(),at,4);
#endif
            V tint=station==2?V(1.34f,.643f,.171f):V(.279f,.972f,1.17f);
            energy=sel(is(shutter),V(.007f,.013f,.018f)+tint*mix(word,.239f,smooth(.016f,.038f,f)),energy);
        }
        if(any(is(screen))){
            F reflection=sq(sat(.59f+r.y*.413f))*smooth(1.f,.31f,mu);
            V glazing=V(.017f,.04f,.052f)+V(.262f,.293f,.327f)*reflection;
            F stripe=stripes(hit.coordinates.y-.079f,.624f,.119f,f);
            energy=sel(is(screen),glazing+V(.106f,.068f,.048f)*stripe,energy);
        }
        if(any(is(glass))&&station){
            // The dark pressure wall is made of independent glazed bays.
            // Offset the view into them by the incoming ray for parallax.
            F u=p.x-d.x*.673f/hi(.371f,absF(d.z));
            F v=p.y-d.y*.673f/hi(.371f,absF(d.z));
            F bay=floorF((u+1.415f)*(1.f/2.83f));
            F lit=sat(.54f+.43f*sine(3.41f*bay+.81f));
            F transom=stripes(v-float(lowerDeck(station==2))+.97f,4.12f,.067f,f);
            F posts=stripes(u+.47f,.9433f,.065f,f);
            F shutters=stripes(v+.126f*bay,.179f,.217f,f);
            V lamp=mix(V(.197f,.471f,.583f),V(.628f,.387f,.195f),sat(1.47f*lit));
            F intensity=(.044f+lit*(.139f+.19f*transom))*(1-.93f*posts)*(1-.71f*shutters);
            energy=energy+mask(lamp*intensity,is(glass));
        }else if(any(is(glass))){
            F strip=stripes(p.y+.063f,.591f,.33f,f);
            F post=stripes(absF(p.x)+absF(p.z),.423f,.114f,f);
            F lit=sat(.71f+.33f*sine(p.x*7.7f-p.z*.353f));
            energy=energy+V(1.07f,.579f,.225f)*mask(lit*(.048f+.244f*strip)*(1-.89f*post),is(glass));
        }
        energy=energy+emission(hit.skin);
        V lightOut=displayMetal(energy);
        color=sel(visible,sqrt3(mix(color*color,lightOut*lightOut,F(weight))),color);
        if(weight>.5f)depth=sel(visible,hit.t*1.e-6f,depth);
    }
    static F isotropic(F w){return .334f+.166f*sat(w);}
};
}
