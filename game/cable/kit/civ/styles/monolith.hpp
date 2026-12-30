#pragma once
// 1. MONOLITH BUILDERS. Carried by mass. A body is a leaning shell of cast pieces 3 m thick round a core; openings are the GAPS between pieces, never holes
// cut for a window. All joints of a face run towards one point high above it, so the body leans on itself. Ends flat and heavy, at several heights.
// Ground: long bodies lie along the slope on their own foundation; where the ground falls away under one end it stands on two unequal arches.
#include "common.hpp"
namespace civ::styles {
struct Mono {
    Site& s;Library& l;Dice& d;int win[3],loggia,blank,door,stair,vane;
    static constexpr double T=3;                                  // thickness of the shell
    explicit Mono(Site& s_):s(s_),l(s_.kit.lib),d(s_.d){
        static std::map<HouseKit*,std::array<int,8>> made;auto& m=made[&s.kit];
        if(!m[0]){
            Build b;Dice q(71);
            // Three storey pieces 4 x 4 m for the back of a gap: a slot 1.1 m deep with a stone sill, a bronze frame and a real room behind.
            for(int v=0;v<3;++v){
                const double hw=v==0?.55:v==1?1.25:.38,lo=v==2?1.5:.8,hi=v==1?2.9:3.1;b.box(-2,-hw,0,4,0,2.6,Sand);b.box(hw,2,0,4,0,2.6,Sand);b.box(-hw,hw,0,lo,0,2.6,Sand);b.box(-hw,hw,hi,4,0,2.6,Sand);
                b.loft(lo-.02,lo+.10,{0,.46,hw+.10,.56,0},{0,.50,hw+.10,.52,0},Granite);for(int e:{-1,1})b.box(e*hw-.05,e*hw+.05,lo+.1,hi,1.02,1.14,Bronze);b.box(-hw,hw,hi-.07,hi,1.02,1.14,Bronze);b.box(-hw,hw,lo+.1,lo+.16,1.02,1.14,Bronze);if(v==1)b.box(-.03,.03,lo+.16,hi-.07,1.0,1.12,Bronze);
                if(v==1){glass(b,-hw+.05,-.03,lo+.16,hi-.07,1.08,1,Rooms::Living,-1.7,3.4,.35);glass(b,.03,hw-.05,lo+.16,hi-.07,1.08,1,Rooms::Living,-1.7,3.4,.35);}else glass(b,-hw+.05,hw-.05,lo+.16,hi-.07,1.08,1,v?Rooms::Sleep:Rooms::Study,-1.7,3.4,.35);
                win[v]=l.f.add(b.take());}
            // An open gallery 4 m wide: floor, parapet as thick as an arm is long, deep shade, a door and a lamp at the back.
            b.box(-2,2,-.45,0,0,5.2,Sand);b.loft(0,1.02,{0,.24,2,.24,0},{0,.28,2,.18,0},Sand);b.box(-2,2,0,4,4.6,5.2,Sand);b.box(-.75,.75,.12,2.5,4.56,4.62,Dark);b.box(-.62,.62,.14,2.42,4.50,4.57,Timber);b.box(-.02,.02,.14,2.42,4.48,4.5,Dark);lampAt(b,{1.35,2.35,4.6},.35);loggia=l.f.add(b.take());
            // Blank piece with one weep pipe and its cover.
            b.box(-2,2,0,4,.3,2.6,Sand);b.rod({.9,3.5,-.15},{.9,3.55,.4},.07,Dark);b.box(.6,1.2,3.30,3.36,.12,.4,Granite);blank=l.f.add(b.take());
            // Portal 5 m wide, 9 m high: a pivoting slab of bronze and timber stands ajar; a small everyday door in it; two lamps; a worn threshold.
            for(int e:{-1,1})b.loft(0,9,{e*3.1,1.4,.95,1.5,0},{e*2.8,1.6,.75,1.3,0},Sand);b.box(-3.6,3.6,9,10.4,.2,3,Sand);b.box(-2.2,2.2,-.2,.02,-.9,3,Granite);b.box(-2.2,2.2,0,9,2.9,3.1,Dark);
            {Solid& p=b.put(Box,{-.55,4.45,1.7},{1.55,4.35,.11},Bronze,.42);(void)p;for(int i=0;i<5;++i)b.put(Box,{-.55,1.2+1.75*i,1.7},{1.57,.06,.15},Dark,.42);b.put(Box,{-.95,1.15,1.52},{.46,1.05,.05},Timber,.42);b.put(Oval,{-.62,1.05,1.33},{.05,.05,.05},Bronze);}
            for(int e:{-1,1})lampAt(b,{e*2.95,3.1,.1},.45,.12);door=l.f.add(b.take());
            // Outside stair of single slabs held in the wall, 4 m high, with a solid rail of stone.
            for(int i=0;i<24;++i)b.box(-3.6+.3*i,-3.6+.3*i+.32,i/6.-.02,i/6.+.15,-1.5,.2,Granite);{const P a{-3.6,.55,-1.5},c{3.6,4.55,-1.5};const P u=(c-a).unit();Solid& w=b.put(Box,(a+c)*.5,{(c-a).size()/2,.46,.09},Sand);w.u=u;w.v=P{-u.y,u.x,0};w.w={0,0,1};}stair=l.f.add(b.take());
            // Wind tower 3 m square, 1 high unit = 1 m, scaled: four slots at its head.
            b.loft(0,.74,{0,0,1.6,1.6,0},{0,0,1.35,1.35,0},Sand);for(int i:{-1,1})for(int k:{-1,1})b.box(i*1.1-.25,i*1.1+.25,.74,.95,k*1.1-.25,k*1.1+.25,Sand);b.box(-.08,.08,.74,.95,-1.3,1.3,Dark);b.box(-1.3,1.3,.74,.95,-.08,.08,Dark);b.loft(.95,1,{0,0,1.5,1.5,0},{0,0,1.45,1.45,0},Sand);vane=l.f.add(b.take());
            m={win[0],win[1],win[2],loggia,blank,door,stair,vane};
        }
        win[0]=m[0];win[1]=m[1];win[2]=m[2];loggia=m[3];blank=m[4];door=m[5];stair=m[6];vane=m[7];
    }
    struct Body {double X,Z,H,lean,foot;double x(double y)const{return X-lean*std::max(0.,y);}double z(double y)const{return Z-lean*std::max(0.,y);}};      // half sizes at the sill; leans in by `lean` per metre
    // One piece of the shell on the front of b's frame: u0..u1 of the half width, y0..y1; out: how far it stands proud.
    static void piece(Build& b,const Body& q,double u0,double u1,double y0,double y1,double out,int m=Sand,double thick=T){
        const auto sec=[&](double y){const double X=q.x(y),f=-q.z(y)-out;return Sec{(u0+u1)/2*X,f+(thick+out)/2,(u1-u0)/2*X-.02,(thick+out)/2,.05};};b.loft(y0,y1,sec(y0),sec(y1),m);
    }
    // One face: uneven widths, a few gaps with storeys at their back, one level slit along it where the body is long. live: 0 blind, 1 usual, 2 the main side.
    void face(Build& b,const Body& q,int live,bool gate){
        const double W=2*q.X;std::vector<double> u{-1};std::vector<int> open;double at=-1;const double corner=std::min(.36,(T+2.2)/q.X*1.1);
        const auto add=[&](double w,int o){at=std::min(1.,at+w);u.push_back(at);open.push_back(o);};add(corner,0);
        while(at<1-corner-.02){const double left=1-corner-at;const bool gap=live&&W>13&&d.odds(live==2?.52:.34)&&!open.back();double w=(gap?(d.odds(.7)?4.:8.):d.of(.55,1.5)*std::clamp(.16*W,5.,17.))/q.X;if(left-w<3/q.X)w=left;add(w,gap&&w*q.X>3.4&&w*q.X<9.2);}
        add(1-at,0);
        const double slit=live&&q.H>17&&W>34&&d.odds(live==2?.85:.45)?std::floor(d.of(.42,.72)*q.H/4)*4:-1;int middle=-1;if(gate){double best=9;for(size_t i=1;i+1<open.size();++i){const double c=std::abs((u[i]+u[i+1])/2+.12);if(c<best)best=c,middle=int(i);}}
        for(size_t i=0;i<open.size();++i){
            const double a=u[i],e=u[i+1];const bool g=int(i)==middle;
            if(open[i]&&!g){                                          // the gap: storeys at its back, stepping in with the lean
                const int n=std::max(1,int((q.H-1.5)/4)),k=std::max(1,int(std::lround((e-a)*q.X/4)));const int kind=int(d.of(0,2.99));
                for(int j=0;j<n;++j){const double y=4.*j,X=q.x(y+4),z=-q.z(y)+1.25;for(int c=0;c<k;++c){const double w=(e-a)*X/k;const int part=d.odds(.12)?blank:d.odds(.2)?loggia:win[d.odds(.8)?kind:int(d.of(0,2.99))];b.place(part,{a*X+w*(c+.5),y,z+(part==loggia?.4:0)},0,w/4*1.03,1,1,unsigned(d.next()));}}
                piece(b,q,a,e,q.foot,0,-.35);piece(b,q,a,e,4.*n,q.H,d.of(-.5,.1));continue;}
            const double own=d.of(-.10,.22)+(i==0||i+1==open.size()?.25:0);double y=g?10.4:q.foot;
            if(g){piece(b,q,a,e,q.foot,-.05,.1);const double c=(a+e)/2*q.x(5);b.place(door,{c,0,-q.z(0)-.5});const double X=q.x(0),r=3.55/X,m=(a+e)/2;if(m-r>a)piece(b,q,a,m-r,0,10.4,own);if(m+r<e)piece(b,q,m+r,e,0,10.4,own);}
            while(y<q.H-.5){                                          // lifts, each cast a little out of line with the last
                double t=std::min(q.H,y<0?d.of(2,5):y+d.of(4.5,10));if(q.H-t<2.5)t=q.H;const double o=own+d.of(-.05,.05);const bool cutBy=slit>0&&i>0&&i+1<open.size();
                if(cutBy&&y<slit+3.2&&t>slit){if(slit>y+.3)piece(b,q,a,e,y,slit,o);const double X=q.x(slit+3);const int k=std::max(1,int(std::lround((e-a)*X/4)));for(int c=0;c<k;++c){const double w=(e-a)*X/k;b.place(loggia,{a*X+w*(c+.5),slit+.02,-q.z(slit)+.15},0,w/4*1.02,.8,.55,unsigned(d.next()));}y=slit+3.2;continue;}
                piece(b,q,a,e,y,t-.03,o);y=t;}
        }
        if(live&&W>30&&q.H>12&&d.odds(.45)){const double x=d.of(-.4,.5)*q.X;const int n=1+int(d.of(0,1.99));for(int j=0;j<n;++j)b.place(stair,{x+(j%2?.0:.0),4.*j,-q.z(4.*j)-.35},j%2?M_PI*0:0,1,1,1);}
    }
    // Core, four faces, roof. The core fills everything behind the shell.
    void shell(Build& b,const Body& q,const std::array<int,4>& live,bool gate){
        const double t=T-.05;b.loft(q.foot,q.H-1.1,{0,0,q.X-t,q.Z-t,0},{0,0,q.x(q.H-1.1)-t,q.z(q.H-1.1)-t,0},Sand);const double yaw=b.yaw;
        for(int k=0;k<4;++k){b.yaw=yaw+k*M_PI/2;Body f=q;if(k%2)std::swap(f.X,f.Z);face(b,f,live[size_t(k)],gate&&k==0);}b.yaw=yaw;roof(b,q);
    }
    void roof(Build& b,const Body& q){
        const double X=q.x(q.H)-T+.1,Z=q.z(q.H)-T+.1;b.box(-X,X,q.H-1.12,q.H-1.0,-Z,Z,Slab);if(X<4||Z<3)return;const double c=d.of(-.4,.3)*X;b.box(c-X*.3,c+X*.3,q.H-1,q.H-.3,-Z*.55,-Z*.1,Ashlar);b.bed(c-X*.3+.35,c+X*.3-.35,q.H-.28,-Z*.55+.35,-Z*.1-.35,.6,30,.3,.4);
        for(int i=0;i<1+int(X/22);++i)if(d.odds(.75)){const double x=d.of(-.8,.8)*X,h=d.of(5,9)+.12*q.H;b.place(vane,{x,q.H-1.1,d.of(.1,.6)*Z},0,1,h,1);}
    }
    double foot(P at,double spin,double X,double Z)const{return s.under(at,spin,X,Z)[0]-at.y-3;}
    P place(double x,double z,double spin,double Z)const{return s.base(x,z,spin,Z);}
    // ---- the forms
    void bar(double x,double z,double spin,double X,double Z,double H,double lean){      // the lying slab
        Build b;const P at=place(x,z,spin,Z);const Body q{X,Z,H,lean,foot(at,spin,X,Z)};shell(b,q,{2,1,1,1},true);
        if(H>18&&X>20&&d.odds(.6)){const double t=q.x(H)*d.of(.35,.6),g=(q.x(H)-t)*d.of(-.9,.9),h=d.of(.3,.6)*H;const P was=b.at;b.at=b.at+b.turn({g,H-1.2,q.z(H)*.12});shell(b,{t,q.z(H)*.72,h,lean*1.2,-.5},{2,1,0,1},false);b.at=was;}      // filled up later by a second body
        s.stand(b,"bar",at,spin,X,Z,H);
    }
    void court(double x,double z,double spin,double X,double Z,double H){                 // the usual house: four thick wings round a court, one wind tower
        Build b;const P at=place(x,z,spin,Z);const double f=foot(at,spin,X,Z),w=d.of(5.5,7.);const Body q{X,Z,H,.1,f};const double yaw=b.yaw;
        for(int k=0;k<4;++k){b.yaw=yaw+k*M_PI/2;Body g=q;if(k%2)std::swap(g.X,g.Z);const double h=H*(k==0?.82:k==2?1.18:1);g.H=h;const double Zk=g.Z;const Body wing{g.X,w/2,h,.1,f};const P was=b.at;b.at=was+b.turn({0,0,-Zk+w/2});b.loft(f,h-.6,{0,0,g.X-1.7,w/2-1.4,0},{0,0,g.x(h)-1.7,w/2-1.5,0},Sand);small(b,wing,k==0);b.box(-g.x(h)+1,g.x(h)-1,h-.62,h-.55,-w/2+1.3,w/2-1,Slab);b.at=was;}
        b.yaw=yaw;b.box(-X+3,X-3,-.3,0,-Z+3,Z-3,Slab);b.drum(0,0,-.1,.5,1.3,1.3,Granite);b.bed(-X+w+.6,-X+w+2.4,.35,-Z+w+.6,Z-w-.6,.9,12,.7,.9);b.place(vane,{X-w*.55,H-1,Z-w*.55},0,1,d.of(5,8),1);
        s.stand(b,"court",at,spin,X,Z,H*1.2);
    }
    void small(Build& b,const Body& q,bool door_){                                      // shell of a house wing: 1.5 m thick, few and deep windows
        double at=-1;const double corner=2.6/q.X;std::vector<std::array<double,3>> c;const auto add=[&](double w,double o){const double e=std::min(1.,at+w);c.push_back({at,e,o});at=e;};add(corner,0);while(at<1-corner-.01){const double left=1-corner-at;const bool g=!c.back()[2]&&d.odds(.42);double w=(g?2.6:d.of(2.4,6.))/q.X;if(left-w<1.6/q.X)w=left;add(w,g&&w*q.X<3.4);}add(1-at,0);
        bool put=!door_;
        for(const auto& e:c){const double m=(e[0]+e[1])/2;
            if(e[2]>0){const int n=std::max(1,int((q.H-1)/4));for(int j=0;j<n;++j){const double X=q.x(4*j+2);b.place(win[(j+int(c.size()))%3?0:2],{m*X,4.*j,-q.z(4.*j)+.55},0,(e[1]-e[0])*X/4*1.04,1,.55,unsigned(d.next()));}piece(b,q,e[0],e[1],4.*n,q.H,0,Sand,1.6);piece(b,q,e[0],e[1],q.foot,0,-.1,Sand,1.6);continue;}
            if(!put&&m>-.5&&(e[1]-e[0])*q.X>2.4){put=true;const double r=.95/q.X;piece(b,q,e[0],m-r,0,q.H,.05,Sand,1.6);piece(b,q,m+r,e[1],0,q.H,.05,Sand,1.6);piece(b,q,m-r,m+r,2.7,q.H,.12,Sand,1.6);piece(b,q,e[0],e[1],q.foot,0,.05,Sand,1.6);const double X=m*q.X,z=-q.z(0);b.box(X-1.3,X+1.3,-.25,.02,z-.9,z+1.2,Granite);b.box(X-.95,X+.95,0,2.7,z+.9,z+1.,Dark);b.box(X-.85,X+.85,.02,2.6,z+.80,z+.9,Timber);b.box(X-.02,X+.02,.02,2.6,z+.77,z+.81,Dark);b.put(Oval,{X+.16,1.1,z+.76},{.045,.045,.045},Bronze);lampAt(b,{X+1.35,2.4,z+.02},.4);continue;}
            piece(b,q,e[0],e[1],q.foot,q.H*(d.odds(.3)?1.05:1),d.of(-.05,.1),Sand,1.6);}
    }
    void buttressed(double x,double z,double spin,double X,double Z,double H){             // a wall of leaning buttresses, dwellings between them
        Build b;const P at=place(x,z,spin,Z);const double f=foot(at,spin,X,Z);b.box(-X+1,X-1,f,H-1,-Z*.15,Z,Sand);b.box(-X,X,H-1.4,H,-Z*.3,Z+.4,Sand);double u=-X;bool first=true;
        while(u<X-3){const double w=d.of(1.5,3.),t=H+d.of(-3,5);b.loft(f,t,{u+w,-Z*.45,w,Z*.55+d.of(0,2.2),.12},{u+w,-Z*.02,w*.8,Z*.24,.12},Sand);u+=2*w;const double g=std::min(X-u,(d.odds(.3)?8.:4.)*1.05);if(g<3.4)break;const int k=int(std::lround(g/4)),n=int((H-1.4)/4);
            for(int j=0;j<n;++j)for(int c=0;c<k;++c){const bool o=d.odds(.3);if(first&&j==0){b.box(u,u+g,0,3.4,-Z*.15-.1,-Z*.15,Dark);continue;}b.place(o?loggia:win[int(d.of(0,2.99))],{u+g/k*(c+.5),4.*j,-Z*.15-(o?4.7:2.4)},0,g/k/4,1,1,unsigned(d.next()));}first=false;u+=g;}
        b.loft(f,H+1,{X,0,2,Z*.9,.1},{X-.4,Z*.1,1.6,Z*.7,.1},Sand);s.stand(b,"buttresses",at,spin,X+2,Z+1,H);
    }
    void gate(double x,double z,double spin,double X,double Z,double H){                 // two leaning halves; the way runs through, light falls in between them
        Build b;const P at=place(x,z,spin,Z);const double f=foot(at,spin,X,Z),g=.30*X;const double gap=1.1;
        for(int e:{-1,1}){const double k=e<0?1:.86;const int n=5;for(int i=0;i<n;++i){const double y0=i?H*k*i/n:f,y1=H*k*(i+1)/n-.05,a=std::max(0.,y0)/(H*k),c=y1/(H*k);const auto sec=[&](double t){const double in=gap+(g-gap)*(1-t*t),out=X-(X*.42)*t;return Sec{e*(in+out)/2,0,(out-in)/2,Z*(1-.22*t),.3};};b.loft(y0,y1,sec(a),sec(c),Sand);}
            const double yaw=b.yaw;for(int j=1;j<int(H*k*.8/4);++j)if(d.odds(.7)){const double t=4.*j/(H*k),c=e*(X-.42*X*t+g*(1-t*t))/2;b.box(c-1.9,c+1.9,4.*j-.3,4.*j+3.6,-Z*(1-.22*t)-.25,-Z*(1-.22*t)+1.5,Sand);b.place(win[j%3],{c,4.*j-.2,-Z*(1-.22*t)-.32},0,.9,.92,.5,unsigned(d.next()));}b.yaw=yaw;}
        b.box(-g,g,-.4,0,-Z-2,Z+2,Slab);for(double q=-Z+3;q<Z;q+=9)for(int e:{-1,1})lampAt(b,{e*g*.8,3.4,q},.3);s.stand(b,"gate",at,spin,X,Z,H);
    }
    void giant(double x,double z,double spin,double X,double Z,double H){                  // the wall that faces the plain: one parabola through it, bodies of unequal height on its back
        Build b;const P at=place(x,z,spin,Z);const double f=foot(at,spin,X,Z),r=X*.30,line=H*.10,rise=H*.52,c=-X*.18,yt=line+rise+H*.07;
        const double left=c-r-2,right=c+r+2;const auto leg=[&](double a,double e,double tall){const Body q{(e-a)/2,Z,tall,.045,f};const P was=b.at;b.at=was+b.turn({(a+e)/2,0,0});shell(b,q,{2,1,1,1},false);b.at=was;};
        leg(-X,left,yt+H*.16);leg(right,X,yt-H*.05);b.arch(c,0,line,yt,r+7,Z*.86,r,rise,Kit::Rise,Sand);for(int e:{-1,1})b.box(c+e*(r+3.5)-3.6,c+e*(r+3.5)+3.6,f,line,-Z*.86,Z*.86,Sand);
        for(int k=0;k<4;++k){const double w=r*(1-.13*k),h=rise*(1-.13*k);b.arch(c,-Z*.3+k*Z*.26,line,yt-.5,r+5,.9,w,h,Kit::Rise,Sand);b.box(c-r-5,c-w,f,line,-Z*.3+k*Z*.26-.9,-Z*.3+k*Z*.26+.9,Sand);b.box(c+w,c+r+5,f,line,-Z*.3+k*Z*.26-.9,-Z*.3+k*Z*.26+.9,Sand);}      // ribs, one behind the other, each a little narrower: depth to be read
        {const P was=b.at;b.at=was+b.turn({c+r*.2,yt-1.2,0});shell(b,{r*1.55,Z*.84,H-yt,.10,-.5},{2,1,1,1},false);b.at=was;}
        b.box(c-r-3,c+r+3,-.5,0,-Z-8,Z+2,Slab);for(int i=0;i<12;++i)b.box(c-r*.9,c+r*.9,-.05-.17*(i+1),-.05-.17*i,-Z-8-.42*(i+1),-Z-8+.1,Granite);
        s.stand(b,"giant",at,spin,X,Z,H);
    }
};
inline void monolith(Site& s){
    Mono m(s);Dice& d=s.d;const double R=s.r.reach;
    // One broad straight way up to the giant wall, and two ways along the slope. Large bodies lie along the slope, courts fill the quarters behind them.
    s.road({{-8,0,-R*1.15},{-4,0,-R*.2},{-10,0,R*.52}},15);s.road({{-R*1.05,0,-R*.28},{-R*.4,0,-R*.22},{R*.5,0,-R*.30},{R*1.05,0,-R*.24}},8);
    m.giant(18,R*.80,.03,R*.62,19,R*.72);
    const auto attempt=[&](auto make,double hx,double hz,double x0,double x1,double z0,double z1,double gap,double spin){for(int i=0;i<90;++i){const double x=d.of(x0,x1),z=d.of(z0,z1),a=spin+d.of(-.05,.05);if(s.freeAt(x,z,hx,hz,a,gap)){make(x,z,a);return true;}}return false;};
    attempt([&](double x,double z,double a){m.gate(x,z,a,21,11,46);},21,11,R*.30,R*.75,R*.1,R*.45,7,.05);
    for(int i=0;i<4;++i){const double X=d.of(22,46),Z=d.of(9,14),H=d.of(14,34);attempt([&](double x,double z,double a){m.bar(x,z,a,X,Z,H,d.of(.10,.24));},X,Z,-R*.95,R*.95,-R*.1,R*.62,8,0);}
    for(int i=0;i<2;++i){const double X=d.of(20,32);attempt([&](double x,double z,double a){m.buttressed(x,z,a,X,9,d.of(13,24));},X+2,10,-R,R,-R*.6,R*.4,6,0);}
    for(int i=0;i<34;++i){const double X=d.of(9,14),Z=d.of(9,13);attempt([&](double x,double z,double a){m.court(x,z,a,X,Z,d.of(5,10));},X,Z,-R,R,-R*.85,R*.45,2.2,d.odds(.3)?M_PI/2:0);}
}
}
