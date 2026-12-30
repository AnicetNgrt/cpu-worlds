#pragma once
// BOW CITY (Vesper). Frame: y above the ground at the middle; the lava comes down the slope from `up` (direction measured in the record).
// A wedge of cast slag as long as a harbour mole stands in the flow and splits it. The town lies in its shelter, on terraces that step down
// with the land. Every generation has shut off a piece of the cooled flow behind the last quay: the farther from the prow, the younger.
// Local frame of all parts: x downstream from the prow's tip, z across; b.at / b.yaw turn it into the site.
#include "wheel.hpp"
#include "civ/works/plume.hpp"
#include <array>
#include "crust.hpp"
#include "lavahouse.hpp"
namespace civ::rock {
struct BowCity:BowPlan {
    HouseKit& kit;unsigned seed;Build b;int houses=0,ages=0;double open;struct Step {double x0,x1,y;};std::vector<Step> step;
    BowCity(HouseKit& k,Record r,unsigned s):BowPlan(std::move(r),s),kit(k),seed(s){
        open=0;
        b.at={-cx*L*.42,0,-cz*L*.42};b.yaw=yaw;prow();terraces();flank();wake();
        for(size_t i=0;i<step.size();++i){const P q=b.at+b.turn({(step[i].x0+step[i].x1)/2,step[i].y,0});std::fprintf(stderr,"rock: street %zu at %.0f %.0f %.0f, the town looks to %.2f %.2f\n",i,q.x,q.y,q.z,cx,cz);}
        b.at={};b.yaw=0;
    }
    std::vector<Copy> copies(){std::vector<Copy> r=packed(kit,b);std::fprintf(stderr,"rock: bow city %u, %.0f m long, %.0f m wide, %d generations, %d houses, %zu pieces\n",seed,L,2*W,ages,houses,r.size());return r;}
    // A piece of wall from p to q, thick at the foot, leaning in; blocks with open joints, a rounded crown.
    void wall(P p,P q,double low,double high,double foot,double crown,int m){
        const P t{q.x-p.x,0,q.z-p.z};const double l=t.size();if(l<1)return;const P at=b.at;const double turn=b.yaw;const P mid=(p+q)*.5;b.at=at+b.turn({mid.x,0,mid.z});b.yaw=turn+std::atan2(-t.z,t.x);
        b.loft(low,high,{0,0,l/2+.4,foot,.5},{0,0,l/2+.1,crown,.5},m);b.box(-l/2-.2,l/2+.2,high-.2,high+1.1,-crown-.6,crown+.6,Granite);
        for(double y=low+7;y<high-3;y+=7){const double f=(y-low)/(high-low),w=foot+(crown-foot)*f;b.box(-l/2,l/2,y,y+.5,-w-.25,w+.25,Dark);}
        b.at=at;b.yaw=turn;
    }
    // The wall is as thick as a house, so people live in it: windows in rows under the crown, galleries on corbels with awnings against the glow, houses that have grown out of the stone and look
    // over the top, a stair that climbs outside, cranes. Quarters of it are dense, others stay bare rock and masonry; nothing within reach of a high flow.
    void alive(LavaHouses& v,P p,P q,double low,double high,double foot,double head,int e,double t,int shell,int& stair){
        const P s_{q.x-p.x,0,q.z-p.z};const double hl=s_.size()/2;if(hl<4)return;const P at=b.at,mid=(p+q)*.5;const double turn=b.yaw,sure=std::max(land(p.x,p.z),land(q.x,q.z))+13,full=std::clamp(.25+2.6*(noise3(mid.x/62,e*3.7+shell*9,.7,seed+5)-.36),.06,1.);
        b.at=at+b.turn({mid.x,0,mid.z});b.yaw=turn+std::atan2(-s_.z,s_.x)+(e>0?M_PI:0);const auto thick=[&](double y){return foot+(head-foot)*std::clamp((y-low)/(high-low),0.,1.);};
        for(int r=0;r<5;++r){const double y=high-3.2-4.1*r;if(y<sure)break;for(double x:{-hl*.68,-hl*.2,hl*.27,hl*.72})if(d.odds(full*(.80-.11*r)))v.window(x+d.of(-.3,.3),y,-thick(y)-.12,d.of(.34,.75),d.of(.5,.85),3.2);
            if(d.odds(full*.55)){const double f=y-1.5,z=-thick(f);b.box(-hl,hl,f-.28,f,z-2.1,z+.3,Slab);for(double x=-hl+.6;x<hl;x+=2.6){b.loft(f-1.7,f-.25,{x,z-.05,.2,.2,.05},{x,z-.9,.2,1.0,.05},Granite);b.rod({x,f,z-2.0},{x,f+1.05,z-2.0},.035,Dark);}b.rod({-hl,f+1.05,z-2.0},{hl,f+1.05,z-2.0},.035,Dark);const double x=d.of(-.6,.6)*hl;b.box(x-.55,x+.55,f,f+2.2,z-.1,z+.2,Timber);Houses2::hood(b,{x+1.1,f+2.4,z-.45},.12);
                if(d.odds(.7)){const double a=d.of(-.5,.2)*hl,l=d.of(2,4);Solid& o=b.put(Box,{a+l/2,f+2.75,z-1.2},{l,.02,1.25},d.odds(.5)?Cloth:SheetBare);const P u=b.turn({0,.95,.312}),w=b.turn({0,-.312,.95});o.v=u;o.w=w;o.u=u.cross(w);}}}
        if(shell==0&&high-sure>9&&d.odds(.18+.62*full)){const double y=std::max(sure,high-d.of(6,15)),z=-thick(y)-1.4;const int f=std::clamp(int((high-y)/3.5+d.of(1.2,3.6)),2,7);const double w=std::min(2*hl-.6,d.of(7,13)),x=d.of(-.5,.5)*(2*hl-w);b.loft(y-8.5,y-.3,{x,z+3.4,w*.28,.7,.3},{x,z+.6,w*.5,4.3,.3},Granite);const P o=b.at+b.turn({x,y,z});v.house(o,b.yaw,w,8.6,f,false);++houses;Houses2::hood(b,{x+w*.3,y+2.9,z-5.0},.12);}
        if(shell==0&&d.odds(.11)){const double y=high+1.0;for(int o:{-1,1}){b.box(o*.8-.2,o*.8+.2,y,y+.7,-thick(high)-9,5,Rust);b.rod({o*.8,y+.3,-thick(high)-7},{o*.8,y+5,0},.07,Dark);}b.box(-1.3,1.3,y,y+5.2,-.9,1.6,SheetOchre);const double drop=d.of(8,std::max(9.,(high-sure)*.9));b.rod({0,y,-thick(high)-8.2},{0,y-drop,-thick(high)-8.2},.05,Dark);b.box(-1.1,1.1,y-drop-1.5,y-drop,-thick(high)-9.2,-thick(high)-7.2,Timber);}
        if(shell==0&&stair==0&&t>.25&&d.odds(.22)&&high-sure>12){stair=7;const double fall=2*hl*.62;double y=high;for(int f=0;y-fall>sure-4&&f<6;++f){const int o=f%2?1:-1;const int n=int(fall/.18);for(int i=0;i<n;++i){const double x=o*(-hl+.6+(2*hl-1.2)*(i+.5)/n),yy=y-fall*(i+1)/n,z=-thick(yy);b.box(x-(hl-.6)/n-.01,x+(hl-.6)/n+.01,yy-.35,yy,z-1.6,z+.3,Slab);if(i%8==0){b.rod({x,yy,z-1.5},{x,yy+1.0,z-1.5},.035,Dark);b.box(x-.12,x+.12,yy-1.1,yy-.3,z-1.2,z+.2,Granite);}}y-=fall;const double z=-thick(y);b.box(o*hl*.98-1.2,o*hl*.98+1.2,y-.35,y,z-1.9,z+.3,Slab);Houses2::hood(b,{o*hl*.95,y+2.7,z-.5},.12);}}
        else if(shell==0&&stair>0)--stair;
        if(shell==0)Houses2::hood(b,{d.of(-.5,.5)*hl,high+3.6,-head*.6},.16);b.rod({0,high+1,-head*.6},{0,high+3.6,-head*.6},.05,Dark);      // lamps along the walk on the crown
        b.at=at;b.yaw=turn;
    }
    // The prow: three shells, one before the other. The flow eats the outermost; when it is thin, a new one is cast in front.
    void prow(){
        for(int k=0;k<3;++k)for(int e:{-1,1}){
            const double off=k*d.of(12,15),end=L*(.60-.10*k);const int n=int(end/15);P last{off,0,0};LavaHouses nests{kit,b,d};int stair=0;
            double more=0,crown=0;int left=0,m=Quarry;                                       // built and mended in lengths, by different hands: other stone, other height, here and there a buttress
            for(int i=1;i<=n;++i){const bool fresh=left--<=0;if(fresh){left=1+int(d.of(0,3.99));more=d.of(-6,5)*std::min(1.,i/3.);m=d.odds(.45)?Quarry:d.odds(.5)?Granite:d.odds(.6)?Ashlar:Brick;}const double x=off+end*i/n;const P now{x,0,e*std::max(0.,wide(x)-off*.75)};const double t=double(i)/n,low=std::min(land(last.x,last.z),land(now.x,now.z))-12,want=std::max(land(last.x,last.z),land(now.x,now.z))+(64-15*k)*(1-.68*std::pow(t,.8))+k*7+more+d.of(-.7,.7),was=crown;if(fresh||i==1)crown=want;const double top=crown;      // one length keeps its level; where the next begins lower, a round bastion takes the step
                if(k==0&&fresh&&i>2){const double r=d.of(4.2,6.4),up=std::max(was,crown)+d.of(2.5,6),z=last.z;b.loft(low,up,{last.x,z,r*1.35,r*1.35,r*1.34},{last.x,z,r,r,r*.99},d.odds(.6)?Granite:m);b.ring(last.x,z,up-2.6,up-1.7,r+.35,r+.35,.7,Dark);b.ring(last.x,z,up,up+1.3,r+.5,r+.5,1.0,Granite);for(int q=0;q<3;++q){const double a=(e>0?1:-1)*(.5+q*1.07);b.box(last.x+(r+.12)*std::cos(a)-.28,last.x+(r+.12)*std::cos(a)+.28,up-8.5,up-6.2,z+(r+.12)*std::sin(a)-.28,z+(r+.12)*std::sin(a)+.28,Dark);}b.rod({last.x,up-.2,z},{last.x,up+4.2,z},.09,Dark);Houses2::hood(b,{last.x,up+4.1,z},.22);}
                if(!(k==0&&i>2&&d.odds(.07))){const double foot=(k?3.4:5.6)*d.of(.9,1.25),head=(k?2.0:2.8)*d.of(.85,1.2);wall(last,now,low,top,foot,head,m);if(k<2&&i>2)alive(nests,last,now,low,top,foot,head,e,double(i)/n,k,stair);if(k==0&&d.odds(.30)){const double z=now.z+e*4.5;b.loft(low,top-d.of(8,18),{x,z,3.2,6.5,.6},{x,z-e*3.5,2.2,2.0,.4},d.odds(.5)?Granite:Quarry);}}last=now;}
        }
        const double y=land(0,0);b.loft(y-14,y+76,{9,0,13,8,5},{15,0,5,3.4,3},Granite);b.loft(y+76,y+81,{15,0,6.2,4.6,4},{15,0,6.2,4.6,4},Rust);for(int e:{-1,1})Houses2::hood(b,{15,y+75,e*6.},.4);      // the watch on the stem
    }
    // Behind the prow: one terrace per generation, each on what the flow left there; retaining vaults face downstream.
    void terraces(){
        LavaHouses town{kit,b,d};double x=L*.17;while(x<L*.97){
            const double l=d.of(38,60)*(1+.25*x/L),x1=std::min(L*.98,x+l);double y=-1e9;for(double z:{-.6,0.,.6})y=std::max(y,land((x+x1)/2,z*wide((x+x1)/2)));y+=d.of(2,5)+24*std::pow(std::max(0.,1-x/(.72*L)),1.25);step.push_back({x,x1,y});const int age=ages++;const double w=std::min(wide(x+3),wide(x1-3))-11;x=x1;if(w<12)continue;
            const double x0=step.back().x0;double low=1e9;for(double a:{x0,x1})for(double z:{-1.,0.,1.})low=std::min(low,land(a,z*w));low-=6;const double cut0=w*d.of(0,.05+.045*age),cut1=w*d.of(0,.05+.045*age);          // younger terraces fill less of the width, unevenly
            const double za=-w+cut0,zb=w-cut1;b.box(x0,x1+1,low,y-.35,za,zb,age%2?Quarry:Ashlar);b.box(x0,x1+1.4,y-.35,y,za-.4,zb+.4,Slab);
            const int n=std::max(3,int((zb-za)/12));const double q=(zb-za)/n;for(int i=0;i<n;++i){const double z=za+q*(i+.5);if(y-low>9)b.arch(x1+3.2,z,low,y-.4,q/2+.05,2.4,q/2-1.4,std::min(q*.6,y-low-4),Kit::Round,age%3==1?Brick:Ashlar,M_PI/2);}
            if(age%2==0){const double t=d.of(24,40);const P p=b.at+b.turn({x0+8.6+2.7,y,(d.odds(.5)?1:-1)*d.of(.2,.5)*w});town.tower(p,b.yaw,t,3.3);}const double lane=5.4;                                                         // two or three rows along the contour, doors to a lane
            for(double a=x0+6;a<x1-7;a+=2*9.5+lane){
                for(int side:{0,1}){const double c=a+(side?9.5+lane:0)+4.2;if(c>x1-4)break;for(double z=za+2;z<zb-5;){const double v=std::min(d.of(6,13),zb-1-z);if(v<5)break;const double mid=z+v/2;z+=v+(d.odds(.12)?2.6:.1);if(std::abs(mid)<4||!d.odds(.88-.03*age))continue;
                    const P p=b.at+b.turn({c,y,mid});town.house(p,b.yaw+(side?M_PI/2:-M_PI/2),v-.12,8.6,std::clamp(int(1+d.of(0,1.2)+3.4*std::max(0.,noise3(c/48,mid/48,2.5,seed+91)*2-.7)*(1.15-.07*age)),1,5),std::abs(mid)>w*.8);++houses;}}
                for(double z=za+8;z<zb;z+=d.of(17,24)){const double c=a+8.6+lane/2;b.rod({c,y,z},{c,y+4.4,z},.07,Dark);b.rod({c,y+4.35,z},{c+1,y+4.6,z},.04,Dark);Houses2::hood(b,{c+1,y+4.2,z},.18);}
            }
            if(step.size()>1){const Step& p=step[step.size()-2];const double drop=p.y-y;const int s=std::max(1,int(std::abs(drop)/.17));for(int i=0;i<s;++i)b.box(x0+i*.3-.02,x0+i*.3+.34,std::min(y,p.y)-1,p.y-drop*(i+1)/s,-3,3,Slab);}      // the main stair down the middle
            for(double z=za;z<zb-1;z+=6){const double k=std::min(6.,zb-z);b.place(kit.lib.rail,{x1+1.2,y,z+k},M_PI/2,k/6,1,1);}
        }
    }
    // Along the sides: tap houses that let a little of the flow in through a gate, casting floors, tall chimneys, and quays for what is cast.
    void flank(){for(int e:{-1,1}){const int n=3+int(d.of(0,2.6));for(int i=0;i<n;++i){const double x=L*(.30+.40*(i+d.of(.2,.8))/n),z=e*(wide(x)-9);works(x,z,land(x,z)+3,e);}}}
    double ground(double x,double z)const{double age;return land(x,z)+std::max(0.,bowThick(*this,x,z,seed*37+11,age));}
    // The quiet lane behind the town, where the flow has closed again and cooled: the road out, a landing place, works, and the fields where slag is cast in slabs.
    void wake(){
        const double w=wide(L)*.8;const auto lamp=[&](double x,double y,double z){b.rod({x,y-.5,z},{x,y+4.2,z},.08,Dark);Houses2::hood(b,{x,y+4.1,z},.2);};
        std::vector<std::array<double,2>> road;double way0=1e9,way1=-1e9,wayZ=0;double was=step.back().y;int k=0;for(double x=step.back().x1+1;x<L*1.52;x+=5){double y=std::max({ground(x,-4),ground(x+5,-4),ground(x,4),ground(x+5,4),ground(x+2.5,0)})+.5;y=std::max(y,was-.8);b.box(x,x+5.1,std::min(y,ground(x,0))-3,y,-4.2,4.2,Quarry);b.box(x,x+5.1,y-.02,y+.10,-3.6,3.6,Slab);road.push_back({x,y+.10});if(was-y>.2)for(int i=1;i<4;++i)b.box(x-.4+i*.4,x+i*.4+.05,y,was-(was-y)*i/4,-3.6,3.6,Slab);for(int e:{-1,1})if(x<L*1.1||d.odds(.5))b.box(x,x+5.1,y,y+.8,e*4.0-.25,e*4.0+.25,Granite);if(k++%4==1)lamp(x+2,y,k%8<4?4.6:-4.6);was=y;}
        {const double x=L*1.30,z=w*.52,R=21;double y=-1e9,lo=1e9;for(int i=0;i<12;++i)for(double q:{.5,1.}){const double h=ground(x+R*q*std::cos(i*M_PI/6),z+R*q*std::sin(i*M_PI/6));y=std::max(y,h);lo=std::min(lo,h);}y+=1.2;for(const auto& e:road)if(e[0]<=x-16&&e[0]>x-22)y=std::max(y,e[1]+.4);                     // the landing place
            b.drum(x,z,lo-3,y-.3,R+1.2,R+1.2,Ashlar);
            b.ring(x,z,y-1.15,y-.90,R+1.36,R+1.36,.17,Granite);for(int i=0;i<24;++i){const double a=(i+.5)*M_PI/12,px=x+(R+1.35)*std::cos(a),pz=z+(R+1.35)*std::sin(a),gy=ground(px,pz);if(y-gy<1.8||(pz<z-R+4&&px>x-9))continue;b.loft(gy-1.5,y-1.15,{px,pz,.75,.62,.05},{px-.35*std::cos(a),pz-.35*std::sin(a),.6,.55,.05},Granite,a);      // buttresses round the platform, a water spout between every second pair
                if(i%2){const double q=a+M_PI/24;const P from{x+(R+1.1)*std::cos(q),y-1.5,z+(R+1.1)*std::sin(q)};b.rod(from,{x+(R+1.75)*std::cos(q),y-1.58,z+(R+1.75)*std::sin(q)},.09,Rust);}}
            b.drum(x,z,y-.35,y,R,R,Slab);b.ring(x,z,y-.02,y+.05,R*.62,R*.62,.6,Lime);for(int i=0;i<16;++i){if(i==12)continue;const double a=i*M_PI/8;b.drum(x+(R-.6)*std::cos(a),z+(R-.6)*std::sin(a),y,y+.35,.3,.3,Dark);Houses2::hood(b,{x+(R-.6)*std::cos(a),y+.42,z+(R-.6)*std::sin(a)},.09);}
            {const P q=b.at+b.turn({x,y,z});std::fprintf(stderr,"form craft-vault %.3f %.3f %.3f %.4f %d\n",q.x,q.y+.03,q.z,std::atan2(cx,cz),seed%2?701:711);}      // bow downstream; the barge itself is a form of a73c82e46f3315abb; city.py puts this line into the place file
            // The way up for carts: from the road along the lane, nine in a hundred, on a bank of quarry stone, then over a head of slabs onto the platform.
            {const auto level=[&](double q){double r=road.front()[1];for(const auto& e:road)if(e[0]<=q)r=e[1];return r;};const double zc=std::max(8.4,z-R-2.6),half=3.4,top=x-4;double len=12;const double most=std::max(12.,top-road.front()[0]-8);while(len<most&&std::abs(y-level(top-len))>.09*len)len+=1;
                const double y0=level(top-len),s_=(y-y0)/len,h=std::hypot(1.,s_);const int n=std::max(2,int(std::ceil(len/6)));const P u=b.turn({1/h,s_/h,0}),v=b.turn({-s_/h,1/h,0}),e_=b.turn({0,0,1});const auto lean=[&](double q,double zz,double up,P half_,int m){Solid& o=b.put(Box,{q,y0+s_*(q-(top-len))+up,zz},half_,m);o.u=u;o.v=v;o.w=e_;};
                for(int i=0;i<n;++i){const double a=top-len+len*i/n,c=top-len+len*(i+1)/n,q=(a+c)/2,low=std::min({ground(a,zc-half),ground(c,zc+half),ground(q,zc)})-2.5;for(int j=0;j<8;++j){const double a_=a+(c-a)*j/8,c_=a+(c-a)*(j+1)/8;b.box(a_,c_+.01,low,y0+s_*(a_-(top-len))-.22,zc-half-.5,zc+half+.5,Ashlar);}
                    for(int o:{-1,1})face(a,c,zc+o*(half+.5),o,y0+s_*(a-(top-len))-.22,s_,i);
                    lean(q,zc,-.2,{len/n/2*h+.02,.2,half},Slab);for(int o:{-1,1})lean(q,zc+o*(half+.25),.28,{len/n/2*h+.02,.68,.25},Granite);if(i%3==1)lamp(q,y0+s_*(q-(top-len))+.9,zc-half-.25);}
                b.box(top-len-7,top-len+.05,std::min(ground(top-len-7,zc),ground(top-len,0))-2.5,y0-.02,-1,zc+half+.5,Slab);b.box(top-.02,x+5,lo-3,y-.02,zc-half-.5,z-R+3.5,Quarry);b.box(top-.02,x+5,y-.3,y,zc-half-.5,z-R+3.5,Slab);b.box(top,x+5.3,y,y+.9,zc-half-.5,zc-half,Granite);b.box(x+4.8,x+5.3,y,y+.9,zc-half,z-R-.4,Granite);
                way0=top-len-9;way1=x+7;wayZ=zc;std::fprintf(stderr,"rock: way up to the landing place, %.0f m long, %.1f m high, slope %.1f in a hundred, starts at %.0f of %.0f m of road\n",len,y-y0,100*s_,top-len,road.back()[0]);}
            {Dice s_(seed*389+7);for(int i=0;i<3;++i)shed(x-R-20+i*8.4,z+R*.6,s_,i);}dock(x,y,z,R);lamp(x-R*.8,y,z-R*.8);lamp(x+R*.8,y,z-R*.8);}
        for(int i=0;i<2;++i){const double x=L*(1.10+.20*i),z=-w*(.62-.08*i);works(x,z,ground(x,z)+1.2,-1);}
        for(int i=0;i<9;++i)for(int j=0;j<5;++j){const double x=L*1.02+i*8.5,z=9+j*7.4;if(z>w*.95||d.odds(.12)||std::hypot(x-L*1.30,z-w*.52)<27||(x>way0-4&&x<way1+4&&z<wayZ+8))continue;const double y=ground(x,z);b.box(x-3.6,x+3.6,y-1.5,y+.55,z-2.9,z-2.6,Granite);b.box(x-3.6,x+3.6,y-1.5,y+.55,z+2.6,z+2.9,Granite);if(d.odds(.4))b.box(x-3.4,x+3.4,y-1,y+.35,z-2.6,z+2.6,Dark);else for(int q=0;q<1+int(d.of(0,3));++q)b.box(x-3.1+d.of(-.2,.2),x+3.1,y+.1+.62*q,y+.66+.62*q,z-2.1,z+2.1,Quarry);}
    }
    // The side of a bank of cut stone, from a to c along x at z, looking to o: a buttress at the joint of two lengths, a course that runs along under the edge, and by turns a spout, a ladder or the door of a cellar. top: height of the edge at a, slope: its rise per metre.
    void face(double a,double c,double z,int o,double top,double slope,int i){
        const double q=(a+c)/2,up=top+slope*(q-a),gy=ground(q,z+o*.5),H=up-gy,ga=ground(a,z+o*.6);const auto slab=[&](double x0,double x1,double y0,double y1,double z0,double z1,int m){b.box(x0,x1,y0,y1,std::min(z+o*z0,z+o*z1),std::max(z+o*z0,z+o*z1),m);};
        if(top-ga>1.3)b.loft(ga-1.5,top-.55,{a,z+o*.35,.62,.60,.05},{a,z+o*.12,.52,.34,.05},Granite);if(H<1.5)return;
        for(int k=0;k<4;++k){const double x0=a+(c-a)*k/4,x1=a+(c-a)*(k+1)/4;slab(x0,x1+.01,top+slope*(x0-a)-.62,top+slope*(x0-a)-.40,-.05,.13,Granite);}
        if(i%3==0){b.rod({q,up-1.0,z-o*.1},{q,up-1.08,z+o*.55},.09,Rust);}
        else if(i%3==1){for(int e:{-1,1}){b.rod({q+e*.24,gy-.2,z+o*.22},{q+e*.24,up+.9,z+o*.22},.022,Dark);for(double h:{.3,.75})b.rod({q+e*.24,gy+H*h,z},{q+e*.24,gy+H*h,z+o*.22},.018,Dark);}for(double h=gy+.3;h<up+.6;h+=.32)b.rod({q-.24,h,z+o*.22},{q+.24,h,z+o*.22},.015,Rust);}
        else if(H>3.0){const double s=std::max(gy,ground(q,z+o*1.2))+.12;slab(q-1.05,q-.72,s-.6,s+2.25,-.1,.26,Granite);slab(q+.72,q+1.05,s-.6,s+2.25,-.1,.26,Granite);slab(q-1.2,q+1.2,s+2.25,s+2.62,-.1,.36,Granite);slab(q-.72,q+.72,s-.6,s,-.1,.75,Slab);slab(q-.72,q+.72,s,s+2.25,-.1,.05,Timber);for(double h:{.4,1.75})slab(q-.70,q+.62,s+h,s+h+.10,.05,.075,Rust);Houses2::hood(b,{q,s+2.2,z+o*.55},.10);}}
    // A store beside the landing place: vaulted against the ash, double doors on the lane, a small workroom beside them.
    void shed(double x,double z,Dice& e,int i){
        const double hx=3.4,hz=e.of(4.2,5.6),wall=e.of(3.0,4.4);double lo=1e9,y=-1e9;for(int a:{-1,0,1})for(int c:{-1,0,1}){const double h=ground(x+a*hx,z+c*hz);lo=std::min(lo,h);y=std::max(y,h);}y+=.3;const int m=i==1?SheetOchre:i?SheetSlate:Brick;
        b.box(x-hx-.4,x+hx+.4,lo-2,y,z-hz-1.8,z+hz+.4,Quarry);b.box(x-hx,x+hx,y,y+wall,z-hz,z+hz,m);
        for(double q:{hx+.12,hx}){const bool over=q>hx;Solid& s=b.put(Cylinder,{x,y+wall,z+(over?.1:0)},{q,hz+(over?-.25:0),q*.62},over?SheetSlate:m);const P u=b.turn({1,0,0}),v=b.turn({0,0,1});s.u=u;s.v=v;s.w=u.cross(v);}
        for(int k=-2;k<=2;++k)b.box(x-hx-.14,x-hx,y,y+wall,z+k*hz*.45-.12,z+k*hz*.45+.12,Granite);
        const double c=x-.9;for(int s:{-1,1}){b.box(c+s*.78-.76,c+s*.78+.76,y+.06,y+2.8,z-hz-.10,z-hz-.02,Timber);for(double q:{.5,2.3})b.box(c+s*.78-.74,c+s*.78+.74,y+q,y+q+.12,z-hz-.13,z-hz-.09,Rust);}b.box(c-1.8,c+1.8,y+2.8,y+3.0,z-hz-.9,z-hz+.1,Granite);b.rod({c-1.7,y+2.95,z-hz-.2},{c+3.6,y+2.95,z-hz-.2},.05,Dark);
        Houses2::hood(b,{c,y+2.72,z-hz-.6},.12);b.box(x+1.6,x+2.8,y+1.0,y+2.2,z-hz-.05,z-hz-.01,Workpane);Rooms::glaze(b.all.back(),int(e.next()%100000),.6,.6,2.6,Rooms::Craft,1,2.8);b.box(x+1.45,x+2.95,y+.85,y+1.0,z-hz-.2,z-hz+.05,Granite);b.box(x+1.45,x+2.95,y+2.2,y+2.36,z-hz-.3,z-hz+.05,Granite);
        for(int k=0;k<3+int(e.of(0,3));++k){const double q=e.of(.3,.5),zz=z-hz-1.0-e.of(0,.4),xx=x+1.0+k*.75;if(xx+q<x+hx+.3)b.box(xx-q*.7,xx+q*.7,y,y+q*1.6,zz-q*.6,zz+q*.6,k%2?Timber:Rust);}}
    // What a landing place shows of its use: soot where the engines burn, ash along the rim, pumps with their hoses, goods waiting, people. Dice of its own.
    void dock(double x,double y,double z,double R){
        Dice e(seed*613+29);const double c=std::cos(b.yaw),s=std::sin(b.yaw),phi=std::atan2(cz*c+cx*s,cx*c-cz*s);const auto at=[&](double along,double across){return P{x+along*std::cos(phi)-across*std::sin(phi),y,z+along*std::sin(phi)+across*std::cos(phi)};};
        for(double a:{-8.5,8.5})civ::burn(b.at+b.turn(at(a,0)),R*.30);civ::burn(b.at+b.turn({x,y,z}),R*.42,R);
        const auto person=[&](const char* who,P q,double spin){const P w=b.at+b.turn(q);std::fprintf(stderr,"form %s %.2f %.2f %.2f %.3f %u\n",who,w.x,w.y+.02,w.z,spin,unsigned(e.next()%9973)+1);};
        for(int o:{-1,1})for(int k:{0,1}){const double along=k?6.5:-5.5;const P p=at(along+e.of(-1,1),o*(R-3.4));if(std::hypot(p.x-x,p.z-(z-R))<9)continue;                    // nothing stands where the road arrives
            b.loft(y,y+1.25,{p.x,p.z,.75,.5,.06},{p.x,p.z,.72,.46,.06},SheetRed,phi);b.drum(p.x,p.z,y+1.25,y+1.42,.22,.22,Dark);b.drum(p.x,p.z,y-.02,y+.05,1.1,1.1,Granite);
            P was=p+P{0,.5,0};const P to=at(along*.8,o*3.3);const double wave=e.of(.5,1.1),turn=e.of(0,6);const int n=26;for(int i=1;i<=n;++i){const double f=double(i)/n,w=wave*std::sin(f*9+turn)*std::sin(f*M_PI);P q=p+(to-p)*f;q=q+at(w,0)-P{x,y,z};q.y=y+.065+.45*std::pow(1-f,14)+(f>.8?2.1*std::pow((f-.8)/.2,2):0);b.rod(was,q,.06,Dark);if(i%6==0)b.rod(was,was+(q-was)*.35,.075,Copper);was=q;}
            person("worker",at(along+1.4,o*(R-4.6)),e.of(0,6.28));}
        for(int o:{-1,1})for(int k=0;k<3;++k){const double a=phi+o*(M_PI/2)+(k-1)*.62+(k==1?.22:0);const P m{x+(R-3.6)*std::cos(a),y,z+(R-3.6)*std::sin(a)};if(std::hypot(m.x-x,m.z-(z-R))<9.5||std::abs(std::remainder(a-phi,M_PI))<.75)continue;
            for(int i=0;i<4;++i){const double u=e.of(.5,.85),px_=m.x+(i%2-.5)*1.9+e.of(-.1,.1),pz=m.z+(i/2-.5)*1.7+e.of(-.1,.1);b.loft(y,y+.12,{px_,pz,u+.08,u*.8+.08,.01},{px_,pz,u+.08,u*.8+.08,.01},Timber,e.of(-.12,.12));double h=y+.12;const int up=1+int(e.of(0,2.6));for(int j=0;j<up;++j){const double t=e.of(.5,.95);b.loft(h,h+t,{px_,pz,u*(1-.12*j),u*.8,.02},{px_,pz,u*(1-.12*j),u*.8,.02},j%2?Timber:i==1?SheetSlate:i==2?SheetOchre:Timber,e.of(-.1,.1));h+=t;}}
            for(int i=0;i<3;++i){const double q=a+.13+i*.045,r_=R-2.0;b.drum(x+r_*std::cos(q),z+r_*std::sin(q),y,y+.92,.29,.29,i?Rust:Copper);b.ring(x+r_*std::cos(q),z+r_*std::sin(q),y+.3,y+.34,.305,.305,.02,Dark);}
            if(k==0){person("talker",{m.x-1.9*std::cos(a),y,m.z-1.9*std::sin(a)},0);person("listener",{m.x-1.9*std::cos(a),y,m.z-1.9*std::sin(a)+1.15},M_PI);}else person("stander",{m.x-2.2*std::cos(a),y,m.z-2.2*std::sin(a)},e.of(0,6.28));}
        // a hand cart on its way from the ramp
        {const P at_=b.at;const double was=b.yaw;b.at=at_+b.turn({x+3.2,y,z-R+5.5});b.yaw=was+M_PI/2+.3;b.box(-1.2,1.2,.62,.70,-.55,.55,Timber);for(int o:{-1,1}){b.box(-1.2,1.2,.7,1.0,o*.55-.03,o*.55+.03,Timber);wheel(b,{.15,.42,o*.68},.42,.2*o);b.rod({-1.2,.66,o*.4},{-2.4,.92,o*.33},.035,Timber);}b.box(-.9,.1,.7,1.3,-.42,.42,SheetSlate);b.box(.2,.9,.7,1.1,-.4,.4,Timber);b.at=at_;b.yaw=was;}
    }
    void works(double x,double z,double y,int e){
        {{
            const double h=d.of(12,17),w=d.of(11,16);const P at=b.at;const double turn=b.yaw;b.at=at+b.turn({x,0,z});b.yaw=turn+(e>0?M_PI:0);
            b.box(-w,w,y-14,y,-13,8,Ashlar);
            for(int s_:{-1,1}){for(int k=0;k<5;++k){const double c=-11.4+k*4.2;b.loft(y-9,y+h-1.2,{s_*(w+.35),c,.62,.75,.05},{s_*(w+.12),c,.36,.6,.05},Granite);if(k<4){const double m_=c+2.1,sill=y+h*.42;b.box(std::min(s_*(w-.1),s_*(w+.03)),std::max(s_*(w-.1),s_*(w+.03)),sill,sill+h*.26,m_-.95,m_+.95,Workpane);for(double q:{-.95,-.02,.91})b.box(std::min(s_*w,s_*(w+.10)),std::max(s_*w,s_*(w+.10)),sill,sill+h*.26,m_+q,m_+q+.06,Dark);b.box(std::min(s_*w,s_*(w+.28)),std::max(s_*w,s_*(w+.28)),sill-.28,sill,m_-1.2,m_+1.2,Granite);b.box(std::min(s_*w,s_*(w+.22)),std::max(s_*w,s_*(w+.22)),sill+h*.26,sill+h*.26+.34,m_-1.2,m_+1.2,Granite);}}
                b.box(std::min(s_*w,s_*(w+.24)),std::max(s_*w,s_*(w+.24)),y-.1,y+.35,-12.9,7.9,Granite);}      // the long sides of a tap house: piers, tall windows with sills, a plinth
            b.arch(0,-3,y,y+h,w,9,w-3,h-3.4,Kit::Round,Brick);b.box(-w-.6,w+.6,y+h-.2,y+h+1,-12.6,6.6,Granite);b.box(-w+2.8,w-2.8,y,y+h-1,4.6,6,Ashlar);
            const int m=int(w/1.3);for(int j=0;j<m;++j){const double c=-w+3+(2*w-6)*(j+.5)/m;b.box(c-(w-3)/m+.1,c+(w-3)/m-.1,y+1.2,y+h*.5,4.4,4.5,Workpane);Rooms::glaze(b.all.back(),int(d.next()%100000),(w-3)/m,h*.25,2*(w-3)/m,Rooms::Craft,1,h*.5);}
            for(int j=0;j<3;++j){const double c=-w+5+j*(w-5),q=2.6;const double top=y+h+d.of(26,46);works::plume(b,"soot","foundry",{c,top+.02,1},1.9,45,.6);b.ring(c,1,top-1.5,top,1.42,1.42,.45,Granite);b.drum(c,1,top-1.5,top-1.44,1.2,1.2,Dark);b.loft(y+h,top-1.5,{c,1,q,q,q*.98},{c,1,q*.55,q*.55,q*.54},j%2?Brick:Ashlar);b.ring(c,1,y+h+5,y+h+6,q+.2,q+.2,.5,Rust);}
            for(int j:{-1,1})b.loft(y-3,y+h*.8,{j*(w-1.4),-12.4,1.6,1.8,.3},{j*(w-1.4),-12,1.1,.9,.3},Granite);b.box(-w+3,w-3,y+h*.52,y+h*.52+1.2,-12.3,-11.4,Rust);
            b.at=at;b.yaw=turn;}}
    }
};
}
