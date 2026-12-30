#pragma once
#include "habitat-service.hpp"
#include "habitat-radial.hpp"
namespace peri::yard {
// Meridian is 1.8 km across. The 60 second wheel supplies roughly Earth
// gravity at the outer floor. Cargo docks and the power block do not turn.
struct Meridian:Service {
    void pressure(const Axes& o,double radius,double length,int tone,bool glass=false){
        const double r=radius,z=.5*length;
        axial(o,tone,-z,z,r);
        for(int s:{-1,1}){
            oval(o,tone,{0,0,s*z},{2*r,2*r,.69*r});
            axial(o,graphite,s*(z-.29*r),s*(z-.11*r),r*1.07);
            axial(o,titanium,s*(z-.19*r),s*(z+.028*r),r*1.059);
            axial(o,ceramic,s*(z+.16*r),s*(z+.46*r),r*.75);
            axial(o,graphite,s*(z+.451*r),s*(z+.63*r),r*.61);
            if(glass)axial(o,stateroom,s*z*.544,s*z*.74,r*1.013);
        }
    }
    void wheel(Axes base,double t,bool near){
        constexpr int count=64;
        double angle=t*tau/60.;
        const Axes spin=base.roll(angle);
        const double arc=tau/count;
        for(int j=0;j<count;j++){
            const Axes section=spin.roll(arc*j);
            const Axes cell=section.shift({837,0,0});
            const double r=cell.base.size();
            bool large=r<1900||focal>0.;
            // Each bay is a 82 m long inhabited pressure compartment.
            // Two life support galleries flank the larger air cylinder.
            auto lon=[&](int mat,double x,double z,double rad,double extra=0.){
                double h=(837+x)*std::tan(arc*.5)+extra;
                shaft(cell,mat,{x,-h,z},{x,h,z},rad);
            };
            lon(titanium,0,0,47.5,2.52);
            lon(fabric,5.5,-28,31.6,2.28);
            lon(thermal,5.5,28,31.6,2.28);
            // Slotted deep white Whipple plates over a graphite standoff.
            // Adjacent facets leave a visible expansion joint at the hoop.
            box(cell,graphite,{49,0,0},{9,86.8,81.4});
            box(cell,ceramic,{54,0,0},{6,82,69});
            box(cell,graphite,{-41,0,0},{16,78.8,63.4});
            box(cell,planted(j)?shield:greenhouse,{-50,0,0},{7,74.9,57.1});
            nursery(cell,j);
            for(int s:{-1,1}){
                platform(cell,j,s);
                const Axes surface=cell.shift({0,0,s*50.5});
                box(surface,graphite,{-3,0,0},{84.5,79.8,11.3});
                box(surface,stateroom,{-16,0,6.15*s},{28.6,78.58,2.73});
                // A fixed address on the two pressure facades of the
                // rotating rim. Other modules use the generic material.
                if(bay()&1)parts.back().origin=512+2*j+(s>0);
                box(surface,ceramic,{18,0,6.15*s},{34.9,78.45,3.54});
                box(surface,j%4==0?gold:oxidized,{-34.1,0,2.4*s},{5.08,79.46,6.71});
                box(surface,titanium,{-.91,0,8.79*s},{3.57,80.03,4.36});
                shaft(surface,graphite,{-1.97,-40,s*10.4},{-1.97,40,s*10.4},.98);
                box(surface,j%4==0?caution:ceramic,{16.9,0,s*10.1},{19.5,12.81,5.74});
                box(surface,grill,{17.3,1.43,s*13.16},{15.4,6.65,1.44});
                if(j%2==0){
                    box(surface,film,{10.8,20.8,s*9.41},{8.51,13.8,4.22});
                    box(surface,brass,{22.14,-23.6,s*9.58},{6.4,16.53,4.69});
                }
                if(large){
                    box(surface,radiator,{20.5,22.17,s*8.46},{19,23.5,.77});
                    for(double v:{-23.,26.}){
                        box(surface,ceramic,{-32,v,s*7.75},{12.3,8.26,3.84});
                        box(surface,graphite,{-31,v,s*9.71},{8.6,3.97,1.04});
                    }
                }
            }
            // Radiused collars, cross-ties and an amber guide track.
            const Axes seam=section.roll(arc*.5).shift({837,0,0});
            box(seam,shield,{0,0,0},{102,5.59,121.74});
            box(seam,titanium,{0,0,0},{105,2.98,123.05});
            box(seam,graphite,{-51,0,0},{11,7.77,75.1});
            box(cell,lightGauge(j),{-52,0,-12.52},{4.58,76.37,2.22});
            box(cell,graphite,{56.84,0,4},{3.38,86,.88});
            if(j%4==0){
                const int panel=j%8==0?caution:fabric;
                box(cell,graphite,{23,0,0},{65,40,130});
                box(cell,panel,{24,0,0},{59,35.9,135.7});
                for(int s:{-1,1}){
                    const Axes annex=cell.shift({25,0,65.5*s});
                    axial(annex,titanium,-7.,7.,14.7);
                    axial(annex,shield,7.*s,8.62*s,12.25);
                    axial(annex,airlock,8.62*s,9.34*s,10.05);
                    box(annex,lampIce,{18.1,0,s*3.1},{2.92,12.47,2.1});
                }
            }
        }
        trams(spin,t);
        // Six elevator tubes form a triangulated wheel. Each elevator
        // motion is phase-offset. Return traffic uses the opposite side.
        for(int arm=0;arm<6;arm++){
            const Axes a=spin.roll(arm*tau/6);
            shaft(a,shield,{76,0,0},{815,0,0},10.9);
            shaft(a,thermal,{152,0,0},{782,0,0},11.72);
            for(int k=0;k<8;k++){
                double x=143+k*86.;
                shaft(a,titanium,{x,0,0},{x+12.,0,0},14.8);
                shaft(a,k%3?graphite:brass,{x-.032,0,0},{x+4.4,0,0},15.74);
            }
            for(int side:{-1,1}){
                Pt start{111,0,side*76.},end{806,0,side*18.};
                lattice(a,start,end,7.8,1.42,14,titanium);
                for(int k=0;k<7;k++){
                    Pt h=start+(end-start)*(double(k)/7);
                    Pt m=start+(end-start)*(double(k+1)/7);
                    Pt low{(h.x+m.x)*.5,0,0};
                    shaft(a,titanium,h,low,1.88);
                    shaft(a,titanium,m,low,1.88);
                }
                RadialLine::build(*this,a,t,arm,side,near);
            }
            for(int s:{-1,1}){
                shaft(a,graphite,{85.,0,31.*s},{310,0,9.*s},4.18);
                // Straddle the moving car before returning to the rim.
                for(double z:{-1.,1.})
                    shaft(a,graphite,{580,0,8.*z},{806,69.*s,13.*z},2.4);
            }
            shaft(a,titanium,{727,0,0},{804,0,0},24.84);
            shaft(a,ceramic,{742,0,0},{779,0,0},26.1);
            shaft(a,stateroom,{762,0,0},{772,0,0},26.6);
            shaft(a,graphite,{767,0,0},{771,0,0},27.);
        }
        // Counterbalanced rotary bearing and service galleries.
        axial(spin,graphite,-86,86,118);
        axial(spin,thermal,-47,47,126);
        for(double z:{-79.,-47.,47.,79.}){
            axial(spin,ceramic,z-3.8,z+3.8,132);
            axial(spin,grill,z-3.,z+3.,133);
        }
        for(int i=0;i<24;i++){
            const Axes a=spin.roll(tau*(i+.5)/24);
            box(a,graphite,{126.5,0,0},{14.7,17,87.6});
            box(a,i%3?ceramic:gold,{132,0,0},{9.5,13,74});
            for(int s:{-1,1})box(a,brass,{112,0,s*86.03},{26.3,11.1,6.36});
        }
    }
    static int lightGauge(int i){return i%8?panorama:lampHeat;}
    void hub(Axes coreAxis,bool detail){
        // Fixed spindle. The non-rotating pressure junctions are reached
        // through two lock collars and independent service umbilicals.
        axial(coreAxis,titanium,-319,345,34.4);
        for(int s:{-1,1}){
            const Axes a=s>0?coreAxis:coreAxis.yaw(tau*.5);
            axial(a,brass,82,99,104);
            axial(a,graphite,93,136,82);
            axial(a,fabric,105,131,85.5);
            axial(a,shield,121,129,86.3);
            axial(a,panorama,129,135,79.5);
            axial(a,ceramic,135,147,72.32);
            axial(a,graphite,147,159,61.42);
            axial(a,film,158,195,58.4);
            axial(a,graphite,190,198,62.2);
            axial(a,ceramic,198,231,51.57);
            axial(a,panorama,220,227,52.46);
            axial(a,brass,235,239,37.4);
            axial(a,ceramic,239,284,36.9);
            for(int k=0;k<12;k++){
                const Axes q=a.roll(tau*k/12);
                box(q,titanium,{36.61,0,252.5},{11.1,7.6,85});
                box(q,k%3==0?gold:oxidized,{38.96,0,257.8},{9.14,6.04,21.3});
                shaft(q,brass,{46,0,278},{46,0,295},1.82);
                shaft(q,graphite,{46,0,292},{34,0,301},1.83);
                shaft(q,titanium,{59,0,175},{59,0,229},1.4);
                if(k%2==0){
                    pressure(q.shift({55,0,183}),8.23,63.49,thermal);
                    box(q,caution,{62,0,203},{8.2,12.8,12.6});
                }
                box(q,graphite,{86,0,112},{4.71,21.4,16.4});
                box(q,grill,{88,0,113},{7.28,18.3,10.75});
            }
            // Four modular transport aprons including a vacuum taxi berth.
            for(int k=0;k<4;k++){
                const Axes q=a.roll((.125+k*.25)*tau);
                const Axes r=q.shift({102,0,199});
                lattice(r,{-46,0,0},{55,0,0},15.46,1.07,8,titanium);
                pressure(r.shift({40,0,0}),10.41,72.6,fabric,true);
                for(int j:{-1,1}){
                    const Axes gallery=r.shift({4,j*12.23,0});
                    pressure(gallery,6.31,55,ceramic);
                    shaft(gallery,titanium,{0,0,-17},{43,0,-17},1.78);
                    shaft(gallery,graphite,{0,0,19},{43,0,19},1.53);
                    box(gallery,solar,{10,j*9.31,-.23},{27.7,.73,19.73});
                }
                for(int j=0;j<5;j++){
                    box(r,j%2?film:titanium,{63.2,j*3.-6,3.7},{16.5,2.6,14.61});
                    shaft(r,brass,{46,j*3.-6,0},{61,j*3.-6,0},.39);
                }
                axial(r.shift({40,0,0}),graphite,37,48,4.46);
                axial(r.shift({40,0,0}),brass,47,49,5.51);
            }
        }
        const Axes bow=coreAxis.yaw(tau*.5);
        axial(bow,shield,284,301,37.3);
        axial(bow,caution,301,308,36.3);
        axial(bow,graphite,308,320,34.9);
        axial(bow,titanium,319,326,31.32);
        axial(bow,grill,325,327,26.24);
        axial(bow,graphite,325,329,22.36);
        axial(bow,panorama,328,329.4,21.25);
        axial(bow,ceramic,329,331,18.44);
        axial(bow,graphite,331,332,13.86);
        axial(bow,airlock,332,332.56,11.04);
        for(int i=0;i<24;i++){
            Axes q=bow.roll(tau*i/24);
            box(q,i%4?ceramic:gold,{29.3,0,326},{3.27,5.14,3.14});
            if(i%3==0)box(q,lampIce,{23,0,330.1},{1.45,2.47,2.26});
            if(detail||focal>0.){
                shaft(q,brass,{24.42,0,329},{24.42,0,331},.48);
                shaft(q,brass,{21.34,-.53,329},{21.34,-.53,330},.26);
                shaft(q,titanium,{14.7,-1.71,330},{14.7,-1.71,332},.7);
            }
        }
    }
    void grid(Axes frame){
        // A stationary service truss carries detachable radiator and power
        // bays. Each wing exposes rails, hinges and two independent panels.
        const Axes base=frame.shift({0,0,319}).roll(-.218);
        for(int s:{-1,1}){
            lattice(base,{0,0,0},{556.*s,0,0},19.,2.21,21,titanium);
            for(int j=0;j<5;j++){
                double x=s*(196.+j*79.);
                const Axes joint=base.shift({x,0,0});
                shaft(joint,graphite,{0,-27,0},{0,27,0},9.38);
                shaft(joint,brass,{0,-18,0},{0,18,0},10.08);
                for(int k:{-1,1}){
                    const Axes tab=joint.shift({0,k*127.,0}).yaw(.421);
                    shaft(tab,titanium,{0,-107,0},{0,107,0},2.07);
                    for(int n:{-1,1}){
                        box(tab,graphite,{n*17.,0,0},{32.6,197.08,1.68});
                        box(tab,j==4?radiator:solar,{n*17.,0,0},{30.,193.72,1.85});
                        for(int q:{-1,1})box(tab,brass,{n*16.86,q*96.4,0},{33.01,2.36,2.29});
                    }
                }
            }
        }
    }
    void schedule(Axes base,double t){
        const auto back=base.yaw(tau*.5);
        spindleExtension(back);
        for(int i=0;i<4;i++){
            double a=tau*(.125+.25*i);
            const auto lane=back.roll(a);
            const auto trip=passage(t,i);
            researchPod(lane,trip,i);
            const auto berth=lane.shift({142,0,248});
            axial(berth,hose,-.13,.005,1.18);
            axial(berth.shift({0.,noseAxis,0.}),brass,.005,9.25-noseFace,.151);
            const auto visitor=berth.shift({0,0,9.25+357*trip.travel}).yaw(tau*.5);
            launch(visitor,3+i,visitor.base.size()<283,visitor.base.size()<57,trip.thrust>.015);
            // Reverse jets face the spindle on the outward burn. The
            // aft pair brakes before the upper seal can take the load.
            for(double s:{-1.,1.}){
                const auto nozzle=visitor.shift({s*2.08,-.36,3.8});
                axial(nozzle,graphite,-1.23,.36,.51);
                axial(nozzle,burnish,.34,.81,.39);
                axial(nozzle,core,.77,.89,.31);
                if(trip.thrust<-.015)axial(nozzle,exhaust,.86,.92,.28*std::sqrt(-trip.thrust));
            }
            const Axes tug=base.roll(a).shift({142,0,258}).yaw(tau*.5);
            const auto pad=base.roll(a).shift({142.,0.,248.});
            axial(pad,graphite,-.17,.73,1.42);
            axial(pad,hose,.62,.755,1.12);
            axial(pad.shift({0.,noseAxis,0.}),brass,.755,10.-noseFace,.151);
            launch(tug,1+i,tug.base.size()<192,false,false);
        }
    }
};
}
