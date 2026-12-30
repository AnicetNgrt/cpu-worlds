#pragma once
// NEON: narrow houses of a dense, wet, hot trading town. Everybody built on top of what stood there: every storey has its own outline, its own skin and its own way out to the street.
// Row for the engine: `neon 0 0 0 0 TYPE SEED`, TYPE 100..109. Frame: front to -z, x 0 = middle of the front, y = 0 the pavement. Feet 0.6 m under the ground. The land is taken as level.
//   100 narrow stack      101 terrace over the shop   102 leaning front       103 step-back tower     104 workshop with saw roof
//   105 house over a lane 106 shifted cells           107 gallery flats       108 sheds on a shop     109 arcade house
// The sides are party walls (no window) unless `openSide` is set; so rows close up without gaps. No lamps of its own but the door lamps of Blocks::light(); signs and holograms are LISTED (signs), their owner's forms bring the light.
#include "blocks.hpp"
namespace civ::fresh {
struct Sign {P at;double yaw,w,h;const char* kind;};                 // blade: stands out from the wall, fascia: flat over the shop, roof: on a frame over the roof, holo: over the pavement or a terrace. at: its middle; w: width or how far it stands out; h: height
struct Neon:Blocks {
    using Blocks::Blocks;
    std::vector<Sign> signs;std::vector<P> entries;
    static constexpr double T=.24,S=.22,Lip=.035;                    // wall, floor slab, how far a slab's edge stands proud of the walls
    struct Lot {double x0,x1,z0,z1,h=2.9;int front=0,mat=Concrete;const char* a="living";const char* c="sleeping";bool seam=false;};      // front: 0 two windows, 1 shop, 2 door to a balcony, 3 band of glass, 4 workshop gate, 5 small high windows
    int hand=1,slabM=Concrete;bool openSide=false,rim=true;                                  // hand: the stair runs along the right (1) or the left (-1) party wall
    static double top(const std::vector<Lot>& L,size_t k){double y=.15;for(size_t i=0;i<k;++i)y+=L[i].h;return y;}
    void bars(P a,P c,int rows=4){const P u=c-a;const double l=u.size();if(l<.12)return;for(int i=1;i<=rows;++i)b.rod(a+P{0,1.02*i/rows,0},c+P{0,1.02*i/rows,0},i==rows?.028:.011,i==rows?Bronze:Dark);const int n=std::max(1,int(std::ceil(l/1.25)));for(int i=0;i<=n;++i){const P p=a+u*(double(i)/n);b.box(p.x-.021,p.x+.021,p.y-.06,p.y+1.035,p.z-.017,p.z+.017,Dark);}}
    // One wall of a storey; dir 0 front, 1 right, 2 back, 3 left. Holes come in x (front, back) or z (sides) of the house.
    void leaf(int dir,double at,double u0,double u1,double y0,double y1,std::vector<Hole> H,int m){
        const double yaw=dir==0?0:dir==1?-M_PI/2:dir==2?M_PI:M_PI/2;const bool turned=dir==2||dir==3;In f(b,dir==0||dir==2?P{0,0,at}:P{at,0,0},yaw);if(turned){for(Hole& h:H){const double a=h.x0;h.x0=-h.x1;h.x1=-a;}std::swap(u0,u1);u0=-u0;u1=-u1;}wall(u0,u1,T/2,T,y0,y1,std::move(H),m);
    }
    // Ribs of a sheet skin, in front of a wall already standing; they stop at the openings.
    void seamsOn(double x0,double x1,double z,double y0,double y1,const std::vector<Hole>& H,int m){
        const int n=std::max(2,int(std::lround((x1-x0)/.46)));for(int i=0;i<=n;++i){const double x=x0+.03+(x1-x0-.06)*i/n;double y=y0;std::vector<Hole> q;for(const Hole& h:H)if(x>h.x0-.13&&x<h.x1+.13)q.push_back(h);std::sort(q.begin(),q.end(),[](const Hole& a,const Hole& c){return a.y0<c.y0;});for(const Hole& h:q){if(h.y0-.12>y)b.box(x-.014,x+.014,y,h.y0-.12,z-.026,z+.01,m);y=std::max(y,h.y1+.17);}if(y1>y+.05)b.box(x-.014,x+.014,y,y1,z-.026,z+.01,m);}
    }
    virtual void cooler(P p,int dir){                                        // the outdoor half of an air cooler: case, fan behind a guard, two brackets, a pipe that goes into the wall. p: on the wall's face, middle of its foot
        In f(b,p,dir==0?0:dir==1?-M_PI/2:dir==2?M_PI:M_PI/2);b.box(-.39,.39,.03,.58,-.40,-.10,White);b.rod({-.10,.31,-.415},{-.10,.31,-.395},.215,Dark);for(int i=0;i<4;++i){const double q=.205-.05*i,z=-.4155-.010*i;b.rod({-.10,.31,z},{-.10,.31,-.40},q,White);b.rod({-.10,.31,z-.005},{-.10,.31,-.40},i<3?q-.012:q*.45,i<3?Dark:White);}for(int i=0;i<5;++i)b.box(.18,.34,.12+.075*i,.135+.075*i,-.412,-.398,Dark);
        for(int e:{-1,1}){b.box(e*.27-.02,e*.27+.02,-.01,.028,-.42,.03,Dark);b.rod({e*.27,-.005,-.36},{e*.27,-.30,.01},.012,Dark);}b.pipe({{.36,.42,-.2},{.50,.42,-.2},{.50,.42,.05}},.018,Bone,.05);b.pipe({{.33,.06,-.16},{.33,-.12,-.05},{.33,-.27,-.05}},.009,Bone,.04);
    }
    // The way down from the back door: a landing, then steps along the wall towards dir. The land behind a house may lie up to .9 m under the floor; what it covers is simply buried.
    void backSteps(double c,double z,double y,int dir){const double r=.175,t=.29;const int n=6;const double a=c-dir*.62,e=c+dir*.62;b.box(std::min(a,e),std::max(a,e),-1.2,y-.03,z-.02,z+1.10,slabM);
        for(int i=0;i<n-1;++i){const double u=e+dir*(t*i-.02),v=e+dir*t*(i+1);b.box(std::min(u,v),std::max(u,v),-1.2-.004*i,y-.03-r*(i+1),z-.015,z+1.09-.006*i,slabM);}
    }      // no railing: at most .9 m high, and on level land the whole flight is buried
    void riser(double x,double z,double y0,double y1,double r,int m){b.rod({x,y0,z},{x,y1,z},r,m);for(double y=y0+.7;y<y1-.2;y+=1.45){b.rod({x,y,z},{x,y+.05,z},r+.014,Dark);b.box(x-.02,x+.02,y+.005,y+.045,z,z+r+.09,Dark);}}
    void meters(double x,double z,double y){b.box(x-.36,x+.36,y,y+.74,z-.13,z+.02,Plate);for(int i=0;i<3;++i){b.box(x-.31+.21*i,x-.12+.21*i,y+.40,y+.66,z-.145,z-.12,Pane);b.box(x-.31+.21*i,x-.12+.21*i,y+.08,y+.33,z-.139,z-.12,Dark);}for(int i=0;i<3;++i)b.rod({x-.22+.21*i,y+.72,z-.05},{x-.22+.21*i,y+1.7+.2*i,z-.05},.016,Dark);}
    std::vector<Hole> frontHoles(const Lot& q,double y,bool door,double& at){      // openings of the street side; at: middle of its door
        const double w=q.x1-q.x0,x0=q.x0+T+.12,x1=q.x1-T-.12,Y=y+q.h-S;std::vector<Hole> H;at=0;
        if(q.front==1){const double c=hand>0?x0+.62:x1-.62;at=c;H.push_back({c-.5,c+.5,y,y+2.25,2});const double a=hand>0?c+.72:x0,e=hand>0?x1:c-.72;const int n=std::max(1,int(std::lround((e-a)/2.1)));for(int i=0;i<n;++i)H.push_back({a+(e-a)*i/n+(i?.07:0),a+(e-a)*(i+1)/n-(i+1<n?.07:0),y+.52,std::min(Y-.55,y+2.62),1});return H;}
        if(q.front==4){const double g=std::min(3.,w*.32),c=hand>0?x0+g/2:x1-g/2;at=c;H.push_back({c-g/2,c+g/2,y,y+2.75,0});const double a=hand>0?c+g/2+.5:x0,e=hand>0?x1:c-g/2-.5;const int n=std::max(1,int((e-a)/1.7));for(int i=0;i<n;++i)H.push_back({a+(e-a)*i/n+.1,a+(e-a)*(i+1)/n-.1,y+1.35,Y-.6,1});return H;}
        if(door||q.front==2){const double side=-hand,c=(x0+x1)/2+side*(w*.5-1.3);      // never beside the stair: the open leaf would stand before its foot
            at=c;H.push_back({c-.44,c+.44,y,y+2.1,2});const double a=side<0?c+.72:x0,e=side<0?x1:c-.72;if(e-a>.7)H.push_back({a+.05,std::min(e,a+std::min(2.6,e-a)),y+.62,y+2.1,1});return H;}
        if(q.front==3){const int n=std::max(2,int(std::lround((x1-x0)/1.55)));for(int i=0;i<n;++i)H.push_back({x0+(x1-x0)*i/n+(i?.045:0),x0+(x1-x0)*(i+1)/n-(i+1<n?.045:0),y+.78,y+2.18,1});return H;}
        if(q.front==5){const int n=std::max(2,int(w/1.5));for(int i=0;i<n;++i){const double c=x0+(x1-x0)*(i+.5)/n;H.push_back({c-.3,c+.3,y+1.35,y+2.05,1});}return H;}
        const int n=w>7?3:2;for(int i=0;i<n;++i){const double c=x0+(x1-x0)*(i+.5)/n,h=d.of(.46,.68);H.push_back({c-h,c+h,y+.82,y+2.12,1});}return H;
    }
    // The house: storeys on top of each other, one stair along a party wall. zs: where every flight starts. roof: 0 closed, 1 one can walk on it.
    void stand(const std::vector<Lot>& L,double zs,int roof){
        Own own(*this);const size_t N=L.size();const double sx=hand>0?L[0].x1-T-.56:L[0].x0+T+.56,in=sx-hand*.55;      // sx: middle of the flights; in: edge of the stair towards the rooms. The stair's party wall never moves
        for(size_t k=0;k<N;++k){const Lot& q=L[k];const double y=top(L,k),y1=y+q.h-S,len=k?run(L[k-1].h):0;Lot o=q;                    // floor of this storey, and the roof over what sticks out below it
            slab(q.x0-(k?Lip:0),q.x1+(k?Lip:0),q.z0-(k?Lip:-.02),q.z1+(k?Lip:-.02),y,k?S:.34,slabM,k?sx-.5:0,k?sx+.5:0,k?zs:0,k?zs+len:0);
            if(k){const Lot& u=L[k-1];const double R=y-.03;const auto cap=[&](double a,double c,double e,double g){if(c-a>.06&&g-e>.06)b.box(a,c,R-S+.02,R,e,g,slabM);};cap(u.x0-Lip,u.x1+Lip,u.z0-Lip,q.z0-Lip);cap(u.x0-Lip,u.x1+Lip,q.z1+Lip,u.z1+Lip);cap(u.x0-Lip,q.x0-Lip,std::max(u.z0,q.z0)-Lip,std::min(u.z1,q.z1)+Lip);cap(q.x1+Lip,u.x1+Lip,std::max(u.z0,q.z0)-Lip,std::min(u.z1,q.z1)+Lip);}
            const bool yard=k&&q.z0-L[k-1].z0>1.2;double at;std::vector<Hole> F=frontHoles(q,y,yard,at);const double lo=k?y-.02:-.6;
            leaf(0,q.z0,q.x0,q.x1,lo,y1+.01,F,q.mat);if(q.seam)seamsOn(q.x0,q.x1,q.z0,y+.03,y1-.02,F,q.mat);
            {std::vector<Hole> B;const double r0=hand>0?q.x0+T+.3:in+.35,r1=hand>0?in-.35:q.x1-T-.3;if(!k&&backDoor){const double c=hand>0?r0+.5:r1-.5;B.push_back({c-.45,c+.45,y,y+2.1,2});if(r1-r0>2.2)B.push_back({hand>0?c+.8:r0,hand>0?r1:c-.8,y+1.1,y+2.1,1});}else{const double c=(r0+r1)/2,h=std::min(.75,(r1-r0)/2);B.push_back({c-h,c+h,y+.95,y+2.1,1});}
             leaf(2,q.z1,q.x0,q.x1,lo,y1+.01,B,q.mat);if(k&&d.odds(.7))cooler({hand>0?in-.2:in+.2,y+.35,q.z1},2);if(!k&&backDoor){if(stepsBehind)backSteps((B[0].x0+B[0].x1)/2,q.z1,y,hand>0?1:-1);room({(B[0].x0+B[0].x1)/2,0,q.z1+1.5},"yard",true);}}
            for(int e:{-1,1}){const std::vector<Hole> H=sideHoles(L,k,e,zs);leaf(e>0?1:3,e>0?q.x1:q.x0,q.z0+T-.01,q.z1-T+.01,lo,y1+.01,H,sideMat(q,k,e));sideSkin(q,k,e,y,y1,H);}
            // inside: the stair, a wall between front and back room with a door beside the stair
            if(k+1<N||roof)flight({sx,y,zs},0,k+1<N?q.h:q.h,.9,k?Timber:Plate);
            if(k)well(sx-.5,sx+.5,zs,zs+len,y,(hand>0?1:2)|(k+1<N||roof?0:4));
            const double zp=parting(q,zs),far=hand>0?q.x0+T:q.x1-T,w=std::abs(in-far)-.12;const bool two=w>2.2&&q.a!=q.c&&zp-q.z0>2.4&&q.z1-zp>2.4;
            if(two){const double p=hand>0?far-.01:in+.12,r=hand>0?in-.12:far+.01,c=hand>0?r-.56:p+.56;wall(p,r,zp,.12,y-.02,y1+.01,{{c-.45,c+.45,y,y+2.05,2,-1}},k%2?Lime:Plaster);}
            const double rx=(in+far)/2;room({rx,y,(q.z0+(two?zp:q.z1))/2},q.a);if(two)room({rx,y,(zp+q.z1)/2},q.c);
            if(!k){entries.push_back({at,0,q.z0-.8});shopFront(q,y,F);}
            else{if(q.front==2&&!yard)balcony(q,y,at,k);
                if(yard){const Lot& u=L[k-1];const double R=y-.03,z=u.z0+.06;bars({u.x0+.06,R,z},{u.x1-.06,R,z});for(int e:{-1,1}){const double x=e<0?u.x0+.06:u.x1-.06;const bool wide=std::abs((e<0?q.x0:q.x1)-(e<0?u.x0:u.x1))>.3;bars({x,R,z+.05},{x,R,wide?u.z1-.06:q.z0-.02});}for(int e:{-1,1})if(std::abs((e<0?q.x0:q.x1)-(e<0?u.x0:u.x1))>.3)bars({u.x0+.06,R,u.z1-.06},{u.x1-.06,R,u.z1-.06});
                    room({at,R,q.z0-.7},"terrace",true);const double c=at>(u.x0+u.x1)/2?u.x0+1.2:u.x1-1.2;if(q.z0-u.z0>1.5){b.box(c-.75,c+.75,R-.01,R+.42,u.z0+.2,u.z0+.68,Cast);b.box(c-.69,c+.69,R+.3,R+.425,u.z0+.26,u.z0+.62,Earth);bed({c,R+.425,u.z0+.44},.67,.16,.3,true);}}
                skin(q,y,y1,F,k);if(k+1<N){const Lot& u=L[k+1];const double p0=hand>0?q.x0+.13:q.x1-.13,p1=hand>0?u.x0+.13:u.x1-.13;const P a{p0,y1+S-.06,q.z0-.10},c{p1,y1+S+.03,u.z0-.10};if((c-a).size()>.11&&(c-a).size()<1.3)b.rod(a,c,.052,Rust);}}
            // where a storey hangs over: steel arms under it
            if(k>1&&L[k-1].z0-q.z0>.25){const double o_=L[k-1].z0-q.z0;if(o_<1.6){const int n=std::max(2,int((q.x1-q.x0)/2.4));for(int i=0;i<=n;++i){const double x=q.x0+.2+(q.x1-q.x0-.4)*i/n;b.rod({x,y-S-.03,q.z0+.12},{x,y-S-.12-o_*.9,L[k-1].z0+.02},.045,Rust);b.box(x-.05,x+.05,y-S-.10,y-S+.01,q.z0+.04,L[k-1].z0+.02,Dark);}}}
        }
        backSkin(L,in);
        const Lot& q=L[N-1];const double y=top(L,N),len=run(q.h);slab(q.x0-Lip,q.x1+Lip,q.z0-Lip,q.z1+Lip,y,S+.03,slabM,roof?sx-.5:0,roof?sx+.5:0,roof?zs:0,roof?zs+len:0);roofY=y;
        if(roof){                                                    // walls one can lean on, a cabin over the stair with its door to the roof
            const double h=1.04;b.box(q.x0,q.x1,y-.01,y+h,q.z0,q.z0+.16,q.mat);b.box(q.x0,q.x1,y-.01,y+h,q.z1-.16,q.z1,q.mat);for(int e:{-1,1})b.box(e<0?q.x0:q.x1-.16,e<0?q.x0+.16:q.x1,y-.01,y+h-.008,q.z0+.15,q.z1-.15,q.mat);b.box(q.x0-.04,q.x1+.04,y+h,y+h+.05,q.z0-.04,q.z0+.2,Dark);
            const double a=zs-.12,e=std::min(q.z1-.2,zs+len+1.15),wi=in-hand*.02,wo=hand>0?q.x1-.02:q.x0+.02,H=2.35;const double xa=std::min(wi,wo),xc=std::max(wi,wo);b.box(xa,xc,y-.02,y+H,a-.12,a,SheetSlate);b.box(xa,xc,y-.02,y+H,e-.12,e,SheetSlate);b.box(hand>0?xc-.13:xa,hand>0?xc:xa+.13,y-.02,y+H,a-.01,e-.11,SheetSlate);
            const double dz0=e-.12-.95,dz1=e-.12-.07;leafAt(hand>0?3:1,wi,a-.01,e-.11,y-.02,y+H,{{dz0,dz1,y,y+2.05,2,-1}},SheetSlate);b.box(xa-.12,xc+.06,y+H,y+H+.09,a-.22,e+.1,Dark);
            const double rx=(in+(hand>0?q.x0:q.x1))/2;room({rx,y,(dz0+dz1)/2},"roof",true);bars({in-hand*.02+hand*.10,y,0},{in-hand*.02+hand*.10,y,0});
        }else if(rim)for(int e:{0,1,2,3}){const double h=.42;e==0?b.box(q.x0,q.x1,y-.01,y+h,q.z0,q.z0+.14,q.mat):e==1?b.box(q.x0,q.x1,y-.01,y+h,q.z1-.14,q.z1,q.mat):e==2?b.box(q.x0,q.x0+.14,y-.01,y+h-.008,q.z0+.13,q.z1-.13,q.mat):b.box(q.x1-.14,q.x1,y-.01,y+h-.008,q.z0+.13,q.z1-.13,q.mat);}
    }
    double split=0,roofY=0;bool backDoor=true,stepsBehind=true;int ends=0;              // ends: which sides stand free at the end of a row: 1 left (-x), 2 right (+x). The caller says so in the row's 7th number
    bool ended(int e)const{return ends&(e<0?1:2);}
    double parting(const Lot& q,double zs)const{return std::clamp((q.z0+q.z1)/2+split,zs+1.2,zs+3.9);}      // the wall between front and back room
    virtual std::vector<Hole> sideHoles(const std::vector<Lot>& L,size_t k,int e,double zs){
        const Lot& q=L[k];const double y=top(L,k);std::vector<Hole> H;
        if(ended(e)){const double p=parting(q,zs),a=e==hand?q.z1-1.25:(q.z0+p)/2,c=(p+q.z1)/2;if(e==hand){if(k&&a>zs+run(L[k-1].h)+.9)H.push_back({a-.35,a+.35,y+1.05,y+2.05,1});return H;}
            for(double m:{a,c}){const double h=k?.55:.42;if(m-h<q.z0+.4||m+h>q.z1-.4||std::abs(m-p)<h+.12)continue;H.push_back({m-h,m+h,y+(k?.9:1.45),y+2.1,1});}return H;}
        if((openSide||q.seam)&&k&&e!=hand&&sideLight(L,k,e)){const double c=(q.z0+zs)/2+.7;H.push_back({c-.55,c+.55,y+.9,y+2.1,1});}return H;}
    virtual int sideMat(const Lot& q,size_t k,int e){static const int own_[4]={Brick,Plaster,Pale,Brick};return ended(e)&&!q.seam?own_[(k?1+k/2:0)%4]:k%2&&!q.seam?Cast:q.mat;}
    // What hangs on a wall that stands free at the end of a row: rain pipes, waste pipes, coolers under some windows, cable. In the wall's own frame: outside is -z.
    virtual void sideSkin(const Lot& q,size_t k,int e,double y,double y1,const std::vector<Hole>& H){
        if(!ended(e))return;In f(b,{e>0?q.x1:q.x0,0,0},e>0?-M_PI/2:M_PI/2);const double s=e;const auto U=[&](double z){return s*z;};const auto free_=[&](double z,double r){for(const Hole& h:H)if(z+r>h.x0-.1&&z-r<h.x1+.1)return false;return z-r>q.z0+.05&&z+r<q.z1-.05;};
        for(double z:{q.z1-.3,q.z0+.35})if(free_(z,.12))riser(U(z),-.10,y,y1+S-.05,z>1?.055:.04,z>1?Rust:Plate);const double m=(q.z0+q.z1)/2+.15;if(free_(m,.3)){riser(U(m),-.12,y,y1+S-.05,.075,Rust);if(k)b.rod({U(m),y+.35,-.12},{U(m+.02),y+.18,.04},.05,Rust);for(int i=0;i<3;++i)b.rod({U(m-.17-.03*i),y+.02,-.022},{U(m-.17-.03*i),y1+S-.03,-.022},.011,Dark);}
        for(size_t i=0;i<H.size();++i){const Hole& h=H[i];const double c=(h.x0+h.x1)/2;b.box(U(c)-(h.x1-h.x0)/2-.1,U(c)+(h.x1-h.x0)/2+.1,h.y1+.11,h.y1+.15,-.34,.01,SheetSlate);if(k&&(k+i)%2==0)cooler({U(c),y+.06,0},0);}}
    // The back: a rain pipe and a waste pipe the whole way down, cables, and from the third storey on an escape ladder from landing to landing.
    virtual void backSkin(const std::vector<Lot>& L,double in){
        const size_t N=L.size();for(size_t k=0;k<N;++k){const Lot& q=L[k];const double y=top(L,k),y1=y+q.h;const double far=hand>0?q.x0:q.x1,s=hand>0?1:-1;In f(b,{0,0,q.z1},M_PI);const auto U=[](double x){return -x;};
            riser(U(far+s*.13),-.10,y+(k?0:-.1),y1-.04,.05,Rust);riser(U(in+s*.62),-.11,y+(k?0:-.1),y1-.04,.065,Plate);for(int i=0;i<4;++i)b.rod({U(in+s*(.78+.028*i)),y+.02,-.02},{U(in+s*(.78+.028*i)),y1-.03,-.02},.011,Dark);
            if(k+1<N&&std::abs(L[k+1].z1-q.z1)>.3)continue;if(k<1)continue;const double r0=hand>0?q.x0+T+.3:in+.35,r1=hand>0?in-.35:q.x1-T-.3,c=(r0+r1)/2,w=.86,Y=y+.34,deep=.92;
            const double a=U(c)-w,e=U(c)+w;b.box(a,e,Y-.05,Y,-deep,.01,Rust);bars({a+.03,Y,-deep+.04},{e-.03,Y,-deep+.04},4);for(double x:{a+.03,e-.03}){bars({x,Y,-deep+.08},{x,Y,-.03},4);b.rod({x,Y-.04,-deep+.1},{x,Y-.72,.01},.022,Dark);}
            const double low=k>1&&std::abs(L[k-1].z1-q.z1)<=.3?Y-L[k-1].h:Y-1.05;const double X=k%2?a+.30:e-.30;for(int g:{-1,1})b.rod({X+g*.2,low,-deep-.10},{X+g*.2,Y+1.0,-deep-.10},.017,Dark);for(double v=low+.2;v<Y+.95;v+=.29)b.rod({X-.2,v,-deep-.10},{X+.2,v,-deep-.10},.011,Dark);for(double v:{Y-.03,Y+.98})for(int g:{-1,1})b.rod({X+g*.2,v,-deep-.10},{X+g*.2,v,-deep+.05},.012,Dark);}
    }
    bool sideLight(const std::vector<Lot>& L,size_t k,int e)const{double x=e<0?1e9:-1e9;for(const Lot& q:L)x=e<0?std::min(x,q.x0):std::max(x,q.x1);return std::abs((e<0?L[k].x0:L[k].x1)-x)>.9||openSide;}      // a side window only where this storey stands back from the party line
    void leafAt(int dir,double at,double u0,double u1,double y0,double y1,std::vector<Hole> H,int m){      // a thin wall of the cabin on the roof
        const double yaw=dir==1?-M_PI/2:M_PI/2;In f(b,{at,0,0},yaw);if(dir==3){for(Hole& h:H){const double a=h.x0;h.x0=-h.x1;h.x1=-a;}std::swap(u0,u1);u0=-u0;u1=-u1;}wall(u0,u1,.06,.12,y0,y1,std::move(H),m);
    }
    void balcony(const Lot& q,double y,double at,int k){
        const double deep=.98,x0=std::max(q.x0+.36,at-1.5),x1=std::min(q.x1-.36,at+1.5),z=q.z0;b.box(x0,x1,y-.15,y-.012,z-deep,z+.02,k%2?slabM:int(Plate));bars({x0+.04,y-.012,z-deep+.05},{x1-.04,y-.012,z-deep+.05},6);for(double x:{x0+.04,x1-.04}){bars({x,y-.012,z-deep+.09},{x,y-.012,z-.03},6);b.rod({x,y-.14,z-deep+.12},{x,y-.95,z+.02},.026,Dark);}
        room({at,y-.012,z-.5},"balcony",true);
        const int what=int(d.of(0,3.999));const double e=at>(x0+x1)/2?x0+.5:x1-.5;
        if(what==0){b.rod({x0+.06,y+1.95,z-deep+.12},{x1-.06,y+1.95,z-deep+.12},.009,Dark);for(double x:{x0+.06,x1-.06})b.rod({x,y+.98,z-deep+.05},{x,y+1.97,z-deep+.12},.012,Dark);const int cloth[5]={Wool,Indigo,Saffron,Cloth,Olive};double x=x0+.2;while(x<x1-.55){const double w=d.of(.34,.7),l=d.of(.42,.85);const int m=cloth[size_t(d.of(0,4.999))];b.box(x,x+w,y+1.945-l,y+1.955,z-deep+.112,z-deep+.128,m);x+=w+d.of(.05,.25);}}
        else if(what==1){b.box(e-.42,e+.42,y-.014,y+.36,z-deep+.14,z-deep+.46,Clay);b.box(e-.37,e+.37,y+.25,y+.365,z-deep+.19,z-deep+.41,Earth);bed({e,y+.365,z-deep+.3},.35,.1,.25,true);}
        else if(what==2)cooler({e,y+.02,z},0);
        else b.box(x0-.05,x1+.05,y+2.42,y+2.455,z-deep-.12,z+.02,SheetSlate);      // a little roof of sheet
    }
    virtual void shopFront(const Lot& q,double y,const std::vector<Hole>& H){
        const double Y=y+q.h-S,z=q.z0;const bool gate=q.front==4;const double lo=gate?y+2.86:y+2.72;b.box(q.x0+.1,q.x1-.1,lo,lo+.30,z-.26,z+.02,Dark);                                        // box of the roller shutter over all openings
        for(const Hole& h:H)for(double x:{h.x0-.035,h.x1+.035})b.box(x-.03,x+.03,y-.02,lo+.01,z-.075,z+.01,Plate);for(const Hole& h:H)if(h.kind==1&&h.x1-h.x0>1)b.box(h.x0,h.x1,lo-.13,lo+.01,z-.05,z-.03,SheetSlate);
        const double x0=q.x0+.2,x1=q.x1-.2,out=d.of(1.05,1.5),drop=d.of(.28,.42);const int cloth=d.odds(.5)?SheetRed:SheetOchre;                              // canopy of sheet on arms, its front edge over the pavement
        if(!gate||d.odds(.5)){const int n=std::max(2,int((x1-x0)/1.3));for(int i=0;i<n;++i){const double a=x0+(x1-x0)*i/n+.01,c=x0+(x1-x0)*(i+1)/n-.01;bar({(a+c)/2,lo+.33-drop/2,z-out/2-.02},{1,0,0},{0,drop,out},{(c-a)/2,sure::hypot(out,drop)/2,.012},i%2?cloth:SheetSlate);}for(int i=0;i<=n;++i){const double x=std::clamp(x0+(x1-x0)*i/n,x0+.05,x1-.05);b.rod({x,lo+.31,z},{x,lo+.31-drop,z-out},.014,Dark);}b.rod({x0,lo+.31-drop,z-out},{x1,lo+.31-drop,z-out},.018,Dark);}
        meters(hand>0?q.x1-.55:q.x0+.55,z,y+q.h-S-.02-0.0>y+3.9?y+3.1:-10);
        signs.push_back({out_({(q.x0+q.x1)/2,Y+.28,z-.34}),b.yaw,std::min(4.2,q.x1-q.x0-1.2),.62,"fascia"});
    }
    P out_(P p)const{return out(p);}
    // What gathers on a front in forty years: coolers, pipes, bundles of cable, a blade sign on its two arms.
    virtual void skin(const Lot& q,double y,double y1,const std::vector<Hole>& H,size_t k){
        const double z=q.z0;const auto free_=[&](double a,double c,double lo,double hi){if(a<q.x0+.03||c>q.x1-.03)return false;for(const Hole& h:H)if(h.x0-.12<c&&h.x1+.12>a&&h.y0-.12<hi&&h.y1+.16>lo)return false;return true;};
        for(const Hole& h:H){if(h.kind!=1)continue;const double c=(h.x0+h.x1)/2;const bool want=d.odds(.42),board_=k==1&&std::abs(c-(q.x0+q.x1)/2)<std::min(4.2,q.x1-q.x0-1.2)/2+.5;if(want&&!board_&&q.front!=2&&free_(c-.42,c+.42,y+.02,y+.64))cooler({c,y+.06,z},0);
            const bool hat=d.odds(.45);if(hat&&h.x1-h.x0<1.9){bar({c,h.y1+.24,z-.19},{1,0,0},{0,.13,.42},{(h.x1-h.x0)/2+(q.front==3?.03:.13),.22,.009},SheetSlate);for(int e:{-1,1})b.rod({c+e*((h.x1-h.x0)/2+(q.front==3?-.04:.08)),h.y1+.17,z-.38},{c+e*((h.x1-h.x0)/2+(q.front==3?-.04:.08)),h.y1+.02,z+.01},.008,Dark);}}
        const double p=hand>0?q.x0+.13:q.x1-.13;riser(p,z-.10,y+.0,y1+S-.05,.052,Rust);for(int i=0;i<3;++i)b.rod({p+hand*(.10+.03*i),y+.02,z-.022},{p+hand*(.10+.03*i),y1-.02,z-.022},.012,Dark);
        if(k%2){const double x=hand>0?q.x1-.12:q.x0+.12;for(double v:{y+.35,y1-.25})b.box(x-.022,x+.022,v-.022,v+.022,z-1.02,z+.03,Dark);b.rod({x,y1-.25,z-1.},{x,y1+.12,z-.02},.008,Dark);signs.push_back({out({x,(y+y1)/2+.05,z-.62}),b.yaw,.78,y1-y-.72,"blade"});}
    }
    void tank(double x,double z,double y,double r){for(int i=0;i<4;++i){const double a=M_PI/4+i*M_PI/2;const P q{x+sure::cos(a)*r*.72,0,z+sure::sin(a)*r*.72};b.box(q.x-.035,q.x+.035,y-.03,y+.86,q.z-.035,q.z+.035,Rust);}b.box(x-r*.8,x+r*.8,y+.80,y+.88,z-r*.8,z+r*.8,Dark);b.drum(x,z,y+.875,y+.875+r*1.7,r,r,Plate);for(int i=0;i<3;++i)b.drum(x,z,y+1.05+r*.6*i,y+1.09+r*.6*i,r+.018,r+.018,Dark);b.dome(x,z,y+.87+r*1.7,y+.87+r*2.,r+.01,r*.3,.04,Plate);b.pipe({{x+r*.5,y+.86,z},{x+r*.5,y+.12,z},{x+r*.5+.8,y+.12,z}},.03,Rust,.1);}
    void mast(double x,double z,double y,double h){b.rod({x,y-.03,z},{x,y+h,z},.032,Dark);for(int i=0;i<4;++i){const double v=y+h*(.55+.13*i),l=.72-.13*i;b.rod({x-l,v,z+.036},{x+l,v,z+.036},.010,Plate);for(int j=0;j<4;++j)b.rod({x-l+.12+j*(2*l-.24)/3,v,z-.25},{x-l+.12+j*(2*l-.24)/3,v,z+.3},.006,Plate);}for(int i=0;i<3;++i){const double a=.5+i*2.094;b.rod({x,y+h*.72,z},{x+sure::cos(a)*1.05,y,z+sure::sin(a)*1.05},.006,Dark);}}
    void duct(double x,double z,double y,double l,int s){b.box(x-.28,x+.28,y+.22,y+.74,z,z+l,Plate);for(int i=0;i*0.9<l;++i)b.box(x-.31,x+.31,y+.19,y+.77,z+.02+i*.9,z+.06+i*.9,Dark);for(double q:{z+.25,z+l-.3})for(int e:{-1,1})b.box(x+e*.2-.025,x+e*.2+.025,y-.03,y+.225,q-.025,q+.025,Dark);b.box(x-.27,x+.27,y+.7,y+1.25,s>0?z+l-.56:z+.02,s>0?z+l-.02:z+.56,Plate);b.box(x-.36,x+.36,y+1.33,y+1.37,s>0?z+l-.65:z-.07,s>0?z+l+.07:z+.65,Dark);for(int e:{-1,1})b.rod({x+e*.24,y+1.2,s>0?z+l-.29:z+.29},{x+e*.24,y+1.34,s>0?z+l-.29:z+.29},.012,Dark);}
    void board(double x0,double x1,double z,double y,double h){      // steel frame on the roof that carries a large sign
        const int n=std::max(1,int((x1-x0)/1.8));for(int i=0;i<=n;++i){const double x=x0+(x1-x0)*i/n;b.box(x-.04,x+.04,y-.03,y+.7+h,z-.04,z+.04,Rust);b.rod({x,y+.55+h*.7,z+.03},{x,y,z+.55+h*.45},.026,Rust);}for(double v:{.62,.72+h})b.rod({x0-.1,y+v,z-.045},{x1+.1,y+v,z-.045},.026,Rust);for(int i=0;i<n;++i){const double a=x0+(x1-x0)*i/n,c=x0+(x1-x0)*(i+1)/n;b.rod({a,y+.66,z+.012},{c,y+.68+h,z+.012},.010,Dark);}signs.push_back({out({(x0+x1)/2,y+.68+h/2,z-.12}),b.yaw,x1-x0,h-.12,"roof"});
    }
    void onRoof(const Lot& q,int walked,int many){                   // clear of the cabin and of the way out of it
        const double y=roofY,far=hand>0?q.x0:q.x1,s=hand>0?1:-1;const int pick=int(d.of(0,2.999)),n=many;const double r=d.of(.55,.78);tank(far+s*(r+.35),q.z1-r-.45,y,r);const double mh=d.of(2.6,4.6);mast(far+s*.75,q.z0+(walked?1.5:.9),y,mh);if(n>1&&!walked)duct(far+s*2.2,q.z0+1.1,y,std::min(3.4,q.z1-q.z0-3.6),pick?1:-1);if(n>2&&!walked)for(int i=0;i<2;++i)cooler({far+s*(1.3+i*1.),y+.42,q.z1-.8},0);
    }

