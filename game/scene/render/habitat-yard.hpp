#pragma once
#include "habitat-geometry.hpp"

namespace peri::colonies {
// The same 190 s closed duty cycle drives disjoint worker VMs, mobile
// observers and the flight server. The crane releases its load before
// the tug moves. The filling collars mate only while their vehicle rests.
struct Transfer {
    double u,trolley,lift,rail,height,fill,feed,reclaim;
    double x;
    Transfer(double t,int i):x(lanes[i]){
        u=std::fmod(t+cycle*i/4.,cycle);
        if(u<0.)u+=cycle;
        int j=1;
        while(timeline[j][0]<=u)++j;
        const double* a=timeline[j-1],*b=timeline[j];
        const double s=(u-a[0])/(b[0]-a[0]);
        const double e=s*s*(3.-2.*s);
        auto pick=[&](int k){return a[k]+(b[k]-a[k])*e;};
        trolley=pick(1);lift=pick(2);rail=pick(3);height=pick(4);
        double f=(rail-153.)/935.;
        height+=400.*f*(1.-f);
        fill=pick(5);feed=pick(6);reclaim=pick(7);
    }
    Pt tender()const{return {x,height,rail};}
    Pt tank()const{return u<75.?Pt{x,lift,trolley}:Pt{x,height+2.4,rail};}
    Pt spreader()const{return {x,lift+vessel.y,trolley};}
};
struct Yard:Workshop {
    void transfer(Pt eye,double t,int i){
        const Transfer job(t,i);
        const Pt base=job.tender(),cargo=job.tank(),lift=job.spreader();
        const int tint=i%2?h_saffron:h_jade;
        // A flatbed utilitarian shuttle. All lift and propulsion comes
        // from the two faired outboard nacelles. Leave its centre clear.
        bool near=(eye-base).size()<330;
        auto at=[&](double x,double y,double z){return base+Pt{x,y,z};};
        box(h_steel,at(0,1.21,.34),{19.4,1.13,8.52});
        box(tint,at(0,1.77,0),{18.1,.81,9.35});
        box(h_keel,at(0,2.1,0),{7.28,.6,3.54});
        box(h_glass,at(0,2.3,3.58),{7.2,1.5,1.78});
        box(h_porcelain,at(0,3.11,3.58),{7.44,.27,2.02});
        box(h_brass,at(0,2.21,-3.15),{10,.66,1.87});
        for(int s:{-1,1}){
            oval(h_shell,at(s*9.5,2.02,.16),{3.62,3.3,13.21});
            oval(h_keel,at(s*9.5,1.83,-4.76),{2.73,2.62,3.93});
            oval(h_signal,at(s*9.5,1.8,-6.61),{2.03,1.68,.67});
            oval(h_keel,at(s*9.5,1.81,5.67),{2.63,2.51,2.76});
            oval(h_signal,at(s*9.5,1.81,6.876),{2.07,1.96,.97});
            oval(h_steel,at(s*9.5,1.81,7.23),{.81,.82,.39});
            box(tint,at(s*9.5,3.487,-.45),{1.41,.63,7.36});
            for(int q:{-1,1}){
                drum(h_keel,at(s*6.92,.52,q*2.83),{2.69,1.04,2.69});
                drum(h_brass,at(s*6.92,.26,q*2.83),{2.73,.27,2.73});
                if(near){
                    drum(h_signal,at(s*6.92,.026,q*2.83),{2.32,.11,2.32});
                    box(h_amber,at(s*7.54,1.76,q*4.608),{.931,.162,.083});
                }
            }
            if(near){
                box(h_slate,at(s*6.45,2.12,-2.61),{2.41,.7,2.66});
                box(h_steel,at(s*6.32,2.16,2.74),{2.78,.44,2.21});
                for(int k=0;k<6;k++)box(h_keel,at(s*6.45,2.46,-3.69+k*.439),{2.23,.174,.26});
                for(int k=0;k<4;k++)box(h_shell,at(s*(.55+k*.97),2.52,4.466),{.12,1.14,.083});
            }
        }
        // Standard 20 foot envelope. Long axis across the deck. Separate
        // red and blue process couplings, fill gauge, carriage and pallet.
        Pt center=cargo+alongY*(vessel.y*.5);
        strut(h_white,center-alongX*2.61,center+alongX*2.61,1.091);
        for(int s:{-1,1}){
            oval(h_white,center+alongX*(s*2.61),{.68,2.182,2.182});
            strut(h_saffron,center+alongX*(s*2.03),center+alongX*(s*2.31),1.116);
            box(tint,center+alongY*(s*(vessel.y*.5-.087)),{vessel.x,.174,vessel.z});
            for(int q:{-1,1}){
                box(tint,center+Pt{s*(vessel.x*.5-.086),0,q*(vessel.z*.5-.086)},
                    {.172,vessel.y,.172});
            }
            if((eye-center).size()<225){
                box(h_steel,center+alongZ*(1.089*s),{3.1,.5,.12});
                box(h_keel,center+alongZ*(1.167*s),{2.91,.37,.075});
                if(job.fill>.001){
                    box(h_signal,center+Pt{1.34*(1.-job.fill),0,1.209*s},{2.68*job.fill,.14,.014});
                }
                strut(s>0?h_red:h_jade,center+alongX*(s*2.874),center+alongX*(s*vessel.x*.5),.216);
            }
        }
        // Suspended spreader and paired wire ropes.
        if((eye-lift).size()<1350){
            box(h_steel,lift+alongY*.292,{7.55,.584,3.11});
            box(h_saffron,lift+alongY*.386,{7.64,.211,3.18});
            box(h_keel,{lift.x,18.1,lift.z},{9.52,1.26,4.1});
            box(h_shell,{lift.x,17.48,lift.z},{8.9,.53,4.3});
            box(h_saffron,{lift.x,21.43,lift.z},{6.18,1.79,4.47});
            for(int s:{-1,1}){
                box(h_signal,lift+Pt{s*3.47,.344,1.61},{.39,.113,.1});
                for(int q:{-1,1}){
                    strut(h_keel,lift+Pt{s*2.77,.57,q*.94},Pt{lift.x+s*3.35,17.38,lift.z+q*1.17},.079);
                    box(h_steel,lift+Pt{s*2.88,.18,q*.992},{.45,.54,.42});
                }
            }
        }
        for(bool upper:{false,true}){
            Pt line{job.x,(upper?224.:0.)+2.4+vessel.y*.5,upper?1088.:120.};
            if((eye-line).size()>550)continue;
            double e=upper?job.reclaim:job.feed;
            if(upper){
                line.y+=4.5*(1.-e);
                strut(h_steel,line-alongX*4.29,{line.x-4.29,234.31,line.z},.425);
                oval(h_saffron,line-alongX*4.29,{.95,.94,.94});
                box(e>.95?h_signal:h_amber,{line.x-9,235.83,line.z-1.42},{2.36,.282,.174});
            }
            strut(h_brass,line-alongX*4.22,line-alongX*(3.92-.9*e),.199);
            strut(h_jade,line-alongX*(4.04-.9*e),line-alongX*(3.925-.9*e),.268);
            if(!upper)box(e>.95?h_signal:h_amber,line+Pt{-5.88,.659,0},{.855,.223,.97});
        }
    }
    void handling(Pt eye,double t){
        if((eye-Pt{588,117,543}).size()>4100)return;
        for(int i=0;i<4;i++)transfer(eye,t,i);
        // Visible compressor blades turn on independent synchronized shafts.
        if((eye-Pt{588,-228,35}).size()>1680||eye.y>-207)return;
        constexpr double tau=6.283185307179586;
        for(double x:{477.,699.})for(double z:{-18.,81.}){
            Pt center{x,-228.46,z};
            drum(h_steel,center,{13.4,6.17,13.4});
            drum(h_saffron,center-alongY*2.63,{11.39,1.62,11.39});
            for(int k=0;k<11;k++){
                double a=k*tau/11.+(z<0?-.63:.62)*t+x;
                box(h_steel,center+Pt{std::sin(a)*13.2,0,std::cos(a)*13.2},{3.99,.74,15.87},a+.22);
            }
        }
    }
};
}
