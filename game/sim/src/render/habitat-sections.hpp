#pragma once
// The same parcel is built at its page origin, in city coordinates for
// sunlight, and at several resolutions. Decisions belong to a dwelling,
// floor, or district. No decision depends on camera, page, or draw order.
namespace peri::metropolis::architecture {
struct BlockPlan {
    using C=Builder::Course;
    Builder& b;
    const tenancy::Demand& use;
    const tenancy::Plinth grade;
    double X,Z,H,base,span,step,back,street,hand,wet,fold;
    int shell,clay,trim,shade,pane,night;
    bool sealed;

    double u(unsigned i)const{return b.value(27800+i);}
    double vary(unsigned i)const{return 2.*u(i)-1.;}
    double district(unsigned i)const{return use.accent(631+i);}
    static double blend(double a,double c,double t){return a+(c-a)*t;}
    explicit BlockPlan(Builder& B):b(B),use(B.demand),grade(tenancy::plinthBounds(B.lot,use)),X(B.X),Z(B.Z),H(B.H) {
        base=grade.base;
        span=H-base;
        step=span/std::max(1.,std::round(span/b.storey));
        back=grade.back;
        street=grade.street;
        sealed=use.terrain>0;
        // The tall end follows a shared ridge on joined plots. Detached
        // houses inherit the lee side of their district's prevailing wind.
        double west=b.lot.west,east=b.lot.east;
        double lee=.52*district(19)+.25*u(191)+.23*(.5+.5*std::sin(b.lot.yaw));
        hand=west!=east?(east>west?1.:-1.):lee>.5?1.:-1.;
        wet=std::clamp(.19+.34*use.residents+.19*use.service+.27*district(21)+
                       .17*use.capital+.11*u(24)-.18*use.exposed,.08,.99);
        fold=.37*district(22)+.38*u(17)+.25*use.exposed;
        // A shared quarry and glaze, with district-scale colour gradients.
        const double bed=.68*district(3)+.19*u(42)+.13*use.shift;
        const double mineral=.63*district(9)+.22*use.capital+.15*u(12);
        shell=bed<.22?basalt:bed<.45?brick:bed<.82?limestone:enameled;
        clay=mineral<.27?patina:mineral<.51?brick:mineral<.75?enameled:tiles;
        if(use.terrain==2){shell=bed<.56?basalt:tiles;clay=mineral<.51?bronze:enameled;}
        if(use.terrain==3){shell=bed<.39?brick:limestone;clay=mineral<.39?rust:tiles;}
        if(use.terrain==4){shell=bed<.47?gunmetal:enameled;clay=mineral<.65?patina:tiles;}
        if(clay==shell)clay=mineral<.51?tiles:patina;
        trim=mineral<.39?patina:mineral<.81?bronze:iron;
        shade=bed<.5?obsidian:gunmetal;
        pane=use.residents>.39?residence:use.shift>.49?vertical:
             use.service>.59?meeting:use.exchange>.64?galleria:b.skin.pane;
        night=use.residents>.38||district(16)<.61?warm:cool;
    }
    // X and Z in lot radii, interval endpoints and all fittings in metres.
    C lot(double x,double z,double y,double w,double d)const{return {x*X,z*Z,y,w*X,d*Z};}
    double floor(double t)const{
        const int n=std::max(1,int(std::round(span/step)));
        if(n<7||t<=0||t>=1)return base+span*t;
        return base+step*std::clamp(std::round(n*t),1.,double(n-1));
    }
    static C mix(C a,C c,double t){
        return {blend(a.x,c.x,t),blend(a.z,c.z,t),blend(a.y,c.y,t),
                blend(a.rx,c.rx,t),blend(a.rz,c.rz,t)};
    }
    static C at(C a,double y){a.y=y;return a;}
    // Fit once. Every attached element uses the realised envelope, even
    // when an oblique course approaches the boundary of its city page.
    void fit(C& a,C& c)const{
        double w=X-std::max(std::abs(a.x),std::abs(c.x));
        double d=Z-std::max(std::abs(a.z),std::abs(c.z));
        a.rx=std::min(a.rx,w);c.rx=std::min(c.rx,w);
        a.rz=std::min(a.rz,d);c.rz=std::min(c.rz,d);
    }
    void cut(int material,C a,C c,double bevel=.17){
        b.cut(material,a,c,bevel);
    }
    void bulb(int material,C a,C c,double foot,double brow,double bend){
        b.arc(material,a.x,a.z,a.y,c.x,c.z,c.y,a.rx,a.rz,foot,brow,bend);
    }
    void box(int material,double x,double z,double y,double w,double d,double top){
        double x0=std::max(-X,x-w),x1=std::min(X,x+w);
        double z0=std::max(-Z,z-d),z1=std::min(Z,z+d);
        y=std::max(0.,y);top=std::min(top,H);
        if(std::min({x1-x0,z1-z0,top-y})<.004)return;
        b.out.box(b.a,material,{.5*(x0+x1),.5*(y+top),.5*(z0+z1)},
                              {x1-x0,top-y,z1-z0});
        b.tagged(.5*(y+top));
    }
    // A lamp is recessed in the underside of a sill. Its 96 mm face is
    // the source seen by the area light integrator, including at a tilt
    // in plan. The active side of these two identities is local -Y.
    void downlight(double x,double z,double y,double halfWidth){
        halfWidth=std::min({halfWidth,3.98,X-std::abs(x)});
        if(halfWidth<.44||std::abs(z)>Z-.049||y<.021||y>H-.014)return;
        b.out.box(b.a,night,{x,y-.004,z},{2.*halfWidth,.032,.096});
        b.out.parts.back().origin=night==warm?5925363.f:5925362.f;
    }
    void garden(double x,double z,double y,double w,double d,double air,
                unsigned key,double trail=0.);
    void veranda(C a,C c,double side,unsigned key);
    // A front-facing recess inside a splayed opening. The terminal bays
    // enclose shear walls. Between them are operable privacy screens,
    // with relief bounded in metres even on a kilometre-tall building.
    void reveal(C a,C c,double side,unsigned key){
        if(b.level<2||c.y-a.y<1.6||std::min(a.rx,c.rx)<.54)return;
        const double pitch=use.shift>.45?6.86:use.residents>.31?3.26:4.71;
        const int n=std::clamp(int(1.38*std::max(a.rx,c.rx)/pitch+.54),2,11);
        const double reach=std::min({.76,.17*std::min(a.rz,c.rz),.18*std::min(a.rx,c.rx)});
        const double seam=.087+.13*fold;
        const double sense=u(key)<.21?-1.:1.;
        for(int i=0;i<=n;++i){
            bool end=i==0||i==n;
            double f=side*(-.719+1.05*i/n);
            double half=std::min({end?.31:.137,.39*reach,.26*std::min(a.rx,c.rx)/n});
            double d=reach*(end?1.:.371+.491*u(key+i+1));
            auto lip=[&](C p){
                return C{p.x+p.rx*f,p.z+sense*(p.rz-.02),p.y,half,d};
            };
            auto l=lip(a),r=lip(c);
            if(l.x==r.x&&l.z==r.z)box(end?clay:trim,l.x,l.z,l.y,half,d,r.y);
            else cut(end?clay:trim,l,r,.16);
            if(b.level>=3&&(end||u(key+31+i)<.228)){
                l.z+=sense*d;r.z+=sense*d;
                l.rz=r.rz=.039;l.rx=r.rx=.674*half;
                cut(end?trim:shade,l,r,.09);
            }
        }
        if(c.y-a.y<step*1.6)return;
        // The glazing shader derives its pitch from the occupied span.
        // Set the outside weather bars on the same integral floors.
        int floors=std::max(1,int(std::round((c.y-a.y)/b.storey)));
        int skip=std::max(2,(floors+9)/10);
        for(int i=1;i<floors;i++){
            int phase=(i+int(key%unsigned(skip)))%skip;
            if(phase&&(b.level<3||floors>23))continue;
            auto p=mix(a,c,double(i)/floors);
            double z=p.z+sense*(p.rz-.017);
            double w=.578*p.rx,x=p.x-.19*side*p.rx;
            double lip=reach*(phase?.272:.681);
            box(phase?shade:clay,x,z,p.y-seam,w,lip,p.y+.019);
            if(b.level>=4&&!phase&&lip>.209&&u(key+124+i)<.47)
                downlight(x,z+sense*(lip-.059),p.y-seam,w*.718);
        }
    }
    // A tall service core can be the public face of a side street.
    // The usual circulation windows begin farther up the wing. Fit
    // habitable cross-lit rooms in the first few storeys, with sun
    // gardens on the two lower sills. Every projection is measured
    // from the actual tapered core, including its lateral shear.
    void sideCourt(C a,C c,double side,unsigned key){
        if(!b.level||a.y>base+.13||c.y-a.y<12.6||a.rz<4.2||a.rx<1.918)return;
        if(b.lot.join&(side<0?1:2))return;
        double height=std::min(c.y-a.y-.639,step*(5.2+2.4*u(key)));
        if(height<6.57)return;
        auto atHeight=[&](double h){return mix(a,c,h/(c.y-a.y));};
        auto face=[&](C p){return p.x+side*p.rx;};
        auto space=[&](C p){return X-side*face(p);};
        auto brow=atHeight(height);
        double clear=std::min(space(a),space(brow))-.377;
        if(clear<.28)return;
        int n=std::clamp(int(1.47*a.rz/(7.31+2.73*u(key+5))+.61),1,4);
        int high=b.pick(key+4)%n;
        for(int j=0;j<n;++j){
            double t=(2.*j+1.-n)/n;
            unsigned seed=key+17+207*j;
            double offset=.68*t+.053*vary(seed);
            double breadth=(.614+.058*u(seed+31))/n;
            double h=height*(j==high?1.:.387+.287*u(seed+81));
            double reach=std::min(clear,.63+.611*u(seed+3)+
                                 std::min(3.12,.134*a.rz)*(.42+.67*u(seed+4)));
            auto plan=[&](double h,double f){
                C p=atHeight(h);
                // The inner return extends into the masonry behind
                // the chamfer, even where an end bay narrows.
                double recess=std::min(.747*p.rx,.839);
                double outer=reach*f;
                return C{face(p)+side*.5*(outer-recess),p.z+offset*p.rz,p.y,
                         .5*(outer+recess),breadth*p.rz};
            };
            auto root=plan(.007,.764),lip=plan(h,1.);
            fit(root,lip);
            if(std::min(root.rz,lip.rz)<.789)continue;
            cut(j==high?meeting:use.residents>.38?residence:office,root,lip,.237);
            if(b.level<2)continue;
            cut(clay,plan(.006,.792),plan(.337,.815),.186);
            cut(trim,plan(h-.288,1.045),plan(h+.061,1.018),.203);
            double w=std::min(lip.rz,root.rz);
            int floors=std::max(1,int(std::round(h/b.storey)));
            for(int i=1;i<floors;i++){
                double y=h*i/floors,f=.764+.236*i/floors;
                if(i%2==0&&b.level<3)continue;
                cut(i%2?clay:shade,plan(y-.153,f+.09),plan(y+.062,f+.113),.147);
            }
            if(!sealed&&j!=high&&reach>.981&&a.y+h+1.93<c.y){
                double depth=std::min(1.32,.757*reach);
                double width=std::min(5.961,1.533*w);
                double x=face(atHeight(h))+side*(reach-.51*depth);
                auto soil=b.a.shift({x,a.y+h+.216,lip.z}).yaw(side*1.5707963267948966);
                b.out.box(soil,clay,{0.,-.13,-.091*depth},{width,.266,.84*depth});
                b.tagged(a.y+h+.092);
                yard::arboretum::plant(b.out,soil,{width-.157,1.677,depth},b.pick(seed+97),
                                       int(b.level)-2,wet,use.exposed,.831);
            }
            if(b.level<3)continue;
            auto edge=[&](C p,int s){
                p.x+=side*(p.rx-.059);
                p.z+=s*.716*p.rz;
                p.rx=.124;p.rz=.086;
                return p;
            };
            for(int s:{-1,1})cut(trim,edge(root,s),edge(lip,s),.182);
            double x=root.x+side*(root.rx+.011);
            box(night,x,root.z,a.y+.291,.069,.741*w,a.y+.357);
        }
    }

