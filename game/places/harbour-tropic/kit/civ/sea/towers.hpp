#pragma once
// Tall houses of the ocean capital: five families, each from one need of the place. None starts from a block that is faced afterwards:
// a tower is a profile over its height, built up storey group by storey group, and every storey group is a ring of inhabited bays.
//   Windgate  storm:  slim, tapering, open storeys the wind goes through, leaning buttresses at the corners
//   Sail      shade:  a straight spine towards the weather, garden steps falling away on the other side
//   Cistern   water:  round, waisted, galleries round it, a wide bowl on top that catches the rain
//   Shafts    time:   four to six shafts of different age round a court, tied together by bridges with gardens
//   Mast      light:  a slim stone core, decks with houses hung on it, shade sails between them
// Lower parts are older (cut stone), upper parts younger. Bays are stored once per kind and stone, large walls from stored fields of 48 m.
#include "../structure/massif.hpp"
#include "sea-skin.hpp"
namespace civ::sea {
struct SeaTowers {
    enum Family {Windgate,Sail,Cistern,Shafts,Mast,Families,Twist=Families,Lattice,Bundle,Frame,Crescent,Steps,All};int most=Families;      // most: how many families masses inside an island may choose from; the first islands were made with five
    enum BayKind {Loggia,Storm,Arcade,Fins,Works,Bays,Calm=Bays,Kinds};
    static constexpr int Stones=6;static constexpr double U=12,Deep=4.2;               // a bay: 12 m wide, three storeys of 4 m, Deep: from its front to the core
    Library& lib;Massif& great;Build& b;Dice& d;int bay[Kinds][Stones],field[5][Stones],calm_=0;      // calm_: the sides of this tower (bits) that stay a quiet stone face against the dense ones
    static int stone(int k){static const int m[Stones]={Ashlar,Lime,Sand,Brick,White,Ochre};return m[k];}
    static int trim(int k){static const int m[Stones]={Granite,Ashlar,Lime,Lime,Timber,Granite};return m[k];}
    SeaTowers(Library& l,Massif& g,Build& b_,Dice& d_,uint64_t seed):lib(l),great(g),b(b_),d(d_){
        for(int m=0;m<Stones;++m){for(int k=0;k<Bays;++k){Build p;Dice q(seed*31+m*17+k);make(p,q,k,stone(m),trim(m));bay[k][m]=l.f.add(p.take());}
            static const int rows[4][4]={{Loggia,Storm,Storm,Works},{Storm,Works,Storm,Arcade},{Storm,Fins,Storm,Storm},{Arcade,Storm,Storm,Loggia}};
            for(int v=0;v<4;++v){Build p;Dice q(seed*57+m*13+v);for(int j=0;j<4;++j){for(int i=0;i<4;++i)p.place(bay[q.odds(.86)?rows[v][j]:int(q.of(0,Bays-.001))][m],{12.*i,12.*j,0},0,1,1,1,unsigned(q.next()));if(j%2==0)p.box(0,48,12*j-.35,12*j+.25,-.3,.6,trim(m));}
                p.box(-.7,.7,0,48,-.45,1.2,stone(m));field[v][m]=l.f.add(p.take());}
            {Build p;Dice q(seed*91+m*7);make(p,q,Calm,stone(m),trim(m));bay[Calm][m]=l.f.add(p.take());}
            {Build p;Dice q(seed*93+m*7);const int strip=1+int(q.of(0,1.999));for(int j=0;j<4;++j)for(int i=0;i<4;++i)p.place(bay[i==strip?Storm:Calm][m],{12.*i,12.*j,0},0,1,1,1,unsigned(q.next()));p.box(0,48,-.35,.25,-.2,.6,trim(m));p.box(-.7,.7,0,48,-.45,1.2,stone(m));field[4][m]=l.f.add(p.take());}}
    }
    // ---- one bay. x 0..12, y 0..12, front at z = 0, wall at z = 4
    static void window(Build& p,double x0,double x1,double y0,double y1,double z,int m,double a,double e,double lo,double hi){      // a wall field a..e, lo..hi with one opening x0..x1, y0..y1; the pane stands .35 m in
        p.box(a,x0,lo,hi,z,z+.6,m);p.box(x1,e,lo,hi,z,z+.6,m);p.box(x0,x1,lo,y0,z,z+.6,m);p.box(x0,x1,y1,hi,z,z+.6,m);p.box(x0,x1,y0,y1,z+.35,z+.5,Pane);
        const double c=(x0+x1)/2;p.box(c-.04,c+.04,y0,y1,z+.26,z+.37,Dark);p.box(x0,x1,y0+(y1-y0)*.68,y0+(y1-y0)*.68+.07,z+.27,z+.37,Dark);}
    static void streak(Build& p,Dice& q,double x,double y,double z){const double w=q.of(.12,.5),h=q.of(.7,2.6);p.box(x-w/2,x+w/2,y-h,y,z-.012,z+.05,SeaSalt);}      // salt under sills and slabs
    void make(Build& p,Dice& q,int kind,int m,int t){
        const auto slab=[&](double y){p.box(0,U,y-.32,y+.08,0,Deep+.4,t);};
        if(kind==Loggia)for(int j=0;j<3;++j){const double y=4*j;slab(y);for(double x:{.3,4.,8.,11.7})p.box(x-.22,x+.22,y+.08,y+3.68,.35,.85,m);p.box(0,U,y+3.2,y+3.68,.35,.85,m);p.place(lib.rail,{0,y+.08,.12});p.place(lib.rail,{6,y+.08,.12});
            for(int i=0;i<3;++i){const double a=4*i,w=q.of(1.1,1.7);window(p,a+2-w,a+2+w,y+(q.odds(.5)?.12:.8),y+2.9,3.5,m,a,a+4,y,y+3.7);
                if(q.odds(.34)){Solid& c=p.put(Box,{a+2,y+2.85,.05},{1.75,.02,.85},Cloth);c.v=P{0,.90,-.44};c.w=P{0,.44,.90};}
                if(q.odds(.3))p.box(a+.7,a+2.2,y+.08,y+.62,.5,.95,Timber);if(q.odds(.4))p.box(a+3.2,a+3.5,y+.1,y+2.7,2.9,3.4,Timber);}streak(p,q,q.of(.5,11.5),y-.1,0);}
        else if(kind==Storm)for(int j=0;j<3;++j){const double y=4*j;for(int i=0;i<4;++i){const double a=3*i,x=a+1.5+q.of(-.15,.15);const double lo=y+q.of(.8,1.),hi=y+3.05;window(p,x-.5,x+.5,lo,hi,1.4,m,a,a+3,y,y+4);
                p.box(a,x-.62,y,y+4,.2,1.5,m);p.box(x+.62,a+3,y,y+4,.2,1.5,m);p.box(x-.63,x+.63,y,lo-.12,.2,1.5,m);p.box(x-.63,x+.63,hi+.1,y+4,.2,1.5,m);p.box(x-.8,x+.8,hi+.1,hi+.3,-.35,.4,t);p.box(x-.72,x+.72,lo-.14,lo,-.05,.5,t);
                if(q.odds(.6)){p.box(x-1.2,x-.64,lo,hi,.12,.22,Timber);if(q.odds(.7))p.box(x+.64,x+1.2,lo,hi,.12,.22,Timber);}if(q.odds(.45))streak(p,q,x,lo-.14,.2);}p.box(0,U,y,y+4,1.9,Deep+.4,m);}
        else if(kind==Arcade){p.arch(U/2,1.9,4.3,8.2,U/2,1.9,4.5,3.3,Kit::Round,m);p.box(0,1.5,0,4.3,0,3.8,m);p.box(U-1.5,U,0,4.3,0,3.8,m);p.box(0,1.7,4.1,4.45,-.15,3.8,t);p.box(U-1.7,U,4.1,4.45,-.15,3.8,t);slab(0);p.box(1.5,U-1.5,3.8,4.1,2.4,4.2,t);p.place(lib.rail,{3,4.1,2.45});
            for(int j=0;j<2;++j)for(int i=0;i<3;++i)window(p,1.5+3*i+.55,1.5+3*i+2.45,4*j+.3,4*j+2.9,3.7,m,1.5+3*i,4.5+3*i,4*j,4*j+4.2);
            for(int i=0;i<5;++i){const double a=2.4*i;window(p,a+.6,a+1.8,8.9,11.1,.5,m,a,a+2.4,8.2,12);p.box(a+.4,a+2.,8.72,8.9,.1,.6,t);if(q.odds(.5))streak(p,q,a+1.2,8.72,.5);}p.box(0,U,8.2,12,1,Deep+.4,m);}
        else if(kind==Fins){for(int i=0;i<8;++i)p.box(1.5*i+.65,1.5*i+.83,0,12,0,1.5,q.odds(.8)?t:m);for(int j=0;j<3;++j){const double y=4*j;p.box(0,U,y-.3,y+.75,1.3,2.3,m);p.box(0,U,y-.3,y+.05,.3,1.4,t);p.box(0,U,y+3.4,y+3.75,1.6,2.3,m);p.box(0,U,y+.75,y+3.4,2,2.15,Pane);for(int i=0;i<8;++i)p.box(1.5*i+.7,1.5*i+.78,y+.75,y+3.4,1.9,2.02,Dark);
                for(int i=0;i<4;++i)if(q.odds(.35))p.box(3*i+.1,3*i+.6+q.of(.4,2.2),y+.8,y+3.35,1.62,1.7,q.odds(.5)?Timber:Cloth);}p.box(0,U,0,12,2.4,Deep+.4,m);}
        else if(kind==Calm){                                         // quiet stone: fine joints, one narrow stair window a storey, some left out
            p.box(0,U,0,12,1.2,Deep+.4,m);for(int j=0;j<3;++j){const double y=4*j;p.box(0,4,y+.03,y+4,.3,1.3,m);p.box(8,U,y+.03,y+4,.3,1.3,m);if(q.odds(.6))window(p,5.3,6.7,y+.9,y+3.,.3,m,4,8,y+.03,y+4);else p.box(4,8,y+.03,y+4,.3,1.3,m);if(q.odds(.25))streak(p,q,6+q.of(-.4,.4),y+.9,.3);}p.box(0,U,-.1,.14,.2,.7,t);}
        else{                                                        // working bay: doors with a hoist, a cistern, pipes and a few windows
            p.box(0,U,0,12,.55,Deep+.4,m);p.box(-.4,.4,0,12,.2,.7,m);for(int j=0;j<3;++j){const double y=4*j;p.box(4.8,7.6,y-.05,y+.12,-.1,.7,t);p.box(5,7.4,y+.12,y+2.9,.42,.6,Timber);p.box(6.16,6.24,y+.15,y+2.9,.36,.44,Dark);p.box(4.8,7.6,y+2.9,y+3.12,.3,.7,t);for(double a:{1.3,9.1}){p.box(a,a+1.3,y+1.1,y+2.6,.47,.6,Pane);p.box(a-.16,a+1.46,y+.94,y+1.1,.3,.65,t);p.box(a-.16,a+1.46,y+2.6,y+2.8,.3,.65,t);for(double e:{a-.16,a+1.3})p.box(e,e+.16,y+1.1,y+2.6,.34,.65,t);p.box(a+.61,a+.69,y+1.1,y+2.6,.4,.49,Dark);if(q.odds(.5))streak(p,q,a+.65,y+.94,.55);}}
            p.box(6.05,6.35,11.1,11.4,-2.2,1.7,Timber);p.rod({6.2,11.1,-1.9},{6.2,2.5,-1.9},.03,Dark);for(int i=0;i<3;++i)p.rod({3.4+.32*i,0,.4},{3.4+.32*i,12,.4},.07+.03*i,i==1?Copper:Dark);p.drum(10.9,.7,4.2,6.4,.75,.75,Copper);p.box(10.,11.8,3.95,4.2,0,1.7,t);}
    }
    // ---- a wall of bays. Frame: lower left corner, x along it, z into it
    void wall(double x,double z,double spin,double w,double y0,double y1,double deep,int kind,int s){
        const P at=b.at;const double yaw=b.yaw,h=y1-y0;b.at=at+b.turn({x,0,z});b.yaw=yaw+spin;const bool large=w>=34&&h>=34;const double u=large?48:U;const int nx=std::max(1,int(std::lround(w/u))),ny=std::max(1,int(std::lround(h/u)));const double sx=w/nx,sy=h/ny;
        for(int j=0;j<ny;++j)for(int i=0;i<nx;++i){int part;if(large){const int k=(std::max(kind,0)+j+(d.odds(.25)?1:0))%4;part=field[kind<0?4:k][s];}else{const int k=d.odds(.8)?std::max(kind,0)%Bays:int(d.of(0,Bays-.001));part=bay[kind<0?int(Calm):k][s];}b.place(part,{sx*i,y0+sy*j,0},0,sx/u,sy/u,deep/Deep,unsigned(d.next()));}
        b.at=at;b.yaw=yaw;
    }
    // A storey group: core, four inhabited walls, quoins and a slab that throws the rain off
    void group(double x0,double x1,double z0,double z1,double y0,double y1,int kind,int s,bool lid=true){
        const double a=x1-x0,c=z1-z0,t=std::min(Deep,.3*std::min(a,c));if(a<3||c<3||y1-y0<2)return;b.box(x0+t,x1-t,y0-.3,y1,z0+t,z1-t,stone(s));const auto on=[&](int side,int k){return calm_>>side&1?-1:k;};wall(x0,z0,0,a,y0,y1,t,on(0,kind),s);wall(x0,z1,M_PI/2,c,y0,y1,t,on(1,kind+1),s);wall(x1,z0,-M_PI/2,c,y0,y1,t,on(2,kind+1),s);wall(x1,z1,M_PI,a,y0,y1,t,on(3,kind),s);
        const double q=std::clamp(.03*std::min(a,c),.5,2.2);for(double x:{x0,x1})for(double z:{z0,z1})b.box(x-q,x+q,y0,y1,z-q,z+q,trim(s));if(lid)b.box(x0-q-.4,x1+q+.4,y1-.5,y1+.1,z0-q-.4,z1+q+.4,trim(s));
    }
    void railing(double x0,double x1,double y,double z0,double z1){b.box(x0,x1,y,y+1.1,z0,z0+.35,Ashlar);b.box(x0,x1,y,y+1.1,z1-.35,z1,Ashlar);b.box(x0,x0+.35,y,y+1.1,z0,z1,Ashlar);b.box(x1-.35,x1,y,y+1.1,z0,z1,Ashlar);}
    // An open storey: the wind goes through between columns; only stairs and lifts stand in it, and a garden
    void wind(double x0,double x1,double z0,double z1,double y0,double y1,int s){
        const double a=x1-x0,c=z1-z0,r=std::clamp((y1-y0)*.09,.5,1.6);b.box(x0+a*.34,x1-a*.34,y0,y1,z0+c*.34,z1-c*.34,stone(s));const int nx=std::max(1,int(a/14)),nz=std::max(1,int(c/14));
        for(int i=0;i<=nx;++i)for(int j=0;j<=nz;++j)if(!i||!j||i==nx||j==nz){const double x=x0+1.6*r+(a-3.2*r)*i/nx,z=z0+1.6*r+(c-3.2*r)*j/nz;b.loft(y0,y1,{x,z,r,r,.1},{x,z,r*.8,r*.8,.1},trim(s));b.flare(x,z,y1-r*1.6,y1,r*.8,r*1.7,r*1.7,false,trim(s));}
        railing(x0,x1,y0,z0,z1);if(a>30&&c>30)great.garden(x0+3,x1-3,y0,z0+3,z0+c*.3);b.box(x0-.6,x1+.6,y1-.1,y1+.6,z0-.6,z1+.6,trim(s));
    }
    int age_[3]={0,1,4};      // the stones of this tower: foot, middle, top. Chosen once per tower, so each has a colour of its own
    void stones(){static const int low[5]={0,2,3,5,0},mid[6]={1,3,2,5,4,2},high[4]={4,1,5,2};age_[0]=low[int(d.of(0,4.999))];age_[1]=mid[int(d.of(0,5.999))];age_[2]=high[int(d.of(0,3.999))];}
    int old(double t)const{return age_[t<.30?0:t<.74?1:2];}
    // Rounded body: walls on n sides
    void round(double x,double z,double r0,double r1,double y0,double y1,int kind,int s,int n=12){
        const double r=(r0+r1)/2,ap=r*std::cos(M_PI/n),w=2*r*std::sin(M_PI/n),t=std::min(Deep,.3*r);b.drum(x,z,y0-.3,y1,ap-t+.2,ap-t+.2,stone(s));
        for(int i=0;i<n;++i){const double a=T_*i/n;const P out{std::cos(a),0,std::sin(a)};const double spin=std::atan2(-out.x,-out.z);const P along{std::cos(spin),0,-std::sin(spin)},from=P{x,0,z}+out*ap-along*(w/2);wall(from.x,from.z,spin,w,y0,y1,t,calm_&&i<n/3?-1:kind,s);}
        b.drum(x,z,y1-.5,y1+.1,r+1.2,r+1.2,trim(s));
    }
    static constexpr double T_=2*M_PI;
    // A bridge between two points at one height, with an arch under it and a garden on it
    void bridge(double xa,double za,double xc,double zc,double y,double wide){
        const double l=std::hypot(xc-xa,zc-za);if(l<4)return;const P at=b.at;const double yaw=b.yaw;b.at=at+b.turn({(xa+xc)/2,0,(za+zc)/2});b.yaw=yaw+std::atan2(-(zc-za),xc-xa);
        const double rise=std::min(l*.36,26.);b.arch(0,0,y-rise-1.6,y-.5,l/2+.5,wide/2,l/2-.3,rise,Kit::Round,Ashlar);b.box(-l/2-1,l/2+1,y-.5,y,-wide/2-.4,wide/2+.4,Pave);for(double z:{-wide/2-.4,wide/2+.05})b.box(-l/2,l/2,y,y+1.1,z,z+.35,Ashlar);if(wide>7&&l>14){b.box(-l/2+3,l/2-3,y,y+.6,-1.2,1.2,Ashlar);b.bed(-l/2+3.3,l/2-3.3,y+.62,-.9,.9,1.2,30,.6,.7);}
        b.at=at;b.yaw=yaw;
    }
    // A leaning buttress: drums of cut stone between darker rings, thinner towards the top, on a stepped foot
    void lean(P a,P c,double r,int m){const int n=std::max(4,int((c-a).size()/std::max(9.,r*4.5)));for(int i=0;i<n;++i){const double t=double(i)/n,t1=double(i+1)/n,q=r*(1-.45*t);const P A=a+(c-a)*t,C=a+(c-a)*t1,k=(C-A).unit();b.rod(A,C,q,m);b.rod(C-k*(q*.22),C+k*(q*.22),q*1.16,Granite);}
        for(int i=0;i<3;++i)b.box(a.x-r*(2.5-.45*i),a.x+r*(2.5-.45*i),a.y-3,a.y+r*.55*(i+1),a.z-r*(2.5-.45*i),a.z+r*(2.5-.45*i),i==1?Granite:m);}
    // Ground floor on the island: a battered base with arches, older than everything on it
    double base(double x0,double x1,double z0,double z1,double y,double high){
        const double a=x1-x0,c=z1-z0,o=std::min(6.,high*.35);b.loft(y-3,y+high*.45,{(x0+x1)/2,(z0+z1)/2,a/2+o,c/2+o,.05},{(x0+x1)/2,(z0+z1)/2,a/2+o*.35,c/2+o*.35,.05},Granite);const int quiet=calm_;calm_=0;group(x0,x1,z0,z1,y+high*.45,y+high,Arcade,0);calm_=quiet;return y+high;
    }
    void raise(int family,double x,double z,double w,double l,double y,double h){
        if(family==Windgate&&h<260){Dice q(uint64_t(h*131+w*17+l*7)+5);if(q.odds(.68)){static constexpr int other[4]={Sail,Cistern,Shafts,Mast};family=other[int(q.of(0,3.999))];}}      // two boxes on each other look alike everywhere: rare below 260 m
        const double x0=x-w/2,x1=x+w/2,z0=z-l/2,z1=z+l/2,top=y+h;const double foot=std::clamp(h*.06,5.,26.);stones();{Dice q(uint64_t(h*97+w*31+l*13)+family);calm_=h<70?0:1<<int(q.of(0,3.999));if(h>=70&&q.odds(.45))calm_|=1<<int(q.of(0,3.999));}      // own dice: nothing else moves
        if(family>=Families){more(family,x,z,w,l,y,h);calm_=0;return;}
        if(family==Windgate){
            const int n=std::clamp(int(std::lround(h/74)),2,11);const double gap=std::clamp(h*.022,4.5,15.);double q=base(x0+w*.06,x1-w*.06,z0+l*.06,z1-l*.06,y,foot);const double part=(top-q)*.94/n;const auto k=[](double t){return .88-.46*std::pow(t,1.25);};const int kind=int(d.of(0,3.999));
            for(int i=0;i<n;++i){const double t=(i+.0)/n,a=w*k(t)/2,c=l*k(t)/2;const int s=old(t);if(i){wind(x-a,x+a,z-c,z+c,q,q+gap,s);q+=gap;}const double e=q+part-(i?gap:0);const double a1=a*.965,c1=c*.965,mid=q+(e-q)*.55;if(e-q>40){group(x-a,x+a,z-c,z+c,q,mid,kind+i,s);group(x-a1,x+a1,z-c1,z+c1,mid,e,kind+i+1,s);}else group(x-a,x+a,z-c,z+c,q,e,kind+i,s);q=e;}
            const double a=w*k(1)/2,c=l*k(1)/2;for(int i:{-1,1})for(int j:{-1,1})lean({x+i*w*.60,y,z+j*l*.60},{x+i*w*k(.45)*.49,y+h*.44,z+j*l*k(.45)*.49},std::clamp(h*.0088,.8,5.6),age_[0]==0?Ashlar:stone(age_[0]));
            wind(x-a,x+a,z-c,z+c,q,top,4);b.loft(top+.5,top+h*.05,{x,z,a*.9,c*.9,.1},{x,z,a*.12,c*.12,.1},Copper);b.rod({x,top+h*.04,z},{x,top+h*.10,z},std::max(.25,h*.0016),Bronze);
        }else if(family==Sail){
            const int n=std::clamp(int(std::lround(h/(h>500?48.:24.))),3,40);const bool flip=d.odds(.5);double q=base(x0,x1,z0,z1,y,foot),last=w;const double part=(top-q)/n;const int kind=int(d.of(0,3.999));
            for(int i=0;i<n;++i){const double t=double(i)/n,s=1-.80*(1-std::sqrt(std::max(0.,1-t*t))),a=std::max(w*s,.2*w),c=l*(1-.22*t);const int st=old(t);const auto X=[&](double u){return flip?x1-u:x0+u;};const double e0=std::min(X(0),X(a)),e1=std::max(X(0),X(a));
                if(last-a>4){const double p0=std::min(X(a),X(last)),p1=std::max(X(a),X(last)),cz=l*(1-.22*std::max(0.,t-1./n))/2;if(p1-p0>7)great.garden(p0+1,p1-1,q,z-cz+1.5,z+cz-1.5);else b.bed(p0+.9,p1-.9,q+.12,z-cz+1.5,z+cz-1.5,.9,20,.6,.7,true);b.box(p0,p1,q,q+1.1,z-cz,z-cz+.35,Ashlar);b.box(p0,p1,q,q+1.1,z+cz-.35,z+cz,Ashlar);const double o=X(last);b.box(std::min(o,flip?o+.4:o-.4),std::max(o,flip?o+.4:o-.4),q,q+1.1,z-cz,z+cz,Ashlar);}
                group(e0,e1,z-c/2,z+c/2,q,q+part,i%4==3?Loggia:kind+i/3,st);last=a;q+=part;}
            const double o=std::clamp(w*.035,1.2,7.),sx=flip?x1:x0,to=flip?1:-1;for(int k:{-1,0,1}){const double c=z+k*l*.36;b.loft(y-2,top+h*.05*(1-.5*std::abs(k)),{sx+to*o*1.4,c,o*1.8,o*.7,.1},{sx+to*o*.1,z+k*l*.27,o*.7,o*.45,.1},Ashlar);}      // the spine: three ribs that lean in
            great.garden(std::min(sx,sx-to*last)+1,std::max(sx,sx-to*last)-1,top+.1,z-l*.36,z+l*.36);
        }else if(family==Cistern){
            const double R=std::min(w,l)/2;const int n=std::clamp(int(std::lround(h/50)),2,18);const auto r=[&](double t){return R*(.90-.40*std::sin(M_PI*.5*std::min(1.,t*1.12)));};double q=y+foot;const int k=std::max(8,int(R*T_/16));
            for(int i=0;i<k;++i){const double a=T_*(i+.5)/k;b.loft(y-3,q,{x+R*.98*std::cos(a),z+R*.98*std::sin(a),1.6+R*.02,1.6+R*.02,.5},{x+R*.86*std::cos(a),z+R*.86*std::sin(a),1.1+R*.015,1.1+R*.015,.5},Ashlar);}b.drum(x,z,y-3,q,R*.7,R*.7,Granite);b.drum(x,z,q-1.2,q,R*.98,R*.98,Ashlar);b.ring(x,z,q,q+1.1,R*.98,R*.98,.4,Ashlar);
            const double lift=std::clamp(h*.085,4.,60.),end=top-lift;const double part=(end-q)/n;const int kind=int(d.of(0,3.999));
            for(int i=0;i<n;++i){const double t0=double(i)/n,g=std::min(4.6,part*.2);const int s=old(t0);round(x,z,r(t0),r(t0+.7/n),q,q+part-g,kind+i,s);b.drum(x,z,q+part-g,q+part,r(t0)*.72,r(t0)*.72,stone(s));for(int j=0;j<12;++j){const double a=T_*(j+.5)/12,e=r(t0)*.9;b.rod({x+e*std::cos(a),q+part-g,z+e*std::sin(a)},{x+e*std::cos(a),q+part,z+e*std::sin(a)},std::max(.3,R*.012),trim(s));}
                const double e=r(t0)+std::max(1.8,R*.05);b.drum(x,z,q+part-g-.4,q+part-g,e,e,trim(s));b.ring(x,z,q+part-g,q+part-g+1.1,e,e,.3,Ashlar);b.drum(x,z,q+part-.5,q+part+.1,r(t0)*.98,r(t0)*.98,trim(s));q+=part;}
            const double e=r(1);b.flare(x,z,q,q+lift*.8,e*.55,R*1.02,R*1.02,false,Copper);b.ring(x,z,q+lift*.78,top,R*1.03,R*1.03,std::max(.8,R*.04),Copper);b.drum(x,z,q+lift*.7,q+lift*.86,R*.97,R*.97,Dark);for(int i=0;i<12;++i){const double a=T_*i/12;b.rod({x+e*.95*std::cos(a),q,z+e*.95*std::sin(a)},{x+R*.96*std::cos(a),q+lift*.75,z+R*.96*std::sin(a)},std::max(.3,R*.016),Bronze);}
        }else if(family==Shafts){
            const int n=h<70?3:4+int(d.of(0,2.999));static const double high[6]={1,.80,.63,.88,.47,.34};struct One{double x,z,a,c,h;};std::vector<One> one;const double q=base(x0,x1,z0,z1,y,foot*.8),turn=d.of(0,T_);const double size=n<=4?.40:.33;
            great.garden(x0+2,x1-2,q+.1,z0+2,z1-2);railing(x0,x1,q,z0,z1);
            for(int i=0;i<n;++i){const double a=turn+T_*i/n,k=d.of(.86,1.12)*size,m=d.of(.86,1.12)*size;const One o{x+w*(.5-k/2)*std::cos(a)*.98,z+l*(.5-m/2)*std::sin(a)*.98,w*k,l*m,(top-q)*high[i]*(i?d.of(.92,1.06):1)};one.push_back(o);
                const int s=i==0?4:int(d.of(0,Stones-.001)),kind=int(d.of(0,3.999)),parts=std::clamp(int(std::lround(o.h/70)),1,14);double e=q;for(int j=0;j<parts;++j){const double t=1-.20*double(j)/parts,p=o.h/parts;group(o.x-o.a*t/2,o.x+o.a*t/2,o.z-o.c*t/2,o.z+o.c*t/2,e,e+p,kind+j/2,j*3>parts*2&&d.odds(.6)?4:s);e+=p;}
                const double ta=o.a*.8/2,tc=o.c*.8/2;if(ta>9&&tc>9){great.garden(o.x-ta+1,o.x+ta-1,e+.1,o.z-tc+1,o.z+tc-1);railing(o.x-ta,o.x+ta,e,o.z-tc,o.z+tc);}if(i%2==0){const double r=std::min(ta,tc)*.5;b.drum(o.x,o.z,e,e+r*.9,r,r,White);b.dome(o.x,o.z,e+r*.9,e+r*1.9,r*1.06,r,std::max(.3,r*.06),Copper);}}
            for(int i=0;i<n;++i){const One &p=one[size_t(i)],&o=one[size_t((i+1)%n)];const double lim=std::min(p.h,o.h);for(double v=lim*d.of(.22,.34);v<lim*.93;v+=std::max(34.,lim*d.of(.2,.34)))bridge(p.x,p.z,o.x,o.z,q+v,std::clamp(std::min(p.a,o.a)*.3,3.6,14.));}
        }else{
            const double cw=std::max(8.,w*.27),cl=std::max(8.,l*.27);double q=base(x-w*.38,x+w*.38,z-l*.38,z+l*.38,y,foot*.8);const int n=std::clamp(int(std::lround(h/34)),2,26);const double step=(top-q)*.94/n;group(x-cw/2,x+cw/2,z-cl/2,z+cl/2,q,top,Storm,0);
            for(int i=0;i<n;++i){const double t=(i+.5)/n,k=(.96-.50*t)*d.of(.84,1.04),a=w*k/2,c=l*k/2,ox=(w/2-a)*d.of(-.9,.9),oz=(l/2-c)*d.of(-.9,.9),h_=q+step*(i+.3),r=std::clamp(step*.02,.3,1.);const int s=t<.4?int(d.of(1,2.999)):4;
                b.box(x+ox-a,x+ox+a,h_-.9,h_,z+oz-c,z+oz+c,Timber);b.box(x+ox-a-.3,x+ox+a+.3,h_-1.5,h_-.8,z+oz-c-.3,z+oz+c+.3,trim(s));railing(x+ox-a,x+ox+a,h_,z+oz-c,z+oz+c);
                const double tall=std::min(step*.42,16.)*d.of(.7,1.1),e=d.of(.52,.72);const int side=i%4;const double a0=side==0?-a:side==1?a-2*a*e:-a*e,a1=a0+2*a*e,c0=side==2?-c:side==3?c-2*c*e:-c*e,c1=c0+2*c*e;group(x+ox+a0+1.6,x+ox+a1-1.6,z+oz+c0+1.6,z+oz+c1-1.6,h_,h_+tall,d.odds(.5)?Loggia:Fins,s);
                if(std::min(a,c)>16){const bool lx=side<2;if(lx){const double p0=side==0?x+ox+a1+1:x+ox-a+1.5,p1=side==0?x+ox+a-1.5:x+ox+a0-1;if(p1-p0>5)great.garden(p0,p1,h_,z+oz-c+1.5,z+oz+c-1.5);}else{const double p0=side==2?z+oz+c1+1:z+oz-c+1.5,p1=side==2?z+oz+c-1.5:z+oz+c0-1;if(p1-p0>5)great.garden(x+ox-a+1.5,x+ox+a-1.5,h_,p0,p1);}}
                for(int u:{-1,1})for(int v:{-1,1})b.rod({x+ox+u*(a-.4),h_-.6,z+oz+v*(c-.4)},{x+u*cw*.48,h_+step*.62,z+v*cl*.48},r*.45,Bronze);
                for(int u:{-1,1})if(d.odds(.8)){const P A{x+u*cw*.5,h_+step*.60,z},E{x+ox+u*(a+w*.06),h_+step*.26,z+oz};const P e_=(b.turn(E)-b.turn(A)),dir=e_.unit(),side_=b.turn({0,0,1});Solid& c_=b.put(Box,(A+E)*.5,{e_.size()/2,.05,c*.72},Cloth);c_.u=dir;c_.w=(side_-dir*side_.dot(dir)).unit();c_.v=c_.w.cross(c_.u);b.rod(E-P{0,0,c*.75},E+P{0,0,c*.75},r*.4,Timber);for(int v:{-1,1})b.rod(E+P{0,0,v*c*.72},{x+ox+u*(a-.4),h_,z+oz+v*c*.72},r*.3,Dark);}}
            b.rod({x,top,z},{x,top+h*.12,z},std::max(.3,h*.003),Bronze);b.box(x-cw*.7,x+cw*.7,top-.6,top+.2,z-cl*.7,z+cl*.7,Ashlar);railing(x-cw*.7,x+cw*.7,top+.2,z-cl*.7,z+cl*.7);
        }
        calm_=0;
    }
    template<class F> void turned(double x,double z,double yaw_,const F& f){const P at=b.at;const double yaw=b.yaw;b.at=at+b.turn({x,0,z});b.yaw=yaw+yaw_;f();b.at=at;b.yaw=yaw;}
    // A roof that is lived on: a garden behind a parapet
    void green(double x0,double x1,double y,double z0,double z1){if(x1-x0>6&&z1-z0>6)great.garden(x0+1,x1-1,y+.1,z0+1,z1-1);railing(x0,x1,y,z0,z1);}
    //   Twist     wind:   every storey group a little turned, so the storm finds no edge to pull at; garden storeys between
    //   Lattice   weight: a net of bars carries, houses stand inside it, a garden ring at every knot
    //   Bundle    time:   seven round towers grown together, each from another century, each with its own top
    //   Frame     view:   two broad houses that carry a third across; the harbour shows through
    //   Crescent  sun:    a bent wall of houses round a warm court, highest in the middle, stepping down to both ends
    //   Steps     soil:   a hill of terraces, a garden on every one
    void more(int family,double x,double z,double w,double l,double y,double h){
        const double top=y+h,foot=std::clamp(h*.05,5.,24.);const int kind=int(d.of(0,3.999));const int quiet=calm_;
        if(family==Twist){
            const double a=w*.36,c=l*.36;double q=base(x-a*1.12,x+a*1.12,z-c*1.12,z+c*1.12,y,foot);const int n=std::clamp(int(std::lround(h/34)),3,48),belt=std::max(4,n/5);const double part=(top-q)/n,all=(d.odds(.5)?1:-1)*d.of(1.1,2.3)*std::clamp(h/500,.5,1.25);
            for(int i=0;i<n;++i){const double t=double(i)/n,k=1-.36*t*t,A=a*k,C=c*k;turned(x,z,all*t,[&]{if(i%belt==belt-1)wind(-A,A,-C,C,q,q+std::min(part,14.),age_[2]);else{calm_=quiet;group(-A,A,-C,C,q,q+part,kind+i/belt,old(t));}if(i%belt==belt-1&&part>18)group(-A*.96,A*.96,-C*.96,C*.96,q+14,q+part,kind,old(t));});q+=part;}
            turned(x,z,all,[&]{const double A=a*.64,C=c*.64;green(-A,A,q,-C,C);for(int i:{-1,1})b.loft(q,q+h*.05,{i*A*.8,0,A*.10,C*.8,.1},{i*A*.55,0,A*.04,C*.4,.1},Copper);});
        }else if(family==Lattice){
            const double R=std::min(w,l)/2;const auto r=[&](double t){return R*(1-.46*std::sin(M_PI*.5*std::min(1.,t*1.15))+.10*std::max(0.,t-.8)*5);};const double lev=std::clamp(R*.92,20.,110.);const int n=std::max(3,int(std::lround(h/lev))),m=R>70?12:8;const double part=h/n,bar=std::clamp(h*.0062,.7,7.);
            const auto knot=[&](int i,int j){const double a=T_*(i+.5*(j%2))/m,q=r(double(j)/n);return P{x+q*std::cos(a),y+part*j,z+q*std::sin(a)};};
            for(int j=0;j<n;++j){const double t=double(j)/n;for(int i=0;i<m;++i){const P p=knot(i,j);for(int s:{0,1})b.rod(p,knot(i+(j%2?s:s-1)+0,j+1),bar*(1-.4*t),White);}
                const double in=std::min(r(t),r(double(j+1)/n))*.60,e=y+part*j;calm_=quiet;group(x-in,x+in,z-in,z+in,e,e+part*(j%3==2?.80:.97),kind+j/2,old(t));
                if(j){const double q=r(t);b.drum(x,z,e-1.2,e,q*1.01,q*1.01,trim(age_[0]));b.ring(x,z,e,e+1.1,q*1.01,q*1.01,.3,White);b.ring(x,z,e,e+.6,q*.96,q*.96,std::max(2.,q*.10),SeaGarden);for(int i=0;i<m;++i){const double a=T_*(i+.5)/m,g=q*.80;turned(x+g*std::cos(a),z+g*std::sin(a),-a,[&]{b.box(-q*.08,q*.08,e,e+.7,-q*.14,q*.14,Granite);b.bed(-q*.07,q*.07,e+.72,-q*.13,q*.13,1.2,20,.6,.7);});}}}
            const double q=r(1);b.drum(x,z,top-1.2,top,q,q,trim(age_[0]));b.dome(x,z,top,top+q*.62,q*.72,q*.62,std::max(.4,q*.03),Copper);b.ring(x,z,top,top+1.4,q,q,.5,White);
        }else if(family==Bundle){
            const double r=std::min(w,l)*.185;static const double high[7]={1,.86,.52,.70,.38,.78,.60};const double turn=d.of(0,T_);b.drum(x,z,y-3,y+foot,std::min(w,l)*.5,std::min(w,l)*.5,Granite);b.ring(x,z,y+foot,y+foot+1.1,std::min(w,l)*.5,std::min(w,l)*.5,.4,Ashlar);
            for(int i=0;i<7;++i){const double a=turn+T_*(i-1)/6,X=x+(i?2*r*.95*std::cos(a):0),Z=z+(i?2*r*.95*std::sin(a):0),H=(h-foot)*high[i]*(i?d.of(.92,1.08):1);const int n=std::clamp(int(std::lround(H/62)),1,30),s=i%3==0?age_[1]:i%3==1?age_[2]:age_[0];double q=y+foot;const double part=H/n;calm_=i%2?quiet:0;
                for(int j=0;j<n;++j){const double t=double(j)/n;round(X,Z,r*(1-.10*t),r*(1-.10*t),q,q+part*(j%4==3?.86:1),kind+i+j/3,s,8);if(j%4==3)b.drum(X,Z,q+part*.86,q+part,r*.62,r*.62,stone(s));q+=part;}
                if(i%3==0)b.dome(X,Z,q,q+r*.8,r*.86,r*.8,std::max(.3,r*.05),Copper);else if(i%3==1){b.drum(X,Z,q,q+.7,r*.8,r*.8,SeaGarden);b.bed(X-r*.5,X+r*.5,q+.72,Z-r*.5,Z+r*.5,1.4,30,.6,.7);b.ring(X,Z,q,q+1.2,r*.95,r*.95,.35,Ashlar);}else{b.flare(X,Z,q,q+r*.7,r*.5,r*1.12,r*1.12,false,White);b.ring(X,Z,q+r*.7,q+r*.7+1.2,r*1.1,r*1.1,.4,White);}}
        }else if(family==Frame){
            const double leg=w*.27,c=l*.40,beam=std::clamp(h*.17,14.,150.);double q=y;for(int s:{-1,1}){q=base(x+(s<0?-w/2:w/2-leg),x+(s<0?-w/2+leg:w/2),z-c,z+c,y,foot);}const int n=std::clamp(int(std::lround((h-beam)/70)),1,24);const double q0=q,part=(top-beam-q)/n;
            for(int s:{-1,1}){q=q0;for(int i=0;i<n;++i){const double t=double(i)/n,k=1-.10*t,m=s<0?x-w/2+leg/2:x+w/2-leg/2;calm_=s<0?4|(quiet&1):2|(quiet&8);group(m-leg*k/2,m+leg*k/2,z-c*k,z+c*k,q,q+part*(i%4==3?.86:1),kind+i/3,s<0?old(t):old(std::min(1.,t+.3)));if(i%4==3)wind(m-leg*k/2,m+leg*k/2,z-c*k,z+c*k,q+part*.86,q+part,1);q+=part;}}
            calm_=0;const int parts=std::max(1,int(std::lround(beam/50)));for(int i=0;i<parts;++i){const double o=i%2?w*.035:0;group(x-w/2-o,x+w/2+o,z-c*(1+.12*(i%2)),z+c*(1+.12*(i%2)),top-beam+beam*i/parts,top-beam+beam*(i+1)/parts,i%2?Fins:Loggia,age_[2]);}
            green(x-w/2,x+w/2,top,z-c,z+c);const double half=w/2-leg;for(double t:{.30,.56})if(h>240)bridge(x-half-2,z,x+half+2,z,y+h*t,std::clamp(l*.18,6.,34.));for(int s:{-1,1})b.arch(x,z+s*c*.55,top-beam-half*.55,top-beam+.5,half+1,std::max(1.5,c*.12),half*.98,half*.5,Kit::Round,stone(age_[1]));
        }else if(family==Crescent){
            const int m=9;const double open=d.of(2.5,3.5),R=std::min(w,l)*.46,thick=R*.46,step=open/m,face=2*(R)*std::tan(step/2)*1.01,lean=d.of(-.22,.22);b.drum(x,z,y-3,y+foot*.6,R+thick*.6,R+thick*.6,Granite);b.ring(x,z,y+foot*.6,y+foot*.6+1.1,R+thick*.6,R+thick*.6,.4,Ashlar);{const double e=(R-thick)*.62;great.garden(x-e,x+e,y+foot*.6+.1,z-e,z+e);}
            for(int i=0;i<m;++i){const double u=(i-(m-1)*.5)/((m-1)*.5),a=u*open/2,H=(h-foot*.6)*(1-.62*std::pow(std::abs(u-lean),1.5))*(1-.05*(i%2));turned(x+R*std::cos(a),z+R*std::sin(a),M_PI/2-a,[&]{double q=y+foot*.6;const int n=std::clamp(int(std::lround(H/58)),1,34);const double part=H/n;for(int j=0;j<n;++j){const double t=double(j)/n,c=thick*.5*(1-.42*t);calm_=8|(i%3==1?2:0);group(-face/2,face/2,-thick*.5,-thick*.5+2*c,q,q+part,j%5==4?int(Loggia):kind+i/3,old(t));q+=part;}
                    const double c=thick*.5*.6;green(-face/2,face/2,q,-thick*.5,-thick*.5+2*c);});}
        }else{
            const int n=std::clamp(int(std::lround(h/(h>500?62.:h>200?34.:18.))),4,26);double q=base(x-w/2,x+w/2,z-l/2,z+l/2,y,foot),ox=x,oz=z,A=w/2,C=l/2;const double part=(top-q)/n,sx=d.of(-.5,.5),sz=d.of(-.5,.5);
            for(int i=0;i<n;++i){const double t=double(i)/n,t1=double(i+1)/n,k=1-.80*std::pow(t1,.72),na=std::max(w/2*k,w*.10),nc=std::max(l/2*k,l*.10);calm_=i%3==2?quiet:0;group(ox-A,ox+A,oz-C,oz+C,q,q+part,i%3==1?int(Loggia):kind+i/4,old(t));q+=part;const double nx=ox+(A-na)*sx,nz=oz+(C-nc)*sz;railing(ox-A,ox+A,q,oz-C,oz+C);
                if(i+1<n){const double g[4][4]={{ox-A,ox+A,oz-C,nz-nc},{ox-A,ox+A,nz+nc,oz+C},{ox-A,nx-na,nz-nc,nz+nc},{nx+na,ox+A,nz-nc,nz+nc}};for(const auto& e:g)if(e[1]-e[0]>4&&e[3]-e[2]>4)great.garden(e[0]+.7,e[1]-.7,q+.1,e[2]+.7,e[3]-.7);}else green(ox-A,ox+A,q,oz-C,oz+C);ox=nx;oz=nz;A=na;C=nc;}
            b.rod({ox,q,oz},{ox,q+h*.07,oz},std::max(.3,h*.002),Bronze);
        }
        calm_=0;
    }
    // Summits: one stands in the middle of every cluster. Forms that only this place has.
    enum Giant {Twin,Hollow,Leaning,Needle,Slope,Bowl,Giants};
    void giant(int kind,double y){
        if(kind==Needle)return raise(Windgate,0,0,205,180,y,1900);
        if(kind==Slope)return raise(Sail,0,0,230,170,y,1450);
        if(kind==Bowl)return raise(Cistern,0,0,215,215,y,1050);
        stones();
        if(kind==Twin){                                              // two houses of different age that lean on each other through inhabited arches
            const double high[2]={1320,960};const auto size=[](double t){return 1-.34*t;};
            for(int k=0;k<2;++k){const double c=k?92:-92,H=high[k];double q=base(c-44,c+44,-54,54,y,24);const int n=int(H/92);const double p=(y+H-q)/n;calm_=k?2|8:4|8;for(int i=0;i<n;++i){const double t=double(i)/n,a=42*size(t),e=52*size(t);group(c-a,c+a,-e,e,q,q+p,k+i/3,old(t));q+=p;}
                const double a=42*size(1),e=52*size(1);great.garden(c-a+1,c+a-1,q+.1,-e+1,e-1);railing(c-a,c+a,q,-e,e);b.loft(q,q+H*.05,{c,0,a*.5,e*.5,.1},{c,0,a*.1,e*.1,.1},Copper);}
            calm_=0;const double at_[4]={150,370,610,850};for(int j=0;j<4;++j){const double h=y+at_[j],r=42*size(at_[j]/960);bridge(-92+r-6,0,92-r+6,0,h,30);const double a=92-r+2;group(-a,a,-11,11,h+.05,h+(j%2?16:28),j%2?Loggia:Arcade,j<2?1:4);}
        }else if(kind==Hollow){                                      // a tower without a middle: ten thin houses round a shaft of air, tied by ring streets on arches; the wind and the view go through
            const int n=10;const double H=1480;Dice q(4242);double own[n];for(double& o:own)o=H*q.of(.66,.93);own[3]=H;own[4]=H*.97;const auto ring=[&](double h){return 128-34*sat_((h)/H);};
            b.ring(0,0,y-3,y+16,152,152,50,Granite);
            for(int i=0;i<n;++i){const double a=T_*i/n;const P at=b.at;const double yaw=b.yaw;double e=y+16;const int s=i%3==0?age_[0]:i%3==1?age_[1]:4,parts=int(own[i]/74);const double p=(own[i]-16)/parts;
                for(int j=0;j<parts;++j){const double R=ring(e-y),w=18-5.*j/parts;b.at=at+b.turn({R*std::cos(a),0,R*std::sin(a)});b.yaw=yaw-a;calm_=i%2?1|8:2;group(-w,w,-w,w,e,e+p,i+j/4,j*4>parts*3?4:s);b.at=at;b.yaw=yaw;e+=p;}
                const double R=ring(e-y);b.dome(R*std::cos(a),R*std::sin(a),e,e+11,11,11,.5,Copper);}
            calm_=0;for(int j=1;j<9;++j){const double h=y+16+j*146.,R=ring(h-y);for(int i=0;i<n;++i){const int k=(i+1)%n;if(std::min(own[i],own[k])<h-y+4)continue;const double a=T_*i/n,c=T_*k/n;bridge(R*std::cos(a),R*std::sin(a),R*std::cos(c),R*std::sin(c),h,20);}}
        }else{                                                       // a mast that leans into the wind and is held by its own stays; decks with houses hang on it
            const double H=1420;const P a{-84,y,0},c{96,y+H,0};lean(a,c,25,Ashlar);const int n=17;const auto on=[&](double t){return a+(c-a)*t;};
            for(int i=0;i<n;++i){const double t=.09+.87*std::pow((i+.5)/n,.92),r=25*(1-.45*t),w=r+mix_(52,16,t)*(i%3==1?.62:1),l=r+mix_(58,18,t)*(i%4==2?.6:1);const P m=on(t);const double tall=i%5==0?52:i%2?24:34;calm_=1<<(i%4);
                b.box(m.x-w,m.x+w,m.y-2.4,m.y,-l,l,trim(1));railing(m.x-w,m.x+w,m.y,-l,l);group(m.x-w*.74,m.x+w*.74,-l*.8,l*.42,m.y,m.y+tall,i%2?Loggia:Fins,t<.35?1:4);great.garden(m.x-w*.9,m.x+w*.9,m.y+.05,l*.5,l*.94);
                for(int u:{-1,1})for(int v:{-1,1})b.rod({m.x+u*(w-1),m.y-1,v*(l-1)},on(std::min(1.,t+.05)),.9,Bronze);}
            calm_=0;for(int k=0;k<5;++k)for(int v:{-1,1})b.rod(on(.98-.17*k),{-176.+7*k,y+2,v*(66.+22*k)},2.3-.25*k,Dark);b.rod(c,c+P{22,120,0},2.6,Bronze);
            for(int v:{-1,1})b.loft(y-3,y+30,{-160,v*110.,22,58,.1},{-166,v*110.,14,50,.1},Granite);
        }
    }
    static double sat_(double v){return std::clamp(v,0.,1.);}
    static double mix_(double a,double c,double t){return a+(c-a)*t;}
};
}
