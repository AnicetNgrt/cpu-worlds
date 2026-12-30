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
    // The local function selects the sign. A wet market and a pressure
    // service hall have no reason to carry the same product names.
    unsigned name()const{
        double k=unit(81);
        if(sealed){
            // Only pressure-rated equipment is reachable from outside.
            if(use==cafe)return k<.6?pump:service;
            if(use==marketHall)return stores;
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
        return k<density?lift:transit;
    }
    // The gallery sweeps from the rear shutter to the public mouth.
    // A solid plinth bears the curved vessel along its lower chord.
    void ovalFace(int m,double x,double y,double z,double w,double h,double thickness,double shrink){
        Axes aperture{a.base,a.x,a.z,a.y};
        kit.profile(aperture,m,{x,z-thickness,y},{x,z,y},w*.5,h*.5,1.,shrink,.019);
        tag();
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
    // A narrow strip alongside the kerb stores the stop schedule,
    // wave-height marker and low rescue beacon. No overhang.
    void blade(double width,double height,unsigned purpose){
        if(level<2||width<.32||height<1.04)return;
        double w=width,h=height;
        relief(primary,0,.5*h,-.051,w,h,.202,.391,.832);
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
    double height=(avenue?5.86:4.54)+.756*need.capital+.219*rand(5);
    int body=moon?gunmetal:need.capital>.49?bronze:patina;
    int lamp=moon?warm:rand(144)>.32?warm:cool;
    double bend=avenue?.82:.421;
    for(int i=0;i<count;i++){
        double u=x+pitch*((i+.485+side*.119)-.5*count);
        if(u<x-.5*length+.74||u>x+.5*length-.74)continue;
        auto a=base.shift({u,grade,side*(curb+.166)}).yaw(side>0?pi:0.);
        double h=height;
        kerb.reserve(u,.19);
        int previous=out.identity;
        if((boulevard()&16)&&need.terrain==0){
            // Preserve a sight triangle on both sides of each turn.
            double width=.5*q.depth-curb;
            double offset=.5*pitch;
            if(i+1<count&&offset>3.){
                if(rand(7361+i)<.77+.216*need.residents){
                    kerb.reserve(u+offset,1.15);
                    avenueTree(out,a.shift({(side>0?-offset:offset),0,0}),q,need,width,offset,id+7061+i*51);
                }
            }else if(count==1&&pitch>8.6){
                double shift=(side>0?.219:-.219)*pitch;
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
// An avenue concession uses its whole service strip. The counter
// occupies the centre, with a glazed growing room over the store and
// a lower planted return facing the next door. A narrow street keeps
// the garden but gives up the growing room first.
inline void exchangeHall(Booth& b,const Kiosk& site){
    const double w=site.w,d=site.d;
    double h=site.h;
    int stone=b.sealed?iron:b.unit(142)>.61?brick:limestone;
    int end=b.sealed?bronze:b.unit(245)<.54?heartwood:brick;
    int sill=b.sealed?gunmetal:bronze;
    double hall=w<6.12?w:std::max(3.63,w*(.487+.115*b.unit(411)));
    double wing=.5*(w-hall);
    int hand=(b.draw(337)&1)?1:-1;
    b.detached=false;
    b.primary=stone;
    b.clad=end;
    b.suite(hall,d,h);
    // The full-thickness backing sweeps through the shop and feeds
    // both shoulders. Its public side also has door and window reveals.
    double rise=std::min(h+.536,4.49);
    b.relief(stone,0,.5*rise,-d+.156,w-.024,rise,.154,.073,.973);
    Booth back=b;
    back.a=b.a.shift({0.,0.,-d+.037}).yaw(pi);
    double length=std::min(hall-.578,5.173);
    back.relief(galleria,0,1.644,.027,length,2.218,.172,.181,.944);
    if(b.level>2){
        back.box(sill,{0,.469,-.022},{length,.146,.114});
        back.box(b.lit,{0,2.734,-.012},{.437*length,.028,.049});
    }
    // A continuous deep transom grows out of the occupied rear wall.
    // The section turns up at the more exposed end of the concession.
    double lip=h+.483;
    b.relief(end,0,.5*(lip+h)-.067,-.212,hall-.191,.638,d-.271,.243,.938);
    if(wing>.963){
        double x=.5*hand*(hall+wing);
        double high=std::min(5.83,h+.923+.89*b.unit(411));
        double span=wing-.031;
        b.relief(end,x,.5*lip,-.126,span,lip,d-.167,.322,.928);
        b.relief(porch,x,1.575,-.078,span-.319,2.329,.287,.29,.957);
        b.relief(sill,x,lip-.126,-.094,span+.039,.312,d-.151,.241,.966);
        if(!b.sealed&&(b.use==cafe||b.use==marketHall)){
            // A continuous herb bed picks up the service wall of a
            // food concession. It rises above the rainwater lip.
            b.relief(stone,x,lip+.071,-.127,span,.398,d-.189,.226,.919);
            b.box(basalt,{x,lip+.261,-.529*d},{span-.162,.061,.722*d});
            if(b.level>2)yard::arboretum::plant(b.kit,
                b.a.shift({x,lip+.292,-.514*d}),{span-.199,1.819,.89*d},
                b.draw(915),int(b.level)-3,.891,.61,.794);
        }else if(b.use==station||b.use==repair||b.use==dispatch){
            // The clerestory continues over the handling bench.
            double lean=x-.294*hand*span;
            b.relief(galleria,lean,.5*(lip+high),-.267,
                     1.536*span,high-lip+.124,d-.367,.173,.917);
            b.relief(sill,lean,high,-.204,1.579*span,.194,d-.284,.241,.947);
        }else{
            double rad=.439*d;
            b.neck(galleria,{x,lip-.211,-.511*d},{x,high,-.511*d},
                   .494*wing,rad,.993,.721,.184);
            b.kit.parts.back().skin|=1<<22;
            b.neck(sill,{x,high-.108,-.511*d},{x,high+.099,-.511*d},
                   .475*wing,rad*.85,.914,.814,.173);
        }
        // The opposite return is a lower wall behind a planted court.
        double base=.551+.42*b.unit(84);
        b.relief(stone,-x,.5*base,-.057,span,base,d-.114,.379,.891);
        b.relief(sill,-x,base-.046,-.091,span,.149,d-.173,.192,.968);
        if(b.sealed)back.relief(vent,0,lip-.259,.027,length,.367,.262,.154,.983);
        else if(b.level>=3){
            auto soil=b.a.shift({-x,base+.029,-.534*d});
            yard::arboretum::plant(b.kit,soil,{span-.137,1.32+.872*b.unit(734),.687*d},
                                   b.draw(178),int(b.level)-2,.831,.629);
        }
        if(b.level<3)return;
        // Continuous glazed tile beneath the retail window. A service
        // door opening onto the back lane does not enter the footway.
        b.box(sill,{x,.384,-.083},{span-.196,.119,.122});
        b.box(b.lit,{x,2.734,-.073},{span-.417,.024,.044});
        double door=std::min(1.47,span-.278);
        back.relief(iron,-x,1.246,.023,door,2.48,.24,.247,.98);
        back.relief(porch,-x,1.273,.031,door-.145,2.233,.212,.188,.923);
        if(b.level>3)back.box(sill,{-x+.27*door,1.069,.018},{.048,.66,.041});
    }
    if(!b.sealed&&b.level>=3){
        double wide=std::min(hall-.361,5.318);
        double z=-.471*d;
        b.box(sill,{0,lip-.013,z},{wide,.237,.621*d});
        b.box(basalt,{0,lip+.103,z},{wide-.17,.048,.563*d});
        // Rainwater reaches the planted strip through each side cheek.
        yard::arboretum::plant(b.kit,b.a.shift({0,lip+.127,z}),
            {wide-.219,1.218+.52*b.unit(337),.871*d},b.draw(771),int(b.level)-3,
            .737,.896,.789);
        if(b.level>3)for(int s:{-1,1}){
            b.box(bronze,{s*(.5*wide-.037),lip-.074,z},{.058,.237,.578*d});
        }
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
        // All pieces remain within the original 320 mm curb.
        for(int j=0;j<n;++j){
            double u=x+length*((j+.326+.321*((pick(35+j)>>8)/16777216.))/n-.5);
            if(!kerb.place(u,1.417,x+length*(double(j)/n-.5),x+length*((j+1.)/n-.5)))continue;
            kerb.reserve(u,.7085);
            auto face=base.shift({u,grade,sign*(curb+.031)}).yaw(angle);
            Booth card(out,face,q,id+j,station,need);
            card.blade(.61+.803*card.unit(8),1.48+card.unit(16)*1.04,need.terrain==2?service:harborTrain);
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
        if(site.mode==Kiosk::open)exchangeHall(b,site);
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
struct Stops {
    struct Aperture {double a,b;};
    std::array<Aperture,4> openings;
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
                   double halfWidth,int side,bool rail,const Demand& need){
    Stops stops;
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
            unit.neck(unit.primary,{jamb,-.21,.179},{jamb,.911,.067},.147,.282,.96,.668,.143);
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
} // namespace peri::metropolis::tenancy
#include "habitat-marketfloors.hpp"
