#pragma once
#include "habitat-signs.hpp"
#include "habitat-arboretum.hpp"
#include "habitat-arbor.hpp"
#include "habitat-planting.hpp"
#include "habitat-demand.hpp"
#include "habitat-cycle.hpp"
#include <algorithm>
#include <cmath>

namespace peri::metropolis {
namespace tenancy {
using colonies::Pt;
using yard::Kit;
using yard::Axes;
inline constexpr double pi=3.14159265358979323846;
inline unsigned places(){
    static const unsigned field=[](){
        const char* p=std::getenv("PERI_HABITAT_STREET");
        return p?unsigned(std::atoi(p)&15):15u;
    }();
    return field;
}
// An occupied section has a hot face, a sheltered end and a way to
// collect the water coming off it. Work entirely in the bearing of
// the parcel. Absolute positions disappear in a cached page.
struct BlockClimate {
    enum Method {coast=1,court=2,clay=3};
    Method method;
    double sun,open,lee,head;
    BlockClimate(const Axes& axes,const Parcel& site,const Demand& use) {
        const bool market=site.family==13;
        const bool shore=market&&(unsigned(site.style)&(1u<<19));
        const int group=market?(unsigned(site.style)>>20)&7:site.family;
        // On the Pelagos municipal chart +Z faces the equator. Low
        // east and west sun also needs a reveal on the exposed side.
        sun=std::min(1.,.139+.809*std::max(0.,axes.z.z)+.481*std::abs(axes.z.x));
        open=std::clamp(.19+.531*use.exposed+.19*shore+.21*(1.-use.constrained),.16,1.);
        const double side=axes.x.z+.25*(use.accent(963)-.5);
        lee=side>=0.?-1.:1.;
        head=std::clamp(.427*open+.311*sun+.262*use.capital,0.,1.);
        const double run=(site.join&3)?.137*group:use.unit(11207);
        double salt=.118+.393*shore+.141*use.shift+.232*open;
        double garden=site.world?0.:.21+.457*use.residents+.26*sun+.173*std::min(1.,site.depth/7.);
        double earth=.169+.22*use.service+.27*(1.-open)+.097*(group==1||group==4);
        double t=(.79*run+.21*use.accent(11208))*(salt+garden+earth);
        method=t<salt?coast:t<salt+garden?court:clay;
    }
};


// The local store plane faces +Z. Positive Y measures metres above
// finished grade. The outside edge of the tenancy is z=0. Hardware,
// displays and step faces stay inside the plot even at level four.
struct Booth {
    Kit& kit;
    Axes a;
    uint64_t seed;
    unsigned level,use;
    bool moon,sealed,detached;
    double density,means,fill,supply,comfort;
    unsigned stamp;
    int primary,dark,clad,lit;
    unsigned district;
    uint32_t draw(unsigned i)const{return architecture::choice(seed,i);}
    double unit(unsigned i)const{return (draw(i)>>8u)*(1./16777216.);}
    Booth(Kit& out,Axes frame,const Parcel& lot,unsigned index,unsigned type,const Demand& need):
        kit(out),a(frame),seed(need.address^(0x85e0d33a69ff283dull*uint64_t(index+11u))),
        level(lot.detail),use(type%8),moon(need.terrain==2),sealed(need.terrain>0),
        detached(lot.family>=8),density(need.activity()),means(need.capital),
        fill(need.fill),supply(need.shift),comfort(need.residents),district(need.district){
        double typeMaterial=.67*need.accent(281)+.33*unit(8);
        double binder=.48*means+.32*unit(33)+.20*need.accent(5);
        primary=moon?(typeMaterial>.77?bronze:typeMaterial>.52?rust:typeMaterial>.35?iron:gunmetal):
            (typeMaterial>.71?patina:typeMaterial>.43?brick:typeMaterial>.187?gunmetal:iron);
        dark=unit(9)>.12+.64*means?obsidian:basalt;
        clad=moon?(binder>.617?limestone:bronze):(binder>.681?tiles:binder>.48?enameled:iron);
        lit=(moon||use==cafe||use==marketHall||(unit(11)>.18+.38*supply))?warm:cool;
        stamp=(unsigned(out.identity)&65536u)|(draw(19)&65535u);
    }
    void tag(unsigned address=~0u){
        auto& form=kit.parts.back();
        form.skin=(form.skin&63)+int(stamp<<6);
        if(address==~0u)address=unsigned(255.*std::clamp(fill*(.74+.39*unit(74)),0.,1.)+.5);
        form.origin=float(0x400000u|(district<<12)|(use<<9)|(address&255u));
    }
    void board(unsigned joint){
        // Every cut has a stable grain phase regardless of its LOD.
        auto& form=kit.parts.back();
        unsigned id=(stamp&65536u)|(draw(8493+joint)&32767u);
        form.skin=(form.skin&63)+int(id<<6);
    }
    void box(int material,Pt point,Pt size){
        if(std::min({size.x,size.y,size.z})<.001)return;
        kit.box(a,material,point,size);tag();
    }
    void oval(int material,Pt point,Pt size){
        kit.oval(a,material,point,size);tag();
    }
    void neck(int material,Pt foot,Pt head,double dx,double dz,double bottom,double top,double camber){
        if(std::min({dx,dz,head.y-foot.y})<.005)return;
        kit.profile(a,material,foot,head,dx,dz,bottom,top,camber);tag();
    }
    void relief(int material,double x,double y,double z,double w,double h,double thickness,
                double bevel=.4,double taper=.92){
        if(std::min({w,h,thickness})<.001)return;
        kit.loft(a,material,{z-thickness,x,y,.5*w,.5*h,bevel*.71},
                            {z,x,y,.5*w*taper,.5*h*taper,bevel});
        tag();
        // A shelf relief is swept along depth. On a glass wall,
        // rotate its optical frame to put the vertical in loft Z.
        if(material>=office&&material<=atrium){
            auto& pane=kit.parts.back();
            pane.skin|=1<<22;
            pane.origin=float(int(pane.origin)|256);
        }
    }
    void sign(double x,double y,double front,double w,double h,unsigned kind){
        if(w<.24||h<.035)return;
        kit.box(a,letter,{x,y,front-.014},{w,h,.028});
        tag(kind);
        // Bit 8 on a sign box marks a tenant's lettering. It has no
        // relation to the transposed chart used by a swept loft.
        kit.parts.back().origin+=256.f;
    }
    // Pressurised shops exchange sealed inventory. A district's shift,
    // residential demand and throughput select a trade. The side sign
    // and the counter see the same lease even on a different LOD.
    enum Stock { carriers, winches, tools, suits, filters, gas, coolant };
    Stock stock()const{
        if(use==cafe)return unit(4352)<.38+.31*comfort+.23*supply?gas:coolant;
        double cargo=.27+.82*fill;
        double cable=.16+1.04*supply;
        double bench=.21+.84*supply+.51*means;
        double fabric=.18+.69*comfort+.37*(1.-supply);
        // A busy exchange has more suit cycles per hour and more
        // particulate load per cycle. It turns over filters fastest.
        double cell=.13+.22*means+2.*density*density*density;
        double t=unit(4356)*(cargo+cable+bench+fabric+cell);
        if((t-=cargo)<0.)return carriers;
        if((t-=cable)<0.)return winches;
        if((t-=bench)<0.)return tools;
        return t<fabric?suits:filters;
    }
    unsigned stockSign()const{
        switch(stock()){
        case carriers:return density>.729?parcelHall:stores;
        case winches:return rigging;
        case tools:return toolHire;
        case suits:return suitKits;
        case filters:return airFilters;
        case gas:return airFill;
        case coolant:return coolantBay;
        }
        return stores;
    }

