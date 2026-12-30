#include "city-moles.hpp"
#include "city-berth-survey.hpp"
    // The part above the tide and the submerged toe share the same
    // surveyed stations. The bands are true lofts, including in shadows.
    void littoral(const plan::Island& m,const land::Bank& bank){
        using Edge=land::Margin;
        using Coast=land::Bank;
        using Frame=Kit::Frame;
        if(bank.count<2)return;
        auto& store=land::foreshore(0);
        const auto& base=store.lots[store.first[index]];
        const Point centre{base.p.x,base.p.z},u=m.e,v=u.right();
        const auto& ward=fabric(0).wards[m.ward];
        const double g=bank.grade;
        const int rock=ward.use==6?iron:basalt;
        const int tread=ward.style%4==0?brick:limestone;
        const int walk=ward.style%3==0?footway:paving;
        auto shore=[&](const Edge& q){
            // The nearest point on the chord sees the highest still
            // water. Cover it even on the outside of a 30 km estuary.
            double east=centre.dot(u),south=centre.dot(v)+q.z;
            double x=east+std::clamp(-east,-q.left,q.right);
            double radius=spindle::sea;
            double sea=std::sqrt(radius*radius-x*x-south*south)-radius-base.p.y;
            return std::clamp(sea+.42,.7,g-.73);
        };
        auto across=[](double z,double a,double b,double low,double high){
            return Frame{z,.5*(a+b),.5*(low+high),.5*(b-a),.5*(high-low),0.};
        };
        double water=shore(bank.edge[0]);
        for(int i=1;i<bank.count;i++){
            const auto& a=bank.edge[i-1];const auto& b=bank.edge[i];
            double next=shore(b);
            kit.loft(world,rock,across(a.z,-a.left,a.right,.20,water),
                                across(b.z,-b.left,b.right,.20,next));
            const size_t top=kit.parts.size();
            kit.loft(world,walk,across(a.z,-a.terrace[0],a.terrace[1],water-.17,g),
                                across(b.z,-b.terrace[0],b.terrace[1],next-.17,g));
            piazza::calibrate(kit,world,top,m.ward,true);
            if((kerbside::streets()&2)&&(piazza::options()&8)&&
               unsigned(index)<32768&&i<=32768&&kit.parts.size()==top+1){
                auto& piece=kit.parts[top];
                // A half step names a surveyed section. Bit fifteen
                // of the identity distinguishes the intertidal walk.
                piece.origin=float(0x5c0000u|((unsigned(m.ward)&7u)<<15)|unsigned(index))+.5f;
                piece.skin=(piece.skin&63)+int((32768u|unsigned(i-1))<<6);
            }
            water=next;
        }
        const auto& survey=landingPlan(m,bank,centre);
        const auto& route=survey.route;
        for(int side:{0,1}){
            if(route[side])arches(route[side],g,bank.mode[side]==Coast::Quay,ward.style);
        }
        for(int side:{0,1}){
            const int hand=side?1:-1;
            const auto use=bank.mode[side];
            const bool works=use==Coast::Quay,garden=use==Coast::Reed;
            auto edge=[&](const Edge& p){return side?p.right:p.left;};
            auto inner=[&](const Edge& p){return double(p.terrace[side]);};
            const auto& fronts=survey.fronts[side];
            size_t nextStop=0;
            double shelf=shore(bank.edge[0]);
            for(int i=1;i<bank.count;i++){
                const auto& a=bank.edge[i-1];const auto& b=bank.edge[i];
                const double ya=shelf,yb=shore(b);
                shelf=yb;
                double va=inner(a),vb=inner(b);
                double wa=edge(a)-va,wb=edge(b)-vb;
                const Berth* mooring=nextStop<fronts.size()&&fronts[nextStop].station==i?
                    &fronts[nextStop++]:nullptr;
                if(!level&&(!mooring||mooring->planted))continue;
                Point p{hand*va,a.z},q{hand*vb,b.z};
                double reach=(p-q).length();
                Point axis=(p-q)*(hand/reach),out=axis.right(),mid=(p+q)*.5;
                // Vertical cross sections meet in the identical plane.
                // Keep a minimum path measured normal to the tangent,
                // including the oblique shoulders of a spit.
                auto frame=[&](const Edge& h,double l,double r,double low,double high){
                    return hand==1?across(h.z,l,r,low,high):across(h.z,-r,-l,low,high);
                };
                auto face=[&](int mat,Frame first,Frame second){
                    if(std::min({first.w,first.h,second.w,second.h})>.001)
                        kit.loft(world,mat,first,second);
                };
                auto path=[&](const Edge& e,double offset){
                    double x=inner(e);
                    double w=std::clamp(double(e.reserve[side])+.89,1.3,6.82);
                    return x-std::min(w,std::max(.0,x-3.))*offset;
                };
                // Broken stone, the upper towpath and the low salt shelf
                // have a shared edge but no coincident exposed surfaces.
                if(level){
                    face(tread,frame(a,path(a,.93),va+.21,g-.31,g+.042),
                               frame(b,path(b,.93),vb+.21,g-.31,g+.042));
                    face(works?bronze:ward.style%3?limestone:brick,
                        frame(a,va-.12,va+.34,ya-.09,g-.19),
                        frame(b,vb-.12,vb+.34,yb-.09,g-.19));
                    int lower=garden?moss:works?iron:use==Coast::Steps?limestone:basalt;
                    face(lower,frame(a,va+.17,va+wa-.23,ya-.14,ya+.093),
                               frame(b,vb+.17,vb+wb-.23,yb-.14,yb+.093));
                    if(level>1){
                        int trim=garden?patina:works?rust:bronze;
                        face(trim,frame(a,va-.19,va+.32,g-.18,g+.128),
                                  frame(b,vb-.19,vb+.32,g-.18,g+.128));
                        face(garden?basalt:obsidian,
                            frame(a,va+wa-.35,va+wa+.07,ya-.72,ya-.26),
                            frame(b,vb+wb-.35,vb+wb+.07,yb-.72,yb-.26));
                    }
                }
                double normal=std::abs(axis.z);
                double room=std::min(wa,wb)*normal;
                bool entrance=route[side]&&i>=route[side].first&&i<=route[side].last+1;
                if(mooring){
                    double run=mooring->run,deep=mooring->deep;
                    auto dock=world.shift({mid.x,g,mid.z}).yaw(std::atan2(-axis.z,axis.x));
                    unsigned seed=mooring->seed;
                    const double low=std::min(ya,yb)-g-.24;
                    if(mooring->planted){
                        auto bed=dock.shift({0,std::max(ya,yb)-g+.43,deep*.5});
                        double w=.89*run,r=.386*deep;
                        kit.profile(bed,basalt,{0,low-(std::max(ya,yb)-g+.43),0},
                                    {0,-.077,0},w*1.04,r*1.04,1.,.94,.054);
                        kit.profile(bed,moss,{0,-.15,0},{0,0,0},w,r,1.,.98,.02);
                        if(level>1)yard::arboretum::plant(kit,bed,{1.71*w,std::min(4.5,2.12+r),1.71*r},
                            seed,std::min(2u,level-1),.93,.89,0.,yard::arboretum::Habitat::tide);
                        if(level>2){
                            // A transverse grate starts on the towpath.
                            box(dock,iron,0,.137,.44,.98,.17,2.7);
                            box(dock,patina,0,.497,1.61,.91,.92,.16);
                        }
                    }else{
                        // The projecting landing is continuous with the
                        // promenade. Its feet stand in the armoured toe.
                        box(dock,works?iron:heartwood,0,-.102,.5*deep-.88,2.*run,.508,deep+1.76);
                        if(level){
                            // A brass rubbing strake protects the end grain.
                            box(dock,bronze,0,-.104,deep+.014,2.*run,.181,.14);
                            const double gap=std::min(2.4,.41*run);
                            for(int s:{-1,1}){
                                double end=run-.72;
                                double rail=.5*(gap+end);
                                box(dock,patina,s*rail,1.151,deep-.24,end-gap+.13,.097,.154);
                                int bays=std::max(1,int(std::ceil((end-gap)/3.18)));
                                for(int j=0;j<=bays;j++){
                                    double x=s*(gap+(end-gap)*j/bays);
                                    box(dock,iron,x,.623,deep-.24,.126,1.083,.113);
                                }
                                if(level>1)box(dock,bronze,s*rail,.758,deep-.24,end-gap,.063,.078);
                            }
                        }
                        double z=deep-.57;
                        for(int s:{-1,1}){
                            double x=s*(run-.65);
                            box(dock,rock,x,.5*low-.11,z,.92,.22-low,.91);
                            box(dock,bronze,x,.13,z-.21,.73,.77,.71);
                            if(level>1){
                                box(dock,obsidian,x,low*.47,deep+.08,.79,.92-low,.34);
                                kit.profile(dock,iron,{x,.48,z-.21},{x,.86,z-.21},.17,.17,1.,.71,.12);
                                box(dock,bronze,x,.84,z-.21,.65,.13,.22);
                                box(dock,warm,x,.105,deep+.262,.59,.131,.073);
                            }
                        }
                        if(mooring->covered()){
                            // The large room of a wharf is an open court,
                            // reached from the dry deck on the diagonal.
                            // Alternating folded sails leave the centre
                            // seam open above a pair of travertine seats.
                            double x=run*.76,a=deep*.26,b=deep*.81;
                            double y=works?5.36:3.47,flank=.61*x;
                            double lean=(seed&1u)?.48:-.48;
                            auto frame=[&](double z,double left,double right,double high){
                                return Frame{z,(left+right)*.5,high,(right-left)*.5,.092,.03};
                            };
                            for(int s:{-1,1}){
                                double post=x*s;
                                int hue=works?rust:ward.style%3?patina:enameled;
                                pipe(dock,hue,{post,.08,a},{post-lean,y,a},.183);
                                pipe(dock,hue,{post,.08,b},{post+lean,y+.68,b},.183);
                                double k=post*.67;
                                // The two folds meet along a load-bearing
                                // ridge. The open seam runs toward the water.
                                double zc=.5*(a+b);
                                double crest=y+(works?.89:1.04);
                                auto fold=frame(zc,k-flank-.14,k+flank+.14,crest);
                                kit.loft(dock,hue,frame(a-.32,k-flank-lean,k+flank-lean,y-.08),fold);
                                kit.loft(dock,hue,fold,frame(b+.37,k-flank+lean,k+flank+lean,y+.74));
                                pipe(dock,hue,{post-lean,y-.16,a},{post-lean,y+.27,a},.132);
                                if(level)box(dock,bronze,k,crest-.11,zc,2.*flank+.34,.18,.27);
                                box(dock,limestone,k,.307,b,flank*1.52,.47,.74);
                                box(dock,heartwood,k,.556,b,flank*1.63,.105,.76);
                                if(level>1){
                                    pipe(dock,bronze,{post,.92,a},{post+lean,y+.65,b},.073);
                                    box(dock,warm,k-lean,y-.194+(crest-y+.08)*.32/(zc-a+.32),a,flank*1.48,.064,.125);
                                }
                            }
                        }
                    }
                }else if(!entrance&&verge(m,centre,mid,axis,i,side,ya,yb,g,room,reach,
                           std::min(a.reserve[side],b.reserve[side]),use)){
                    continue;
                }else if(!entrance&&std::min(wa,wb)>3.8&&reach>4.2&&room>2.65){
                    // Stone walks and the planted littoral have different
                    // tidal sections. Submerged bindings continue below
                    // the visible riser, so every step has a foundation.
                    int flights=use==Coast::Steps?std::clamp(int(std::ceil((g-std::min(ya,yb))/.246)),4,18):
                                garden?2:works?1:3;
                    for(int t=0;t<flights;t++){
                        double a0=double(t)/flights,b0=double(t+1)/flights;
                        auto step=[&](const Edge& e,double x,double w,double baseY){
                            double depth=w-.77;
                            double drop=(g-baseY-.1)*b0;
                            return frame(e,x+.29+depth*a0,x+.31+depth*b0,baseY-.08,g-drop+.075);
                        };
                        face(garden?moss:t%3?limestone:tread,step(a,va,wa,ya),step(b,vb,wb,yb));
                    }
                }
                if(entrance||level<2||reach<5.4||normal<.26||mooring)continue;
                // Seams at flood gates alternate with unlit granite caps.
                double y=.5*(ya+yb)-g;
                auto quay=world.shift({mid.x,g,mid.z}).yaw(std::atan2(-axis.z,axis.x));
                double half=.5*reach-1.13;
                auto seed=architecture::choice(m.seed,233u+2u*i+side);
                if((seed&7u)==0||(!works&&room>3.3))continue;
                const double step=std::min(7.6,2.*half);
                box(quay,iron,0,.545,-.54,step,.112,.22);
                if((seed>>5)%3u==0)box(quay,warm,0,.466,-.54,step-.25,.048,.12);
                for(int sign:{-1,1}){
                    double x=(step*.5-.14)*sign;
                    box(quay,works?bronze:patina,x,.31,-.54,.184,.619,.208);
                    if(level>2)box(quay,iron,x,.18*y,.31,.162,.52-.62*y,.324);
                }
            }
        }
    }