    // A masonry wing occupies one third of the section and projects
    // beyond its glazing. The opposite corner opens into a deep bay.
    // The skewed opaque part is a habitable service core in its own right.
    void wing(C a,C c,double side,unsigned key,int glass=-1,int casing=-1){
        fit(a,c);
        if(c.y<=a.y+.04)return;
        double coast=.287+.118*district(5)+.113*u(key+78);
        double corner=.089+.194*fold;
        auto revealSide=[&](C p){
            double width=p.rx*coast;
            return C{p.x+side*(p.rx-width)*.918,p.z+.011*p.rz,p.y,width,1.046*p.rz};
        };
        auto opened=[&](C p){
            p.x-=side*.133*p.rx;p.rx*=.859;p.rz*=.918;return p;
        };
        C l=opened(a),r=opened(c);
        cut(glass<0?pane:glass,l,r,corner*.77);
        auto s0=revealSide(a),s1=revealSide(c);
        // Keep glass and masonry caps distinct in the renderer's depth
        // buffer. The opaque jamb finishes one flashing below the glass.
        s1.y-=std::min(.134,.063*(c.y-a.y));
        fit(s0,s1);
        cut(casing<0?shell:casing,s0,s1,corner*1.31);
        sideCourt(s0,s1,side,key+10653);
        if(b.level&&s0.y==base&&s0.rx>2.42&&s0.z+s0.rz>.64*Z)
            veranda(s0,s1,side,key+197);
        // The service core admits cross-light. A tall recess opens out
        // along its lateral face, visible from the next street over.
        if(c.y-a.y>7.23&&a.rz>3.32&&a.rx>2.42){
            double shift=.183*vary(key+129);
            auto flank=[&](C p,double f){
                double z=p.z+shift*p.rz;
                return C{p.x+side*.843*p.rx,z,p.y,.186*p.rx,f*p.rz};
            };
            C m=mix(a,c,.046+.189*u(key+365)),n=mix(a,c,.724+.219*u(key+366));
            C low=flank(m,.431+.161*u(key+82)),high=flank(n,.216+.257*u(key+83));
            cut(use.shift>.4?vertical:meeting,low,high,.14);
            if(b.level>=2){
                double gap=.16+.131*fold;
                for(int s:{-1,1}){
                    auto edge=[&](C q,double size){
                        return C{q.x+side*.418*q.rx,q.z+s*q.rz*.919,q.y,
                                 q.rx*.67+.046,std::min(size,.119*q.rz)};
                    };
                    cut(s<0?trim:clay,edge(low,gap),edge(high,.71*gap),.17);
                }
            }
        }
        reveal(l,r,side,key);
        if(b.level>=2&&std::min(a.rx,c.rx)>2.86){
            auto joint=[&](C q){
                double w=std::min(.341,q.rx*.061);
                return C{q.x+side*q.rx*(.921-1.837*coast),q.z,q.y,w,q.rz*1.015};
            };
            cut(trim,joint(a),joint(c),.073);
        }
    }
    // The shop-floor plane is a shared contract with the street builder.
    // Shadows sometimes omit the booth interiors. The occupied foundation
    // behind those booths has exactly the same shape in both passes.
    void plinth(){
        double l=grade.l,r=grade.r;
        double x=.5*(l+r),w=.5*(r-l),z=.5*(street+back),d=.5*(street-back);
        box(shell,x,z,0,w,d,base);
        if(d>2.&&w>2.){
            auto a=C{x-.144*w*hand,back+.109,.178,.58*w,.176};
            cut(use.shift>.4?vertical:galleria,a,at(a,base*.943),.16);
        }
        if(b.level>=2){
            box(shade,x,back,.043,.94*w,.047,base*.157);
            box(trim,x,back,base-.26,.916*w,.179,base-.077);
            if(b.level>=3&&w>4.)
                downlight(x,back-.123,base-.26,.594*w);
            if(w>3.27){
                // Plant room beside the rear service entrance. A deep
                // grille, paired glazed doors and hand-height controls
                // give this quiet side of a block a different address.
                double dz=std::min(.19,.035*Z);
                double k=x+hand*.723*w;
                double clear=std::min(.192*w,2.38);
                box(shade,k,back,.051,clear,dz,base*.724);
                box(vertical,k,back-dz,.144,.86*clear,.071,base*.659);
                box(trim,k,back-dz-.071,.145,.041,.046,base*.659);
                if(b.level>=3){
                    box(vent,x+hand*.109*w,back-.032,.384,.26*w,.047+.276*dz,base*.473);
                    box(night,k,back-dz-.023,base*.694-.042,.823*clear,.034,base*.694+.042);
                    box(trim,k,back-dz,.039,clear,1.197*dz,.157);
                    for(int i:{-1,1}){
                        double j=k+i*.213;
                        box(trim,j,back-dz-.081,.921,.032,.066,1.484);
                        if(b.level>=4){
                            box(iron,j,back-dz-.161,.968,.022,.021,1.433);
                            box(night,k+i*.925*clear,back-dz-.021,1.174,.036,.027,1.379);
                        }
                    }
                }
            }
        }
        for(int s:{-1,1}){
            double crest=std::min(H,double(s<0?b.lot.west:b.lot.east));
            if(!(b.lot.join&(s<0?1:2))||crest<base+.4)continue;
            // Where survey heights agree the two halves of this return
            // meet on the common boundary without overlapping.
            double width=std::min(.177*X,4.73);
            auto lo=C{s*(X-width),-.247*Z,base,width,.547*Z};
            auto hi=C{s*(X-width),-.35*Z,crest,width,.267*Z};
            cut(clay,lo,hi,.047);
        }
    }
};
}
#include "habitat-promontory.hpp"
namespace peri::metropolis::architecture {
inline bool Builder::newSection(){
    static const bool enabled=[](){
        const char* active=std::getenv("PERI_SECTIONS");
        return !active||std::atoi(active)!=0;
    }();
    if(!enabled||H<5.8||X<2.8||Z<2.8)return false;
    float original=mark;
    // At 2^22 an IEEE float has one fractional bit. Keep bit 8
    // exclusively for the transposed chart of a horizontal street.
    mark+=.5f;
    Promontory(*this).grow();
    mark=original;
    return true;
}
}