    // The local function selects the sign. A wet market and a pressure
    // service hall have no reason to carry the same product names.
    unsigned name()const{
        double k=unit(81);
        if(sealed){
            // Only pressure-rated equipment is reachable from outside.
            if(use==cafe||use==marketHall)return stockSign();
            if(use==repair)return supply>.52?forge:service;
            if(use==dispatch)return k<supply?freight:storage;
            if(use==domestic)return k<.67?quarters:locks;
            if(use==survey)return polarLab;
        }
        double shop=unit(634);
        if(use==cafe&&shop>.56)return k>.71?blueCup:k>.37?brassKettle:cafeMira;
        if(use==marketHall&&shop>.47)return k>.51?freshFruit:dailyGoods;
        if(use==repair&&shop>.467)return k>.472?gearHouse:latheShop;
        if(use==dispatch&&shop>.79)return parcelHall;
        if(use==survey&&shop>.534)return k>.517?tideSurvey:northStar;
        if(use==domestic&&shop>.63)return manorLodge;
        if(use==cafe)return comfort>.43&&k<.42?tea:coffee;
        if(use==marketHall)return k<supply?fishbar:k<.68?harborFish:market;
        if(use==medicine)return means<.38?clinic:k<.46?pharmacy:pharmacyWalk;
        if(use==dispatch)return k<supply?freight:k<density?exchange:shipping;
        if(use==repair)return k<.51?brickworks:glassware;
        if(use==survey)return means>.71?museum:atlas;
        if(use==domestic)return k<.73?quarters:inn;
        return k<density?assist:tickets;
    }
    // The gallery sweeps from the rear shutter to the public mouth.
    // A solid plinth bears the curved vessel along its lower chord.
    void ovalFace(int m,double x,double y,double z,double w,double h,double thickness,double shrink){
        Axes aperture{a.base,a.x,a.z,a.y};
        kit.profile(aperture,m,{x,z-thickness,y},{x,z,y},w*.5,h*.5,1.,shrink,.019);
        tag();
    }
    // Each section is horizontal, with independent half extents at
    // either end. A glass course keeps its vertical texture axis.
    void fold(int m,Kit::Frame lower,Kit::Frame upper){
        if(upper.z-lower.z<.001)return;
        kit.loft({a.base,a.x,a.z,a.y},m,lower,upper);
        tag();
        if(m>=office&&m<=atrium)kit.parts.back().skin|=1<<22;
    }
    void imprint(unsigned word,double x,double y,double z,double maxWidth,double maxHeight){
        double ratio=labelAdvance(text[word])/21.;
        double w=std::min(maxWidth,maxHeight*ratio);
        sign(x,y,z,w,w/ratio,word);
    }
    // A continuous trough captures water outside the compression
    // face. Include the lip even at low resolution, and leave the
    // front sixth of the root box clear for trailing vegetation.
    void cistern(int m,double x,double y,double z,double w,double d,double h,double down,unsigned key){
        if(w<.69||d<.31)return;
        fold(m,{y-.406,x,z-.069*d,.45*w,.344*d,.29},
               {y-.036,x,z-.065*d,.5*w,.401*d,.218});
        if(!level)return;
        box(sealed?vent:basalt,{x,y-.048,z-.067*d},{w*.939,.096,d*.734});
        if(level>2)box(bronze,{x,y-.077,z+.32*d},{w*.897,.062,.047});
        if(!sealed&&level>=2)
            yard::arboretum::plant(kit,a.shift({x,y-.004,z}),{w*.917,h,d},
                                  draw(key),int(level)-2,.754+.219*comfort,.67,down);
    }

