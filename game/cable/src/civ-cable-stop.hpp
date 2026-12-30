#pragma once
// THE RING STOP: a closed hall docked to the car's door at the weightless point, for getting off. Vacuum outside, so everything has walls; windows on both sides.
// Own axes: u along the car's window wall, y up, r outwards from the car's middle through its door; the car's axes turned by half a pane. Metres. y=0 is the car's floor.
// Outside the car's reach (21.15 m), its rails (16 to 21 m to either side, 14 m behind) and the struts; two corridors lead past the car to a round lock at the bundle.
#include "civ-cable-car.hpp"
#include "civ-cable-script.hpp"      // copy of civ/worlds/n2/script.hpp: the peoples' writing
#include <cstdio>
namespace cable {
inline namespace v1 {
struct StopRecord {double wide=32,near_=21.8,far=33,high=5.2,way=6,back=-76,lock=10;int floor=civ::Slab,wall=civ::Plaster,frame=civ::Bronze,panes=26;double open=0;};
struct RingHall {
    struct Room {double u0,u1,r0,r1;const char* name;};struct Thing {P lo,hi;const char* name;};struct Light_ {P at;double flux;};
    static constexpr double bulb=.24,flux=20000;                           // each lamp: a frosted ball, lumens
    StopRecord rec;civ::Forest f;int part=0;std::vector<Room> room;std::vector<Thing> thing;std::vector<Light_> lamp;struct Window {bool alongU;double a0,a1,at;};std::vector<Window> window;std::vector<Sitter> people;double turn=0,even=0;
    void make(const StopRecord& q,unsigned seed){
        using namespace civ;rec=q;turn=M_PI/q.panes;Dice d(seed);Build b;const double W=q.wide,H=q.high,in=W-q.way;
        room={{-W,W,q.near_,q.far,"hall"},{-W,-in,q.back,q.near_,"corridor left"},{in,W,q.back,q.near_,"corridor right"},{-in,in,q.back,q.back+q.way,"cross corridor"}};
        const auto solid=[&](double u0,double u1,double y0,double y1,double r0,double r1,int m,const char* name){b.box(u0,u1,y0,y1,r0,r1,m);if(name&&y1>.03&&y0<2.2)thing.push_back({{u0,y0,r0},{u1,y1,r1},name});};
        for(const auto& r:room){b.box(r.u0,r.u1,-.35,0,r.r0,r.r1,q.floor);b.box(r.u0,r.u1,-.9,-.35,r.r0,r.r1,Dark);b.box(r.u0,r.u1,H,H+.5,r.r0,r.r1,q.wall);}
        // A wall with windows along u or r: sill, posts, transom, handrail in front. s: the room's side.
        const auto glazed=[&](bool alongU,double a0,double a1,double at,int s){const auto put=[&](double p0,double p1,double y0,double y1,double t0,double t1,int m,const char* n){const double x0=at+s*std::min(t0,t1),x1=at+s*std::max(t0,t1),l=std::min(x0,x1),h=std::max(x0,x1);if(alongU)solid(p0,p1,y0,y1,l,h,m,n);else solid(l,h,y0,y1,p0,p1,m,n);};
            window.push_back({alongU,a0,a1,at});put(a0,a1,0,.45,-.30,.12,Timber,"sill");put(a0,a1,.45,.49,-.34,.15,q.frame,"sill");put(a0,a1,H-.7,H,-.30,.12,q.wall,nullptr);put(a0,a1,H-.76,H-.7,-.32,.14,q.frame,nullptr);put(a0,a1,3.55,3.65,-.12,.06,q.frame,nullptr);put(a0,a1,1.04,1.09,.20,.25,q.frame,"handrail");
            const int n=std::max(1,int(std::lround((a1-a0)/2.4)));for(int i=0;i<=n;++i){const double p=a0+(a1-a0)*i/n;put(p-.07,p+.07,.45,H-.7,-.26,.10,i%4?q.frame:int(Timber),"post");put(p-.015,p+.015,1.05,1.08,.08,.22,q.frame,"handrail");}};
        if(q.open>0){glazed(true,-W,-q.open,q.far,-1);glazed(true,q.open,W,q.far,-1);}else glazed(true,-W,W,q.far,-1);glazed(true,-in,-3.2,q.near_,1);glazed(true,3.2,in,q.near_,1);
        // Round the door: a strong frame, and the collar that closes the gap to the car.
        for(int e:{-1,1}){const double x=e*2.3;solid(x-.9,x+.9,0,H,q.near_-.3,q.near_+.15,q.wall,"door wall");solid(e*1.42-.07,e*1.42+.07,0,2.62,21.15,q.near_+.22,q.frame,"door frame");}
        b.box(-3.2,3.2,2.62,H,q.near_-.3,q.near_+.15,q.wall);b.box(-1.49,1.49,2.55,2.69,21.15,q.near_+.22,q.frame);b.box(-1.35,1.35,-.35,-.002,21.15,q.near_,Dark);b.box(-1.3,1.3,0,.006,q.near_+.1,q.near_+1.5,Dark);
        for(int e:{-1,1}){const double o=e*W,i=e*in;glazed(false,q.back,q.far,o,-e);glazed(false,q.back+q.way,q.near_,i,e);}
        glazed(true,-W,-q.lock,q.back,1);glazed(true,q.lock,W,q.back,1);glazed(true,-in,in,q.back+q.way,-1);
        // The lock at the bundle: here the way leads on. Closed leaves, a lamp over them.
        b.drum(0,q.back-q.lock+1.2,-34,34,q.lock,q.lock,q.wall);for(double y=-30;y<34;y+=6)b.ring(0,q.back-q.lock+1.2,y,y+.5,q.lock+.25,q.lock+.25,.3,q.frame);thing.push_back({{-q.lock,0,q.back},{q.lock,H,q.back+1.2},"lock wall"});
        {const double r=q.back+1.2;solid(-1.75,-1.5,0,2.9,r-.2,r+.25,q.frame,"lock frame");solid(1.5,1.75,0,2.9,r-.2,r+.25,q.frame,"lock frame");b.box(-1.75,1.75,2.7,2.95,r-.2,r+.25,q.frame);for(int e:{-1,1}){solid(e*.75-.73,e*.75+.73,0,2.7,r-.2,r+.10,Plate,"lock door");b.rod({e*.16,.9,r+.17},{e*.16,1.5,r+.17},.016,q.frame);}}
        // Ribs under the ceiling, benches back to back in the hall's middle, a rail to hold on to between them (nothing weighs anything here).
        for(double u=-W+2.4;u<W;u+=4.8)b.box(u-.09,u+.09,H-.42,H,q.near_,q.far,Timber);for(int e:{-1,1})for(double r=q.back+3;r<q.near_-1;r+=4.8){const double c=e*(W-q.way/2);b.box(c-q.way/2,c+q.way/2,H-.42,H,r-.09,r+.09,Timber);}
        for(int e:{-1,1})for(int k=0;k<3;++k){const double c=e*(8+6.4*k),m=(q.near_+q.far)/2+.6;solid(c-2,c+2,.38,.45,m-.62,m+.62,Timber,"bench");solid(c-2,c+2,.45,.98,m-.05,m+.05,k%2?int(Indigo):int(Rust),"bench");for(int g:{-1,1}){solid(c+g*1.7-.05,c+g*1.7+.05,0,.38,m-.5,m+.5,q.frame,"bench");}b.rod({c-2.1,1.12,m},{c+2.1,1.12,m},.022,q.frame);thing.push_back({{c-2.1,1.09,m-.03},{c+2.1,1.15,m+.03},"rail"});}
        const auto hang=[&](double u,double r){const P p{u,H-.75,r};b.rod({u,H-.5,r},{u,H,r},.02,q.frame);b.drum(u,r,H-.62,H-.55,.22,.22,q.frame);b.put(Oval,p,{bulb,bulb,bulb},civ::Lamp);lamp.push_back({p,flux});};
        for(double u=-28.8;u<30;u+=9.6)for(double r:{q.near_+2.6,q.far-2.6})hang(u,r);for(int e:{-1,1})for(double r=q.back+3;r<q.near_-2;r+=9.6)hang(e*(W-q.way/2),r);for(double u=-19.2;u<20;u+=9.6)hang(u,q.back+q.way/2);
        // Luggage: suitcases and trunks beside the benches and by the lock; each stands where nobody has to walk.
        const auto bag=[&](double u,double r){const double hx=d.of(.24,.40),hz=d.of(.11,.17),h=d.of(.42,.72),a=d.of(-.5,.5);const int m=int(d.of(0,3.99));const int cloth[4]={Rust,Indigo,Olive,Timber};b.loft(.05,.05+h,{u,r,hx,hz,.03},{u,r,hx,hz,.03},cloth[m],a);const double c=std::cos(a),q_=std::sin(a);
            for(double k:{-.55,.55}){const P e{u+k*hx*c,0,r-k*hx*q_};b.loft(.05,.056+h,{e.x,e.z,.022,hz+.006,.004},{e.x,e.z,.022,hz+.006,.004},Dark,a);}b.rod({u-.09*c,h+.12,r+.09*q_},{u+.09*c,h+.12,r-.09*q_},.012,Dark);for(double k:{-.09,.09})b.rod({u+k*c,h+.04,r-k*q_},{u+k*c,h+.12,r-k*q_},.009,Dark);for(int i:{-1,1})for(int j:{-1,1})b.put(Oval,{u+i*(hx-.05)*c+j*(hz-.03)*q_,.028,r-i*(hx-.05)*q_+j*(hz-.03)*c},{.028,.028,.028},Dark);
            const double e=std::hypot(hx,hz);thing.push_back({{u-e,0,r-e},{u+e,h+.14,r+e},"luggage"});};
        const double mid=(q.near_+q.far)/2+.6;for(int e:{-1,1})for(int k=0;k<3;++k){const double c=e*(8+6.4*k);const int n=1+int(d.of(0,2.6));for(int i=0;i<n;++i){const double u_=c+d.of(-.3,.3)+(i-(n-1)/2.)*.95,r_=mid+(d.odds(.5)?1.05:-1.05);bag(u_,r_);}}for(int i=0;i<3;++i)bag(-6.2-i*1.05,q.back+q.way-.75);
        // People: some sit, some talk in twos and threes, some stand at the glass, two come along the corridors.
        const auto person=[&](const char* kind,double u,double r,double a,double y=0){people.push_back({someone(d,kind),P{u,y,r},a});if(y>=0)thing.push_back({{u-.28,0,r-.28},{u+.28,1.8,r+.28},"person"});};
        for(int e:{-1,1})for(int k=0;k<3;++k)for(double g:{-1.35,-.45,.45,1.35})for(int f_:{-1,1})if(d.odds(.34))person("bencher",e*(8+6.4*k)+g,mid+f_*.27,f_>0?0:M_PI);
        for(int i=0;i<6;++i){const double u=(i-2.5)*9.4+d.of(-1,1),r=q.near_+2.6+d.of(-.3,.5),t=d.of(0,6.28);const int n=2+int(d.of(0,1.6));for(int k=0;k<n;++k){const double a=t+6.283*k/n;person(k?"listener":"talker",u+.62*std::sin(a),r+.62*std::cos(a),a+M_PI+d.of(-.2,.2));}}
        for(int i=0;i<7;++i){const double u_=-28+i*9.1+d.of(-1.5,1.5),a_=d.of(-.4,.4);person(i&1?"stander":"listener",u_,q.far-.75,a_);}for(int e:{-1,1})for(int i=0;i<3;++i){const double u_=e*(W-q.way/2+d.of(-1.2,1.2)),r_=q.back+16+i*26+d.of(-4,4);person(i&1?"stander":"walker",u_,r_,i&1?e*M_PI/2:0);}
        // Signs: boards hung from the ceiling, written on both faces: a number and a name to a line. Raised letters of bone on dark wood.
        const auto board=[&](double u,double r,int lines,uint64_t name){const double w=3.4,h=.42*lines+.22,y1=H-.95;b.box(u-w/2,u+w/2,y1-h,y1,r-.04,r+.04,Dark);b.box(u-w/2-.05,u+w/2+.05,y1,y1+.05,r-.07,r+.07,q.frame);b.box(u-w/2-.05,u+w/2+.05,y1-h-.05,y1-h,r-.07,r+.07,q.frame);for(int e:{-1,1})b.rod({u+e*1.3,y1,r},{u+e*1.3,H,r},.014,q.frame);
            // Whoever reads the face towards +r has -u on his right (right = up x forward).
            for(int f_:{-1,1})for(int l=0;l<lines;++l){const auto text=[&](const civ::n2::Text& t,double x0,double high){const auto at=[&](double x,double y){return P{u-f_*(x0+x*high-w/2),y1-.14-.42*l-high+y*high,r+f_*.046};};for(const auto& m:t.marks){if(!m.arc){b.rod(at(m.ax,m.ay),at(m.bx,m.by),.013,Bone);continue;}const int n=std::max(3,int(std::ceil(std::abs(m.sweep)*14)));for(int i=0;i<n;++i){const auto on=[&](double k){const double a=6.283185307*(m.by+m.sweep*k/n);return at(m.ax+m.bx*std::cos(a),m.ay+m.bx*std::sin(a));};b.rod(on(i),on(i+1),.013,Bone);}}};
                text(civ::n2::writeNumber(uint32_t(3+7*l+name%5)),.18,.27);const auto t=civ::n2::writeFrames(civ::n2::invent(name*31+uint64_t(l)));text(t,.95,std::min(.27,2.3/std::max(.1,double(t.w))));}};
        board(0,q.near_+3.4,3,uint64_t(seed)*7+1);for(int e:{-1,1})board(e*(W-q.way/2),q.near_-6,1,uint64_t(seed)*7+3+uint64_t(e+1));board(0,q.back+3.2,2,uint64_t(seed)*7+9);
        {   const double T=H+.5;const auto lies=[&](P a_,P b_,double r,int m){b.rod(a_,b_,r,m);};
            for(const auto& r:room){const bool hall_=r.r1>q.near_+1;const double o=.75,u0=r.u0-(hall_||r.u0<-in-1?o:-.01),u1=r.u1+(hall_||r.u1>in+1?o:-.01),r0=r.r0-(r.r0<q.back+1?o:0),r1=r.r1+(hall_?o:0);
                b.box(u0,u1,T,T+.16,r0,r1,Plate);
                const auto edge=[&](double a0,double a1,double c0,double c1){b.box(a0,a1,T-.42,T+.34,c0,c1,q.frame);b.box(a0-.03,a1+.03,T+.34,T+.40,c0-.03,c1+.03,Dark);};
                if(hall_)edge(u0,u1,r1-.10,r1);if(r.r0<q.back+1)edge(u0,u1,r0,r0+.10);if(hall_||r.u0<-in-1)edge(u0,u0+.10,r0,r1);if(hall_||r.u1>in+1)edge(u1-.10,u1,r0,r1);
                // Plant on the roof, one kind after another; never where the car's rails run.
                const bool along=r.r1-r.r0>r.u1-r.u0;const double len=along?r.r1-r.r0:r.u1-r.u0,c=along?(r.u0+r.u1)/2:(r.r0+r.r1)/2;for(double k=4+d.of(0,3);k<len-4;k+=d.of(5,11)){const double at=(along?r.r0:r.u0)+k,x=along?c+d.of(-.9,.9):at,z=along?at:c+d.of(-1.6,1.6);const int kind=int(d.of(0,3.99));
                    if(kind==0){b.box(x-1.1,x+1.1,T+.35,T+1.55,z-.8,z+.8,Plate);for(int e=0;e<5;++e)b.box(x-1.14,x+1.14,T+.55+.17*e,T+.62+.17*e,z-.84,z+.84,Dark);for(int e:{-1,1})b.box(x+e*.9-.08,x+e*.9+.08,T,T+.35,z-.7,z+.7,Dark);}
                    else if(kind==1){b.drum(x,z,T,T+1.1,.42,.42,Copper);b.drum(x,z,T+1.1,T+1.25,.62,.5,Dark);}
                    else if(kind==2){for(int e=0;e<3;++e)b.drum(x-.7+.7*e,z,T+.1,T+1.9,.28,.28,e==1?int(Rust):int(Plate));b.box(x-1.1,x+1.1,T+.9,T+.98,z-.33,z+.33,Dark);}
                    else{lies({x,T,z},{x,T+3.4,z},.05,Dark);lies({x-.6,T+2.9,z},{x+.6,T+2.9,z},.025,Dark);lies({x-.4,T+3.2,z},{x+.4,T+3.2,z},.025,Dark);}}
                for(int e:{-1,1}){const double s_=c+e*(along?2.35:2.9);if(along){b.box(s_-.22,s_+.22,T+.28,T+.34,r.r0,r.r1,Dark);for(int g=0;g<3;++g)lies({s_-.13+.13*g,T+.41,r.r0},{s_-.13+.13*g,T+.41,r.r1},.055,g==1?int(Rust):int(Dark));}}}
            // A girder: two chords, posts, one diagonal in each bay, cross beams between its two sides.
            const auto girder=[&](bool along,double c,double half,double a0,double a1,double low){const auto at=[&](double k,double y,double s_){return along?P{c+s_,y,k}:P{k,y,c+s_};};const int n=std::max(2,int(std::lround((a1-a0)/5.5)));for(int e:{-1,1}){lies(at(a0,-1.05,e*half),at(a1,-1.05,e*half),.22,Dark);lies(at(a0,low,e*half),at(a1,low,e*half),.20,q.frame);for(int i=0;i<=n;++i){const double k=a0+(a1-a0)*i/n;lies(at(k,-1.05,e*half),at(k,low,e*half),.11,Dark);if(i<n){const double k1=a0+(a1-a0)*(i+1)/n;lies(at(k,i&1?low:-1.05,e*half),at(k1,i&1?-1.05:low,e*half),.085,Dark);}}}
                for(int i=0;i<=n;++i){const double k=a0+(a1-a0)*i/n;lies(at(k,low,-half),at(k,low,half),.10,Dark);if(i<n)lies(at(k,-1.05,-half),at(a0+(a1-a0)*(i+1)/n,-1.05,half),.07,Dark);}};
            for(int e:{-1,1})girder(true,e*(W-q.way/2),q.way/2-.6,q.back,q.near_,-5.6);girder(false,(q.near_+q.far)/2,(q.far-q.near_)/2-1.1,-W+.4,W-.4,-4.4);
            // Struts from the girders' front ends back and down to the bundle, and a cross beam where they meet.
            for(int e:{-1,1})for(int g:{-1,1}){const double x=e*(W-q.way/2)+g*(q.way/2-.6);lies({x,-5.6,q.near_-2},{x,-30,q.back+2},.34,Dark);lies({x,-5.6,q.near_-38},{x,-30,q.back+2},.20,q.frame);lies({x,-5.6,q.back+1},{x,-30,q.back+2},.24,Dark);}
            for(double y:{-30.,-12.})lies({-W+.6,y,q.back+2},{W-.6,y,q.back+2},.30,Dark);
            // The service gallery hangs in the girder under the hall and turns down one corridor: grating, rail, ladder, a store of drums.
            b.box(-W+1,W-1,-3.42,-3.34,q.far-2.9,q.far-1.5,Dark);for(double y:{-2.85,-2.35})lies({-W+1,y,q.far-1.45},{W-1,y,q.far-1.45},.028,q.frame);for(double u=-W+1;u<W;u+=2.6)lies({u,-3.4,q.far-1.45},{u,-2.35,q.far-1.45},.025,q.frame);
            b.box(W-q.way+.8,W-q.way+2.1,-4.52,-4.44,q.back+1,q.near_+2,Dark);for(double y:{-3.95,-3.45})lies({W-q.way+.75,y,q.back+1},{W-q.way+.75,y,q.near_+2},.028,q.frame);for(double r=q.back+1;r<q.near_+2;r+=2.6)lies({W-q.way+.75,-4.5,r},{W-q.way+.75,-3.45,r},.025,q.frame);
            for(int e:{-1,1}){for(double y=-3.3;y<-.9;y+=.32)lies({e*20.-.2,y,q.far-2.95},{e*20.+.2,y,q.far-2.95},.015,q.frame);for(int g:{-1,1})lies({e*20.+g*.2,-3.4,q.far-2.95},{e*20.+g*.2,-.9,q.far-2.95},.022,q.frame);}
            for(int i=0;i<9;++i){const double u=d.of(-W+3,W-3);b.drum(u,q.far-2.55,-3.34,-2.55,.27,.27,i%3?int(Rust):int(Indigo));}
            // Pipes under the floor and the cables that feed the hall, hanging in two bows to the bundle.
            for(int g=0;g<4;++g){const double x=-W+1.5+.75*g;lies({x,-1.45,q.back},{x,-1.45,q.far-3},.10+.05*(g&1),g==1?int(Copper):g==2?int(Rust):int(Plate));lies({-W+1.5,-1.75-.32*g,q.near_+2+.5*g},{W-1.5,-1.75-.32*g,q.near_+2+.5*g},.09+.04*(g&1),g==2?int(Copper):int(Dark));}
            for(int e:{-1,1})for(int g=0;g<3;++g){P was{e*(W-1.2-.5*g),-1.2,q.near_-6};for(int k=1;k<=14;++k){const double t=k/14.;const P now{e*(W-1.2-.5*g),-1.2-24*t-(7+1.6*g)*std::sin(M_PI*t),q.near_-6+(q.back+4-q.near_+6)*t};lies(was,now,.07,Dark);was=now;}}
        }
        double area=0,all=0;for(const auto& r:room)area+=(r.u1-r.u0)*(r.r1-r.r0);for(const auto& l:lamp)all+=l.flux;even=all/area*.45*.5;      // lux that has bounced at least once: mean reflectance .45, half of it lost through the windows. ASSUMED, not traced
        part=f.add(b.take());
    }
    P into(P v)const{const double c=std::cos(turn),s=std::sin(turn);return {v.x*c-v.z*s,v.y,v.x*s+v.z*c};}      // car's axes -> own (and for directions)
    P out(P v)const{const double c=std::cos(turn),s=std::sin(turn);return {v.x*c+v.z*s,v.y,v.z*c-v.x*s};}
    bool indoors(P p)const{if(p.y<-.02||p.y>rec.high+.02)return false;for(const auto& r:room)if(p.x>r.u0-.4&&p.x<r.u1+.4&&p.z>r.r0-.4&&p.z<r.r1+.4)return true;return false;}
    bool trace(P o,P d,double far,civ::Found& h,bool any=false)const{      // a box first: most rays never come near
        const double lo[3]={-rec.wide-1,-38,rec.back-2*rec.lock},hi[3]={rec.wide+1,35,rec.far+1},a[3]={o.x,o.y,o.z},b[3]={d.x,d.y,d.z};double p=0,q=far;for(int k=0;k<3;++k){const double i=1/(std::abs(b[k])<1e-12?1e-12:b[k]);double s=(lo[k]-a[k])*i,t=(hi[k]-a[k])*i;if(s>t)std::swap(s,t);p=std::max(p,s);q=std::min(q,t);}if(p>q)return false;h.t=far;return f.trace(part,o,d,1e-3,h,any);}
    // The nearest thing, with its surface: solids in the car's own indoor finish (dry, clean, worn where hands reach), then people.
    struct Near {double t=1e30;P flat{0,1,0};civ::Surface s;P glow{0,0,0};bool person=false;};
    static double hash(int a,int b,int c){return civ::skin::rnd(a+4096,b+4096,c);}
    void flags(civ::Surface& s,P p,double px)const{
        constexpr double deep=.62;const bool long_=p.z<rec.near_&&std::abs(p.x)>rec.wide-rec.way;const double x=long_?p.z:p.x,z=long_?p.x:p.z;const int row=int(std::floor(z/deep));const double shift=1.7*hash(row,3,71);const auto edge=[&](int i){return .9*(i+.52*(hash(i,row,73)-.5));};
        int i=int(std::floor((x+shift)/.9+.5));while(edge(i)>x+shift)--i;while(edge(i+1)<=x+shift)++i;const double fine=std::clamp(1.6-px/.35,0.,1.),joint=std::min({x+shift-edge(i),edge(i+1)-x-shift,z-row*deep,(row+1)*deep-z}),gap=std::clamp((.0045+px/2-joint)/std::max(px,1e-4),0.,1.)*std::min(1.,.009/std::max(px,.009));
        static const P stone[4]={{.335,.315,.28},{.30,.29,.265},{.355,.33,.285},{.31,.285,.25}};const P mean{.325,.305,.27};const double tone=1+.20*(hash(i,row,79)-.5)*fine;P c=mean*(1-fine)+stone[int(hash(i,row,83)*3.999)]*fine;c=c*tone;
        const auto grain=[&](double w,int salt){const double u=x/w,v=z/w,a=std::floor(u),b=std::floor(v),f=u-a,g=v-b,F=f*f*(3-2*f),G=g*g*(3-2*g);const auto q=[&](int e,int k){return hash(int(a)+e+i*7,int(b)+k,salt);};return (q(0,0)*(1-F)+q(1,0)*F)*(1-G)+(q(0,1)*(1-F)+q(1,1)*F)*G;};
        if(px<.12)c=c*(1+.22*(grain(.16,91)-.5)*std::clamp(1.5-px/.08,0.,1.)+.16*(grain(.031,93)-.5)*std::clamp(1.5-px/.016,0.,1.));
        const auto over=[&](double w,int salt){const double u=x/w,v=z/w,a=std::floor(u),b=std::floor(v),f=u-a,g=v-b,F=f*f*(3-2*f),G=g*g*(3-2*g);const auto q=[&](int e,int k){return hash(int(a)+e,int(b)+k,salt);};return (q(0,0)*(1-F)+q(1,0)*F)*(1-G)+(q(0,1)*(1-F)+q(1,1)*F)*G;};
        // Where feet go: from the car's door across the hall, along both benches, down the corridors, to the lock. There the stone is polished and a little darker with a pale scuffed edge; under benches and along walls dust stays.
        const double mid=(rec.near_+rec.far)/2+.6,fan=std::exp(-std::pow(p.x/(1.6+.25*std::max(0.,p.z-rec.near_)),2))*(p.z>rec.near_-1?1.:0.),walk=p.z>rec.near_?std::max(std::exp(-std::pow((p.z-rec.near_-2.6)/1.5,2)),.7*std::exp(-std::pow((p.z-rec.far+2.2)/1.2,2))):std::max(std::exp(-std::pow((std::abs(p.x)-rec.wide+rec.way/2)/1.5,2)),p.z<rec.back+rec.way?std::exp(-std::pow((p.z-rec.back-rec.way/2)/1.4,2)):0.);
        double seat=0;for(int e:{-1,1})for(int k=0;k<3;++k){const double dx=std::max(0.,std::abs(p.x-e*(8+6.4*k))-1.8),dz=std::abs(std::abs(p.z-mid)-1.05);seat=std::max(seat,std::exp(-dx*dx/.3-dz*dz/.12));}
        const double use=std::clamp(std::max({fan,.75*walk,seat})*(.55+.9*over(1.3,97)),0.,1.),wall_=std::min({rec.wide-std::abs(p.x),rec.far-p.z,p.z-rec.back}),dust=std::exp(-std::max(0.,wall_)/.35)*.5+.12*over(.6,99);
        c=c*(1-.20*use)*(1-.35*dust);c=c*(1-.62*gap);s.colour=c;s.flat=s.normal=P{0,1,0};s.rough=std::clamp(.62-.30*use+.2*gap,.2,.9);s.metal=0;}
    civ::Surface skin(const civ::Found& h,double px)const{using namespace civ;const P n=h.ln.unit();const Solid& q=*h.what;civ::Surface s;const civ::Weather air{.32,0,.55,.10,{.4,.36,.3}};
        if(q.mat==Timber&&q.kind!=Cylinder&&std::min({q.h.x,q.h.y,q.h.z})<.5)s=wood::surface(q,h.local,n,px,h.key,air,{.6,0,0});else if(q.mat==Bronze||q.mat==Dark||q.mat==Plate||q.mat==Copper)s=metal::surface(q,h.local,n,px,h.key,air,{metal::Auto,{-1,0,0},.7,0,0});else s=wall::surface(q.mat,h.local,n,px,h.key,air);
        if(q.mat==Slab&&n.y>.9&&h.local.y>-.1)flags(s,h.local,px);
        if(!(s.normal.size()>.5))s.normal=n;if(!(s.flat.size()>.5))s.flat=n;s.colour=Car::tidy(s.colour);return s;}
    bool nearest(P o,P d,double far,double pixel,Near& r)const{civ::Found h;bool got=trace(o,d,far,h);double t=got?h.t:far;const Sitter* who=nullptr;civcity::FormHit g,best;
        if(indoors(o)||got||far<400||true)for(const auto& q:people){const P c=q.at-o;const double k=c.dot(d),off=c.dot(c)-k*k;if(k<-2||k>t+2||off>4.5)continue;const P O=Car::into(q,o-q.at),D_=Car::into(q,d);if(q.form->trace(O,D_,1e-3,t,pixel,g)&&g.t<t){t=g.t;best=g;who=&q;}}
        if(who){r.t=t;r.person=true;r.flat=Car::out(*who,best.flat);r.s.flat=r.flat;r.s.normal=Car::out(*who,best.normal);r.s.colour=best.colour;r.s.rough=best.rough;r.s.metal=best.metal;r.glow=best.glow;return true;}
        if(!got)return false;r.t=h.t;r.flat=h.n;const double foot=std::max(2e-4,pixel*h.t/std::max(.2,std::abs(h.n.dot(d))));r.s=skin(h,foot);if(h.mat==civ::Lamp){r.s.colour={.6,.6,.6};r.glow=P{1.,.93,.82}*(flux/(4*M_PI*bulb*bulb*250));}return true;}
    bool blocked(P o,P d,double far,double seen)const{civ::Found h;if(trace(o,d,far,h,true))return true;for(const auto& q:people){const P c=q.at+P{0,.9,0}-o;const double k=c.dot(d);if(k<-1||k>far+1||c.dot(c)-k*k>1.3)continue;if(q.form->blocks(Car::into(q,o-q.at),Car::into(q,d),1e-3,far,seen))return true;}return false;}      // seen: width in metres in which the eye sees the point asked for
    // First pane of glass on the way: distance and its normal towards the eye.
    bool glass(P o,P d,double from,double far,double& t,P& n)const{bool hit=false;t=far;for(const auto& w:window){const double e=w.alongU?d.z:d.x,k=(w.at-(w.alongU?o.z:o.x))/(std::abs(e)<1e-12?1e-12:e);if(k<=from||k>=t)continue;const P p=o+d*k;const double a=w.alongU?p.x:p.z;if(a<w.a0||a>w.a1||p.y<.49||p.y>rec.high-.76)continue;t=k;n=w.alongU?P{0,0,e>0?-1.:1.}:P{e>0?-1.:1.,0,0};hit=true;}return hit;}
    // What the glass shows of the room: one ray, its surface under the lamps.
    P mirrored(P o,P d,double pixel)const{Near r;if(!nearest(o,d,200,pixel*3,r))return {0,0,0};const P p=o+d*r.t+r.flat*.02,l=lamps(p,r.s.normal,pixel*3*r.t);return {r.s.colour.x*l.x+r.glow.x,r.s.colour.y*l.y+r.glow.y,r.s.colour.z*l.z+r.glow.z};}
    // Share of the light from all round that still arrives between things standing close: sixteen looks, spread as such light falls in; what stands there gives back a part of it.
    double open(P p,P n)const{const P u=n.cross(std::abs(n.y)<.9?P{0,1,0}:P{1,0,0}).unit(),v=n.cross(u);double all=0;constexpr int many=16;const Sitter* near_[24];int m=0;for(const auto& q:people){const P c=q.at+P{0,.9,0}-p;if(c.dot(c)<9&&m<24)near_[m++]=&q;}
        for(int k=0;k<many;++k){const double a=2.399963*k+.2,z=std::sqrt(1-(k+.5)/many),l=std::sqrt(1-z*z);const P d=(u*(l*std::cos(a))+v*(l*std::sin(a))+n*z).unit();civ::Found h;double t=trace(p,d,2.,h)?h.t:2.;
            for(int i=0;i<m;++i){const Sitter& q=*near_[i];civcity::FormHit g;if(q.form->trace(Car::into(q,p-q.at),Car::into(q,d),1e-3,t,.4,g)&&g.t<t)t=g.t;}all+=t<.02?.12:.30*std::min(1.,.4+t/2)+.70*t*t/4;}return all/many;}
    P lamps(P p,P n,double seen)const{P e=direct(p,n,seen);if(indoors(p))e=e+P{1.,.93,.82}*(even*open(p,n)/250);return e;}
    P direct(P p,P n,double seen)const{double e=0;for(const auto& l:lamp){const P g=l.at-p;const double r2=g.dot(g),r=std::sqrt(r2),c=n.dot(g)/r;if(c<=0||r2>900||r<.3)continue;const double w=l.flux/(4*M_PI*r2)*c;if(w<.4)continue;if(!blocked(p,g*(1/r),r-.26,seen))e+=w;}return P{1.,.93,.82}*(e/250);}      // the car's own scale: 250 lux of a lamp = 1
};
}
}
