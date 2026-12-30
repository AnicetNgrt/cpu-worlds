#pragma once
// CREVASSE CITY. Frame: x from ice wall to ice wall, y above the bottom of the cleft, z along it. The record is the measured cleft.
// Nothing stands on the ice and no deck touches it: heavy cables run from anchors deep in one wall to anchors deep in the other, and
// the town hangs from them, deck below deck. Ice moves, so every joint has slack and every wall is kept at a distance.
#include "ground.hpp"
namespace civ::rock {
struct Crevasse {
    HouseKit& kit;Record g;unsigned seed;Dice d;Build b;int houses=0,bodies=0;double least=1e9;       // least: smallest distance of a deck from the ice
    static constexpr double clear=35;                                 // metres that stay free between a deck and the ice
    struct Body {double x,z,top,low,hx,hz;std::vector<double> deck;};
    std::vector<Body> all;
    double wall(int e,double y,double z)const{const double most=(g.nx-1)*.5*g.step;for(double x=0;x<most;x+=2)if(g.at(e*x,z)>=y)return e*x;return e*2*most;}
    double rim(double z)const{double q[2];for(int e:{-1,1}){double h=0;const double most=(g.nx-1)*.5*g.step;for(double x=0;x<most;x+=20)h=std::max(h,g.at(e*x,z));q[e>0]=h;}return std::min(q[0],q[1]);}
    static double turnTo(P out){return std::atan2(-out.x,-out.z);}
    Crevasse(HouseKit& k,Record r,unsigned s):kit(k),g(std::move(r)),seed(s),d(s*4099ull+5){
        const double length=std::min(900.,(g.nz-1)*g.step-200);double z=-length/2;bool deep=d.odds(.5);
        while(z<length/2-60){
            const double hz=d.of(36,62),mid=z+hz,R=rim(mid);const double top=R*(deep?d.of(.40,.52):d.of(.60,.76));deep=!deep;z+=2*hz+d.of(16,34);
            const double L=wall(-1,top*.8,mid),Q=wall(1,top*.8,mid);if(Q-L<2*clear+50||Q-L>1500)continue;
            const double x=(L+Q)/2+d.of(-.12,.12)*(Q-L),room=std::min(Q-x,x-L)-clear;const double hx=std::min({d.of(38,70),room,hz*1.5});if(hx<20)continue;
            double under=-1e9;for(int i=-2;i<=2;++i)for(int j=-2;j<=2;++j)under=std::max(under,g.at(x+i*hx/2,mid+j*hz/2));      // the ice below: the cleft climbs at its ends
            const double low=std::max(top-d.of(60,130),under+clear+30);if(top-low<22)continue;
            Body q{x,mid,top,low,hx,hz,{}};hang(q);least=std::min(least,q.deck.back()-under);all.push_back(q);
        }
        for(size_t i=0;i+1<all.size();++i)link(all[i],all[i+1]);
        bodies=int(all.size());
    }
    std::vector<Copy> copies(){
        std::vector<Copy> r=packed(kit,b);
        for(const Body& q:all)std::fprintf(stderr,"rock: quarter at %.0f %.0f %.0f, half %.0f by %.0f, lowest deck %.0f\n",q.x,q.top,q.z,q.hx,q.hz,q.deck.back());
        std::fprintf(stderr,"rock: crevasse city %u, rim %.0f m, %d hanging bodies, %d houses, nearest deck %.0f m from the ice, %zu pieces\n",seed,rim(0),bodies,houses,least,r.size());return r;
    }
    // A cable from wall to wall. Ice creeps under a point load, so before each wall the cable opens into a bridle of four ropes; each ends 16 m
    // inside the ice, with a plate on the wall and a loop of cold brine that keeps the ice hard round it.
    void cable(P low,double y,double z,double r){
        for(int e:{-1,1}){
            const double x=wall(e,y,z);const P from{low.x+e*9.,low.y,z},to{x,y,z};const P knot=to+(from-to).unit()*std::min(34.,(from-to).size()*.3);b.rod(from,knot,r,Dark);
            Solid& k=b.put(Oval,knot,{1.5,1.5,1.5},Rust);(void)k;
            for(int u:{-1,1})for(int v:{-1,1}){const double Y=y+u*8.,Z=z+v*5.,X=wall(e,Y,Z);const P on{X,Y,Z},dir=(on-knot).unit();b.rod(knot,on+dir*16.,r*.55,Dark);
                Solid& s=b.put(Cylinder,on-dir*.2,{1.7,1.1,1.7},Rust);s.v=dir;s.u=(std::abs(dir.y)<.9?P{0,1,0}:P{1,0,0}).cross(dir).unit();s.w=s.u.cross(s.v);
                Solid& o=b.put(Cylinder,on-dir*1.4,{.75,1.0,.75},Dark);o.v=s.v;o.u=s.u;o.w=s.w;}
            for(int v:{-1,1}){const double Z=z+v*5.,a=wall(e,y+8,Z),c=wall(e,y-8,Z);b.pipe({{c+e*5,y-9.6,Z},{c-e*2.2,y-9.6,Z},{a-e*2.2,y+9.6,Z},{a+e*5,y+9.6,Z}},.22,Copper,1.2);}
        }
        b.rod({low.x-9.3,low.y,z},{low.x+9.3,low.y,z},r*1.25,Dark);
    }
    // One hanging quarter. Five forms: 0 bell, wide below; 1 spindle; 2 stair, every deck a step further along the cleft; 3 cluster of three
    // slim stacks round one mast; 4 cone, narrow below, the oldest.
    int last=-1;
    void hang(Body& q){
        int kind=int(d.of(0,4.6));if(kind==last)kind=(kind+1+int(d.of(0,2.99)))%5;last=kind;
        const double head=q.top+d.of(26,38);const int lines=std::max(3,int(q.hz/14));
        const auto one=[&](double t){return kind==0?.52+.48*std::pow(t,.7):kind==1?.42+.58*std::sin(M_PI*(.12+.80*t)):kind==2?.66:1-.5*t;};
        const auto step=[&](double t){return kind==2?(t-.5)*.60*q.hz:0.;};
        for(int i=0;i<lines;++i){const double s=2.*i/(lines-1)-1,z=q.z+q.hz*.8*s;cable({q.x,head,0},head+d.of(45,75),z,.42);const double k=one(0);for(int e:{-1,1})b.rod({q.x+e*9.,head,z},{q.x+e*q.hx*k*.62,q.top+.5,q.z+step(0)+q.hz*k*.72*s},.16,Dark);}
        if(kind==3){
            for(int c=0;c<3;++c){const double a=c*2.0944+d.of(-.2,.2),R=.50,px=q.x+q.hx*R*std::cos(a),pz=q.z+q.hz*R*std::sin(a),f=d.of(.40,.47);const double end=q.low+(q.top-q.low)*d.of(0,.35);double y=q.top-d.of(0,7);int i=0;
                for(int j=0;j<6;++j){const double b_=j*M_PI/3;b.rod({px+q.hx*f*.8*std::cos(b_),end+2,pz+q.hz*f*.8*std::sin(b_)},{px+q.hx*f*.8*std::cos(b_),q.top+1,pz+q.hz*f*.8*std::sin(b_)},.12,Dark);}
                while(y>end){floor(q,px,pz,q.hx*f,q.hz*f,y,d.of(8,11),i);const P to{q.x+(px-q.x)*.42,y-.3,q.z+(pz-q.z)*.42};b.rod({q.x,y-.3,q.z},to,.9,Plate);y-=d.of(8.5,12);++i;}
                b.rod({px,q.top+1,pz},{q.x,q.top+16,q.z},.2,Dark);}
            std::sort(q.deck.begin(),q.deck.end(),[](double a,double c){return a>c;});
        }else{
            double y=q.top;int i=0;while(y>q.low){
                const double t=(q.top-y)/(q.top-q.low),k=one(t)*d.of(.94,1.),hx=q.hx*k,hz=q.hz*k,cx=q.x+d.of(-.05,.05)*q.hx,cz=q.z+step(t),next=d.of(9.5,15);floor(q,cx,cz,hx,hz,y,next,i);
                if(y-next>q.low){const double u=(q.top-y+next)/(q.top-q.low),kk=std::min(k,one(u)*.94);for(int j=0;j<14;++j){const double a=2*M_PI*j/14+.2;b.rod({cx+q.hx*kk*.84*std::cos(a),y-1,cz+q.hz*kk*.84*std::sin(a)},{q.x+q.hx*kk*.84*std::cos(a),y-next,q.z+step(u)+q.hz*kk*.84*std::sin(a)},.11,Dark);}}
                y-=next;++i;}
        }
        const double low=q.deck.back()-8;b.drum(q.x,q.z,low,q.top+6,4.2,4.2,Plate);for(double h=low+3;h<q.top+5;h+=4)b.drum(q.x,q.z,h,h+.35,4.45,4.45,Rust);
        b.dome(q.x,q.z,q.top+6,q.top+9,4.6,3,.3,Copper);b.put(Oval,{q.x,low,q.z},{4.2,5,4.2},Plate);
        for(int j=0;j<3;++j){const double a=j*2.1;b.rod({q.x+2*std::cos(a),low,q.z+2*std::sin(a)},{q.x+2*std::cos(a),low-d.of(12,30),q.z+2*std::sin(a)},.05,Dark);}
        Houses2::hood(b,{q.x,low-6,q.z},.3);
    }
    void floor(Body& q,double cx,double cz,double hx,double hz,double y,double next,int i){
        q.deck.push_back(y);for(int e:{-1,1})least=std::min(least,std::abs(wall(e,y,cz)-cx)-hx);
        slab(cx,cz,hx,hz,y,.9);slab(cx,cz,hx*.9,hz*.9,y-.85,1.1);rail(cx,cz,hx-.3,hz-.3,y);around(cx,cz,hx,hz,y,next-2.6,i);
    }
    void slab(double x,double z,double hx,double hz,double y,double thick){const double M=std::max(hx,hz);(void)M;b.loft(y-thick,y,{x,z,hx-.2,hz-.2,.42*std::min(hx,hz)},{x,z,hx,hz,.42*std::min(hx,hz)},y>0?Plate:Dark);}
    // The edge of a deck: a rectangle with cut corners; points and outward directions.
    template<class F> static void edge(double hx,double hz,F f){
        const double c=.42*std::min(hx,hz);const P p[8]={{hx-c,0,-hz},{hx,0,-hz+c},{hx,0,hz-c},{hx-c,0,hz},{-hx+c,0,hz},{-hx,0,hz-c},{-hx,0,-hz+c},{-hx+c,0,-hz}};
        for(int i=0;i<8;++i){const P a=p[i],e=p[(i+1)%8],t=e-a;P out=P{t.z,0,-t.x}.unit();const P m=(a+e)*.5;if(out.dot(m)<0)out=out*-1.;f(a,e,out);}
    }
    void rail(double x,double z,double hx,double hz,double y){
        edge(hx,hz,[&](P a,P e,P){const P o{x,y,z},t=(e-a).unit();const double l=(e-a).size();for(double h:{.55,1.1})b.rod(o+a+P{0,h,0},o+e+P{0,h,0},.03,Dark);for(double s=0;s<l;s+=1.6)b.rod(o+a+t*s,o+a+t*s+P{0,1.1,0},.03,Dark);
            for(double s=4;s<l;s+=11)Houses2::hood(b,o+a+t*s+P{0,-1.6,0},.13);});
    }
    // Houses along the edge, doors inwards to the warm side, backs to the wind; a second ring where the deck is wide.
    void around(double x,double z,double hx,double hz,double y,double room,int i){
        const double high=3.4*std::max(1,std::min(int(room/3.4),1+int(d.of(0,2.99))));if(room<3.4)return;
        for(int ring=0;ring<2;++ring){
            const double deep=d.of(7,9),in=2.2+ring*(deep+4.5);if(std::min(hx,hz)-in-deep<7)break;
            edge(hx-in-deep/2,hz-in-deep/2,[&](P a,P e,P out){const P t=(e-a).unit();const double l=(e-a).size()-deep*.5;for(double s=deep*.25;s<l-4.5;){const double w=std::min(d.of(5.5,11),l-s);if(w<4.5)break;const P c=a+t*(s+w/2);s+=w+.1;if(!d.odds(ring?.55:.84))continue;
                const double h=std::min(room,high+(d.odds(.3)?3.4:0));house(kit,b,{x+c.x,y,z+c.z},turnTo(out*(ring?1.:-1.)),w-.1,deep,h,i<2?0:i<5?2:4,seed);++houses;}});
        }
    }
    // Between two quarters: hanging foot bridges with slack in them, never straight, and a lift where they lie at different depths.
    void link(const Body& p,const Body& q){
        for(double y:p.deck){double best=1e9,to=0;for(double u:q.deck)if(std::abs(u-y)<best){best=std::abs(u-y);to=u;}if(best>7||!d.odds(.6))continue;
            const P a{p.x+d.of(-.2,.2)*p.hx,y,p.z+p.hz*.60},e{q.x+d.of(-.2,.2)*q.hx,to,q.z-q.hz*.60};bridge(a,e);}
        const Body& up=p.top>q.top?p:q;const Body& down=p.top>q.top?q:p;const double z=(p.z+p.hz+q.z-q.hz)/2,x=(up.x+down.x)/2,y0=down.low-10,y1=up.top+30;
        cable({x,y1,0},y1+50,z,.3);for(int e:{-1,1})b.rod({x+e*2.2,y0,z},{x+e*2.2,y1,z},.08,Dark);b.box(x-3,x+3,y0-2,y0,z-1.4,z+1.4,Rust);
        const double y=y0+(y1-y0)*d.of(.25,.7);b.loft(y,y+3.2,{x,z,1.9,1.7,.5},{x,z,1.7,1.5,.5},Plate);for(int e:{-1,1})b.box(x-1.5,x+1.5,y+1,y+2.4,z+e*1.62-.03,z+e*1.62+.03,Pane);Houses2::hood(b,{x,y+2.7,z},.1);
    }
    void bridge(P a,P e){
        const double l=(e-a).size();if(l<4||l>220)return;const P t=P{e.x-a.x,0,e.z-a.z}.unit(),w{-t.z,0,t.x};const double sag=l*.06;const int n=int(l/1.1);const auto at=[&](double s){return a+(e-a)*s-P{0,4*sag*s*(1-s),0};};
        for(int i=0;i<n;++i){const P p=at((i+.5)/n);b.at=p;b.yaw=std::atan2(-t.z,t.x);b.box(-l/n/2+.03,l/n/2-.03,-.1,0,-1.3,1.3,Timber);b.at={};b.yaw=0;}
        const P m=(a+e)*.5-P{0,2*sag,0};for(int k:{-1,1}){const P o=w*(1.35*k);b.tube(a+o+P{0,1.15,0},m+o+P{0,1.15,0},e+o+P{0,1.15,0},.05,Dark);b.tube(a+o,m+o,e+o,.07,Dark);for(int i=0;i<=n;i+=2){const P p=at(double(i)/n)+o;b.rod(p,p+P{0,1.15,0},.018,Dark);}}
    }
};
}
