#pragma once
// LAVA BRIDGE CITY. Frame: x from wall to wall, y above the lake, z across. Three arches in a row, each a pair of thick ribs.
// Where an arch is lower than the street, the street stands on it by piers and vaults; where it is higher, the street hangs from it.
// The two feet in the lake stand on rock that is cooled on purpose: copper lines run down into it and are renewed.
#include "wheel.hpp"
#include "civ/works/plume.hpp"
#include "crust.hpp"
#include "lavahouse.hpp"
#include "civ/worlds/n2/script.hpp"
namespace civ::rock {
struct LavaBridge {
    HouseKit& kit;Record g;unsigned seed;Dice d;Build b;int houses=0;
    struct Bow {
        double x0,x1,rise,crown,foot;
        double mid()const{return (x0+x1)/2;}
        double a()const{return (x1-x0)/2;}
        double top(double x)const{const double t=(x-mid())/(a()+foot*.35);return t*t<1?rise*std::sqrt(1-t*t):-1e9;}
    };
    // What happened to it (history/h2/odd/lava-2.json and lava-n0-2.json, a design decision): two peoples built from the two walls and met in the middle, not quite level;
    // one foot softened and was mended; the hall beside it became too hot and was closed; the newest houses stand on the crest. Other seeds roll their own.
    struct Past {double step;int mend;};static Past past(unsigned s){if(s==1)return {.53,0};if(s==2)return {1.6,1};Dice q(s*6151ull+9);return {q.of(.35,1.7),q.odds(.5)?0:1};}
    std::vector<Bow> bow;double xm=0;double street,half,rib,zr;                 // level of the street; half its width; thickness of a rib across; middle of a rib
    static constexpr double belly=13;                               // the market halls under the street, down to the heat shield
    LavaBridge(HouseKit& k,Record r,unsigned s):kit(k),g(std::move(r)),seed(s),d(s*7919ull+3){
        const double W=g.wide;half=d.of(27,33);rib=std::clamp(W/110,13.,22.);zr=half+rib/2+1.5;
        const double wall=std::min(g.left,g.right),big=W*d.of(.40,.47),l=(W-big)*d.of(.42,.58),x1=-W/2+l,x2=x1+big;
        street=std::clamp(.15*big,60.,std::max(62.,.85*wall));
        const auto put=[&](double a,double e,double rise){const double S=e-a;bow.push_back({a,e,rise,std::max(9.,S/36),std::max(16.,S/18)});};
        put(-W/2,x1,std::max(.27*l,street+24));put(x1,x2,std::clamp(street*2.05,.24*big,.40*big));put(x2,W/2,std::max(.27*(W-big-l),street+24));
        for(const Bow& q:bow)ribs(q);
        for(int i:{1,2}){footing(bow[size_t(i)].x0);const int e=d.odds(.5)?1:-1;cooling(bow[size_t(i)].x0+d.of(-8,8),e*(zr+rib*.5+17),11,street+d.of(14,32),d.of(11,14));if(d.odds(.6))cooling(bow[size_t(i)].x0+d.of(-8,8),-e*(zr+rib*.5+15),11,street-d.of(18,34),d.of(9,11));}
        xm=bow[1].mid();const Past was=past(s);size_t a=0,c=0;const auto from=[&]{a=b.all.size();c=b.copies.size();};
        const auto lift=[&]{for(size_t i=a;i<b.all.size();++i)if(b.all[i].c.x>xm)b.all[i].c.y+=was.step;for(size_t i=c;i<b.copies.size();++i)if(b.copies[i].at.x>xm)b.copies[i].at.y+=was.step;};      // the right half lies higher by the step
        zones();abutment(-1);run(-W/2+bow[0].foot,xm);from();abutment(1);run(xm,W/2-bow[0].foot);for(const Bow& q:bow)carry(q);edge();town();lift();
        for(Solid& o:b.all){if(o.c.x<xm){if(o.mat==Ashlar)o.mat=Brick;}else if(o.mat==Brick)o.mat=Ashlar;}                    // one people burnt brick, the other cut stone
        meeting(was.step);mend(bow[1].x0,was.mend);crest(bow[1]);life();
    }
    std::vector<Copy> copies(){
        std::vector<Copy> r=packed(kit,b);
        std::fprintf(stderr,"rock: lava bridge %u, %.0f m wide, street %.0f m above the lake, %d houses, %zu pieces\n",seed,g.wide,street,houses,r.size());return r;
    }
    // What makes an arch of this size readable: two string courses and clamps with bolts along its outer face, and between them a gallery one can walk from the foot to the crest,
    // level where the arch is level, stairs where it climbs, with a rail, lamps, small doors into the rock of the arch and here and there a scaffold where masons are at work.
    void dress(const Bow& q,int e){
        const double A=q.a()+q.foot*.35,face=e*(zr+rib/2+.35);const auto at=[&](double t,double in){const double n=std::hypot(std::cos(t)/A,std::sin(t)/q.rise);return P{q.mid()-std::cos(t)*(A-in/A/n),q.rise*std::sin(t)-in*std::sin(t)/q.rise/n,face};};
        const auto thick=[&](double t){return q.crown+(q.foot-q.crown)*std::abs(std::cos(t));};const auto next=[&](double t,double go){const P d_{A*std::sin(t),q.rise*std::cos(t),0};return t+go/std::max(1.,d_.size());};
        const auto bar=[&](P a,P b_,double high,double out,int m){const P d_=b_-a;const double l=d_.size();if(l<.05)return;Solid& s=b.put(Box,(a+b_)*.5,{l/2+.04,high,out},m);s.u=d_*(1/l);s.w={0,0,1};s.v={-s.u.y,s.u.x,0};};
        const double t0=.06,t1=M_PI-.06;int k=0;
        for(double t=t0;t<t1;++k){const double n=next(t,5.2);if(at(t,0).y>6){for(double f:{.09,.80})bar(at(t,thick(t)*f),at(n,thick(n)*f),.38,.55,Granite);
            if(k%3==0){const P a=at(t,thick(t)*.02),c=at(t,thick(t)*.94);bar(a,c,.34,.42,Rust);for(int i=1;i<6;++i){const P p=a+(c-a)*(i/6.);b.box(p.x-.17,p.x+.17,p.y-.17,p.y+.17,std::min(face+e*.3,face+e*.62),std::max(face+e*.3,face+e*.62),Dark);}}}t=n;}
        P last=at(t0,thick(t0)*.45);double since=0,door=0;k=0;
        for(double t=t0;t<t1;){const double n=next(t,.62);const P p=at(n,thick(n)*.45);if(p.y>5&&last.y>5&&!(p.y>street-belly-3&&p.y<street+5)){const double y=std::max(p.y,last.y),x0=std::min(p.x,last.x),x1=std::max(p.x,last.x),z0=face,z1=face+e*2.5;b.box(x0-.03,x1+.03,y-.34,y,std::min(z0,z1),std::max(z0,z1),Slab);since+=.62;door+=.62;
            if(++k%4==0){b.rod({p.x,y,z1-e*.1},{p.x,y+1.05,z1-e*.1},.035,Dark);const P a=at(n,thick(n)*.45),c=at(next(n,2.48),thick(n)*.45);b.rod({a.x,a.y+1.05,z1-e*.1},{c.x,c.y+1.05,z1-e*.1},.03,Dark);}
            if(k%8==0)b.loft(y-2.4,y-.3,{p.x,face+e*.1,.22,.2,.05},{p.x,face+e*1.1,.22,1.15,.05},Granite);
            if(since>17){since=0;b.rod({p.x,y,face+e*.25},{p.x,y+2.9,face+e*.25},.05,Dark);Houses2::hood(b,{p.x,y+2.8,face+e*.6},.17);}
            if(door>74){door=0;b.box(p.x-1.0,p.x+1.0,y,y+3.0,std::min(face,face+e*.5),std::max(face,face+e*.5),Granite);b.box(p.x-.55,p.x+.55,y,y+2.3,std::min(face+e*.4,face+e*.56),std::max(face+e*.4,face+e*.56),Timber);
                if(d.odds(.4)){for(int i=0;i<4;++i)for(int o:{0,1})b.rod({p.x-6+4.*i,p.y-9,face+e*(.7+2.2*o)},{p.x-6+4.*i,p.y+9,face+e*(.7+2.2*o)},.06,Timber);for(int h=-4;h<5;h+=2)if(h)b.box(p.x-6.4,p.x+6.4,p.y+h*2.-.05,p.y+h*2.+.05,std::min(face+e*.6,face+e*3.1),std::max(face+e*.6,face+e*3.1),Timber);Houses2::hood(b,{p.x+2,p.y+7.6,face+e*2},.16);}}}
            last=p;t=n;}
    }
    // Where the halves met: a stair across the whole street, a pair of posts with lamps at each side.
    void meeting(double step){
        const int n=std::max(1,int(std::lround(step/.177)));for(int i=0;i<n;++i)b.box(xm-(n-i)*.36,xm+.05,street-.4,street+step*(i+1)/n,-half+.6,half-.6,i%2?Granite:Slab);
        for(int e:{-1,1})for(double z:{half-1.6,5.2}){b.loft(street-.3,street+4.6,{xm+.9,e*z,.62,.62,.12},{xm+.9,e*z,.46,.46,.1},z>6?Granite:Quarry);b.box(xm+.3,xm+1.5,street+4.6,street+4.9,e*z-.62,e*z+.62,Granite);Houses2::hood(b,{xm+.2,street+4.3,e*z},.2);}
        for(int e:{-1,1}){const P a{xm-n*.36-.2,street,e*2.4},c{xm+.1,street+step,e*2.4},up{0,.95,0};b.rod(a+up,c+up,.045,Dark);b.rod(a-P{0,.1,0},a+up,.05,Dark);b.rod(c-P{0,.1,0},c+up,.05,Dark);}
    }
    // The foot that softened when the cooling fell short. 0: four thick ribs of slag stone set against it, clamped; 1: a second ring of copper lines, brighter than the first.
    void mend(double x0,int how){
        const double f=bow[1].foot,top=street-belly-7;
        if(how==0)for(int e:{-1,1})for(int o:{-1,1}){const auto at=[&](double t){return P{x0+o*(f*.5+9-(f*.08+9)*t),0,e*(zr+rib*.5+9-10*t)};};const P l=at(0),h=at(1);b.loft(-6,top,{l.x,l.z,5.2,5.6,.6},{h.x,h.z,3.4,3.6,.5},Granite);
            for(double y=9;y<top-4;y+=11){const double t=(y+6)/(top+6);const P q=at(t);const double w=5.2-1.8*t;b.box(q.x-w-.3,q.x+w+.3,y,y+.9,q.z-w-.7,q.z+w+.7,Rust);}}
        else for(int e:{-1,1})for(int i=0;i<9;++i){const int o=i%2?1:-1;const double z=e*(4+i*(zr-2)/9.),X=x0+o*(f*.5+2.2);b.pipe({{X,street-belly,z},{X,19,z},{X+o*9,12,z},{X+o*17,-6,z}},.42,Copper,4);for(double y=24;y<street-belly-3;y+=9)b.ring(X,z,y-.25,y+.25,.8,.8,.3,Copper);}
    }
    void ribs(const Bow& q){
        const double H=q.rise/2+20,hx=q.a()+q.foot*.35;
        for(int e:{-1,1}){
            Solid& s=b.put(Arch,{q.mid(),H-40,e*zr},{hx,H,rib/2-.45},Dark);const double c=(40-H)/H;
            const double v[8]={0,c,(q.a()-q.foot*.65)/hx,(q.rise-q.crown)/H,0,c,1,q.rise/H};std::copy(v,v+8,s.s);
            // The arch is laid in blocks: open joints a hand wide, so that heat can move them; under them the dark core. Every seventh is a tie
            // stone of slag that takes a cross tie. Below, tiles of burnt clay against the lake.
            int k=0;double run=1e9;P last{0,0,0};for(double t=.02;t<M_PI-.02;t+=.002){
                const double x=q.mid()-std::cos(t)*(q.a()+q.foot*.35),yo=q.top(x);if(yo<1){run=1e9;continue;}const P here{x,yo,0};if(run<1e8)run+=(here-last).size();last=here;
                const double l=6.4;if(run<1e8&&run<l)continue;run=0;const bool tie=++k%7==6;      // as wide as they are apart: the joints stay closed
                const P out=P{-std::cos(t)/(q.a()+q.foot*.35),std::sin(t)/q.rise,0}.unit();const double reach=(q.crown+(q.foot-q.crown)*std::abs(std::cos(t)))/2,set=tie?.45:k%2?0:.14;
                const auto lay=[&](double in,P h,int m){Solid& r=b.put(Box,P{x,yo,e*zr}-out*in,h,m);r.v=out;r.u={out.y,-out.x,0};r.w={0,0,1};};
                lay(reach-.35,{l/2-.03,reach+set,rib/2+set-.1},tie?Granite:k%5==2?Quarry:Ashlar);if(!tie)lay(2*reach+.05-.35+.0,{l/2-.7,.24,rib/2-1.1},Sinter);
            }
        }
        for(int e:{-1,1})dress(q,e);
        // Between the two ribs, clear of the street: heavy ties, each a small vault.
        for(double x=q.x0+30;x<q.x1-30;x+=38){
            const double y=q.top(x)-q.crown*.6;if(y<=street+26&&(y>=street-belly-14||y<20))continue;
            b.arch(x,0,y-9,y,zr-rib/2+.5,2.4,zr-rib/2-2.5,6.5,Kit::Rise,Granite,M_PI/2);
        }
    }
    // A foot in the lake. The cooled rock round it is drawn as `form crustbridge` (crust.hpp). Copper lines and their rings.
    void footing(double x){
        const double f1=bow[1].foot;
        b.loft(9,17,{x,0,f1*.95,zr+rib*.8,3},{x,0,f1*.8,zr+rib*.66,3},Granite);
        for(int e:{-1,1})for(int i=0;i<5;++i){
            const int o=i%2?1:-1;const double z=e*(8+i*(zr-4)/5.),X=x+o*f1*.62,far=o*d.of(16,34);
            b.pipe({{X,street-belly,z},{X,16.+2*i,z},{X+far*.6,13,z},{X+far,-6,z+e*4}},.55,i%3==1?Rust:Copper,6);
            for(double y=26;y<street-belly-3;y+=14)b.ring(X,z,y-.35,y+.35,1.0,1.0,.45,Dark);
        }
        const double w=zr-rib*.4;b.box(x-f1*.5,x+f1*.5,17,street-belly,-w,w,Ashlar);      // the pier itself, closed
        for(double y=30;y<street-belly-12;y+=16)b.box(x-f1*.5-.8,x+f1*.5+.8,y,y+1.6,-w-.8,w+.8,Granite);
    }
    // The end in the rock wall: the street runs on until the ground has reached it.
    void abutment(int e){
        double x=e*g.wide/2;const auto low_=[&](double q){return std::min({g.at(q,-zr-4),g.at(q,0),g.at(q,zr+4)});};for(int i=0;i<110&&low_(x)<street+3;++i)x+=e*8;
        const double x0=e*(g.wide/2-bow[0].foot);
        for(double q=x0;(x-q)*e>0;q+=e*30){
            double low=1e9;for(double z:{-zr,0.,zr})low=std::min(low,g.at(q+e*15,z));if(street-belly-low<6)continue;
            b.arch(q+e*15,0,low-6,street-belly+.5,15.2,zr,10.5,std::min(street-belly-low+2,34.),Kit::Rise,Ashlar);
        }
        run(std::min(x0,x),std::max(x0,x));
    }
    // A length of street with its market halls below.
    void run(double x0,double x1){
        const double y=street;b.box(x0,x1,y-1.2,y,-half,half,Pave);b.box(x0,x1,y-belly-1.6,y-belly,-half,half,Sinter);       // below: the heat shield of burnt clay
        const int n=std::max(1,int(std::lround((x1-x0)/12)));const double w=(x1-x0)/n;
        for(int i=0;i<n;++i){
            const double c=x0+w*(i+.5);
            for(int e:{-1,1}){
                b.arch(c,e*(half-1.2),y-belly,y-1.1,w/2,1.2,w/2-1.3,7.6,Kit::Round,(i/5)%3?Ashlar:Brick);
                // Water runs along both sides, out and back; metal screens turn the glare of the lake away from the halls.
                for(int o=0;o<2;++o){const double Y=y-belly-.35+o*1.15,z=e*(half+.62);b.rod({c-w/2,Y,z},{c+w/2,Y,z},.40,o?Copper:Rust);b.box(c-w/2+.2,c-w/2+.55,Y-.52,Y+.52,z-.52,z+.52,Dark);}
                if(d.odds(.66)){const double a=d.of(.55,1.0),l=2.6;const P w_{0,-std::sin(a),e*std::cos(a)},m{c,y-4.6-std::sin(a)*l,e*(half+.3+std::cos(a)*l)};
                    for(int k=0;k<4;++k){if(d.odds(.05))continue;Solid& s=b.put(Box,{c-w/2+w*(k+.5)/4,m.y,m.z},{w/8-.05,.03,l},d.odds(.2)?SheetSlate:SheetBare);s.u={1,0,0};s.w=w_;s.v=w_.cross(s.u);}
                    for(int k:{0,2,4}){const double X=c-w/2+w*k/4+(k==0?.1:k==4?-.1:0);b.rod({X,y-4.6,e*(half+.3)},{X,y-4.6-2*l*std::sin(a),e*(half+.3+2*l*std::cos(a))},.07,Dark);b.rod({X,y-1.6,e*half},{X,m.y,m.z},.04,Dark);}}
                // Towards the lake everything is shut: a dark wall in the arch, light only through slits; life is above. Beside the foot that softened the hall was given up: glazed black, the slits walled up.
                if(std::abs(c-bow[1].x0-15)<20){const double z=e*(half-1.9),r=w/2-1.3;b.box(c-r-.4,c+r+.4,y-belly+.6,y-1.6,z-.25,z+.25,Dark);for(int k=0;k<3;++k){const double X=c-r+2*r*(k+.5)/3;b.box(X-.5,X+.5,y-belly+2,y-belly+5.4,std::min(z+e*.2,z+e*.42),std::max(z+e*.2,z+e*.42),Quarry);}}
                else if(!d.odds(.12)){const double z=e*(half-1.9),r=w/2-1.3;b.box(c-r-.4,c+r+.4,y-belly+.6,y-1.6,z-.25,z+.25,Rust);const int m=2+int(d.of(0,2.99));for(int k=0;k<m;++k){const double X=c-r+2*r*(k+.5)/m,Y=y-belly+d.of(3.2,4.4),h=d.of(1.1,1.9);
                    b.box(X-.55,X+.55,Y-h-.3,Y+h+.3,z+e*.25-.08,z+e*.25+.10,Dark);const P at=b.at;b.at={X,Y,z+e*.38};b.yaw=e>0?M_PI:0;b.box(-.17,.17,-h,h,-.03,.03,Workpane);Rooms::glaze(b.all.back(),int(d.next()%100000),.17,h,.4,Rooms::Craft,1,2*h);b.at=at;b.yaw=0;}}
                b.box(c-w/2,c+w/2,y-belly,y-belly+1.1,e>0?half-.5:-half,e>0?half:-half+.5,Granite);
                if(i%2==0){b.rod({c,y-1.1,e*(half-5)},{c,y-4.9,e*(half-5)},.02,Dark);Houses2::hood(b,{c,y-5.3,e*(half-5)},.22);}
            }
            if(i%2){                                                 // cross walls with a gate
                b.arch(x0+w*i,0,y-belly,y-1.1,8,.8,5,7,Kit::Round,Ashlar,M_PI/2);
                for(int e:{-1,1})b.box(x0+w*i-.8,x0+w*i+.8,y-belly,y-1.1,e>0?8:-half+7,e>0?half-7:-8,Ashlar);
            }
        }
        // Along the edge a wall against the glare, man high and a half, open only in slits; here and there it gives way to a railing and a view.
        for(double x=x0;x<x1-.5;x+=6){const double k=std::min(6.,x1-x);for(int e:{-1,1}){
            if(d.odds(.16)){b.place(kit.lib.rail,{x,y,e*(half-.12)},0,k/6,1,1);continue;}
            const double h=d.of(2.3,2.9);for(int i=0;i<3;++i)b.box(x+k*i/3+.09,x+k*(i+1)/3-.09,y,y+h,e>0?half-.5:-half,e>0?half:-half+.5,Ashlar);b.box(x,x+k,y+h,y+h+.22,e>0?half-.6:-half-.12,e>0?half+.12:-half+.6,Granite);b.box(x,x+k,y,y+.8,e>0?half-.45:-half+.05,e>0?half-.05:-half+.45,Ashlar);}}
        kit.kit.edge(b,x0+1,x1-1,y-1.3,-half-.02,0);kit.kit.edge(b,x0+1,x1-1,y-1.3,half+.02,M_PI);
    }
    // A workshop under the street, over the lake: it takes the heat for glass and metal. Outer side of glass behind shutters, coils and ladles below.
    void workshop(P at,int e,double L){
        b.at=at;b.yaw=e>0?M_PI:0;const double H=d.of(5.6,7.4),D=d.of(4.2,6);b.box(-L,L,-H,0,-D,D,Quarry);b.box(-L-.35,L+.35,-H-.9,-H,-D-.35,D+.35,Sinter);b.box(-L-.15,L+.15,-1,-.5,-D-.15,D+.15,Rust);
        b.box(-L,L,-H,-1,-D-.02,-D+.3,Rust);const int n=4;const double w=2*(L-.5)/n;for(int i=0;i<n;++i){const double x=-L+.5+w*(i+.5);if(d.odds(.7)){b.box(x-.24,x+.24,-H+1.3,-1.6,-D-.08,-D-.03,Workpane);Rooms::glaze(b.all.back(),int(d.next()%100000),.24,(H-2.9)/2,w-.3,Rooms::Craft,1,H-2.9);b.box(x-.6,x-.24,-H+1,-1.3,-D-.16,-D,Dark);b.box(x+.24,x+.6,-H+1,-1.3,-D-.16,-D,Dark);}
            b.box(x-w/2-.1,x-w/2+.16,-H,-1,-D-.3,-D+.02,Rust);if(d.odds(.55)){const double from=d.of(-H+2,-2.4);for(double y=from;y>-H+1;y-=.36){Solid& s=b.put(Box,{x,y,-D-.32},{w/2-.12,.02,.2},SheetBare);const P v=b.turn({0,.8,-.6}),z=b.turn({0,.6,.8});s.v=v;s.w=z;s.u=v.cross(z);}}}
        const double x=d.of(-L+1.6,L-1.6),drop=d.of(9,24);if(d.odds(.6)){for(int o:{-1,1})b.rod({x+o*1.1,-H,0},{x+o*1.1,-H-drop,0},.05,Dark);for(int i=0;i<7;++i)b.ring(x,0,-H-drop+i*.62,-H-drop+.3+i*.62,1.5,1.5,.17,Copper);b.pipe({{x+1.4,-H-drop,0},{x+2.1,-H-drop+2,0},{x+2.1,-H,0}},.13,Copper,2);}
        else {b.rod({x,-H,0},{x,-H-drop,0},.06,Dark);b.loft(-H-drop-2.2,-H-drop,{x,0,.8,.8,.7},{x,0,1.3,1.3,1.1},Rust);b.ring(x,0,-H-drop-.2,-H-drop+.1,1.45,1.45,.2,Dark);}
        b.at={};b.yaw=0;
    }
    // A cooling tower beside a pier: narrow at two thirds, open above; it draws air past the water that comes back hot from the street.
    void cooling(double x,double z,double y0,double y1,double R){
        const auto wide=[&](double f){return R*std::sqrt(.34+.66*std::pow((f-.70)/.70,2));};const int n=14;
        for(int i=0;i<n;++i){const double f=double(i)/n,g_=double(i+1)/n,a=y0+(y1-y0)*f,e=y0+(y1-y0)*g_,r=wide(f),s=wide(g_);b.loft(a,e,{x,z,r,r,r*.99},{x,z,s,s,s*.99},Ashlar);b.ring(x,z,e-.45,e+.35,s+.3,s+.3,.6,i%4==3?Granite:Rust);}
        const double r=wide(1);b.ring(x,z,y1,y1+3.4,r+.1,r+.1,1.1,Ashlar);b.drum(x,z,y1,y1+.3,r-1,r-1,Dark);works::plume(b,"steam","cooling",{x,y1+3.42,z},2*(r-1),std::clamp(9*r,40.,110.),.25*2*(r-1));for(int i=0;i<12;++i){const double a=i*M_PI/6,q=wide(0);b.loft(y0-9,y0+6,{x+(q+.4)*std::cos(a),z+(q+.4)*std::sin(a),1.3,1.3,.3},{x+(q-.9)*std::cos(a),z+(q-.9)*std::sin(a),.8,.8,.3},Granite);}
        for(double y=y0+4;y<y1;y+=1.1)b.rod({x+wide((y-y0)/(y1-y0))+.55,y,z-.35},{x+wide((y-y0)/(y1-y0))+.55,y,z+.35},.035,Dark);
    }
    // THE EDGE OF THE DECK BY USE. Nobody hung things there at equal distances: smiths moved together where the heat is best, cranes stand where the harvest comes up, ships land
    // where the arch leaves room, and whole quarters of homes hang under the deck in the shade of their own heat shields. Lengths of 34 to 105 m, each side its own.
    enum Use {Bare,Smiths,Cranes,Landing,Homes};struct Zone {double x0,x1;int e;Use use;};std::vector<Zone> zone;
    void zones(){const double end=g.wide/2-bow[0].foot;for(int e:{-1,1}){int last=-1;for(double x=-end+d.of(4,30);x<end-20;){const double l=d.of(34,105);double r=d.of(0,1);int u=r<.16?Bare:r<.40?Smiths:r<.55?Cranes:r<.67?Landing:Homes;if(u==last)u=u==Homes?Smiths:Homes;zone.push_back({x,std::min(end,x+l),e,Use(u)});last=u;x+=l+d.of(0,9);}}}
    Use use(double x,int e)const{for(const Zone& z:zone)if(z.e==e&&x>=z.x0&&x<z.x1)return z.use;return Bare;}
    // Is there room beside and below the deck, or does an arch pass there?
    bool clear(double x,double l)const{for(const Bow& q:bow)for(double s:{-l,0.,l}){const double t=q.top(x+s);if(t<-1e8)continue;if(t>street-58&&t-q.foot-6<street+6)return false;}for(int i:{1,2})if(std::abs(x-bow[size_t(i)].x0)<bow[1].foot+l+16)return false;return true;}
    void edge(){
        LavaHouses v{kit,b,d};int homes=0,cranes=0,ships=0,lines=0;const double low=street-belly-1.6;
        for(const Zone& z:zone){
            if(z.use==Homes){for(double x=z.x0+2;x<z.x1-7;){const double w=d.of(7,14);if(clear(x+w/2,w/2)){const int n=1+int(std::pow(d.of(0,1),1.5)*4.4);hung(v,{x+w/2,low+.1,z.e*(half-d.of(3.2,6.5))},z.e,w-.3,n);++homes;++houses;}x+=w+(d.odds(.25)?d.of(3,9):.2);}}
            else if(z.use==Cranes){for(double x=z.x0+6;x<z.x1-4;x+=d.of(13,27))if(clear(x,6)){crane({x,low+.1,z.e*(half-2.)},z.e);++cranes;}}
            else if(z.use==Landing){const double x=(z.x0+z.x1)/2;if(clear(x,17)){landing({x,low-.6,z.e*(half+15.)},z.e);++ships;}}
        }
        // Ropeways: from a head house under the deck down to the cooled foot, where the harvest is broken and loaded.
        for(int i:{1,2})for(int e:{-1,1}){if(!d.odds(.75))continue;const double o=i==1?1:-1,x0=bow[size_t(i)].x0;double x=x0+o*d.of(150,230);for(int k=0;k<20&&!clear(x,6);++k)x+=o*8;ropeway({x,low-3.,e*(half+3.5)},{x0+o*bow[1].foot*.55,19.5,e*(zr-rib*.2)},e);++lines;}
        std::fprintf(stderr,"rock: under the deck %d homes, %d cranes, %d landing places, %d ropeways\n",homes,cranes,ships,lines);
    }
    // Homes under the deck: storeys that step back downwards, windows out over the lake deep under hoods, a sheet awning below every window that throws the glow back, a gallery with lamps.
    void hung(LavaHouses& v,P at,int e,double w,int n){
        b.at=at;b.yaw=e>0?M_PI:0;const double S=3.3,hx=w/2;const int m=d.odds(.4)?Quarry:d.odds(.5)?Ashlar:Plaster;double D=d.of(4.2,5.6);
        for(int f=0;f<n;++f){const double y1=-S*f,y0=y1-S,cut=f?d.of(0,.9):0;D-=cut;const double in=f*.35;b.box(-hx+in,hx-in,y0,y1,-D,3.4,m);b.box(-hx+in-.12,hx-in+.12,y0-.02,y0+.22,-D-.14,3.5,Granite);
            const int k=std::max(1,int((w-1.4)/2.7));for(int i=0;i<k;++i){const double x=-hx+in+.7+(w-2*in-1.4)*(i+.5)/k;if(d.odds(.8)){v.window(x,y0+1.75,-D,d.of(.38,.68),d.of(.46,.68),w/k);
                    Solid& s=b.put(Box,{x,y0+.72,-D-.62},{.95,.025,.60},d.odds(.25)?SheetOchre:SheetBare);const P u=b.turn({0,.82,.57}),q=b.turn({0,-.57,.82});s.v=u;s.w=q;s.u=u.cross(q);}}
            if(f==0||d.odds(.35)){b.box(-hx-.1,hx+.1,y0-.16,y0,-D-1.25,-D,Slab);for(double x=-hx;x<=hx+.01;x+=w/std::max(2,int(w/2.2)))b.rod({x,y0,-D-1.18},{x,y0+1.05,-D-1.18},.03,Dark);b.rod({-hx,y0+1.05,-D-1.18},{hx,y0+1.05,-D-1.18},.03,Dark);const double x=d.of(-.35,.35)*w;Houses2::hood(b,{x,y0+2.6,-D-.45},.13);}}
        const double y=-S*n;b.box(-hx+.1,hx-.1,y-.75,y-.35,-D-.5,3.8,Sinter);for(int s:{-1,1}){b.box(s*(hx-.4)-.12,s*(hx-.4)+.12,y-.9,.2,-D-.32,-D-.08,Rust);b.rod({s*(hx-1.),y-.4,1.},{s*(hx-1.),y,1.},.12,Dark);}
        if(d.odds(.35)){const double x=d.of(-.3,.3)*w;b.pipe({{x,y-.4,2.6},{x,y-2.2,2.6},{x+3.2,y-2.2,2.6}},.16,Copper,.6);}
        b.at={};b.yaw=0;
    }
    // A crane under the deck: a beam that can run out over the lake, a cab with a window and a lamp, a rope with a ladle or a cage of slag stone.
    void crane(P at,int e){
        b.at=at;b.yaw=e>0?M_PI:0;const double out=d.of(8,17),X=.9;for(int s:{-1,1}){b.box(s*X-.22,s*X+.22,-1.1,-.3,-out,9,Rust);b.rod({s*X,-1.1,-out*.55},{s*X,-4.6,1.5},.14,Dark);b.rod({s*X,-4.6,1.5},{s*X,-1.1,7},.14,Dark);}for(double z=-out;z<9;z+=2.4)b.box(-X,X,-.9,-.65,z-.09,z+.09,Dark);
        const double z=-out*d.of(.55,.95),drop=d.of(14,std::max(20.,street-belly-22));b.box(-1.3,1.3,-2.0,-1.1,z-.8,z+.8,Dark);for(int s:{-1,1})b.rod({s*.4,-2,z},{s*.2,-drop,z},.045,Dark);
        if(d.odds(.6)){b.loft(-drop-2.6,-drop-.4,{0,z,.95,.95,.8},{0,z,1.6,1.6,1.3},Rust);b.ring(0,z,-drop-.7,-drop-.35,1.75,1.75,.2,Dark);}else{for(int s:{-1,1})for(int o:{-1,1})b.rod({s*1.2,-drop-2.6,z+o*1.2},{0,-drop,z},.05,Dark);b.box(-1.3,1.3,-drop-2.9,-drop-2.6,z-1.3,z+1.3,Rust);b.box(-1.,.9,-drop-2.6,-drop-1.5,z-.9,z+1.,Quarry);}
        b.box(1.4,3.8,-3.3,-.4,-3.2,-.4,SheetOchre);{b.box(1.75,3.45,-2.4,-1.3,-3.27,-3.21,Workpane);const P was=b.at;b.at=at+b.turn({2.6,-1.85,-3.24});b.all.pop_back();b.box(-.85,.85,-.55,.55,-.03,.03,Workpane);Rooms::glaze(b.all.back(),int(d.next()%100000),.85,.55,2.4,Rooms::Craft,1,2.6);b.at=was;}Houses2::hood(b,{0,-1.5,-out+.5},.17);
        b.at={};b.yaw=0;
    }
    // A landing place beside the deck, hung in ropes from it and propped below; lamps round its rim, a way in.
    void landing(P at,int e){
        b.at=at;b.yaw=e>0?M_PI:0;const double R=15;b.drum(0,0,-.9,0,R,R,Granite);b.drum(0,0,-1.5,-.9,R-.8,R-.8,Sinter);b.ring(0,0,-.05,.22,R,R,.5,Rust);b.ring(0,0,0,.03,R*.55,R*.55,.35,Plaster);b.box(-3.5,3.5,-.9,0,R-1,R+9,Granite);
        for(int i=0;i<12;++i){const double a=i*M_PI/6+.13;Houses2::hood(b,{(R-.7)*std::cos(a),.75,(R-.7)*std::sin(a)},.10);b.rod({(R-.7)*std::cos(a),0,(R-.7)*std::sin(a)},{(R-.7)*std::cos(a),.7,(R-.7)*std::sin(a)},.05,Dark);}
        for(double x:{-10.,-5.,5.,10.}){const double z=std::sqrt(R*R-x*x);b.rod({x,-1,-z*.55},{x*.8,-13,R+7},.3,Rust);b.rod({x*.8,-13,R+7},{x*.8,.6,R+7},.3,Rust);}
        b.at={};b.yaw=0;
    }
    // Two ropes one above the other for the full and the empty buckets.
    void ropeway(P a,P c,int e){
        b.at=a;b.yaw=e>0?M_PI:0;b.box(-4,4,-3.4,2.9,-2.6,3.6,Quarry);b.box(-4.3,4.3,-3.8,-3.4,-2.9,3.9,Sinter);b.at={};b.yaw=0;
        b.loft(17,25,{c.x,c.z,2.4,2.4,.4},{c.x,c.z,1.6,1.6,.3},Granite);b.box(c.x-3,c.x+3,25,25.6,c.z-2.6,c.z+2.6,Rust);Houses2::hood(b,{c.x,24.6,c.z+e*2.4},.2);
        for(int s:{-1,1}){const P f=a+P{0,s*1.1-.6,e*(2.9+s*.0)},to{c.x,25.9+s*.35,c.z+e*2.2};const double sag=(to-f).size()*.035;const P mid=(f+to)*.5-P{0,2*sag,0};b.tube(f,mid,to,.05,Dark);const int n=int((to-f).size()/27);for(int i=1;i<n;++i){const double q=(i+(s>0?.0:.5))/n,w=1-q;const P r=f*(w*w)+mid*(2*w*q)+to*(q*q);b.rod(r,r-P{0,1.5,0},.035,Dark);b.loft(r.y-2.8,r.y-1.5,{r.x,r.z,.5,.45,.2},{r.x,r.z,.8,.65,.25},Rust);}}
    }
    // What brings the street's weight into one arch.
    void carry(const Bow& q){
        const double low=street-belly-1.6;const int n=int((q.x1-q.x0)/16);const double w=(q.x1-q.x0)/n;
        for(int i=0;i<n;++i){
            const double x=q.x0+w*(i+.5),y=q.top(x);const bool hung=y>street+7;
            if(y<low-9&&y>10)for(int e:{-1,1}){
                const double t=std::clamp((low-y)/16,1.8,4.6);b.loft(y-q.crown*.4,low-7,{x,e*zr,t*1.25,rib*.42,.4},{x,e*zr,t,rib*.36,.4},Ashlar);
                b.arch(x,e*zr,low-7.2,low+.2,w/2+.02,rib*.36,w/2-t,5.6,Kit::Round,Ashlar);
            }
            if(hung)for(int e:{-1,1}){
                // Two ropes side by side, so that one can be changed; clamps, a socket in the arch, sleeves of copper where the heat is worst.
                const double t=street-1.2,z=e*zr,up=y-q.crown*.92;if(x<xm){int k=0;for(double y0=t;y0<up+.8;y0+=6.4,++k){const double y1=std::min(up+1,y0+6.7);for(int o:{-1,1})b.box(x+o*(k%2?.62:.34)-.10,x+o*(k%2?.62:.34)+.10,y0,y1,z-.34,z+.34,k%5==3?Rust:Dark);b.rod({x-.85,y1-.15,z},{x+.85,y1-.15,z},.2,Rust);}}      // the older half hangs in chains of flat iron links
                else for(int o:{-1,1})b.rod({x+o*.62,t,z},{x+o*.62,up+1,z},.15,o>0&&d.odds(.2)?Rust:Dark);
                for(double c=t+11+d.of(0,3);c<up-5;c+=13){b.box(x-1.0,x+1.0,c,c+.55,z-.36,z+.36,Rust);b.drum(x,z,c+.1,c+.45,.2,.5,Dark);}
                for(int o:{-1,1}){b.drum(x+o*.62,z,t,t+8.5,.34,.34,Copper);for(double c=t+.4;c<t+8.6;c+=2.7)b.drum(x+o*.62,z,c,c+.22,.42,.42,Dark);}
                b.loft(up-2.6,up+1.2,{x,z,1.0,.55,.2},{x,z,1.9,1.5,.3},Rust);b.box(x-1.35,x+1.35,t-.5,t+.35,z-.75,z+.75,Rust);
                for(int o:{-1,1})b.loft(low+(i%3==1?2.7:street-low-6.5),t-.4,{x+o*.9,e*(zr-1.2),.16,i%3==1?rib*.22+1:rib*.12+.8,.05},{x+o*.9,z,.16,.8,.05},Dark);      // two plates, the pin between them
            }
            {const double r=i%3==1?1.5:.85,h=i%3==1?2.8:1.5;b.box(x-r,x+r,low+.1,low+h,-zr-(hung?1.6:0),zr+(hung?1.6:0),Granite);}      // every third beam is the great one
            if((y>street+18||y<low-34)&&y>-1e8&&y>-1e8)for(int e:{-1,1})if(use(x+w/2,e)==Smiths&&clear(x+w/2,6)&&d.odds(.9))workshop({x+w/2,low+.1,e*(half-8.5)},e,std::min(6.2,w/2-1.9));
        }
    }
    // The town. One clear main street, 13 m wide, with the tall houses along it; behind them a cool lane; at the edge a low row that turns a closed, shielded back to the lake.
    // Height comes in groups, highest towards the walls where building began and round the square in the middle; wind towers stand over all of it.
    void town(){
        LavaHouses v{kit,b,d};const double end=g.wide/2-bow[0].foot,mid=bow[1].mid(),in=6.5,deep=9.5,out=half-1.6-3.2,lane=(in+deep+half-8)/2;
        const auto place=[&](double x){return std::abs(x-mid)<21;};                                                // the square
        std::vector<std::array<double,3>> mark;const double room=std::max(24.,bow[1].top(mid)-bow[1].crown-street-6);// Three things that stand only on this bridge: the great cooler with its water stair, the gate hall across the street, the bell of slag glass that hangs in its frame.
        std::vector<std::array<double,3>> big;const double z0=in+9.6;const auto roomAt=[&](double x){double r=1e9;for(const Bow& q:bow)if(x>q.x0&&x<q.x1&&q.top(x)>street)r=std::min(r,q.top(x)-q.crown-street-6);return r;};
        {const double s=d.odds(.5)?1:-1,x=mid+s*d.of(85,140),z=d.odds(.5)?1:-1,H=std::clamp(roomAt(x)*.62,24.,58.);big.push_back({x,z,12});cooling(x,z*z0,street+7.5,street+H,9.6);for(int i=0;i<9;++i)b.ring(x,z*z0,street+.3*i,street+.3*i+.3,12.2-.55*i,9.6-.2*i,1.2,i%2?Slab:Granite);b.drum(x,z*z0,street,street+.35,10,8,Copper);
            const double x2=mid-s*d.of(150,230);big.push_back({x2,0,11});gate(v,x2,in,deep);const double x3=mid-s*d.of(55,85),z3=-z;big.push_back({x3,z3,9});bell(v,{x3,street,z3*(in+7.5)},std::clamp(roomAt(x3)*.6,18.,34.));}
        mark.push_back({mid+9,1,std::min(50.,room*.8)});mark.push_back({mid-13,-1,std::min(34.,room*.55)});
        for(double x=-end+d.of(40,80);x<end-30;x+=d.of(85,150))if(std::abs(x-mid)>70){double r=1e9;for(const Bow& q:bow)if(x>q.x0&&x<q.x1){const double t=q.top(x);if(t>street)r=std::min(r,t-q.crown-street-6);}mark.push_back({x,d.odds(.5)?1.:-1.,std::min(d.of(27,40),std::max(18.,r*.8))});}
        for(const auto& m:mark)v.tower({m[0],street,m[1]*(in+5.2)},m[1]>0?0:M_PI,m[2],3.7);
        const auto taken=[&](double c,double w,int e){for(const auto& m:mark)if(m[1]==e&&std::abs(c-m[0])<w/2+5.4)return true;for(const auto& m:big)if((m[1]==e||m[1]==0)&&std::abs(c-m[0])<w/2+m[2])return true;return false;};
        for(int e:{-1,1}){
            for(double x=-end+4;x<end-8;){const double w=d.of(6,13.5),c=x+w/2;x+=w+(d.odds(.10)?d.of(3,6):.12);if(place(c)||taken(c,w,e)||!d.odds(.95))continue;
                const double age=std::abs(c)/end,group=std::max(0.,noise3(c/46,e*3.5,.5,seed+41)*2-.72),near_=std::exp(-std::pow((c-mid)/75,2));house(v,{c,street,e*(in+deep/2)},e>0?0:M_PI,w,deep,std::clamp(int(1.2+1.4*age+8.5*group*group+2.*near_+d.of(-.4,1.2)+(w<8.2&&d.odds(.16)?d.of(2.5,5):0)),1,std::min(10,std::max(2,int((roomAt(c)-8)/3.5)))),false);}
            for(double x=-end+5;x<end-8;){const double w=d.of(5.5,10),c=x+w/2;x+=w+(d.odds(.30)?d.of(2.5,8):.12);if(!d.odds(.86)||(!big.empty()&&taken(c,w,e)))continue;house(v,{c,street,e*out},e>0?0:M_PI,w,6.4,1+int(std::pow(d.of(0,1),2.2)*(noise3(c/60,e*2.1,1.5,seed+77)>.55?4.4:2.2)),true);}
        }
        // The square: a ring of seats round the great tower's water basin, the market under a long vault.
        for(int e:{-1,1}){const double x=mid-e*11,z=e*(in+4.5);if(taken(x,14,e))continue;for(double q=-6;q<=6;q+=4)b.arch(x+q,z,street,street+6.2,2.02,4.2,1.6,5.2,Kit::Round,Ashlar);Solid& s=b.put(Cylinder,{x,street+6.1,z},{4.3,8.3,2.6},Copper);const P u=b.turn({0,0,1}),t=b.turn({1,0,0});s.u=u;s.v=t;s.w=u.cross(t);for(double q:{-4.,0.,4.})Houses2::hood(b,{x+q,street+5.0,z},.17);for(int f:{-1,1})gable(x+f*8.3,z,f);for(double q=-7;q<=7;q+=2.8)b.box(x+q-.12,x+q+.12,street+6.1,street+6.5,z-4.4,z+4.4,Rust);}
        const auto lamp=[&](double x,double z,double y,double tall,int to){b.rod({x,y-.2,z},{x,y+tall,z},.07,Dark);b.rod({x,y+tall-.1,z},{x,y+tall+.2,z+to*1.3},.04,Dark);Houses2::hood(b,{x,y+tall-.15,z+to*1.3},.18);};
        int k=0;for(double x=-end+9;x<end;x+=d.of(11,15)){const int e=k++%2?1:-1;lamp(x,e*(in-.8),street,4.8,-e);}      // both sides from one number: before, the order was left to the compiler (clang gave this one)
        for(int e:{-1,1})for(double x=-end+14;x<end;x+=d.of(16,23))lamp(x,e*lane,street,3.4,-e);
        std::fprintf(stderr,"rock: %d houses against the heat, %d wind towers, %zu landmarks\n",v.count,v.towers,mark.size());
    }
    // The gate hall: a house of four storeys across the main street, two wings and a high vault, all its rooms look along the street.
    void gate(LavaHouses& v,double x,double in,double deep){
        const double y=street,Z=in+deep,H=20,L=7.5;for(int e:{-1,1}){b.loft(y-.3,y+H,{x,e*(in+deep/2),L,deep/2,.5},{x,e*(in+deep/2),L-.5,deep/2-.3,.5},Quarry);b.box(x-L-.3,x+L+.3,y+H,y+H+.7,std::min(e*(in-.2),e*(Z+.2)),std::max(e*(in-.2),e*(Z+.2)),Granite);}
        b.arch(x,0,y+7,y+H+3.5,in+.3,L-.4,in-.6,5.6,Kit::Rise,Ashlar,M_PI/2);b.box(x-L,x+L,y+H+3.5,y+H+4.3,-in-1,in+1,Granite);Solid& s=b.put(Cylinder,{x,y+H+4.2,0},{L-.6,in+.4,4.2},Copper);s.u={1,0,0};s.v={0,0,1};s.w={0,-1,0};
        for(int f:{-1,1}){b.at={x+f*(L-.05),0,0};b.yaw=f>0?-M_PI/2:M_PI/2;for(int e:{-1,1})for(int k=0;k<4;++k)for(int i=0;i<3;++i)if(d.odds(.85))v.window(e*(in+1.7+i*2.9),y+2.3+k*4.6,.35+k*.10,.55,.8,2.9);for(int i=-1;i<2;++i)v.window(i*3.3,y+H+.4,.4,.7,1.1,3.3);for(int e:{-1,1})Houses2::hood(b,{e*(in-1.),y+6.4,-.5},.2);b.at={};b.yaw=0;}
        ++houses;
    }
    // The bell: a frame of four leaning legs, in it a drop of dark slag glass that is struck when the lake rises. Deep steps round it are the meeting place.
    void bell(LavaHouses& v,P at,double H){
        b.at=at;for(int i=0;i<4;++i)b.box(-7+i*.8,7-i*.8,.3*i,.3*i+.3,-6+i*.7,6-i*.7,i%2?Slab:Granite);for(int s:{-1,1})for(int o:{-1,1})b.loft(1.2,H,{s*4.6,o*3.8,.75,.75,.15},{s*1.5,o*1.3,.5,.5,.12},Granite);b.box(-2.4,2.4,H,H+1.2,-2.2,2.2,Rust);b.loft(H+1.2,H+4.6,{0,0,2.,1.8,.4},{0,0,.2,.2,.1},Copper);
        const double r=std::min(2.1,H*.1);b.rod({0,H*.76,0},{0,H,0},.14,Dark);b.loft(H*.34,H*.52,{0,0,r*.7,r*.7,r*.65},{0,0,r,r,r*.95},Hull);b.loft(H*.52,H*.77,{0,0,r,r,r*.95},{0,0,.3,.3,.28},Hull);for(int s:{-1,1})Houses2::hood(b,{s*3.6,4.4,0},.16);b.yaw=at.z>0?0:M_PI;for(int s:{-1,1})v.hang(s*4.2,s>0?4.5:4.1,-4.2,.8,.10);b.yaw=0;b.at={};
    }
    // The end of the market vault: riveted plates in a rim, a hatch with its wheel, and the name of the hall in the cord writing of the place, as raised iron.
    void gable(double x,double z,int f){
        b.at={x,street+6.1,z};b.yaw=f>0?-M_PI/2:M_PI/2;const auto disc=[&](double rx,double ry,double z0,double z1,int m){Solid& s=b.put(Cylinder,{0,0,(z0+z1)/2},{rx,(z1-z0)/2,ry},m);const P u=b.turn({1,0,0}),v=b.turn({0,0,1});s.u=u;s.v=v;s.w=u.cross(v);};
        disc(4.42,2.72,-.16,.1,Rust);disc(4.12,2.42,-.22,.1,Copper);for(double q:{-2.7,-.95,.95,2.7}){const double h=2.42*std::sqrt(1-q*q/17.);b.box(q-.09,q+.09,-h,h,-.27,-.2,Rust);for(double y=-h+.2;y<h;y+=.42)b.box(q-.045,q+.045,y-.045,y+.045,-.31,-.26,Dark);}
        for(int i=0;i<40;++i){const double a=i*M_PI/20;b.box(4.27*std::cos(a)-.05,4.27*std::cos(a)+.05,2.57*std::sin(a)-.05,2.57*std::sin(a)+.05,-.21,-.15,Dark);}
        disc(.78,.78,-.34,-.2,Dark);disc(.62,.62,-.40,-.3,Rust);for(int i=0;i<3;++i){const double a=i*M_PI/3;b.rod({-.36*std::cos(a),-.36*std::sin(a),-.47},{.36*std::cos(a),.36*std::sin(a),-.47},.03,Dark);}
        const n2::Text t=n2::writeCord(n2::spell(d.odds(.5)?"ka-lon":"ta-ren"));const double S=std::min(.62,2.9/t.w),y0=.98;      // front looks along local -z, so the reader's right is local -x
        const auto put=[&](double ax,double ay,double bx,double by){b.rod({-(ax-t.w/2)*S,y0+ay*S,-.29},{-(bx-t.w/2)*S,y0+by*S,-.29},.045,Dark);};
        for(const auto& m:t.marks){if(!m.arc){put(m.ax,m.ay,m.bx,m.by);continue;}const int n=std::max(2,int(12*std::abs(m.sweep)));for(int i=0;i<n;++i){const double a=(m.by+m.sweep*i/n)*2*M_PI,c=(m.by+m.sweep*(i+1)/n)*2*M_PI;put(m.ax+m.bx*std::cos(a),m.ay+m.bx*std::sin(a),m.ax+m.bx*std::cos(c),m.ay+m.bx*std::sin(c));}}
        b.at={};b.yaw=0;
    }
    // What makes a street of a gap between houses: stalls under awnings, carts, steam and water lines with taps on the house fronts, drains, benches, goods before the doors, cloths across, and people.
    void life(){
        const double end=g.wide/2-bow[0].foot,in=6.5;int stalls=0,carts=0,people=0;const auto level=[&](double x){return street+(x>xm?past(seed).step:0.);};
        const auto person=[&](const char* who,double x,double z,double spin){std::fprintf(stderr,"form %s %.2f %.2f %.2f %.3f %u\n",who,x,level(x)+.02,z,spin,unsigned(d.next()%9973)+1);++people;};
        for(double x=-end+8;x<end;x+=d.of(5.5,15)){const int e=d.odds(.5)?1:-1;const double y=level(x),near_=std::exp(-std::pow((x-xm)/160,2));if(std::abs(x-xm)<3)continue;b.at={x,y,e*(in-1.55)};b.yaw=e>0?0:M_PI;const double k=d.of(0,1);
            if(k<.34+.25*near_){++stalls;const double w=d.of(1.3,2.1);b.box(-w,w,.82,.9,-.5,.5,Timber);for(int s:{-1,1}){b.box(s*(w-.1)-.05,s*(w-.1)+.05,0,.85,-.45,.45,Timber);b.rod({s*w,0,.75},{s*w,2.5,.75},.04,Dark);b.rod({s*w,0,-.95},{s*w,2.05,-.95},.04,Dark);}
                Solid& s=b.put(Box,{0,2.3,-.1},{w+.2,.02,1.05},d.odds(.6)?Cloth:SheetOchre);const P v=b.turn({0,.97,-.243}),q=b.turn({0,.243,.97});s.v=v;s.w=q;s.u=v.cross(q);for(double a=-w+.15;a<w-.3;){const double l=d.of(.22,.5);const int m=int(d.of(0,4.99));if(m<2)b.box(a,a+l,.9,1.0+d.of(.02,.16),-.4,.38,m?Clay:Timber);else for(double z:{-.25,.12})b.loft(.9,1.02+d.of(.02,.2),{a+l/2,z,l*.3,l*.3,l*.29},{a+l/2,z,l*.2,l*.2,l*.19},m==2?Copper:m==3?Ochre:Ceramic);a+=l+.06;}
                Houses2::hood(b,{0,2.12,.1},.09);const P at=b.at;const double was=b.yaw;b.at={};b.yaw=0;if(d.odds(.35))person("seller",x,e*(in-.75),e>0?M_PI:0);b.at=at;b.yaw=was;}
            else if(k<.70){++carts;const double l=d.of(1.0,1.5);b.box(-l,l,.62,.70,-.55,.55,Timber);for(int s:{-1,1}){b.box(-l,l,.7,1.05,s*.55-.03,s*.55+.03,Timber);wheel(b,{.15,.42,s*.68},.42,.3*s+x);b.rod({-l,.66,s*.4},{-l-1.2,.92,s*.33},.035,Timber);}for(int i=0;i<3;++i)if(d.odds(.75)){const double a=-l+.4+i*(2*l-.7)/3;if(d.odds(.5))b.box(a-.25,a+.3,.7,.98+d.of(0,.35),-.4,.42,Quarry);else b.loft(.7,1.5,{a,0,.24,.24,.23},{a,0,.27,.27,.26},Rust);}}
            else if(k<.86){b.box(-1.1,1.1,.40,.50,.3,.8,Granite);for(int s:{-1,1})b.box(s*.8-.13,s*.8+.13,0,.4,.35,.75,Granite);}
            else{for(int i=0;i<4;++i){const double a=-.9+i*.6,r=d.of(.2,.28),h=d.of(.6,.95);b.loft(0,h*.5,{a,.9,r*.85,r*.85,r*.83},{a,.9,r,r,r*.98},i%2?Rust:Timber);b.loft(h*.5,h,{a,.9,r,r,r*.98},{a,.9,r*.85,r*.85,r*.83},i%2?Rust:Timber);}}
            b.at={};b.yaw=0;}
        for(int e:{-1,1}){double x=-end+6;while(x<end-8){const double l=d.of(9,30),x1=std::min(end-2,x+l),y=level(x),z=e*(in-.12);if(x<xm&&x1>xm){x=xm+1.2;continue;}const double h=d.of(2.9,3.3);b.rod({x,y+h,z},{x1,y+h,z},.10,Copper);b.rod({x,y+h+.3,z},{x1,y+h+.3,z},.07,Rust);for(double a=x+.4;a<x1;a+=2.7){b.box(a-.05,a+.05,y+h-.18,y+h+.45,std::min(z,z+e*.3),std::max(z,z+e*.3),Dark);if(d.odds(.13)){b.rod({a+.6,y+h,z},{a+.6,y+.9,z},.05,Copper);b.rod({a+.6,y+.95,z},{a+.6,y+.95,z-e*.28},.04,Copper);b.box(a+.25,a+.95,y,y+.42,std::min(z,z-e*.55),std::max(z,z-e*.55),Granite);}}x=x1+d.of(1,9);}
            for(double a=-end+3;a<end-4;a+=3){if(std::abs(a-xm)<4)continue;const double y=level(a);b.box(a,a+2.96,y+.004,y+.02,e*4.35-.17,e*4.35+.17,Dark);}}                                                                    // the drain; the stone beside it is worn by wheels
        // Two pairs of wheel stones, smooth and dark from use, some broken and set anew; mended places in the paving; iron covers over the steam and water ducts.
        const auto rnd_=[](double a,double b){const double v=std::sin(a*12.9898+b*78.233)*43758.5453;return v-std::floor(v);};
        Dice w_(seed*971+13);for(double z:{-2.75,-1.45,1.45,2.75})for(double x=-end+3;x<end-5;){const double l=w_.of(1.6,3.4);if(std::abs(x-xm)>4.5){const bool broken=w_.odds(.05);const double y=level(x),h=y+.003+.5*w_.of(0,.006);(void)w_.odds(.12);if(broken){const double c=x+l*(.35+.3*rnd_(x,z));b.box(x,c-.012,y-.05,h,z-.19,z+.19,Quarry);b.box(c,x+l-.007,y-.05,h-.004,z-.185,z+.19,Quarry);}else b.box(x,x+l-.007,y-.05,h,z-.19,z+.19,Quarry);}      // no gap in the row: a broken stone lies there in two pieces
           x+=l;}
        for(double x=-end+9;x<end-9;x+=w_.of(5,17)){if(std::abs(x-xm)<6)continue;const double y=level(x),z=w_.of(-3.9,3.9),k=w_.of(0,1);
            if(k<.5){const int n=1+int(w_.of(0,3.9)),m=k<.2?Brick:k<.38?Quarry:Cast;for(int i=0;i<n;++i){w_.of(0,.012);w_.of(.45,.8);w_.of(.45,.8);}(void)m;}      // mended places come with the paving's own rule
            else if(k<.8){b.drum(x,z,y-.05,y+.016,.42,.42,Dark);b.ring(x,z,y-.05,y+.022,.50,.50,.08,Rust);for(int i=0;i<6;++i){const double q=i*M_PI/3;b.box(x+.24*std::cos(q)-.03,x+.24*std::cos(q)+.03,y,y+.024,z+.24*std::sin(q)-.03,z+.24*std::sin(q)+.03,Rust);}}
            else{b.box(x-.84,x+.84,y-.05,y+.003,z-.44,z+.44,Dark);for(int s:{-1,1}){b.box(x-.9,x+.9,y-.05,y+.034,z+s*.47-.03,z+s*.47+.03,Rust);b.box(x+s*.87-.03,x+s*.87+.03,y-.05,y+.034,z-.44,z+.44,Rust);}for(int i=0;i<16;++i)b.box(x-.80+i*.1033,x-.765+i*.1033,y,y+.031,z-.44,z+.44,Rust);b.box(x-.84,x+.84,y,y+.026,z-.02,z+.02,Rust);}}      // a frame with bars over a dark well
        for(double x=-end+20;x<end;x+=d.of(22,60)){if(std::abs(x-xm)<6)continue;const double y=level(x)+d.of(5.2,7.5);b.tube({x,y,-in},{x+d.of(-2,2),y-1.6,0},{x+d.of(-1,1),y,in},.02,Dark);if((unsigned(std::llround(x*10))*2654435761u>>20)%100<48){const double c=y-1.42,r=.10;b.rod({x,y-.78,0},{x,c+.2,0},.008,Dark);b.loft(c+.17,c+.27,{x,0,.17,.17,.06},{x,0,.03,.03,.01},Dark);b.loft(c+.22,c+.33,{x,0,.40,.40,.40},{x,0,.07,.07,.07},Rust);b.box(x-.10,x+.10,c-.23,c-.19,-.10,.10,Dark);for(int p:{-1,1})for(int q:{-1,1})b.rod({x+p*.115,c+.18,q*.115},{x+p*.09,c-.20,q*.09},.008,Dark);b.put(Oval,{x,c,0},{r,r*1.25,r},Lamp).s[6]=22;}      // a lantern in the middle of some ropes
            for(double z=-in+1.2;z<in-1;z+=d.of(1.1,1.9)){const double s=1-z*z/(in*in),yy=y-.8*s;b.box(x-.02,x+.02,yy-d.of(.5,1.1),yy,z-.35,z+.35,Cloth);}}
        // People where they have something to do: more near the middle. PEOPLE costs memory, so a few dozen, not a crowd.
        static const char* const alone[4]={"stander","sweeper","worker","stander"};for(int i=0;i<16;++i){const double x=xm+(d.odds(.5)?1:-1)*(5+std::pow(d.of(0,1),1.4)*120),z=d.of(-3.6,3.6);if(i%3==0){person("talker",x,z,0);person("listener",x,z+1.15,M_PI);}else person(alone[int(d.of(0,3.99))],x,z,d.of(0,2*M_PI));}
        {Dice more(seed*577+3);for(int i=0;i<18;++i){const double x=xm+(more.odds(.5)?1:-1)*(6+std::pow(more.of(0,1),1.2)*95),z=(more.odds(.5)?1:-1)*more.of(3.2,4.6);if(i%3==0){person("talker",x,z,0);person("listener",x,z+1.15,M_PI);}else person(i%3==1?"stander":"worker",x,z,z>0?0:M_PI);}}      // along the house fronts, by the stalls and doors
        std::fprintf(stderr,"rock: on the street %d stalls, %d carts, %d people\n",stalls,carts,people);
    }
    void house(LavaHouses& v,P at,double yaw,double w,double deep,int floors,bool hot){v.house(at,yaw,w-.12,deep,floors,hot);++houses;}
    // Last came the houses on the back of the great arch, on level steps cut into it.
    void crest(const Bow& q){
        LavaHouses v{kit,b,d};v.light=true;
        for(int e:{-1,1})for(double x=q.mid()-q.a()*.42;x<q.mid()+q.a()*.42;){
            const double w=d.of(8,12),y=std::max(q.top(x),q.top(x+w))+.5,lo=std::min(q.top(x),q.top(x+w))-1;
            b.box(x,x+w,lo,y,e*zr-rib/2-.6,e*zr+rib/2+.6,Granite);
            if(d.odds(.5)){b.rod({x+.4,y,e*(zr-rib/2+.8)},{x+.4,y+3.1,e*(zr-rib/2+.8)},.06,Dark);Houses2::hood(b,{x+.4,y+3.1,e*(zr-rib/2+.8)},.18);}
            if(d.odds(.72)){house(v,{x+w/2,y,e*(zr-1.2)},e>0?0:M_PI,w-1.2,std::min(9.,rib-5),1+int(d.of(0,2.3)),true);}
            x+=w;
        }
    }
};
}
