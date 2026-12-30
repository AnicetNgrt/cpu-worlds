#pragma once
#include "habitat-crew.hpp"
#include "citizens.hpp"
#include "metro-cabin.hpp"

namespace peri::metropolis::metro {
// The public guideway supplies the reversible car's length, hand of
// platform, aperture phase and actual share of occupied places. Local
// metres: X on the rail, Y out of the deck and Z toward the right wall.
struct Saloon {
    using Kit=yard::Kit;
    using Axes=yard::Axes;
    using Pt=colonies::Pt;
    using Form=colonies::Form;
    using Finish=Carriage;
    static constexpr double pi=3.14159265358979323846;
    static constexpr double floor=.414, pitch=.961;
    static constexpr double wall=1.106, step=.444;
    static int policy(){
        static const int bits=[](){
            const char* p=std::getenv("PERI_TRANSIT");
            return p?std::atoi(p)&127:127;
        }();return bits;
    }
    static uint32_t mix(uint32_t x){return civic::traffic::variant(x);}
    Kit& q;
    double l,opening,load,time,range;
    unsigned id;
    int side,body,level,paint;
    int decoration=policy();
    double seating()const{return l-3.63;}
    int seats()const{return std::max(3,int(std::floor(2.*seating()/pitch)));}
    int runs()const{return std::max(2,int(std::round(2*seating()/1.641)));}
    // The local texture chart stays on the vehicle through a reversal.
    void tag(int tag){q.parts.back().origin=Finish::start+float(tag);}
    // A car keeps the same batch of bronze fittings and upholstery
    // through both reversals and all levels of geometric detail.
    int series()const{return int(mix(id+uint32_t(947*body))&3u);}
    int inlay()const{return body?Finish::copper:Finish::jade;}
    int cushion(unsigned key)const{
        int plain=body?Finish::wine:Finish::teal;
        bool end=(key&15)<3;
        switch(series()){
            case 1:return end?plain:Finish::indigo;
            case 2:return end?Finish::sienna:Finish::sage;
            case 3:return end?Finish::indigo:plain;
            default:return end?Finish::sienna:plain;
        }
    }
    void box(const Axes& a,int skin,Pt p,Pt size,int f){
        q.box(a,skin,p,size);tag(f);
    }
    void rod(const Axes& a,int skin,Pt p,Pt target,double radius,int f){
        if((target-p).size()<.0001)return;
        q.shaft(a,skin,p,target,radius);tag(f);
    }
    void oval(const Axes& a,int skin,Pt p,Pt size,int f){
        q.oval(a,skin,p,size);tag(f);
    }
    void arc(const Axes& a,int skin,Kit::Frame start,Kit::Frame end,int f){
        q.loft(a,skin,start,end);tag(f);
    }
    void deck(){
        Axes a;
        auto tube=a.yaw(pi*.5);
        // Suspended traction raft below a laminated walking deck.
        arc(tube,gunmetal,{-l+.14,0,.225,.788,.177,.307},{l-.14,0,.225,.788,.177,.307},Finish::iron);
        arc(tube,paint,{-l+.087,0,.334,1.116,.079,.15},{l-.087,0,.334,1.116,.079,.15},Finish::shell);
        box(a,footway,{0,.400,0},{2*l-.38,.028,2.218},Finish::cork);
        arc(tube,gunmetal,{-l+.167,0,2.613,.924,.155,.38},{l-.167,0,2.613,.924,.155,.38},Finish::iron);
        box(a,enameled,{0,2.513,0},{2*l-.61,.107,1.171},Finish::ivory);
        for(double s:{-1.,1.}){
            auto rim=a.shift({0,2.589,s*.927}).pitch(.707*s);
            box(rim,paint,{0,0,0},{length()-.85,.126,.438},Finish::shell);
            box(a,paint,{0,2.478,s*1.061},{length()-.82,.181,.144},Finish::shell);
            box(a,bronze,{0,2.411,s*1.104},{length()-.94,.036,.068},Finish::copper);
            if(level<1)continue;
            // Recessed luminaire housed between staggered wooden cants.
            auto cove=a.shift({0,2.493,s*.767}).pitch(s*.24);
            box(cove,gunmetal,{0,.058,0},{length()-1.072,.162,.407},Finish::iron);
            box(cove,brick,{0,-.013,-s*.174},{length()-1.08,.109,.086},Finish::wood);
            box(cove,bronze,{0,-.017,s*.169},{length()-1.076,.042,.063},Finish::copper);
            box(cove,polymer,{0,-.033,0},{length()-1.094,.034,.216},Finish::shade);
            if(level>=2){
                for(int j:{-1,1}){
                    rod(cove,bronze,{-l+.527,-.061,j*.118},{l-.527,-.061,j*.118},.009,Finish::gold);
                    box(a,bronze,{0,.4138,s*(.431+j*.023)},{length()-.72,.003,.008},Finish::copper);
                }
            }
            // Longitudinal glow in the ceiling, with a second
            // reflected edge inside the timber return.
            box(a,iron,{0,2.43,.32*s},{length()-.92,.071,.168},Finish::iron);
            box(a,polymer,{0,2.403,.268*s},{length()-.936,.023,.039},Finish::halo);
            for(int j=0;j<3;j++)
                box(a,brick,{0,2.43,(.447+j*.067)*s},{length()-.911,.069,.061},Finish::wood);
        }
        if(level>0){
            // Central fluted air return, flush reading lights and access
            // panels, with a matched longitudinal datum on the floor.
            box(a,brick,{0,2.48,0},{length()-.809,.092,.441},Finish::wood);
            int count=runs()+3;
            for(int j=0;j<count;j++){
                double x=(j+.5-.5*count)*(length()-.89)/count;
                oval(a,iron,{x,2.435,0},{.465,.079,.219},Finish::iron);
                oval(a,polymer,{x,2.414,0},{.422,.062,.171},Finish::diffuser);
                if(level>=2){
                    for(int s:{-1,1})box(a,bronze,{x,2.427,.136*s},{.592,.022,.012},Finish::gold);
                }
            }
        }
    }
    double length()const{return 2*l;}
    // Laminated hoops carry the overhead straps. A diverging inner
    // branch stiffens each window return without cutting the eye line.
    void hoop(double x,int sidewall,bool edge){
        auto h=Axes{}.shift({x,0,0});
        double s=sidewall;
        auto y=Axes{h.base,h.x,h.z,h.y};
        double w=edge?.058:.038;
        if(level<1){
            box(h,paint,{0,1.647,wall*s},{2*w,1.437,.072},Finish::shell);
            return;
        }
        arc(y,paint,{.982,0,s*1.075,w*1.42,.061,.32},{1.308,0,s*1.09,w,.046,.33},Finish::shell);
        arc(y,paint,{1.308,0,s*1.09,w,.046,.33},{2.005,0,s*1.094,.92*w,.041,.37},Finish::shell);
        arc(y,paint,{2.005,0,s*1.094,.92*w,.041,.37},{2.327,0,s*1.021,1.34*w,.108,.41},Finish::shell);
        rod(h,bronze,{0,1.02,s*1.023},{0,2.06,s*1.033},.019,Finish::gold);
        if(edge)return;
        arc(y,brick,{1.77,0,s*1.056,.56*w,.039,.41},{2.073,0,s*.991,w,.054,.4},Finish::wood);
        arc(y,brick,{2.072,0,s*.991,w,.054,.4},{2.221,0,s*.871,1.41*w,.070,.41},Finish::wood);
        if(level<2)return;
        // The braces land inside one of the three longitudinal
        // timber bearers at 2.396 m. Earlier tips ended below the roof.
        const int shape=series();
        const double rail=.447+.067*((shape+1)%3);
        for(double d:{-1.,1.}){
            const Pt joint{d*(.114+.033*shape),2.251+.017*(shape&1),s*(.765+.031*(shape&1))};
            rod(h,bronze,{0,2.047,s*.985},joint,.022,Finish::copper);
            rod(h,bronze,joint,{d*(.247+.035*shape),2.411,s*rail},.018,Finish::gold);
            if(level>=3)
                rod(h,iron,{d*w,1.006,s*1.081},{d*w,2.233,s*1.084},.009,Finish::seal);
        }
    }
    void vestibule(int sign){
        Axes a;
        // Tapered exterior cowling. Leave a real sightline over the
        // padded bulkhead at the end of the car and between each rib.
        auto end=a.yaw(sign*pi*.5);
        arc(end,paint,{l-1.11,0,.746,1.124,.451,.202},{l-.196,0,.757,1.006,.442,.361},Finish::shell);
        arc(end,paint,{l-.198,0,.757,1.006,.442,.361},{l,0,.687,.814,.287,.542},Finish::shell);
        arc(end,brick,{l-1.207,0,.827,.931,.411,.28},{l-1.08,0,.827,.967,.449,.281},Finish::wood);
        arc(end,paint,{l-1.133,0,2.448,1.058,.214,.276},{l-.197,0,2.381,.918,.132,.332},Finish::shell);
        box(end,gunmetal,{0,.653,l-.013},{1.552,.183,.124},Finish::iron);
        for(double s:{-1.,1.}){
            rod(end,gunmetal,{s*.947,1.123,l-.187},{s*.821,2.391,l-.661},.109,Finish::iron);
            rod(end,enameled,{s*1.067,1.163,l-.901},{s*1.023,2.457,l-1.18},.071,Finish::ivory);
            box(end,polymer,{s*.599,.906,l-.014},{.371,.055,.061},Finish::headlight);
            if(level<1)continue;
            rod(end,bronze,{s*.728,1.053,l-.641},{s*.668,2.391,l-.844},.036,Finish::gold);
            oval(end,iron,{s*.803,.929,l-1.212},{.126,.137,.053},Finish::iron);
            oval(end,highViz,{s*.803,.929,l-1.245},{.092,.105,.032},Finish::push);
            // Weather strip and serpentine corner console.
            auto port=end.shift({0,0,l-1.174});
            auto desk=port.shift({0,1.268,-.103}).pitch(.247);
            if(s<0){
            box(port,brick,{0,1.207,-.064},{1.741,.089,.256},Finish::wood);
            box(port,bronze,{0,1.214,-.194},{1.626,.019,.016},Finish::gold);
            box(port,iron,{0,.836,-.076},{1.087,.541,.096},Finish::iron);
            box(port,polymer,{0,.876,-.131},{.996,.364,.023},Finish::map);
            }
            box(port,bronze,{s*.603,.808,-.115},{.092,.636,.037},Finish::copper);
            if(level>1)box(desk,iron,{s*.336,0,0},{.511,.044,.214},Finish::iron);
        }
        if(level>=1){
            box(end,iron,{0,.238,l-1.28},{1.619,.311,1.768},Finish::iron);
            for(double s:{-1.,1.})rod(end,gunmetal,{-.718,.19,l-1.31+s*.485},{.718,.19,l-1.31+s*.485},.175,Finish::iron);
            box(end,iron,{0,2.392,l-1.111},{1.478,.347,.203},Finish::iron);
            box(end,polymer,{0,2.348,l-1.219},{1.292,.188,.024},Finish::map);
        }
    }
    void gate(int end){
        const double s=side;
        auto frame=Axes{}.shift({end*(l-2.49),0,0});
        // Doors demount outboard before they travel. The threshold is
        // continuous with both floor and platform. Both leaves disappear
        // wholly outside a 1.46 m boarding line at the stop.
        double spread=.372+.742*opening,pop=.031*std::min(1.,opening*7.);
        box(frame,gunmetal,{0,.385,s*1.164},{1.78,.057,.329},Finish::iron);
        box(frame,iron,{0,.413,s*1.019},{1.574,.012,.22},Finish::sill);
        box(frame,iron,{0,2.482,s*1.018},{1.808,.153,.176},Finish::iron);
        if(level>0){
            box(frame,polymer,{0,2.451,s*.928},{1.386,.079,.025},opening>.85?Finish::way:Finish::indicator);
            box(frame,bronze,{0,.418,s*.871},{1.561,.011,.036},Finish::gold);
        }
        for(double direction:{-1.,1.}){
            auto door=frame.shift({direction*spread,0,s*(1.111+pop)});
            // Two glazing openings per slide. The occupant sees the
            // entire portal release, including a bright edge and a handle.
            box(door,paint,{0,.732,0},{.736,.631,.045},Finish::shell);
            box(door,paint,{0,2.166,0},{.736,.364,.048},Finish::shell);
            for(double d:{-1.,1.}){
                box(door,paint,{d*.336,1.536,0},{.061,1.014,.045},Finish::shell);
                if(level>0){
                    box(door,seal,{d*.294,1.526,0},{.021,1.039,.036},Finish::seal);
                    box(door,seal,{0,1.52+d*.464,0},{.604,.026,.042},Finish::seal);
                }
            }
            box(door,seal,{-direction*.362,1.392,0},{.021,1.944,.086},Finish::seal);
            box(frame,paint,{direction*.797,1.386,1.043*s},{.085,1.946,.118},Finish::shell);
            if(!level)continue;
            box(door,brick,{0,.761,-s*.032},{.62,.49,.032},Finish::wood);
            box(door,polymer,{0,.514,-s*.071},{.682,.098,.021},Finish::sill);
            for(double d:{-1.,1.})box(door,bronze,{0,1.526+d*.504,-s*.029},{.659,.024,.021},Finish::gold);
            rod(frame,bronze,{direction*.839,.448,s*.88},{direction*.839,2.31,s*.88},.026,Finish::gold);
            if(level>1){
                box(door,piston,{0,1.011,-s*.04},{.31,.079,.048},Finish::iron);
                oval(door,polymer,{0,1.012,-s*.066},{.07,.07,.018},Finish::push);
                for(double d:{-1.,1.})box(door,bronze,{d*.208,1.044,-s*.041},{.063,.044,.027},Finish::copper);
                box(door,polymer,{0,2.118,-s*.039},{.511,.133,.035},Finish::map);
                box(frame,bronze,{direction*.831,1.106,s*.884},{.075,.094,.069},Finish::copper);
            }
        }
    }
    void window(int s,double a,double b){
        if(b-a<.08)return;
        auto local=Axes{}.shift({(a+b)*.5,0,0});
        double width=b-a;
        box(local,paint,{0,.734,s*1.071},{width+.006,.718,.097},Finish::shell);
        box(local,paint,{0,1.054,s*1.098},{width+.01,.106,.08},inlay());
        if(!level)return;
        box(local,bronze,{0,1.116,s*1.072},{width+.013,.039,.127},Finish::copper);
        box(local,bronze,{0,.541,s*1.071},{width,.026,.133},Finish::gold);
        box(local,brick,{0,1.131,s*1.065},{width,.061,.068},Finish::wood);
        box(local,seal,{0,1.151,s*1.095},{width,.044,.067},Finish::seal);
        box(local,seal,{0,2.222,s*1.083},{width,.067,.067},Finish::seal);
        if(level>=2)for(double sign:{-1.,1.}){
            auto at=local.shift({sign*(width*.5-.122),0,0});
            rod(at,bronze,{-sign*.117,1.15,s*1.081},{sign*.076,1.296,s*1.081},.019,Finish::copper);
            rod(at,bronze,{-sign*.127,2.207,s*1.081},{sign*.076,2.004,s*1.081},.021,Finish::copper);
        }
    }
    void cradle(const Axes& a,int fabric){
        auto y=Axes{a.base,a.x,a.z,a.y};
        // At long range the pocket and upholstery retain the same
        // contact plane and back height. A single block would stand
        // inside the rider's hips and leave the chair unsupported.
        if(level<2){
            arc(a,brick,{-.205,0,.732,.253,.061,.328},{.226,0,.752,.224,.036,.624},Finish::wood);
            arc(a,band,{-.203,0,.802,.222,.056,.236},{.211,0,.792,.225,.057,.412},fabric);
            arc(y,band,{.782,0,-.143,.209,.047,.325},{1.278,0,-.233,.148,.037,.523},fabric);
            return;
        }
        // One 458 mm formed cushion on a sprung pocket. Eased shoulders
        // and a rolled leading edge are independent of the window pitch.
        arc(a,brick,{-.205,0,.732,.253,.061,.328},{.187,0,.746,.255,.057,.349},Finish::wood);
        arc(a,brick,{.187,0,.746,.255,.057,.349},{.226,0,.752,.224,.036,.624},Finish::wood);
        arc(a,band,{-.203,0,.802,.222,.056,.236},{.132,0,.795,.239,.064,.412},fabric);
        arc(a,band,{.132,0,.795,.239,.064,.412},{.223,0,.771,.209,.029,.578},fabric);
        arc(y,brick,{.701,0,-.220,.246,.052,.283},{1.184,0,-.281,.235,.035,.307},Finish::wood);
        arc(y,band,{.782,0,-.143,.209,.047,.325},{.982,0,-.181,.224,.074,.322},fabric);
        arc(y,band,{.982,0,-.181,.224,.074,.322},{1.242,0,-.226,.202,.064,.437},fabric);
        arc(y,band,{1.242,0,-.226,.202,.064,.437},{1.278,0,-.233,.148,.037,.523},fabric);
        if(level<3)return;
        for(double d:{-1.,1.}){
            rod(a,bronze,{d*.234,.746,-.086},{d*.213,1.198,-.178},.011,Finish::copper);
            rod(a,band,{d*.209,.821,-.178},{d*.209,.822,.14},.005,Finish::piping);
            rod(a,band,{d*.172,.842,-.108},{d*.173,.992,-.131},.003,Finish::piping);
            if(d>0){
                rod(a,bronze,{d*.269,.741,-.114},{d*.269,1.038,.057},.017,Finish::gold);
                rod(a,bronze,{d*.269,1.038,.057},{d*.269,1.038,.188},.018,Finish::gold);
                oval(a,brick,{d*.269,1.060,.101},{.029,.031,.258},Finish::wood);
            }
        }
    }
    void traveller(const Axes& a,unsigned passenger,double perceived,bool narrow=false){
        // Begin with the shared two-leg IK sitting rig, in the floor
        // frame. Keep the camera and its free-look cone in the aisle.
        civic::Actor subject{};
        subject.id=passenger&0x07ffffffu;
        subject.kind=civic::Kind::Person;
        subject.action=civic::Action::Sit;
        subject.variant=mix(passenger);
        subject.phase=float((passenger&255u)*(1./255.));
        subject.p={0,0,0};subject.forward={0,0,1};subject.up={0,1,0};
        auto seated=a.shift({0,floor,narrow?.084:.086});
        Crew actor;
        Gesture pose{};
        if(narrow)pose.footwell=.309;
        // Append directly into the car's storage. Only the newly
        // emitted passenger belongs to this seat and material chart.
        const auto first=q.parts.size();
        actor.parts.swap(q.parts);
        actor.citizen(subject,time,{perceived,0,0},step,pose);
        actor.parts.swap(q.parts);
        for(auto i=first;i<q.parts.size();++i){
            auto& f=q.parts[i];
            f.mid=seated.at(f.mid);
            f.u=seated.dir(f.u);f.v=seated.dir(f.v);f.w=seated.dir(f.w);
            f.origin=f.origin<=-33000.f?5300000.f+(-33000.f-f.origin):5300016.f;
        }
    }
    static void aisle(Gesture& pose,double z,double angle){
        const double edge=std::abs(z),inside=1.-ease01((edge-.21)/.25);
        if(inside<=0.)return;
        pose.across={-std::cos(angle),0,-std::sin(angle)};
        pose.low=-.385-z;pose.high=.385-z;pose.guide=inside;
        pose.narrow=inside*ease01((edge-.039)/.125);
        pose.turnTo(z<0?1.:-1.);
    }
    void bench(int s){
        double end=seating();
        int n=seats();
        double width=end*2/n;
        // Run the two rows in opposite directions, along the car.
        // Through riders keep their feet in a footwell under the next
        // cushion. The aisle stays open for two people to pass on foot.
        auto bank=Axes{}.shift({0,0,s*.735}).yaw(-s*pi*.5);
        uint32_t shift=mix(id^0x2fb3107u);
        // The published aggregate is cleared at arrival and stamped
        // again near dispatch. It cannot identify a particular seated
        // person. Through riders retain their places on this service.
        // The changing occupants travel through the two real portals.
        int riders=std::min(n,2+int(mix(shift^0x18a769bu)%unsigned(1+n/2)));
        for(int j=0;j<n;j++){
            uint32_t key=mix(shift+uint32_t(2*j+(s>0)));
            int rank=0;
            // Both sides use one permutation of the individual seats.
            for(int k=0;k<2*n;k++)rank+=mix(shift+uint32_t(k))<key;
            auto at=bank.shift({0,0,(j+.5-.5*n)*width-.151});
            box(at,iron,{0,.593,-.059},{.461,.242,.299},Finish::iron);
            if(level>0){
                box(at,bronze,{0,.568,.100},{.459,.046,.047},Finish::copper);
                box(at,polymer,{0,.639,.113},{.447,.019,.018},Finish::sconce);
                box(at,brick,{0,.68,.069},{.465,.045,.243},Finish::wood);
            }
            int cloth=cushion(key);
            cradle(at,cloth);
            // Crew already resolves small figures to the same person's
            // silhouette. Keep their seat, stance, stature and dyes when
            // the enclosing car changes detail.
            if(rank<riders&&(decoration&2))traveller(at,key,range,true);
        }
    }
    void build(){
        auto first=q.parts.size();
        deck();
        const int steps=runs();
        const double inner=l-3.335;
        for(int s:{-1,1}){
            vestibule(s);
            gate(s);
            for(int j=0;j<steps;j++){
                double a=(2.*j/steps-1)*inner;
                double b=(2.*(j+1)/steps-1)*inner;
                window(s,a,b);hoop(a,s,!j);
            }
            hoop(inner,s,true);
            for(int end:{-1,1}){
                if(s!=side)window(s,std::min(end*inner,end*(l-1.651)),std::max(end*inner,end*(l-1.651)));
                window(s,std::min(end*(l-1.651),end*(l-1.025)),std::max(end*(l-1.651),end*(l-1.025)));
                hoop(end*(l-1.651),s,true);
            }
            bench(s);
            // Keep the main rail and every load-bearing hanger in the
            // windows even after the fine grip hardware is unresolved.
            if(level<1)continue;
            // Captive leather hand loops with a turned bronze grip.
            // Their lowest point is outside the centre-aisle pupil box.
            auto grip=Axes{}.shift({0,2.222,s*.574});
            rod(grip,bronze,{-inner-.041,0,0},{inner+.041,0,0},.023,Finish::gold);
            for(int j=0;j<=steps;++j){
                double x=(2.*j/steps-1)*inner;
                auto handle=grip.shift({x,0,0});
                const int shape=series();
                const double foot=.027*(shape&3);
                const Pt cap{foot,.189,s*(shape&1?-.06:.007)};
                rod(handle,bronze,cap,{0,0,0},.019,Finish::gold);
                if(level<2)continue;
                rod(handle,bronze,cap*.721,{-foot,.189,s*(shape&1?-.127:-.06)},.014,Finish::copper);
                for(double h:{-1.,1.}){
                    rod(handle,bronze,{h*.024,-.009,0},{h*.024,-.071,0},.014,Finish::gold);
                    rod(handle,legwear,{h*.024,-.059,0},{h*.088,-.229,0},.011,Finish::strap);
                    oval(handle,bronze,{h*.083,-.229,0},{.033,.036,.034},Finish::gold);
                }
                rod(handle,brick,{-.081,-.231,0},{.081,-.231,0},.017,Finish::wood);
            }
        }
        // Every origin is part of an exact 23-bit chart, including the
        // human face and hair codes also used by pedestrians.
        for(size_t j=first;j<q.parts.size();j++)if(q.parts[j].origin<5299999.5f)q.parts[j].origin=5300020.f;
    }
};
}
