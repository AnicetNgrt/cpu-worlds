#pragma once
// A body of a kilometre: mass first, facing second. Several great masses of different age stand apart and in depth on an open
// vaulted hall; courts 100 to 200 m deep between them, planted terraces and free towers in front, every top a different use.
// Stored through one more library level: whole panels of 96 x 96 m. Large walls stay quiet; panels stand on them in bands.
#include "sure.hpp"
#include "works.hpp"
namespace civ {
struct Massif {
    Library& lib;const Houses& hs;Build& b;Dice& d;int panel[8],bridge;double s,g=10;       // s: size against 1,000 m, g: level of the ground
    Massif(Library& l,const Houses& h,Build& b_,Dice& d_,double H):lib(l),hs(h),b(b_),d(d_),s(H/1000){
        for(int v=0;v<8;++v){Build p;Dice q(900+v);Monolith m{lib,p,q};m.mat=v%3==0?Lime:v%3==1?Sand:Ashlar;m.wall(0,96,0,96,10,[](double,double){return false;});panel[v]=lib.f.add(p.take());}
        bridge=lib.span;
    }
    // A wall of a mass: in bands, not everywhere. Frame as in Monolith::wallAt; the panels stand 10 m proud of the mass.
    void face(double x,double z,double spin,double w,double y0,double y1,double share){
        if(w<40||y1-y0<40)return;const P at=b.at;const double yaw=b.yaw;b.at=at+b.turn({x,0,z});b.yaw=yaw+spin;const int nx=std::max(1,int(std::lround(w/96))),ny=std::max(1,int(std::lround((y1-y0)/96)));const double sx=w/nx,sy=(y1-y0)/ny;
        const int band=int(d.of(0,nx-.001)),belt=int(d.of(0,ny-.001));
        for(int i=0;i<nx;++i)for(int j=0;j<ny;++j)if(d.odds((i==band||j==belt)?std::min(1.,share*2.1):share*.35)){const auto q0_=panel[int(d.of(0,7.999))];b.place(q0_,{sx*i,y0+sy*j,-10},0,sx/96,sy/96,1,unsigned(d.next()));}
        b.at=at;b.yaw=yaw;
    }
    void mass(double x0,double x1,double y0,double y1,double z0,double z1,int mat,double share){
        b.box(x0,x1,y0,y1,z0,z1,mat);b.box(x0-2,x1+2,y1-5,y1,z0-2,z1,Lime);face(x0,z0,0,x1-x0,y0,y1,share);face(x0,z1,M_PI/2,z1-z0,y0,y1,share*.8);face(x1,z0,-M_PI/2,z1-z0,y0,y1,share*.8);
    }
    void garden(double x0,double x1,double y,double z0,double z1){          // deep beds with paths between them
        const int nx=std::max(1,int((x1-x0)/46)),nz=std::max(1,int((z1-z0)/30));const double sx=(x1-x0)/nx,sz=(z1-z0)/nz;for(int i=0;i<nx;++i)for(int j=0;j<nz;++j)if(!d.odds(.18)){const double a=x0+sx*i+3,e=x0+sx*(i+1)-3,p=z0+sz*j+3,q=z0+sz*(j+1)-3-d.of(0,.35)*sz;b.box(a-.5,e+.5,y,y+1,p-.5,q+.5,Ashlar);b.bed(a,e,y+1.02,p,q,1.8,60,.6,.7,j==0);}
        for(double x=x0+12;x<x1-12;x+=70)b.place(lib.crowd,{x,y,z0+1.6});
    }
    void rail(double x0,double x1,double y,double z){b.box(x0,x1,y,y+1.1,z,z+.6,Ashlar);}
    void village(double x0,double x1,double y,double z0,double z1,double low,double high){          // houses on a top, denser to one end
        for(double x=x0+2;x<x1-20;){const double w=std::min(d.of(34,70),x1-x-1),h=sure::exp(d.of(sure::log(low),sure::log(high)));hs.put(b,d,x+w/2,y,z0+d.of(0,14),w,std::min(42.,z1-z0-15),h,0);x+=w+d.of(3,16);}
    }
    void harbour(double x,double y,double z,double r,double stem){          // a landing plate on one stem, ships on it
        b.flare(x,z,y,y+stem,r*.28,r*.72,r*.72,false,Lime);b.drum(x,z,y+stem,y+stem+5,r,r,Sand);b.ring(x,z,y+stem+5,y+stem+6.1,r,r,.7,Bronze);const int n=std::max(3,int(r/9));for(int i=0;i<n;++i){const double a=6.283*(i+.3)/n;if(d.odds(.75))b.place(lib.shuttle,{x+.68*r*sure::cos(a),y+stem+6.6,z+.68*r*sure::sin(a)},-a+M_PI/2);b.place(lib.lamp,{x+.94*r*sure::cos(a+.3),y+stem+5,z+.94*r*sure::sin(a+.3)},-a);}
        b.drum(x,z,y+stem+5,y+stem+19,r*.16,r*.16,Copper);
    }
    Setting build(){
        const auto X=[&](double v){return v*s;};const double base=g+90*s,c=-100*s,D0=-150*s,D1=330*s;
        // The hall below: groined vaults on thick pillars, open on all sides. Streets and trams run through it.
        for(int side=0;side<2;++side){const double x0=X(side?130:-640),x1=X(side?640:-330);const int n=std::max(1,int(std::lround((x1-x0)/(102*s)))),m=5;const double sx=(x1-x0)/n,sz=(D1-D0)/m;
            for(int i=0;i<n;++i)for(int j=0;j<m;++j){const double x=x0+sx*(i+.5),z=D0+sz*(j+.5),q=g+34*s;b.groin(x,z,q,base,sx/2,sz/2,sx*.40,50*s,sz*.40,50*s,Ashlar);}
            for(int i=0;i<=n;++i)for(int j=0;j<=m;++j){const double x=x0+sx*i,z=D0+sz*j,hx=sx*.1*(i&&i<n?1:.5),hz=sz*.1*(j&&j<m?1:.5),ox=i==0?hx:i==n?-hx:0,oz=j==0?hz:j==m?-hz:0;b.loft(-40,g+34*s,{x+ox,z+oz,hx*1.12,hz*1.12},{x+ox,z+oz,hx,hz},Ashlar);}
            b.box(x0,x1,base-.8,base,D0,D1,Pave);rail(x0,x1,base,D0);
            for(int i=0;i<int((x1-x0)/90);++i)b.place(hs.avenue[i%2],{x0+45+90*i-45,g,(D0+D1)/2-40*s},M_PI/2,1,1,90/96.,unsigned(i));}
        // The gate: the oldest mass, one arch down to the ground, its ring one exact stone band.
        const double r=140*s,spring=g+150*s,rise=230*s,z0=X(-20),z1=X(300),top=g+640*s;for(int e:{-1,1}){const double a=e<0?X(-330):c+r,q=e<0?c-r:X(130);b.box(a,q,-40,spring,z0,z1,Sand);b.box(a-3,q+3,-40,g+3,z0-4,z1,Ashlar);}
        b.arch(c,(z0+z1)/2,spring,top,230*s,(z1-z0)/2,r,rise,Kit::Round,Sand);b.box(X(-330)-2,X(130)+2,top-6,top,z0-3,z1,Lime);
        for(int k=0;k<3;++k){const double w=(k?6:16)*s,zc=k?z0+(z1-z0)*k/2.6:z0-1;Solid& q=b.put(Arch,{c,spring+(rise+w)/2,zc},{r+w,(rise+w)/2,(k?4:9)*s},Ashlar);const double hy=(rise+w)/2,v[8]={0,-1,(k?r-5*s:r-.2)/(r+w),(k?rise-5*s:rise-.2)/hy,0,-1,1,2};std::copy(v,v+8,q.s);}
        face(X(-330),z0,0,X(-240)-X(-330),g,top,.75);face(X(40),z0,0,X(90),g,top,.55);face(X(-330),z0,0,X(460),spring+rise+20*s,top,.45);face(X(-330),z1,M_PI/2,z1-z0,base,top,.3);face(X(130),z0,-M_PI/2,z1-z0,base,top,.4);
        face(c+r,z1,M_PI/2,z1-z0,g,spring,.9);face(c-r,z0,-M_PI/2,z1-z0,g,spring,.9);for(int e=0;e<2;++e)for(int i=0;i<3;++i)b.place(bridge,{c-r+2*r/3*i,g+(e?205:128)*s,z0+(e?210:70)*s},M_PI/2,1,1,2*r/3/96,unsigned(i+9*e));
        // Second age: a set-back mass on the gate, courts to both sides of it. Third age: a slim peak with a dome.
        mass(X(-262),X(-30),top,g+812*s,X(70),X(270),Lime,.5);mass(X(-205),X(-98),g+812*s,g+925*s,X(110),X(215),Plaster,.7);b.drum(X(-151),X(162),g+925*s,g+945*s,X(46),X(46),Ashlar);b.dome(X(-151),X(162),g+945*s,g+985*s,X(44),40*s,3*s,Copper);b.rod({X(-151),g+984*s,X(162)},{X(-151),g+1000*s+14,X(162)},1.1,Bronze);
        garden(X(-326),X(126),top,z0+2,X(66));rail(X(-330),X(130),top,z0-2);village(X(-20),X(128),top,X(90),X(290),40,150);harbour(X(76),top,X(24),52*s+8,46*s);garden(X(-258),X(-206),g+812*s,X(74),X(260));village(X(-96),X(-32),g+812*s,X(100),X(260),24,70);
        // Left: a broad mass behind a deep planted terrace, stepped gardens climbing its foot.
        mass(X(-620),X(-342),base,g+430*s,X(-30),X(240),Ashlar,.5);garden(X(-560),X(-346),g+430*s,X(-26),X(40));village(X(-616),X(-350),g+430*s,X(60),X(230),28,120);rail(X(-620),X(-342),g+430*s,X(-31));
        const auto steps=[&](double x0,double x1,double z,int n){for(int k=0;k<n;++k)for(double x=x0+k*d.of(6,30);x+48<=x1-k*d.of(0,40);x+=48){const auto q0_=hs.terrace[d.odds(.6)];b.place(q0_,{x,base+23.7*k,z-14*(n-k)-10},0,1,1,1,unsigned(d.next()));}};
        steps(X(-616),X(-350),X(-30),3);garden(X(-634),X(-336),base,D0+3,X(-30)-56);
        // Right: a mass set far back behind a court of 200 m, and one that comes forward again and ends low, in gardens.
        mass(X(142),X(410),base,g+560*s,X(80),X(320),Sand,.5);village(X(146),X(400),g+560*s,X(90),X(300),60,230);rail(X(142),X(410),g+560*s,X(79));steps(X(150),X(404),X(80),2);garden(X(140),X(400),base,D0+3,X(80)-44);
        mass(X(424),X(640),base,g+300*s,X(-140),X(200),Lime,.45);garden(X(428),X(636),g+300*s,X(-136),X(20));village(X(430),X(632),g+300*s,X(40),X(190),20,60);rail(X(424),X(640),g+300*s,X(-141));
        // Free towers before the body, tied to it by streets in the air. They stand on open feet.
        struct Tower{double x,z,h,w;};for(const Tower& t:{Tower{255,-265,520,74},Tower{-450,-275,335,62}}){
            const double w=std::max(30.,X(t.w)),x=X(t.x),z=X(t.z),q=g+60*s,h=g+t.h*s;for(int i:{-1,1})for(int j:{-1,1})b.loft(-40,q,{x+i*w*.36,z+j*w*.36,w*.12,w*.12},{x+i*w*.36,z+j*w*.36,w*.14,w*.14},Ashlar);
            b.groin(x,z,q-w*.34,q+8,w/2,w/2,w*.3,w*.3,w*.3,w*.3,Ashlar);mass(x-w/2,x+w/2,q+8,h,z-w/2,z+w/2,t.x>0?Lime:Sand,.8);harbour(x,h,z,w*.52,26*s+6);
            const double y=g+(t.x>0?262:210)*s,to=t.x>0?X(80):X(-30),from=z+w/2;const int n=std::max(1,int(std::ceil((to-from)/110)));for(int i=0;i<n;++i)b.place(bridge,{x,y,from+(to-from)*i/n},0,.8,1,(to-from)/n/96,unsigned(i+50));for(int i=1;i<n;++i)b.loft(-40,y-13,{x,from+(to-from)*i/n,7,4,1},{x,from+(to-from)*i/n,5,3,1},Ashlar);}
        // Streets: from the viewer through the gate, one along the front, low houses beside it.
        const double far=1080*s+160,eye=D0-820*s-20;b.box(X(-760),X(760),-40,g-.05,D0-190*s-40,D1+40,Pave);b.box(c-14,c+14,-40,g-1.4,-far-40,D0,Pave);
        for(double z=-far;z<D1;z+=96)b.place(hs.avenue[int(z/96)&1],{c,g,z},0,1,1,1,unsigned(z+9999));for(double x=X(-700);x<X(700);x+=96)if(std::abs(x+48-c)>60)b.place(hs.avenue[int(x/96)&1],{x,g+.03,D0-150*s-30},M_PI/2,1,1,1,unsigned(x+7777));
        for(int e:{-1,1})for(double z=D0-230*s-60;z>-far+60;){const double w=d.of(40,66),h=d.of(14,38);if(d.odds(.8)){b.box(e>0?c+14:c-56,e>0?c+56:c-14,-40,g,z-w,z,Pave);hs.put(b,d,c+e*(14+36*e*0+0),g,z-w/2,w,36,h,0);Copy& q=b.copies.back();const double sp=e>0?-M_PI/2:M_PI/2;const P o=e>0?P{c+51,g,z-w}:P{c-51,g,z};q.at=b.at+b.turn(o);q.u=b.turn({sure::cos(sp),0,-sure::sin(sp)});q.w=b.turn({sure::sin(sp),0,sure::cos(sp)});}z-=w+d.of(4,30);}
        for(int i=0;i<int(6+40*s);++i){const P q0_{c+d.of(-560,560)*s,g+d.of(120,760)*s,D0-d.of(40,420)*s};b.place(lib.shuttle,q0_,d.of(-.4,.4)+(i%2?M_PI/2:-M_PI/2));}
        return {"a grown body of one kilometre",0,-1700,90,{c+3.35,g+1.7,eye},{c+.06*s*1000,g+430*s,0},78};
    }
};
inline Setting massif(Build& b,Library& lib,double H,uint64_t seed,bool high){
    const Houses hs(lib,seed);Dice d(seed*7+3);Massif m(lib,hs,b,d,H);Setting s=m.build();if(high){s.eye={-1.02*H,.62*H,-1.25*H};s.aim={-.02*H,.40*H,.02*H};s.fov=58;}return s;
}
}