    // ==== THE TEN =================================================================================================================
    int pickWall(){const int w[7]={Concrete,Cast,Pale,Plaster,Sage,Rose,Concrete};return w[size_t(d.of(0,6.999))];}
    int pickSheet(){const int w[5]={Sheet,SheetOchre,SheetSlate,SheetRed,Plate};return w[size_t(d.of(0,4.999))];}
    void house(int type){
        static const char* const names[10]={"narrow stack","terrace over the shop","leaning front","step-back tower","workshop with saw roof","house over a lane","shifted cells","gallery flats","sheds on a shop","arcade house"};layout=names[type%10];plot={30,30,0,0,1,0};fine=.25;hand=d.odds(.5)?1:-1;const int wallM=pickWall(),sheet=pickSheet(),wall2=pickWall();std::vector<Lot> L;
        const auto lot=[&](double w,double z0,double z1,double h,int front,int m,const char* a,const char* c,bool seam=false){L.push_back({-w/2,w/2,z0,z1,h,front,m,a,c,seam});};const double zs=1.75;
        switch(type%10){
        case 0:{const double w=d.of(5.2,6.2),D=d.of(9.4,10.8);const int n=int(d.of(5,6.999));lot(w,0,D,3.4,1,wallM,"workshop","storeroom");double z=-.35;for(int k=1;k<n;++k){const int f=k%2?2:int(d.of(0,1.999))*3;lot(w,z,D-(k>3?1.3:0),2.9,f,k==n-1?sheet:k%2?wallM:wall2,k==1?"kitchen":"living",k==1?"living":"sleeping",k==n-1);const double o=d.of(-.3,.3);z=std::clamp(z+o,-.75,0.);}stand(L,zs,0);onRoof(L.back(),0,2);board(-w/2+.5,w/2-.5,L.back().z0+.5,roofY,1.5);break;}
        case 1:{const double w=d.of(8.6,10.4),D=d.of(10.5,12.);const double back=d.of(2.2,3.);const int n=int(d.of(3,4.999));lot(w,0,D,3.5,1,wallM,"workshop","storeroom");for(int k=1;k<n;++k)lot(w,back,D,2.9,k==1?3:2,k==1?wall2:wallM,k==1?"kitchen":"living",k==1?"living":"sleeping");stand(L,back+1.35,1);onRoof(L.back(),1,1);signs.push_back({{0,top(L,1)+2.2,back*.42},0,2.4,2.8,"holo"});break;}
        case 2:{const double w=d.of(6.6,8.),D=d.of(9.6,10.8),o=d.of(.42,.62);const int n=int(d.of(4,5.999));lot(w,0,D,3.4,1,wallM,"workshop","storeroom");for(int k=1;k<n;++k)lot(w,-o*k,D,2.9,k%2?3:0,k%2?sheet:wallM,k==1?"kitchen":"living",k==1?"living":"sleeping",k%2);stand(L,zs,0);onRoof(L.back(),0,3);break;}
        case 3:{const double w=d.of(7.,8.4),D=d.of(12.4,13.6),s=d.of(1.5,1.9);lot(w,0,D,3.5,1,wallM,"workshop","storeroom");lot(w,0,D,2.9,3,wallM,"kitchen","living");lot(w,s,D,2.9,0,wallM,"living","sleeping");lot(w,s,D,2.9,2,wall2,"living","sleeping");lot(w,2*s,D,2.9,0,wall2,"living","sleeping");const bool more=d.odds(.6);if(more)lot(w,2*s,D-1.2,2.9,3,sheet,"kitchen","sleeping",true);stand(L,2*s+1.35,1);onRoof(L.back(),1,1);break;}
        case 4:{const double w=d.of(11.,13.),D=d.of(11.,12.4);lot(w,0,D,4.3,4,wallM,"workshop","storeroom");lot(w,0,D,3.,3,sheet,"workshop","living",true);stand(L,zs,0);saw(L.back());break;}
        case 5:{const double w=d.of(8.8,10.4),D=d.of(9.6,11.),lane=d.of(2.6,3.1);const int n=int(d.of(3,4.999));lot(w,0,D,3.5,1,wallM,"workshop","storeroom");if(hand>0)L[0].x0+=lane;else L[0].x1-=lane;double z=-.3;for(int k=1;k<n;++k){lot(w,z,D,2.9,k%2?0:2,k%2?wallM:wall2,k==1?"kitchen":"living",k==1?"living":"sleeping");z-=.0;}stand(L,zs,0);const double x=hand>0?-w/2:w/2;for(double q:{.0,D/2-.2,D-.45})b.box(hand>0?x:x-.34,hand>0?x+.34:x,-.6,top(L,1)-S+.01,q+.02,q+.42,Concrete);for(double q:{D*.2,D*.45,D*.7})b.box(hand>0?-w/2+.1:w/2-lane-.02,hand>0?-w/2+lane+.02:w/2-.1,top(L,1)-S-.16,top(L,1)-S+.02,q-.07,q+.07,Rust);for(int i=0;i<3;++i)b.rod({x+hand*(.62+.2*i),top(L,1)-S-.23,.1},{x+hand*(.62+.2*i),top(L,1)-S-.23,D-.1},.045+.012*i,i%2?Rust:Plate);room({x+hand*lane*.55,0,D*.5},"lane",true);hang.push_back({out({x+hand*lane*.55,2.62,D*.36}),top(L,1)-S-2.62-.02});onRoof(L.back(),0,2);board(-w*.3,w*.3,L.back().z0+.5,roofY,1.9);break;}
        case 6:{const double w=d.of(7.4,8.8),D=d.of(9.8,11.);const int n=int(d.of(5,6.999));lot(w,0,D,3.4,1,wallM,"workshop","storeroom");for(int k=1;k<n;++k){const double in_=d.of(1.1,2.1),o=d.of(-.85,.0),q=d.of(0,.9);lot(w,o,D-q,2.9,k%3==1?3:k%3==2?0:2,k%2?sheet:Concrete,k==1?"kitchen":"living",k==1?"living":"sleeping",k%2);if(k%2){if(hand>0)L.back().x0+=in_;else L.back().x1-=in_;}}stand(L,zs,0);onRoof(L.back(),0,1);break;}
        case 7:flats();break;
        case 8:{const double w=d.of(7.6,9.4),D=d.of(9.8,11.2);lot(w,0,D,3.5,1,Brick,"workshop","storeroom");lot(w,0,D,2.9,0,Brick,"kitchen","living");const double g=d.of(.7,1.1);lot(w-.0,g,D-.6,2.7,3,sheet,"living","sleeping",true);if(hand>0)L.back().x0+=1.3;else L.back().x1-=1.3;const bool more=d.odds(.55);if(more){L.push_back(L.back());L.back().z0=g+.15;L.back().mat=pickSheet();L.back().front=0;}stand(L,g+1.4,0);gable(L.back());const double y=top(L,2),x=hand>0?-w/2+.12:w/2-.12;for(double z:{.12,D*.5,D-.12})b.box(x-.06,x+.06,y-.03,roofY-.1,z-.06,z+.06,Rust);for(size_t k=2;k<=L.size();++k)b.box(x-.05,x+.05,top(L,k)-.16,top(L,k)-.04,.1,D-.1,Rust);tank(x+hand*.72,D*.75,y,.5);break;}
        default:{const double w=d.of(8.4,10.8),D=d.of(11.,12.6),walk=d.of(2.3,2.7);const int n=int(d.of(3,4.999));lot(w,walk,D,3.7,1,wallM,"workshop","storeroom");for(int k=1;k<n;++k)lot(w,0,D-(k>2?1.4:0),2.9,k==1?3:k%2?2:0,k%2?wallM:wall2,k==1?"kitchen":"living",k==1?"living":"sleeping");stand(L,walk+1.35,0);const int m=std::max(2,int(std::lround(w/3.2)));const double y=top(L,1)-S;for(int i=0;i<=m;++i){const double x=-w/2+.24+(w-.48)*i/m;b.drum(x,.26,-.6,y+.01,.19,.19,Concrete);b.drum(x,.26,-.1,.32,.26,.26,Dark);b.box(x-.12,x+.12,y-.2,y+.02,.1,walk+.02,Concrete);}for(int i=0;i<m;++i)hang.push_back({out({-w/2+.24+(w-.48)*(i+.5)/m,2.7,walk*.5}),y-2.7-.02});room({0,0,walk*.5},"arcade",true);onRoof(L.back(),0,3);board(-w*.32,w*.32,.5,roofY,1.3);break;}
        }
        P lo{1e9,0,1e9},hi{-1e9,0,-1e9};for(const Solid& q:b.all){std::vector<Face> f;if(q.kind==Loft)facesOf(q,0,f);const P r=q.reach();const auto take=[&](P p){lo.x=std::min(lo.x,p.x);lo.z=std::min(lo.z,p.z);hi.x=std::max(hi.x,p.x);hi.z=std::max(hi.z,p.z);};if(f.empty()){take(q.c-r);take(q.c+r);}else for(const Face& g:f)for(P p:g.q)take(p);}block[0]=lo.x;block[1]=hi.x;block[2]=std::min(0.,lo.z);block[3]=hi.z+.1;finish();
    }
    void saw(const Lot& q){                                          // teeth across the house, glass to the back, sheet to the street
        const double y=roofY,w=q.x1-q.x0;const int n=4;const double l=(q.z1-q.z0-.5)/n,h=1.55;for(int i=0;i<n;++i){const double z=q.z0+.25+i*l;bar({(q.x0+q.x1)/2,y+h/2+.03,z+l/2-.05},{1,0,0},{0,h,l-.1},{w/2-.16,sure::hypot(h,l-.1)/2,.03},SheetSlate);const int m=std::max(3,int(w/1.5));for(int j=0;j<m;++j){const double a=q.x0+.2+(w-.4)*j/m;b.box(a+.03,a+(w-.4)/m-.03,y+.16,y+h-.08,z+l-.13,z+l-.10,Pane);b.box(a-.03,a+.03,y-.01,y+h,z+l-.17,z+l-.06,Dark);}b.box(q.x1-.23,q.x1-.17,y-.01,y+h,z+l-.17,z+l-.06,Dark);b.box(q.x0+.17,q.x1-.17,y+h-.09,y+h+.03,z+l-.19,z+l-.04,Dark);b.box(q.x0+.17,q.x1-.17,y-.01,y+.17,z+l-.18,z+l-.05,Dark);
            for(int e:{-1,1}){const double x=e<0?q.x0+.19:q.x1-.19;for(int j=0;j<6;++j){const double a=j/6.,c=(j+1)/6.;b.box(x-.03,x+.03,y-.01,y+h*(a+c)/2,z+(l-.12)*a,z+(l-.12)*c+.004,SheetSlate);}}}
        const double x=hand>0?q.x0+1.2:q.x1-1.2;b.rod({x,y,q.z1-.35},{x,y+3.2,q.z1-.35},.19,Rust);b.rod({x,y+3.15,q.z1-.35},{x,y+3.24,q.z1-.35},.27,Dark);
    }
    void gable(const Lot& q){                                        // a light roof of sheet over the topmost shed
        const double y=roofY+.42,c=(q.x0+q.x1)/2,w=(q.x1-q.x0)/2+.35,h=1.15,l=(q.z1-q.z0)/2+.35,m=(q.z0+q.z1)/2;for(int e:{-1,1})bar({c+e*w/2,y+h/2+.03,m},{0,0,1},{e*w,-h,0},{l,sure::hypot(w,h)/2+.02,.02},e<0?SheetSlate:SheetRed);b.rod({c,y+h+.05,m-l},{c,y+h+.05,m+l},.05,Dark);for(int s:{-1,1})for(int i=0;i<7;++i){const double a=-1+2.*i/7,k=-1+2.*(i+1)/7,t=std::max(std::abs(a),std::abs(k));b.box(c+a*(w-.4),c+k*(w-.4)+.004,y-.45,y+h*(1-t)+.02,m+s*(l-.42)-.03,m+s*(l-.42)+.03,q.mat);}
    }
    // Flats along open galleries: the only house of the ten whose stair stands outside, at its end.
    void flats(){
        const int n=int(d.of(2,3.999)),N=int(d.of(3,4.999));const double w1=d.of(4.4,5.),W=n*w1,D=d.of(7.4,8.4),g=1.55,Hs=2.9;const int m0=pickWall(),m1=pickWall();const double x0=-W/2,x1=W/2,z0=g;const double e=hand,xe=e>0?x1:x0;Own whole_(*this);--houses;
        for(int k=0;k<=N;++k){const double y=.15+Hs*k;b.box(x0-Lip,x1+Lip,k<1?-.2:y-S,y,z0-(k?.0:-.02),z0+D+(k?Lip:-.02),Concrete);if(k&&k<N){b.box(x0-Lip,x1+Lip,y-.19,y-.015,0,z0+.01,Concrete);b.box(e>0?xe+Lip:xe-2.24,e>0?xe+2.24:xe-Lip,y-.186,y-.018,0,1.35,Concrete);}}
        for(int k=0;k<N;++k){const double y=.15+Hs*k,y1=y+Hs-S;for(int i=0;i<n;++i){Own own(*this);const double a=x0+i*w1,c=a+w1,s=i%2?1:-1;const double dx=s<0?a+.95:c-.95;std::vector<Hole> F{{dx-.44,dx+.44,y,y+2.1,2}};const double p=s<0?dx+.75:a+.35,r=s<0?c-.35:dx-.75;F.push_back({p,r,y+.95,y+2.1,1});leaf(0,z0,a,c,k?y-.02:-.6,y1+.01,F,(i+k)%2?m0:m1);leaf(2,z0+D,a,c,k?y-.02:-.6,y1+.01,{{a+.5,a+1.7,y+.95,y+2.1,1},{c-1.6,c-.6,y+.95,y+2.1,1}},m0);if(i)leaf(1,a+T/2,z0+T-.01,z0+D-T+.01,k?y-.02:-.6,y1+.01,{},Cast);
                const double zp=z0+D*.5,q=s<0?c-1.15:a+1.15;wall(a+(i?T/2:T)-.01,c-(i+1<n?T/2:T)+.01,zp,.12,y-.02,y1+.01,{{q-.45,q+.45,y,y+2.05,2,-1}},Lime);room({(a+c)/2,y,(z0+zp)/2},"kitchen");room({(a+c)/2,y,(zp+z0+D)/2},"sleeping");
                const bool cool=d.odds(.7);if(cool)cooler({(a+c)/2,y+.3,z0+D},2);const bool box=d.odds(.5);if(box&&k){const double o=(p+r)/2;b.box(o-.45,o+.45,y-.02,y+.42,z0-.30,z0-.02,Plate);b.box(o-.47,o+.47,y+.42,y+.45,z0-.32,z0-.005,Dark);}}
            for(int s:{-1,1}){const bool stair=s==e,free_=(ends&(s>0?2:1))!=0;std::vector<Hole> H;const double zb=z0+D*.76,zk=z0+D*.26;if(!stair&&free_)H.push_back({zk-.5,zk+.5,y+(k?.95:1.15),y+2.1,1});if(stair||free_)H.push_back({zb-.5,zb+.5,y+(k?.95:1.15),y+2.1,1});      // beside the stair nobody can build: that side always has its windows at the back
                leaf(s>0?1:3,s>0?x1:x0,z0+T-.01,z0+D-T+.01,k?y-.02:-.6,y1+.01,H,m0);if(!stair&&free_){const Lot q{x0,x1,z0,z0+D,Hs,0,m0,"kitchen","sleeping",false};sideSkin(q,size_t(k),s,y,y1,H);}}
            if(k){bars({x0+.05,y-.015,.05},{x1-.0,y-.015,.05},6);bars({e>0?x0+.05:x1-.05,y-.015,.1},{e>0?x0+.05:x1-.05,y-.015,z0-.03},6);room({0,y-.015,g*.5},"gallery",true);}}
        const int m=std::max(2,n+1);for(int i=0;i<=m;++i){const double x=x0+.12+(W-.24)*i/m;b.box(x-.07,x+.07,-.6,.15+Hs*N-S+.01,.12,.26,Rust);}b.box(x0-.05,x1+.05,.15+Hs*N-.2,.15+Hs*N-.06,-.12,z0+.02,SheetSlate);
        // the stair outside: up along the house wall to a landing at half height, back beside it to the gallery
        const double sa=xe+e*.62,sb=xe+e*1.70,oa=xe+e*.08,ob=xe+e*2.24,zf=1.35;for(int k=0;k+1<N;++k){const double y=k?.135+Hs*k:0,up=.135+Hs*(k+1)-y,half_=up/2,l=run(half_),z1=zf+l,z2=z1+1.15;
            flight({sa,y,zf},0,half_,1.,Plate);flight({sb,y+half_,z1},M_PI,half_,1.,Plate);b.box(std::min(oa,ob),std::max(oa,ob),y+half_-.16,y+half_-.004,z1+.02,z2,Concrete);bars({std::min(oa,ob)+.05,y+half_-.004,z2-.05},{std::max(oa,ob)-.05,y+half_-.004,z2-.05},6);for(double x:{oa+e*.04,ob-e*.04})bars({x,y+half_-.004,z1+.06},{x,y+half_-.004,z2-.1},6);
            for(double x:{oa+e*.10,ob-e*.10})b.box(x-.06,x+.06,k?y+half_-3.05:-.6,y+half_-.15,z2-.22,z2-.10,Rust);}
        for(int k=1;k<N;++k){const double y=.135+Hs*k;bars({std::min(xe,ob),y,.05},{std::max(xe,ob),y,.05},6);bars({ob-e*.04,y,.1},{ob-e*.04,y,zf-.03},6);if(k+1==N)bars({oa+e*.02,y,zf-.03},{sa+e*.52,y,zf-.03},6);}
        for(double z:{.12,zf-.12})b.box(ob-e*.14-.06,ob-e*.14+.06,-.6,.15+Hs*(N-1)-.17,z-.06,z+.06,Rust);
        for(int i=0;i<n;++i)entries.push_back({x0+(i+.5)*w1,0,-.5});room({0,0,g*.5},"arcade",true);roofY=.15+Hs*N;const Lot q{x0,x1,z0,z0+D,Hs,0,m0,"living","sleeping",false};onRoof(q,0,3);board(-W*.3,W*.3,z0+.4,roofY,1.7);signs.push_back({out({x0+.3,.15+Hs+1.4,-.5}),0,.8,2.3,"blade"});
    }
};
}
