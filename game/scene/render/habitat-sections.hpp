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
    // The foundation carries the first volume. Successive buttresses
    // sit on their own bearing plates. Wing order is fixed by the plan
    // before installing any level-dependent fittings.
    unsigned bearing=0;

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
    void cut(int material,C a,C c,double bevel=.17,double foot=0.,double head=0.){
        b.cut(material,a,c,bevel,foot,head);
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
        b.tagged(.5*(y+top),x,z);
    }
    // On a falling elevation the jamb, neighbouring wing or rain hood
    // can cross an otherwise clear lighting rail. Fit the diffuser after
    // those parts are present. Only these final-detail fittings move.
    std::vector<std::size_t> rails;
    bool fitRail(std::size_t i,std::size_t first){
        auto& parts=b.out.parts;
        auto& strip=parts[i];
        const auto& carrier=parts[i-1];
        const double half=strip.half.x;
        const double width=std::min(.979*carrier.half.x,4.27*half);
        if(width<.44)return false;
        // A stock strip can be cut at its diode groups. Leave a lateral
        // assembly clearance and an unobstructed quarter metre below it.
        constexpr int groups=62;
        constexpr double clearance=.00483;
        const double step=2.*width/groups;
        uint64_t covered=0;
        bool changed=width<half;
        for(std::size_t k=first;k<parts.size();++k){
            const auto& item=parts[k];
            const auto& h=item.half;
            Pt d=item.mid-strip.mid;
            double up=std::abs(item.u.y)*h.x+std::abs(item.v.y)*h.y+std::abs(item.w.y)*h.z;
            if(d.y-up>.013||d.y+up<-.271||k==i||k+1==i)continue;
            auto radius=[&](Pt dir){
                return std::abs(item.u.dp(dir))*h.x+std::abs(item.v.dp(dir))*h.y+
                       std::abs(item.w.dp(dir))*h.z;
            };
            double z=d.dp(strip.w),reach=strip.half.z+clearance;
            if(std::abs(z)>radius(strip.w)+reach)continue;
            double x=d.dp(strip.u),r=radius(strip.u)+clearance;
            if(std::abs(x)>width+r)continue;
            double l=x-r,t=x+r;
            // A splayed pier can pass under the rail several storeys
            // below. Take the two true sections at the fitting instead
            // of allowing its distant footing to cover the aperture.
            if(item.type==3&&item.v.y==1.&&item.u.dp(strip.u)>.999999999&&
               item.w.dp(strip.w)>.999999999){
                const auto& s=item.section;
                double a=std::max(-1.,(-.271-d.y)/h.y),c=std::min(1.,(.013-d.y)/h.y);
                auto near=[](double slope,double a,double c){return std::min(a*slope,c*slope);};
                auto far=[](double slope,double a,double c){return std::max(a*slope,c*slope);};
                if(z+h.z*(near(s.oz-s.dz,a,c)-s.z)>reach||
                   z+h.z*(far(s.oz+s.dz,a,c)+s.z)<-reach)continue;
                l=x+h.x*(near(s.ox-s.dx,a,c)-s.x)-clearance;
                t=x+h.x*(far(s.ox+s.dx,a,c)+s.x)+clearance;
            }else if(item.type==4&&item.v.y==1.&&item.u.dp(strip.u)>.999999999&&
                     item.w.dp(strip.w)>.999999999){
                // The elliptical room's squared radius is concave. Its
                // widest section over the same short vertical interval
                // bounds both end sections and the curved flank.
                const auto& s=item.section;
                double a=std::max(-1.,(-.271-d.y)/h.y),c=std::min(1.,(.013-d.y)/h.y);
                auto square=[&](double v){return s.cut+v*(s.dx-v*s.dz);};
                double wide=std::max(square(a),square(c));
                if(s.dz>0.)wide=std::max(wide,square(std::min(c,std::max(a,.5*s.dx/s.dz))));
                double radius=std::sqrt(std::max(0.,wide));
                double nearZ=z+h.z*std::min(s.oz*a,s.oz*c),farZ=z+h.z*std::max(s.oz*a,s.oz*c);
                if(nearZ-radius*h.z/s.z>reach||farZ+radius*h.z/s.z<-reach)continue;
                double dist=std::max({0.,nearZ-reach,-reach-farZ});
                double across=dist*s.z/h.z;
                double rx=h.x*std::sqrt(std::max(0.,wide-across*across))/s.x;
                l=x+h.x*std::min(s.ox*a,s.ox*c)-rx-clearance;
                t=x+h.x*std::max(s.ox*a,s.ox*c)+rx+clearance;
            }
            if(t<=-width||l>=width)continue;
            changed|=t>-half&&l<half;
            int lo=std::max(0,int(std::floor((l+width)/step)));
            int hi=std::min(groups,int(std::ceil((t+width)/step)));
            covered|=(uint64_t(1)<<hi)-(uint64_t(1)<<lo);
        }
        if(!changed)return true;
        // An intermediate blade may divide one strip into two. Draw
        // their stock from the same feed, keeping its total length.
        struct Run {
            double length=0.,mid=0.;
            double offset(double radius)const {
                double d=std::max(0.,std::abs(mid)-length+radius);
                return std::copysign(d,mid);
            }
            bool before(const Run& other)const{
                return length>other.length||
                    (length==other.length&&std::abs(mid)<std::abs(other.mid));
            }
        };
        Run main,side;
        for(int j=0;j<groups;){
            if((covered>>j)&1){++j;continue;}
            int start=j++;
            while(j<groups&&!((covered>>j)&1))++j;
            Run gap{.5*(j-start)*step,.5*(j+start)*step-width};
            if(gap.before(main)){side=main;main=gap;}
            else if(gap.before(side))side=gap;
        }
        double chosen=std::min(half,main.length);
        if(chosen<.44)return false;
        Pt centre=strip.mid;
        strip.mid=centre+strip.u*main.offset(chosen);
        strip.half.x=chosen;
        double rest=std::min(half-chosen,side.length);
        if(rest>=.44){
            auto second=strip;
            second.mid=centre+second.u*side.offset(rest);
            second.half.x=rest;
            parts.push_back(second);
        }
        return true;
    }
    void installRails(std::size_t first){
        std::size_t blocked=0;
        for(auto index:rails)if(!fitRail(index,first))rails[blocked++]=index;
        if(!blocked)return;
        // The weather bar stays. Do not install a light if the occupied
        // facade has no usable recess. Preserve all other source order.
        auto& pieces=b.out.parts;
        std::size_t next=1,put=rails[0];
        for(std::size_t j=put+1;j<pieces.size();++j){
            if(next<blocked&&j==rails[next]){++next;continue;}
            pieces[put++]=std::move(pieces[j]);
        }
        pieces.resize(put);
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
            if(l.x==r.x&&l.z==r.z)box(end?clay:trim,l.x,l.z,l.y+.097,half,d,r.y-.083);
            else cut(end?clay:trim,l,r,.16,.097,.083);
            if(b.level>=3&&(end||u(key+31+i)<.228)){
                l.z+=sense*d;r.z+=sense*d;
                l.rz=r.rz=.039;l.rx=r.rx=.674*half;
                cut(end?trim:shade,l,r,.09,.121,.109);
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
            // Depth follows the exposed run. A long return sits below
            // the short flashing where two wings meet on the same floor.
            double rib=std::min(.059,.0031*w);
            double underside=p.y-seam-rib;
            box(phase?shade:clay,x,z,underside,w,lip,p.y+.019+.21*rib);
            if(b.level>=4&&!phase&&lip>.209&&u(key+124+i)<.47){
                auto index=b.out.parts.size();
                downlight(x,z+sense*(lip-.059),underside,w*.718);
                if(index<b.out.parts.size())rails.push_back(index);
            }
        }
    }
    // A tall service core can be the public face of a side street.
    // The usual circulation windows begin farther up the wing. Fit
    // habitable cross-lit rooms in the first few storeys, with sun
    // gardens on the two lower sills. Every projection is measured
    // from the actual tapered core, including its lateral shear.
    void sideCourt(C a,C c,double side,unsigned key,double sill){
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
            unsigned seed=key+17+207*j;
            // Adjacent bays share a dividing pier. Follow the same
            // boundaries even through the sloping splay of this wing.
            auto divider=[&](int i){return .68*(2.*i/n-1.)+.046*vary(key+77+i)/n;};
            double left=divider(j),right=divider(j+1);
            double offset=.5*(left+right);
            double breadth=.461*(right-left);
            double h=height*(j==high?1.:.387+.287*u(seed+81))-.027*bearing;
            double reach=std::min(clear,.63+.611*u(seed+3)+
                                 std::min(3.12,.134*a.rz)*(.42+.67*u(seed+4)));
            auto plan=[&](double h,double f,double border=0.){
                C p=atHeight(h);
                // The return seats behind both the glazing and
                // the flanking wall, including the splay at a transfer.
                // Keep the sill one rebate deeper than the window.
                double recess=std::min(.689*p.rx,std::max(.839,.382*p.rx))+
                              (border>0.?.074:0.);
                double outer=reach*f;
                return C{face(p)+side*.5*(outer-recess),p.z+offset*p.rz,p.y,
                         .5*(outer+recess),breadth*p.rz+border};
            };
            auto root=plan(.167+sill,.764),lip=plan(h,1.);
            fit(root,lip);
            if(std::min(root.rz,lip.rz)<.789)continue;
            cut(j==high?meeting:use.residents>.38?residence:office,root,lip,.237);
            if(b.level<2)continue;
            double reveal=std::min(.059,.021*std::min(lip.rz,root.rz));
            C shoe=plan(.074+sill,.792,reveal),saddle=plan(.337+sill,.815,reveal);
            fit(shoe,saddle);
            cut(clay,shoe,saddle,.186);
            cut(trim,plan(h-.288,1.045,reveal),plan(h+.061,1.018,reveal),.203);
            double w=std::min(lip.rz,root.rz);
            int floors=std::max(1,int(std::round(h/b.storey)));
            for(int i=1;i<floors;i++){
                double y=h*i/floors,f=.764+.236*i/floors;
                if(i%2==0&&b.level<3)continue;
                cut(i%2?clay:shade,plan(y-.153,f+.09,reveal),plan(y+.062,f+.113,reveal),.147);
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
            for(int s:{-1,1})cut(trim,edge(root,s),edge(lip,s),.182,.058,.081);
            // The marker is recessed in the actual sill-face at its
            // own height. Copying the lower window's position can
            // leave a light floating beside a sheared bearing.
            auto seat=mix(shoe,saddle,.5);
            double x=seat.x+side*(seat.rx-.021);
            box(night,x,seat.z,seat.y-.033,.069,.741*w,seat.y+.033);
        }
    }

    // The daylight core is one continuous occupied strip. A heavy
    // flanking wall takes the fire stair and services. It changes depth
    // at a transfer floor, where a two-storey hall reaches the outer
    // face. Read the height in communities of floors, even when the
    // weather vanes and window surrounds are only a fraction of a pixel.
