#pragma once
#include "habitat-yard.hpp"
namespace peri::colonies {
// Every camera receives the same simulation time. Trajectories are evaluated
// analytically at that time, independent of packet order and shard ownership.
struct Port:Yard {
    void cutter(Pt p,double yaw,double size,bool freight,int paint){
        Pt x{std::cos(yaw),0,-std::sin(yaw)},z{std::sin(yaw),0,std::cos(yaw)};
        auto at=[&](double u,double v,double w){return p+(x*u+alongY*v+z*w)*size;};
        oval(paint,p,Pt{4.3,2.52,10.6}*size,yaw);
        oval(h_glass,at(0,.64,2),Pt{3.22,1.98,5.25}*size,yaw);
        box(h_keel,at(0,-.64,-.32),Pt{5.65,.53,5.24}*size,yaw);
        box(h_brass,at(0,.12,-.73),Pt{8.57,.32,1.96}*size,yaw);
        for(int s:{-1,1}){
            oval(h_shell,at(s*3.54,.038,-.85),Pt{1.35,1.38,4.63}*size,yaw);
            oval(h_signal,at(s*3.54,.05,-3.02),Pt{.763,.671,.64}*size,yaw);
            oval(h_amber,at(s*3.54,.05,1.31),Pt{.37,.39,.33}*size,yaw);
            box(paint,at(s*1.72,.65,-3.52),Pt{.23,1.84,1.75}*size,yaw);
            box(s<0?h_red:h_signal,at(s*1.72,1.61,-3.93),Pt{.19,.18,.52}*size,yaw);
            if(freight)box(h_saffron,at(s*1.11,-1.12,-.44),Pt{2,1.38,6.14}*size,yaw);
        }
    }
    Pt view{};
    void worker(Pt p,double yaw,int suit,double phase,bool walk,bool carry=false,double pitch=0,int task=0,double effort=0){
        constexpr double tau=6.283185307179586;
        Pt lateral{std::cos(yaw),0,-std::sin(yaw)},ahead{std::sin(yaw),0,std::cos(yaw)};
        const bool fine=(view-p).size()<84;
        const double breath=.007*std::cos(phase*.31+p.x*.03);
        const double bob=walk?-.031*(1+std::cos(2*phase)):breath*.34;
        const double shift=walk?.024*std::sin(phase):.018*std::sin(.43*phase);
        auto at=[&](double u,double v,double w){return p+lateral*u+alongY*v+ahead*w;};
        Pt pelvis=at(shift,(task==3?.6:.932)+bob,0);
        const double lean=.037+pitch+(walk?.024:0);
        Pt neck=pelvis+alongY*(.534+breath)+ahead*lean;
        Pt shoulders=neck-alongY*.073;
        Pt head=neck+alongY*.159+ahead*.012;
        Pt torso=pelvis*.4+shoulders*.6;
        oval(h_keel,pelvis,{.367,.245,.312},yaw);
        oval(suit,torso,{.442,.603,.343},yaw);
        oval(suit,shoulders-alongY*.052,{.489,.229,.354},yaw);
        oval(h_white,head,{.292,.32,.322},yaw);
        oval(h_glass,head+alongY*.004+ahead*.069,{.28,.222,.266},yaw);
        box(h_steel,torso-ahead*.175,{.281,.357,.182},yaw);
        box(h_signal,torso+alongY*.082-ahead*.269,{.134,.034,.008},yaw);
        if(fine){
            drum(h_brass,pelvis+alongY*.075,{.378,.063,.335},yaw);
            drum(h_keel,neck,{.283,.076,.278},yaw);
            drum(h_shell,neck+alongY*.039,{.292,.027,.29},yaw);
            box(h_keel,torso+alongY*.054+ahead*.151,{.226,.143,.056},yaw);
            box(h_steel,torso+alongY*.059+ahead*.18,{.194,.092,.008},yaw);
            box(h_amber,torso+alongY*.085+ahead*.186,{.125,.018,.008},yaw);
            box(h_shell,torso-ahead*.262-alongY*.036,{.246,.162,.042},yaw);
            box(h_keel,torso-ahead*.286-alongY*.032,{.172,.108,.008},yaw);
        }
        for(int s:{-1,1}){
            double t=phase/tau+(s>0?.5:0.);
            t-=std::floor(t);
            // The stance foot stays fixed on a straight path. Only the
            // returning foot lifts, with zero vertical velocity at contact.
            const double st=.58;
            double swing=std::max(0.,(t-st)/(1-st));
            double arc=std::sin(3.14159265359*swing);
            double off=walk?1.398*(st*.5-t+swing*swing*(3-2*swing)):.051*s;
            Pt foot=at(.096*s,.084+(walk?.122*arc*arc:0),task==3?.43+off:off);
            Pt thigh=pelvis+lateral*(.093*s);
            Pt joint=foot-thigh;
            double h=std::sqrt(std::max(.00036,.432*.432-.25*joint.dp(joint)));
            Pt knee=(thigh+foot)*.5+lateral.cp(joint).unit()*(-h);
            strut(h_fabric,thigh,knee,.089);
            strut(h_keel,knee,foot,.067);
            oval(h_steel,knee,{.172,.177,.156},yaw);
            oval(h_rubber,foot+ahead*.035,{.158,.156,.286},yaw);
            double wave=walk?std::cos(t*tau):.03*std::sin(phase);
            Pt shoulder=shoulders+lateral*(s*.211)+ahead*wave*.041;
            Pt wrist=shoulder+alongY*(carry?-.31:-.574+.041*wave*wave)+ahead*(carry?.32:.08-wave*.227)+lateral*(.035*s);
            if(task==1){
                double a=.64+effort*(.64+.52*std::sin(phase*3.1));
                Pt axis=lateral*(s*std::sin(a))-alongY*std::cos(a);
                wrist=shoulder+axis*.532+ahead*.184;
                strut(h_keel,wrist-axis*.08,wrist+axis*.13,.041);
                strut(effort>.25?h_amber:h_white,wrist+axis*.117,wrist+axis*.412,.053);
            }else if(task==2||task==3){
                double gesture=.033*std::sin(phase*2.7+.3);
                wrist=shoulders+lateral*(s*.184)+ahead*(.371+gesture)-alongY*(.269-.44*gesture);
            }
            Pt elbow=(shoulder+wrist)*.5-ahead*.089-alongY*.031+lateral*(s*.039);
            if(task==2||task==3)elbow=(shoulder+wrist)*.5-ahead*.123-alongY*.142+lateral*(s*.057);
            strut(suit,shoulder,elbow,.072);
            strut(h_keel,elbow,wrist,.067);
            oval(suit,shoulder,{.176,.176,.173},yaw);
            oval(h_fabric,elbow,{.146,.146,.146},yaw);
            oval(h_white,wrist,{.121,.156,.119},yaw);
            if(fine){
                oval(h_shell,head+lateral*(.139*s),{.051,.111,.123},yaw);
                oval(h_steel,head+lateral*(.163*s),{.019,.063,.067},yaw);
                oval(h_keel,knee+ahead*.055,{.145,.162,.091},yaw);
                box(h_steel,pelvis+lateral*(.169*s)+alongY*.099,{.081,.151,.142},yaw);
                strut(h_shell,shoulder*.7+elbow*.3,shoulder*.58+elbow*.42,.076);
                strut(suit,elbow*.79+wrist*.21,elbow*.35+wrist*.65,.071);
                strut(h_white,knee*.78+foot*.22,knee*.65+foot*.35,.071);
                strut(h_steel,knee*.32+foot*.68,foot,.08);
                strut(h_white,torso-ahead*.24+lateral*(.141*s)-alongY*.144,torso-ahead*.24+lateral*(.141*s)+alongY*.144,.042);
            }
        }
        if(task==2||task==3){
            double drift=.033*std::sin(phase*2.7+.3);
            Pt tablet=shoulders+ahead*(.371+drift)-alongY*(.268-.44*drift);
            box(h_keel,tablet,{.35,.043,.249},yaw);
            box(h_signal,tablet+alongY*.024,{.292,.009,.197},yaw);
            box(h_brass,tablet-alongY*.023,{.127,.009,.07},yaw);
        }
        if(carry){
            Pt cargo=neck+ahead*.365-alongY*.396;
            box(h_saffron,cargo,{.42,.289,.28},yaw);
            box(h_keel,cargo+alongY*.119,{.427,.024,.288},yaw);
            box(h_white,cargo+ahead*.142,{.15,.064,.004},yaw);
        }
    }
    static Pt loop(double travel,double radius,double straight){
        constexpr double tau=6.283185307179586;
        double s=std::fmod(travel,2*straight+tau*radius);
        for(int end:{1,-1}){
            if(s<straight)return {end*(s-straight*.5),end*tau*.25,-end*radius};
            s-=straight;
            if(s<tau*.5*radius){
                double q=s/radius;
                return {end*(straight*.5+radius*std::sin(q)),end*tau*.25-q,-end*radius*std::cos(q)};
            }
            s-=tau*.5*radius;
        }
        return {-straight*.5,tau*.25,-radius};
    }
    void plantCrew(Pt eye,double t){
        constexpr double tau=6.283185307179586;
        for(int i=0;i<4;i++){
            const Transfer job(t,i);
            const double x=job.x;
            if((eye-Pt{x,0,131}).size()<375.){
                const auto bell=[&](double u,double a,double b){
                    double s=std::clamp(std::min(u-a,b-u)*1.8,0.,1.);
                    return s*s*(3.-2.*s);
                };
                double signal=bell(job.u,74.,90.)+bell(job.u,175.,185.);
                worker({x+15.74,0,164},-2.17,h_saffron,t,false,false,.011,1,signal);
                worker({x-10.63,0,120},tau*.25,h_jade,t,false,false,.055,2);
                for(int j=0;j<3;j++){
                    double travel=t*1.249+i*7.5+j*31.;
                    auto u=loop(travel,1.14,44.);
                    worker({x-16.87+u.z,0,147.2-u.x},u.y+tau*.25,j==1?h_shell:h_red,
                           travel*tau/1.398,true,j==0);
                }
            }
            if((eye-Pt{x,224,1093}).size()<335.){
                worker({x+17.09,224,1092},-1.76,h_jade,t,false,false,.068,2);
                for(int j=0;j<3;j++){
                    double travel=t*1.19+i*7.3+j*29.8;
                    auto u=loop(travel,1.14,41.);
                    worker({x-19.37+u.z,224,1083-u.x},u.y+tau*.25,j?h_saffron:h_fabric,
                           travel*tau/1.398,true,j==2);
                }
            }
        }
    }
    void service(Pt eye,double t){
        view=eye;
        handling(eye,t);
        plantCrew(eye,t);
        constexpr double tau=6.283185307179586;
        // Two independent docking berths. Approach, touchdown, turnaround,
        // vertical departure and a wide racetrack beyond the quay.
        for(int side:{-1,1}){
            double phase=std::fmod(t+(side<0?61.:0.),124.);
            double u=std::max(0.,phase-43.)/81.;
            double theta=tau*u*u*(3-2*u);
            double off=(1-std::cos(theta))*.5;
            Pt p{side*(61.+140.*off),2.6+88*std::pow(off,.34),263+312*off};
            cutter(p,side*.37+theta,1.31,side<0,side>0?h_porcelain:h_saffron);
        }
        for(int i=0;i<17;i++){
            double a=tau*i/17+t*(.034+.003*(i%3));
            double r=406+68*(i%4);
            double x=r*std::cos(a);
            // The east freight corridor has a 310 m clearance ceiling.
            Pt p{x,18+33.*(i%5)+336.*std::pow(std::max(0.,std::cos(a)),2),r*std::sin(a)};
            cutter(p,-a,i%4==0?1.52:1,i%4==0,i%5?h_shell:h_saffron);
        }
        // Scheduled freight transfer at the upper service level.
        for(int i=0;i<7;i++){
            double a=tau*i/7+t*.048;
            cutter({1375*std::sin(a),388+23*(i%4)+39*std::cos(3*a),984*std::cos(a)},
                   a+tau*.25,2.26,true,h_shell);
        }
        if((eye-Pt{0,0,254}).size()>620)return;
        // Each stream has a distinct walkway. Motion is paced in metres per
        // second, with rounded returns at the ends of the lane.
        for(int row=0;row<3;row++){
            const double rows[]={241.21,250.8,257.24};
            double radius=1.29,straight=64,lap=2*straight+tau*radius;
            int n=14-row*2;
            for(int i=0;i<n;i++){
                double travel=t*(1.17+.083*row)+i*lap/n;
                auto u=loop(travel,radius,straight);
                worker({u.x,0,rows[row]+u.z},u.y,(i+row)%3==0?h_saffron:i%2?h_jade:h_porcelain,
                       travel*tau/1.398,true,(i+row)%6==0);
            }
        }
        // Direct bridge to the central concourse.
        for(int i=0;i<11;i++){
            double travel=t*1.235+10.194*i;
            auto u=loop(travel,2.1,49.5);
            worker({u.z,0,207.8-u.x},u.y+tau*.25,i%2?h_fabric:h_red,
                  travel*tau/1.398,true,i%4==0);
        }
        for(int side:{-1,1}){
            worker({double(side*21),0,248.21},tau*.5,h_jade,t,false,false,.084+.024*std::sin(t),2);
            for(int i=0;i<4;i++){
                worker({side*(14+i*5.7),0,238.94},tau*.5,i%2?h_shell:h_jade,t+4*i,false,false,.067,2);
                if(i!=1)worker({side*(14.82+i*5),0,262.55},-side*tau*.25,i%2?h_fabric:h_saffron,t+i,false,false,.074,3);
            }
            worker({side*9.15,0,291.2},.42*side,h_red,t,false,false,.035);
            worker({side*9.74,0,292.43},3.49*side,h_shell,t*.728,false,false,.03,2);
        }
    }
};
}
