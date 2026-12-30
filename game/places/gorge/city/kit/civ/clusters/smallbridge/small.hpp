#pragma once
#include "../../structure/nature-on.hpp"
// small.hpp: the bridges people walk over every day, 12 to 100 m long, 2.4 to 9 m wide. Five forms from one maker:
//   Stone (one arch below the street), Timber (trusses beside it, sometimes roofed), Iron (a bow above it, hangers), Rope (planks on cables between stone gates), Shops (houses on both edges of a wide arch or of beams).
//   SmallBridge q{...};  std::vector<civ::Copy> c=civ::smallBridge(kit,q);      once, while the town is being built. kit: HouseKit. Empty with q.fault set if no form fits.
// a, b: middle of the street at both ends, in the kit's own metres; the street runs straight from one to the other, stepped where it is steeper than 1 : 10. width: free width between the parapets.
// Everything above the street's depth of 2.5 m stays within width/2 + 1.3 m of the middle line, stair towers within at least 2.85 m (Shops: + 4.0, balconies and pipes of its houses not counted), and goes no further than 1.6 m behind the ends; only the pointed piers of a stone bridge with several arches, deep below the street, reach width/2 + 2.6. below: free height under the street that may be used, middle; above: the same over it.
// Strength is not calculated. The end piers reach footA and footB down; ends.py measures them.
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include "../works-sure.hpp"
#include <string>
#include <vector>
#include "../../structure/house_at.hpp"
namespace civ {
struct SmallBridge {
    enum Form {Any=-1,Stone,Timber,Iron,Rope,Shops};
    P a,b;
    P zero{0,0,0};                                                  // added to a and b it gives the plan's place; the houses on it take stone and age from there
    double width=4;
    int form=Any,year=300;
    bool stairOpen=false;                                           // the stair stands on piers and arches, so that a lane can run below it; otherwise on solid masonry
    bool stairHigh=false;                                           // the stair of a level bridge stands at the high bank instead of the low one (where a lane runs below the low end)
    bool slopedCap=false;                                           // Stone with real steps: one sloping cap along the parapet (later, richer); otherwise a level cap stone for every step
    bool cart=false;                                                // for carts and people who cannot climb: no step anywhere, the street rises gently to the middle, nowhere steeper than Fall, wheel guards on both sides (they take 0.3 m each from the width). Not as Rope
    double crown=0;                                                 // filled in: how far the middle of a cart bridge stands above the straight line between its ends
    bool roof=false;                                                // Timber: with a shingled roof (needs 7 m above the street); form Any decides itself
    int arches=1;                                                   // Stone: several equal arches on piers; whoever asks for them has checked that no lane runs where a pier stands
    double below=1e9,above=1e9;
    double footA=0,footB=0;                                         // height of the street over the land just behind each end: the end piers go down that far and 2 m into the ground
    unsigned seed=1;
    std::string fault;
    std::vector<P> walk;                                            // filled in: the way over the bridge as points on its floor, in the frame of the returned copy (for the test, for people)
};
namespace smallbridge {
struct Maker {
    HouseKit& kit;
    Build& b;
    Dice& d;
    P from,along;                                                   // plan place of the start, direction of the street on the level
    double L,rise,W;                                                // length on the level, height gained, half free width
    double footA=0,footB=0;
    bool openA=false,openB=false;                                   // a stair stands at this end and carries it: no end pier
    double crown=0;                                                 // the street of a cart bridge is a flat arch
    bool slopedCap=false,cart=false;
    int patch=0;                                                    // planks still to come of a repair
    double y(double x)const{const double t=std::clamp(x/L,0.,1.);return rise*x/L+crown*4*t*(1-t);}
    double slope()const{return std::abs(rise)/L;}
    void rail(double z,double x0,double x1,double every,int post,int hand,double high=1.05){      // follows the street
        const int n=std::max(1,int(std::lround((x1-x0)/every)));
        for(int i=0;i<=n;++i){
            const double x=x0+(x1-x0)*i/n;
            b.rod({x,y(x)-.15,z},{x,y(x)+high,z},.032,post);
        }
        const int parts=crown>0?n:1;                                // follows the arch of a cart bridge
        for(double h:{high,high*.52})for(int i=0;i<parts;++i){
            const double p=x0+(x1-x0)*i/parts,q=x0+(x1-x0)*(i+1)/parts;
            b.rod({p,y(p)+h,z},{q,y(q)+h,z},h==high?.04:.018,hand);
        }
        for(int i=0;i<n;++i){
            const double x=x0+(x1-x0)*(i+.5)/n;
            if(every<1.7)b.rod({x,y(x)+.05,z},{x,y(x)+high,z},.012,post);
        }
    }
    int plank(){                                                    // repairs come in runs of one to four planks, at no even distance, from other wood
        if(patch>0){--patch;return Bark;}
        if(d.odds(.022))patch=int(d.of(0,3.9));
        else return Timber;
        return Bark;
    }
    Solid& tilted(P p,P q,double low,double high,double hz,int m){   // a stone or plank whose long side follows p-q; low, high: its under and upper side over that line
        const P u=(q-p).unit(),w{0,0,1},v=w.cross(u)*(q.x<p.x?-1.:1.);
        Solid& s=b.put(Box,(p+q)*.5+P{0,(low+high)/2,0},{(q-p).size()/2,(high-low)/2*std::abs(v.y),hz},m);
        s.u=u;s.v=v;s.w=u.cross(v);
        return s;
    }
    void newel(double x,double y0,double z,double hz,int m,int cap){     // the post a sloping parapet starts and ends at
        b.box(x-.26,x+.26,y0-.7,y0+1.16,z-hz,z+hz,m);
        b.box(x-.31,x+.31,y0+1.16,y0+1.28,z-hz-.05,z+hz+.05,cap);
    }
    // A parapet along the sloping line p-q (street height), with one sloping cap of long stones.
    void sloping(P p,P q,double low,double hz,int m,int cap){
        tilted(p,q,low+.02,.98,hz-.04,m);                           // closed core: the joints between the stones are filled, no sun comes through (b36)
        const int n=std::max(1,int(std::lround((q-p).size()/1.45)));
        for(int i=0;i<n;++i){
            const P a=p+(q-p)*(double(i)/n),c=p+(q-p)*(double(i+1)/n),g=(c-a).unit()*.004;
            tilted(a+g,c-g,low,.92,hz-d.of(0,.012),d.odds(.07)?int(Cast):m);
            tilted(a+g*.6,c-g*.6,.92,1.06+d.of(-.006,.006),hz+.06,cap);
        }
    }
    void street(double x0,double x1,double half,bool wood){         // level treads where it is steep, slabs or planks where it is not
        const double tread=slope()>.1?std::clamp(.17/slope(),.27,.42):wood?.26:.85;      // steps of 17 cm; the steepest, 1 : 1.6, have 17 on 27
        const int n=std::max(1,int(std::lround((x1-x0)/tread)));
        for(int i=0;i<n;++i){
            const double p=x0+(x1-x0)*i/n,q=x0+(x1-x0)*(i+1)/n,top=std::max(y(p),y(q))-(slope()>.1?.0:std::abs(y(q)-y(p))/2);
            if(wood){
                const double off=d.of(-.05,.05);
                const int m=plank();
                const double up=(d.of(-.006,.006)+(m==Bark?d.of(-.004,.005):0))*(cart?.3:1),edge=m==Bark?d.of(-.04,.09):0;
                if(slope()>.1)b.box(p+.008,q-.008,top-.075,top+up,-half+off-edge,half+off+edge,m);
                else tilted({p+.008,y(p),off},{q-.008,y(q),off},-.075,up,half+edge,m);
            }else for(double z=-half;z<half-.01;){
                double w=d.of(.7,1.4);
                if(half-z-w<.4)w=half-z;
                const int m=d.odds(.1)?Granite:Pave;
                if(slope()>.1)b.box(p+.006,q-.006,top-.26,top+d.of(-.007,.004),z+.006,z+w-.006,m);
                else tilted({p+.006,y(p),z+w/2},{q-.006,y(q),z+w/2},-.26,d.of(-.007,.004),w/2-.006,m);      // paving follows the slope, no edges for wheels and feet
                z+=w;
            }
        }
    }
    static bool floorByKind(){static const bool on=[]{const char* f=std::getenv("PERI_CIV_BRIDGEFLOOR");return f&&*f=='1';}();return on;}
    // PERI_CIV_BRIDGEFLOOR=1: an iron bridge carries no paving of a square. Beams lengthwise on its cross beams, on them boards with a worn runway of long planks, or ribbed sheet whose ribs are worn off where people walk.
    void ironFloor(double half){
        Dice f(unsigned(std::llround(L*1000))*2654435761u+unsigned(std::llround(half*1000))+77);
        const bool boards=f.odds(.55);
        const double line=std::min(.56,half*.42),off=f.of(-.12,.12);    // half width of the walking line; it runs a little beside the middle
        const int bays=std::max(8,2*int(std::lround(L/5.))),beams=std::max(3,int(std::lround(2*half/.95))+1);
        for(int i=0;i<bays;++i)for(int k=0;k<beams;++k){
            const double x0=L*i/bays,x1=L*(i+1)/bays,z=-half+.12+(2*half-.24)*k/(beams-1);
            tilted({x0+.004,y(x0),z},{x1-.004,y(x1),z},-.25,-.07,.035,Dark);
            tilted({x0+.004,y(x0),z},{x1-.004,y(x1),z},-.265,-.25,.075,Dark);      // lower flange, seen from below
        }
        if(boards){
            const int n=std::max(1,int(std::lround(L/.24)));
            for(int i=0;i<n;++i){
                const double p=L*i/n+.006,q=L*(i+1)/n-.006;
                const int m=plank();
                const double up=f.of(-.005,.005);
                for(int e:{-1,1}){
                    const double z0=off+e*line+e*.006,z1=e*(half+f.of(-.03,.05));
                    tilted({p,y(p),(z0+z1)/2},{q,y(q),(z0+z1)/2},-.07,up,std::abs(z1-z0)/2,m);
                }
            }
            for(int k=0;k<5;++k)for(double x=-f.of(0,2.);x<L;){            // the runway: long planks, joints out of step, lower by what the feet have taken
                const double e=x+f.of(2.2,3.1),p=std::max(0.,x)+.004,q=std::min(L,e)-.004,w=2*line/5,z=off-line+w*(k+.5);
                if(q-p>.15)tilted({p,y(p),z},{q,y(q),z},-.07,(k==1||k==2||k==3?-.008:-.003)+f.of(-.002,.002),w/2-.004,f.odds(.06)?int(Bark):int(Timber));
                x=e;
            }
            return;
        }
        const int n=std::max(1,int(std::lround(L/1.25)));
        for(int i=0;i<n;++i){
            const double x0=L*i/n,x1=L*(i+1)/n;
            for(int e:{-1,1}){
                const int m=f.odds(.07)?int(Rust):int(Dark);                // a plate put in later rusts from its edge
                tilted({x0+.003,y(x0),e*half/2},{x1-.003,y(x1),e*half/2},-.07,-.006,half/2-.003,m);
                for(int k=0;k<9;++k){
                    const double x=x0+(x1-x0)*(k+.9)/9.8,z0=off+e*line,z1=e*(half-.05);
                    b.box(x-.012,x+.012,y(x)-.03,y(x),std::min(z0,z1),std::max(z0,z1),m);
                }
                for(int k=0;k<4;++k)b.put(Oval,{x0+.055,y(x0)-.004,e*(line+.15+(half-line-.3)*k/3)},{.016,.010,.016},Dark);
            }
        }
    }
    void guards(int kind){                                          // keep the wheels off the parapet. kind 0: kerb of stone with a guard stone every few metres, 1: squared trunks on blocks, water runs off below them
        const double z=W-.15,every=kind?3.2:1.1;
        const int n=std::max(1,int(std::lround((L-.6)/every)));
        for(int e:{-1,1})for(int i=0;i<n;++i){
            const double x0=.3+(L-.6)*i/n,x1=.3+(L-.6)*(i+1)/n,xm=(x0+x1)/2;
            const P p{x0,y(x0)+(kind?.23:.09),e*z},q{x1,y(x1)+(kind?.23:.09),e*z};
            Solid& s=b.put(Box,(p+q)*.5,{(q-p).size()/2-.008,kind?.11:.13,kind?.11:.14},kind?int(Timber):d.odds(.15)?int(Cast):int(Granite));
            s.u=(q-p).unit();s.w={0,0,1};s.v=s.w.cross(s.u);
            if(kind){
                for(double x:{x0+.3,xm,x1-.3})b.box(x-.12,x+.12,y(x)-.03,y(x)+.13,e*z-.1,e*z+.1,Timber);
                b.box(x0-.05,x0+.05,y(x0)+.10,y(x0)+.355,e*z-.12,e*z+.12,Rust);
            }else if(i%5==2)b.put(Oval,{xm,y(xm)+.2,e*z},{.17,.42,.15},Granite);      // rubbed round by wheels
        }
        for(double x:{.12,L-.12})for(int e:{-1,1})b.put(Oval,{x,y(x)+.25,e*z},{.2,.6,.15},Granite);
    }
    void lamp(double x,double z,double high,int post){
        const double y0=y(x);
        b.rod({x,y0,z},{x,y0+high,z},.045,post);
        b.rod({x,y0+high-.08,z},{x,y0+high-.02,z*.8},.022,Dark);
        Houses2::hood(b,{x,y0+high-.32,z*.8},.13,Copper);
    }
    void abutment(double x,double down,double out,int m){           // courses of large stone, thicker below
        if(x<L/2?openA:openB)return;
        const double s=x<L/2?-1:1;
        down=std::max(down,(x<L/2?footA:footB)+2);
        const int n=std::max(2,int(std::lround(down/.6)));
        for(int i=0;i<n;++i){
            const double t=down*i/n,grow=std::min(.02*i,.9)+d.of(0,.03),wide=std::min(grow,(out>2?3.95:1.28)-out),y1=y(x)-.24-t;
            b.box(std::min(x-s*.5,x+s*1.5)-(s>0?grow:0),std::max(x-s*.5,x+s*1.5)+(s<0?grow:0),y1-down/n+.012,y1,-W-out-wide,W+out+wide,i%4==1?Granite:m);
        }
    }
    // A stone arch from end to end. drop: how far its springing lies under the street, half: half width of the barrel.
    double barrel(double half,double drop,double thick,int m,int trim,double from_=0,double to_=-1){
        const double l0=from_,l1=to_<0?L:to_,run=l1-l0;
        const int n=std::max(15,int(run/.62)|1);
        const auto at=[&](double t){return P{l0+run*t,y(l0+run*t)-.3-thick-drop*(1-4*t*(1-t)),0};};
        for(int i=0;i<n;++i){
            const double t0=double(i)/n,t1=double(i+1)/n;
            const P p=at(t0),q=at(t1),mid=(p+q)*.5,along=(q-p).unit(),over=P{-along.y,along.x,0};
            const double l=(q-p).size()/2;
            const bool key=i==n/2;
            for(int e:{-1,1}){                                      // face stones stand out and differ a little
                const double o=d.of(.03,.07)+(key?.07:0);
                Solid& s=b.put(Box,mid+over*(thick/2+(key?.05:0))+P{0,0,e*(half-.25+o)},{l-.01,thick/2+(key?.08:0),.25},key?trim:d.odds(.08)?int(Cast):m);
                s.u=along;
                s.v=over;
                s.w={0,0,1};
            }
            Solid& s=b.put(Box,mid+over*(thick/2+.02),{l+.02,thick/2-.02,half-.3},m);
            s.u=along;
            s.v=over;
            s.w={0,0,1};
            // walls over the arch, in courses
            const double x0=p.x,x1=q.x,low=std::max(p.y,q.y)+thick*.75,top=std::min(y(x0),y(x1))-.24;
            const int k=std::max(1,int(std::lround((top-low)/.45)));
            if(top-low>.06)for(int e:{-1,1})for(int j=0;j<k;++j)b.box(x0+.006,x1-.006,low+(top-low)*j/k+.006,low+(top-low)*(j+1)/k-.006,e*(half-.18)-.18-d.of(0,.025),e*(half-.18)+.18+d.of(0,.025),d.odds(.06)?Granite:m);
            if(top-low>.06)b.box(x0,x1,low,top,-half+.3,half-.3,m);
        }
        return thick;
    }
    void parapet(double half,int m,int cap,double gap=0){           // gap: half width of the opening at the refuge in the middle
        const bool steps=slope()>.1&&!slopedCap;
        if(!steps){
            for(int e:{-1,1}){
                const double z=e*(half+.02);
                const auto line=[&](double x0,double x1){
                    const int n=crown>0?std::max(2,int((x1-x0)/4)):1;
                    for(int i=0;i<n;++i){const double p=x0+(x1-x0)*i/n,q=x0+(x1-x0)*(i+1)/n;sloping({p,y(p),z},{q,y(q),z},-.3,.19,m,cap);}
                    newel(x0+.1,y(x0+.1),z,.25,m,cap);
                    newel(x1-.1,y(x1-.1),z,.25,m,cap);
                };
                if(gap>0)line(0,L/2-gap),line(L/2+gap,L);
                else line(0,L);
                for(double x=3;x<L-2;x+=6.5)if(std::abs(x-L/2)>gap+.5)b.rod({x,y(x)-.10,e*(half-.1)},{x,y(x)-.18,e*(half+.55)},.07,m);
            }
            return;
        }
        const double tread=std::clamp(.17/slope(),.27,.42);         // the same steps as the street has: every step its own level cap stone
        const int n=std::max(1,int(std::lround(L/tread)));
        for(int e:{-1,1})for(double x:{.1,L-.1})newel(x,y(x),e*(half+.02),.25,m,cap);
        for(int i=0;i<n;++i){
            const double x0=L*i/n,x1=L*(i+1)/n,base=std::min(y(x0),y(x1)),top=std::max(y(x0),y(x1));
            if(std::abs((x0+x1)/2-L/2)<gap)continue;
            for(int e:{-1,1}){
                const bool spout=i%19==7;
                b.box(x0-.01,x1+.01,base-.23,base+.95,e*(half+.02)-.15,e*(half+.02)+.15,m);      // closed core behind the joints
                b.box(x0+.006,x1-.006,base-.25,top+.92,e*(half+.02)-.19,e*(half+.02)+.19,d.odds(.07)?Cast:m);
                b.box(x0+.004,x1-.004,top+.92,top+1.06+d.of(-.008,.008),e*(half+.02)-.25,e*(half+.02)+.25,cap);
                if(spout)b.rod({(x0+x1)/2,base-.06,e*(half-.1)},{(x0+x1)/2,base-.14,e*(half+.55)},.07,m);
            }
        }
    }
    void stone(double below,int arches){
        const double each=L/arches,thick=.45+each/85,drop=std::min({each*.36,below-1-thick,14.});
        const int m=d.odds(.5)?Lime:Quarry,cap=m==Lime?Pale:Granite;
        abutment(0,drop+3,.5,m);
        abutment(L,drop+3,.5,m);
        for(int i=0;i<arches;++i)barrel(W+.42,drop,thick,m,cap,each*i,each*(i+1));
        for(int i=1;i<arches;++i){                                  // piers with a pointed cutwater on both sides, wider at the foot, a cap where the arches spring
            const double x=each*i,spring=y(x)-.3-thick-drop,foot=y(x)-below-3,h=.75+each/28;
            const int rows=std::max(2,int((spring+thick-foot)/.7));
            for(int k=0;k<rows;++k){
                const double y0=foot+(spring+thick-foot)*k/rows,y1=foot+(spring+thick-foot)*(k+1)/rows,g=h+.35*(1-double(k)/rows)+d.of(0,.03);
                b.box(x-g,x+g,y0+.006,y1-.006,-W-.42,W+.42,k%5==4?Granite:m);
                for(int e:{-1,1})b.put(Box,{x,(y0+y1)/2,e*(W+.42)},{g*.6,(y1-y0)/2-.006,g*.6},k%5==4?Granite:m,M_PI/4);      // the point that parts the water
            }
            b.box(x-h-.22,x+h+.22,spring-.1,spring+.22,-W-.6,W+.6,cap);
            b.box(x-h,x+h,spring+.1,y(x)-.3-slope()*h,-W-.3,W+.3,m);      // stays under the street on the downhill side too
        }
        street(0,L,W+.02,false);
        const bool refuge=L>34;
        parapet(W+.22,m,cap,refuge?1.45:0);
        for(double x=L*.12;x<L;x+=std::max(9.,L*.38))lamp(x,(int(x)%2?1:-1)*(W+.2),3.2,Dark);
        if(refuge)for(int e:{-1,1}){                                // a place to stand aside, on a stone bracket, with a bench and a wall of its own
            const double x=L/2,y0=y(x),step=slope()*2.1;
            const auto wall=[&](double x0,double x1,double z0,double z1,double low,double high,int mat){b.box(x0,x1,low,high,std::min(e*z0,e*z1),std::max(e*z0,e*z1),mat);};
            b.loft(y0-1.9-step,y0-.25-step,{x,e*(W+.4),.5,.12,.05},{x,e*(W+.7),1.9,.38,.1},m);
            wall(x-2.1,x+2.1,W-.02,W+1.25,y0-.25-step,y0,Pave);
            wall(x-2.1,x+2.1,W+1.0,W+1.25,y0,y0+.95,m);
            for(int s:{-1,1})wall(std::min(x+s*1.85,x+s*2.1),std::max(x+s*1.85,x+s*2.1),W+.05,W+1.0,y0,y0+.95+(s*rise>0?step:0),m);
            wall(x-2.14,x+2.14,W+.97,W+1.28,y0+.95,y0+1.07,cap);
            wall(x-1.4,x+1.4,W+.58,W+.98,y0+.38,y0+.46,Timber);
            for(double u:{-1.,1.})wall(x+u-.1,x+u+.1,W+.62,W+.95,y0,y0+.38,m);
        }
        for(int i=0;i<3;++i){                                       // moss and small plants where water leaves the joints
            const double x=d.of(.1,.9)*L;
            for(int k=0;k<7;++k){const size_t was=b.all.size();b.put(Oval,{x+d.of(-.6,.6),y(x)-.3-d.of(0,.35),(i%2?1:-1)*(W+.62)},{d.of(.05,.16),d.of(.04,.1),.05},Leaf,d.of(0,3));if(civ::nature::on())b.all.resize(was);}
        }
    }
    void timber(bool roofed){
        const double high=std::clamp(L*.105,cart?3.5:3.,5.2),z=W+.32;      // a loaded cart passes below the lamps
        const int n=std::max(4,2*int(std::lround(L/6.4)));
        const double step=L/n;
        abutment(0,3.5,.75,Granite);
        abutment(L,3.5,.75,Granite);
        for(int e:{-1,1}){
            for(double h:{-.42,high}){                              // chords from squared trunks, spliced with iron straps
                for(int i=0;i<n;i+=2){
                    const double x0=step*i-(i?0:.5),x1=std::min(L,step*(i+2))+(i+2>=n?.5:0);
                    const P p{x0,y(x0)+h,e*z},q{x1,y(x1)+h,e*z};
                    Solid& s=b.put(Box,(p+q)*.5,{(q-p).size()/2-.01,h<0?.19:.16,.15},Timber);
                    s.u=(q-p).unit();
                    s.w={0,0,1};
                    s.v=s.w.cross(s.u);
                    if(i)b.box(x0-.3,x0+.3,y(x0)+h-.21,y(x0)+h+.21,e*z-.165,e*z+.165,Rust);
                }
            }
            for(int i=0;i<=n;++i){
                const double x=step*i;
                b.box(x-.12,x+.12,y(x)-.42,y(x)+high,e*z-.12,e*z+.12,Timber);
                if(i<n){                                            // braces lean towards the ends, as pressure asks for
                    const bool left=i<n/2;
                    const double x1=step*(i+1);
                    const P p{left?x:x1,y(left?x:x1)-.25,e*(z+.0)},q{left?x1:x,y(left?x1:x)+high-.15,e*z};
                    Solid& s=b.put(Box,(p+q)*.5,{(q-p).size()/2,.11,.10},Timber);
                    s.u=(q-p).unit();
                    s.w={0,0,1};
                    s.v=s.w.cross(s.u);
                    b.rod({left?x1:x,y(left?x1:x)-.4,e*(z+.05)},{left?x1:x,y(left?x1:x)+high,e*(z+.05)},.022,Rust);
                }
            }
            rail(e*(W+.12),0,L,1.6,Timber,Timber);
        }
        for(int i=0;i<=n*2;++i){
            const double x=std::min(L-.1,std::max(.1,step*i/2));
            b.box(x-.11,x+.11,y(x)-.42,y(x)-.10,-z-.25,z+.25,Timber);
        }
        street(0,L,W+.1,true);
        if(roofed){                                                 // shingled roof on rafters, open at the eaves; lanterns under the ridge
            const double eave=high+.12,ridge=eave+(W+1.1)*.62;
            for(int i=0;i<=n;++i){
                const double x=step*i;
                for(int e:{-1,1})b.rod({x,y(x)+eave-.1,e*(z+.75)},{x,y(x)+ridge-.08,0},.075,Timber);
                b.box(x-.1,x+.1,y(x)+high-.1,y(x)+high+.14,-z,z,Timber);
            }
            const int rows=std::max(4,int((W+1.2)/.42)),cols=std::max(2,int(L/2.2));
            for(int e:{-1,1})for(int j=0;j<rows;++j)for(int i=0;i<cols;++i){
                const double x0=-.4+(L+.8)*i/cols,x1=-.4+(L+.8)*(i+1)/cols,t0=double(j)/rows,t1=double(j+1)/rows+.03,xm=(x0+x1)/2;
                const P p{xm,y(xm)+eave+(ridge-eave)*t0,e*(z+.8)*(1-t0)},q{xm,y(xm)+eave+(ridge-eave)*t1,e*(z+.8)*(1-t1)};
                Solid& s=b.put(Box,(p+q)*.5+P{0,.03+.012*(i%2),0},{(x1-x0)/2-.008,.022,(q-p).size()/2},d.odds(.3)?Bark:Timber);
                s.w=(q-p).unit();
                s.u=P{x1-x0,y(x1)-y(x0),0}.unit();
                s.v=s.w.cross(s.u);
                if(s.v.y<0)s.v=s.v*-1.;
            }
            for(double x=3;x<L-1;x+=6.5){
                Houses2::hood(b,{x,y(x)+high-.55,0},.13,Copper);
                b.rod({x,y(x)+high-.4,0},{x,y(x)+high,0},.015,Dark);
            }
        }else for(double x=step;x<L-1;x+=step*4){
            b.box(x-.1,x+.1,y(x)+high,y(x)+high+.24,-z-.2,z+.2,Timber);
            Houses2::hood(b,{x,y(x)+high-.35,(int(x)%2?.7:-.7)*W},.13,Copper);
            b.rod({x,y(x)+high-.2,(int(x)%2?.7:-.7)*W},{x,y(x)+high,(int(x)%2?.7:-.7)*W},.015,Dark);
        }
    }
    void iron(){
        const double high=std::clamp(L*.17,3.4,14.),z=W+.42;
        const int n=std::max(8,2*int(std::lround(L/5.)));
        const auto bow=[&](double t){return 4*t*(1-t)*high;};
        abutment(0,3.5,.85,Granite);
        abutment(L,3.5,.85,Granite);
        for(int e:{-1,1}){
            for(int i=0;i<n;++i){                                   // riveted box, its plates a little apart
                const double t0=double(i)/n,t1=double(i+1)/n;
                const P p{L*t0,y(L*t0)+bow(t0),e*z},q{L*t1,y(L*t1)+bow(t1),e*z},along=(q-p).unit(),over{-along.y,along.x,0};
                Solid& s=b.put(Box,(p+q)*.5,{(q-p).size()/2+.03,.24+L/420,.14},Rust);
                s.u=along;s.v=over;s.w={0,0,1};
                for(int g:{-1,1}){
                    Solid& f=b.put(Box,(p+q)*.5+over*(g*(.25+L/420)),{(q-p).size()/2+.01,.02,.23},Dark);
                    f.u=along;f.v=over;f.w={0,0,1};
                }
                for(int k=0;k<4;++k)b.put(Oval,p+(q-p)*((k+.5)/4)+P{0,.12,e*.145},{.028,.028,.014},Dark);
                if(i){
                    b.rod({p.x,y(p.x)-.35,e*z},p,.028,Dark);
                    b.box(p.x-.12,p.x+.12,y(p.x)-.5,y(p.x)-.3,e*z-.12,e*z+.12,Rust);
                }
            }
            const int ties=crown>0?n:1;
            for(int i=0;i<ties;++i){
                const double x0=i?L*i/ties:-.3,x1=i+1<ties?L*(i+1)/ties:L+.3;
                const P p{x0,y(x0)-.38,e*z},q{x1,y(x1)-.38,e*z};
                Solid& s=b.put(Box,(p+q)*.5,{(q-p).size()/2+(ties>1?.004:0),.26,.10},Rust);
                s.u=(q-p).unit();s.w={0,0,1};s.v=s.w.cross(s.u);
            }
            for(double x:{.0,L})b.box(x-.55,x+.55,y(x)-1.,y(x)-.62,e*z-.4,e*z+.4,Pale);
            rail(e*(W+.12),0,L,1.5,Dark,Bronze);
        }
        for(int i=0;i<=n;++i){
            const double x=L*i/n;
            b.box(x-.07,x+.07,y(x)-.55,y(x)-.12,-z,z,Rust);
            const double t=double(i)/n;
            if(bow(t)>4.6&&i%2==0){                                 // the two bows hold each other where there is headroom
                b.box(x-.08,x+.08,y(x)+bow(t)-.12,y(x)+bow(t)+.12,-z,z,Rust);
                const double u=double(i+2)/n;
                if(i+2<=n&&bow(u)>4.6)for(int e:{-1,1})b.rod({x,y(x)+bow(t),-e*z},{L*u,y(L*u)+bow(u),e*z},.035,Dark);
                if(i%4==0){
                    Houses2::hood(b,{x,y(x)+std::min(bow(t)-.4,4.6),0},.14,Copper);
                    b.rod({x,y(x)+std::min(bow(t)-.4,4.6)+.14,0},{x,y(x)+bow(t),0},.015,Dark);
                }
            }
        }
        const bool wood=d.odds(.6);
        if(floorByKind())ironFloor(W+.1);
        else street(0,L,W+.1,wood);
    }
    void rope(){
        const double sagUp=std::clamp(L*.09,2.2,8.),z=W+.12,gate=sagUp+1.6,hang=std::min(1.4,L*.018);
        const auto y_=[&](double x){const double t=x/L;return y(x)-hang*4*t*(1-t);};
        for(double x0:{0.,L}){                                      // stone gates that carry the cables; stays run down behind them
            const double s=x0<L/2?-1:1,x=x0+s*.75;
            abutment(x0,3.5,.95,Quarry);
            for(int e:{-1,1}){
                const double yy=y(x0);
                for(int k=0;k<5;++k){
                    const double h0=yy-.2+(gate+.5)*k/5,h1=yy-.2+(gate+.5)*(k+1)/5,r=.62-.045*k;
                    b.loft(h0+.012,h1-.012,{x,e*(z+.5),r,r*.72,.05},{x,e*(z+.5),r-.03,r*.72-.03,.05},k==3?Granite:Quarry);
                }
                b.box(x-.55,x+.55,yy+gate+.3,yy+gate+.5,e*(z+.5)-.5,e*(z+.5)+.5,Pale);
                b.rod({x,yy+gate+.1,e*(z+.5)},{x0+s*1.55,yy-.6,e*(z+.6)},.05,Dark);
                Houses2::hood(b,{x-s*.75,yy+2.9,e*(z+.15)},.13,Copper);
                b.rod({x-s*.75,yy+3.04,e*(z+.15)},{x-s*.3,yy+3.3,e*(z+.4)},.02,Dark);
            }
            b.arch(x,0,y(x0)+gate-1.4,y(x0)+gate+.1,z+.2,.4,z-.12,1.,Kit::Rise,Quarry,M_PI/2);
        }
        const int n=std::max(8,int(std::lround(L/1.5)));
        for(int e:{-1,1})for(int i=0;i<n;++i){
            const double t0=double(i)/n,t1=double(i+1)/n,x0=L*t0,x1=L*t1;
            const auto top=[&](double t){const double u=2*t-1;return y(L*t)+1.15-hang+(gate-1.05+hang)*u*u;};
            const auto side=[&](double t){const double u=2*t-1;return e*(z+.05+.45*u*u);};
            b.rod({x0,top(t0),side(t0)},{x1,top(t1),side(t1)},.045,Dark);
            b.rod({x0,y_(x0)-.14,e*(z-.1)},{x1,y_(x1)-.14,e*(z-.1)},.04,Dark);
            if(i){
                b.rod({x0,top(t0),side(t0)},{x0,y_(x0)-.14,e*(z-.05)},.014,Bone);
                b.rod({x0,y_(x0)+1.02,e*z},{x1,y_(x1)+1.02,e*z},.02,Bone);
                b.rod({x0,y_(x0)+.5,e*z},{x1,y_(x1)+.5,e*z},.012,Bone);
            }
        }
        for(double x=0;x<L-.1;x+=.24){                              // planks, some new, now and then a narrow gap
            const double yy=y_(x+.12);
            const double broken=slope()<.12&&d.odds(.015)?.1:0;          // half a plank is gone: a gap of 12 cm, no foot falls through
            b.box(x+.012,x+.222-broken,yy-.09,yy-.04+d.of(-.008,.008),-W-.1+d.of(-.05,.05),W+.1+d.of(-.05,.05),plank());
        }
        for(int i=0;i<int(L/3);++i){                                // strips of cloth people have tied to the rope
            const double x=d.of(.12,.88)*L,e=d.odds(.5)?1:-1,h=d.of(.25,.5);
            b.box(x-.04,x+.04,y_(x)+1.0-h,y_(x)+1.0,e*z-.006,e*z+.006,d.odds(.4)?Saffron:d.odds(.5)?Cloth:Indigo);
        }
    }
    // The height a level street leaves over at the low bank, from x0 (street of the bridge, height high) to x1 (street on the bank, height low). ground: height of the land there.
    void stair(double x0,double x1,double high,double low,double ground,std::vector<P>& walk,bool open){
        const double H=high-low,Z=std::max(W+.62,2.3),base=std::min(ground,low)-2;
        const int m=d.odds(.5)?Lime:Quarry,cap=m==Lime?Pale:Granite;
        const auto courses=[&](double a,double e,double y0,double y1,double z0,double z1){      // set stones, every course a little out of line
            const int n=std::max(1,int(std::lround((y1-y0)/.6)));
            for(int i=0;i<n;++i){
                const double o=d.of(0,.03);
                b.box(a-o,e+o,y0+(y1-y0)*i/n+.006,y0+(y1-y0)*(i+1)/n-.006,z0-o,z1+o,i%5==3?Granite:m);
            }
        };
        if(H<=3.6){                                                 // one flight on solid masonry, walls beside it that step down with it
            const int n=std::max(1,int(std::ceil(H/.17)));
            const double go=(x1-x0-.6)/n;
            walk.push_back({x0+.12,high,0});
            if(!open)courses(x0,x1,base,low-.02,-Z,Z);
            else for(int s:{-1,1})b.rod({x0,high-.75,s*(W-.3)},{x1,low-.55,s*(W-.3)},.2,Granite);      // two sloping beams of stone, nothing below
            for(int i=0;i<n;++i){
                const double x=x0+.3+go*i,top=high-H*(i+1)/n;
                b.box(i?x:x0,i+1==n?x1:x+go,open?top-.55:low-.3,top,-W-.02,W+.02,d.odds(.1)?Granite:Pave);
                walk.push_back({x+go*.5,top,0});
            }
            b.box(x0-.02,x0+.30,open?high-.6:low-.3,high,-W-.02,W+.02,Pave);
            const double zm=(W+.02+Z)/2,hz=(Z-W-.02)/2;               // walls beside the flight, one sloping cap between two posts
            for(int s:{-1,1}){
                sloping({x0+.2,high,s*zm},{x1-.2,low,s*zm},open?-.65:-.35,hz,m,cap);
                newel(x0+.26,high-.05,s*zm,hz,m,cap);
                newel(x1-.26,low,s*zm,hz,m,cap);
                const int k=std::max(1,int(std::ceil((x1-x0)/1.2)));
                if(!open)for(int i=0;i<k;++i){                      // masonry below them
                    const double a=x0+(x1-x0)*i/k,e=x0+(x1-x0)*(i+1)/k,top=high-H*(i+1)/k;
                    if(top>low+.05)b.box(a-.01,e+.01,low-.02,top,s*zm-hz+.03,s*zm+hz-.03,m);
                    if(top>low+.05)b.box(a+.005,e-.005,low-.02,top+.05,s*zm-hz,s*zm+hz,d.odds(.08)?Cast:m);
                }
            }
            const P l{x1-.3,low+3.1,Z-.2};
            b.rod({l.x,low,Z-.15},{l.x,low+3.4,Z-.15},.045,Dark);
            b.rod({l.x,low+3.35,Z-.15},{l.x,low+3.35,Z-.75},.022,Dark);
            Houses2::hood(b,{l.x,low+3.1,Z-.75},.13,Copper);
            walk.push_back({x1-.1,low,0});
            return;
        }
        // An open tower of stone: two lanes side by side round a wall, an odd number of flights, arches to all sides, a lamp on every landing, a copper roof one sees from the river.
        int n=std::max(3,int(std::ceil(H/2.75)));
        if(n%2==0)++n;
        const double each=H/n,landing=1.5,run=x1-x0-2*landing,p=.68,top=high+3.3;
        if(!open)courses(x0,x1,base,low-.02,-Z,Z);
        else{                                                       // the lane goes through between four piers
            b.box(x0,x1,low-.5,low-.02,-Z,Z,m);
            for(double x:{x0+p/2,x1-p/2})for(int s:{-1,1})courses(x-p/2,x+p/2,base,low-.5,std::min(s*(Z-p),s*Z),std::max(s*(Z-p),s*Z));
            const double r=(x1-x0)/2-p;
            for(int s:{-1,1})b.arch((x0+x1)/2,s*(Z-.3),low-.5-.9,low-.48,r+.02,.28,r-.02,.8,Kit::Rise,m);
        }
        b.box(x0,x1,low-.02,low,-Z,Z,Pave);
        for(double x:{x0+p/2,x1-p/2})for(int s:{-1,1}){
            courses(x-p/2,x+p/2,low,top-.4,std::min(s*(Z-p),s*Z),std::max(s*(Z-p),s*Z));
            b.box(x-p/2-.1,x+p/2+.1,top-.4,top-.12,std::min(s*(Z-p-.1),s*(Z+.1)),std::max(s*(Z-p-.1),s*(Z+.1)),cap);
        }
        courses(x0+landing,x1-landing,low,high-.02,-.17,.17);         // the wall between the lanes
        const int steps=std::max(3,int(std::lround(each/.172)));
        for(int k=0;k<n;++k){
            const bool in=k%2==0;                                   // even flights climb away from the bank
            const double y0=low+each*k,z0=in?.17:-Z+.12,z1=in?Z-.12:-.17,zc=(z0+z1)/2;
            walk.push_back({in?x1-landing/2:x0+landing/2,y0,zc});
            for(int i=0;i<steps;++i){
                const double g=run/steps,x=in?x1-landing-g*(i+1):x0+landing+g*i,t=y0+each*(i+1)/steps;
                b.box(x-.01,x+g+.01,t-.30,t,z0,z1,i%7==6?Granite:Pave);
                if(i%3==1)walk.push_back({x+g/2,t,zc});
            }
            const double y1=y0+each,a=in?x0:x1-landing,e=in?x0+landing:x1;      // the landing at its end
            b.box(a,e,y1-.28,y1,-Z+.05,Z-.05,Pave);
            for(double z:{-Z+.3,Z-.3})b.box(a+.05,e-.05,y1-.5,y1-.28,z-.12,z+.12,m);
            walk.push_back({(a+e)/2,y1,zc});
            const double zo=in?Z-.1:-Z+.1;                          // handrail on the open side
            const P r0{in?x1-landing:x0+landing,y0+1.,zo},r1{in?x0+landing:x1-landing,y1+1.,zo};
            b.rod(r0,r1,.03,Bronze);
            for(int i=0;i<=4;++i){
                const P q=r0+(r1-r0)*(i/4.);
                b.rod(q-P{0,1.05,0},q,.02,Dark);
            }
            if(k+1<n){                                              // the landing's outer edge
                const double x=in?x0+.1:x1-.1;
                for(double h:{.5,1.05})b.rod({x,y1+h,-Z+p},{x,y1+h,Z-p},.026,Bronze);
            }
            const P l{(a+e)/2,y1+std::min(2.35,2*each-.35),0};
            Houses2::hood(b,l,.12,Copper);
            b.rod(l+P{0,.12,0},{l.x,l.y+.2,0},.02,Dark);
        }
        for(double h:{.5,1.05})b.rod({x0+landing-.05,high+h,-Z+.1},{x0+landing-.05,high+h,-.17},.026,Bronze);      // the top landing ends in the air above the other lane
        for(double z:{-Z+.1,-.17})b.rod({x0+landing-.05,high,z},{x0+landing-.05,high+1.05,z},.026,Dark);
        for(int k=0;2*k+2<=n+1;++k){                                // arches along both sides, one for every two flights; the pillars go through
            const double y0=low+2*each*k,y1=std::min(top-.4,y0+2*each),r=(x1-x0)/2-p,up=std::min(r*.55,(y1-y0)*.4);
            for(int s:{-1,1})b.arch((x0+x1)/2,s*(Z-.2),y1-up-.35,y1,r+.02,.19,r-.02,up,Kit::Round,m);
        }
        for(double x:{x0+.22,x1-.22}){                               // both ends under the roof, and the gate to the bank
            b.arch(x,0,top-1.5,top-.4,Z-p+.02,.2,Z-p-.02,.75,Kit::Round,m,M_PI/2);
            if(x>x0+1)b.arch(x,0,low+2.35,std::min(low+2*each-.3,low+4.),Z-p+.02,.2,Z-p-.02,.9,Kit::Round,m,M_PI/2);
        }
        b.loft(top-.12,top+.1,{(x0+x1)/2,0,(x1-x0)/2+.35,Z+.35,.05},{(x0+x1)/2,0,(x1-x0)/2+.35,Z+.35,.05},Timber);
        b.loft(top+.1,top+1.9,{(x0+x1)/2,0,(x1-x0)/2+.4,Z+.4,.05},{(x0+x1)/2,0,(x1-x0)/2*.45,.15,.05},Copper);
        const P l{(x0+x1)/2,top-1.1,0};
        Houses2::hood(b,l,.17,Copper);
        b.rod(l+P{0,.17,0},{l.x,top,0},.025,Dark);
        walk.push_back({x0+.2,high,Z/2});
    }
    void shops(double below){
        const double depth=2.9,half=W+depth+.25;
        const bool arch=below>5&&L<52;
        const int m=d.odds(.5)?Quarry:Lime;
        if(arch){
            const double thick=.6+L/75,drop=std::min({L*.30,below-1-thick,13.});
            const double keep=W;
            W=W+depth;
            abutment(0,drop+3,.4,m);
            abutment(L,drop+3,.4,m);
            barrel(half-.6,drop,thick,m,Pale);
            W=keep;
        }else{                                                      // three deep beams, struts from the abutments
            abutment(0,5,depth+.4,m);
            abutment(L,5,depth+.4,m);
            for(double z:{-half+.8,0.,half-.8}){
                const int parts=crown>0?10:1;
                for(int i=0;i<parts;++i){
                    const double x0=i?L*i/parts:-.4,x1=i+1<parts?L*(i+1)/parts:L+.4;
                    const P p{x0,y(x0)-.75,z},q{x1,y(x1)-.75,z};
                    Solid& s=b.put(Box,(p+q)*.5,{(q-p).size()/2+(parts>1?.01:0),.45,.2},Rust);
                    s.u=(q-p).unit();s.w={0,0,1};s.v=s.w.cross(s.u);
                }
                for(double x0:{0.,L}){
                    const double e=x0<L/2?1:-1,x1=x0+e*L*.28;
                    b.rod({x0,y(x0)-4.2,z},{x1,y(x1)-1.1,z},.2,Rust);
                }
            }
        }
        street(0,L,W+.02,false);
        // floors of the shops: level pieces that follow the street in steps, consoles under them
        for(int e:{-1,1}){
            for(double x=.5;x<L-3.4;){
                double w=d.of(3.6,5.6);
                if(L-.5-x-w<3.4)w=L-.5-x;
                const double floor=std::max(y(x),y(x+w)),zc=e*(W+depth/2+(cart?.4:.15));      // doorsteps stay behind the wheel guards
                b.box(x+.02,x+w-.02,floor-.55,floor,e>0?W:-W-depth-.3,e>0?W+depth+.3:-W,Pave);
                b.box(x+.02,x+w-.02,std::min(y(x),y(x+w))-.6,floor-.5,e>0?W+.1:-W-depth-.1,e>0?W+depth+.1:-W-.1,m);
                for(double u:{.6,w-.6})b.tube({x+u,floor-.5,e*(half+.25)},{x+u,floor-1.5,e*(half-.1)},{x+u,floor-2.1,e*(half-.75)},.13,Timber);
                if(d.odds(.84)){                                    // a whole small house of the kit, its door to the street
                    Lot l;
                    const P here{x+w/2,floor,zc},side=along.cross(P{0,1,0});
                    const double spin=e>0?0:M_PI;                   // front is -z: towards the street on the +z side
                    l.plan=true;
                    l.at=from+along*here.x+side*here.z+P{0,here.y,0};
                    l.spin=spin+worksure::atan2(-along.z,along.x);
                    l.wide=w-.12;
                    l.deep=depth+.2;
                    l.low=l.at.y-.2;
                    l.high=3.3*(d.odds(.4)?2:1);
                    l.epoch=d.odds(.5)?1:2;
                    l.seed=unsigned(d.next()>>33)|1u;
                    for(double& g:l.ground)g=l.low;
                    for(const Copy& c:kit.at(l,here,spin))b.copies.push_back(c);
                }else{                                              // a gap where one looks over the water
                    b.rod({x,floor+1.05,e*(half+.0)},{x+w,floor+1.05,e*(half+.0)},.04,Bronze);
                    for(double u=0;u<=w+.01;u+=w/3)b.rod({x+u,floor,e*half},{x+u,floor+1.05,e*half},.03,Dark);
                    b.box(x+w*.2,x+w*.8,floor+.4,floor+.48,e*(half-.6)-.2,e*(half-.6)+.2,Timber);
                    for(double u:{.28,.72})b.box(x+w*u-.08,x+w*u+.08,floor,floor+.4,e*(half-.6)-.15,e*(half-.6)+.15,m);
                }
                x+=w;
            }
        }
        for(double x=4;x<L-2;x+=8){                                 // lamps on wires across the street
            b.rod({x,y(x)+3.6,-W-.2},{x,y(x)+3.6,W+.2},.012,Dark);
            Houses2::hood(b,{x,y(x)+3.3,0},.14,Copper);
            b.rod({x,y(x)+3.44,0},{x,y(x)+3.6,0},.012,Dark);
        }
    }
};
constexpr double Fall=.055;                                         // no street on a bridge falls more than this; stone with real steps is the exception
inline double stairLength(double H){return H<.12?0:H<=3.6?.29*std::ceil(H/.17)+.6:7.6;}
inline int choose(const SmallBridge& q,double L,double slope,Dice& d){
    const double g=d.of(0,1);
    const bool arch=q.below>L*.16+2&&L<=62;
    if(q.width>=4.5&&L>=22&&L<=70&&slope<.09&&g<.30)return SmallBridge::Shops;
    if(q.year<=200&&arch)return SmallBridge::Stone;
    if(q.width<=3)return L>=18&&slope<.3&&g<.6?SmallBridge::Rope:L<=45?SmallBridge::Timber:SmallBridge::Rope;
    if(q.year<=300)return arch&&g<.72?SmallBridge::Stone:L<=48?SmallBridge::Timber:SmallBridge::Iron;
    if(L>58)return slope<.12&&g<.6?SmallBridge::Iron:q.width<=4.2?SmallBridge::Rope:SmallBridge::Iron;
    return g<.45?SmallBridge::Iron:g<.72?(L<=48?SmallBridge::Timber:SmallBridge::Iron):q.width<=4.2&&slope<.3?SmallBridge::Rope:arch?SmallBridge::Stone:SmallBridge::Iron;
}
}
inline std::vector<Copy> smallBridge(HouseKit& kit,SmallBridge& q){
    std::vector<Copy> out;
    const P way=q.b-q.a;
    const double L=worksure::hypot(way.x,way.z),rise=way.y;
    q.fault.clear();
    if(!(L>=8&&L<=110))q.fault="length "+std::to_string(L)+" m: these forms are for 8 to 110 m";
    else if(!(q.width>=1.8&&q.width<=9.5))q.fault="width "+std::to_string(q.width)+" m: 1.8 to 9.5 m";
    else if(std::abs(rise)/L>.63)q.fault="too steep for steps: "+std::to_string(std::abs(rise)/L);
    else if(q.cart&&std::abs(rise)/L>smallbridge::Fall+1e-6)q.fault="too steep for carts: "+std::to_string(std::abs(rise)/L);
    else if(q.cart&&q.form==SmallBridge::Rope)q.fault="a rope bridge carries no carts";
    if(!q.fault.empty())return out;
    uint64_t k=q.seed*2654435761ull+1;
    for(double v:{q.a.x,q.a.y,q.a.z,q.b.x,q.b.y,q.b.z,q.width})k=(k^uint64_t(std::llround(v*100)+(1ll<<32)))*0x9e3779b97f4a7c15ull,k^=k>>29;
    Dice d(k|1);
    const bool any_=q.form==SmallBridge::Any;
    if(any_)q.form=smallbridge::choose(q,L,std::abs(rise)/L,d);
    if(q.cart&&q.form==SmallBridge::Rope)q.form=SmallBridge::Iron;
    q.crown=q.cart?std::min(1.2,L*(smallbridge::Fall-std::abs(rise)/L)/4):0;      // steepest at the ends: there it is Fall exactly, or less
    Build b;
    // Level street: it starts at the high bank and falls 5.5 % at most; what is left becomes a stair at the low bank, inside the length of the bridge.
    const bool stairs=q.form!=SmallBridge::Stone&&std::abs(rise)/L>.061,turned=stairs&&rise>0;
    double run=L,fall=rise,left=0;
    const double bay=q.form==SmallBridge::Rope?1.7:0;                // the stone gate of a rope bridge stands on its own pier between street and stair
    if(stairs)for(int i=0;i<12;++i){
        left=std::abs(rise)-smallbridge::Fall*run;
        run=L-smallbridge::stairLength(left)-(left>=.12?bay:0);
    }
    if(run<8){
        q.fault="too short for its stair: "+std::to_string(L)+" m long, "+std::to_string(std::abs(rise))+" m high";
        return out;
    }
    if(stairs)fall=-smallbridge::Fall*run,left=std::abs(rise)+fall;
    const P start=turned?q.b:q.a,to=P{way.x,0,way.z}.unit()*(turned?-1.:1.);
    const double foot0=turned?q.footB:q.footA,foot1=turned?q.footA:q.footB;
    const bool up=stairs&&q.stairHigh&&left>0;
    const P off=up?P{L-run,-left,0}:P{0,0,0};                          // then the street begins behind the stair and lower
    smallbridge::Maker m{kit,b,d,q.zero+start+to*off.x+P{0,off.y,0},to,run,fall,q.width/2,up?std::max(0.,foot0-left):foot0,up?foot1:foot1+left,up&&bay==0,stairs&&!up&&left>=.12&&bay==0,q.crown,q.slopedCap,q.cart};
    q.walk.clear();
    switch(q.form){
        case SmallBridge::Stone:m.stone(q.below,std::max(1,q.arches));break;
        case SmallBridge::Timber:m.timber(q.roof||(any_&&q.above>7&&d.odds(.4)));break;
        case SmallBridge::Iron:m.iron();break;
        case SmallBridge::Rope:m.rope();break;
        default:m.shops(up?q.below-left*.5:q.below+left*.5);
    }
    if(q.cart)m.guards(q.form==SmallBridge::Stone||q.form==SmallBridge::Shops?0:1);
    if(up){
        for(Solid& s:b.all)s.c=s.c+off;
        for(Copy& s:b.copies)s.at=s.at+off;
    }
    const double hang=q.form==SmallBridge::Rope?std::min(1.4,run*.018):0;
    for(double x=.1;x<run;x+=.75)q.walk.push_back(off+P{x,fall*x/run+(q.crown-hang)*4*(x/run)*(1-x/run),0});
    if(stairs){
        std::vector<P> down;
        if(left>=.12){
            const double w=q.width/2+.1;
            if(up){
                m.stair(0,L-run-bay,0,-left,-foot0,down,q.stairOpen);
                if(bay>0)b.box(L-run-bay,L-run,-left-.26,-left,-w,w,Pave),down.push_back({L-run-bay/2,-left,0});
            }else{
                if(bay>0)b.box(run,run+bay,fall-.26,fall,-w,w,Pave),down.push_back({run+bay/2,fall,0});
                m.stair(run+bay,L,fall,-std::abs(rise),-std::abs(rise)-foot1,down,q.stairOpen);
            }
        }
        q.walk.insert(q.walk.end(),down.begin(),down.end());
    }
    Copy c;
    c.part=kit.lib.f.add(b.take());
    c.at=start;
    c.u=to;
    c.v={0,1,0};
    c.w=c.u.cross(c.v);
    c.sx=c.sy=c.sz=1;
    c.seed=unsigned(k>>32)|1u;
    out.push_back(c);
    return out;
}
}