#include "habitat-crosslights.hpp"
    void riser(int stone,C a,C c,double corner,double side,unsigned key,
               double foot=0.,double head=0.){
        fit(a,c);
        const double height=c.y-a.y;
        const double width=std::min(a.rx,a.rz);
        if(height<17.3||width<1.53||std::min(c.rx,c.rz)<.84){
            if(crosslights(stone,a,c,corner,side,key,foot,head))return;
            cut(stone,a,c,corner,foot,head);
            return;
        }
        const int lifts=std::max(1,int(std::round(height/b.storey)));
        const double pitch=height/lifts;
        const double catchment=9.+6.*district(127)+2.*u(key+12)+3.*use.shift;
        int n=std::clamp(int(lifts/catchment+.77),1,7);
        // Keep one side of the lift court open to the cooler sky.
        // On exposed sites more of the bearing lies to windward.
        const double weather=b.a.z.z+.15*vary(key+21)>.0?1.:-1.;
        const double light=.418+.416*district(137)+.16*use.residents;
        const int rooms=use.residents>.39?residence:use.shift>.4?vertical:
                        light>.741?waterglass:meeting;
        auto inner=[&](C p){
            p.x-=side*.064*p.rx;
            p.z-=weather*.031*p.rz;
            p.rx*=.911;
            p.rz*=.892;
            return p;
        };
        cut(rooms,inner(a),inner(c),corner*.711,foot,head);
        auto atFloor=[&](int i){
            if(!i)return a;
            if(i==n)return c;
            double groups=(double(i)+.153*vary(key+731+i))/n;
            return mix(a,c,std::round(groups*lifts)/lifts);
        };
        auto station=[&](double y){return mix(a,c,(y-a.y)/height);};
        // Movement of the load line is bounded by the section depth.
        // Opposed returns always overlap the enclosed shaft behind.
        double phase=.327+.416*u(key+27);
        for(int i=0;i<n;++i){
            unsigned id=key+113*i;
            C lo=atFloor(i),hi=atFloor(i+1);
            double ledge=hi.y;
            bool shared=i+1!=n;
            double zone=shared?std::min(.361*(hi.y-lo.y),pitch*(1.+(u(id+47)<.71))):0.;
            double top=ledge-zone;
            double bottom=lo.y+(i?.172:.137+std::max(0.,foot))+.083*u(key+77);
            double end=top-(shared?.073:.131+head)-.079*u(key+91);
            double low=.139+.171*u(id+19)+.121*use.exposed;
            double high=.111+.123*u(id+20)+.104*use.exposed;
            double sense=weather*((i%2&&phase>.51)?-1.:1.);
            auto web=[&](C p,double delta,double wall,double slope){
                double cover=.331+.219*phase+.118*slope;
                return C{p.x+side*(.973-wall)*p.rx,
                         p.z+sense*(.976-cover-delta)*p.rz,p.y,
                         p.rx*wall,p.rz*cover};
            };
            C heel=web(station(bottom),.024,low,1.);
            C brow=web(station(end),.117+.256*u(id+29),high,.0);
            cut(stone,heel,brow,.73*corner);
            if(shared){
                // Under the next wall, the hall opens on a continuous
                // four-sided sill. The weather side is a deeper bay.
                auto hall=[&](C p,double t){
                    return C{p.x+side*p.rx*(.031-.041*t),
                             p.z+sense*p.rz*(.015+.009*t),p.y,
                             p.rx*(.941+.038*t),p.rz*(.941+.031*t)};
                };
                C foot0=hall(station(top-.113),0.);
                C head0=hall(station(ledge+.261),1.);
                cut((i&1)?galleria:atrium,foot0,head0,.893*corner);
                if(b.level){
                    C tray=station(top-.361);
                    C lip=station(top+.149);
                    tray.rx*=.883;
                    tray.rz*=.909;
                    cut(i%2?trim:clay,tray,lip,corner*.859);
                    if(b.level>=2&&lip.rx>3.1&&lip.rz>2.51){
                        C ring=station(ledge-.221);
                        C cap=station(ledge+.081);
                        cut(trim,ring,cap,corner*.911);
                    }
                }
            }
            if(!b.level)continue;
            // A second narrow return at the closed corner follows
            // the thermal boundary of this bank of lifts. Its bearing
            // continues through the sill into the floor below.
            auto cheek=[&](C p,double slope){
                double zone=.133+.132*phase+.073*slope;
                double z=.121+.051*phase;
                return C{p.x-side*(.319+.183*slope)*p.rx,
                         p.z-sense*(.971-z)*p.rz,p.y,
                         zone*p.rx,z*p.rz};
            };
            C l=cheek(station(bottom+.101),1.);
            C r=cheek(station(end-.063),.0);
            cut(fold>.63?stone:clay,l,r,corner*.57);
            if(b.level<2)continue;
            // Vertical shade fins are deeper on the solar face.
            // Their roots are buried in the glass return and their
            // outside edges stop short of the transfer opening.
            int bars=std::clamp(int(width/(1.927+1.93*light)),1,4);
            for(int j=0;j<bars;j++){
                double t=(j+.5)/bars;
                double width=.063+.096*use.exposed+.063*u(id+148+j);
                auto vane=[&](C p){
                    double depth=std::min(.409,.094*p.rz);
                    return C{p.x+side*(t*.949-.663)*p.rx,
                             p.z+weather*(.861*p.rz-.022),p.y,width,depth};
                };
                cut(trim,vane(station(bottom+.147)),vane(station(end-.12)),.184);
            }
            if(b.level>=3&&height/n>16.&&width>3.418){
                int landings=std::clamp(int((end-bottom)/(pitch*2.7)),1,6);
                for(int j=0;j<landings;++j){
                    double y=bottom+(j+.53)*(end-bottom)/landings;
                    auto p=inner(station(y));
                    double x=p.x-side*.227*p.rx,z=p.z-weather*(p.rz-.014);
                    box(clay,x,z,y-.147,.512*p.rx,.343,y+.067);
                    if(b.level==4&&j==0)
                        downlight(x,z-weather*.233,y-.147,.331*p.rx);
                }
            }
        }
    }

    // The top storey stops at an inhabited lantern and a service
    // terrace. Intake and plant are on the weather side. A clear
    // strip between them takes the walk from the lift overrun.
    // These are dimensions of the actual upper face, never the lot.
    void roofCourt(C rim,double high,double side,unsigned key){
        double room=high-rim.y;
        if(room<.347||rim.rx<1.38||rim.rz<1.37)return;
        double sign=side*(b.a.z.x<0.?-1.:1.);
        double x=rim.x+.091*side*rim.rx,z=rim.z+sign*.347*rim.rz;
        double w=(.487+.217*u(key+1))*rim.rx,d=.322*rim.rz;
        double offset=.17*vary(key+21);
        bool round=u(key+7)<.42+.163*wet;
        double y=rim.y-.073;
        C foot{x,z,y,w,d};
        C brow{x+offset*w,z-.084*sign*d,high,.677*w,.62*d};
        if(round){
            bulb(skylight,foot,brow,.927,.293,.177+.262*fold);
        }else{
            cut(use.shift>.4?vent:skylight,foot,brow,.214);
        }
        if(!b.level)return;
        C root=foot;
        root.rx*=1.067;root.rz*=1.084;root.y+=.027;
        C lip=at(root,rim.y+.165*room);
        lip.rx*=.935;lip.rz*=.917;
        cut(trim,root,lip,.182);
        // The opposite half of the same slab carries the intake
        // plenums. Each one is seated in a full-width kerb.
        double ext=.694*rim.rx;
        double center=rim.x-side*.077*rim.rx;
        double atZ=rim.z-sign*.419*rim.rz;
        double run=.264*rim.rz;
        double baseY=rim.y+.117*room;
        box(shade,center,atZ,y+.017,ext,run,baseY);
        if(b.level<2)return;
        int n=std::clamp(int(1.61*ext/(2.668+u(key+74))+.65),1,6);
        for(int i=0;i<n;++i){
            double x=center+ext*((2.*i+1.)/n-1.);
            double end=baseY+room*(.217+.253*u(key+77+i));
            double r=.813*ext/n;
            C a{x,atZ,baseY-.034,r,.918*run};
            C c{x+side*.104*r,atZ+.216*sign*run,end,.931*r,.589*run};
            cut(i==0?clay:vent,a,c,.224);
            if(b.level>2){
                double h=std::min(.15,.16*room);
                box(trim,c.x,c.z,end-.033,.773*r,.551*run,end+.527*h);
                box(shade,c.x,c.z,end+.327*h,.644*r,.451*run,end+h);
            }
        }
        if(b.level>2&&w>2.12){
            int joints=std::clamp(int(w/1.82),1,6);
            for(int i=0;i<joints;++i){
                double t=((2.*i+1)/joints-1.)*.741;
                C low{x+t*w,z,y+.023,.064,.963*d};
                C peak{brow.x+t*brow.rx,z-.077*sign*d,high-.087,.05,.444*d};
                cut(i%2?shade:trim,low,peak,.277);
            }
        }
    }

    void wing(C a,C c,double side,unsigned key,int glass=-1,int casing=-1,double sill=0.){
        fit(a,c);
        if(c.y<=a.y+.04)return;
        // Reserve headroom inside the survey envelope for the last
        // daylight chamber and the lift machinery that serves it.
        bool crown=H-c.y<.021&&c.y-a.y>3.64&&c.rx>2.42&&c.rz>2.01;
        if(crown)c.y-=std::min({(c.y-a.y)*.159,.319+.137*std::min(c.rx,c.rz),3.29});
        if(a.y==base)sill=.013*double(bearing++);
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
        if(crown)roofCourt(r,H,side,key+39279);
        // The first glazed span bears directly on its support. Cladding
        // returns onto a recessed sill above it. At each landing the
        // next casing has its own bearing step beneath the room.
        // The first pane seats into the plinth. The contact is
        // inside the masonry, away from the exposed corner of the
        // shop, even at grazing incidence from directly underneath.
        double rebate=a.y==base&&!sill?-.029:sill;
        cut(glass<0?pane:glass,l,r,corner*.77,rebate);
        auto s0=revealSide(a),s1=revealSide(c);
        // Keep glass and masonry caps distinct in the renderer's depth
        // buffer. The opaque jamb finishes one flashing below the glass.
        s1.y-=std::min(.134,.063*(c.y-a.y));
        fit(s0,s1);
        riser(casing<0?shell:casing,s0,s1,corner*1.31,side,key+30021,sill+.107);
        sideCourt(s0,s1,side,key+10653,sill);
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
                    cut(s<0?trim:clay,edge(low,gap),edge(high,.71*gap),.17,.071,.089);
                }
            }
        }
        reveal(mix(l,r,std::min(.12,sill/(r.y-l.y))),r,side,key);
        if(b.level>=2&&std::min(a.rx,c.rx)>2.86){
            auto joint=[&](C q){
                double w=std::min(.341,q.rx*.061);
                return C{q.x+side*q.rx*(.921-1.837*coast),q.z,q.y,w,q.rz*1.015};
            };
            cut(trim,joint(a),joint(c),.073,sill+.219,.064);
        }
    }
    // The shop-floor plane is a shared contract with the street builder.
    // Shadows sometimes omit the booth interiors. The occupied foundation
    // behind those booths has exactly the same shape in both passes.
