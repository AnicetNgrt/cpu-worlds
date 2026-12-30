#pragma once
#include "habitat-meridian.hpp"
namespace peri::yard {
// All positions in the service yard refer to the inertial spine. The same
// tank can only be in one place. A tendon links the end effector and the
// trolley at all times. Yard traffic is phase-locked to world seconds.
struct Repair:Meridian {
    static double step(double value){
        double u=std::clamp(value,0.,1.);
        return u*u*(3-2*u);
    }
    static double cycle(double time,double period){
        return time-std::floor(time/period)*period;
    }
    void tank(Axes a,int material,bool detail){
        constexpr double x=3.029,y=1.2955,z=1.219;
        // Deck sits inside the edge rails, end sills and corner castings.
        // Recesses keep coplanar caps out of the lit and reflected paths.
        box(a,graphite,{0,-y+.155,0},{2*x-.243,.278,2*z-.207});
        shaft(a,material,{-2.49,.062,0},{2.49,.062,0},1.011);
        for(int s:{-1,1}){
            oval(a,material,{2.478*s,.062,0},{.885,2.02,2.02});
            shaft(a,oxidized,{2.83*s,.064,0},{2.94*s,.064,0},.289);
            for(int q:{-1,1}){
                box(a,titanium,{s*(x-.077),q*(y-.084),0},{.154,.168,2*z-.215});
                box(a,caution,{s*(x-.081),0,q*(z-.063)},{.162,2*y,.126});
                box(a,oxidized,{0,s*(y-.073),q*(z-.065)},{2*x-.301,.138,.122});
                if(detail){
                    shaft(a,titanium,{s*(x-.09),-.97,q*(z-.048)},{s*2.15,.42,q*(z-.048)},.056);
                    box(a,carbon,{s*(x-.076),y-.037,q*(z-.118)},{.163,.086,.177});
                }
            }
        }
        if(!detail)return;
        for(int i:{-2,-1,1,2})shaft(a,shield,{1.027*i-.041,.061,0},{1.027*i+.041,.06,0},1.034);
        for(int s:{-1,1}){
            box(a,placard,{0,.063,s*1.038},{.761,.48,.082});
            pipe(a,titanium,{s*2.821,-.08,.517},{s*2.821,.647,.517},.061);
            pipe(a,brass,{s*2.821,.653,.517},{s*2.822,.653,.216},.059);
            shaft(a,caution,{s*2.774,.675,.486},{s*2.872,.675,.486},.091);
        }
    }
    // A long-haul cargo tender. Pressure cans flank a deep common sill.
    // The upper hardpoint remains free for the transfer spreader.
    void freight(const Axes& a,bool detailed,bool powered){
        box(a,shield,{0,-.116,0},{6.64,4.724,53.79});
        box(a,composite,{0,2.341,0},{7.11,.463,39.22});
        box(a,titanium,{0,2.624,0},{4.66,.102,11.44});
        for(int s:{-1,1}){
            const auto o=a.shift({s*4.459,0,0});
            pressure(o.shift({0,-.248,-.146}),2.153,34.624,thermal);
            shaft(o,graphite,{0,2.013,-18.68},{0,2.013,17.963},.336);
            shaft(o,film,{0,2.223,-18.62},{0,2.223,17.82},.141);
            for(int u=-2;u<=2;u++){
                double z=7.727*u;
                axial(o,graphite,z-.397,z+.426,2.493);
                axial(o,titanium,z-.246,z+.248,2.52);
                box(o,shield,{-.81*s,.078,z},{3.446,5.117,.661});
                box(o,u%2?caution:grill,{1.597*s,.384,z},{1.37,3.892,2.491});
                if(detailed){
                    box(o,titanium,{2.144*s,.63,z},{.57,3.167,.518});
                    box(o,caution,{2.34*s,.16,z},{.284,1.661,.936});
                }
            }
            const Axes manifold=o.shift({-.847*s,0,-22.213});
            axial(manifold,titanium,-2.413,1.768,2.758);
            axial(manifold,thermal,-2.119,1.931,2.833);
            axial(manifold,graphite,-4.169,-2.272,2.327);
            axial(manifold,brass,-4.267,-3.853,2.386);
            bell(manifold.shift({0,0,-4.002}),2.977,4.081,powered,detailed);
            shaft(o,titanium,{0,-1.993,-15.473},{-.816*s,-2.03,-22.511},.513);
            box(o,composite,{-.868*s,-3.79,-.56},{2.72,1.238,37.012});
            for(int i=0;i<6;i++)box(o,radiator,{-.893*s,-4.487,-15.3+5.73*i},{2.643,.219,5.321});
            pressure(o.shift({-.894*s,.06,18.447}),1.398,4.89,fabric);
            box(o,graphite,{-1.078*s,1.858,20.36},{3.278,.813,4.62});
            box(o,s<0?lampStop:lampGo,{-.034*s,1.934,22.591},{.487,.384,.547});
            shaft(o,graphite,{1.471*s,2.11,-19.43},{1.471*s,4.52,-21.761},.168);
            oval(o,lampIce,{1.471*s,4.543,-21.77},{.274,.261,.287});
        }
        loft(a,ceramic,{21.1,0,.03,4.233,3.69,.526},{28.41,0,-.14,2.934,2.287,.619});
        loft(a,cabin,{22.451,0,2.873,3.201,.941,.479},{27.491,0,2.155,2.177,.566,.361});
        axial(a,graphite,27.773,29.095,2.111);
        axial(a,oxidized,28.894,29.425,1.439);
        axial(a,airlock,29.217,29.516,.853);
        for(int s:{-1,1}){
            box(a,grill,{.81*s,3.478,22.19},{1.073,.407,2.41});
            for(int j:{-1,1}){
                const auto p=a.shift({3.451*s,2.288*j,23.32});
                axial(p,titanium,-1.471,.94,.421);
                axial(p,hose,.902,1.327,.389);
            }
        }
        if(detailed){
            for(int side:{-1,1}){
                for(int pair:{-1,1}){
                    const double run=8.33*pair;
                    const auto work=a.shift({side*2.43,3.483,run}).yaw(tau*.25);
                    pressure(work,.754,3.783,film);
                }
            }
        }
    }
    void arm(const Axes& yard,Pt foot,Pt wrist,bool close){
        // The elbow stays on one side of the transfer plane. Reach
        // changes through actual joint rotation of two rigid 8.5 m links.
        Pt d=wrist-foot;
        const double spread=std::sqrt(std::max(0.,8.5*8.5-.25*d.dp(d)));
        Pt elbow=(wrist+foot)*.5+alongX*spread;
        auto segment=[&](Pt a,Pt b){
            Pt v=b-a;
            shaft(yard,ceramic,a,b,.356);
            for(double f:{.119,.843})shaft(yard,titanium,a+v*f,a+v*(f+.056),.407);
            shaft(yard,graphite,a+v*.74,a+v*.794,.38);
            if(close){
                Pt gap=v.unit().cp(alongY)*.36;
                shaft(yard,brass,a+gap,b+gap,.048);
            }
        };
        auto joint=[&](Pt p){
            shaft(yard,titanium,p-alongZ*.51,p+alongZ*.51,.69);
            shaft(yard,graphite,p-alongZ*.572,p+alongZ*.57,.573);
            shaft(yard,caution,p-alongZ*.62,p+alongZ*.61,.328);
            if(close)shaft(yard,carbon,p-alongZ*.64,p+alongZ*.64,.22);
        };
        segment(foot,elbow);
        segment(elbow,wrist);
        joint(foot);
        joint(elbow);
        joint(wrist);
        // Spreader, guides, four locks and an end-of-travel beacon.
        box(yard,shield,wrist+Pt{0,-.669,0},{6.144,.287,1.431});
        for(int s:{-1,1}){
            const auto beam=yard.shift(wrist+Pt{s*2.881,-.774,0});
            box(beam,caution,{0,0,0},{.412,.231,2.427});
            for(int t:{-1,1}){
                box(beam,graphite,{0,-.178,t*1.141},{.185,.301,.197});
                if(close)box(beam,lampGo,{.217*s,.017,t*1.073},{.065,.083,.162});
            }
            shaft(yard,brass,wrist,wrist+Pt{s*2.78,-.468,0},.123);
        }
    }
    void drydock(Axes root,double t){
        const auto yard=root.shift({192,0,-287});

        const bool near=yard.base.size()<432||focal>0.;
        const bool fine=yard.base.size()<137;
        // The yard belongs to the inertial spine. Its truss stops well
        // before the sweep of the rotating wheel and radial elevators.
        lattice(yard,{-163,0,0},{-58,0,0},10.8,.79,10,titanium);
        shaft(yard,ceramic,{-163,.23,0},{-54,.23,0},3.41);
        for(int n=0;n<6;n++){
            double x=-150+n*17;
            shaft(yard,fabric,{x-3,0,0},{x+3,0,0},4.06);
            shaft(yard,brass,{x-1,0,0},{x+1,0,0},4.27);
        }
        lattice(yard,{-60,-3,0},{60,-3,0},8.7,.561,14,oxidized);
        box(yard,graphite,{0,1.47,0},{120,1.741,13.61});
        box(yard,titanium,{0,2.519,0},{120,.542,13.141});
        for(int s:{-1,1}){
            box(yard,shield,{0,2.791,4.677*s},{120,.183,2.84});
            shaft(yard,brass,{-60,2.874,s*5.438},{60,2.874,s*5.438},.176);
            for(int i=0;i<14;i++){
                double x=-56.4+i*8.68;
                if(near)box(yard,i%4==0?lampIce:lampHeat,{x,1.73,s*6.858},{.44,.242,.261});
                if(near)box(yard,i%2?graphite:grill,{x,-3.742,s*4.8},{6.831,5.714,.432});
            }
        }
        pressure(yard.shift({-43,3.737,10.597}).yaw(tau*.25),4.384,28.591,fabric,true);
        pressure(yard.shift({36,2.07,9.997}).yaw(tau*.25),3.893,32.126,thermal);
        for(int s:{-1,1}){
            const auto post=yard.shift({s*55.5,0,0});
            lattice(post,{0,-5,0},{0,10,0},2.952,.28,4,graphite);
            shaft(post,titanium,{0,8.648,0},{0,19.711,0},.694);
            shaft(post,caution,{0,15.913,0},{0,18.028,0},.736);
            oval(post,s==1?lampStop:lampGo,{0,19.734,0},{1.19,1.01,1.126});
            for(int i=0;i<4;i++){
                const auto tab=yard.shift({s*(18.1+i*8.692),-8.69,0});
                shaft(tab,graphite,{0,5.781,0},{0,-4.932,0},.457);
                box(tab,solar,{0,-3.474,0},{7.869,.527,23.478});
            }
        }
        const double c=cycle(t+112.,192.);
        // Depart with the full tank, unload at the remote end, return
        // the frame. The manipulator always follows the tank near deck.
        double load=step((c-14)/15)-step((c-161)/15);
        double rise=step((c-5)/9)-step((c-29)/9)+step((c-152)/9)-step((c-176)/9);
        const auto trip=shipment(t);
        double locked=step((c-39.)/6.)-step((c-146.)/6.);
        const double reach=22.44;
        const double stand=2.79+1.2955;
        const double shipRoof=2.675+1.2955;
        const Pt deck{0,stand+(shipRoof-stand)*load+6.093*rise,-reach*load};
        const Pt shuttle{0,0,-reach-693.*trip.u};
        if(near){
            for(int s:{-1,1})for(int row=0;row<5;row++){
                auto slot=yard.shift({(12.1+row*7.42)*s,stand,0});
                tank(slot,(row+s)%3?enamel:fabric,fine||resolved(slot,1.02));
            }
        }else{
            for(int s:{-1,1})box(yard,ceramic,{s*26.94,stand,0},{37.4,2.58,2.41});
        }
        box(yard,graphite,{.07,2.871,-10.73},{3.29,1.31,9.341});
        shaft(yard,shield,{0,2.781,-reach*.5},{0,5.196,-reach*.5},1.117);
        const Pt effector=deck+Pt{0,2.397+5.33*locked,0};
        arm(yard,{0,5.434,-reach*.5},effector,fine||resolved(yard,1.17));
        const Axes ship=yard.shift(shuttle).yaw(tau*.25);
        freight(ship,ship.base.size()<314||resolved(ship,2.64),false);
        transversal(yard.shift(shuttle),trip.drive);
        auto moving=yard.shift(deck+Pt{0,0,shuttle.z+reach});
        tank(moving,thermal,fine||resolved(moving,1.02));
        cargoValve(moving,trip.volume);
        shaft(yard,brass,{0.,1.9,0.},{0.,2.793,0.},.44);
        discharge(yard.shift({0.,0.,-reach-693.}),trip);
    }
};
}
