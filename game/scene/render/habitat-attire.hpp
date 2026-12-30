#pragma once
#include "parts.hpp"
// Tailoring is independent of animation. Both environments use the exact
// same rig, contacts and carried-object transforms. At normal focal ranges
// the gait, shoulder line, hem and silhouette remain the first-order cues.
namespace peri::metropolis {
struct Clothes:Corpus {
    // Workwear belongs to the occupation. Most commuters carrying a
    // parcel are shoppers, while repair crews always wear safety tape.
    // These decisions depend only on the owner and survive a page,
    // station, camera or time-of-day change.
    static bool workwear(const Actor& person){
        if(person.action==Action::Sit)return false;
        if(person.action==Action::Direct||person.action==Action::Repair)return true;
        const auto role=seed(person.id,6749);
        return role%29==0||(person.action==Action::Carry&&((role>>11)&3)==0);
    }
    static int jacket(int tint,bool trade,int pattern){
        if(trade){
            constexpr int gear[]={highViz,ocher,sleeve,highViz,ocher};
            return gear[(pattern>>11)%std::size(gear)];
        }
        constexpr int jack[]={legwear,band,sleeve,reinforce,cotton,highViz,ocher,legwear,sleeve,harness,visorHead};
        return jack[tint%std::size(jack)];
    }
    // At less than three pixels high, one vertical form keeps the same
    // measured height, chair support, dye and name through distant views.
    // It still intersects world-space sun, reflection and primary rays.
    void distant(const Actor& person,double seatHeight,bool casual){
        auto axis=Axes::from(metres(person.p),metres(person.forward),metres(person.up));
        silhouette(*this,axis,person,seatHeight,casual);
    }
    static void silhouette(Kit& out,const Axes& axis,const Actor& person,double seatHeight,bool casual){
        const int tint=seed(person.id,person.variant)%(casual?31:9);
        const bool seated=person.action==Action::Sit;
        const bool trade=casual&&workwear(person);
        const int upper=casual?jacket(tint,trade,trade?seed(person.id,4819):0):
                             (tint==0?highViz:tint==1?ocher:tint==2?sleeve:cotton);
        const double s=(1.552+.370*((seed(person.id,81)%201)/200.))/1.810;
        const double h=seated?seatHeight+.932*s:(casual?1.79:1.824)*s;
        const double w=(casual?.414:.48)*s;
        const int previous=out.identity;
        out.identity=17+seed(person.id,11)%127;
        out.oval(axis,upper,{0,.5*h,0},{w,h,.769*w});
        if(casual&&!trade)out.parts.back().origin=-33017.f;
        out.identity=previous;
    }
    void equipment(const Rig& r,const Actor& person,bool near,bool full){
        const auto& a=r.root;
        auto world=[&](Axes q){return Axes{a.at(q.base),a.dir(q.x),a.dir(q.y),a.dir(q.z)};};
        const double s=r.scale;
        auto coat=world(r.tunic);
        auto panel=[&](Axes axis,int mat,Pt p,Pt size){box(axis,mat,p*s,size*s);};
        if(r.load){
            panel(coat,carry,{0,.166,.418},{.42,.288,.308});
            panel(coat,harness,{0,.231,.419},{.428,.032,.312});
            if(near){
                for(double f:{-1.,1.})panel(coat,band,{.12*f,.166,.419},{.021,.319,.313});
                panel(coat,tag,{.021,.13,.573},{.103,.078,.003});
                for(int j:{0,1,2})panel(coat,legwear,{.012,.143-.016*j,.575},{.069,.006,.003});
            }
        }else if(person.action==Action::Direct)for(int k:{0,1}){
            const auto v=r.palm[k],d=(v-r.wrist[k]).unit()*s;
            shaft(a,seal,v-d*.067,v+d*.137,s*.024);
            shaft(a,warm,v+d*.126,v+d*.382,s*.031);
        }
        if(r.reader){
            // Both wrists are IK targets in this moving slate frame.
            auto slate=world(r.tablet);
            panel(slate,visorRim,{0,0,0},{.234,.169,.016});
            panel(slate,visor,{0,0,-.008},{.214,.151,.004});
            if(near){
                panel(slate,polymer,{0,0,.009},{.204,.141,.003});
                panel(slate,sleeve,{.063,.0,-.011},{.074,.133,.002});
                panel(slate,visorCollar,{.0,.0,.011},{.059,.019,.002});
                if(full)for(int j=0;j<7;j++){
                    double w=j==0?.104:j%3?.082:.057;
                    panel(slate,j?tag:reflector,{.012-.5*w,.056-.017*j,-.011},{w,.003,.001});
                }
            }
        }else if(r.drink){
            auto cup=world(r.cup);
            profile(cup,polymer,{0,-.061*s,0},{0,.077*s,0},.038*s,.038*s,.819,1.,.017);
            if(near){
                shaft(cup,boots,{0,.073*s,0},{0,.087*s,0},.041*s);
                shaft(cup,ocher,{0,-.037*s,0},{0,.033*s,0},.038*s);
                if(full)shaft(cup,seal,{0,.072*s,0},{0,.077*s,0},.043*s);
            }
        }else if(r.repair){
            auto p=r.palm[1],q=r.palm[0];
            shaft(a,toolSteel,p,q,s*.025);
            shaft(a,seal,p,p+r.tunic.z*(.116*s),s*.034);
            shaft(a,toolSteel,p+r.tunic.z*(.112*s),p+r.tunic.z*(.193*s),s*.014);
        }
    }
    void tailored(const Axes& a,int mat,Pt start,Pt end,double x,double z,double X,double Z,double cut=.27){
        Pt delta=end-start,y=delta.unit();
        // Keep the cross-section parallel to the flexion axis. Choosing
        // "up" by a threshold made the cuffs turn through 90 degrees as
        // an arm swung. The elliptical taper has a continuous normal.
        Pt v=alongX.cp(y);
        if(v.dp(v)<1.e-9)v=alongZ.cp(y);
        auto forward=v.unit();
        Axes along{a.at(start),a.dir(y.cp(forward)),a.dir(y),a.dir(forward)};
        double ratio=std::sqrt(X*Z/(x*z));
        profile(along,mat,{0,0,0},{0,delta.size(),0},std::max(x,X),std::max(z,Z),
                std::min(1.,1./ratio),std::min(1.,ratio),.046+.199*cut);
    }
    IN_CROWD void citizen(const Actor& person,double t,Pt eye,double seatHeight=.444,
                 const Gesture& gesture=Gesture{})
#ifdef PART_CROWD
    {
        const double range=(metres(person.p)-eye).size();
        // A constrained seat still needs the two hinges. A straight
        // line from hip to ankle crosses the seat and its metal base.
        const bool chair=person.action==Action::Sit&&gesture.footwell>0.;
        if(range>591.&&!chair){distant(person,seatHeight,true);return;}
        const auto rig=Rig(person,t,seatHeight,gesture,true,range>118.);
        const double s=rig.scale,bulk=rig.bulk;
        const auto& a=rig.root;
        auto world=[&](Axes q){return Axes{a.at(q.base),a.dir(q.x),a.dir(q.y),a.dir(q.z)};};
        auto coat=world(rig.tunic),head=world(rig.head);
        const int tint=seed(person.id,person.variant)%31;
        const int pattern=seed(person.id,4819);
        const bool trade=workwear(person);
        // Fabrics, cut, eyewear and luggage are independent choices.
        // Keep seated silhouettes within their established clearances.
        const bool street=!rig.seated&&!trade&&!rig.load;
        const bool longCoat=street&&(pattern&15)<5;
        const bool bag=street&&((pattern>>4)&15)<3;
        const bool scarf=rig.seated?(tint%6==0||tint%7==3):
                          street&&((pattern>>8)&15)<4;
        const bool sling=street&&!bag&&!longCoat&&((pattern>>12)&7)==0;
        const bool rain=street&&!longCoat&&((pattern>>15)&7)==0;
        const bool shortSleeve=rig.seated?tint%5<2:
                               street&&!longCoat&&!rain&&((pattern>>18)&15)<6;
        const int upper=jacket(tint,trade,pattern);
        const int shirt=trade?legwear:tint%2?sleeve:cotton;
        const int lower=tint%5<2?harness:tint%2==1?legwear:band;
        const int backpack=tint%3==0?highViz:tint%3==1?legwear:sleeve;
        const bool glasses=rig.seated?tint%4==0:((pattern>>22)&7)<(trade?5:2);
        const bool hardHat=trade&&((pattern>>25)&7)<6;
        const bool cap=rig.seated?tint%6==1:!hardHat&&((pattern>>28)&7)==0;
        int previous=identity;
        identity=17+seed(person.id,11)%127;
        auto tone=[&](int mat){parts.back().origin=-33000.f-float(mat);};
        auto cloth=[&](int mat){if(!trade&&mat==upper)tone(17);};
        auto fabric=[&](const Axes& axis,int mat,Pt p,Pt size){box(axis,mat,p*s,size*s);};
        auto shape=[&](const Axes& axis,int mat,Pt p,Pt size){oval(axis,mat,p*s,size*s);};
        auto seam=[&](const Axes& axis,int mat,Pt p,Pt q,double radius){shaft(axis,mat,p*s,q*s,s*radius);};
        auto clay=[&](const Axes& axis,Pt p,Pt size,int material=0){
            shape(axis,cotton,p,size);tone(material);
        };
        auto line=[&](const Axes& axis,Pt p,Pt q,double r,int material=0){
            seam(axis,cotton,p,q,r);tone(material);
        };
        const bool middle=range<78.,near=range<29.,full=range<11.,fine=range<4.7;
        // Keep head, separated legs and jacket hue even when each
        // becomes a single pixel. Add supports at their physical scale.
        if(range>118.){
            if(chair)shape(coat,upper,{0,.243,0},{.461*bulk,.690,.293});
            else shape(coat,upper,{0,.205,0},{.461*bulk,.753,.293});
            cloth(upper);
            clay(head,{0,.004,0},{.185,.27,.198});
            for(int k:{0,1}){
                if(chair){
                    auto hip=rig.hip[k]-Pt{(k?1.:-1.)*.022*s,0,0};
                    shaft(a,lower,hip,rig.leg[k],s*.075);
                    shaft(a,lower,rig.leg[k],rig.ankle[k],s*.057);
                    shape(world(rig.feet[k].shoe),boots,{0,.079,.063},{.137,.142,.239});
                }else shaft(a,lower,rig.ankle[k],rig.hip[k],.081*s);
            }
            identity=previous;
            return;
        }
        // Three raised sections carry the pressure of the pelvis,
        // floating ribs and shoulder line independently of the arms.
        const double length=rig.seated?.048:longCoat?.204:rain?.122:.067;
        const double spread=longCoat?.230:rain?.216:.197;
        const double waist=rig.seated?.15:trade?.169:.18;
        const double hem=longCoat?.013*std::sin(tau*person.gait):0.;
        double advance=rig.seated?.0:(rig.leg[0].z+rig.leg[1].z)*length/(.99*s);
        // End radii agree at each join, so a change of sun angle cannot
        // reveal an overhanging ledge across the chest or abdomen.
        int panel=trade?10:7;
        auto section=[&](Pt low,Pt high,double width,double lo,double hi,double bulge){
            profile(coat,upper,low*s,high*s,width*bulk*s,width*.656*s,lo,hi,bulge);
            tone(panel++);
        };
        section({hem,-length,advance},{0,.173,.003},spread,1.,waist/spread,.025);
        section({0,.171,.003},{0,.430,.006},.206,waist/.206,1.,.058);
        section({0,.428,.006},{0,.538,-.005},.206,1.,.462,.176);
        if(middle){
            // The top of the trousers follows the moving coat centreline.
            // A fixed rear offset pierced the cloth during a long stride.
            double u=(length-.013)/(length+.172);
            shape(coat,lower,{hem*(1.-u),-.013,advance+(.003-advance)*u},{.309*bulk,.176,.212});
        }
        // The entire face is one tapered paraboloid, with a separate
        // physical bridge and pinnae. Eye and lip coordinates are on
        // the shell. They cannot detach or disappear into the skull.
        const FaceProfile face(person.id);
        const int style=face.style;
        const bool curls=style%4==1;
        const bool braid=style%5==0;
        const bool beard=style%7==1;
        if(!middle){
            clay(head,{0,.003,0},{.162,.24,.199});
            clay(head,{0,.068,-.024},{.176,.126,.184},1);
            if(hardHat||cap)shape(head,hardHat?ocher:lower,{0,.081,.013},{.213,.114,.251});
        }else{
            line(coat,{0,.476,.002},{0,.653,.03},.058);
            double beat=t*(.248+.0019*style)+.0001*(seed(person.id,1486)%10000);
            double blink=1.-ease01(std::abs(count(beat)-.52)*42.);
            double syllable=rig.voice*(.51+.31*std::sin(t*16.71)+.17*std::sin(t*23.94+style));
            double scan=t*1.684+(seed(person.id,327)%511);
            double fix=ease01((count(scan)-.81)*5.26);
            auto glance=[&](int k){
                double a=std::sin(std::floor(scan)*9.21+k),b=std::sin((std::floor(scan)+1.)*9.21+k);
                return a+(b-a)*fix;
            };
            double gx=std::clamp(.5+.41*rig.attention+.196*glance(0),0.,1.);
            double gy=std::clamp(.57+.174*glance(73)-(rig.reader?.389:.0),0.,1.);
            int portraitCode=32+int(.5+15.*blink)+16*int(.5+7.*syllable)+128*int(.5+15.*gx)+2048*int(.5+3.*gy);
            profile(head,cotton,face.chin*s,face.brow*s,
                    (.074+.0013*(style%6))*s,face.depth()*s,face.jaw(),face.crown,face.curve);
            tone(portraitCode);
            clay(head,{0,.014,-.038},{.155,.187,.142},1);
            clay(head,{0,.059,-.015},{.16,.13,.186},1);
            if(hardHat){
                shape(head,tint%3?ocher:cotton,{0,.094,-.008},{.225,.133,.237});
                shape(head,reinforce,{0,.066,.015},{.236,.031,.286});
                shape(head,tint%3?ocher:cotton,{0,.072,.019},{.239,.037,.295});
                fabric(head,legwear,{0,.114,.095},{.067,.029,.017});
                if(full){
                    // The two reinforcing ribs follow the crown. Each
                    // segment is embedded along its full contact line.
                    for(double k:{-1.,1.}){
                        double x=k*.031;
                        seam(head,tag,{x,.1447,-.073},{x,.1539,-.038},.005);
                        seam(head,tag,{x,.1539,-.038},{x,.1561,-.003},.005);
                        seam(head,tag,{x,.1561,-.003},{x,.1521,.032},.005);
                        seam(head,tag,{x,.1521,.032},{x,.1408,.066},.005);
                    }
                    fabric(head,tag,{0,.114,.107},{.029,.018,.006});
                }
            }else if(cap){
                shape(head,lower,{0,.073,-.015},{.193,.116,.212});
                shape(head,lower,{0,.047,.079},{.172,.026,.173});
                fabric(head,tag,{0,.083,.086},{.051,.019,.016});
            }else{
                double side=style%2?1.:-1.;
                auto parted=head.roll(.216*side);
                clay(parted,{.002*side,.083,-.022},{.17,curls?.138:.115,.184},1);
                if(curls||braid)clay(head,{0,.011,-.078},{.17,.213,.116},1);
                if(braid){
                    double w=.029*std::sin(person.gait*tau);
                    clay(head,{0,.023,-.113},{.107,.11,.102},1);
                    line(head,{0,-.018,-.111},{w,-.143,-.126},.027,1);
                    line(head,{w,-.143,-.126},{w*1.41,-.226,-.151},.019,1);
                }else if(style%3==2){
                    clay(head,{.02*side,-.028,-.101},{.124,.126,.094},1);
                }
                if(near){
                    clay(parted,{-.011*side,.087,.032},{.141,.089,.097},1);
                    if(curls){
                        for(int i=0;i<6;i++){
                            double x=(i-2.5)*.026;
                            clay(parted,{x,.103-.38*std::abs(x),.019+.013*std::cos(i*6.831)},
                                {.059,.073,.082},1);
                        }
                    }
                }
            }
            if(near){
                // A single curved ridge runs through the tip and meets
                // the face beneath the brow. No junction across the tip.
                profile(head,cotton,Pt{0.,-.041,.096}*s,Pt{0.,.023,.067}*s,
                        .012*s,.027*s,.036,.168,.449);
                tone(0);
                if(beard)clay(head,{0,-.084,.033},{.124,.084,.126},1);
                for(double side:{-1.,1.}){
                    clay(head,{side*.075,-.011,-.011},{.021,.054,.033});
                    clay(head,{side*.073,.041,-.028},{.022,.083,.117},1);
                    if(glasses){
                        auto shade=head.shift({side*.034*s,.009*s,.098*s}).yaw(side*.239);
                        shape(shade,boots,{0,0,0},{.068,.046,.017});
                        shape(shade,visor,{0,-.001,.005},{.061,.037,.011});
                        seam(head,boots,{side*.064,.019,.088},{side*.078,.009,-.017},.0035);
                        seam(head,boots,{side*.017,.011,.1},{0,.015,.101},.0028);
                    }
                    if(full){
                        clay(head,{side*.082,-.012,-.006},{.011,.036,.021},2);
                        clay(head,{side*.008,-.032,.095},{.015,.013,.018});
                        if(!hardHat&&!cap&&style%5==2){
                            auto sweep=head.roll(side*.113);
                            clay(sweep,{side*.086,-.039,-.04},{.038,.248,.082},1);
                        }
                    }
                }
            }
        }
        if(middle){
            shape(coat,shirt,{0,.535,.007},{.189,.071,.156});
            if(scarf){
                auto scarfAxis=coat.roll(.131);
                shape(scarfAxis,shirt,{.062,.53,.024},{.237,.109,.193});
                // Turn the fabric over the high point of the chest.
                // The knot joins the diagonal wrap to the hanging fold.
                auto fold=[&](Pt p,Pt q,double x,double end){
                    auto lap=(q-p).unit()*.01;
                    tailored(coat,shirt,(p-lap)*s,(q+lap)*s,x*s,.018*s,end*s,.017*s);
                };
                fold({-.058,.526,.086},{-.038,.486,.137},.031,.037);
                fold({-.038,.486,.137},{.028,.418,.156},.037,.039);
                shape(coat,shirt,{.026,.418,.155},{.091,.051,.041});
                fold({.028,.418,.156},{.053,.302,.148},.039,.042);
                fold({.053,.302,.148},{.075,.131,.121},.042,.046);
            }
            if(trade||longCoat){
                auto belt=coat.shift({0.,.132*s,0.});
                double bandWidth=waist+(rig.seated?.016:longCoat?.012:.009);
                profile(belt,band,{0,-.019*s,0},{0,.014*s,0},bandWidth*bulk*s,
                        (bandWidth*.656+.006)*s,1.,.984,.018);
                fabric(belt,toolSteel,{0,.0,bandWidth*.656+.006},{.067,.038,.011});
            }
            if(rain)shape(coat,upper,{0,.489,-.091},{.249,.217,.142});
            if(sling){
                // Follow the three actual coat panels, including the
                // moving hem, from each bag tab to the same shoulder.
                auto strap=[&](double x,double y,double sign){
                    double bottom=waist,top=.206,curvature=.058,p=.171,q=.430;
                    double start=.003,end=.006,r=.206,side=0.;
                    if(y<.172){
                        bottom=spread;top=waist;curvature=.025;p=-length;q=.173;
                        start=advance;end=.003;r=spread;side=hem*(q-y)/(q-p);
                    }else if(y>.429){
                        bottom=.206;top=.206*.462;curvature=.176;p=.428;q=.538;
                        start=.006;end=-.005;
                    }
                    double t=(y-p)/(q-p),a=x-side/bulk;
                    double square=bottom*bottom*(1.-t)+top*top*t+4.*curvature*r*r*t*(1.-t);
                    double depth=.656*std::sqrt(std::max(.0,square-a*a));
                    return Pt{x*bulk,y,start+(end-start)*t+sign*(depth+.002)};
                };
                for(double sign:{-1.,1.}){
                    auto from=Pt{-.146*bulk,.519,-.003};
                    auto edge=[&](Pt to){
                        seam(coat,harness,from,to,.014);
                        from=to;
                    };
                    edge({-.142*bulk,.501,.073*sign});
                    edge(strap(-.123,.429,sign));
                    edge(strap(-.045,.346,sign));
                    edge(strap(.046,.241,sign));
                    edge(strap(.114,.162,sign));
                    edge(strap(.157,.088,sign));
                    edge({.165,.052,.044});
                }
                auto pouch=coat.shift(Pt{.14,.026,.067}*s).yaw(.761);
                shape(pouch,backpack,{0,0,0},{.22,.209,.092});
                fabric(pouch,band,{0,.018,.036},{.164,.067,.027});
                fabric(pouch,toolSteel,{0,.002,.049},{.024,.031,.011});
            }
        }
        if(near&&trade){
            // Tangent to the upper coat at the badge centre. Its metal
            // backing sinks into the cloth while the print stays proud.
            double yaw=std::atan(.257148664/bulk);
            auto pass=coat.shift(Pt{.073*bulk,.351,.129}*s).yaw(yaw).pitch(.099);
            fabric(pass,tag,{0,0,0},{.067,.041,.009});
            fabric(pass,legwear,{-.007,.01,.005},{.044,.004,.002});
            if(full)for(int j=0;j<4;j++)fabric(pass,legwear,{-.017+j*.011,-.006,.005},{.004,.012,.002});
        }
        if(bag){
            // Cross-body strap and a stitched roll-top load, separate
            // from the articulated shoulder during a reach or a turn.
            shape(coat,backpack,{0,.283,-.153},{.312,.367,.192});
            fabric(coat,backpack,{0,.259,-.17},{.267,.286,.123});
            if(middle){
                fabric(coat,band,{0,.187,-.23},{.257,.137,.042});
                fabric(coat,backpack,{0,.221,-.256},{.247,.083,.012});
                seam(coat,backpack,{-.138,.421,-.182},{.138,.421,-.182},.047);
                for(double side:{-1.,1.}){
                    seam(coat,lower,{side*.146,.421,-.193},{side*.132,.512,-.083},.022);
                    seam(coat,lower,{side*.132,.512,-.083},{side*.126,.532,.066},.021);
                    seam(coat,lower,{side*.126,.532,.066},{side*.173,.218,.072},.019);
                    seam(coat,lower,{side*.173,.218,.072},{side*.151,.188,-.167},.016);
                    fabric(coat,lower,{side*.079,.342,-.247},{.023,.18,.018});
                    fabric(coat,toolSteel,{side*.079,.327,-.254},{.034,.037,.018});
                }
                if(full){
                    fabric(coat,tag,{0,.334,-.253},{.078,.036,.012});
                    fabric(coat,shirt,{0,.337,-.262},{.037,.019,.004});
                    seam(coat,toolSteel,{-.119,.18,-.249},{.121,.18,-.249},.0031);
                }
            }
        }
        for(int k=0;k<2;k++){
            const double side=k?1.:-1.;
            const auto leg=rig.leg[k],hip=rig.hip[k]-Pt{side*.022*s,0,0},ankle=rig.ankle[k];
            const auto elbow=rig.elbow[k],wrist=rig.wrist[k],hand=rig.palm[k];
            auto shoulder=rig.shoulder[k];
            // Ease the seam in for the widest seated riders. The crown
            // stays on this side of the midpoint between two seats.
            if(rig.seated)shoulder.x=side*std::min(side*shoulder.x,.268-.0775*s);
            auto sole=world(rig.feet[k].shoe);
            if(!middle){
                shaft(a,lower,hip,leg,s*.075);
                shaft(a,lower,leg,ankle,s*.057);
                shaft(a,upper,shoulder,elbow,s*.064);cloth(upper);
                shaft(a,upper,elbow,hand,s*.046);cloth(upper);
                shape(sole,boots,{0,.079,.063},{.137,.142,.239});
                continue;
            }
            if(!rig.seated){
                // Flexible side panels follow the thigh line. Each
                // horizontal cut must enclose the inclined trouser
                // section as the leg swings forward under the hem.
                auto local=[&](Pt p){
                    auto d=p-rig.tunic.base;
                    return Pt{d.dp(rig.tunic.x),d.dp(rig.tunic.y),d.dp(rig.tunic.z)}*(1./s);
                };
                auto h=local(hip),d=(local(leg)-h).unit();
                double dy=std::min(d.y,-.49),y2=dy*dy;
                auto centre=[&](double y){return Pt{h.x+d.x*((y-h.y)/dy),y,h.z+d.z*((y-h.y)/dy)}*s;};
                double u=y2+d.x*d.x,v=y2+d.z*d.z;
                double radius=.103*s*std::sqrt((1.+std::abs(d.x*d.z)/std::sqrt(u*v))/y2);
                // A skirt gusset is wide around the lifting thigh, then
                // tapers into the lining. Ending a full-width tube here
                // leaves an exposed horizontal ledge above either hip.
                Pt tuck=centre(.116);
                tuck.x=std::clamp(tuck.x,-.094*s,.094*s);
                tuck.z=std::clamp(tuck.z,-.047*s,.047*s);
                profile(coat,upper,centre(-length),tuck,radius*std::sqrt(u),
                        radius*std::sqrt(v),.96,.29,.357);
                cloth(upper);
            }
            tailored(a,lower,hip,leg,s*.093,s*.094,s*.062,s*.069,.52);
            tailored(a,lower,leg,ankle,s*.065,s*.073,s*.041,s*.046,.84);
            shape(a,lower,leg*(1./s),{.127,.142,.136});
            if(shortSleeve){
                auto cuff=blend(shoulder,elbow,.651);
                tailored(a,upper,shoulder,cuff,s*.072,s*.077,s*.061,s*.059,.41);cloth(upper);
                shaft(a,cotton,cuff,elbow,.047*s);tone(0);
                tailored(a,cotton,elbow,wrist,.042*s,.042*s,.027*s,.028*s,.54);tone(0);
                clay(a,elbow*(1./s),{.092,.094,.091});
            }else{
                tailored(a,upper,shoulder,elbow,s*.071,s*.074,s*.047,s*.051,.44);cloth(upper);
                tailored(a,upper,elbow,wrist,s*.051,s*.051,s*.034,s*.035,.57);cloth(upper);
                shape(a,upper,elbow*(1./s),{.101,.104,.104});cloth(upper);
                shaft(a,shirt,blend(elbow,wrist,.869),blend(elbow,wrist,1.017),.037*s);
                if(trade)shaft(a,reflector,blend(shoulder,elbow,.412),blend(shoulder,elbow,.523),.071*s);
            }
            if(!rig.seated&&rig.freeArms){
                // Deltoid and sloping yoke share their upper contour.
                // The sleeve follows the humerus through its full arc.
                auto up=(shoulder-elbow).unit(),front=rig.tunic.x.cp(up).unit();
                Axes sleeveCap{a.at(shoulder),a.dir(up.cp(front)),a.dir(up),a.dir(front)};
                double room=rig.freeArms;
                auto crown=Pt{0.,-.041,-.002}*room;
                auto capSize=blend({.155,.155,.155},{.151,.224,.164},room);
                shape(sleeveCap,upper,crown,capSize);cloth(upper);
                auto yoke=coat.roll(-side*(.337-.074*room));
                auto tucked=coat.roll(-side*.337).at(Pt{side*(.138*bulk-.151),.469,.002}*s);
                yoke.base=blend(tucked,coat.at(Pt{side*.132*bulk,.463,-.002}*s),room);
                auto size=blend({.199,.121,.161},{.216,.124,.173},room);
                shape(yoke,upper,{0,0,0},size);cloth(upper);
            }else{
                shape(a,upper,shoulder*(1./s),{.155,.155,.155});cloth(upper);
                shape(coat.roll(-side*.337),upper,{side*(.138*bulk-.151),.469,.002},{.199,.121,.161});cloth(upper);
            }
            const bool grip=rig.drink&&k==1;
            auto contact=grip?hand+rig.cup.x*(.013*s):
                         rig.reader?rig.tablet.at(Pt{side*.138,-.024,.006}*s):hand;
            shaft(a,trade?glove:cotton,wrist,contact,.028*s);
            parts.back().type=2;
            parts.back().half.y+=.023*s;
            if(!trade)tone(0);
            auto holding=[&](const Axes& item){
                return world({contact,item.y*side,item.x*(-side),item.z});
            };
            auto palmFrame=grip?holding(rig.cup):rig.reader?holding(rig.tablet):
                Axes::from(a.at(hand),a.dir(hand-wrist),a.dir({-side,0,.01}));
            if(trade)shape(palmFrame,glove,{0.,0.,-.013},{.086,.059,.096});
            else clay(palmFrame,{0.,0.,-.013},{.076,.046,.09});
            shape(sole,boots,{0,.077,.021},{.122,.132,.207});
            shape(sole,trade?reinforce:lower,{0,.057,.091},{.119,.083,.176});
            chamfer(sole,trade?seal:tint%2?cotton:boots,0,.031*s,.122*s,.278*s,.451);
            parts.back().mid=parts.back().mid+sole.z*(.045*s);
            if(near){
                shaft(a,lower,blend(leg,ankle,.792),blend(leg,ankle,.9),.056*s);
                shaft(a,legwear,blend(leg,ankle,.916),blend(leg,ankle,.973),.051*s);
                if(trade){
                    shaft(a,reflector,blend(leg,ankle,.663),blend(leg,ankle,.744),.061*s);
                    shaft(a,boots,blend(leg,ankle,.833),blend(leg,ankle,1.08),.067*s);
                }
                for(int j=0;j<3;j++){
                    fabric(sole,lacing,{0,.11-j*.009,.091+j*.021},{.081,.009,.008});
                    if(full&&j<2)shaft(a,lower,blend(hip,leg,.719+j*.067),blend(hip,leg,.745+j*.067),.076*s);
                }
                if(full){
                    auto cuff=Axes::from(a.at(blend(elbow,wrist,.886)),a.dir(wrist-elbow),a.dir({0,0,1.}));
                    if(side<0){
                        seam(cuff,legwear,{0,0,0},{0,0,.032},.043);
                        shape(cuff,visorPort,{.039,0,.011},{.013,.044,.041});
                        shape(cuff,visor,{.046,0,.011},{.004,.039,.037});
                    }
                    auto finger=[&](Pt p,Pt q,double radius){
                        if(trade)seam(palmFrame,glove,p,q,radius);
                        else line(palmFrame,p,q,radius);
                        // Extend the long radius past each joint for a
                        // rounded pad and overlapping knuckles in flexion.
                        auto& bone=parts.back();
                        bone.type=2;
                        bone.half.y+=1.33*radius*s;
                    };
                    if(grip){
                        // Wrap two phalanges around the cylinder. Each
                        // pad is tangent to the side. Oppose the thumb.
                        auto wrap=[](double x,double turn,double radius=.051){
                            return Pt{x,.056-radius*std::cos(turn),radius*std::sin(turn)-.003};
                        };
                        for(int i=0;i<4;i++){
                            double x=(i-1.5)*.0176;
                            double a=.772-.052*std::abs(i-1);
                            finger(wrap(x,.084),wrap(x,a+.084),.0097);
                            finger(wrap(x,a+.084),wrap(x,2.*a+.084,.049),.0086);
                        }
                        finger(wrap(.021,-.231,.057),wrap(.033,-.914,.054),.014);
                        if(fine)finger(wrap(.033,-.914,.054),wrap(.032,-1.524,.051),.0116);
                    }else if(rig.reader){
                        // Four pads on the back of the slate oppose a
                        // thumb resting on its bezel, clear of the text.
                        for(int i=0;i<4;i++){
                            double x=(i-1.5)*.0176,reach=.064-.006*std::abs(i-1);
                            Pt base{x,.006,.017},tip{x,.038,.014};
                            finger(base,tip,.0097);
                            finger(tip,{x,reach,.013},.0086);
                        }
                        finger({.016*side,.0,-.030},{.033*side,.023,-.031},.014);
                        if(fine)finger({.033*side,.023,-.031},{.047*side,.034,-.027},.0116);
                    }else{
                        double curl=rig.load?.043:.028;
                        if(rig.freeArms)curl-=.007*rig.freeArms*(1.-std::sin(.91*t+identity+side));
                        for(int i=0;i<4;i++){
                            double x=(i-1.5)*.0176;
                            double reach=.067-.006*std::abs(i-1);
                            Pt base{x,0,.012},tip{x,.013,reach};
                            finger(base,tip,.0097);
                            finger(tip,{x,curl,reach-.009},.0086);
                        }
                        finger({.021*side,.014,-.027},{.041*side,.026,.011},.014);
                        if(fine)finger({.041*side,.026,.011},{.027*side,.03,.032},.0116);
                    }
                }
            }
        }
        equipment(rig,person,near,full);
        identity=previous;
    }
#else
    ;
#endif
};
}