#include "habitat-mews.hpp"
    void plinth(){
        double l=grade.l,r=grade.r;
        double x=.5*(l+r),w=.5*(r-l),z=.5*(street+back),d=.5*(street-back);
        box(shell,x,z,0,w,d,base);
        bool occupied=!sealed&&Z+back>.619&&w>6.36&&d>3.74&&base>3.611;
        if(occupied)mews(x,w);
        else if(d>2.&&w>2.){
            auto a=C{x-.144*w*hand,back+.109,.178,.58*w,.176};
            cut(use.shift>.4?vertical:galleria,a,at(a,base*.943),.16);
        }
        if(!occupied&&b.level>=2){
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
                box(trim,k,back-dz-.071,.145,.041,.046,base*.659-.038);
                if(b.level>=3){
                    box(vent,x+hand*.109*w,back-.032,.384,.26*w,.047+.276*dz,base*.473);
                    box(night,k,back-dz-.023,base*.694-.042,.823*clear,.034,base*.694+.042);
                    box(trim,k,back-dz,.039,clear+.034,1.197*dz,.157);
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
            // The common wall encloses the fire stair. It stays closed
            // against its neighbour. The occupied lift vestibules open
            // on the two ends of the stair, above the shared plinth.
            if(crest-base<18.7||width<1.46||Z<5.96){
                cut(clay,lo,hi,.047);
                continue;
            }
            auto backplate=[&](C p){
                p.x+=s*.714*width;
                p.rx*=.286;
                p.rz*=.971;
                return p;
            };
            auto occupied=[&](C p){
                p.x-=s*.226*width;
                p.rx*=.774;
                return p;
            };
            cut(clay,backplate(lo),backplate(hi),.031);
            cut(use.residents>.39?residence:meeting,occupied(lo),occupied(hi),.139,.093,.132);
            if(!b.level)continue;
            double floors=std::max(2.,std::round((crest-base)/step));
            int groups=std::clamp(int(floors/(11.+4.*district(127))+.784),1,7);
            for(int i=1;i<=groups;++i){
                double t=std::round(floors*i/groups)/floors;
                C sill=occupied(mix(lo,hi,t));
                sill.y-=i==groups?.097:.026;
                auto edge=[&](C c){
                    c.x-=s*.117;
                    c.rx+=.159;
                    c.rz+=.187;
                    return c;
                };
                C head=edge(sill),foot=edge(at(sill,sill.y-.397));
                foot.rz-=.236;
                cut(i%2?trim:clay,foot,head,.223);
                if(b.level<2||i==groups)continue;
                // The broad landing takes one whole floor. Its offset
                // bay is on the lee side of the fire separation.
                double drop=std::min(step*.93,.24*(crest-base));
                C room=occupied(mix(lo,hi,std::max(0.,t-drop/(crest-base))));
                auto walk=[&](C c){
                    c.x-=s*.34;
                    c.rx+=.231;
                    c.rz+=.363;
                    return c;
                };
                cut(atrium,walk(room),walk(sill),.198,.073,.152);
            }
        }
    }
};
}
#include "habitat-promontory.hpp"
namespace peri::metropolis::architecture {
inline bool Builder::newSection(){
    static const bool enabled=[](){
        const char* active="1";
        return !active||std::atoi(active)!=0;
    }();
    if(!enabled||H<5.8||X<2.8||Z<2.8)return false;
    float original=mark;
    // At 2^22 an IEEE float has one fractional bit. Keep bit 8
    // exclusively for the transposed chart of a horizontal street.
    mark+=.5f;
    auto first=out.parts.size();
    Promontory plan(*this);
    plan.grow();
    plan.installRails(first);
    mark=original;
    return true;
}
}
