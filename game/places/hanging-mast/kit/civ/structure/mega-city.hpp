#pragma once
// Great works without ground, by rule (A229). One maker, two sets of families; every number comes from family and seed, never from a place.
//   piece mega-hang-N   hanging city: towers under balloons, tied by lived-in bridges         (in a gas giant's air)
//   piece mega-stack-N  stacked city: ring streets above each other round a stem               (air)
//   piece mega-fleet-N  drifting fleet: town ships under long envelopes, in flight order        (air)
//   piece mega-axle-N   station of spinning wheels on one axle                                  (orbit)
//   piece mega-braid-N  ring of three lived-in strands wound round each other                   (orbit)
//   piece mega-lattice-N  station grown in a cubic frame                                        (orbit)
//   piece mega-beads-N  globes on a line kilometres long, held straight by the planet's pull    (orbit)
//   piece mega-slips-N  shipyard with several half-built giants round one hub                   (orbit)
// Same kit as sky-city.hpp and void-city.hpp: rooms behind every pane, real lamps, no painted light. Metres. y up in the air; in orbit y is the axis, or away from the planet.
// Berths: berth() notes where a ship can lie. PERI_MEGA_BERTHS=1 prints them: name, middle, way out, longest ship, in the piece's own frame.
#include "void-city.hpp"
#include <map>
namespace civ::sky {
struct Mega:Drift {
    using Drift::Drift;
    struct Berth {const char* what;P at,out;double ship;};std::vector<Berth> berths;
    void berth(const char* what,P at,P out,double ship){berths.push_back({what,at,out.unit(),ship});}
    static P flat(double a){return {std::sin(a),0,std::cos(a)};}
    void lampAt(P p,double r){b.put(Oval,p,{r,r,r},Lamp);}
    void turned(int part,P at,P x,P y,unsigned seed,int dress=0){const P v=y.unit(),u=(x-v*x.dot(v)).unit();Maker::set(part,at,u,v,u.cross(v),seed);b.copies.back().dress=dress;}      // x of the part along x, its y along y
    // A bar of a frame: four chords and slanted ties, so that it has the size it needs and no more.
    void truss(P a,P c,double wide_,double thick,int m){
        const P d=(c-a).unit(),s=d.cross(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).unit(),t=d.cross(s);const double L=(c-a).size();const int n=std::max(1,int(L/(wide_*1.6)));
        const auto at=[&](int k,double q){return a+d*q+s*((k&1?.5:-.5)*wide_)+t*((k&2?.5:-.5)*wide_);};for(int k=0;k<4;++k)b.rod(at(k,0),at(k,L),thick,m);
        static const int side[4][2]={{0,1},{1,3},{3,2},{2,0}};for(int i=0;i<n;++i)for(int k=0;k<4;++k){const int e=(i+k)&1;b.rod(at(side[k][e],L*i/n),at(side[k][1-e],L*(i+1)/n),thick*.55,m);}
        for(int i=0;i<=n;++i)for(int k=0;k<4;++k)b.rod(at(side[k][0],L*i/n),at(side[k][1],L*i/n),thick*.5,m);
    }
    // ---- one piece of street, 104.7 m along x, houses on both faces, roofs with gardens on top, keel and gear below. Stands in every stacked ring, town ship, wheel and strand.
    static constexpr double chord=16*6.545;std::vector<int> streets;
    int streetPiece(int v,bool orbit){
        const Aside aside(*this);const double h=chord/2;const int n=int(d.of(r.low,r.high+.99)),m=2+v%3;const double D=30+4*(v%3);
        for(int e:{-1,1}){const int f=front(n,false,true),g=front(m);const auto s0=unsigned(d.next());const auto s1=unsigned(d.next());
            b.place(f,{e>0?h:-h,0,e*D},e>0?pi:0,1,1,1,s0);b.place(g,{e>0?h:-h,-4.*m,e*(D+12)},e>0?pi:0,1,1,1,s1);      // upper houses stand back; the lower row carries their walk
            b.box(-h,h,-.5,0,e>0?D-13:-D-12.4,e>0?D+12.4:-D+13,Pave);b.place(rail,{-h,0,e*(D+12.2)},0);
            for(int i=0;i<4;++i){const double x=-h+chord*(i+.5)/4;b.rod({x,0,e*(D+10)},{x,4.4,e*(D+10)},.07,r.frame);b.put(Oval,{x,4.65,e*(D+10)},{.32,.32,.32},Lamp);}
            for(int i=0;i<3;++i){const double x0=-h+chord*(i+.12)/3,x1=-h+chord*(i+.80)/3,z=e*(D+7);b.box(x0,x1,0,.5,z-1.2,z+1.2,i%2?int(Timber):r.trim);b.bed(x0+.1,x1-.1,.47,z-1.1,z+1.1,.7,4.6,.5,.8);}}
        const double low=-4.*m,yard_=D-13;                                     // the lane between the two rows, 34 to 50 m wide
        b.box(-h,h,low,-.5,-D-9,D+9,r.wall);b.box(-h,h,-.5,0,-yard_,yard_,Pave);
        for(int i=0;i<2;++i){const double x0=-h+3+i*chord/2,x1=x0+chord/2-9;b.box(x0,x1,0,.55,-yard_*.45,yard_*.45,Slab);b.bed(x0+.2,x1-.2,.5,-yard_*.45+.2,yard_*.45-.2,.8,9,.6,.8,true);b.rod({x1+3,0,0},{x1+3,5,0},.08,r.frame);b.put(Oval,{x1+3,5.2,0},{.36,.36,.36},Lamp);}
        if(v%3==1){b.arch(0,0,4*n*.45,4*n*.45+7,yard_+1,4,yard_-3,5,Kit::Round,r.trim,pi/2);}                               // a bridge house across the lane
        // below: a closed hull with ribs, the plant hung under it
        b.loft(low-22,low,{0,0,h,D*.45,0},{0,0,h,D+9,0},r.wall);for(int i=0;i<8;++i){const double x=-h+chord*(i+.5)/8;for(int e:{-1,1}){Solid& s=b.put(Box,{x,low-11,e*(D*.725+4.8)},{.7,14.2,.8},r.trim);const P v_=P{0,22,e*(D*.55+9)}.unit();s.v=v_;s.u={1,0,0};s.w=s.u.cross(s.v);}}
        for(int e:{-1,1}){const auto rr=d.of(.8,1.6);b.rod({-h,low-25,e*8.},{h,low-25,e*8.},rr,e>0?int(Copper):int(Plate));for(int i=0;i<4;++i)b.rod({-h+chord*(i+.5)/4,low-22,e*8.},{-h+chord*(i+.5)/4,low-25,e*8.},.4,r.frame);}
        for(int i=0;i<3;++i)if(d.odds(.6)){const double x=d.of(-h+8,h-8);const double q=d.of(3,6);const double l=d.of(6,16);const int k=d.odds(.5)?int(Copper):d.odds(.5)?int(Rust):int(Plate);b.put(Oval,{x,low-22-q,0},{l*.7,q,q},k);}
        if(orbit){                                                              // no air outside: a glass vault from walk to walk keeps it in. Its ribs are here, its panes are strips of glass between them
            const double R=D+14,top=std::max(4.*n+16,R*.8);const int parts=18,ribs=6;for(int i=0;i<=ribs;++i){const double x=-h+chord*i/ribs;P last;for(int k=0;k<=parts;++k){const double a=pi*k/parts;const P q{x,top*std::sin(a),R*std::cos(a)};if(k)b.rod(last,q,i%3?.35:.8,r.trim);last=q;}}
            for(int k=1;k<parts;++k){const double a=pi*k/parts;b.rod({-h,top*std::sin(a),R*std::cos(a)},{h,top*std::sin(a),R*std::cos(a)},.22,r.frame);}}
        return add();
    }
    void makeStreets(int n,bool orbit){for(int v=0;v<n;++v)streets.push_back(streetPiece(v,orbit));}
    // A closed ring street of radius R at height y. up=+1: roofs up. Pieces are stretched a little along the street so that they meet.
    void ringStreet(double R,double y,double gap=0){
        const int n=std::max(6,int(std::lround(2*pi*R/chord)));const double s=2*(R+30)*std::tan(pi/n)/chord;int last=-1;for(int i=0;i<n;++i){int v;do v=int(d.of(0,double(streets.size())-.01));while(v==last&&streets.size()>1);last=v;const double q=2*pi*(i+.5)/n;const auto seed=unsigned(d.next());if(gap>0&&std::fmod(q,2*pi/3)<gap)continue;b.place(streets[size_t(v)],polar(q,R,0)+P{0,y,0},q,s,1,1,seed);b.copies.back().dress=100+int(seed%20);}
    }
    // Round storeys by purpose: 0 homes, owner by owner; 1 workshops, glass all over; 2 shops behind the walk; 3 machines, no windows. Each stored once per girth, purpose and variant.
    std::map<int,int> storeys_;
    int storey(double Q,int use,int v){
        int& at=storeys_[int(Q)*100+use*10+v+100000*(district_+1)];if(at)return at;const Aside aside(*this);const int n=std::max(8,int(std::lround(2*pi*Q/wide)));const double s=2*pi*Q/n/wide;int left=0,kind=0,dress=100;static const int home[5]={0,1,2,3,5};
        for(int i=0;i<n;++i){const double q=2*pi*i/n;if(left--<=0){left=1+int(d.of(0,3.99));kind=home[int(d.of(0,4.99))];dress=dressOf(int(d.of(0,19.99)));}const auto seed=unsigned(d.next());const auto trade=int(d.of(0,double(shop.size())-.01));
            if(use==3){const P u=flat(q+pi/n);slab(u*(Q-.4)+P{0,2,0},{1.1,1.5,.5},{u.z,0,-u.x},{0,1,0},i%5?int(Dark):r.trim);continue;}
            b.place(use==1?outdoors[4]:use==2?shop[size_t(trade)]:outdoors[size_t(kind)],polar(q+pi/n,Q*std::cos(pi/n),0)+P{std::cos(q+pi/n),0,-std::sin(q+pi/n)}*(s*wide/2),q+pi/n+pi,s,1,1,seed);if(use!=1)b.copies.back().dress=dress;}
        b.drum(0,0,0,4,use==3?Q-.7:Q-3.6,use==3?Q-.7:Q-3.6,use==3?(v%2?int(Copper):int(Plate)):r.wall);return at=add();
    }
    int planter_=0,halls_[7]={0,0,0,0,0,0,0};
    // A glass case round a bed, from y up: frame, panes, a ridge. Outside is no air to grow in.
    void glassCase(double x0,double x1,double y,double z0,double z1,double h){
        const int n=std::max(2,int((x1-x0)/1.5));const double zm=(z0+z1)/2,top=y+h*.78;for(double z:{z0,z1}){b.box(x0,x1,y,top,z-.012,z+.012,Pane);for(int i=0;i<=n;++i){const double x=x0+(x1-x0)*i/n;b.rod({x,y,z},{x,top,z},.03,r.frame);b.rod({x,top,z},{x,y+h,zm},.03,r.frame);}b.rod({x0,top,z},{x1,top,z},.04,r.frame);
            const P up=P{0,y+h-top,zm-z}.unit();slab({(x0+x1)/2,(top+y+h)/2,(z+zm)/2},{(x1-x0)/2,std::hypot(y+h-top,zm-z)/2,.012},{1,0,0},up,Pane);}
        for(double x:{x0,x1})b.box(x-.012,x+.012,y,top,z0,z1,Pane);b.rod({x0,y+h,zm},{x1,y+h,zm},.045,r.frame);
    }
    int planter(){if(planter_)return planter_;const Aside aside(*this);b.box(-3,3,0,.62,-.7,.7,r.trim);b.bed(-2.85,2.85,.58,-.55,.55,.6,1.5,.6,.8,true);glassCase(-2.95,2.95,.62,-.65,.65,2.);return planter_=add();}      // 6 m of earth in a stone trough
    // One opening of a hall two storeys high: two posts, a glass wall 6 m behind them, a planted edge, lamps under the ceiling. x along the front, z out, front at 0.
    int hallBay(){
        int& hall_=halls_[district_+1];if(hall_)return hall_;const Aside aside(*this);const double h=wide;for(int e:{-1,1})b.box(e*h-.45,e*h+.45,0,8,-1.1,-.2,r.trim);b.arch(0,-.7,4.6,8,h,.5,h-.5,2.8,Kit::Round,r.wall);b.box(-h,h,.3,7.4,-6.6,-6.4,Pane);for(int i=-2;i<=2;++i)b.box(i*h/2-.06,i*h/2+.06,.3,7.4,-6.4,-6.25,r.frame);b.box(-h,h,3.7,3.85,-6.4,-6.2,r.frame);
        b.box(-h+.4,h-.4,.3,7.4,-1.26,-1.235,Pane);for(int i=-2;i<=2;++i)b.box(i*h/2.4-.05,i*h/2.4+.05,.3,7.4,-1.32,-1.18,r.frame);b.box(-h+.4,h-.4,3.4,3.5,-1.32,-1.18,r.frame);b.box(-h+1,h-1,0,.6,-3.,-1.5,int(Timber));b.bed(-h+1.1,h-1.1,.56,-2.9,-1.6,.55,4,.6,.8,true);for(int e:{-1,1}){b.rod({e*h/2,7.9,-3.6},{e*h/2,6.2,-3.6},.03,Dark);b.put(Oval,{e*h/2,6.,-3.6},{.34,.40,.34},Lamp);}return hall_=add();
    }
    // The walk round a tower: people, stalls, planted troughs, awnings between them.
    void walk(P at,double R,double y){
        const int n=int(2*pi*R/9);const double t=d.of(0,1);for(int i=0;i<n;++i){const double q=2*pi*(i+t)/n;const P u=flat(q);const auto a=d.of(0,1);const auto s=unsigned(d.next());if(a<.24)b.place(planter(),at+u*(R+1.6)+P{0,y,0},q,1,1,1,s);else if(a<.32)b.place(stall[s%3],at+u*(R+.4)+P{0,y,0},q+pi,1,1,1,s);
            if(a>.5){const auto f=d.of(0,2*pi);const P p=at+u*(R+d.of(-1.8,.4))+P{0,y,0};person(p,f,a>.86?2:a>.7?1:0);if(a>.86)person(p+flat(f)*.95,f+pi,3);}}
    }
    // A tower round the y axis from y0 down (dir -1) or up: groups of storeys, each with its own purpose, girth, walk and planted edges.
    int quarter_=0;                                                             // what the next tower is built of (Maker::In)
    void tower(P at,double R,int storeys,int dir){
        const In in(*this,quarter_);
        double y=0;for(int j=0;j<storeys;){const int k=std::min(storeys-j,4+int(d.of(0,8.99)));const double Q=std::max(14.,R*(.72+.07*int(d.of(0,5.99)))*(1-.35*j/storeys));const int dress=dressOf(int(d.of(0,19.99)));const auto t=d.of(0,6);const auto s=unsigned(d.next());
            const double lo=dir>0?y:y-4.*k;const auto a_=d.of(0,1);const int use=a_<.44?0:a_<.60?1:a_<.72?2:a_<.80?3:a_<.90?4:5;      // homes, homes in planted steps, works, machines, a hall, homes over a hall
            const auto room=[&](double Z,int what,int g){b.place(storey(Z,what,int((s+unsigned(g))%4)),at+P{0,lo+4*g,0},t,1,1,1,s+unsigned(g));if(what==1||what==3)b.copies.back().dress=dress;};
            const auto hall=[&](int g){const int m=std::max(6,int(std::lround(pi*Q/wide)));const double z=2*pi*Q/m/(2*wide);b.ring(at.x,at.z,at.y+lo+4*g,at.y+lo+4*g+.3,Q,Q,8,r.trim);b.drum(at.x,at.z,at.y+lo+4*g,at.y+lo+4*g+8,Q-7.4,Q-7.4,r.wall);b.ring(at.x,at.z,at.y+lo+4*g+7.8,at.y+lo+4*g+8,Q,Q,8,r.wall);for(int i=0;i<m;++i){const double q=2*pi*(i+.5)/m+t;b.place(hallBay(),at+flat(q)*(Q*std::cos(pi/m))+P{0,lo+4*g+.3,0},q,z,1,1,s+unsigned(i));if((s+unsigned(i)*7u)%3==0)person(at+flat(q+.02)*(Q-4.6)+P{0,lo+4*g+.32,0},q+(i%2?0.:1.6),i%4);}};
            for(int g=0;g<k;++g){if(g==k-1&&j>0&&use!=4){room(Q,2,g);continue;}
                if(use==1){const double Z=std::max(14.,Q-2.4*g*std::min(1.,9./k));room(std::floor(Z),0,g);const double W=std::floor(Z),out=W+2.6;if(g){b.ring(at.x,at.z,at.y+lo+4*g-.3,at.y+lo+4*g+.1,out,out,3,r.trim);b.ring(at.x,at.z,at.y+lo+4*g+1.05,at.y+lo+4*g+1.13,out-.1,out-.1,.08,r.frame);const int m=int(2*pi*out/11);for(int i=0;i<m;++i){const double q=2*pi*(i+.5*(g%2))/m+t;if((s+unsigned(i*13+g*5))%4)b.place(planter(),at+flat(q)*(out-.9)+P{0,lo+4*g+.1,0},q,1,1,1,s+unsigned(i));}}}
                else if((use==4||use==5)&&g+1<k&&(use==4?g%3==0:g==k/2)){hall(g);++g;if(g==k-1&&j>0&&use!=4)room(Q,2,g);}
                else room(Q,use==2?1:use==3?(g%4==3?1:3):use==4?1:0,g);}
            if(j>0)walk(at,Q+3.4,lo+4.*k-4+0.);
            const double top=lo+4.*k;b.ring(at.x,at.z,at.y+top-.4,at.y+top+.4,Q+7,Q+7,8,d.odds(.3)?int(Copper):r.trim);b.ring(at.x,at.z,at.y+top+1.4,at.y+top+1.5,Q+6.8,Q+6.8,.1,r.frame);
            if(j>0){b.ring(at.x,at.z,at.y+top-4.5,at.y+top-4.0,Q+7,Q+7,8,r.trim);b.ring(at.x,at.z,at.y+top-2.95,at.y+top-2.87,Q+6.8,Q+6.8,.08,r.frame);for(int i=0;i<18;++i)lampAt(at+flat(2*pi*(i+.5)/18+t)*(Q+3.6)+P{0,top-.75,0},.24);}
            for(int i=0;i<12;++i){const P u=flat(2*pi*i/12+t);b.rod(at+u*(Q+6.6)+P{0,top+.4,0},at+u*(Q+6.6)+P{0,top+4.2,0},.07,r.frame);b.put(Oval,at+u*(Q+6.6)+P{0,top+4.5,0},{.32,.32,.32},Lamp);}
            y+=dir*(4.*k+.8);j+=k;}
    }
    // An open landing ring: ships lie outside it, nose in. n berths for ships of `ship` metres.
    int landing_(double R,int n,double ship){
        const Aside aside(*this);b.ring(0,0,0,6,R,R,22,r.trim);b.ring(0,0,-8,0,R-5,R-5,10,r.wall);b.ring(0,0,6,7.1,R-.2,R-.2,.2,r.frame);b.drum(0,0,-16,22,24,24,r.wall);
        for(int j=0;j<2*n;++j){const P u=flat(2*pi*j/(2*n));b.tube(u*20+P{0,-44,0},u*(R*.55)+P{0,-26,0},u*(R-12)+P{0,-4,0},2.4,r.wall);b.rod(u*20+P{0,3,0},u*(R-18)+P{0,3,0},2,r.trim);b.put(Oval,u*(R-3)+P{0,9.5,0},{.8,.8,.8},Lamp);}
        for(int j=0;j<n;++j){const P u=flat(2*pi*(j+.5)/n),s{u.z,0,-u.x};for(int e:{-1,1}){b.rod(u*(R-2)+s*(e*ship*.16)+P{0,2,0},u*(R+ship*.34)+s*(e*ship*.16)+P{0,2,0},1.3,r.trim);b.put(Oval,u*(R+ship*.34)+s*(e*ship*.16)+P{0,4,0},{.9,.9,.9},Lamp);}      // two arms that hold a ship's bow
            b.rod(u*(R+ship*.30)-s*(ship*.16)+P{0,2,0},u*(R+ship*.30)-s*(ship*.07)+P{0,2,0},1.,Copper);b.rod(u*(R+ship*.30)+s*(ship*.16)+P{0,2,0},u*(R+ship*.30)+s*(ship*.07)+P{0,2,0},1.,Copper);}
        return add();
    }
    void landing_at(int part,P at,double R,int n,double ship){b.place(part,at,0,1,1,1,unsigned(d.next()));for(int j=0;j<n;++j){const P u=flat(2*pi*(j+.5)/n);berth("landing",at+u*(R+ship*.55)+P{0,2,0},u,ship);}}
    // ================= in the air
    // Washing between two posts, along x.
    void washing(double x0,double x1,double y,double z){const int cl[5]={Cloth,Wool,Indigo,Saffron,Rose};b.rod({x0,y,z},{x1,y,z},.015,Dark);for(double x=x0+.4;x<x1-1.4;){const auto n=d.of(.6,1.7);const auto h=d.of(.8,1.7);const auto c=cl[int(d.of(0,4.99))];cloth(x,x+n,y-.02,z,h,c);x+=n+d.of(.1,.5);}}
    // What stands on a deck along x from x0 to x1, half width W: parapet and rail, lamps, planted troughs, stalls, washing, people.
    void deckLife(double x0,double x1,double W,bool beds,double every=9){
        for(int e:{-1,1}){b.box(x0,x1,0,.42,e*(W-.35)-.22,e*(W-.35)+.22,r.trim);b.box(x0,x1,1.08,1.18,e*(W-.35)-.07,e*(W-.35)+.07,r.frame);const int n=std::max(1,int((x1-x0)/2.6));for(int i=0;i<=n;++i)b.box(x0+(x1-x0)*i/n-.045,x0+(x1-x0)*i/n+.045,.42,1.08,e*(W-.35)-.045,e*(W-.35)+.045,r.frame);b.box(x0,x1,.72,.77,e*(W-.35)-.02,e*(W-.35)+.02,r.frame);}
        const int n=std::max(1,int((x1-x0)/22));const double w=(x1-x0)/n;for(int i=0;i<n;++i){const double x=x0+w*(i+.5),e=i%2?1:-1;b.rod({x,0,e*(W-1.3)},{x,4.6,e*(W-1.3)},.08,r.frame);b.rod({x,4.6,e*(W-1.3)},{x,4.6,e*(W-2.6)},.05,r.frame);b.put(Oval,{x,4.3,e*(W-2.6)},{.30,.36,.30},Lamp);
            const auto a=d.of(0,1);if(beds&&a<.42){b.box(x-w*.34,x+w*.34,0,.55,-2,2,r.trim);b.bed(x-w*.34+.2,x+w*.34-.2,.52,-1.8,1.8,.7,3.,.6,.8);glassCase(x-w*.34+.08,x+w*.34-.08,.55,-1.92,1.92,4.2);for(int g:{-1,1})b.box(x-1.2,x+1.2,.40,.48,g*2.6-.25,g*2.6+.25,Timber);}
            else if(a<.72){for(int g=0;g<3;++g){const auto s=unsigned(d.next());const auto z=d.of(-1.,1.);const double p=x+(g-1)*w*.28;b.place(stall[s%3],{p,0,z-e*3.},e>0?0:pi,1,1,1,s);person({p+.4,0,z-e*3.+(e>0?1.3:-1.3)},e>0?pi:0,4);if(s%3)person({p-.5,0,z-e*3.-(e>0?1.6:-1.6)},e>0?0:pi,s%2?1:7);}}
            else if(a<.86){for(double q:{x-w*.38,x+w*.38})b.rod({q,0,-e*(W-3)},{q,2.7,-e*(W-3)},.06,r.frame);washing(x-w*.38,x+w*.38,2.6,-e*(W-3));}}
        for(double x=x0+d.of(1,every);x<x1-1;x+=d.of(.35,1.65)*every){const auto z=d.of(-W+1.6,W-1.6);const auto f=d.of(0,2*pi);const auto a=d.of(0,1);if(std::abs(z)<4.6)continue;if(a<.5)person({x,0,z},(a<.25?pi/2:-pi/2)+.3*(f/pi-1),0);else if(a<.72)person({x,0,z},f,1);else if(a<.94){person({x,0,z},f,2);person(P{x,0,z}+flat(f)*.95,f+pi,3);}else person({x,0,z},f,5);}
    }
    // A lived-in bridge along x, 0 to A, deck at 0. Most are open, with stalls, gardens and people; every third carries two rows of houses with a lane between, as old bridges do.
    int bridge(double A){
        const Aside aside(*this);const auto built=d.odds(.34);const int rows=built?std::max(0,int((A-60)/(16*wide))):0;const double W=rows?21:11;const int n=std::max(2,int(A/46));const double w=A/n;for(int i=0;i<n;++i)for(int e:{-1,1})b.arch(w*(i+.5),e*(W-3),-13,-1.2,w/2+.02,1.4,w/2-2.2,9.5,Kit::Round,r.wall);
        b.box(0,A,-1.2,0,-W,W,Pave);const double L=16*wide,from=(A-rows*L)/2;
        if(rows){for(int i=0;i<rows;++i)for(int e:{-1,1}){const auto k=1+int(d.of(0,2.99));const auto s0=unsigned(d.next());const auto s1=unsigned(d.next());const double x=from+L*i;b.place(front(k,true,true),{e>0?x:x+L,0,e*7.},e>0?0:pi,1,1,1,s0);b.place(front(std::max(1,k-1)),{e>0?x+L:x,0,e*(W+.6)},e>0?pi:0,1,1,1,s1);b.box(x,x+L,-1.8,0,e>0?W-1:-W-.9,e>0?W+.9:-W+1,r.trim);}
            for(int i=0;i<rows*4;++i){const double x=from+L*(i+.5)/4;const P a{x,5.2,-6.6},c{x,5.2,6.6};b.tube(a,{x,4.2,0},c,.02,Dark);lampAt({x,4.4,0},.26);const auto z=d.of(-4.5,4.5);const auto f=d.of(0,2*pi);person({x+3,0,z},f,2);person(P{x+3,0,z}+flat(f)*.95,f+pi,3);person({x-6,0,-z},pi/2,0);person({x+9,0,z*.5},-pi/2,0);}
            deckLife(0,from,W,true);deckLife(A-from,A,W,true);}
        else deckLife(0,A,W,true);
        for(double x=60;x+50<A;x+=d.of(74,118)){const int h=Maker::homes[size_t(d.of(0,double(Maker::homes.size())-.01))];const auto s=unsigned(d.next());b.place(h,{x+16,-14.4,0},0,1,1,1,s);}
        return add();
    }
    void bridgeTo(P a,P c){const P e{c.x-a.x,0,c.z-a.z};const double A=e.size();const int part=bridge(A);turned(part,a,c-a,{0,1,0},unsigned(d.next()),100+int(d.of(0,19.99)));}      // may climb gently
    std::vector<int> balloon;std::vector<std::pair<P,double>> sky_;
    void makeBalloons(){const double k=d.of(.85,1.1);r.bag*=k;r.tall/=k;for(int v=0;v<3;++v)balloon.push_back(envelope(v,false));}
    // One balloon that carries what hangs at `load` (radius R there). Returns nothing: the ropes are bodies here.
    void lift(P load,double R,double up,double s,int kind){
        const auto turn=d.of(0,6);const auto seed=unsigned(d.next());const P c=load+P{0,up+(r.tall+190)*s,0};b.place(balloon[size_t(kind%3)],c,turn,s,s,s,seed);if(kind%4!=3){b.place(sign(kind%3,int(seed%4)),c,turn,s,s,s,1);}
        for(int j=0;j<12;++j){const P u=flat(2*pi*(j+.5)/12);b.rod(c+P{0,-(r.tall+183)*s,0}+u*(108*s),load+u*R,1.1,r.frame);}
    }
    // The head of a tower, inside its ropes: what the quarter keeps on top. 0 winter garden under a glass dome, 1 an upper town, 2 cisterns, 3 a roofed market, 4 the winch house.
    void head_(P at,double R,int kind){
        const double y=7,E=R+15.4;const auto s0=unsigned(d.next());const auto t=d.of(0,6);b.drum(at.x,at.z,at.y+y-1,at.y+y,15,15,r.trim);
        b.ring(at.x,at.z,at.y+y+1.05,at.y+y+1.15,E,E,.1,r.frame);const int posts=int(2*pi*E/2.4);for(int i=0;i<posts;++i){const P u=flat(2*pi*i/posts)*(E-.05);b.rod(at+u+P{0,y,0},at+u+P{0,y+1.1,0},.04,r.frame);}
        walk(at,R+1.5,y);const int lamps=int(2*pi*R/13);for(int i=0;i<lamps;++i){const P u=flat(2*pi*(i+.5)/lamps);b.rod(at+u*(R+8.6)+P{0,y,0},at+u*(R+8.6)+P{0,y+4.2,0},.07,r.frame);lampAt(at+u*(R+8.6)+P{0,y+4.45,0},.27);}
        if(kind==0){const double Q=R*.90,h=Q*.62;b.ring(at.x,at.z,at.y+y,at.y+y+1.2,Q+.5,Q+.5,1.1,r.wall);b.dome(at.x,at.z,at.y+y+1.2,at.y+y+1.2+h*.985,Q,h,.06,Pane);
            for(int i=0;i<20;++i){const P u=flat(2*pi*i/20);P was=at+u*Q+P{0,y+1.2,0};for(int k=1;k<=7;++k){const double a=k*pi/2/7.4;const P now=at+u*(Q*std::cos(a))+P{0,y+1.2+h*std::sin(a),0};b.rod(was,now,.16,r.frame);was=now;}}
            for(int k=1;k<7;++k){const double a=k*pi/2/7.4,q=Q*std::cos(a),v=at.y+y+1.2+h*std::sin(a);b.ring(at.x,at.z,v-.1,v+.1,q+.1,q+.1,.22,r.frame);}
            for(double q=9;q<Q-5;q+=6.2){const int n=int(2*pi*q/7.6);for(int i=0;i<n;++i)if((i+int(q))%5)b.place(bedOpen(),at+flat(2*pi*i/n+q)*q+P{0,y,0},2*pi*i/n+q,1,1,1,s0+unsigned(i)*7u+unsigned(q));}
            for(int i=0;i<16;++i){const auto a=d.of(0,2*pi);const double q=12.1+6.2*(i%4);if(q<Q-5){person(at+flat(a)*q+P{0,y,0},a+(i%2?pi/2:0.),i%3);if(i%2)lampAt(at+flat(a+.2)*q+P{0,y+2.6,0},.2),b.rod(at+flat(a+.2)*q+P{0,y,0},at+flat(a+.2)*q+P{0,y+2.45,0},.05,r.frame);}}}
        else if(kind==1){tower(at+P{0,y,0},R*.80,7+int(s0%4),1);}
        else if(kind==2){for(int i=0;i<5;++i){const double a=t+2*pi*i/5,q=R*.52,g=R*(.21+.03*((s0>>i)%3)),h=16+7*((s0>>(2*i))%4);const P c=at+flat(a)*q;b.drum(c.x,c.z,c.y+y,c.y+y+h,g,g,i%2?int(Plate):r.wall);b.dome(c.x,c.z,c.y+y+h,c.y+y+h+g*.34,g,g*.34,.3,i%2?int(Copper):r.trim);for(double v=3;v<h;v+=4.2)b.ring(c.x,c.z,c.y+y+v,c.y+y+v+.35,g+.22,g+.22,.3,i%2?r.frame:r.trim);
                const P o=flat(a);for(int e:{-1,1})b.rod(c+o*(g+.5)+P{e*.25*o.z,y,-e*.25*o.x},c+o*(g+.5)+P{e*.25*o.z,y+h+1,-e*.25*o.x},.035,r.frame);for(double v=.4;v<h;v+=.4)b.rod(c+o*(g+.5)+P{-.25*o.z,y+v,.25*o.x},c+o*(g+.5)+P{.25*o.z,y+v,-.25*o.x},.02,r.frame);
                b.ring(c.x,c.z,c.y+y+h-.2,c.y+y+h,g+1.3,g+1.3,1.3,r.trim);b.ring(c.x,c.z,c.y+y+h+1,c.y+y+h+1.06,g+1.25,g+1.25,.06,r.frame);b.tube(c+P{0,y+h*.7,0},(c+at)*.5+P{0,y+h*.7+6,0},at+P{0,y+9,0},.6,Copper);}
            b.drum(at.x,at.z,at.y+y,at.y+y+12,R*.16,R*.16,r.wall);b.dome(at.x,at.z,at.y+y+12,at.y+y+12+R*.09,R*.16,R*.09,.3,Copper);}
        else if(kind==3){const double Q=R*.88;for(int k=0;k<2;++k){const double q=k?Q*.55:Q,h=k?17:9;const int n=int(2*pi*q/6.5);for(int i=0;i<n;++i){const P u=flat(2*pi*i/n)*q;b.rod(at+u+P{0,y,0},at+u+P{0,y+h,0},.32,k?int(Timber):r.trim);}b.ring(at.x,at.z,at.y+y+h-.1,at.y+y+h+.5,q+1.6,q+1.6,1.9,Timber);}
            b.dome(at.x,at.z,at.y+y+17.4,at.y+y+17.4+Q*.24,Q*.57,Q*.27,.3,Copper);const int n=36;for(int i=0;i<n;++i){const double a=2*pi*(i+.5)/n,l=std::hypot(Q*.45,7.6);const P u=flat(a),up=(u*(-Q*.45)+P{0,7.6,0}).unit();slab(at+u*(Q*.795)+P{0,y+13.1,0},{pi*Q*.80/n,l/2+.5,.14},{u.z,0,-u.x},up,i%6<3?int(Cloth):r.wall);}
            for(double q=Q*.25;q<Q-3;q+=8){const int m=int(2*pi*q/5.4);for(int i=0;i<m;++i){const double a=2*pi*i/m+q;const auto s=unsigned(d.next());if(s%6==0)continue;b.place(stall[s%3],at+flat(a)*q+P{0,y,0},a+(s%2?pi:0.),1,1,1,s);if(s%3)person(at+flat(a)*(q+(s%2?1.7:-1.7))+P{0,y,0},a+(s%2?pi:0.),s%4==1?4:1);}}
            for(int i=0;i<18;++i){const P c=at+flat(2*pi*i/18)*(Q*.75)+P{0,y+6.4,0};b.rod(c,c+P{0,6,0},.03,Dark);lampAt(c,.3);}}
        else{b.flare(at.x,at.z,at.y+y,at.y+y+30,12,R*.7,R*.7,false,r.wall);b.ring(at.x,at.z,at.y+y+29,at.y+y+30,R*.7+3,R*.7+3,R*.7+3-2,r.trim);b.ring(at.x,at.z,at.y+y+31,at.y+y+31.1,R*.7+2.9,R*.7+2.9,.08,r.frame);
            for(int i=0;i<6;++i){const P u=flat(2*pi*i/6+t),v{u.z,0,-u.x},c=at+u*(R*.42)+P{0,y+35,0};b.rod(c-v*5.,c+v*5.,3.1,Timber);for(int e:{-1,1}){b.rod(c+v*(e*5.),c+v*(e*5.4),4.3,r.frame);b.rod(c+v*(e*5.2)+P{0,-5,0},c+v*(e*5.2)+P{0,1,0},.5,r.trim);}b.rod(c+P{0,3,0},at+u*(R*.10)+P{0,y+64,0},.12,Dark);lampAt(c+u*4.8+P{0,2,0},.3);}
            b.drum(at.x,at.z,at.y+y+30,at.y+y+62,3.2,3.2,r.trim);b.drum(at.x,at.z,at.y+y+62,at.y+y+66,R*.12,R*.12,Timber);b.dome(at.x,at.z,at.y+y+66,at.y+y+66+R*.07,R*.12,R*.07,.3,Copper);}
    }
    int bedOpen_=0;
    int bedOpen(){if(bedOpen_)return bedOpen_;const Aside aside(*this);b.box(-3,3,0,.5,-1.5,1.5,r.trim);b.bed(-2.8,2.8,.46,-1.3,1.3,.6,7,.7,.9,true);b.box(-2.2,-.6,.42,.5,1.6,2.,Timber);for(double x:{-2.,-.8})b.box(x-.05,x+.05,0,.42,1.62,1.98,r.frame);return bedOpen_=add();}
    int hang(){
        whole();makeBalloons();for(int i=0;i<12;++i){const auto w=int(d.of(8,13.99));const auto n=int(d.of(3,9.99));dressed_=true;{const In in(*this,i);Maker::homes.push_back(hungNew_(n,w));}dressed_=false;}
        const int n=7+int(d.of(0,6.99));const double gap=d.of(430,560);const bool deep=d.odds(.5);struct T {P at;double R;int storeys;};std::vector<T> t;                 // towers on a loose six-sided grid, tallest near the middle or at the rim
        for(int ring_=0;int(t.size())<n;++ring_)for(int j=0;j<std::max(1,6*ring_)&&int(t.size())<n;++j){const double q=2*pi*j/std::max(1,6*ring_)+.4*ring_;const double R=ring_*gap;const auto dx=d.of(-60,60);const auto dz=d.of(-60,60);const auto dy=d.of(-120,120);const double f=deep?1-.28*ring_:.55+.28*ring_;const auto w=d.of(44,70);const auto k=d.of(.75,1.2);t.push_back({P{R*std::sin(q)+dx,dy,R*std::cos(q)+dz},w,int(150*std::max(.25,f)*k)});}
        const int land=landing_(150,6,110);
        for(size_t i=0;i<t.size();++i){const T& q=t[i];quarter_=i==0?0:i%2==0?(i%4==2?5:2):(i%6==1?1:i%6==3?4:3);const In in_(*this,quarter_);b.ring(q.at.x,q.at.z,q.at.y+.8,q.at.y+7,q.R+16,q.R+16,q.R+2,r.trim);head_(q.at,q.R,int(i%5));tower(q.at,q.R,q.storeys,-1);
            double near_=1e9;for(size_t j=0;j<t.size();++j)if(j!=i)near_=std::min(near_,std::hypot(t[j].at.x-q.at.x,t[j].at.z-q.at.z));
            const double s=std::min(std::clamp(.20+.0016*q.storeys,.26,.50),(near_-95)/(1.03*r.bag));double up=d.of(120,420);for(bool ok=false;!ok;){ok=true;const P c=q.at+P{0,8+up+(r.tall+190)*s,0};for(const auto& o:sky_){const double f=std::hypot(c.x-o.first.x,c.z-o.first.z)/(1.04*r.bag*(s+o.second)+12),g=std::abs(c.y-o.first.y)/((r.tall+215)*(s+o.second)+12);if(f*f+g*g<1)ok=false;}if(!ok)up+=30;}      // no balloon touches another, nor the ropes of another tower
            sky_.push_back({q.at+P{0,8+up+(r.tall+190)*s,0},s});lift(q.at+P{0,8,0},q.R+12,up,s,int(i));
            const double foot=-4.*q.storeys-.8*(q.storeys/8)-30;b.loft(q.at.y+foot-60,q.at.y+foot+34,{q.at.x,q.at.z,5,5,2},{q.at.x,q.at.z,q.R*.42,q.R*.42,4},r.wall);if(i%2==0)landing_at(land,q.at+P{0,foot-40,0},150,6,110);else{b.rod(q.at+P{0,foot-150,0},q.at+P{0,foot-50,0},1.1,r.frame);lampAt(q.at+P{0,foot-152,0},2);}}
        for(size_t i=0;i<t.size();++i)for(size_t j=i+1;j<t.size();++j){const P e=t[j].at-t[i].at;const double l=std::hypot(e.x,e.z);if(l>gap*1.35)continue;const int deck=std::min(t[i].storeys,t[j].storeys);const int levels=1+int(d.of(0,1.99));for(int k=0;k<levels;++k){const double y=-4.*deck*(k?d.of(.45,.8):d.of(.06,.3));const P u=P{e.x,0,e.z}.unit();const double ya=t[i].at.y+y,yb=ya+d.of(-.05,.05)*l;bridgeTo({t[i].at.x+u.x*t[i].R*.55,ya,t[i].at.z+u.z*t[i].R*.55},{t[j].at.x-u.x*t[j].R*.55,yb,t[j].at.z-u.z*t[j].R*.55});}}
        for(int i=0;i<3*n;++i){const auto q=d.of(0,2*pi);const auto R=d.of(.2,1.4)*gap*2;const auto y=d.of(-600,250);const auto s=d.of(0,2*pi);b.shuttle(polar(q,R,y),s);}
        return add();
    }
    int stack(){
        whole();makeBalloons();r.low=4;r.high=9;makeStreets(8,false);for(int i=0;i<6;++i){const auto w=int(d.of(8,13.99));const auto n=int(d.of(3,7.99));const In in(*this,i);Maker::homes.push_back(hungHouse(n,w));}
        const int n=5+int(d.of(0,3.99)),shape=int(d.of(0,3.99));const double big=d.of(560,820),step=d.of(150,215);double y=0;std::vector<std::pair<double,double>> ring_;                             // radius by level: 0 cone, 1 cup, 2 waist, 3 belly
        for(int j=0;j<n;++j){const double f=double(j)/(n-1),k=shape==0?1-.68*f:shape==1?.32+.68*f:shape==2?.40+.60*std::abs(2*f-1):.36+.64*std::sin(pi*(.12+.76*f));ring_.push_back({std::max(190.,big*k),y});y+=step*d.of(.9,1.1);}
        for(int j=0;j<n;++j){const auto [R,h]=ring_[size_t(j)];ringStreet(R,h);const int m=3+(j%2);for(int k=0;k<m;++k){const double q=2*pi*(k+.5*(j%2))/m+.3*j;const P u=flat(q);bridgeTo(u*30.+P{0,h,0},u*(R-22)+P{0,h,0});}
            if(j)for(int k=0;k<9;++k){const auto [R0,h0]=ring_[size_t(j-1)];const P u=flat(2*pi*k/9+.2),w=flat(2*pi*(k+(k%2?.35:-.35))/9+.2);b.rod(u*(R0+(R0>R?-14:14))+P{0,h0-2,0},w*(R+(R0>R?14:-14))+P{0,h-30,0},1.6,r.frame);}}      // slanted ties make the rings one body
        tower({0,-120,0},44,int((y+90)/4.1),1);b.loft(-330,-118,{0,0,8,8,3},{0,0,46,46,8},r.wall);const int land=landing_(190,8,130);landing_at(land,{0,-190,0},190,8,130);landing_at(land,{0,-300,0},190,8,130);
        const double top=ring_.back().second+70;const int crown=3+int(d.of(0,2.99));const double R1=ring_.back().first;for(int k=0;k<crown;++k){const double q=2*pi*k/crown;const double away=std::max(R1*.8,430.);lift(flat(q)*away+P{0,top,0},14,260,.42,k);for(int e:{-1,1})b.rod(flat(q)*away+P{0,top,0},flat(q+e*.35)*R1+P{0,top-68,0},1.4,r.frame);b.ring(flat(q).x*away,flat(q).z*away,top-3,top+1,17,17,6,r.trim);}
        for(int j=0;j<n-1;++j){const auto [R,h]=ring_[size_t(j)];if(R<R1+150&&j%2==0)continue;const int m=3;for(int k=0;k<m;++k){const double q=2*pi*(k+.5*(j%2))/m+.9;const P at=flat(q)*(R+330)+P{0,h+60,0};lift(at,14,120,.27,k+j);b.ring(at.x,at.z,at.y-3,at.y+1,17,17,6,r.trim);for(int e:{-1,1})b.rod(at,flat(q+e*.25)*(R+24)+P{0,h-2,0},1.3,r.frame);}}      // side balloons pull each wide ring up and out
        for(int i=0;i<18;++i){const auto q=d.of(0,2*pi);const auto R=d.of(.4,1.9)*big;const auto h=d.of(-200,y);const auto s=d.of(0,2*pi);b.shuttle(polar(q,R,h),s);}
        return add();
    }
    // A long envelope along x: lobes of cloth between hoops, nose and tail of metal, fins and strip sails.
    int cigar(double L,double R,int lobes){
        const Aside aside(*this);const int cl[5]={Wool,Ochre,Sage,Pale,Cloth},own=cl[int(d.of(0,4.99))],other=cl[int(d.of(0,4.99))];
        for(int i=0;i<lobes;++i){const double a=pi*i/lobes;Solid& s=b.put(Oval,{0,0,0},{L/2,R,R*2.3/lobes},i%4==1?other:i%7==3?int(Rose):own);s.u={1,0,0};s.v={0,std::cos(a),std::sin(a)};s.w=s.u.cross(s.v);}
        const auto hoop_=[&](double x,double q,double t,int m){Solid& s=b.put(Arch,{x,0,0},{q,q,t},m);s.u={0,0,1};s.v={0,1,0};s.w={-1,0,0};const double k=(q-2.2)/q,v[8]={0,0,k,k,0,0,1,1};std::copy(v,v+8,s.s);};
        for(int i=-5;i<=5;++i){const double x=L*.5*i/6;hoop_(x,R*std::sqrt(1-double(i)*i/36)+1.6,i%5?.8:3,i%5?r.frame:r.trim);}
        for(int e:{-1,1}){Solid& s=b.put(Oval,{e*L*.47,0,0},{L*.045,R*.30,R*.30},Copper);(void)s;}
        for(int k=0;k<4;++k){const double a=pi/2*k+pi/4;const P o{0,std::cos(a),std::sin(a)};Solid& s=b.put(Box,P{-L*.40,0,0}+o*(R*1.0),{L*.075,R*.55,1.1},k%2?int(Saffron):own);s.v=o;s.u=P{1,0,0};s.w=s.u.cross(s.v);b.rod(P{-L*.33,0,0}+o*(R*.5),P{-L*.33,0,0}+o*(R*1.5),1.2,r.frame);b.rod(P{-L*.47,0,0}+o*(R*.3),P{-L*.47,0,0}+o*(R*1.5),1.2,r.frame);lampAt(P{-L*.40,0,0}+o*(R*1.57),1.2);}
        return add();
    }
    int townShip(int v){                                                       // a town under its envelopes: 1 to 4 pieces of street long, bow along x
        const Aside aside(*this);const int n=1+v%4;const double L=n*chord;for(int i=0;i<n;++i){const auto s=unsigned(d.next());b.place(streets[size_t((v*3+i)%int(streets.size()))],{-L/2+chord*(i+.5),0,0},i%2?pi:0,1,1,1,s);b.copies.back().dress=100+(v*5+i*3)%20;}
        const double w=52;for(int e:{-1,1}){Solid& s=b.put(Oval,{e*L/2,-13,0},{e>0?w*.95:w*.5,14,w-4},r.wall);(void)s;b.ring(e*(L/2+(e>0?12:4)),0,1.,1.4,24,24,1.6,r.trim);}      // bow and stern
        for(int i=0;i<6;++i){const double x=-L/2+L*(i+.5)/6;lampAt({x,-9,w+1},.5);lampAt({x,-9,-w-1},.5);}
        b.rod({L/2+30,-10,0},{L/2+74,-4,0},1.6,r.trim);lampAt({L/2+76,-4,0},1.3);
        const double B=std::max(330.,L*1.35),R=B*(.16+.02*(v%2)),up=R+105;const int hulls=v%3==0?1:v%3==1?2:3,skin_=cigar(B,R,12);for(int k=0;k<hulls;++k){const double z=(k-(hulls-1)*.5)*R*2.12,yy=up+(hulls==3&&k==1?R*.8:0);b.place(skin_,{0,yy,z},0,1,1,1,unsigned(k));
            for(int i=0;i<7;++i){const double f=(i+.5)/7-.5;for(int e:{-1,1})b.rod({f*B*.8,yy-R*.75*std::sqrt(1-f*f*2.4),z+e*R*.4},{f*L*.96,0,e*(w-2)},.45,r.frame);}}
        if(hulls>1)for(int i=-2;i<=2;++i)b.rod({B*.16*i,up,-(hulls-1)*R*1.06},{B*.16*i,up,(hulls-1)*R*1.06},1.6,r.trim);
        // a mooring stage under the keel, for ships as long as the town
        b.box(-L*.3,L*.3,-78,-75,-7,7,r.trim);for(int i=-2;i<=2;++i)for(int e:{-1,1}){b.rod({L*.14*i,-75,e*6.},{L*.14*i,-38,e*18.},.9,r.wall);lampAt({L*.14*i,-73.6,e*6.6},.5);}for(int e:{-1,1})b.rod({-L*.3,-73.9,e*6.8},{L*.3,-73.9,e*6.8},.06,r.frame);
        return add();
    }
    int fleet(){
        whole();r.low=3;r.high=7;makeStreets(8,false);const int kinds=6;std::vector<int> ship_;for(int v=0;v<kinds;++v)ship_.push_back(townShip(v));
        const int n=22+int(d.of(0,16.99)),order=int(d.of(0,2.99));const double gap=d.of(760,980),wind=0;struct S {P at;double s;};std::vector<S> all;                          // 0 wedge, 1 column in lanes, 2 loose shoal
        for(int i=0;i<n;++i){P p;double s=1;if(i==0)s=2;else if(order==0){const int k=(i+1)/2,e=i%2?1:-1;p={-k*gap*.72,k*gap*.10*(k%3-1),e*k*gap*.62};if(k%3==0)p.z*=.55;}else if(order==1){const int lane=i%3-1;p={-double(i/3+1)*gap*1.05+lane*gap*.3,lane*gap*.22,lane*gap*.8};}
            else{int tries=0;bool ok;do{const auto a=d.of(0,2*pi);const auto q=std::sqrt(d.of(.02,1));const auto h=d.of(-1,1);p={q*std::cos(a)*gap*3.4,h*gap*.55,q*std::sin(a)*gap*2.5};ok=true;for(const S& o:all){const P e=o.at-p;if(std::hypot(e.x,e.y*1.3,e.z)<gap*.8*(.5+.5*o.s))ok=false;}}while(!ok&&++tries<90);if(!ok)continue;}
            const auto jx=d.of(-70,70);const auto jy=d.of(-60,60);const auto jz=d.of(-70,70);p=p+P{jx,jy,jz};all.push_back({p,s});}
        for(size_t i=0;i<all.size();++i){const double s=i?d.of(.8,1.15):1;const int v=i?int(d.of(0,kinds-.01)):3;const auto turn=wind+d.of(-.06,.06);const auto seed=unsigned(d.next());b.place(ship_[size_t(v)],all[i].at,turn,s,s,s,seed);berth("keel stage",all[i].at+P{0,-88*s,0},{1,0,0},100*(1+v%4)*s);}
        for(size_t i=1;i<all.size();++i)if(d.odds(.5)){size_t near_=0;double best=1e9;for(size_t j=0;j<i;++j){const double l=(all[j].at-all[i].at).size();if(l<best){best=l;near_=j;}}if(best<gap*1.4){const P a=all[i].at+P{0,-14,0},c=all[near_].at+P{0,-14,0};b.tube(a,(a+c)*.5-P{0,best*.16,0},c,.6,Timber);}}      // hawsers between friends
        const int kite=glider(1);for(int i=0;i<60;++i){const auto& o=all[size_t(d.of(0,double(all.size())-.01))];const P draw{o.at.x+d.of(-300,300),o.at.y+d.of(-90,240),o.at.z+d.of(-260,260)};const auto t=d.of(0,6);b.place(kite,draw,t,1,1,1,unsigned(i));}
        for(int i=0;i<30;++i){const auto& o=all[size_t(d.of(0,double(all.size())-.01))];const P draw{o.at.x+d.of(-500,500),o.at.y+d.of(-150,150),o.at.z+d.of(-400,400)};const auto t=d.of(-.4,.4);b.shuttle(draw,t);}
        return add();
    }
    // ================= in orbit
    int panel(double L,double W,bool cold){                                       // y along the arm, x across: cells that turn sunlight into current, or plates that give off heat
        const Aside aside(*this);truss({0,0,0},{0,L,0},5,.5,r.trim);const int n=int(L/26),m=std::max(2,int(W/22));for(int i=0;i<n;++i)for(int e:{-1,1})for(int k=0;k<m;++k){const double x=e*(6+(W-6)*(k+.5)/m),y=L*(i+.5)/n;b.box(x-(W-6)/m*.47,x+(W-6)/m*.47,y-L/n*.46,y+L/n*.46,-.12,.12,cold?int(White):(i+k)%9==4?int(Hull):int(Indigo));}
        for(int i=0;i<=n;++i)b.rod({-W,L*i/n,-.5},{W,L*i/n,-.5},cold?.5:.3,cold?int(Copper):r.frame);for(int e:{-1,1})b.rod({e*W,0,-.4},{e*W,L,-.4},.35,r.frame);lampAt({0,L+2,0},1.2);return add();
    }
    int globe(double R){                                                        // a round house: storeys of windows from pole to pole, a walk at the waist, glass caps
        const Aside aside(*this);const int half=int(R*.88/4);for(int j=-half;j<half;++j){const double y=4.*j,q=std::sqrt(std::max(100.,R*R-(y+2)*(y+2)));const double g=std::max(12.,std::round(q/3)*3);const auto s=unsigned(d.next());b.place(round(g),{0,y,0},.11*j,1,1,1,s);b.copies.back().dress=100+(j+half)/5%20;if((j+half)%5==0)b.ring(0,0,y-.4,y+.4,g+3,g+3,5,r.trim);}
        b.ring(0,0,-5,5,R+9,R+9,11,r.trim);b.ring(0,0,5,6.1,R+8.8,R+8.8,.15,r.frame);for(int j=0;j<24;++j)lampAt(flat(2*pi*j/24)*(R+8)+P{0,8,0},.6);const double cap=std::sqrt(R*R-16.*half*half);for(int e:{-1,1}){Solid& s=b.put(Oval,{0,e*4.*half,0},{cap,R-4.*half,cap},Pane);(void)s;for(int j=0;j<8;++j){const P u=flat(pi*j/4);b.tube(u*cap+P{0,e*4.*half,0},u*(cap*.7)+P{0,e*(R+3),0},P{0,e*(R+1.5),0},.6,r.trim);}}
        return add();
    }
    void wheelAt(P at,double R,double phase,int spokes){                       // a street bent to a wheel round y: people walk on its inside
        const int n=std::max(6,int(std::lround(2*pi*R/chord)));const double s=2*(R+26)*std::tan(pi/n)/chord;for(int i=0;i<n;++i){const double q=2*pi*(i+.5)/n+phase;const P out=flat(q);const auto seed=unsigned(d.next());const int v=int(d.of(0,double(streets.size())-.01));Copy c;c.part=streets[size_t(v)];c.at=at+out*R;c.v=out*-1.;c.w={0,1,0};c.u=c.v.cross(c.w)*s;c.seed=seed;c.dress=100+int(seed%20);b.copies.push_back(c);}
        for(int k=0;k<spokes;++k){const P u=flat(2*pi*k/spokes+phase);b.rod(at+u*24,at+u*(R+4),7,r.wall);for(int e:{-1,1}){b.rod(at+u*30+P{0,e*60.,0},at+u*(R-10)+P{0,e*30.,0},1.1,r.frame);}for(double q=60;q<R-90;q+=64)b.ring(at.x+u.x*q,at.z+u.z*q,at.y-8.4,at.y+8.4,8.4,8.4,1.4,Pane);}
        b.ring(at.x,at.z,at.y-2,at.y+2,R+58,R+58,5,r.trim);
    }
    int axle(){
        whole();r.low=3;r.high=6;makeStreets(6,true);const int n=3+int(d.of(0,4.99)),shape=int(d.of(0,2.99));const double big=d.of(420,760);double y=0;const int ball=globe(75),sun=panel(520,130,false),cold=panel(300,70,true),land=landing_(170,6,190);
        landing_at(land,{0,-60,0},170,6,190);lampAt({0,-118,0},3);
        for(int i=0;i<n;++i){const double f=n>1?double(i)/(n-1):0,k=shape==0?.45+.55*f:shape==1?1-.5*std::abs(2*f-1):i%2?.55:1;const double R=big*k;y+=170+d.of(0,60);wheelAt({0,y,0},R,d.of(0,1),3+i%3);y+=150;
            const int what=int(d.of(0,2.99));const auto turn=d.of(0,pi);if(what==0){const int arms=2+i%2;for(int j=0;j<arms;++j){const P u=flat(turn+2*pi*j/arms);turned(sun,P{0,y+90,0}+u*24.,{0,1,0},u,unsigned(j));}y+=260;}else if(what==1){b.place(ball,{0,y+90,0},turn);y+=180;}else{for(int j=0;j<4;++j){const P u=flat(turn+pi/2*j);turned(cold,P{0,y+70,0}+u*22.,{0,1,0},u,unsigned(j));}y+=150;}}
        landing_at(land,{0,y+120,0},170,6,190);y+=170;b.drum(0,0,-20,y,13,13,r.wall);truss({0,-20,0},{0,y,0},44,1.6,r.trim);for(double q=0;q<y;q+=96)b.place(round(18),{0,q,0},0,1,1,1,unsigned(q));tower({0,y,0},40,18,1);
        return add();
    }
    int braid(){
        whole();r.low=3;r.high=6;makeStreets(8,true);const double R=d.of(3000,5200);const int strands=2+int(d.of(0,2.49)),turns=5+int(d.of(0,8.99));const double a=d.of(230,360);const int n=int(2*pi*R/chord*1.04);
        const auto at=[&](double q,int k){const double w=turns*q+2*pi*k/strands;return flat(q)*(R+a*std::cos(w))+P{0,a*std::sin(w),0};};const auto mid=[&](double q){return flat(q)*R;};
        for(int k=0;k<strands;++k)for(int i=0;i<n;++i){const double q0=2*pi*i/n,q1=2*pi*(i+1)/n,q=(q0+q1)/2;const P p0=at(q0,k),p1=at(q1,k),m=(p0+p1)*.5;const auto seed=unsigned(d.next());const int v=int(d.of(0,double(streets.size())-.01));if(d.odds(.05)){truss(p0,p1,40,1.6,r.trim);continue;}      // here and there an open frame: not built yet, or let go
                turned(streets[size_t(v)],m,p1-p0,mid(q)-m,seed,100+int(seed%20));Copy& c=b.copies.back();c.u=c.u*((p1-p0).size()/chord*1.03);}
        const int land=landing_(170,6,190),ball=globe(63);const int ties=turns*strands*2;for(int i=0;i<ties;++i){const double q=2*pi*(i+.5)/ties;const P c=mid(q);for(int k=0;k<strands;++k){const P e=at(q,k);b.rod(c,e+(c-e).unit()*20,5,r.wall);b.rod(c+P{0,30,0},e+(c-e).unit()*14,.9,r.frame);}
            if(i%3==0){b.place(ball,c,q);}else b.ring(c.x,c.z,c.y-9,c.y+9,26,26,8,r.trim);}
        for(int i=0;i<6;++i){const double q=2*pi*i/6+.13;const P u=flat(q),c=mid(q);for(int e:{-1,1}){const P s=c+P{0,e*(a+330),0};b.rod(c,s,5,r.wall);landing_at(land,s,170,6,190);}(void)u;}      // harbours stand clear of the strands
        return add();
    }
    int lattice(){
        whole();r.low=3;r.high=7;const double gap=d.of(330,430);const int size_=6+int(d.of(0,3.99)),shape=int(d.of(0,2.99));const int ballA=globe(63),ballB=globe(90),sun=panel(360,110,false),land=landing_(150,6,190);
        const auto pod=[&](int storeys,double R){const Aside aside(*this);tower({0,-2.*storeys,0},R,storeys,1);b.drum(0,0,-2.*storeys-14,-2.*storeys,R*.6,R*.6,r.wall);b.drum(0,0,2.*storeys,2.*storeys+18,R*.5,R*.5,r.wall);return add();};const int podA=pod(34,40),podB=pod(22,58),podC=pod(44,28);
        const auto inside=[&](int i,int j,int k){const double x=i-(size_-1)*.5,y=j-(size_-1)*.5,z=k-(size_-1)*.5,h=size_*.5;return shape==0?x*x+y*y+z*z<h*h*.95:shape==1?std::abs(x)+std::abs(y)+std::abs(z)<h*1.35:std::hypot(x,z)<h*(.35+.6*(y+h)/(2*h));};
        std::map<int,int> node;const auto key=[&](int i,int j,int k){return (i*32+j)*32+k;};const auto at=[&](int i,int j,int k){return P{(i-(size_-1)*.5)*gap,(j-(size_-1)*.5)*gap,(k-(size_-1)*.5)*gap};};
        for(int i=0;i<size_;++i)for(int j=0;j<size_;++j)for(int k=0;k<size_;++k)if(inside(i,j,k)){const auto q=d.of(0,1);const auto s=unsigned(d.next());node[key(i,j,k)]=1;const P p=at(i,j,k);const int axis=int(s%3);const P y=axis==0?P{1,0,0}:axis==1?P{0,1,0}:P{0,0,1},x=axis==1?P{1,0,0}:P{0,1,0};
            if(q<.20)turned(ballA,p,x,y,s);else if(q<.30)turned(ballB,p,x,y,s);else if(q<.72)turned(q<.45?podA:q<.6?podB:podC,p,x,y,s);else{b.box(p.x-9,p.x+9,p.y-9,p.y+9,p.z-9,p.z+9,r.trim);}}
        const int dir[3][3]={{1,0,0},{0,1,0},{0,0,1}};for(const auto& kv:node){const int i=kv.first/1024,j=kv.first/32%32,k=kv.first%32;for(const auto& e:dir)if(node.count(key(i+e[0],j+e[1],k+e[2])))truss(at(i,j,k),at(i+e[0],j+e[1],k+e[2]),16,1.0,r.trim);
            for(const auto& e:dir)for(int g:{-1,1}){if(node.count(key(i+g*e[0]>=0?i+g*e[0]:31,j+g*e[1]>=0?j+g*e[1]:31,k+g*e[2]>=0?k+g*e[2]:31)))continue;const P u{double(g*e[0]),double(g*e[1]),double(g*e[2])},p=at(i,j,k);const auto q=d.of(0,1);const auto s=unsigned(d.next());if(q<.13){truss(p,p+u*120,16,1.,r.trim);turned(sun,p+u*120,std::abs(u.y)>.5?P{1,0,0}:P{0,1,0},u,s);}else if(q<.20){truss(p,p+u*210,16,1.,r.trim);const P c=p+u*230;turned(land,c,std::abs(u.y)>.5?P{1,0,0}:P{0,1,0},u,s);berth("frame landing",c+u*110,u,190);}}}      // outer faces: collectors and landings
        return add();
    }
    int beads(){
        whole();r.low=3;r.high=6;makeStreets(5,true);const double L=d.of(9000,15000);const int n=9+int(d.of(0,8.99));std::vector<int> ball;for(double R:{60.,90.,132.,186.})ball.push_back(globe(R));const int sun=panel(520,130,false),land=landing_(190,8,190);
        for(int k=0;k<6;++k){const P u=flat(pi*k/3)*20.;b.rod(u+P{0,-L/2,0},u+P{0,L/2,0},1.5,Dark);}for(double y=-L/2;y<=L/2;y+=120)b.ring(0,0,y-1.2,y+1.2,23,23,5,r.trim);b.drum(0,0,-L/2,L/2,4,4,Pane);
        double y=-L/2+300;for(int i=0;i<n;++i){const double f=double(i)/(n-1),want=std::exp(-std::pow((f-.5)/.24,2));const int v=std::clamp(int(want*3.2+d.of(-.6,.9)),0,3);const auto s=unsigned(d.next());b.place(ball[size_t(v)],{0,y,0},.7*i,1,1,1,s);const double R[4]={60,90,132,186};
            if(i%4==1)wheelAt({0,y,0},R[v]+d.of(210,330),.3*i,5);if(i%3==2){for(int j=0;j<3;++j){const P u=flat(2*pi*j/3+.5*i);turned(sun,P{0,y+R[v]+110,0}+u*22.,{0,1,0},u,unsigned(j));}}if(i%4==3)landing_at(land,{0,y-R[v]-70,0},190,8,190);y+=(L-600)/(n-1);}
        for(int e:{-1,1}){const P c{0,e*L/2,0};Solid& s=b.put(Oval,c+P{0,e*95.,0},{120,100,110},Quarry);(void)s;b.ring(0,0,c.y+e*60-3,c.y+e*60+3,128,128,10,r.trim);for(int j=0;j<6;++j){const P u=flat(pi*j/3);b.tube(u*20+c,u*90+c+P{0,e*4.,0},u*124+c+P{0,e*60.,0},2,r.trim);}}      // boulders at both ends keep the line taut
        landing_at(land,{0,-L/2+90,0},190,8,190);landing_at(land,{0,L/2-120,0},190,8,190);return add();
    }
    // A giant under construction, y along its keel, stern at 0. Three plans of hull; done: how far the skin has come.
    static double hullOf(int plan,double t){const double e=std::sqrt(std::max(0.,1-(t-.62)*(t-.62)/(.385*.385)));if(plan==0)return t<.10?70+20*std::sin(t/.10*pi/2):t<.62?90+26*std::sin((t-.10)/.52*pi):90*e;if(plan==1)return t<.06?96:t<.9?104+18*(std::fmod(t*5,1.)<.5):104*std::sqrt(std::max(0.,1-(t-.9)*(t-.9)/.0101));return t<.3?60+90*t/.3:t<.45?150:t<.55?150-80*(t-.45)/.10:t<.62?70:70*e;}
    int giant(int plan,double L,double done_){
        const Aside aside(*this);b.box(-5,5,0,L*.985,-5,5,Hull);const double step=20;const int n=48;
        for(double y=8;y<L*.96;y+=step){const double R=hullOf(plan,y/L);if(R<9)break;const auto w=d.of(.3,.8);b.ring(0,0,y-1.1,y+1.1,R-1.4,R-1.4,3.4,Hull);for(int j=0;j<6;++j){const P u=flat(pi/3*j+.4);b.rod(u*4+P{0,y,0},u*(R-3)+P{0,y,0},.9,Hull);}if(y/L<done_-.02?int(y/step)%2==0:y/L<done_+.25)b.ring(0,0,y-.6,y+.6,R-4,R-4,(R-4)*(y/L<done_-.02?.96:w),Slab);
            if(y/L>done_-.05&&y/L<done_+.25)for(int j=0;j<4;++j){const auto q=d.of(0,2*pi);lampAt(flat(q)*(R*.6)+P{0,y+3,0},.7);}}
        for(int j=0;j<n;++j){const double q=2*pi*j/n;P last;bool any=false;for(double y=0;y<L*std::min(.97,done_+.32);y+=step){const double R=hullOf(plan,y/L);if(R<6)break;const P p=flat(q)*(R-.9)+P{0,y,0};if(any&&y/L>done_-.12&&j%2==0)b.rod(last,p,.5,r.trim);last=p;any=true;}}      // stringers before the skin
        for(double y=0;y<L*.98;y+=step)for(int i=0;i<n;++i){const double t=(y+step/2)/L,edge=done_+.06*std::sin(5.*i*2*pi/n)+.04*std::sin(2.*i*2*pi/n+plan);const bool cap=t>.93;const auto z=d.of(0,1);const auto z1=d.of(0,1);const auto o=d.of(.02,.28);if(!cap&&t>edge+.08*z)continue;const double q=2*pi*(i+.5*(int(y/step)%2))/n,R0=hullOf(plan,y/L),R1=hullOf(plan,std::min(1.,(y+step)/L)),R=(R0+R1)/2;if(R<5||z1<.012)continue;
            const P out=flat(q),along{out.z,0,-out.x},up=(out*(R1-R0)+P{0,step,0}).unit();const double half=std::hypot(step/2,(R1-R0)/2);slab(out*(R+o)+P{0,y+step/2,0},{pi*R/n*1.0-.08,half-.08,.4},along,up,t>edge-.05&&!cap?(z1<.9?int(Sage):int(Rust)):z1<.93?r.skin:int(Plate));if(z1>.95&&t<edge-.05)slab(out*(R+.35)+P{0,y+step/2,0},{2.2,1.2,.45},along,up,Pane);}
        for(int j=0;j<(plan==1?7:4);++j){const P c=j?flat(2*pi*j/(plan==1?6:3))*46.:P{};b.flare(c.x,c.z,-84,0,14,17,17,false,Dark);b.ring(c.x,c.z,-88,-80,22,22,6,Bronze);b.rod(c+P{0,-84,0},c+P{0,10,0},11,Hull);}
        // staging at the growing edge
        const double Y=done_*L;for(int row=-3;row<=5;++row){const double y=Y+row*9;const double R=hullOf(plan,std::clamp(y/L,0.,.92))+5;b.ring(0,0,y-.2,y+.2,R+2,R+2,2,Timber);b.ring(0,0,y+1.3,y+1.4,R+2,R+2,.12,r.frame);if(row%2==0)for(int j=0;j<20;++j)lampAt(flat(2*pi*j/20)*(R+2)+P{0,y+2.6,0},.45);}for(int j=0;j<40;++j){const P u=flat(2*pi*j/40);b.rod(u*(hullOf(plan,std::clamp(Y/L-.02,0.,.92))+7)+P{0,Y-27,0},u*(hullOf(plan,std::clamp(Y/L+.03,0.,.92))+7)+P{0,Y+46,0},.18,r.frame);}
        return add();
    }
    int slips(){
        whole();r.low=3;r.high=6;makeStreets(5,true);const int n=3+int(d.of(0,3.49));const double off=std::max(620.,250/std::sin(pi/n));const int rib=hoopHouse(1),bare=hoopHouse(2),man=landing_(210,8,190),sun=panel(520,130,false),ball=globe(90);
        double most=0;for(int i=0;i<n;++i){const int plan=(i+int(r.docks))%3;const double L=d.of(1500,2600),done_=std::clamp((i+.6)/n*.8+d.of(-.1,.1),.12,.86);const int g=giant(plan,L,done_);const double q=2*pi*i/n;const P c=flat(q)*off;const double y0=-L*.5;most=std::max(most,L);b.place(g,c+P{0,y0,0},q,1,1,1,unsigned(i));
            const int ribs=int(L/230);for(int k=0;k<=ribs;++k){const double y=y0+L*(k+.3)/(ribs+.6),t=(y-y0)/L;const auto s=unsigned(d.next());const double z=1.12;b.place(t>done_+.22?bare:rib,c+P{0,y,0},q,z,1.4,z,s);b.copies.back().dress=100+int(s%20);const double R=hullOf(plan,std::clamp(t,0.,.95));
                for(int j=0;j<6;++j){const P u=flat(q+pi/3*j+.5);b.rod(c+u*(R+1.5)+P{0,y,0},c+u*176+P{0,y,0},2.4,r.trim);b.put(Oval,c+u*(R+1.8)+P{0,y,0},{5,5,5},Copper);}}      // jaws
            for(int j=0;j<4;++j){const P u=flat(q+pi/2*j+pi/4)*212.;truss(c+u+P{0,y0-60,0},c+u+P{0,-y0+60,0},22,1.4,r.trim);}for(int e:{-1,1})truss(flat(q)*60+P{0,e*L*.28,0},flat(q)*(off-200)+P{0,e*L*.28,0},24,1.5,r.trim);
            for(int k=0;k<4;++k){const auto w=d.of(0,2*pi);const auto h=d.of(-.4,.4);const P u=flat(w);const P at=c+u*292+P{0,h*L,0};for(int j=0;j<9;++j){const auto t0=d.of(-.15,.15);slab(at+u*(j*3.),{16,10,.5},(P{u.z,0,-u.x}+P{0,t0,0}),{0,1,0},j%3?int(Sage):int(Plate));}for(int e:{-1,1})b.rod(at+P{0,e*8.,0},c+u*212+P{0,h*L+e*30.,0},.5,r.frame);}      // plates that wait
            berth("slip",c+P{0,-y0+500,0},{0,1,0},L);}
        const double H=most*.5;b.drum(0,0,-H,H,24,24,r.wall);truss({0,-H,0},{0,H,0},70,2.2,r.trim);tower({0,-150,0},56,74,1);wheelAt({0,H*.55,0},330,0,4);wheelAt({0,-H*.55,0},330,.4,4);b.place(ball,{0,H+80,0},0);landing_at(man,{0,-H-90,0},210,8,190);landing_at(man,{0,H+240,0},210,8,190);b.drum(0,0,H+160,H+240,12,12,r.wall);b.drum(0,0,-H-90,-H,12,12,r.wall);for(int j=0;j<4;++j){const P u=flat(pi/2*j+.3);turned(sun,P{0,-H*.86,0}+u*40.,{0,1,0},u,unsigned(j));}
        for(int i=0;i<16;++i){const auto q=d.of(0,2*pi);const auto R=d.of(300,off+500);const auto y=d.of(-H,H);const auto t=d.of(0,6);b.shuttle(polar(q,R,y),t);}
        return add();
    }
};
// Materials by culture, drawn from the seed: the same five hands build in the air and in orbit.
inline Record megaRecord(unsigned n){
    Record q;Dice d(n*6151ull+17);const int hand=int(d.of(0,4.99));const int wall[5]={White,Pale,Ochre,Brick,Ashlar},trim[5]={Hull,Copper,Bronze,Sage,Rust},skin_[5]={Hull,Pale,Plate,Hull,White};q.wall=wall[hand];q.trim=trim[hand];q.skin=skin_[hand];q.frame=hand==1?int(Bronze):int(Dark);q.gores=12+4*int(d.of(0,2.99));q.docks=int(n%3);return q;
}
}
namespace civ {
inline bool isMega(const std::string& name){return !name.compare(0,5,"mega-");}
inline std::vector<Copy> megaPieces(HouseKit& kit,const std::string& name,P at,double spin,double size,unsigned seed){
    const size_t cut=name.rfind('-');const std::string family=name.substr(5,cut>5?cut-5:std::string::npos);const unsigned n=cut>5?unsigned(std::atoi(name.c_str()+cut+1)):1u;
    static thread_local std::unique_ptr<sky::Mega> m;m=std::make_unique<sky::Mega>(kit,sky::megaRecord(n),n*31u+seed);m->dressed_=true;
    const int whole=family=="hang"?m->hang():family=="stack"?m->stack():family=="fleet"?m->fleet():family=="axle"?m->axle():family=="braid"?m->braid():family=="lattice"?m->lattice():family=="beads"?m->beads():family=="slips"?m->slips():-1;
    if(whole<0){std::fprintf(stderr,"MEGA unknown family %s\n",name.c_str());return {};}
    if(std::getenv("PERI_MEGA_BERTHS"))for(const auto& q:m->berths)std::printf("BERTH %s | %s | %.1f %.1f %.1f | %.3f %.3f %.3f | %.0f\n",name.c_str(),q.what,q.at.x,q.at.y,q.at.z,q.out.x,q.out.y,q.out.z,q.ship);
    Build b;b.place(whole,at,spin,size,size,size,seed);return std::move(b.copies);
}
}
