#pragma once
// LEE CLIFF CITY (Vesper). Frame: x along the wall, y above the level ground before it, z across; the rock rises towards `in` (+1 or -1 in z).
// The wind has cut niches into the wall. People live only in them, out of the ash: a dozen groups close together along the wall,
// one large, most small, joined by roofed galleries. Between two mouths the wall itself is left standing as a pillar. A niche is several vaults that overlap, each with a floor of its own height: those floors are the squares and streets.
// The niches are real holes in the engine's ground: lines `hollow ...` on stderr, which city.py puts into the extra file.
// Long cable lifts hang between the ground and the niches. Weight is high here: vaults and thick piers, no slabs that stand out far.
#include "ground.hpp"
#include "lavahouse.hpp"
namespace civ::rock {
struct LeeCliff {
    HouseKit& kit;Record g;unsigned seed;Dice d;Build b;int houses=0,holes=0,lifts=0,paths=0,rails=0;double in=1,crest=0,half=0;struct Nest {double x,y,w,h;std::vector<P> mouth;};std::vector<Nest> nest;
    double most()const{return (g.nz-1)*.5*g.step-g.step;}
    double face(double x,double y)const{for(double q=-most()*.5;q<most();q+=2)if(g.at(x,in*q)>=y)return q;return 1e9;}      // where the wall reaches height y, going into the rock
    P spot(double x,double y,double q)const{return {x,y,in*q};}
    LeeCliff(HouseKit& k,Record r,unsigned s):kit(k),g(std::move(r)),seed(s),d(s*3571ull+23){
        double a=0,e=0;for(double x=-300;x<=300;x+=50){a+=g.at(x,-250);e+=g.at(x,250);}in=e>a?1:-1;half=std::min(d.of(330,460),(g.nx-1)*.5*g.step-80);
        crest=1e9;for(double x=-half;x<=half;x+=40){double t=0;for(double q=0;q<most();q+=10)t=std::max(t,g.at(x,in*q));crest=std::min(crest,t);}
        const double reach=std::min(.8*crest,400.);const int many=10+int(d.of(0,4.99));const auto broad=[](double w){return w*(w>70?1.55:w>38?1.45:1.05);};      // what a group takes up with its side vaults
        nest.push_back({d.of(-.12,.12)*half,d.of(.16,.30)*reach,95,58,{}});
        for(int i=1;i<many;++i)for(int t=0;t<200;++t){                                                 // each new group beside, above or below one that is there: a city grows along its ways
            const Nest o=nest[size_t(d.of(0,double(nest.size())-.001))];const double size=std::pow(d.of(0,1),1.5)*.60+.12,w=20+75*size,h=14+44*size;const bool over=d.odds(.35);const double e=d.odds(.5)?1:-1;
            const Nest q{over?o.x+e*d.of(.1,.6)*o.w:o.x+e*(broad(o.w)/2+broad(w)/2+d.of(9,20)),over?(d.odds(.6)?o.y+o.h+d.of(12,24):o.y-h-d.of(12,24)):o.y+d.of(-13,17),w,h,{}};
            bool free=std::abs(q.x)<half*.95&&q.y>.04*reach&&q.y+h<crest*.92&&face(q.x,q.y+q.h)<1e8;for(const Nest& n:nest)if(std::abs(n.x-q.x)<(broad(n.w)+broad(w))/2+7&&q.y<n.y+n.h+10&&n.y<q.y+q.h+10)free=false;
            if(free){nest.push_back(q);break;}}
        for(size_t i=0;i<nest.size();++i)cut(nest[i],int(i));
        link();
        const int n=std::min(int(nest.size()),2+int(d.of(0,1.99)));for(int i=0;i<n;++i)line(nest[size_t(i)],i);
        for(size_t i=0;i<nest.size();++i)if(!nest[i].mouth.empty()){const P q=nest[i].mouth[0];std::fprintf(stderr,"rock: street %zu at %.0f %.0f %.0f, the town looks to %.2f %.2f\n",i,q.x,q.y,q.z,0.,-in);}
    }
    std::vector<Copy> copies(){std::vector<Copy> r=packed(kit,b);std::fprintf(stderr,"rock: lee cliff city %u, wall %.0f m, %zu niches of %d vaults, %d houses, %d cable lifts, %d paths, %d rail lifts, %zu pieces\n",seed,crest,nest.size(),holes,houses,lifts,paths,rails,r.size());return r;}
    // A group. A large one is several halls side by side with the rock of the wall standing between them, joined behind it by a cross passage; a small one a vault with smaller bites.
    void cut(Nest& q,int i){
        if(q.w<=70){vault(q,q.x,q.y,q.w,q.h,true,i);const int n=q.w>38?1+int(d.of(0,1.99)):0;double side[2]={q.x-q.w/2,q.x+q.w/2};for(int k=0;k<n;++k){const int e=k%2;const double w=q.w*d.of(.40,.62),h=std::max(w*.55,q.h*d.of(.45,.75)),x=side[e]+(e?1:-1)*w*d.of(.18,.34);vault(q,x,q.y+d.of(-4,9),w,h,false,i);}return;}
        const double part[4]={.42,.52,.36,.24};double x=q.x-q.w*.77;double mid[4],lev[4],wid[4];for(int k=0;k<4;++k){const double w=q.w*part[k]*d.of(.92,1.08),h=std::min(q.h,w*d.of(.95,1.15));mid[k]=x+w/2;wid[k]=w;lev[k]=q.y+(k==1?0:d.of(-3,5));vault(q,mid[k],lev[k],w,h,true,i);x+=w+d.of(4.5,7.5);}
        for(int k=0;k<3;++k){const double y=std::max(lev[k],lev[k+1]),f=std::max(face(mid[k],y),face(mid[k+1],y))+13;if(f>1e8)continue;++holes;std::fprintf(stderr,"hollow %.2f %.2f %.2f %.5f 0 %.2f %.2f %.2f 1 %.2f 58 %u\n",mid[k],y,in*f,M_PI/2,8.4,9.6,mid[k+1]-mid[k],0.,seed*97+unsigned(holes));
            const double a=mid[k]+wid[k]/2-1,e=mid[k+1]-wid[k+1]/2+1;b.box(a,e,y-1.2,y+.05,in*f-4,in*f+4,Slab);Houses2::hood(b,{(a+e)/2,y+7.4,in*f},.24);b.rod({(a+e)/2,y+9.2,in*f},{(a+e)/2,y+7.4,in*f},.03,Dark);}
    }
    void vault(Nest& q,double x,double y,double w,double h,bool main,int i){
        h=std::max(h,w/2+1);const double f=std::max({face(x-w*.4,y),face(x,y),face(x+w*.4,y)}),up=face(x,y+h);if(f>1e8||up>1e8)return;const double first=std::min({face(x-w*.45,y),face(x,y),face(x+w*.45,y)});
        const double deep=(up-first)*.55+w*d.of(.32,.5)+13;++holes;const double tilt=0;
        std::fprintf(stderr,"hollow %.2f %.2f %.2f %.5f %.3f %.2f %.2f %.2f 1 %.2f 58 %u\n",x,y,in*first,in>0?0.:M_PI,tilt,w,h,deep,8.,seed*97+unsigned(holes));
        // The wind does not cut half circles: shallower bites of unequal size, set higher, break the outline of the mouth and leave ledges.
        const int bites=main?1+int(w/24):int(d.of(0,1.99));for(int k=0;k<bites;++k){const double a=d.of(.12,.88)*M_PI,s=w*d.of(.16,.36),X=x+std::cos(a)*w*.47,Y=y+h-w/2+std::sin(a)*w*.44-s*d.of(.35,.6),H=s/2+1+s*d.of(0,.35),F=std::min(face(X-s*.45,Y),face(X+s*.45,Y)),U=face(X,Y+H);if(F>1e8||U>1e8||Y<y+5.5)continue;++holes;
            std::fprintf(stderr,"hollow %.2f %.2f %.2f %.5f %.3f %.2f %.2f %.2f 1 %.2f 58 %u\n",X,Y,in*F,in>0?0.:M_PI,0.,s,H,(U-F)*.55+s*d.of(.3,.6)+5,5.,seed*97+unsigned(holes));}
        // The floor: rock levelled with paving; before it a parapet of rough blocks, broken where the way comes in.
        b.box(x-w/2+.3,x+w/2-.3,y-1.2,y+.04,std::min(in*(first+5.5),in*(first+deep-.5)),std::max(in*(first+5.5),in*(first+deep-.5)),Slab);q.mouth.push_back(spot(x,y,first+3));
        for(double c=x-w/2+1.5;c<x+w/2-2;c+=d.of(2.2,4)){if(std::abs(c-x)<2.4)continue;const double z=face(c,y)+1.2;if(z<1e8)b.box(c-1,c+d.of(.4,1.2),y-2,y+d.of(.7,1.3),in*z-.45,in*z+.45,Ashlar);}
        fill(x,y,w,h,first,deep);
    }
    // The town in one vault: rows of houses one above the other like the seats of a theatre, each behind a gallery on arches; stairs from gallery to gallery, lamps along every edge.
    // Daylight reaches only the first metres, so people here live by lamps: warm ones, and their rooms keep evening hours all day.
    void fill(double x,double y,double w,double h,double first,double deep){
        const size_t from=b.all.size();LavaHouses v{kit,b,d};const double free=deep-9,house_=7.2,way=3.0;const int rows=std::clamp(int(free/(house_+way)),1,6);const double step=rows>1?std::clamp((h*.52)/(rows-1),3.5,7.2):0,yaw=in>0?0:M_PI;
        const auto top=[&](double c){const double a=std::abs(c-x);return a<w/2?h-w/2+std::sqrt(std::max(0.,w*w/4-a*a)):0;};const auto box=[&](double x0,double x1,double y0,double y1,double q0,double q1,int m){b.box(x0,x1,y0,y1,std::min(in*q0,in*q1),std::max(in*q0,in*q1),m);};
        for(int r=0;r<rows;++r){
            const double base=y+r*step,q=first+deep-.8-(rows-r)*(house_+way);double span=w/2-1.2;while(span>3&&top(x+span)<r*step+5.2)span-=.5;if(span<4)break;                      // gallery from q to q+way, houses behind it
            if(r){box(x-span,x+span,y-1,base-.4,q+.9,first+deep-.6,Quarry);const int n=std::max(1,int(2*span/5.2));const double u=2*span/n;for(int i=0;i<n;++i)b.arch(x-span+u*(i+.5),in*(q+.5),base-step,base-.35,u/2,.55,u/2-.55,std::min(u*.5,step-.9),Kit::Round,i%5==2?Brick:Ashlar);box(x-span,x+span,base-.4,base+.02,q-.1,first+deep-.6,Slab);
                for(double c=x-span;c<x+span-.6;c+=6){const double k=std::min(6.,x+span-c);b.place(kit.lib.rail,{c,base,in*(q+.12)},0,k/6,1,1);}
                const double e=r%2?1:-1,x0=x+e*(span-1.4),run=step/.17*.27;const int m=int(step/.17);for(int i=0;i<m;++i){const double a=x0-e*run*(m-i)/m,c=x0-e*run*(m-i-1)/m;box(std::min(a,c)-.02,std::max(a,c)+.02,base-step+step*i/m-.5,base-step+step*(i+1)/m,q-1.7,q-.1,Slab);}b.rod({x0-e*run,base-step+1,in*(q-1.65)},{x0,base+1,in*(q-1.65)},.04,Dark);}
            for(double c=x-span+d.of(1.5,3.5);c<x+span-.5;c+=d.of(5.5,8)){if(d.odds(.5)){b.rod({c,base,in*(q+.4)},{c,base+3.2,in*(q+.4)},.05,Dark);b.rod({c,base+3.15,in*(q+.4)},{c,base+3.35,in*(q+1.3)},.035,Dark);Houses2::hood(b,{c,base+3.0,in*(q+1.3)},.18);}else Houses2::hood(b,{c,base-.75,in*(q-.35)},.15);}
            for(double c=x-span+.4;c<x+span-4.6;){const double l=std::min(d.of(5.2,9.5),x+span-.4-c);if(l<4.6)break;const double m=c+l/2;c+=l+(d.odds(.1)?2.2:.1);const double room=std::min(top(m-l/2),top(m+l/2))-r*step;const int floors=std::min(int((room-2.6)/3.6),1+int(d.of(.4,r+1==rows?4.6:2.7)));if(floors<1||!d.odds(.96))continue;v.house(spot(m,base+.02,q+way+house_/2),yaw,l-.12,house_,floors,false);++houses;}
        }
        // Lamps on long rods from the vault, where it is high.
        if(h>22)for(double q=first+8;q<first+deep-8;q+=11)for(double c:{-.27,0.,.27}){const double t=y+top(x+c*w);b.rod({x+c*w,t+.5,in*q},{x+c*w,t-5,in*q},.03,Dark);Houses2::hood(b,{x+c*w,t-5.2,in*q},.26);}
        for(size_t i=from;i<b.all.size();++i){Solid& o=b.all[i];if(o.mat==Lamp||o.mat==Workpane)o.s[7]=1;}                                      // 1: burns warm; for a room: evening all day
    }
    // Ways between the groups. Where the climb is gentle enough a path of steps is built along the wall, on a footing of blocks and corbels, with a parapet
    // towards the drop; where it is not, a lift on rails climbs the rock between two stations.
    void link(){
        for(size_t i=1;i<nest.size();++i){
            const Nest& a=nest[i];if(a.mouth.empty())continue;int best=-1;double least=1e18;for(size_t j=0;j<i;++j){if(nest[j].mouth.empty())continue;const double far=std::hypot(nest[j].x-a.x,1.4*(nest[j].mouth[0].y-a.mouth[0].y));if(far<least){least=far;best=int(j);}}if(best<0)continue;
            const Nest& o=nest[size_t(best)];const double ya=a.mouth[0].y,yo=o.mouth[0].y,e=a.x>o.x?1:-1,xo=o.x+e*(o.w/2-1),xa=a.x-e*(a.w/2-1),gap=(xa-xo)*e;
            if(gap>8&&std::abs(ya-yo)<=.58*gap){path(xo,yo,xa,ya);continue;}
            const Nest& low=ya<yo?a:o;const Nest& top=ya<yo?o:a;const double yl=std::min(ya,yo),yt=std::max(ya,yo),s=top.x>low.x?1:-1;const double t=low.x+s*(low.w/2+9);path(low.x+s*(low.w/2-1),yl,t-s*3,yl);climb(t,yl,yt);
            const double te=top.x-(top.x>t?1:-1)*(top.w/2-1);if(std::abs(t-top.x)>top.w/2)path(t+(te>t?3:-3),yt,te,yt);
        }
    }
    void path(double x0,double y0,double x1,double y1){
        const double len=std::abs(x1-x0);if(len<1.5)return;++paths;const int n=std::max(1,int(len/4.2));const P at=b.at;const double turn=b.yaw;
        for(int i=0;i<n;++i){
            const double a=x0+(x1-x0)*i/n,c=x0+(x1-x0)*(i+1)/n,ya=y0+(y1-y0)*i/n,yc=y0+(y1-y0)*(i+1)/n,qa=face(a,ya),qc=face(c,yc);if(qa>1e8||qc>1e8)continue;
            const P p=spot(a,0,qa-2.4),r=spot(c,0,qc-2.4);const double l=std::hypot(r.x-p.x,r.z-p.z);b.at=p;b.yaw=std::atan2(-(r.z-p.z),r.x-p.x);const double s=b.turn({0,0,1}).z*in>0?1:-1;const double lo=std::min(ya,yc);
            const int m=std::max(1,int(std::lround(std::abs(yc-ya)/.17)));for(int k=0;k<m;++k){const double y=ya+(yc-ya)*(k+(yc>ya?1.:0.))/m;b.box(l*k/m-.02,l*(k+1)/m+.02,y-.45,y,-1.35,1.35,Slab);}
            b.box(-.25,l+.25,lo-1.5-.6*std::abs(yc-ya),lo-.2,std::min(-s*1.15,s*4.5),std::max(-s*1.15,s*4.5),Quarry);
            for(int k=0;k<4;++k){const double f=(k+.5)/4,y=ya+(yc-ya)*f;if(d.odds(.04))continue;b.box(l*k/4+.04,l*(k+1)/4-.04,y-.5,y+d.of(.95,1.12),std::min(-s*1.4,-s*1.02),std::max(-s*1.4,-s*1.02),d.odds(.2)?Granite:Ashlar);}
            b.loft(lo-6.2,lo-1.3-.6*std::abs(yc-ya),{l/2,s*3.6,.5,.5,.1},{l/2,s*1.6,.62,2.6,.1},Ashlar);
            if(std::abs(y1-y0)<.22*len){const double y=std::max(ya,yc);b.arch(l/2,-s*1.2,y+.9,y+4.7,l/2+.06,.34,l/2-.42,2.5,Kit::Round,Ashlar);b.box(-.05,l+.05,y+4.65,y+5.05,std::min(-s*1.8,s*4.6),std::max(-s*1.8,s*4.6),Granite);if(i%2){Houses2::hood(b,{l/2,y+3.9,0},.17);b.all.back().s[7]=1;b.rod({l/2,y+4.7,0},{l/2,y+4.1,0},.03,Dark);}}
            else if(i%4==1){const double y=(ya+yc)/2;b.rod({l/2,y,s*1.2},{l/2,y+3.6,s*1.2},.07,Dark);b.rod({l/2,y+3.55,s*1.2},{l/2,y+3.75,s*.3},.04,Dark);Houses2::hood(b,{l/2,y+3.4,s*.3},.18);}
        }
        b.at=at;b.yaw=turn;
    }
    void climb(double x,double y0,double y1){
        ++rails;const auto out=[&](double y){double q=1e9;for(double o:{-2.6,0.,2.6})q=std::min(q,face(x+o,y));return q-1.7;};P last=spot(x,y0,out(y0));
        for(double y=y0+4;y<y1+4;y+=4){const double t=std::min(y,y1);const P now=spot(x,t,out(t));if(std::abs(now.z)>1e8)return;
            b.box(x-2.7,x+2.7,t-.35,t+.35,std::min(now.z,now.z+in*4.5),std::max(now.z,now.z+in*4.5),Granite);for(int e:{-1,1}){b.rod(last+P{e*1.9,0,-in*.2},now+P{e*1.9,0,-in*.2},.20,Rust);b.rod(last+P{e*.5,0,-in*.75},now+P{e*.5,0,-in*.75},.085,Dark);}last=now;}
        for(double y:{y0,y1}){const double z=in*out(y);b.box(x-4.2,x+4.2,y-3.5,y,std::min(z-in*3.4,z+in*6),std::max(z-in*3.4,z+in*6),Quarry);for(int e:{-1,1})b.box(x+e*3.6-.6,x+e*3.6+.6,y,y+5.4,std::min(z-in*2.6,z+in*5),std::max(z-in*2.6,z+in*5),Ashlar);
            b.box(x-4.8,x+4.8,y+5.4,y+6.3,std::min(z-in*3.4,z+in*6),std::max(z-in*3.4,z+in*6),Granite);b.box(x-3,x+3,y+6.3,y+8.4,std::min(z-in*1.2,z+in*5),std::max(z-in*1.2,z+in*5),Rust);for(int e:{-1,1})Houses2::hood(b,{x+e*2.4,y+4.9,z-in*2.9},.24);}
        const double y=y0+(y1-y0)*d.of(.25,.75),z=in*out(y);b.box(x-2.1,x+2.1,y,y+3.1,std::min(z-in*1.,z-in*3.8),std::max(z-in*1.,z-in*3.8),Rust);b.box(x-1.7,x+1.7,y+1.2,y+2.4,std::min(z-in*3.78,z-in*3.86),std::max(z-in*3.78,z-in*3.86),Pane);Houses2::hood(b,{x,y+2.8,z-in*2.4},.14);
    }
    // A cable lift: a round station on the ground, two ropes, cabins, a wheel house in the mouth of the niche.
    void line(const Nest& q,int i){
        if(q.mouth.empty())return;++lifts;const P top=q.mouth[0]+P{(i%2?1:-1)*q.w*.30,7.5,-in*5.};const double x=std::clamp(top.x+d.of(-190,190),-half,half),r=face(x,6)-d.of(150,260);const P foot{x,g.at(x,in*r),in*r};const P from=foot+P{0,9,0};
        b.loft(foot.y-6,foot.y+7,{foot.x,foot.z,11,11,10.9},{foot.x,foot.z,9.4,9.4,9.3},Ashlar);b.drum(foot.x,foot.z,foot.y+7,foot.y+7.8,10.2,10.2,Granite);for(int k=0;k<8;++k){const double a=k*M_PI/4;b.loft(foot.y+7.6,foot.y+12,{foot.x+8*std::cos(a),foot.z+8*std::sin(a),.9,.9,.3},{foot.x+8*std::cos(a),foot.z+8*std::sin(a),.7,.7,.3},Granite);}
        b.dome(foot.x,foot.z,foot.y+12,foot.y+17,9.6,5.4,.5,Copper);for(int k=0;k<3;++k)Houses2::hood(b,{foot.x+5*std::cos(k*2.1),foot.y+11,foot.z+5*std::sin(k*2.1)},.26);
        b.loft(top.y-7.5,top.y-1.5,{top.x,top.z+in*3,4.5,4,.5},{top.x,top.z+in*3,4,3.4,.5},Ashlar);b.box(top.x-4.6,top.x+4.6,top.y+2.2,top.y+3,top.z+in*3-4.2,top.z+in*3+4.2,Copper);for(int e:{-1,1})for(int o:{-1,1})b.rod({top.x+e*3.6,top.y-1.6,top.z+in*3+o*3.},{top.x+e*3.6,top.y+2.3,top.z+in*3+o*3.},.22,Rust);
        const double l=(top-from).size();const P mid=(top+from)*.5-P{0,l*.06,0},side=P{top.z-from.z,0,-(top.x-from.x)}.unit()*2.;
        for(int e:{-1,1}){b.tube(from+side*e,mid+side*e,top+side*e,.13,Dark);for(int k=0;k<2;++k){const double t=e>0?d.of(.12,.4)+k*.45:d.of(.2,.45)+k*.4;const P p=from*((1-t)*(1-t))+mid*(2*t*(1-t))+top*(t*t)+side*e;b.at=p-P{0,4.2,0};b.yaw=std::atan2(-(top.z-from.z),top.x-from.x);
            b.rod({0,2.5,0},{0,4.2,0},.07,Dark);b.loft(-.1,2.5,{0,0,2.2,1.35,.35},{0,0,2.0,1.2,.35},Rust);for(int s:{-1,1})b.box(-1.5,1.5,1.1,1.9,s*1.34-.03,s*1.34+.03,Pane);Houses2::hood(b,{0,2.05,0},.1);b.at={};b.yaw=0;}}
    }
};
}
