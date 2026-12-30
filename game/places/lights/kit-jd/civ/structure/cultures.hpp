#pragma once
// Ways of building besides the monoliths' (steps.hpp). Neither of them ever starts from a block that is split.
#include "sure.hpp"
#include "steps.hpp"
namespace civ {
// Terrace gardeners. A slab is a rounded, uneven leaf on its own stems; the next one is smaller, turned and pushed
// aside, so every slab leaves a planted edge. Rooms stand back under it, in shade, behind open galleries.
struct Gardener {
    Library& lib;Build& b;Dice& d;int mat=White;int room=-1,tub=-1,vine=-1,parapet=-1;
    Gardener(Library& l,Build& b_,Dice& d_):lib(l),b(b_),d(d_){
        Build p;Dice q(9);                                      // 4 m bay of a curved front: glass between fins, a rail, a planter
        p.box(-2,2,0,3.7,2.2,2.6,Pane);for(double x:{-2.,-.7,.9})p.box(x-.09,x+.09,0,3.7,1.7,2.2,Bark);p.box(-2,2,3.3,3.7,1.6,2.3,White);room=l.f.add(p.take());
        p.box(-2,2,0,.55,0,.7,White);for(int i=0;i<9;++i){const P q0_{q.of(-1.9,1.9),.6+q.of(0,.5),q.of(.05,.6)};const P q1_{q.of(.3,.7),q.of(.25,.7),q.of(.25,.5)};p.put(Oval,q0_,q1_,Leaf,q.of(0,3));}p.box(-2,2,1.15,1.21,.72,.78,Dark);tub=l.f.add(p.take());
        for(int i=0;i<12;++i){const double y=[&]{const auto q0_=-q.of(0,1);return q0_*q.of(0,1);}()*11;{const P q0_{q.of(-1.7,1.7),y,q.of(-.35,.1)};const P q1_{q.of(.25,.6),q.of(.5,1.5),q.of(.2,.4)};p.put(Oval,q0_,q1_,Leaf,q.of(0,3));}}vine=l.f.add(p.take());
    }
    // Rounded plan: x = X cos^k, z = Z sin^k. n points along the edge with outward normals.
    template<class F> void edge(double X,double Z,double turn,double unit,F f){
        auto pt=[&](double a){auto pw=[](double c){return (c<0?-1:1)*sure::pow(std::abs(c),.72);};const double x=X*pw(sure::cos(a)),z=Z*pw(sure::sin(a));return P{x*sure::cos(turn)+z*sure::sin(turn),0,z*sure::cos(turn)-x*sure::sin(turn)};};
        double a=0;while(a<2*M_PI){double e=a+.01;while((pt(e)-pt(a)).size()<unit&&e<a+.8)e+=.004;const P p=pt(a),q=pt(e),t=(q-p).unit();f((p+q)*.5,sure::atan2(t.z,-t.x)+M_PI,(q-p).size()/unit);a=e;}
    }
    void leaf(P c,double X,double Z,double turn,double y0,double y1){                      // slab: three crossed rounded pieces
        for(int i=0;i<3;++i){const double u=i==0?1:i==1?.93:.70,v=i==0?.70:i==1?.93:1;b.put(i==1?Cylinder:Loft,{c.x,(y0+y1)/2,c.z},{X*u,(y1-y0)/2,Z*v},mat,turn);if(i!=1){auto& s=b.all.back();const double M=std::max(X*u,Z*v),k[8]={X*u/M,Z*v/M,0,0,0,0,.22*std::min(X*u,Z*v)/M,0};s.h.x=s.h.z=M;std::copy(k,k+8,s.s);}}
    }
    void house(double x0,double x1,double z0,double z1,double y,double tall){
        P c{(x0+x1)/2,0,(z0+z1)/2};double X=(x1-x0)/2,Z=(z1-z0)/2,turn=0;const double top=y+tall;bool first=true;
        while(y<top-6&&std::min(X,Z)>9){
            const int storeys=first?2:1+int(d.of(0,3.4));const double h=4.1*storeys,in=first?std::min(X,Z)*.3:3.2,Xi=X-in,Zi=Z-in;
            // stems carry the slab above; the ground floor stays open between them
            const int stems=std::max(3,int(X*Z/260));for(int i=0;i<stems;++i){const double a=i*2.39996,r=.78*std::sqrt((i+.5)/stems);const P q{c.x+X*r*sure::cos(a),0,c.z+Z*r*sure::sin(a)};const double w=std::min(5.5,.16*std::min(X,Z));b.flare(q.x,q.z,y-.2,y+h+.1,w*.2,w,w,false,mat);}
            for(int s=0;s<storeys;++s){
                const double yy=y+4.1*s;if(s){leaf(c,Xi+1.6,Zi+1.6,turn,yy-.4,yy);}
                edge(Xi,Zi,turn,4,[&](P p,double a,double k){if(!first||d.odds(.45))b.place(room,{c.x+p.x,yy,c.z+p.z},a,k,1.08,1,unsigned(d.next()));if(s)b.place(lib.rail,{c.x+p.x-2*sure::cos(a),yy,c.z+p.z+2*sure::sin(a)},a,k*.66);});
            }
            y+=h;leaf(c,X,Z,turn,y-.9,y);const double bare=d.of(0,6.28);
            edge(X,Z,turn,4,[&](P p,double a,double k){const double w=sure::atan2(p.z,p.x);if(sure::cos(w-bare)>.8)return;b.place(tub,{c.x+p.x,y,c.z+p.z},a,k,1,1,unsigned(d.next()));if(sure::sin(3*w+bare)>.1)b.place(vine,{c.x+p.x,y-.2,c.z+p.z},a,k,d.of(.4,1.5));});
            const double s=d.of(.66,.9),nX=X*s,nZ=Z*d.of(.66,.9);const P go{(X-nX)*d.of(-.85,.85),0,(Z-nZ)*d.of(-.2,.9)};
            for(int i=0;i<int(X*Z/170);++i){const double a=d.of(0,6.28),r=d.of(.8,.93);const P q{X*r*sure::cos(a),0,Z*r*sure::sin(a)};if(sure::hypot((q.x-go.x)/nX,(q.z-go.z)/nZ)>1.12){const auto q0_=lib.tree[int(d.of(0,3.99))];const auto q1_=d.of(.4,.8);const auto q2_=d.of(.45,.85);b.place(q0_,{c.x+q.x,y,c.z+q.z},a,q1_,q2_,d.of(.4,.8));}}
            b.place(lib.crowd,{c.x+X*d.of(-.5,.5),y,c.z-Z*.9},0,.6);c=c+go;X=nX;Z=nZ;turn+=d.of(-.3,.3);first=false;
        }
        for(int i=0;i<4+int(X*Z/60);++i){const auto q0_=lib.tree[int(d.of(0,3.99))];const P q1_{c.x+X*d.of(-.7,.7),y,c.z+Z*d.of(-.7,.7)};const auto q2_=d.of(0,6);const auto q3_=d.of(.6,1);const auto q4_=d.of(.6,1.1);b.place(q0_,q1_,q2_,q3_,q4_,d.of(.6,1));}
    }
};
// Neon stack. Frames of posts and thin plates, filled cell by cell by different hands; things are pushed out over the
// edge on brackets and hung beneath; pipes, signs and stairs run outside. No whole wall belongs to one builder.
struct Stacker {
    Library& lib;Build& b;Dice& d;int cell[7],pipe=-1,sign[2],aerial=-1;
    Stacker(Library& l,Build& b_,Dice& d_):lib(l),b(b_),d(d_){
        Build p;Dice q(4);                                      // cells 6 m wide, 3.6 m high, front at z = 0
        auto shell=[&](int m,double z){p.box(-3,3,0,.18,z,6,Dark);p.box(-3,3,3.42,3.6,z,6,Dark);p.box(-3,-2.85,0,3.6,z,6,m);p.box(2.85,3,0,3.6,z,6,m);p.box(-3,3,0,3.6,5.6,6,m);};
        shell(Dark,0);p.box(-2.8,2.8,.9,3,.5,.7,Pane);p.box(-2.8,2.8,.18,.9,.4,.7,Rust);for(int i=0;i<5;++i)p.box(-2.8+1.4*i-.05,-2.8+1.4*i+.05,.9,3,.4,.6,Dark);cell[0]=l.f.add(p.take());
        shell(Lime,-1.3);p.place(l.rail,{-3,.2,-1.25});p.box(-2.8,-.4,.2,2.9,1.1,1.3,Pane);p.box(-.4,2.8,.2,3.4,1.1,1.3,Lime);p.box(.6,2.,1.2,2.4,1,1.2,Pane);p.box(1.2,2.2,.2,1.,.3,.9,White);cell[1]=l.f.add(p.take());
        shell(White,.3);p.box(-2.8,2.8,.2,3.4,.9,1.1,White);p.box(-2.2,-.9,1,2.5,.75,1,Pane);p.box(.5,1.9,1,2.5,.75,1,Pane);p.box(-.5,.2,.9,1.6,.2,.9,Dark);p.box(2,2.7,2.2,2.9,.1,.9,Dark);cell[2]=l.f.add(p.take());
        shell(Rust,-.9);for(int i=0;i<14;++i)p.box(-2.8+.4*i,-2.8+.4*i+.22,.2,3.4,-.7,-.55,Rust);p.box(-1,1,1.2,2.6,-.78,-.6,Pane);cell[3]=l.f.add(p.take());
        shell(Dark,0);p.box(-2.8,2.8,.18,.5,3,5.6,Dark);p.person(-1,.2,1.4);p.person(.4,.2,1.9,Hull);p.box(-2.6,-1.6,.2,1.2,3,3.6,Copper);cell[4]=l.f.add(p.take());   // open, somebody lives in it
        shell(Copper,-2.2);p.box(-2.8,2.8,.2,1.1,-2.1,-1.9,Copper);p.box(-2.8,2.8,1.1,3.1,-2.05,-1.95,Pane);p.rod({-2.6,0,-2.},{-2.6,-2.6,.4},.09,Dark);p.rod({2.6,0,-2.},{2.6,-2.6,.4},.09,Dark);cell[5]=l.f.add(p.take());
        shell(Lime,0);p.box(-2.8,2.8,.2,3.4,.6,.8,Lime);for(int i=0;i<4;++i)p.box(-2.4+1.3*i,-2.4+1.3*i+.8,1.3,2.5,.45,.7,i%3?Pane:Rust);p.put(Oval,{1.8,3.,.3},{.6,.6,.2},Hull);cell[6]=l.f.add(p.take());
        for(int i=0;i<3;++i)p.rod({.45*i,0,-.2-.1*i},{.45*i,24,-.2-.1*i},.09+.05*i,i==1?Copper:Dark);for(int i=0;i<8;++i)p.box(-.2,1.2,3*i,3*i+.12,-.1,.3,Dark);pipe=l.f.add(p.take());
        for(int v=0;v<2;++v){p.box(v?-7:-1.2,v?7:1.2,0,v?4.2:15,-.6,-.2,Dark);if(v)for(int i=0;i<6;++i)p.box(-6.4+2.2*i,-5+2.2*i,.8,3.4,-.7,-.55,i%2?Coat:Hull);else for(int i=0;i<6;++i)p.box(-.8,.8,.7+2.4*i,2.4+2.4*i,-.7,-.55,i%3?Coat:Hull);sign[v]=l.f.add(p.take());}
        for(int i=0;i<4;++i){p.rod({i*.9,0,i*.4},{i*.9,q.of(5,17),i*.4},.06,Dark);p.put(Oval,{i*.9,4+q.of(0,2),i*.4-.4},{.7,.7,.15},Hull);}aerial=l.f.add(p.take());
    }
    // One front, z into it: every group of cells was filled by somebody else, some never.
    void front(double w,double y0,double y1){
        const int nx=std::max(1,int(std::lround(w/6))),ny=std::max(1,int(std::lround((y1-y0)/3.6)));const double sx=w/nx,sy=(y1-y0)/ny;std::vector<int> who(size_t(nx)*ny,-2);
        for(int j=0;j<ny;++j)for(int i=0;i<nx;++i)if(who[j*nx+i]==-2){const int a=1+int([&]{const auto q0_=d.of(0,1);return q0_*d.of(0,1);}()*7),c=1+int([&]{const auto q0_=d.of(0,1);return q0_*d.of(0,1);}()*5),k=d.odds(.13)?-1:int(d.of(0,6.99));const double out=d.odds(.17)?-d.of(1.5,6):0;
            for(int v=j;v<std::min(ny,j+c);++v)for(int u=i;u<std::min(nx,i+a);++u)if(who[v*nx+u]==-2){who[v*nx+u]=k;if(k>=0){const auto q0_=cell[d.odds(.14)?int(d.of(0,6.99)):k];b.place(q0_,{sx*(u+.5),y0+sy*v,out},0,sx/6,sy/3.6,1,unsigned(d.next()));}}
            if(out<0&&k>=0){const double q=sx*std::min(a,nx-i);b.box(sx*i,sx*i+q,y0+sy*j-.5,y0+sy*j,out,3,Dark);for(double e:{.5,q-.5})b.rod({sx*i+e,y0+sy*j-.4,out+.5},{sx*i+e,y0+sy*j-4.5,.4},.16,Rust);}}
        for(int i=0;i<=nx;i+=2)b.box(sx*i-.35,sx*i+.35,y0,y1,-.15,.7,Dark);
        for(int i=0;i<int(w/19);++i)if(y1-y0>12)b.place(pipe,{d.of(1,w-2),y0,-.3},0,1,(y1-y0)/24);
        if(w>16&&d.odds(.6)){const P q0_{d.of(2,w-2),y0+d.of(0,1)*std::max(0.,y1-y0-16),-1};const auto q1_=d.of(.8,1.6);b.place(sign[0],q0_,0,q1_,d.of(.7,1.4));}if(w>30&&d.odds(.5)){const P q0_{d.of(8,w-8),y1-d.of(2,6),-1};const auto q1_=d.of(.9,1.8);b.place(sign[1],q0_,0,q1_,d.of(.8,1.5));}
    }
    void frontAt(double x,double z,double spin,double w,double y0,double y1){const P at=b.at;const double yaw=b.yaw;b.at=at+b.turn({x,0,z});b.yaw=yaw+spin;front(w,y0,y1);b.at=at;b.yaw=yaw;}
    // A deck with what stands on it. Bodies grow sideways over the edge as well as up.
    void lot(double x0,double x1,double z0,double z1,double y0,double y1){
        b.box(x0-1.5,x1+1.5,y0-1.3,y0,z0-2.5,z1+1,Dark);b.box(x0+5.5,x1-5.5,y0,y1,z0+5.5,z1,Dark);frontAt(x0,z0,0,x1-x0,y0,y1);frontAt(x0,z1,M_PI/2,z1-z0,y0,y1);frontAt(x1,z0,-M_PI/2,z1-z0,y0,y1);
        for(double x=x0-1;x+6<x1+1;x+=6)if(d.odds(.7))b.place(lib.rail,{x,y0,z0-2.3});b.place(lib.crowd,{(x0+x1)/2,y0,z0-1.2},0,std::min(1.,(x1-x0)/20));
    }
    void house(double x0,double x1,double z0,double z1,double y,double tall){
        const double top=y+tall;while(y<top-6){
            const double h=std::min(top-y,d.of(3,11)*3.6),w=x1-x0,q=z1-z0;double a=x0,e=x1;
            while(a<e-11){const double u=std::min(e-a,d.of(14,46)),in=d.of(-7,9),g=d.odds(.2)?d.of(3,8):0,up=d.odds(.3)?h*d.of(.55,.9):h;if(u-g>10)lot(a,a+u-g,z0+in,z1-d.of(0,6),y,y+up-1.4);a+=u;}
            y+=h;if(d.odds(.55)){(d.odds(.5)?x0:x1)+=0;if(d.odds(.5))x0+=w*d.of(-.10,.22);else x1-=w*d.of(-.10,.22);}z0+=q*d.of(-.05,.12);if(x1-x0<16||z1-z0<16)break;
        }
        b.box(x0,x1,y-.6,y,z0,z1,Dark);for(int i=0;i<1+int((x1-x0)/16);++i){const double x=d.of(x0+3,x1-3),z=d.of(z0+3,z1-3);if(d.odds(.4)){{const auto q0_=y+d.of(5,9);b.drum(x,z,y+1.6,q0_,2.4,2.4,d.odds(.5)?Rust:White);}for(int k=0;k<4;++k)b.rod({x+1.8*sure::cos(k*1.57),y,z+1.8*sure::sin(k*1.57)},{x+1.6*sure::cos(k*1.57),y+1.8,z+1.6*sure::sin(k*1.57)},.14,Dark);}else {const auto q0_=d.of(0,6);b.place(aerial,{x,y,z},q0_,1,d.of(.8,2));}}
    }
};
// One house of each of the three cultures on one street, equal ground and height: the test of difference.
inline Setting street3(Build& b,Library& lib,double H,uint64_t seed){
    Dice d(seed);const double g=10,q=.62*H;Monolith m{lib,b,d};Gardener t(lib,b,d);Stacker n(lib,b,d);const double far=.95*H+40;
    b.box(-2.2*H-40,2.2*H+40,-40,g-.03,-far-60,.8*H,Pave);for(double x=-2*H-60;x<2*H+60;x+=96)b.place(lib.street,{x,g,-24},M_PI/2,1,1,1,unsigned(x+7777));
    const double x=-1.05*H;{                                                                       // monolith: lying slab on two unequal arches, with one deep slit
        const double a=x-.5*q,w=q;for(int i=0;i<2;++i){const double r=w*(i?.13:.24),c=a+w*(i?.80:.33);for(int s:{-1,1})b.box(s<0?c-r-w*.08:c+r,s<0?c-r:c+r+w*.08,g,g+.12*H,0,.5*H,Sand);b.arch(c,.25*H,g+.12*H,g+.12*H+r*1.15,r+w*.08+(i?.02*w:.01*w),.25*H,r,r*.95,Kit::Rise,Sand);}
        m.block(a,a+w,g+.12*H+.24*w*1.15,g+.62*H,0,.5*H);m.block(a+.1*w,a+.62*w,g+.62*H+14,g+H,.06*H,.4*H);b.box(a+.14*w,a+.58*w,g+.62*H,g+.62*H+14,.1*H,.36*H,Dark);
    }
    t.house(-.5*q,.5*q,0,.5*H,g,H);n.house(-x-.5*q,-x+.5*q,0,.45*H,g+8,H);for(int i=0;i<6;++i)b.box(-x-.5*q+i*q/5.4,-x-.5*q+i*q/5.4+4,g,g+7,1,.4*H,Dark);
    return {"three cultures",0,-1500,90,{.05*H,g+1.8,-far},{0,g+.42*H,0},86};
}
}
