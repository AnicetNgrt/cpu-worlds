#pragma once
#include "city-energy.hpp"
#include "habitat-signs.hpp"

namespace peri::metropolis::conurbation {
// Every crossing has a level car. Gentle slopes retain a through
// footpath. Above a 10% grade the footpath gives way to a second,
// counterbalanced car. Timetables and sockets share a single survey.
struct Incline {
    using Kit=yard::Kit;
    using Axes=yard::Axes;
    // The limit on the skew between a street and its link is 34.15
    // degrees. At 3.128 m off axis this admits a 2.13 m intrusion.
    // Keep the full nose beyond it, plus an assembly tolerance.
    static constexpr double offset=1.95,inset=4.77,pin=1.26,hull=4.16;
    static constexpr double wing=4.50;
    static double span(const Parcel& q){return q.width-2.*q.datum;}
    static double trackRun(const Parcel& q){return span(q)-2.*inset;}
    const Parcel& lot;
    double run,rise,length,grade,hold,trip;
    static bool needed(const Parcel& q){
        return q.family==15&&std::abs(q.east-q.west)>.10*trackRun(q);
    }
    explicit Incline(const Parcel& q):
        lot(q),run(trackRun(q)),rise(double(q.east)-q.west),
        length(std::hypot(run,rise)),grade(std::atan2(rise,run)),
        // Even a lightly loaded car gives the last entrant time
        // to face the door and plant both feet before it starts.
        hold(14.94+1.6*q.occupancy),
        // The quintic's maximum speed is 1.875, its maximum absolute
        // acceleration 10/sqrt(3). Bound both even on very short runs.
        trip(std::max(1.875*length/(8.2+5.*q.occupancy),
                      std::sqrt(5.78*length/(1.42+.44*q.occupancy)))){}
    struct Ride {
        double s,speed,door,sill,time;
        int leg;
        int dock(int side)const{return (leg&1)?side:-side;}
    };
    Ride now(double time,double phase)const{
        double half=hold+trip;
        double turns=time/half+2.*phase;
        double pass=std::floor(turns);
        // Keep six legs of identity. Negative shutters wrap in the
        // same direction as positive ones, including at a terminal.
        int leg=int(pass-6.*std::floor(pass/6.));
        double t=(turns-pass)*half;
        double u=fraction((t-hold)/trip),w=u*(1.-u);
        double s=u*u*u*(10.+u*(6.*u-15.));
        auto ease=[](double x){x=fraction(x);return x*x*(3.-2.*x);};
        double stop=std::min(t,hold-t);
        // Engage the sill before unlocking either pair of leaves.
        return {(leg&1)?1.-s:s,30.*w*w*length/trip,
                ease((stop-.31)/.79),ease(stop/.28),t,leg};
    }
    Pt floor(double s,int side)const{
        if(side<0)s=1.-s;
        return {run*(s-.5),lot.west+s*rise+.023,side*offset};
    }
    Pt terminal(int end,int side)const{return floor(end==side?1.:0.,side);}
    // Join the oblique cut edges below the street paving. The wing
    // overlaps the deck even on the outside of its most oblique throat.
    // The lower slab sits below the paving so either owner can be
    // visited first by the exact nearest-hit test.
    void threshold(Kit& out,Axes home,int end,bool paired)const{
        double limit=inset+lot.datum-.035;
        auto slab=[&](double edge,double z,double depth){
            out.box(home,footway,{end*.5*(limit+edge),-.237,z},
                    {limit-edge,.46,depth});
            out.box(home,iron,{end*.5*(limit+edge),-.566,z},
                    {limit-edge-.017,.26,depth-.037});
        };
        double lo=paired?-3.138:-1.703;
        double w=3.138-lo,mid=.5*(3.138+lo);
        slab(2.208,mid,w);
        slab(1.822,4.408,2.56);
        if(paired)slab(1.822,-4.408,2.56);
        else slab(-.016,-3.691,4.058);
        // Keep the crossing behind the buffer. A through walk on the
        // low-gradient side remains completely outside the guard.
        out.box(home,iron,{end*2.213,.516,mid},{.084,1.04,w-.008});
        out.box(home,bronze,{end*2.213,1.055,mid},{.12,.068,w+.004});
        // Beside a single car the through path passes the open side
        // of the buffer. Tie its inner rail into the crossbar, with
        // 82 mm of overlap onto the sloping deck. Its entire width
        // stays behind the edge of the existing 1.817 m rail.
        if(!paired){
            out.box(home,iron,{end*1.081,.540,-1.817},{2.326,1.168,.282});
            if(lot.detail)out.box(home,bronze,{end*1.081,1.141,-1.817},{2.324,.093,.239});
        }
    }
    void build(Kit& out,Axes frame)const{
        int trim=lot.world==3?bronze:lot.world==4?enameled:lot.world?iron:patina;
        auto spine=frame.shift({0.,lot.west+.5*rise+pin+.023,0.}).roll(grade);
        // A deep flanged box carries separate opposed bearing ways.
        // Each continuous guide light presents 0.17 m per metre in plan.
        out.box(spine,gunmetal,{0,0,0},{length+2.18,1.08,.738});
        for(int s:{-1,1}){
            out.box(spine,iron,{0,.546*s,0},{length+2.19,.114,.926});
            out.box(spine,track,{0,0,.479*s},{length+2.27,.321,.254});
            out.box(spine,s>0?cool:warm,{0,.632,.319*s},{length,.071,.17*span(lot)/run});
            if(lot.detail){
                out.box(spine,bronze,{0,.338,s*.412},{length+2.,.082,.094});
                out.shaft(spine,piston,{-.5*length-1.,-.281,s*.463},
                          {.5*length+1.,-.281,s*.463},.039);
            }
        }
        if(lot.detail>=2){
            int count=1+int(length/3.2);
            for(int i=0;i<count;i++){
                double a=(double(i)/count-.5)*length,b=a+length/count;
                double y=i&1?.451:-.451;
                for(int s:{-1,1})
                    out.shaft(spine,iron,{a,y,.382*s},{b,-y,.382*s},.046);
            }
        }
        for(int end:{-1,1}){
            auto home=frame.shift({end*.5*run,end<0?lot.west:lot.east,0.});
            threshold(out,home,end,needed(lot));
            double stop=end*(.5*length+1.);
            // Pivot and sheave lie entirely within the central gap, even
            // on a vertical ascent. Cross the track behind the end stop.
            out.box(home,iron,{0,.27,0},{1.31,2.38,.827});
            out.box(home,gunmetal,{end*1.217,-.684,0},{2.88,.75,1.063});
            out.box(home,footway,{end*2.434,-.166,0},{.446,.365,11.27});
            out.shaft(spine,trim,{stop,0,-.637},{stop,0,.637},.371);
            for(int s:{-1,1}){
                if(s<0&&!needed(lot))continue;
                auto bay=home.shift({0,0,s*4.408});
                out.box(bay,footway,{0,-.1825,0},{5.309,.411,2.56});
                out.box(bay,trim,{0,-.499,0},{5.22,.36,2.38});
                for(int j:{-1,1})out.box(bay,saffron,{j*1.678,.028,-s*1.141},{1.91,.013,.121});
                out.box(bay,trim,{0,3.257,0},{5.302,.186,2.55});
                // Keep the 23 mm boarding surface, sill, signs and
                // opening fixed. Both webs reach behind the handrails.
                out.box(bay,iron,{0,.5525,1.188*s},{5.28,1.090,.137});
                out.box(bay,warm,{0,3.132,-.617*s},{4.14,.087,.134});
                for(int j:{-1,1}){
                    out.box(bay,iron,{j*2.374,1.596,1.141*s},{.157,3.207,.182});
                    out.box(bay,gunmetal,{j*1.77,.554,-1.23*s},{1.645,1.083,.086});
                    if(lot.detail){
                        out.box(bay,bronze,{j*1.77,1.103,-1.23*s},{1.658,.06,.098});
                        out.box(bay,enameled,{j*.934,.574,-1.204*s},{.113,1.086,.136});
                        out.box(bay,cool,{j*.934,1.139,-1.204*s},{.108,.104,.121});
                    }
                }
                out.box(bay,railing,{-end*2.507,.61,0},{.101,1.2,2.31});
                // Staff reader and an interlocked equipment locker at
                // the service end of each island. Leave an outer aisle
                // behind the waiting and alighting positions.
                // Keep the locker against the closed end of each island.
                // At the approach it would leave only a metre of clear aisle.
                out.box(bay,iron,{-end*2.19,.782,-s*.238},{.387,1.54,.675});
                out.box(bay,obsidian,{-end*1.966,1.227,-s*.238},{.077,.423,.534});
                auto reader=bay.shift({-end*1.922,1.263,-s*.238}).yaw(end*.25*plan::tau);
                out.box(reader,letter,{0,0,0},{.386,.136,.018});
                out.parts.back().origin=Legend::service;
                out.box(reader,cool,{0,-.139,0},{.191,.019,.016});
                if(lot.detail){
                    out.box(bay,track,{0,3.391,0},{4.773,.104,2.32});
                    out.box(bay,railing,{0,1.122,1.183*s},{5.28,.071,.122});
                    out.box(bay,obsidian,{0,2.946,-1.196*s},{2.32,.419,.107});
                    out.box(bay,letter,{0,2.946,-1.255*s},{2.109,.29,.031});
                    out.parts.back().origin=s<0?Legend::platformB:Legend::platformA;
                }
                if(lot.detail>=2){
                    for(int i=-2;i<=2;i++){
                        out.box(bay,obsidian,{i*.918,3.456,0},{.851,.039,2.154});
                        out.box(bay,tiles,{i*.354,.016,-.846*s},{.187,.018,.381});
                    }
                    for(int i=0;i<5;i++){
                        out.box(bay,bronze,{-end*1.931,1.038+i*.045,-s*.238},{.029,.017,.441});
                        out.box(bay,iron,{-end*2.174,.187+i*.126,s*.106},{.293,.038,.051});
                    }
                }
            }
        }
    }
    // This mechanism stays with the platform when the car leaves.
    // The lip stows under the slab, then overlaps both floor owners.
    static void gate(Kit& out,Axes at,int side,int level,double door,double sill){
        out.box(at,footway,{0,-.035,side*(1.304-.208*sill)},{1.609,.07,.224});
        for(int j:{-1,1}){
            double x=j*(.477+.858*door);
            out.box(at,iron,{x,.485,side*1.395},{.946,.91,.061});
            out.box(at,bronze,{x,.977,side*1.395},{.948,.081,.075});
            if(!level)continue;
            out.box(at,door>.99?cool:stop,{x,1.023,side*1.395},{.732,.037,.048});
            out.box(at,obsidian,{x,.513,side*1.433},{.765,.267,.023});
            out.box(at,letter,{x,.513,side*1.451},{.61,.162,.024});
            out.parts.back().origin=door>.99?(j<0?Legend::exit:Legend::entry):
                (side<0?Legend::gate02:Legend::gate01);
            out.box(at,enameled,{x-j*.432,.466,side*1.443},{.051,.845,.049});
        }
    }
    static Axes car(Kit& out,Axes running,double grade,int side,int level,
                    int coat,int pane,double door){
        auto at=running.roll(-grade);
        auto shoe=at.shift({0,pin,-side*offset}).roll(grade);
        out.box(shoe,iron,{0,0,side*.723},{1.774,.553,.226});
        out.shaft(shoe,bronze,{0,0,side*.737},{0,0,side*1.017},.27);
        if(level>=2)for(int j:{-1,1})for(int k:{-1,1}){
            out.shaft(shoe,gunmetal,{j*.643,k*.253,side*.498},
                      {j*.643,k*.253,side*.756},.099);
        }
        // The whole room hangs on the transverse trunnion. Neither the
        // floor nor the door tracks inherit the inclination of the rail.
        auto forward=at.yaw(.25*plan::tau);
        out.loft(forward,gunmetal,{-2.041,0,-.14,.986,.127,.39},{2.041,0,-.14,.986,.127,.39});
        out.box(at,footway,{0,-.021,0},{4.09,.042,2.013});
        out.skin(forward,coat,{
            {-2.026,0,2.386,.935,.098,.247},{-1.719,0,2.474,1.027,.179,.34},
            {1.719,0,2.474,1.027,.179,.34},{2.026,0,2.386,.935,.098,.247}});
        out.box(at,coat,{0,1.194,-side*.942},{3.941,2.431,.137});
        out.box(at,enameled,{0,2.273,side*.937},{3.971,.248,.128});
        out.box(at,door>.5?cool:stop,{0,2.297,side*1.009},{1.46,.079,.062});
        for(int end:{-1,1}){
            auto face=at.yaw(end*.25*plan::tau);
            // The nose narrows into a chamfered buffer. A sloping sheet
            // of laminated glass rests between the two exposed returns.
            out.loft(face,coat,{1.837,0,.373,1.011,.419,.233},{2.109,0,.416,.834,.333,.244});
            auto glass=face.shift({0,1.507,2.001}).pitch(-.086);
            out.box(glass,pane,{0,0,0},{1.837,1.603,.078});
            out.loft(face,enameled,{1.773,0,2.284,1.004,.145,.32},{1.998,0,2.248,.91,.095,.34});
            for(int j:{-1,1}){
                out.box(glass,gunmetal,{j*.912,0.,0.},{.096,1.618,.081});
                out.box(face,cool,{j*.572,.524,2.108},{.337,.064,.037});
                if(!level)continue;
                out.loft(face,iron,{1.882,j*.973,1.503,.032,.766,.101},
                          {1.984,j*.899,1.49,.045,.737,.211});
                out.box(glass,bronze,{j*.905,0.,.042},{.047,1.493,.03});
                out.box(face,bronze,{j*.693,.371,2.108},{.134,.034,.028});
            }
            double a=1.316*end,slide=end*(.351+.724*door);
            out.box(at,coat,{a,.417,side*.929},{1.279,.847,.146});
            out.box(at,pane,{a,1.496,side*.941},{1.273,1.35,.098});
            out.box(at,coat,{slide,.448,side*1.046},{.695,.899,.058});
            out.box(at,pane,{slide,1.507,side*1.046},{.695,1.252,.058});
            out.box(at,enameled,{slide,2.102,side*1.046},{.695,.143,.058});
            if(level){
                out.box(at,iron,{end*.693,1.468,side*.953},{.072,1.633,.107});
                out.box(at,saffron,{slide,.784,side*1.079},{.693,.106,.019});
                out.box(at,obsidian,{slide-end*.32,1.094,side*1.084},{.052,2.135,.027});
                out.box(at,enameled,{a,.744,side*1.004},{1.266,.138,.027});
                out.shaft(at,bronze,{end*.791,.012,side*.64},{end*.791,2.356,side*.64},.027);
                out.box(at,warm,{0,2.293,end*.589},{3.506,.064,.207});
                if(level>=2){
                    out.box(face,iron,{0,.188,2.094},{1.478,.138,.059});
                    out.box(face,obsidian,{0,.538,2.113},{.401,.146,.014});
                    out.box(face,letter,{0,.542,2.122},{.338,.101,.012});
                    out.parts.back().origin=Legend::lowRail;
                    out.box(at,bronze,{slide,.809,side*1.092},{.691,.043,.012});
                    out.box(at,iron,{slide+end*.185,.92,side*1.094},{.131,.217,.024});
                    out.box(at,door>.5?cool:warm,{slide+end*.185,.963,side*1.108},{.093,.071,.012});
                    out.box(at,gunmetal,{end*1.387,2.177,side*1.006},{.819,.068,.015});
                    out.box(at,warm,{end*1.387,2.177,side*1.017},{.632,.027,.012});
                    if(level>=3){
                        for(int j:{-1,1}){
                            auto edge=at.shift({a,0,side*1.034});
                            out.box(edge,iron,{j*.497,.333,0},{.017,.526,.026});
                            out.box(edge,iron,{0,j*.26+.333,0},{.997,.013,.024});
                            out.box(edge,bronze,{j*.378,.536,side*.018},{.136,.056,.031});
                            out.box(glass,gunmetal,{j*.45,.674,.047},{.641,.043,.031});
                        }
                        out.box(glass,iron,{0,-.725,.046},{1.691,.041,.039});
                        out.box(at,bronze,{0,2.336,end*.83},{3.595,.081,.086});
                        out.box(at,enameled,{end*1.851,1.543,-side*.843},{.081,1.704,.121});
                    }
                    out.box(at,iron,{end*1.474,2.689,0},{.576,.085,1.431});
                    for(int j=-3;j<=3;j++)
                        out.box(at,vent,{end*1.474,2.741,j*.174},{.45,.036,.083});
                }
            }
        }
        auto bench=at.yaw(side<0?.5*plan::tau:0.).shift({0,0,-.578});
        {
            out.box(bench,iron,{0,.205,-.031},{3.63,.405,.375});
            out.box(bench,coat,{0,.411,.052},{3.623,.066,.491});
            out.box(bench,iron,{0,.771,-.203},{3.638,.842,.091});
            if(level>=2)for(int n=-2;n<=2;n++){
                out.box(bench,brick,{n*.709,.801,-.158},{.649,.631,.086});
                out.box(bench,enameled,{n*.709,1.162,-.171},{.417,.158,.061});
            }
        }
        // The duty crew supervise the two ends of the guideway.
        // Leave the standing bay and its central door entirely free.
        for(int j:{-1,1}){
            out.box(bench,iron,{j*1.392,.501,1.281},{.674,.997,.252});
            out.box(bench,enameled,{j*1.392,.943,1.191},{.679,.202,.274});
            if(level){
                auto panel=bench.shift({j*1.392,.991,1.075}).pitch(.47);
                out.box(panel,obsidian,{0,0,0},{.544,.237,.054});
                out.box(panel,cool,{0,0,-.033},{.442,.101,.016});
            }
        }
        return bench;
    }
};
}
