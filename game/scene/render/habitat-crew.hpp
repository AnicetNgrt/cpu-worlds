#pragma once
#include "parts.hpp"
#include "habitat-gait.hpp"
namespace peri::metropolis {
enum Fabric:int {
    cotton=40,reinforce,reflector,highViz,ocher,legwear,band,sleeve,
    visor,visorGold,seal,harness,visorRim,tag,glove,boots,visorHead,
    lacing,polymer,worklight,toolSteel,carry,visorCollar,visorPort
};
}
#include "habitat-attire.hpp"
namespace peri::metropolis {
struct Crew:Clothes {
    IN_CROWD void person(const Actor& person,double t,Pt eye,bool protectedSpace=true,
                double seatHeight=.444,const Gesture& gesture=Gesture{})
#ifdef PART_CROWD
    {
        const double range=(metres(person.p)-eye).size();
        if(range>591.){distant(person,seatHeight,false);return;}
        const auto rig=Rig(person,t,seatHeight,gesture,false,range>126.);
        const double s=rig.scale,bulk=rig.bulk;
        const auto& a=rig.root;
        auto world=[&](Axes q){return Axes{a.at(q.base),a.dir(q.x),a.dir(q.y),a.dir(q.z)};};
        auto coat=world(rig.tunic),head=world(rig.head);
        const int tint=seed(person.id,person.variant)%9;
        const int upper=tint==0?highViz:tint==1?ocher:tint==2?sleeve:cotton;
        const int trim=tint==7?highViz:tint%2?sleeve:ocher;
        const int lower=tint%3==0?legwear:upper;
        const int shell=tint==1?highViz:visorHead;
        int previous=identity;
        identity=17+seed(person.id,11)%127;
        auto suit=[&](const Axes& axis,int mat,Pt p,Pt size){box(axis,mat,p*s,size*s);};
        auto sphere=[&](const Axes& axis,int mat,Pt p,Pt size){oval(axis,mat,p*s,size*s);};
        auto cable=[&](const Axes& axis,int mat,Pt p,Pt q,double radius){shaft(axis,mat,p*s,q*s,s*radius);};
        const bool near=range<44.,full=range<13.,fine=range<5.5;
        if(range>126.){
            sphere(coat,upper,{0,.216,0},{.51*bulk,.728,.321});
            sphere(head,shell,{0,.004,0},{.29,.315,.309});
            shaft(a,lower,rig.ankle[0],rig.hip[0],.097*s);
            shaft(a,lower,rig.ankle[1],rig.hip[1],.097*s);
            identity=previous;
            return;
        }
        // Segmented, non-spherical pressure garment. Axis dimensions control
        // clothing fit separately from the armature and the mass of the boots.
        profile(coat,upper,Pt{0.,-.088,-.007}*s,Pt{0.,.236,.008}*s,.182*bulk*s,.133*s,.873,.779,.295);
        profile(coat,upper,Pt{0.,.177,.006}*s,Pt{0.,.527,.0}*s,.207*bulk*s,.149*s,.716,.876,.318);
        profile(coat,upper,Pt{0.,.44,.0}*s,Pt{0.,.561,.0}*s,.211*bulk*s,.139*s,.978,.534,.183);
        sphere(head,shell,{0,.004,0},{.29,.315,.309});
        sphere(head,visorRim,{0,.004,.049},{.279,.271,.272});
        sphere(head,visorGold,{0,.007,.063},{.264,.238,.271});
        cable(coat,visorCollar,{0,.521,0},{0,.571,0},.123);
        if(near){
            cable(coat,seal,{0,.522,0},{0,.534,0},.132);
            cable(coat,visorRim,{0,.551,0},{0,.565,0},.129);
            cable(coat,band,{0,.135,0},{0,.194,0},.158*bulk);
            suit(coat,harness,{0,.167,.118},{.202,.061,.063});
            suit(coat,visorPort,{0,.165,.154},{.073,.046,.023});
            suit(coat,seal,{0,.398,.138},{.228,.119,.078});
            suit(coat,polymer,{0,.405,.159},{.213,.108,.056});
            suit(coat,visor,{-.025,.418,.191},{.106,.054,.017});
            suit(coat,tag,{.067,.441,.193},{.038,.017,.013});
            if(full){
                suit(coat,worklight,{-.059,.429,.2},{.016,.005,.002});
                suit(coat,route,{-.046,.417,.2},{.044,.003,.002});
                suit(coat,highViz,{0,.405,.2},{.01,.003,.002});
                for(int i=0;i<4;i++)suit(coat,i==2?ocher:band,{.033*i-.049,.372,.194},{.021,.009,.011});
                suit(coat,seal,{0,.276,.138},{.156,.009,.021});
                suit(coat,tag,{0,.295,.141},{.156,.031,.013});
                for(int j=0;j<15;j++){
                    double x=(j-7)*.0085;
                    if(seed(person.id,j)%6)suit(coat,seal,{x,.296,.149},{.0028+.0008*(j%3),.021,.0021});
                }
            }
        }
        // A replaceable twin-cartridge breathing pack, top beacon and two
        // oxygen couplings. A routed hose attaches to the shell at the waist.
        if(protectedSpace&&!rig.seated){
            suit(coat,reinforce,{0,.343,-.178},{.306,.414,.16});
            suit(coat,visorHead,{0,.346,-.216},{.277,.396,.13});
            if(near){
                suit(coat,band,{0,.317,-.282},{.228,.074,.019});
                suit(coat,highViz,{0,.358,-.286},{.241,.016,.013});
                suit(coat,vent,{0,.469,-.285},{.225,.074,.021});
                suit(coat,worklight,{0,.552,-.211},{.044,.023,.032});
                for(double side:{-1.,1.}){
                    double x=side*.144;
                    cable(coat,visorPort,{x,.16,-.209},{x,.471,-.209},.043);
                    cable(coat,seal,{x,.183,-.209},{x,.211,-.209},.046);
                    cable(coat,band,{x,.415,-.209},{x,.437,-.209},.046);
                    sphere(coat,polymer,{x,.471,-.209},{.086,.072,.086});
                    if(full){
                        Pt q{x,.183,-.206};
                        for(int j=1;j<=9;j++){
                            const double v=j/9.;
                            Pt p{x+side*.043*std::sin(v*tau*.5),.183-.091*std::sin(v*tau*.5)+.028*v,-.206+.297*v};
                            cable(coat,seal,q,p,.0147);
                            sphere(coat,reinforce,p,{.032,.032,.032});
                            q=p;
                        }
                        sphere(coat,visorPort,q,{.056,.05,.058});
                    }
                }
            }
        }
        for(int k=0;k<2;k++){
            const double side=k?1.:-1.;
            const auto leg=rig.leg[k],hip=rig.hip[k],ankle=rig.ankle[k];
            const auto shoulder=rig.shoulder[k],elbow=rig.elbow[k],wrist=rig.wrist[k],hand=rig.palm[k];
            auto sole=world(rig.feet[k].shoe);
            if(range>70){
                shaft(a,lower,hip,leg,s*.077);
                shaft(a,lower,leg,ankle,s*.068);
                shaft(a,upper,shoulder,elbow,s*.064);
                shaft(a,upper,elbow,hand,s*.052);
                suit(sole,boots,{0,.056,.046},{.139,.11,.286});
                continue;
            }
            tailored(a,lower,hip,leg,s*.09,s*.105,s*.067,s*.072);
            tailored(a,lower,leg,ankle,s*.074,s*.081,s*.061,s*.055);
            sphere(a,lower,hip*(1./s),{.19,.188,.19});
            sphere(a,reinforce,leg*(1./s),{.148,.143,.167});
            tailored(a,upper,shoulder,elbow,s*.087,s*.078,s*.054,s*.056);
            tailored(a,upper,elbow,wrist,s*.063,s*.063,s*.044,s*.043);
            sphere(a,upper,shoulder*(1./s),{.171,.166,.169});
            sphere(a,reinforce,elbow*(1./s),{.118,.123,.119});
            sphere(a,glove,hand*(1./s),{.094,.13,.108});
            sphere(sole,boots,{0,.103,.057},{.157,.171,.245});
            sphere(sole,reinforce,{0,.079,.095},{.151,.113,.178});
            chamfer(sole,seal,0,.053*s,.144*s,.278*s,.36,1.,1.,0,.0);
            parts.back().mid=parts.back().mid+sole.z*(.045*s);
            chamfer(sole,reinforce,.048*s,.078*s,.142*s,.267*s,.335,.964,.95);
            parts.back().mid=parts.back().mid+sole.z*(.044*s);
            if(!near)continue;
            auto stripe=[&](int mat,Pt from,Pt to,double x,double y,double radius){
                shaft(a,mat,blend(from,to,x),blend(from,to,y),s*radius);
            };
            stripe(visorRim,leg,ankle,.77,.867,.075);
            stripe(seal,leg,ankle,.866,.928,.074);
            stripe(boots,leg,ankle,.916,1.077,.077);
            stripe(trim,leg,ankle,.62,.686,.078);
            stripe(reflector,leg,ankle,.69,.746,.077);
            stripe(reinforce,hip,leg,.575,.641,.084);
            stripe(trim,shoulder,elbow,.177,.408,.081);
            stripe(reflector,shoulder,elbow,.406,.469,.074);
            stripe(visorCollar,elbow,wrist,.798,.856,.055);
            stripe(seal,elbow,wrist,.86,.956,.054);
            stripe(glove,wrist,hand,-.12,.816,.047);
            auto thigh=Axes::from(a.at(blend(hip,leg,.424)),a.dir(leg-hip),a.dir({0,0,1}));
            suit(thigh,reinforce,{side*.081,0,0},{.041,.118,.15});
            suit(thigh,upper,{side*.098,.004,0},{.034,.112,.132});
            suit(thigh,band,{side*.119,0,-.027},{.016,.126,.024});
            auto shin=Axes::from(a.at(leg),a.dir(ankle-leg),a.dir({0,0,1}));
            sphere(shin,band,{0,.059,.013},{.118,.08,.157});
            sphere(shin,polymer,{0,.082,.021},{.104,.036,.127});
            auto arm=Axes::from(a.at(blend(shoulder,elbow,.292)),a.dir(elbow-shoulder),a.dir({0,0,1}));
            suit(arm,tag,{side*.08,.004,.002},{.013,.079,.056});
            cable(head,seal,{side*.119,.008,.006},{side*.152,.008,.006},.067);
            cable(head,shell,{side*.148,.008,.006},{side*.163,.008,.006},.058);
            cable(head,visorPort,{side*.161,.008,.006},{side*.167,.008,.006},.039);
            suit(head,harness,{side*.117,.091,.064},{.053,.053,.106});
            sphere(head,worklight,{side*.117,.091,.12},{.035,.037,.019});
            if(!full)continue;
            for(int j=0;j<3;j++){
                double v=.55+j*.061;
                stripe(reinforce,shoulder,elbow,v,v+.057,.075-j*.0023);
                stripe(upper,elbow,wrist,.18+.074*j,.215+.074*j,.064-j*.002);
                stripe(lower,hip,leg,.714+.075*j,.747+.075*j,.085-j*.003);
                stripe(legwear,leg,ankle,.18+.046*j,.21+.046*j,.083-j*.0018);
                suit(sole,lacing,{0,.029,.048+j*.035},{.141,.017,.021});
                suit(sole,reinforce,{0,.153-j*.011,.089+j*.023},{.129,.018,.012});
            }
            suit(sole,boots,{0,.044,-.08},{.134,.064,.034});
            suit(sole,lacing,{side*.072,.082,-.006},{.019,.025,.13});
            cable(head,band,{side*.164,.011,0},{side*.173,.011,0},.027);
            cable(head,seal,{side*.115,-.043,.044},{side*.096,-.09,.154},.012);
            if(fine){
                auto palmFrame=Axes::from(a.at(hand),a.dir(hand-wrist),a.dir({-side,0,.01}));
                for(int digit=0;digit<4;digit++){
                    const double u=(digit-1.5)*.0219;
                    Pt q{u,0,.016},p{u+.003*side,.004,.062};
                    cable(palmFrame,glove,q,p,.0144);
                    Pt knuckle{p.x,.019,.079-.007*std::abs(digit-1)};
                    cable(palmFrame,glove,p,knuckle,.0132);
                    sphere(palmFrame,reinforce,knuckle,{.026,.03,.027});
                    cable(palmFrame,glove,knuckle,{p.x,.041,.067-.007*std::abs(digit-1)},.012);
                }
                cable(palmFrame,glove,{-.02,.029,-.021},{-.047,.049,.015},.019);
                cable(palmFrame,reinforce,{-.047,.049,.015},{-.02,.061,.041},.016);
                for(int j=0;j<5;j++){
                    double theta=tau*j/5;
                    sphere(head,band,{side*.164,.008+.049*std::sin(theta),.006+.049*std::cos(theta)},{.012,.011,.011});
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