    void suite(double width,double depth,double height);
    // A compact life-support, rescue or garden alcove. Lower seals
    // are pressed into the base of the case instead of sitting on stilts.
    void cabinet(double w,double depth,double h,bool garden){
        if(level<2||w<1.6||depth<.72||h<1.72)return;
        double signSide=(draw(36)&1)?1.:-1.;
        double left=-.303*w*signSide,right=.198*w*signSide;
        const double z=-depth*.5;
        int metal=garden?patina:primary;
        relief(metal,0,.39*h,-.174,w,.78*h,depth-.175,.51,.925);
        neck(clad,{left,0,z},{left,h,z-.04},.173*w,.415*depth,1.,.51,.263);
        // Even a shallow service cassette leaves the public plaque
        // and its backing face outside the volume of the upper seal.
        double shell=std::min(.5*depth-.132,.42);
        neck(garden?moss:iron,{right,h*.574,z},{right,h*.858,z},.274*w,shell,1.,.56,.21);
        if(level<3)return;
        relief(obsidian,right,.486*h,-.106,w*.456,.479*h,.289,.394,.907);
        if(garden){
            // A sealed algae cassette or a terrace bed. Vertical panels
            // have different exposure, height and foliage density.
            for(int j=0;j<4;j++){
                double x=right+(.108*j-.164)*w;
                double size=unit(j+110);
                oval(j%3==1?patina:moss,{x,(.451+.107*size)*h,-.099},{w*.105,h*(.296+.114*size),.163});
            }
            box(warm,{right,.653*h,-.049},{.367*w,.026,.051});
        }else{
            relief(gunmetal,right,.433*h,-.058,.341*w,.186*h,.217,.132,.958);
            box(lit,{right,.531*h,-.072},{.241*w,.038,.068});
            sign(right,.604*h,-.055,.389*w,std::min(.241,h*.102),moon?service:assist);
        }
        box(garden?bronze:rust,{left,.421*h,-.083},{.142*w,.413*h,.126});
        if(level<4)return;
        for(int i=0;i<5;i++){
            int material=i==0?lit:iron;
            box(material,{left,(.343+.054*i)*h,-.027},{.123*w,.022,.034});
        }
        box(clad,{right,.227*h,-.049},{.42*w,.08,.063});
        box(dark,{right,.168*h,-.131},{.312*w,.049,.112});
    }
    static constexpr double benchTop=.5105;
    static int benchCount(double w){return std::max(2,int(w/1.49));}
    static double benchAxis(double w,int index){return w*((index+.5)/benchCount(w)-.5);}
    void bench(double width,double depth,bool plants){
        if(level<2||width<2.1||depth<.736)return;
        double w=width,h=plants?.61:.426,skin=depth;
        relief(dark,0,.5*h,-.088,w,h,skin-.088,.22);
        box(primary,{0,.93*h,-.5*skin},{w*.978,.11,skin*.954});
        if(!plants){
            for(int i=0;i<benchCount(w);i++){
                double x=benchAxis(w,i);
                box(bronze,{x,benchTop-.036,-.419*skin},{.864*w/benchCount(w),.072,skin*.471});
            }
        }
        if(level<3)return;
        if(plants){
            double soil=.93*h+.064;
            box(brick,{0,soil-.016,-.51*skin},{w*.939,.032,skin*.828});
            yard::arboretum::plant(kit,a.shift({0,soil-.01,-.51*skin}),
                {std::min(w*.872,2.54),.771+.489*unit(304),skin*.691},
                draw(307),int(level)-2,.346+.413*comfort,.67);
        }else{
            relief(clad,0,.696,-skin*.73,w*.911,.624,skin*.22,.31);
        }
        if(level<4)return;
        box(lit,{0,.12,-.047},{.611*w,.041,.086});
        box(gunmetal,{0,.25,-.086},{w*.863,.055,.091});
    }
    // The inlaid walk marker faces the road. Its folded shell and lit
    // register stay inside the kerb service strip, away from elbows.
    void blade(double width,double height,unsigned purpose){
        if(level<2||width<.32||height<1.04)return;
        double w=width,h=height;
        relief(primary,0,.5*h,-.051,w,h,.092,.391,.832);
        if(level<3)return;
        relief(iron,0,.707*h,-.024,w*.782,h*.448,.086,.173);
        box(lit,{0,.789*h,-.019},{w*.638,.037,.023});
        if(level<4)return;
        double r=std::min(.13,w*.143);
        if(w>.68)sign(0,.655*h,-.006,w*.717,r,purpose);
        else box(bronze,{0,.665*h,-.017},{w*.451,.086,.013});
        for(int k=0;k<4;k++)
            box(k?bronze:cool,{0,h*(.25+.045*k),-.024},{w*.36,.026,.041});
    }
};
} // namespace tenancy
} // namespace peri::metropolis
#include "habitat-frontage.hpp"
namespace peri::metropolis::tenancy {
// The street builder receives a clipped span from civil::Construction.
// Core uses metres only. Never place anything in an intersection, the
// carriageway, or the uninterrupted walk between a light and an entry.
// A street's mounting strip is always 320 mm wide, including on the
// narrowest quay. Enter the walking clearance only above 3.2 m. The
// luminous lens faces down and is also the aperture for irradiance rays.
inline unsigned boulevard(){
    static const unsigned field=[](){
        auto p=std::getenv("PERI_HABITAT_WALK");
        return p?unsigned(std::atoi(p)&31):31u;
    }();
    return field;
}
// The root zone uses the same small sidewalk strip as a streetlight.
// Pruning raises the crown over the tallest vehicles before branching.
// Width is limited by the actual walkway and by the next standard.
inline void avenueTree(Kit& out,const Axes& foot,const Parcel& q,const Demand& need,
                       double width,double span,unsigned phase){
    if(q.detail<2||width<1.38||span<4.2||need.terrain>0)return;
    auto random=[&](unsigned j){return need.unit(phase+1613+j);};
    unsigned id=architecture::choice(q.seed^need.address,phase)&65535u;
    double height=5.91+.693*random(21)+.631*need.capital;
    double crown=std::min({(width-.346)*.967,span*.262,1.987});
    // A continuous structural soil trough rises out of the cast curb.
    // The branch width is independent of the width available at the feet
    // of people walking on the adjacent loop.
    double bend=std::min(.561,.283+.168*std::max(.0,width-1.6));
    double clear=std::min(1.52,width-.512)-bend-.352;
    double breadth=std::clamp(clear,.303,.604);
    double length=std::min(1.148,span*(.173+.039*random(182)));
    double depth=.166-.5*breadth;
    double lip=.323+.083*random(37);
    auto well=foot.shift({0.,0.,depth});
    out.profile(well,limestone,{0,.018,0},{0,lip-.053,0},length,.493*breadth,.853,.991,.094);
    out.parts.back().origin=float(0x560000u|id);
    out.profile(well,patina,{0,lip-.068,0},{0,lip,0},length,.5*breadth,.959,.992,.048);
    out.profile(well,brick,{0,lip-.027,0},{0,lip+.022,0},.923*length,.414*breadth,.973,.923,.088);
    out.parts.back().origin=float(0x550000u|id);
    double radius=std::min(.338*breadth,.082+.043*random(72));
    // Persist the leader, pipe diameters, and primary forks across
    // all levels. Additional shoots do not change existing wood.
    double crownDepth=std::min(crown,width-.283);
    double crownWidth=std::min(.353*span,1.34*crown);
    double limit=std::min(height,q.height-.183);
    auto tree=yard::arboretum::Tree{out,well.shift({0.,lip,0.}),id,int(q.detail)-1,
            crownWidth,crownDepth,limit-lip,radius,true};
    tree.grow();
    if(q.detail>2){
        // Root-zone perennials follow the soil lens. Every species keeps
        // its true size, analytic fronds and shared direct shadow casting.
        yard::arboretum::Plot bank{out,well,{length*2.,.488,breadth},{unsigned(id*68387u)},.77,0};
        auto rosette=[&](Pt p,int family,double w,double h,double lean){
            // Preserve a physical clear strip all the way up the body.
            // Lean along the walk. The analytic surface still coils in 3D.
            Axes axis=well.shift(p).roll(lean);
            double clearance=std::max(.003,.486*breadth-std::abs(p.z));
            out.oval(axis,moss,{0,.412*h,0},{w,h,std::min(w,2.*clearance)});
            out.parts.back().origin=float(0x600000u|(unsigned(family)<<14)|(bank.rng.next()&16383u));
        };
        unsigned n=std::clamp(unsigned(length*4.591+.656),3u,5u);
        for(unsigned j=0;j<n;j++)for(double sign:{-1.,1.}){
            double fraction=.217+.551*(j+random(43+j)) / n;
            double extent=(1.-fraction*.339)*breadth;
            double width=std::min(.874*extent,1.66*length/n)*(.93+.091*random(137+j));
            double height=width*(1.36+1.193*random(59+j));
            Pt seed{sign*length*fraction,lip-.007,(random(j+52)-.5)*.136*extent};
            unsigned family=unsigned(random(681+j)*3.)%3;
            // Isolate each tuft's sequence so additional foliage in the
            // near level cannot shift the next persistent shoot.
            bank.rng.code=unsigned(id*68387u+j*53201u+(sign>0?717u:411u));
            rosette(seed,family,width,height,sign*(.103+.226*random(j+442)));
            if(q.detail>3){
                double dx=length/n*sign*(.258+.066*random(713+j));
                Pt next=seed+Pt{dx,0.,.017};
                rosette(next,(family+1)%3,width*.869,height*.822,-sign*.135);
                if(j%2==0){
                    Pt stalk=seed+Pt{.376*dx,.411*height,-.014};
                    bank.stem(seed,stalk,.0062);
                    rosette(stalk,3,width*.489,.341*height,-.216*sign);
                }
            }
        }
    }
}
// The kerb is one shared strip. Every wayfinding panel occupies a
// remaining interval, independently of the level of decoration.
struct Kerb {
    std::array<std::pair<double,double>,64> bands{};
    unsigned count=0;
    void reserve(double x,double r){if(count<bands.size())bands[count++]={x-r,x+r};}
    bool place(double& x,double w,double a,double b){
        double r=.5*w+.163;
        double low=x,high=x;
        for(int i=0;i<int(count);i++){
            auto [l,h]=bands[i];
            if(low>l-r&&low<h+r)low=l-r;
            if(high>l-r&&high<h+r)high=h+r;
        }
        auto valid=[&](double v){
            if(v-r<a||v+r>b)return false;
            for(unsigned i=0;i<count;i++){
                auto [l,h]=bands[i];
                if(v>l-r&&v<h+r)return false;
            }
            return true;
        };
        bool left=valid(low),right=valid(high);
        if(!left&&!right)return false;
        x=right&&(!left||high-x<x-low)?high:low;
        return true;
    }
};
inline void standards(Kerb& kerb,Kit& out,const Axes& base,const Parcel& q,double x,double length,
                      double grade,int side,double curb,bool avenue,const Demand& need,unsigned id){
    if(length<3.86||!(boulevard()&2))return;
    bool moon=need.terrain==2;
    auto rand=[&](unsigned j){return (architecture::choice(q.seed^need.address,id+j)>>8)*(1./16777216.);};
    double period=avenue?21.4:17.2;
    if(moon)period*=.87;
    int count=std::clamp(int(length/period+.79),1,32);
    double pitch=length/count;
    // The lane geometry already excludes the complete intersection.
    // Bring alternate end masts towards the two approaches, retaining
    // the same number of luminaires and clearance from the sight line.
    const double phase=.485+side*.119;
    const double lead=side<0?phase:1.-phase;
    const double advance=std::clamp(lead*pitch-1.11,0.,.30*pitch);
    const double shoulder=.28*advance;
    const double extra=count>1?(advance+shoulder)/(count-1):0.;
    const double start=count>1?(side<0?-advance:-shoulder):side*advance;
    double height=(avenue?5.86:4.54)+.756*need.capital+.219*rand(5);
    int body=moon?gunmetal:need.capital>.49?bronze:patina;
    int lamp=moon?warm:rand(144)>.32?warm:cool;
    double bend=avenue?.82:.421;
    for(int i=0;i<count;i++){
        double u=x+pitch*((i+phase)-.5*count)+start+i*extra;
        if(u<x-.5*length+.74||u>x+.5*length-.74)continue;
        auto a=base.shift({u,grade,side*(curb+.166)}).yaw(side>0?pi:0.);
        double h=height;
        kerb.reserve(u,.19);
        int previous=out.identity;
        if((boulevard()&16)&&need.terrain==0){
            // Preserve a sight triangle on both sides of each turn.
            double width=.5*q.depth-curb;
            double offset=.5*(pitch+extra);
            if(i+1<count&&offset>3.){
                if(rand(7361+i)<.77+.216*need.residents){
                    kerb.reserve(u+offset,1.15);
                    avenueTree(out,a.shift({(side>0?-offset:offset),0,0}),q,need,width,offset,id+7061+i*51);
                }
            }else if(count==1&&pitch>8.6){
                // Single pairs leave the centre free. Put a
                // tree on the inward side of each standard.
                double shift=.219*pitch;
                kerb.reserve(u+(side>0?-shift:shift),1.15);
                avenueTree(out,a.shift({shift,0,0}),q,need,width,std::abs(shift)*2,id+6571);
            }
        }
        out.identity=int(1+(architecture::choice(q.seed^need.address,id+i)&32767));
        out.profile(a,body,{0,0,0},{0,h-.469,0},.116,.104,.957,.461,.219);
        // A top-fed arm rests against the top of the opal housing.
        // No part of it crosses the downward luminous aperture.
        auto elbow=Pt{0,h+.075,0};
        out.shaft(a,body,{0,h-.557,0},elbow,.078);
        out.shaft(a,body,elbow,{0,h+.064,bend},.055);
        out.oval(a,moon?iron:bronze,{0,h,bend},{.491,.222,.604});
        out.box(a,lamp,{0,h-.111,bend},{.397,.076,.544});
        out.parts.back().origin=5925360.f;
        if(q.detail>2){
            out.profile(a,iron,{0,.023,0},{0,.885,0},.139,.132,1.,.876,.159);
            out.shaft(a,body,{0,.821,0},{0,.912,0},.137);
            out.shaft(a,lamp,{0,.903,0},{0,.927,0},.136);
            out.oval(a,body,{0,h-.563,0},{.177,.367,.18});
            if(q.detail>3){
                out.oval(a,iron,elbow,{.187,.187,.187});
                out.box(a,iron,{0,1.552,.083},{.142,.268,.071});
                out.box(a,lamp,{0,1.594,.123},{.084,.019,.016});
            }
        }
        out.identity=previous;
    }
}
// An avenue concession has two addresses. The back looks across
// the block and its window needs an actual reveal of its own. The
// collector, climate room and stock yard share the rear service wall.
inline void exchangeHall(Booth& b,const Kiosk& site,const BlockClimate& weather){
    const double w=site.w,d=site.d,h=site.h;
    const bool sea=weather.method==BlockClimate::coast;
    const bool clay=weather.method==BlockClimate::clay;
    const int stone=b.sealed?iron:clay?brick:sea?enameled:limestone;
    const int end=b.sealed?bronze:clay?limestone:sea?patina:heartwood;
    const int trim=b.sealed?iron:bronze;
    const double hand=weather.lee;
    const double hall=w<6.12?w:std::max(3.63,w*(.487+.115*b.unit(411)));
    const double wing=.5*(w-hall);
    const double lip=h+.337;
    const double light=lip+.529+1.238*weather.head;
    b.detached=false;
    b.primary=stone;b.clad=end;
    b.suite(hall,d-.218,h);
    // The thin flush backing stops twenty centimetres inside the rear
    // boundary. All service hardware sits outside it, inside the plot.
    b.fold(stone,{0.,0.,-d+.222,.5*w-.016,.068,.211},
                 {lip-.053,0.,-d+.211,.5*w-.019,.091,.117});
    Booth back=b;
    back.a=b.a.shift({0.,0.,-d}).yaw(pi);
    double width=std::min(hall-.602,7.297);
    double along=(hall-width)*.317*hand;
    double sill=.467+.254*b.unit(355);
    double top=std::min(2.795,h-.477);
    double centre=.5*(sill+top);
    double pane=top-sill;
    back.relief(end,along,centre,-.079,width+.213,pane+.253,.234,.239,.967);
    back.relief(porch,along,centre,-.048,width,pane,.194,clay?.416:.129,.973);
    back.relief(trim,along,sill-.067,-.022,width+.162,.149,.182,.137,.977);
    if(b.level>2){
        back.box(b.lit,{along,top-.041,-.044},{std::min(.497*width,2.185),.036,.054});
        int n=std::max(1,int(width/1.53));
        for(int j=1;j<n;j++)
            back.box(trim,{along+width*(double(j)/n-.5),centre,-.051},{.061,pane-.064,.078});
        double label=std::min(h-.161,top+.34);
        back.relief(b.dark,along,label,-.036,width*.716,.429,.173,.181,.932);
        back.imprint(b.name(),along,label,-.014,width*.687,.317);
        if(b.level>3){
            for(double s:{-1.,1.}){
                double x=s*(.5*hall-.138);
                back.box(end,{x,.5*lip,-.114},{.163,lip-.012,.166});
            }
            back.box(trim,{along,.5*sill,-.121},{width+.039,.066,.148});
        }
    }
    const bool shoulder=wing>.963;
    const double run=shoulder?.781*wing:0.;
    const double x=hand*run*.5;
    const double z=-.5*d;
    const double span=hall+run-.179;
    // A continuous deep transom turns up into the sun-facing room.
    b.fold(end,{h-.23,x,z,.5*span,.376*d,.142},
               {lip,x,z,.5*span+.066,.477*d,.187});
    double roofW=(.442+.209*b.unit(136))*span;
    double axis=x+hand*.414*(span-roofW);
    if(sea){
        // A clerestory set obliquely to the weather side. Upper and
        // lower blades gather runoff under the same folded edge.
        b.fold(galleria,{lip-.05,axis,z,.491*roofW,.365*d,.14},
                        {light,axis-.074*hand,z+.064,.491*roofW,.372*d,.137});
        b.fold(trim,{light-.161,axis-.073*hand,z,.508*roofW,.407*d,.141},
                    {light+.093,axis-.111*hand,z,.514*roofW,.469*d,.17});
        if(b.level>2){
            for(int i=1;i<=2;++i){
                double y=lip+i*(light-lip)/3.;
                b.fold(end,{y-.082,axis-.049*hand,z,.497*roofW,.398*d,.086},
                           {y+.022,axis-.049*hand,z,.509*roofW,.432*d,.073});
            }
        }
    }else if(clay){
        // Thickened vaults over the public sill and a smaller cap over
        // the exhaust. Both return to the same floor below the opening.
        b.neck(stone,{axis,lip-.133,z},{axis+.074*hand,light,z},
               .48*roofW,.46*d,.981,.552,.147);
        b.neck(skylight,{axis+.064*hand,light-.125,z},{axis+.075*hand,light+.324,z},
               .279*roofW,.296*d,.912,.681,.151);
        if(b.level>2)b.neck(trim,{axis+.057*hand,light-.164,z},{axis+.074*hand,light+.048,z},
                  .291*roofW,.311*d,.993,.934,.099);
    }else{
        double y=light+.178;
        b.fold(office,{lip-.045,axis,z,.464*roofW,.382*d,.19},
                      {y,axis-.093*hand,z,.369*roofW,.331*d,.25});
        b.fold(stone,{y-.078,axis-.093*hand,z,.379*roofW,.329*d,.176},
                     {y+.142,axis-.093*hand,z,.411*roofW,.386*d,.152});
        if(!b.sealed)b.cistern(end,axis-.082*hand,y+.33,z,.718*roofW,.793*d,
                                 std::min(1.088,7.39-y),.571,899);
    }
    double wet=span-roofW-.123;
    double garden=x-hand*.5*(span-wet-.048);
    b.cistern(end,garden,lip+.2,z,wet,.918*d,1.42+.54*b.unit(337),.892,771);
    if(!shoulder)return;
    const double arm=wing-.034;
    const double high=.5*hand*(hall+wing);
    double rise=std::min(light+.86,h+1.218+.949*b.unit(516));
    // The return is an occupied, double aspect volume. Each arm has
    // an internal wall on the stock side and a thinner public reveal.
    const double base=.51+.26*b.unit(84);
    b.fold(end,{0.,high,z,.494*arm,.399*d,.231},
               {base,high,z,.5*arm,.424*d,.158});
    if(clay){
        b.neck(stone,{high,base-.186,z},{high,lip+.55,z},
               .499*arm,.422*d,.996,.619,.319);
    }else{
        b.fold(galleria,{base-.078,high,z,.464*arm,.401*d,.219},
                        {lip,high,z,.484*arm,.424*d,.23});
        b.fold(end,{lip-.239,high,z,.492*arm,.456*d,.147},
                   {lip+.121,high,z,.499*arm,.477*d,.192});
    }
    b.relief(porch,high,1.639,-.067,arm-.215,2.064,.249,.23,.932);
    if(b.level>2){
        b.box(trim,{high,.608,-.077},{arm-.103,.101,.091});
        b.box(b.lit,{high,2.687,-.061},{std::min(1.79,arm-.311),.026,.041});
        double door=std::min(1.44,arm-.26);
        back.relief(trim,-high,1.247,-.038,door,2.451,.398,.161,.978);
        back.relief(waterglass,-high,1.307,-.021,door-.138,2.152,.267,.177,.924);
        if(b.level>3)back.box(end,{-high+.307*door,1.063,-.021},{.057,.603,.037});
    }
    // A lower forecourt funnels rain from the half-round outer edge.
    // From the side street the planting and its sill form a low return
    // in front of the side window of the stock room.
    b.fold(stone,{0.,-high,z,.461*arm,.427*d,.282},
                 {base,-high,z,.497*arm,.479*d,.236});
    b.cistern(end,-high,base+.181,z,arm-.077,.878*d,1.179+1.084*b.unit(734),.43,178);
    back.relief(end,high,1.772,-.067,arm-.092,2.427,.267,.247,.945);
    back.relief(b.sealed?vent:waterglass,high,1.795,-.04,arm-.269,2.011,.231,.278,.961);
    if(b.level>2){
        // The tall jamb hides the downpipe. Its upper section folds
        // into the roof gutter instead of ending in an exposed pipe.
        b.fold(end,{base-.021,high+hand*.381*arm,z,.082*arm,.421*d,.121},
                   {lip-.027,high+hand*.277*arm,z,.169*arm,.425*d,.241});
        if(!b.sealed&&rise>lip+.347)
            b.cistern(stone,high,lip+.354,z,arm-.111,.879*d,
                       std::min(1.79,rise-lip+.449),.621,915);
    }
}

inline void verge(Kit& out,const Axes& base,const Parcel& q,double x,double length,
                  double available,double grade,int sign,double curb,bool avenue,const Demand& need){
    if(!(places()&2)||q.detail<2||length<5.4)return;
    const double angle=sign>0?pi:0.;
    const unsigned id=unsigned(std::max(0.,(x+.5*q.width)*5.))+(sign>0?81191:971);
    auto pick=[&](unsigned i){return architecture::choice(q.seed^need.address,id+i);};
    Kerb kerb;
    standards(kerb,out,base,q,x,length,grade,sign,curb,avenue,need,id+3697);
    auto planters=[&](){
        if(q.detail<3||length<8.24||need.terrain!=0||!(boulevard()&16))return;
        // Use the nearest available service strip over the intake. The
        // remaining slots already belong to a street tree, pole or map.
        int n=std::clamp(int(length/21.+.69),1,5);
        for(int i=0;i<n;++i){
            double width=1.61+1.193*need.unit(id+1357+i);
            double u=x+(.5*length-1.11)*((2.*i+1.)/n-1.);
            if(!kerb.place(u,width,x-.5*length+1.27,x+.5*length-1.27))continue;
            kerb.reserve(u,.5*width);
            auto a=base.shift({u,grade,sign*(curb+.16)}).yaw(angle);
            double h=.323+.131*need.unit(id+714+i);
            out.loft(a,bronze,{-.145,0.,.5*(h+.136),.5*width,.5*(h-.136),.172},
                              {.145,0.,.5*(h+.136),.5*width,.5*(h-.136),.172});
            out.box(a,patina,{0,h-.021,0},{width-.019,.053,.308});
            out.box(a,basalt,{0,h+.004,0},{width-.119,.029,.264});
            if(q.detail>3){
                for(int j:{-1,1})out.box(a,iron,{j*(.5*width-.19),.5*(h+.126),0},
                                                     {.034,h-.126,.31});
                out.box(a,bronze,{0,.17,-.146},{.519,.053,.019});
                out.box(a,warm,{0,.168,-.157},{.286,.016,.005});
            }
            yard::arboretum::plant(out,a.shift({0,h+.0185,0}),{width-.16,.493,.306},
                                  pick(7549+i),q.detail-2,.78,need.exposed,0.);
        }
    };
    if(!avenue){
        const int n=std::clamp(int(length*(.69+need.activity())/33.+.78),1,7);
        // Set the marker back within the curb. Its furthest face is 174 mm
        // from the road edge, leaving 146 mm on the pedestrian side.
        for(int j=0;j<n;++j){
            double u=x+length*((j+.326+.321*((pick(35+j)>>8)/16777216.))/n-.5);
            if(!kerb.place(u,1.417,x+length*(double(j)/n-.5),x+length*((j+1.)/n-.5)))continue;
            kerb.reserve(u,.7085);
            auto face=base.shift({u,grade,sign*(curb+.031)}).yaw(angle);
            Booth card(out,face,q,id+j,station,need);
            card.blade(.61+.803*card.unit(8),1.48+card.unit(16)*1.04,need.terrain==2?concourse:promenade);
        }
        planters();
        return;
    }
    planters();
    double previous=x-.5*length+1.07,space=0.,center=0.;
    auto gap=[&](double right){
        if(right-previous>space){space=right-previous;center=.5*(right+previous);}
    };
    avenueLots(base,q,x,length,available,grade,sign,curb,need,[&](const Kiosk& site){
        gap(site.x-.5*site.w-.561);
        previous=site.x+.5*site.w+.561;
        Booth b(out,site.frame,q,site.key,site.use,need);
        if(site.mode==Kiosk::open)exchangeHall(b,site,BlockClimate(site.frame,q,need));
        else if(site.mode==Kiosk::repairBay)b.cabinet(site.w,site.d,site.h,site.plants);
        else b.bench(site.w,site.d,site.plants);
    });
    gap(x+.5*length-1.07);
    // On wide streets use only the largest leftover kiosk bay. Both
    // the pedestrian lane and the perimeter of each stall stay clear.
    if(q.detail>=3&&space>3.22&&available>3.73&&need.terrain==0&&
       need.unit(id+319)<.35+.76*need.activity()){
        auto stand=base.shift({center,grade,sign*(curb+available-.694)}).yaw(angle);
        kerbside::dock(out,stand,pick(9857),q.detail);
    }
}
// A pressure booth on an elevated crossing occupies a flared service
// cassette outside the running deck. Every tenant has a continuous floor
// from the public walk, including the underside of the gallery.
// The same apertures cut all three parapet courses at all distances.
#include "habitat-lock.hpp"
#include "habitat-terminus.hpp"
#include "habitat-turnstile.hpp"
struct Stops {
    struct Aperture {double a,b;};
    std::array<Aperture,6> openings;
    unsigned count=0;
    void add(double x,double width){
        if(count>=openings.size())return;
        unsigned n=count++;
        while(n&&openings[n-1].a>x){
            openings[n]=openings[n-1];--n;
        }
        openings[n]={x-.5*width,x+.5*width};
    }
    template<class Section>
    void between(double start,double end,Section section)const{
        for(unsigned j=0;j<count&&start<end;++j){
            const auto& q=openings[j];
            if(q.a>start+.001) section(start,std::min(q.a,end));
            start=std::max(start,q.b);
        }
        if(end>start+.001)section(start,end);
    }
    bool open(double x,double radius=0.)const{
        for(unsigned j=0;j<count;++j)
            if(x+radius>openings[j].a&&x-radius<openings[j].b)return true;
        return false;
    }
};
inline Stops bridge(Kit& out,const Axes& bed,const Parcel& q,double halfLength,
                   double halfWidth,int side,bool rail,const Demand& need,unsigned publicWays=0){
    Stops stops;
    if(!rail&&publicWays){
        for(int s:{-1,1})if(publicWays&(s<0?1u:2u))
            stops.add(s*(halfLength-QuayBank::west),QuayBank::clear);
    }
    if(!(places()&4)||halfLength<11.9)return stops;
    double lead=std::min(.228*halfLength,halfWidth*(rail?1.88:1.41));
    double span=halfLength-lead;
    const unsigned index=side>0?3425u:7746u;
    // The heavy interchange equipment bears over the two landing
    // reactions. The rolling joint at midspan remains clear. Use the
    // actual deck gauge and transfer demand to size both aprons.
    const double gap=std::min(span*.47,halfWidth*(rail?1.74:1.34));
    const double usable=span-gap;
    if(usable<5.4)return stops;
    const unsigned hand=(architecture::choice(need.address,index+719)&1u);
    int n=std::clamp(int(usable*(.47+need.activity())/(rail?21.:17.)+.711),1,4);
    for(int j=0;j<n;j++){
        unsigned seed=index+j;
        double t=(architecture::choice(q.seed,seed)>>8)/16777216.;
        int way=(j+hand)&1;
        double slot=usable/((n+1-(j&1))/2);
        double x=(way?-1.:1.)*(gap+slot*(j/2+.319+.362*t));
        // A 0.16 m service lip runs through the outside parapet.
        // Narrower than the existing traffic exclusion at any grade.
        double outer=halfWidth+.064;
        auto a=bed.shift({x,.072,side*outer}).yaw(side>0?pi:0.);
        unsigned variant=architecture::choice(q.seed^need.address,seed+231)%7;
        unsigned duty=rail?station:need.shift>.48?repair:dispatch;
        Booth unit(out,a,q,seed,duty,need);
        double w=std::min(slot*.612,3.86+4.138*unit.unit(72));
        double d=std::min(6.652-outer,.49*q.depth-outer);
        double h=2.251+1.93*unit.unit(70);
        if(w<=2.4||d<.72)continue;
        if(!rail&&publicWays){
            double reach=QuayBank::edge+.17+.5*w;
            if(((publicWays&1)&&x-reach < -halfLength)||
               ((publicWays&2)&&x+reach > halfLength))continue;
        }
        const bool kiosk=variant<2&&h>2.91&&w>3.44&&d>.89;
        const bool repairWindow=!kiosk&&variant<5;
        const double faceWidth=kiosk?.95*w:repairWindow?.71*w:.491*w;
        const double door=std::clamp(faceWidth-.067,1.08,w-.18);
        const double span=d+.618;
        // The socket webs meet the load deck 0.48 m inside the rail
        // and terminate in a rolled lip below the weather side.
        const double heel=.58+.24*unit.unit(218);
        Axes shelf{a.base,a.x,a.z,a.y};
        out.loft(shelf,unit.dark,{-.68*heel-.216,0.,-.017,.363*w,.411,.283},
                               {-.023,0.,.379-.5*span,.49*w,.5*span,.193});
        unit.tag();
        unit.box(unit.clad,{0,-.037,.321-.5*span},{w,.074,span});
        stops.add(x,door);
        if(kiosk)unit.suite(w,d,h);
        else if(repairWindow)unit.cabinet(w,d,h,variant==3&&need.terrain==0);
        else unit.blade(w*.68,.847*h,rail?transit:service);
        if(q.detail<2)continue;
        // Rounded returns close the shoulder cut and take side strikes.
        for(int edge:{-1,1}){
            double jamb=edge*(.5*door+.088);
            double stop=repairWindow?std::min(.911,.317*h):.911;
            unit.neck(unit.primary,{jamb,-.21,.179},{jamb,stop,.067},.147,.282,.96,.668,.143);
        }
        if(q.detail<3)continue;
        double guideH=rail?.91:1.04;
        unit.box(unit.lit,{0,-.197,-d-.009},{.788*w,.044,.097});
        unit.box(unit.primary,{0,-.377,-d+.045},{.714*w,.322,.24});
        unit.box(iron,{0,-.005,.269},{door,.017,.127});
        for(int edge:{-1,1}){
            double jamb=edge*(door*.5+.061);
            unit.oval(edge<0?unit.lit:bronze,{jamb,.887,.111},{.133,.118,.218});
            if(q.detail<4)continue;
            unit.box(unit.dark,{jamb,.347,.461},{.089,.487,.094});
            unit.box(unit.lit,{jamb,guideH*.4,.508},{.051,.193,.041});
        }
    }
    return stops;
}
// At each end of a bridge the two quay faces are lift entrances.
// The bearing below the track transfers load to the span side of
// the shaft, leaving a recessed lobby on the town side. The narrow
// outer lift casings pass the haunch without entering the platforms.
inline void liftHouse(Kit& out,const Axes& pier,const Parcel& q,const Demand& use,
                      int end,bool rail,double half,double feet,double height,bool lobby=false,double climb=0.){
    const Axes bank{pier.at({0.,feet+.95,0.}),pier.x*end,pier.y,pier.z*end};
    if(lobby){
        quayHouse(out,bank,q,use,end,rail,half,height-feet-.95,climb);
        return;
    }
    const BlockClimate climate(bank,q,use);
    const bool sea=climate.method==BlockClimate::coast;
    const bool clay=climate.method==BlockClimate::clay;
    const double rise=height-feet-.95;
    const double top=rise+3.38+1.16*climate.head;
    Booth foot(out,bank,q,5137+(end>0),station,use);
    foot.sealed=q.world!=0;
    int body=clay?(q.world?rust:brick):sea?(q.world?iron:patina):limestone;
    int trim=clay?bronze:sea?enameled:q.world?bronze:heartwood;
    int weather=q.world?gunmetal:bronze;
    // The widened upper seat touches the underside of the deck on
    // both grades. Stop the outer wall short of the rolled rails.
    foot.fold(body,{-.949,-.18,0,4.73,half-.526,.32},
                   {rise-1.42,-.57,0,4.931,half-.412,.191});
    foot.fold(foot.dark,{rise-1.61,-.54,0,4.984,half-.419,.15},
                        {rise-.561,-.974,0,5.679,half-.426,.131});
    if(foot.level)foot.fold(foot.dark,{-.934,-.137,0,4.894,half-.412,.286},
                                      {.291,-.213,0,4.739,half-.437,.271});
    for(int side:{-1,1}){
        Booth b=foot;
        b.a=bank.shift({0.,0.,side*half}).yaw(side>0?0.:pi);
        double s=side,x=1.555*s,source=-2.83*s;
        double rim=.571+.087*climate.sun;
        double high=rise+2.797+.334*climate.head;
        // A stack of occupied landings above the deep set lift doors.
        // Cut the glazing back behind the mouth of the moving shaft.
        b.fold(b.dark,{-.218,x,-.046,2.288,.314,.087},
                      {high,x,.003,2.169,.336,.153});
        b.fold(galleria,{2.806,x,.171,2.016,.226,.122},
                        {high,x-.192*s,.18,2.09,.196,.146});
        b.fold(foot.dark,{-.394,x,.019,2.314,.56,.091},
                         {.027,x,.019,2.353,.56,.084});
        b.box(iron,{x,1.376,.267},{2.827,2.786,.223});
        // The diverging cheek carries an occupied outlook facing the
        // next pier. Its planted parapet follows the bearing beneath.
        double shift=(sea?-.486:clay?.432:.178)*s;
        double sill=clay?.769:.527;
        double lip=sea?3.261:clay?3.893:3.214;
        b.fold(body,{-.793,source,-.04,1.763,.589,.291},
                    {sill,source,.021,1.973,.564,.237});
        b.fold(lounge,{sill-.09,source,-.048,1.82,.398,.238},
                      {lip,source+.36*shift,-.013,1.946,.497,.267});
        b.fold(body,{lip-.246,source+.33*shift,-.067,1.984,.516,.23},
                    {lip+.221,source+.42*shift,.091,2.093,.486,.201});
        if(sea){
            // Weathered plates flare into a hood over the wait hall.
            // Water runs into the broad collector between the two levels.
            b.fold(vertical,{lip+.08,source+.42*shift,-.062,1.928,.471,.23},
                            {rise-.687,source+shift,.023,2.22,.463,.189});
            b.fold(trim,{rise-.936,source+shift,.041,2.291,.503,.163},
                        {rise-.374,source+shift,.096,2.53,.552,.207});
            b.fold(body,{-.693,x+1.968*s,.041,.752,.502,.293},
                        {3.418,x+2.306*s,.078,.648,.536,.264});
            b.fold(office,{3.307,x+2.31*s,.038,.578,.453,.199},
                          {rise-.264,x+2.441*s,.071,.693,.467,.244});
            b.fold(body,{rise-.371,x+2.458*s,.081,.732,.486,.217},
                        {high+.128,x+2.613*s,.078,.623,.536,.372});
            b.fold(body,{high-.209,x+.121*s,.039,2.686,.444,.222},
                        {top,x+.559*s,.063,2.429,.543,.268});
            if(b.level>1){
                if(!b.sealed)b.cistern(patina,x+2.264*s,3.713,.232,2.218,.786,
                                        std::min(2.33,rise-3.998),1.179,191);
                b.cistern(body,source+.392*shift,lip+.507,.214,3.988,.829,1.194,.749,284);
                for(int k=0;k<4;k++){
                    double cut=(k+1)/5.;
                    double y=lip+.287+cut*(rise-lip-1.23);
                    b.fold(trim,{y-.107,source+(.41+.59*cut)*shift,.387,1.913+.276*cut,.09,.13},
                                {y+.021,source+(.41+.59*cut)*shift,.48,2.033+.265*cut,.118,.24});
                }
            }
        }else if(clay){
            // Two rounded pressure shells join below the high light.
            // The dark membrane follows their changing radius.
            b.neck(body,{x+1.981*s,-.79,.018},{x+1.712*s,top+.439,.089},
                        1.347,.557,.849,.447,.321);
            b.neck(body,{source+.166*shift,lip-.212,.067},{-1.83*s,rise-.339,.083},
                        2.26,.509,.984,.587,.261);
            b.fold(trim,{high-.084,x,.004,2.45,.405,.253},
                        {high+.224,x,.012,2.267,.571,.213});
            b.neck(body,{x,high+.169,.014},{x+.47*s,top+.374,.018},
                        2.145,.552,.993,.416,.129);
            if(b.level>1){
                b.relief(lounge,source+.328*s,lip+1.032,rim-.039,2.336,1.467,.38,.561,.891);
                for(int k=0;k<5;k++){
                    double u=k*.307-.614;
                    b.neck(trim,{x+s*(1.998+u),.299,.447},{x+s*(1.777+.514*u),high+.157,.441},
                           .089,.159,.916,.542,.213);
                }
            }
        }else{
            // The wet hall is stepped toward the quay. A tall bright
            // stair window and its return meet at a rainwater chute.
            b.fold(body,{-.74,4.26*s,.043,.663,.511,.237},
                        {top+.606,3.967*s,.068,.451,.52,.287});
            b.fold(trim,{lip+.04,source,-.022,1.878,.42,.174},
                        {rise-.323,source+.241*s,-.067,1.672,.386,.283});
            b.fold(body,{high-.174,x,.069,2.407,.427,.186},
                        {top,x+.399*s,.097,2.514,.527,.207});
            if(b.level){
                b.cistern(body,source+.193*s,lip+.511,.167,3.837,.975,2.647,1.279,341);
                b.cistern(body,x+.543*s,top+.297,.077,4.339,1.012,1.631,1.016,792);
            }
        }
        if(!b.level)continue;
        // One stack of frames serves both the quay and upper vestibule.
        b.fold(trim,{-.126,x-1.99*s,.151,.438,.413,.18},
                    {high+.02,x-2.282*s,.114,.302,.467,.241});
        b.relief(trim,x,2.871,rim,3.641,.568,.512,.163,.963);
        b.relief(gunmetal,x,2.887,rim+.021,2.72,.429,.113,.191,.966);
        b.imprint(lift,x,2.887,rim+.044,2.514,.332);
        b.fold(body,{rise-.332,x,.15,2.306,.367,.117},
                    {rise+.142,x+.073*s,.202,2.464,.394,.153});
        if(b.level<2)continue;
        b.relief(gunmetal,x+.231*s,rise+.617,rim-.076,3.986,.878,.369,.143,.953);
        unsigned way=rail?(q.world?oreRail:harborTrain):transit;
        b.imprint(way,x+.231*s,rise+.617,rim-.055,3.746,.591);
        b.box(warm,{x,2.572,.493},{1.837,.037,.086});
        for(double leaf:{-1.,1.}){
            double j=x+.602*leaf;
            b.box(weather,{j,1.269,.379},{1.194,2.508,.081});
            b.relief(gunmetal,j,1.462,.435,.968,1.283,.078,.229,.971);
            b.relief(office,j,1.469,.446,.866,1.171,.073,.19,.959);
            b.box(iron,{x+leaf*1.301,1.276,.453},{.133,2.546,.183});
            b.box(trim,{x+leaf*1.534,.5*rise+1.283,.441},{.123,rise-3.116,.166});
            if(b.level<3)continue;
            b.box(trim,{j,.806,.448},{1.15,.079,.053});
            b.box(iron,{j,1.137,.448},{.858,.058,.027});
            b.box(b.dark,{j,.203,.429},{1.139,.206,.078});
            b.box(weather,{source+leaf*1.712,.5*(lip+sill),.409},{.082,lip-sill-.168,.132});
            // The upper muntins finish clear of the wayfinding panel.
            double start=rise+1.163,head=high-.053;
            b.box(weather,{x+leaf*.809,.5*(head+start),.422},{.053,head-start,.177});
        }
        if(b.level<3)continue;
        b.relief(gunmetal,x-1.984*s,1.262,rim-.024,.419,.724,.201,.129,.892);
        b.oval(b.lit,{x-1.984*s,1.227,rim-.017},{.094,.094,.038});
        b.relief(weather,x,high-.072,rim,4.016,.167,.336,.147,.968);
        b.box(b.lit,{x,high-.19,rim-.11},{1.723,.047,.114});
        b.box(weather,{source,.5*(lip+sill),.435},{.071,lip-sill-.128,.127});
        if(b.level<4)continue;
        b.box(weather,{x,4.074,.44},{3.421,.106,.166});
        b.box(gunmetal,{x,3.227,.468},{2.362,.053,.27});
        for(int i=0;i<3;i++){
            double spot=x-1.984*s+(i-1)*.067;
            b.box(i==0?saffron:bronze,{spot,1.439,rim-.029},{.048,.066,.029});
        }
        b.box(weather,{source,lip-.344,.497},{3.41,.054,.149});
    }
}

} // namespace peri::metropolis::tenancy
#include "habitat-marketfloors.hpp"
