#pragma once
#include "habitat-geometry.hpp"
#include <cstdlib>

namespace peri::yard {
using colonies::Pt;
using colonies::Form;
using colonies::Surface;
using colonies::Primitive;
using colonies::alongX;
using colonies::alongY;
using colonies::alongZ;
using colonies::point;
constexpr double tau=6.283185307179586;
enum Skin {
    fabric,ceramic,enamel,titanium,graphite,gold,brass,shield,core,cerulean,
    thermal,solar,panorama,stateroom,airlock,conduit,oxidized,caution,hose,
    grill,radiator,cabin,lampIce,lampHeat,lampStop,lampGo,exhaust,emblem,
    heatTile,carbon,interior,greenhouse,composite,panelLight,film,reactor,burnish,placard,
    registry,windshield,marker,battered,laminate
};
struct Axes {
    Pt base{0,0,0},x=alongX,y=alongY,z=alongZ;
    Pt dir(Pt v)const{return x*v.x+y*v.y+z*v.z;}
    Pt at(Pt p)const{return base+dir(p);}
    V local(V d)const{return V(dot(d,V(x.f())),dot(d,V(y.f())),dot(d,V(z.f())));}
    Axes shift(Pt v)const{return {at(v),x,y,z};}
    Axes roll(double a)const{
        double c=std::cos(a),s=std::sin(a);
        return {base,x*c+y*s,y*c-x*s,z};
    }
    Axes yaw(double a)const{
        double c=std::cos(a),s=std::sin(a);
        return {base,x*c-z*s,y,z*c+x*s};
    }
    Axes pitch(double a)const{
        double c=std::cos(a),s=std::sin(a);
        return {base,x,y*c+z*s,z*c-y*s};
    }
    static Axes from(Pt origin,Pt forward,Pt up){
        Pt z=forward.unit(),x=up.cp(z).unit();
        return {origin,x,z.cp(x),z};
    }
};
inline Axes meridianAxes(Pt at){return Axes::from(at,{.779,-.328,.536},alongY);}
inline Pt stationOffset(const Camera& c){
    if(c.nearBody==5)return Pt{c.nearEye[0],c.nearEye[1],c.nearEye[2]}*-1.e6;
    return (Pt{.12,-1.67,7.3}-point(c.pos))*1.e6;
}
struct Kit {
    // Surface charts, mission fittings, area fixtures and the bridge
    // are independently switchable for matched flight comparisons.
    static unsigned tower(){
        static const unsigned field=[](){
            const char* p=std::getenv("PERI_HABITAT_TOWER");
            return p?unsigned(std::atoi(p)&15):15u;
        }();
        return field;
    }
    static unsigned bay(){
        static const unsigned field=[](){
            const char* p=std::getenv("PERI_HABITAT_BAY");
            return p?unsigned(std::atoi(p)&15):1u;
        }();return field;
    }
    static unsigned drone(){
        static const unsigned field=[](){
            const char* p=std::getenv("PERI_HABITAT_DRONE");
            return p?unsigned(std::atoi(p)&15):1u;
        }();return field;
    }
    std::vector<Form> parts;
    int identity=0;
    // The true outboard shape and load path survive throughout approach.
    // The additional optical scale only affects orbital kits. Stationary
    // building and ground vehicle builders leave it at zero.
    double focal=0.;
    bool resolved(const Axes& origin,double span)const{
        return origin.base.dp(origin.base)<focal*focal*span*span;
    }
    void put(int k,int m,const Axes& axes,Pt p,Pt dimensions){
        parts.push_back({axes.at(p),axes.x,axes.y,axes.z,dimensions*.5,k,m+identity*64});
    }
    void box(const Axes& a,int m,Pt p,Pt size){put(0,m,a,p,size);}
    void oval(const Axes& a,int m,Pt p,Pt size){put(2,m,a,p,size);}
    void shaft(const Axes& a,int m,Pt p,Pt q,double r){
        Pt center=a.at((p+q)*.5),axis=a.dir(q-p);
        double length=axis.size();
        if(length<.0001)return;
        Pt n=axis*(1./length);
        Pt east=n.cp(std::abs(n.z)<.87?alongZ:alongX).unit();
        parts.push_back({center,east,n,east.cp(n),{r,length*.5,r},1,m+identity*64});
    }
    void axial(const Axes& a,int m,double lo,double hi,double r){
        shaft(a,m,{0,0,lo},{0,0,hi},r);
    }
    void pipe(const Axes& a,int m,Pt p,Pt q,double r){
        shaft(a,m,p,q,r);
        oval(a,m,p,{2*r,2*r,2*r});
    }
    // A standard square Warren truss between two end caps. Every brace
    // terminates at the four real load-bearing chords of the member.
    void lattice(const Axes& a,Pt start,Pt end,double width,double chord,int bays,int material){
        Pt axis=(end-start).unit();
        Pt edge=axis.cp(std::abs(axis.z)<.89?alongZ:alongX).unit();
        Pt vertical=axis.cp(edge),delta=end-start;
        for(int i=0;i<4;i++){
            int u=(i==0||i==3)?1:-1,v=i<2?1:-1;
            Pt offset=(edge*u+vertical*v)*(.5*width);
            Pt opposite=((i&1)?edge*u-vertical*v:vertical*v-edge*u)*(.5*width);
            shaft(a,material,start+offset,end+offset,chord);
            for(int j=0;j<bays;j++){
                Pt p=start+delta*(double(j)/bays),q=start+delta*(double(j+1)/bays);
                if(j&1)shaft(a,titanium,p+offset,q+opposite,chord*.62);
                else shaft(a,titanium,p+opposite,q+offset,chord*.62);
                if(j%3==0)shaft(a,graphite,p+offset,p+opposite,chord*.83);
            }
            shaft(a,graphite,end+offset,end+opposite,chord*.87);
        }
    }
    // Capped curved wall, measured along each Axes::y. x,z are local
    // coordinates at the lower and upper level. rx,rz are the maximum
    // plan radii, independent of taper. Foot and brow scale the lower
    // and upper section relatively, while bulge controls the curvature
    // of squared radius across the two ends.
    void profile(const Axes& axes,int m,Pt low,Pt high,double rx,double rz,
                 double foot=1.,double brow=.71,double bulge=.176){
        if(std::min({rx,rz,high.y-low.y})<.004)return;
        foot=std::clamp(foot,.021,1.);brow=std::clamp(brow,.021,1.);
        bulge=std::clamp(bulge,.014,1.);
        Pt mid=(low+high)*.5,delta=(high-low)*.5;
        double hx=rx+std::abs(delta.x),hz=rz+std::abs(delta.z);
        double b=.5*(brow*brow-foot*foot);
        double c=.5*(brow*brow+foot*foot)+bulge;
        double crest=std::clamp(.5*b/bulge,-1.,1.);
        double peak=std::sqrt(c+crest*(b-bulge*crest));
        colonies::Loft chart{float(hx/rx*peak),float(hz/rz*peak),float(b),float(bulge),
            float(delta.x/hx),float(delta.z/hz),float(c),0};
        parts.push_back({axes.at(mid),axes.x,axes.y,axes.z,{hx,delta.y,hz},4,m+identity*64,chart,0});
    }
    struct Frame {
        double z,x,y,w,h,corner;
    };
    void loft(const Axes& a,int m,Frame l,Frame r){
        if(l.z>r.z)std::swap(l,r);
        const Pt mid{.5*(l.x+r.x),.5*(l.y+r.y),.5*(l.z+r.z)};
        const double x=std::max(l.w,r.w)+.5*std::abs(l.x-r.x);
        const double z=std::max(l.h,r.h)+.5*std::abs(l.y-r.y);
        if(r.z-l.z<1.e-5||x<1.e-4||z<1.e-4)return;
        double left=l.corner*std::min(l.w/x,l.h/z);
        double right=r.corner*std::min(r.w/x,r.h/z);
        colonies::Loft shape{
            float(.5*(r.w+l.w)/x),float(.5*(r.h+l.h)/z),
            float(.5*(r.w-l.w)/x),float(.5*(r.h-l.h)/z),
            float(.5*(r.x-l.x)/x),float(.5*(r.y-l.y)/z),
            float(.5*(left+right)),float(.5*(right-left))
        };
        parts.push_back({a.at(mid),a.x,a.z,a.y,{x,.5*(r.z-l.z),z},3,m+identity*64,shape,float(mid.z)});
    }
    void skin(const Axes& a,int m,std::initializer_list<Frame> rings){
        for(auto f=rings.begin()+1;f!=rings.end();++f)loft(a,m,*(f-1),*f);
    }
    // A flared, open thrust chamber. The luminous face is recessed behind
    // the outer lip. Twenty-four facets form the jacket and cooling runs.
    void bell(const Axes& a,double r,double length,bool powered,bool detailed){
        const int steps=detailed||resolved(a,r*9.)?24:12;
        axial(a,carbon,-.38*length,.25*length,r*.69);
        axial(a,ceramic,-.305*length,-.097*length,r*.741);
        axial(a,burnish,-.441*length,-.303*length,r*.67);
        axial(a,core,-.474*length,-.428*length,r*.577);
        axial(a,powered?exhaust:grill,-.499*length,-.469*length,r*.348);
        const double stride=tau/steps,rise=.397*r,run=.61*length;
        const double lengthwise=std::sqrt(rise*rise+run*run);
        const double width=std::tan(stride*.5)*r;
        for(int i=0;i<steps;i++){
            const Axes root=a.roll(i*stride);
            const Axes petal=root.shift({0,.787*r,-.691*length}).pitch(std::atan2(rise,run));
            loft(petal,burnish,{-.506*lengthwise,0,0,width*1.03,r*.034,.044},
                               {.506*lengthwise,0,0,width*.658,r*.038,.051});
            box(petal,titanium,{0,.008*r,-.501*lengthwise},{width*2.091,r*.099,.057*length});
            if(detailed){
                shaft(root,oxidized,{0,r*1.011,-.949*length},{0,r*.662,-.423*length},r*.025);
                if(i%3==0)shaft(root,brass,{0,r*.937,-.664*length},{0,r*.788,.13*length},r*.036);
            }
        }
    }
    void hatch(const Axes& a,int side,bool close){
        // 1.00 x 2.20 m clear. The lock sits flush in a 3.3 m pressure bay.
        const Axes h=a.shift({2.316*side,.026,1.386}).yaw(side*tau*.25);
        box(h,graphite,{0,0,-.071},{1.496,2.578,.362});
        box(h,titanium,{0,0,.117},{1.36,2.442,.077});
        box(h,carbon,{0,0,.175},{1.17,2.295,.055});
        box(h,enamel,{0,0,.212},{1.038,2.204,.039});
        box(h,graphite,{0,.469,.246},{.652,.553,.063});
        box(h,cabin,{0,.469,.282},{.575,.461,.015});
        box(h,emblem,{0,-.893,.243},{1.012,.21,.023});
        if(!close)return;
        box(h,graphite,{.331,-.027,.255},{.108,.384,.041});
        box(h,caution,{.256,-.035,.304},{.244,.043,.039});
        for(int j=0;j<3;j++){
            box(h,oxidized,{-.556,-.711+.714*j,.24},{.119,.174,.057});
            box(h,graphite,{-.553,-.699+.714*j,.269},{.098,.013,.018});
        }
        for(int s:{-1,1}){
            shaft(h,titanium,{.754*s,-.744,.198},{.754*s,.944,.198},.024);
            for(double y:{-.744,.944})shaft(h,titanium,{.754*s,y,.21},{.754*s,y,-.149},.032);
        }
        box(h,placard,{0,-.541,.244},{.384,.122,.021});
    }
    // Common to the research taxis, carrier launches and flight crews.
    // The small charging shoe takes no passengers. The larger pressure
    // opening sits on top of the launch, between the cockpit and engines.
    static constexpr double noseFace=9.221,noseAxis=-.581,dorsalFace=2.058;
    void dorsalLink(const Axes& lock,double capture,double base,double radius,bool fine){
        const double tip=base-1.42-(base-1.42-dorsalFace)*capture;
        axial(lock,thermal,tip+.61,base,1.52);
        axial(lock,brass,tip+.21,tip+.61,1.18);
        axial(lock,hose,tip,tip+.21,.798);
        if(!fine)return;
        // Eight pistons parallel to the travel direction. Their shoes
        // stay outside the throat for the full extension and retraction.
        const double lever=radius-.90;
        for(int k=0;k<8;++k){
            const auto leg=lock.roll((k+.5)*tau/8.);
            const double lo=1.36,hi=lever+.19;
            box(leg,titanium,{0.,.5*(lo+hi),tip+.87},{.38,hi-lo,.246});
            shaft(leg,burnish,{0.,lever,tip+.993},{0.,lever,base},.125);
            box(leg,capture>.999?lampGo:(k%2?caution:lampIce),
                {0.,radius-.34,base-.12},{.46,.27,.24});
        }
    }
    // Eighteen metre reusable launch. Profile ordinates are common to
    // every pose. Separate sections carry heat shield, upper pressure bay,
    // faceted cockpit glazing, tapered chines and aft thermal equipment.
    void launch(const Axes& a,unsigned pilot,bool fine,bool close,bool powered){
        fine|=resolved(a,2.4);
        close|=resolved(a,.48);
        const int saved=identity;
        identity=1+int(pilot&15);
        // The charging shoe defines the fore contact. The carbon
        // radome and both pressure bands terminate behind the shoe.
        skin(a,heatTile,{
            {-6.088,0,-.708,1.82,.939,.49},{-3.85,0,-.788,2.493,1.01,.67},
            {1.19,0,-.945,2.338,.914,.54},{5.79,0,-.823,1.923,.641,.55},
            {8.37,0,-.728,.931,.365,.54},{9.168,0,-.605,.465,.186,.48}
        });
        skin(a,battered,{
            {-5.98,0,.117,2.17,1.594,.501},{-3.65,0,.19,2.483,1.821,.487},
            {.431,0,.146,2.362,1.654,.546},{2.68,0,.141,2.339,1.63,.504},
            {5.83,0,-.093,1.934,1.129,.478},{8.27,0,-.419,1.043,.531,.512},
            {9.182,0,-.581,.463,.159,.504}
        });
        skin(a,windshield,{
            {2.21,0,1.068,1.724,1.159,.527},{3.73,0,1.107,1.619,1.091,.52},
            {4.69,0,.971,1.428,1.043,.47},{6.381,0,.203,1.192,.617,.38}
        });
        loft(a,carbon,{1.27,0,1.47,1.237,.68,.44},{2.53,0,1.43,1.744,.843,.598});
        loft(a,ceramic,{1.282,0,1.548,1.257,.674,.47},{2.45,0,1.468,1.745,.842,.61});
        loft(a,ceramic,{2.28,0,2.062,1.199,.285,.54},{4.067,0,2.144,.948,.112,.61});


        // A 1.8 metre dorsal coupling sits between the two seats and
        // coolant manifolds. The forebody remains unobstructed on approach.
        const Axes lock=a.shift({0,1.762,-.14}).pitch(-tau*.25);
        axial(lock,carbon,-.259,.187,1.083);
        for(int j=0;j<8;j++){
            auto q=lock.roll(j*tau/8);
            box(q,graphite,{1.099,0,-.016},{.214,.302,.29});
            box(q,brass,{1.138,0,.116},{.131,.17,.073});
        }
        axial(lock,brass,.163,.279,.946);
        axial(lock,airlock,.267,dorsalFace-1.762,.821);
        for(int s:{-1,1}){
            const int nav=s<0?lampStop:lampGo;
            // Shoulder, heat-deflecting chine and removable side lock.
            skin(a,composite,{
                {-5.545,2.38*s,-.505,.369,.401,.48},{-2.612,2.564*s,-.316,.342,.417,.533},
                {2.344,2.354*s,-.646,.146,.221,.38},{6.826,1.523*s,-.584,.176,.14,.367},
                {8.41,.822*s,-.61,.14,.095,.34}
            });
            skin(a,emblem,{
                {2.323,s*2.419,-.419,.149,.124,.21},{5.012,1.979*s,-.333,.153,.127,.21},
                {6.93,1.465*s,-.457,.162,.111,.21},{8.259,.883*s,-.535,.092,.057,.21}
            });
            // The glazing carries its moulded ribs in surface coordinates.
            const Axes serial=a.shift({s*4.952,.144,-4.582}).yaw(s*tau*.25-.018*s);
            box(serial,registry,{0,0,.071},{1.464,.439,.059});
            // Angled swept wing. A narrow surface is a radiator, the
            // trailing edge folds up into the vertical stabiliser.
            const Axes plane=a.yaw(s*tau*.25);
            skin(plane,titanium,{
                {1.926,2.038*s,-.621,2.118,.32,.603},{3.681,2.16*s,-.384,2.88,.338,.477},
                {6.608,3.808*s,-.43,1.398,.212,.459}
            });
            skin(plane,enamel,{
                {2.069,2.061*s,-.553,2.024,.216,.44},{3.627,2.29*s,-.238,2.71,.26,.38},
                {6.439,3.851*s,-.241,1.206,.163,.53}
            });
            loft(plane,emblem,{6.35,3.79*s,-.349,1.529,.219,.53},{6.662,3.823*s,-.345,1.33,.18,.53});
            oval(a,nav,{s*6.627,-.323,-2.62},{.176,.168,.218});
            // External replaceable nacelles. These are integrated into
            // the wing rather than attached beyond an empty cantilever.
            const Axes pod=a.shift({s*4.139,.083,-2.668});
            skin(pod,battered,{
                {-3.727,0,.019,.814,.907,.603},{-2.132,0,.066,.879,.923,.564},
                {1.598,0,-.053,.819,.797,.579},{2.781,0,-.214,.671,.533,.495},
                {3.596,0,-.284,.318,.171,.57}
            });
            loft(pod,emblem,{.067,0,.044,.896,.893,.546},{.581,0,.031,.89,.882,.551});
            axial(pod,titanium,-4.299,-3.561,.777);
            axial(pod,core,-4.006,-3.862,.783);
            axial(pod,reactor,-4.419,-4.235,.665);
            bell(pod.shift({0,0,-4.363}),.741,1.126,powered,close);
            // Two canted stabilisers grow from the wing roots.
            const Axes blade=a.shift({s*3.823,.312,-3.728}).roll(-s*.27).pitch(-tau*.25);
            skin(blade,ceramic,{
                {0,0,.03,.231,1.673,.514},{1.65,0,.849,.157,1.146,.409},
                {3.439,0,1.631,.114,.693,.391}
            });
            loft(blade,emblem,{2.53,0,1.207,.154,.924,.414},{2.96,0,1.416,.149,.867,.478});
            box(blade,titanium,{0,1.612,3.456},{.183,1.412,.071});
            box(blade,nav,{0,2.24,3.489},{.183,.147,.081});
            const Axes flag=blade.shift({.153*s,1.536,2.076}).pitch(tau*.25).yaw(s*tau*.25);
            box(flag,marker,{0,0,.027},{1.228,.578,.058});



            hatch(a,s,close);
            if(!fine)continue;
            // Routed service points and thermal louvres.
            for(int j=0;j<3;j++){
                const Axes q=a.shift({s*(4.936+.043*j),.422,-2.16-.256*j}).yaw(s*tau*.25);
                box(q,laminate,{0,0,.027},{.188,.455,.123});
                box(q,carbon,{0,0,.101},{.112,.331,.033});
            }
            for(int j=0;j<3;j++){
                const Axes nozzle=pod.shift({s*.73,.084,1.015-.375*j}).yaw(s*tau*.25);
                axial(nozzle,titanium,-.161,.213,.137);
                axial(nozzle,core,.209,.242,.112);
                axial(nozzle,burnish,.229,.246,.063);
            }
            box(pod,shield,{0,.876,-1.23},{.783,.192,2.39});
            box(pod,grill,{0,.977,-1.247},{.67,.022,2.18});
            for(int j=0;j<8;++j)box(pod,titanium,{0,.994,-2.21+j*.269},{.667,.023,.046});
            shaft(pod,film,{s*.662,.325,-3.397},{s*.858,.39,-2.128},.093);
            shaft(pod,graphite,{s*.858,.39,-2.128},{s*.839,.395,-.138},.084);
            for(int j=0;j<3;++j)box(a,ceramic,{s*2.384,.11,-1.208-.648*j},{.197,1.106,.565});
            for(int j=0;j<5;++j)box(a,cabin,{s*2.381,.52,-1.039-.479*j},{.223,.365,.263});
            box(a,emblem,{s*2.46,.079,-2.219},{.113,.171,2.804});
            const Axes access=a.shift({s*2.124,.414,-4.041}).yaw(s*tau*.25);
            box(access,grill,{0,0,.241},{1.24,.63,.227});
            box(access,placard,{0,.42,.29},{.917,.261,.167});
            for(int j=0;j<4;j++)shaft(a,oxidized,{1.43*s,.78,-5.61-.154*j},{2.61*s,.294,-5.302-.168*j},.046);
            box(a,radiator,{s*5.661,.014,-3.601},{1.282,.074,2.212});
            shaft(pod,graphite,{0,.079,2.56},{0,-.131,3.681},.111);
            if(close)for(int j=0;j<6;j++){
                double spin=j*tau/6;
                Pt b{.648*std::cos(spin),.648*std::sin(spin),0};
                shaft(pod,brass,b-alongZ*4.82,b-alongZ*4.08,.04);
            }
        }
        // Dark, replaceable optical radome and a recessed ranging pair.
        loft(a,carbon,{8.881,0,-.518,.679,.325,.493},{9.204,0,noseAxis,.48,.21,.553});
        axial(a.shift({0.,noseAxis,0.}),burnish,9.204,noseFace,.165);
        for(int s:{-1,1}){
            const auto cam=a.shift({s*.49,-.164,7.88}).yaw(s*.359);
            axial(cam,graphite,-.234,.324,.173);
            axial(cam,titanium,.297,.353,.142);
            axial(cam,cabin,.344,.362,.12);
            axial(cam,s==1?lampIce:lampHeat,.355,.368,.057);
            const Axes fore=a.shift({s*1.738,.193,5.651}).yaw(s*(tau*.25-.267));
            box(fore,grill,{0,0,.147},{.556,.295,.176});
            if(fine){
                for(int i=0;i<3;i++){
                    const Axes port=fore.shift({.187*i-.198,0,.231});
                    axial(port,oxidized,-.034,.041,.09);
                    axial(port,core,.037,.048,.066);
                }
            }
        }
        axial(a,graphite,-6.733,-5.663,1.793);
        axial(a,reactor,-6.962,-6.111,1.613);
        bell(a.shift({0,0,-6.654}),1.694,2.156,powered,fine);
        for(int s:{-1,1}){
            const Axes roof=a.shift({s*.861,1.829,-3.786}).roll(-.287*s);
            box(roof,shield,{0,0,0},{1.76,.29,4.671});
            box(roof,radiator,{0,.148,0},{1.51,.196,3.88});
            for(int j=0;j<3;j++)shaft(roof,gold,{s*(.65+.127*j),-.18,-2.563},{s*(.65+.127*j),-.18,1.889},.051);
        }
        if(fine){
            for(int i=0;i<16;i++){
                double u=i*tau/16;
                Pt p{1.451*std::sin(u),1.451*std::cos(u),-6.859};
                shaft(a,titanium,p,p-alongZ*.491,.057);
                box(a.roll(u),shield,{1.641,0,-6.134},{.511,.37,1.043});
            }
            for(int j=0;j<12;j++){
                const Axes arm=lock.roll(j*tau/12.);
                box(arm,titanium,{.973,0,.229},{.229,.147,.213});
                box(arm,shield,{.973,0,.348},{.158,.136,.041});
            }
            shaft(a,hose,{0,1.993,-4.79},{0,2.637,-5.162},.026);
            oval(a,lampIce,{0,2.647,-5.161},{.109,.112,.124});
        }
        identity=saved;
    }
};
}
