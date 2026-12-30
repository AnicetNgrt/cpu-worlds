#pragma once
// ROCK ISLAND CITY. Frame: the mountain's top at x = z = 0, y above the ice at its foot. The record is the measured mountain.
// Streets follow the contours of its steepest side; behind their fronts the halls lie inside the rock. What stands on the ice stands on
// stilts, so that the drift blows through below, and hangs on the mountain by cable cars.
// What it lives from: the rock is warm below. A shaft brings hot water up into the well house at the foot; pipes carry the heat along the
// lowest street, and the sledge trains of the ice towns come to the quay to trade fuel and ore for heat and glass.
#include "ground.hpp"
#include "tell.hpp"
#include "cragform.hpp"
#include "snowcover.hpp"
namespace civ::rock {
struct RockIsland {
    HouseKit& kit;Record g;unsigned seed;Dice d;Build b;int houses=0,halls=0;
    double top=0,face=0;                                               // height of the mountain, direction of the side that is built on
    std::vector<double> level;
    static double turnTo(P out){return std::atan2(-out.x,-out.z);}         // the kit's fronts look to -z
    // Outermost point of the mountain at height y in direction a; radius, or -1 where it is not that high.
    double radius(double a,double y)const{
        const double c=std::cos(a),s=std::sin(a),most=(g.nx-1)*.5*g.step-g.step;double in=0;
        for(double r=0;r<most;r+=10){if(g.at(c*r,s*r)<y)break;in=r;}
        return in>0?in:-1;
    }
    P on(double a,double y)const{const double r=radius(a,y);return {std::cos(a)*r,y,std::sin(a)*r};}
    std::shared_ptr<Crag> crag;
    // The rock goes: a box in the present local frame that must be free.
    void carve(double x0,double x1,double y0,double y1,double z0,double z1){if(crag)crag->holes.push_back({b.at+b.turn({(x0+x1)/2,(y0+y1)/2,(z0+z1)/2}),b.turn({1,0,0}),{0,1,0},b.turn({0,0,1}),{(x1-x0)/2,(y1-y0)/2,(z1-z0)/2}});}
    // Glacia's ground is ice everywhere, so the crag is ours: grown from the seed, set through the measured ice, both together are the ground.
    void raise(){
        crag=cragOf(seed);const double step=5,most=(g.nx-1)*.5*g.step;Record r=g;r.step=step;r.nx=r.nz=2*int(most/step)+1;r.h.resize(size_t(r.nx)*r.nz);
        for(int j=0;j<r.nz;++j)for(int i=0;i<r.nx;++i){const double x=(i-(r.nx-1)*.5)*step,z=(j-(r.nz-1)*.5)*step;r.h[size_t(j)*r.nx+i]=float(std::max(g.at(x,z),crag->at(x,z)));}
        g=std::move(r);
    }
    RockIsland(HouseKit& k,Record r,unsigned s):kit(k),g(std::move(r)),seed(s),d(s*6151ull+11){
        raise();for(double x=-200;x<=200;x+=10)for(double z=-200;z<=200;z+=10)top=std::max(top,g.at(x,z));double best=-1;const double lo=.12*top,hi=.72*top;
        for(int i=0;i<36;++i){                                         // the steepest side that is steep over its whole breadth; the seed breaks ties
            const double a=i*M_PI/18;double run=0;int n=0;for(int j=-3;j<=3;++j){const double p=radius(a+j*.17,lo),q=radius(a+j*.17,hi);if(p>0&&q>0){run+=p-q;++n;}}
            if(n<5)continue;const double v=(hi-lo)/std::max(20.,run/n)*d.of(.9,1.1);if(v>best){best=v;face=a;}
        }
        for(double y=lo;y<hi;y+=d.of(21,31))level.push_back(y);
        plan();for(size_t i=0;i<level.size();++i)street(int(i));
        for(const Tower& t:tower)climb(t);patrol();
        for(size_t i=0;i<level.size();++i){const P q=on(face,level[i]);std::fprintf(stderr,"rock: street %zu at %.0f %.0f %.0f, the town looks to %.2f %.2f\n",i,q.x,q.y,q.z,std::cos(face),std::sin(face));}
        const P station=summit();
        const int n=5+int(d.of(0,3.99));for(int i=0;i<n;++i)outpost(station,face+(i-(n-1)*.5)*.34+d.of(-.08,.08),d.of(560,1250));
        harbour();well();
        if(crag){crag->unroof(9);arcade();drifts();}                                        // no ceiling thinner than 9 m over a street: the rock above goes
    }
    std::vector<Copy> copies(){
        std::vector<Copy> r=packed(kit,b);
        std::fprintf(stderr,"rock: island city %u, mountain %.0f m, %zu streets, %d houses, %d halls, %zu pieces; walls: %d homes, %d galleries, %d works, %d that hold\n",seed,top,level.size(),houses,halls,r.size(),walls_[0],walls_[1],walls_[2],walls_[3]);return r;
    }
    // Snow in the lee of the fallen blocks and in the corners of the quay. The wind comes from where the rime grows.
    std::vector<std::array<double,5>> corner;                              // x, z, half length along the wall, height, direction of the wall
    std::vector<SnowCover::Track> tracks_;std::vector<std::array<double,4>> foot_;      // where walls meet the ice, gates left out
    // How far out the quay's wall stands. Not where the mountain ends at some height: the ice before it lies up to 15 m high, and until 22 Dec 2026, 23:25 the sledges stood hundreds of metres off for that.
    double front()const{double u=0;for(const auto& c:corner)u+=c[0]*std::cos(face)+c[1]*std::sin(face);return corner.empty()?-1:u/double(corner.size());}
    // Pressure ridges out on the ice: two plates of the glacier have met; low, broken, with gaps where people cut a way for the sledges.
    void ridges(const std::function<double(double,double)>& ice){
        Dice q(seed*8191ull+77);const double r0=front();if(r0<0)return;const P out{std::cos(face),0,std::sin(face)},along{-out.z,0,out.x};unsigned k=seed*4127u;
        for(int n=0;n<3;++n){P p=out*(r0+q.of(26,44)+n*q.of(26,36))+along*(-95.);double turn=q.of(-.22,.22);for(double s=0;s<190;){const double step=q.of(.5,1.5);turn=std::clamp(turn+q.of(-.10,.10),-.5,.5);const P f=along*std::cos(turn)+out*std::sin(turn);p=p+f*step;s+=step;
            const double high=std::clamp((noise3(s/17,n+.5,.5,seed+31)-.40)*3.2,0.,1.);if(high<=0)continue;bool way=false;for(const auto& t:tracks_)for(int i=0;i<=24&&!way;++i){const double a=i/24.,m=1-a;const P c=t.a*(m*m)+t.c*(2*m*a)+t.b*(a*a);way=std::hypot(c.x-p.x,c.z-p.z)<4.6;}if(way)continue;
            const bool heave=q.odds(.055*high);for(int e=0;e<4;++e){if(!q.odds(.30+.6*high))continue;const bool great=heave&&e==0;const double half=great?q.of(1.9,3.1):(.22+1.9*std::pow(q.of(0,1),2.6))*(.5+.6*high),off=q.of(-.9,.9)*(.6+half*.5);const P c=p+out*off;crag->blocks_.plate(c.x,c.z,ice(c.x,c.z),half,great?q.of(.35,.60):q.of(.09,.20)+.10*half,std::atan2(out.z,out.x)+(off>0?M_PI:0)+q.of(-.8,.8),great?q.of(.45,.85):q.of(.08,.85)*(.45+.55*high),++k);
                if(half>.9){Dice u(seed*131ull+k);for(int j=0;j<6+int(9*half);++j){const double a=u.of(0,6.2832),r=half*u.of(.65,1.35),x=c.x+r*std::cos(a),z=c.z+r*std::sin(a),s=.05+.30*std::pow(u.of(0,1),2.4);const bool lump=u.odds(.75);crag->blocks_.plate(x,z,ice(x,z)+.04,lump?s:s*1.3,lump?s*u.of(.35,.8):s*.35,u.of(0,6.2832),u.of(0,lump?.9:.3),seed*7919u+k*64u+unsigned(j));}}}}}      // rubble that broke off
    }
    void drifts(){
        const auto cover=snowOf(seed);if(!cover->piece.empty())return;const P lee{-std::cos(crag->flow),0,-std::sin(crag->flow)};const auto near=std::make_shared<Record>();const bool fine=Record::near_(*near);const double reach=fine?(near->nx-1)*.5*near->step-1:0;const std::shared_ptr<Crag> rock_=crag;const std::function<double(double,double)> ice=[near,reach,rock_](double x,double z){return std::max(std::abs(x),std::abs(z))<reach?near->at(x,z):rock_->ice0?rock_->ice0(x,z):0.;};footAt=ice;unsigned k=seed*977u;
        ridges(ice);for(const auto& s:crag->blocks_.all)if(s.r>(s.ice?1.1:.45)){const double w=std::min(s.r,.7+.35*s.r);const double l=(2.4+1.9*Stones::pick(s.key,71))*w;cover->drift(s.c+lee*(.86*l),lee,l,1.05*w,(.30+.30*Stones::pick(s.key,72))*w,s.key,ice,true);}
        {   // Where the mountain goes into the ice there is no clean line: the wind banks snow against the rock all round, higher in the lee, broken off where it is swept. Until 24 Dec 2026 rock and ice met in a sharp edge.
            Dice q(seed*104729ull+5);const double most=(g.nx-1)*.5*g.step-20;P was{1e9,0,0};int banks=0;for(double a=0;a<2*M_PI;a+=.004){const P f{std::cos(a),0,std::sin(a)};double r=-1;for(double s=most;s>20;s-=4){const double x=f.x*s,z=f.z*s;if(crag->at(x,z)>ice(x,z)+.3){r=s;break;}}if(r<0)continue;for(double s=r+4;s>r-1;s-=.5)if(crag->at(f.x*s,f.z*s)>ice(f.x*s,f.z*s)+.1){r=s;break;}
                const P at=f*r;const double gap_=q.of(3.2,7);if((at-was).size()<gap_)continue;was=at;bool gate_=false;for(const auto& c:corner)gate_=gate_||std::hypot(c[0]-at.x,c[1]-at.z)<11;if(gate_)continue;const double shelter=.5+.5*f.dot(lee),n=noise3(at.x/38,3.5,at.z/38,seed+91);if(n<.34-.12*shelter)continue;      // swept clean here
                const double e=5;const P gx{crag->at(at.x+e,at.z)-crag->at(at.x-e,at.z),0,crag->at(at.x,at.z+e)-crag->at(at.x,at.z-e)};const P down=gx.dot(gx)>.01?gx.unit()*-1.:f;const double l=q.of(2.6,5.5)*(.7+.8*shelter),w_=q.of(3.2,6.5);cover->drift(at+down*(l*.22),down,l,w_,(.45+1.5*shelter*q.of(.5,1.))*(.6+.8*n),seed*31337u+unsigned(++banks),ice);}      // laid on the ice alone; the rock cuts through it. Laid on the rock as well it tore into white threads on steep faces
            std::fprintf(stderr,"rock: %d banks of snow along the foot\n",banks);}
        (void)k;cover->walls=foot_;
        if(fine){double far=0;for(const auto& c:corner)far=std::max(far,std::hypot(c[0],c[1]));const double r0=front(),cx=std::cos(face),cz=std::sin(face);double x0=1e9,x1=-1e9,z0=1e9,z1=-1e9;for(double u:{r0-12,r0+95.})for(double v:{-85.,85.}){const double x=cx*u-cz*v,z=cz*u+cx*v;x0=std::min(x0,x);x1=std::max(x1,x);z0=std::min(z0,z);z1=std::max(z1,z);}
            x0=std::max(x0,-reach);x1=std::min(x1,reach);z0=std::max(z0,-reach);z1=std::min(z1,reach);if(r0>0&&x1>x0&&z1>z0)cover->field(x0,x1,z0,z1,lee,tracks_,seed*31u+9,ice,[&](double x,double z){const double u=x*cx+z*cz,v=-x*cz+z*cx,e=std::min({u-(r0-12),r0+95-u,85-std::abs(v)});return std::clamp(e/14,0.,1.)*(1+.9*std::clamp(1-(u-r0)/30,0.,1.));});}      // deeper towards the quay, running out into the open ice
        std::fprintf(stderr,"rock: %zu fallen blocks, %zu drifts\n",crag->blocks_.all.size(),cover->piece.size());
    }
    // A wall that carries a street: dressed stone before the plain body, half a metre thick, so windows lie deep. Behind some walls are rooms: their windows stand one above the other in storeys, side by side
    // in a group, and the rest of the wall stays blank. Others hold back only rock: no window, a drain. z: the plain body's outer face; low: foot of the buttress where two stretches meet.
    // The joints are the material's own and fade with distance. Until 22 Dec 2026, 22:00 every stone was a body with a gap of 1 cm: far off single pixels fell into the gaps and looked like scattered holes.
    // Since 24 Dec 2026 no wall stays blank: each stretch is one of four kinds and never the same as its neighbour. Homes: windows over the whole width, every storey its own household. Galleries: walkways of timber on brackets
    // before the storeys, with doors, lamps and rails. Works: high glazed bays, a hoist under the cornice. Holds: only rock behind, so relieving arches stand before it, drains run, melt water freezes on it.
    enum {Homes,Galleries,Works,Holds};int lastWall=-1,walls_[4]={};
    void masonry(double x0,double x1,double y0,double y1,double z,double low){
        const double W=x1-x0,H=y1-y0;if(H<2.2||W<2)return;const double front=z-.55,u_=d.of(0,1);const bool small=H<5||W<7;
        int kind=small?Holds:u_<.34?Homes:u_<.62?Galleries:u_<.80?Works:Holds;if(!small){if(kind==lastWall)kind=(kind+1)%4;lastWall=kind;}++walls_[kind];
        const double pitch=kind==Works?4.2:2.7,want=d.of(0,1);const int m=std::max(1,int(std::lround(H/(kind==Works?5.4:3.6)))),n=std::max(1,int((W-1.8)/pitch)),stone=want<.45?Ashlar:want<.70?Quarry:want<.86?Brick:Granite;const double tall=H/m,left=x0+(W-pitch*n)/2;
        for(int j=0;j<m;++j){const double top_=y1-tall*j,foot=top_-tall;const int skin=m>2&&j==m-1?Quarry:stone;const bool open_=kind!=Holds&&tall>3&&!(j==m-1&&m>2);
            if(!open_){b.box(x0,x1,foot,top_,front,z+.05,skin);continue;}
            const double sill=foot+(kind==Works?.9:1.05),head=kind==Works?top_-1.:sill+std::min(1.6,tall-1.75),trade=d.of(0,1);const int use=kind==Works||trade<.12?Rooms::Craft:trade<.52?Rooms::Living:trade<.76?Rooms::Sleep:trade<.89?Rooms::Study:Rooms::Tea;      // who has this storey: each has its own hours, tone and curtains
            const bool walk=kind==Galleries&&foot-low>3;const int door=walk?std::min(n-1,int(d.of(0,n))):-1;const double h=kind==Works?1.55:.5;double x=x0;
            for(int i=0;i<n;++i){const double c=left+pitch*(i+.5);if(i!=door&&!d.odds(.87))continue;const double lo=i==door?foot+.05:sill,hi=i==door?foot+2.4:head;
                b.box(x,c-h,foot,top_,front,z+.05,skin);x=c+h;b.box(c-h,c+h,foot,lo,front,z+.05,skin);b.box(c-h,c+h,hi,top_,front,z+.05,skin);b.box(c-h-.2,c+h+.2,hi,hi+.26,front-.06,front+.3,Granite);
                if(i==door){b.box(c-h,c+h,lo,hi,front+.30,front+.38,Timber);b.box(c-.22,c+.22,lo+1.45,lo+1.95,front+.27,front+.31,Pane);b.rod({c+.36,lo+1.05,front+.24},{c+.36,lo+1.2,front+.24},.03,Bronze);b.rod({c+h+.5,lo+2.4,front},{c+h+.5,lo+2.5,front-.42},.03,Dark);Houses2::hood(b,{c+h+.5,lo+2.3,front-.42},.13);continue;}
                b.box(c-h,c+h,lo,hi,front+.34,front+.38,use==Rooms::Craft?Workpane:Pane);Rooms::glaze(b.all.back(),int(d.next()%100000),h,(hi-lo)/2,kind==Works?2*h:2.7,use,1,kind==Works?hi-lo+.5:2.85);b.box(c-h-.16,c+h+.16,lo-.18,lo,front-.16,front+.34,Granite);if(kind!=Works){const unsigned r_=unsigned(seed*2654435761u)^unsigned(int(c*97)+int(lo*331)+int(b.at.x*13+b.at.z*7))*40503u;const int look=int((r_>>9)%8u);      // what people do to a window: shutters, a box on the sill, bedding out to air
                    if(look<4)for(int e:{-1,1}){const int m_=look<2?Sage:look==2?Indigo:Timber;b.box(c+e*(h+.27)-.25,c+e*(h+.27)+.25,lo-.02,hi+.02,front-.09,front-.02,m_);for(double y:{.22,.78})b.box(c+e*(h+.27)-.25,c+e*(h+.27)+.25,lo+(hi-lo)*y-.04,lo+(hi-lo)*y+.04,front-.12,front-.08,m_);}
                    if(look==4||look==1){b.box(c-h+.05,c+h-.05,lo-.02,lo+.22,front-.42,front-.12,look==1?Clay:Timber);b.box(c-h+.09,c+h-.09,lo+.17,lo+.235,front-.38,front-.16,Earth);}
                    if(look==5)b.box(c-h*.7,c+h*.7,lo-.75,lo+.03,front-.24,front-.17,(r_>>14)%3u==0?Saffron:(r_>>14)%3u==1?Cloth:Rose);}
                for(int q=1;q<(kind==Works?4:2);++q){const double X=kind==Works?c-h+2*h*q/4:c;b.box(X-.03,X+.03,lo,hi,front+.28,front+.35,Dark);}for(int q=1;q<(kind==Works?3:2);++q){const double Y=kind==Works?lo+(hi-lo)*q/3:lo+(hi-lo)*.62;b.box(c-h,c+h,Y,Y+.05,front+.28,front+.35,Dark);}}
            b.box(x,x1,foot,top_,front,z+.05,skin);
            if(walk){const double out=front-1.9;b.box(x0+.05,x1-.05,foot-.10,foot+.02,out,front+.1,Timber);b.box(x0+.05,x1-.05,foot-.30,foot-.10,out,out+.16,Timber);b.place(kit.lib.rail,{x0+.05,foot,out+.04},0,(W-.1)/6,1,1);
                const int bays=std::max(2,int(W/3.1));for(int i=0;i<=bays;++i){const double X=x0+.25+(W-.5)*i/bays;b.box(X-.09,X+.09,foot-.32,foot-.10,out+.05,front+.05,Timber);b.rod({X,foot-1.45,front-.02},{X,foot-.25,out+.35},.075,Timber);if(j>0)b.rod({X,foot,out+.14},{X,foot+tall-.3,out+.14},.07,Timber);if(i%2==1&&(i+j)%4!=3){const double u=foot+std::min(tall-.55,2.75);b.rod({X,u+.22,front},{X,u+.3,front-.75},.03,Dark);Houses2::hood(b,{X,u,front-.75},.13);}}
                if(j==0){b.loft(top_-1.15,top_-.42,{(x0+x1)/2,front-1.02,W/2,1.08,.03},{(x0+x1)/2,front-.18,W/2,.24,.03},SheetSlate);for(int i=0;i<=bays;++i){const double X=x0+.25+(W-.5)*i/bays;b.rod({X,foot,out+.14},{X,top_-1.1,out+.14},.07,Timber);}}
                for(int i=0;i<4;++i){const double X=x0+W*d.of(.05,.95),l=d.of(.15,.7);b.loft(foot-.30-l,foot-.28,{X,out+.06,.012,.012,.008},{X,out+.06,.045,.045,.02},Snow);}}
            if(kind==Works&&j==0&&d.odds(.7)){const double X=x0+W*d.of(.3,.7),l=d.of(3,std::max(3.5,std::min(9.,top_-low-2)));b.box(X-.14,X+.14,top_-.85,top_-.5,front-3.2,front+.2,Timber);b.rod({X,top_-1.7,front},{X,top_-.8,front-2.2},.07,Dark);b.rod({X,top_-.85,front-2.9},{X,top_-l,front-2.9},.02,Dark);b.box(X-.6,X+.6,top_-l-.95,top_-l,front-3.4,front-2.4,Timber);for(int e:{-1,1})b.box(X+e*.4-.05,X+e*.4+.05,top_-l-.97,top_-l+.02,front-3.42,front-2.38,Dark);}}
        b.box(x0-.3,x1+.3,y1-.02,y1+.42,front-.28,z+.3,Granite);if(m>2)b.box(x0,x1,y1-tall-.12,y1-tall+.12,front-.16,front+.05,Granite);      // cornice and a band under the uppermost storey: snow lies on both
        if(m>2)b.loft(y0-.4,y0+tall*.8,{(x0+x1)/2,front-.45,W/2+.05,.75,.05},{(x0+x1)/2,front-.05,W/2+.05,.2,.05},Quarry);      // the foot leans out, of rough stone
        if(kind==Holds&&!small){const int a=W>11?2:1;const double hw=W/a/2,r=hw-.85,rise=std::min(r,H*.42),spring=y1-1.15-rise;
            for(int q=0;q<a;++q){const double c=x0+hw*(2*q+1);b.arch(c,front-.42,spring,y1-.45,hw,.44,r,rise,Kit::Round,stone);for(int e:{-1,1}){b.box(e>0?c+r:c-hw,e>0?c+hw:c-r,y0-.3,spring,front-.86,front+.02,stone);b.box(e>0?c+r-.1:c-hw-.02,e>0?c+hw+.02:c-r+.1,spring-.3,spring,front-1.0,front+.02,Granite);}
                if(H>8&&d.odds(.6)){const double Y=spring-d.of(.5,1.5);b.rod({c,Y,front+.2},{c,Y,front-.35},.22,Dark);const double fall=std::min(Y-y0,d.of(3,11));for(int i=0;i<5;++i){const double X=c+d.of(-.5,.5),l=fall*d.of(.45,1.),w=d.of(.10,.30);b.loft(Y-l,Y-.1,{X+d.of(-.1,.1),front-.03,w*.25,.03,.02},{X,front-.05,w,.16,.08},Snow);}b.loft(y0-.3,y0+d.of(.5,1.5),{c,front-.4,d.of(1.,1.9),.7,.4},{c,front-.1,.35,.2,.12},Snow);}}}      // the outlet has frozen over
        if(kind!=Works&&H>5){const double c=x0+W*d.of(.06,.94);b.pipe({{c,y1-1.2,front+.1},{c,y1-1.2,front-.22},{c,y0+.6,front-.22}},.12,Rust,.2);for(double y=y0+2;y<y1-2;y+=3.2)b.drum(c,front-.22,y,y+.12,.18,.18,Dark);}
        if(y1-low>4){const double w=d.of(.7,1.0),deep_=d.of(1.3,2.1),h=y1-.9-low;b.loft(low,low+h*.55,{x0,front-deep_*.5,w,deep_*.5+.1,.04},{x0,front-deep_*.36,w*.94,deep_*.36+.1,.04},Ashlar);b.loft(low+h*.55,y1-.9,{x0,front-deep_*.3,w*.86,deep_*.3+.1,.04},{x0,front-.05,w*.8,.15,.04},Ashlar);b.box(x0-w*1.02,x0+w*1.02,low+h*.55-.12,low+h*.55+.12,front-deep_*.8,front,Granite);}
    }
    // Where people may stand, for the tool that sets them down (PERI_ROCK_LIST): its own dice, so that asking changes no stone.
    void folk(double x,double y,double z,double yaw){static const bool on=std::getenv("PERI_ROCK_LIST")!=nullptr;if(!on)return;const P q=b.at+b.turn({x,y,z});std::fprintf(stderr,"LIST folk %.3f %.3f %.3f %.4f\n",q.x,q.y,q.z,b.yaw+yaw);}
    // An ice boat: a hull on three runners, mast, furled sail. x, y, z: middle of the hull on the ice; it lies along z.
    // Where feet should be able to go, corner by corner, for the walking test (place.py walk).
    void path(const char* kind,int i,int k,P local){static const bool on=std::getenv("PERI_ROCK_LIST")!=nullptr;if(!on)return;const P q=b.at+b.turn(local);std::fprintf(stderr,"LIST path %s-%d-%d %.3f %.3f %.3f\n",kind,i,k,q.x,q.y,q.z);}
    void iceboat(double x,double y,double z,int coat){
        b.loft(y+1.1,y+1.9,{x,z,.55,4.6,.4},{x,z,1.15,5.6,.7},Timber);b.loft(y+1.9,y+2.25,{x,z,1.2,5.7,.7},{x,z,1.28,5.85,.75},coat);b.box(x-1.05,x+1.05,y+2.2,y+2.3,z-5.2,z+5.2,Timber);b.loft(y+2.28,y+4.0,{x,z+2.2,.95,1.7,.25},{x,z+2.2,.82,1.5,.25},Plate);for(int e:{-1,1}){b.box(x+e*.9-.04,x+e*.9+.04,y+2.95,y+3.5,z+1.1,z+3.3,Pane);b.box(x+e*4.1-.07,x+e*4.1+.07,y-.02,y+.5,z-2.6,z+.7,Dark);b.rod({x+e*4.1,y+.45,z-1},{x+e*4.1,y+1.05,z-1},.12,Rust);b.rod({x,y+13.6,z-1},{x+e*4.1,y+1.1,z-1},.018,Dark);}
        b.box(x-4.25,x+4.25,y+.95,y+1.15,z-1.35,z-.65,Timber);b.box(x-.07,x+.07,y-.02,y+.5,z+4.2,z+5.9,Dark);b.rod({x,y+.4,z+5},{x,y+1.4,z+5},.11,Rust);b.rod({x,y+2.2,z-1},{x,y+15,z-1},.13,Timber);b.rod({x,y+4.5,z-1},{x,y+4.7,z+5.2},.08,Timber);b.rod({x,y+4.85,z-.8},{x,y+5.0,z+4.9},.25,Cloth);b.rod({x,y+13.6,z-1},{x,y+2.3,z-5.6},.018,Dark);b.rod({x,y+13.6,z-1},{x,y+2.3,z+5.6},.018,Dark);b.rod({x,y+2.2,z+5.2},{x,y+4.2,z+5.2},.04,Dark);Houses2::hood(b,{x,y+4.1,z+5.2},.13);
    }
    // A row of houses under the rock: piers between them and rough arches carry what is above. Only where rock is left above once the thin ceilings are gone, else an arch would carry the sky.
    struct Niche {P at;double yaw,w,deep;};std::vector<Niche> niches;
    void arcade(){
        if(!crag)return;int n=0;for(const Niche& q:niches){b.at=q.at;b.yaw=q.yaw;double from=1e9;for(double z=-3.4;z<q.deep-3.6&&from>1e8;z+=.6){double least=1e9;for(double x:{-.45,0.,.45}){const P p=b.at+b.turn({x*q.w,0,z});least=std::min(least,crag->at(p.x,p.z)-q.at.y);}if(least>17+6)from=z;}      // where the rock over the houses begins
            if(from>1e8)continue;++n;const double r=q.w/2-.6,spring=9.8,rise=std::min(6.2,r);b.arch(0,from+.7,spring,17.3,q.w/2+.05,.75,r,rise,Kit::Round,Quarry);
            for(int e:{-1,1}){b.loft(-.6,spring,{e*(q.w/2),from+.7,.85,.95,.08},{e*(q.w/2),from+.7,.62,.78,.08},Ashlar);b.box(e*q.w/2-.8,e*q.w/2+.8,spring-.35,spring,from-.2,from+1.55,Granite);}}
        b.at={};b.yaw=0;std::fprintf(stderr,"rock: %d of %zu rows of houses lie under the rock, on arches\n",n,niches.size());
    }
    // One street along a contour, its retaining arches down to the rock, and what opens onto it.
    void street(int i){
        const double y=level[size_t(i)];bool hallBefore=true;const auto& run=lane[size_t(i)];
        for(size_t k=0;k<run.size();++k){
            const P mid_=run[k].mid,out=run[k].out;const double w=run[k].w,wide=run[k].wide,spin=turnTo(out);
            b.at=mid_;b.yaw=spin;                                      // local: x along the street, -z towards the valley, y = 0 the street
            b.box(-w/2-.8,w/2+.8,-.5,0,-wide,3,Slab);b.box(-w/2-.8,w/2+.8,-1.4,-.4,-wide+.3,-wide+1.3,Granite);railing(-w/2-.8,w/2+.8,-wide+.2);
            carve(-w/2-.6,w/2+.6,0,17,-wide-1,1.5);carve(-w/2-5,w/2+5,0,17,-wide-16,-3.4);      // before the street nothing of the rock may hang: until 22 Dec 2026 bulges between two houses did, as loose slabs over the roofs
            
            const P edge=mid_+out*(wide-.8);const double under=y-g.at(edge.x,edge.z);if(under>2.5){       // vaults carry the outer edge
                const double foot=-under-3;b.arch(0,-wide+2.2,foot,-.5,w/2+.5,2.2,w/2-1.6,std::min(w*.62,under+1.4),Kit::Round,Ashlar);masonry(-w/2,w/2,foot+std::min(w*.62,under+1.4)+.5,-.5,-wide,foot);}
            {Dice q(seed*52711ull+unsigned(i)*977u+unsigned(k)*31u);for(int e=0;e<2;++e)if(q.odds(.55))folk(q.of(-w*.4,w*.4),0,q.of(-wide+1.6,-wide+4.),q.of(0,6.283));if(q.odds(.3))load(q.of(-w*.3,w*.3),0,-wide+1.15);}
            path("street",i,int(k)/5,{0,0,-wide+3.4});stand(b,-w/2-.8,w/2+.8,-wide+.4,-2.4,0,0);
            {b.rod({0,-.1,-wide+.6},{0,4.2,-wide+.6},.06,Dark);b.rod({0,4.15,-wide+.6},{0,4.5,-wide+1.7},.035,Dark);Houses2::hood(b,{0,4.1,-wide+1.7},.17);if(k%2==0){b.rod({w/2,3.3,-1.6},{w/2,3.45,-2.6},.035,Dark);b.rod({w/2,3.3,-1.6},{w/2,2.6,-1.6},.03,Dark);Houses2::hood(b,{w/2,3.1,-2.6},.15);}}
            const bool hall=!hallBefore&&d.odds(.22);hallBefore=hall;const double wear=double(i)/level.size();
            if(hall)gate(w);
            else if(d.odds(.88)){const double deep=d.of(9,13);carve(-w/2,w/2,-.2,17,-3.5,deep-2.6);niches.push_back({mid_,spin,w,deep});const P c=mid_-out*(deep/2-2.2);b.at={};b.yaw=0;house(kit,b,{c.x,y,c.z},spin,w-.15,deep,3.4*(1+int(d.of(.4,3.9)*(1.15-.5*wear))),wear<.35?0:wear<.7?2:4,seed);++houses;}
            else b.box(-w/2,w/2,-1,d.of(3,6),1.6,3.5,Quarry);
        }
        b.at={};b.yaw=0;
    }
    // The way round the back. Until 24 Dec 2026 the sides and the back of the mountain were bare and at night black. From the ends of the lowest streets a narrow path goes on along the same contour, all the way
    // round: on corbels where the rock is steep, on an arch across a gully, a lamp every few steps, here and there a watch house, a hermit's door in the rock, a seat with a wind wall. Only where the rock allows it.
    int posts=0;double round_=0;
    void patrol(){
        for(size_t i=0;i<level.size();i+=2){const double y=level[i],rest=1-double(i)/double(level.size());if(i&&rest<.35)break;const auto& run=lane[i];if(run.size()<2)continue;Dice q(seed*15485863ull+i*97u);const double a0=std::atan2(run.back().mid.z,run.back().mid.x),a1=std::atan2(run.front().mid.z,run.front().mid.x);double end=a1;while(end<a0+.3)end+=2*M_PI;
            std::vector<P> p;P last=run.back().mid;p.push_back(last);for(const P& n:contour(y,a0+.01,end)){if(n.y<-1e8)continue;const double a=std::atan2(n.z,n.x);if((n-last).size()>9&&(n-last).dot(P{-std::sin(a),0,std::cos(a)})>0){p.push_back(n);last=n;}}p.push_back(run.front().mid);
            int since=0;for(size_t k=0;k+1<p.size();++k){const P t=p[k+1]-p[k],m=(p[k]+p[k+1])*.5;const double w=t.size();if(w>46||w<.5)continue;round_+=w;P out=P{t.z,0,-t.x}.unit();if(out.dot({m.x,0,m.z})<0)out=out*-1.;b.at=m;b.yaw=turnTo(out);const double wide=2.9,h=w/2+.5;carve(-h,h,0,4.6,-wide-1.5,.9);carve(-h,h,0,9,-wide-9,-wide+.2);
                b.box(-h,h,-.38,0,-wide,1.2,Slab);b.box(-h,h,-.75,-.3,-wide+.1,-wide+.55,Granite);stand(b,-h,h,-wide+.25,.8,0,0);railing(-h,h,-wide+.16);
                if(w>15)b.arch(0,-wide/2,-1.2-std::min(w*.32,9.),-.3,w/2+.6,wide/2,w/2-.7,std::min(w*.32,9.)-.2,Kit::Round,Ashlar);
                else for(int e:{-1,1})b.loft(-3.4,-.35,{e*w/4,.2,.42,.5,.1},{e*w/4,-wide/2+.4,.5,wide/2+.2,.1},Quarry);      // corbels: out of the rock and up under the edge
                if(k%2==0||w>15){b.rod({0,0,-wide+.4},{0,3.3,-wide+.4},.055,Dark);b.rod({0,3.25,-wide+.4},{0,3.5,-wide+1.2},.03,Dark);Houses2::hood(b,{0,3.1,-wide+1.2},.16);}
                path("round",int(i),int(k)/6,{0,0,-wide/2+.1});++since;if(w>15||k<2||k+3>p.size()||since<4||!q.odds(.34))continue;since=0;++posts;const double u=q.of(0,1);
                if(u<.45){const double W=std::min(w-.6,q.of(6,8.5));carve(-W/2,W/2,0,9,-.8,5.4);const P c=m-out*3.;const P was=b.at;const double spin=b.yaw;b.at={};b.yaw=0;house(kit,b,{c.x,y,c.z},spin,W,6.4,q.odds(.4)?6.8:3.4,2,seed);++houses;b.at=was;b.yaw=spin;folk(q.of(-2,2),0,-1.7,q.of(0,6.28));}
                else if(u<.75){carve(-1.0,1.0,0,3.1,-1,4.2);for(int e:{-1,1})b.box(e*1.25-.28,e*1.25+.28,-.1,2.7,.55,1.25,Granite);b.arch(0,.9,2.5,4.0,1.55,.36,.95,.95,Kit::Round,Ashlar);b.box(-1.,1.,0,3.3,2.7,2.85,Timber);b.box(-.3,.3,1.4,1.9,2.64,2.7,Pane);Rooms::glaze(b.all.back(),int(q.next()%100000),.3,.25,2.4,Rooms::Sleep,1,2.6);b.rod({0,3.2,1.6},{0,2.75,1.6},.02,Dark);Houses2::hood(b,{0,2.65,1.6},.13);}
                else {b.box(-2.4,2.4,0,1.9,-wide+.1,-wide+.42,Quarry);b.box(-2.5,2.5,1.85,2.0,-wide+.02,-wide+.5,Granite);b.box(-1.7,1.7,.40,.48,-wide+.45,-wide+.9,Timber);for(int e:{-1,1})b.box(e*1.4-.1,e*1.4+.1,0,.4,-wide+.48,-wide+.86,Granite);folk(q.of(-1,1),0,-1.2,3.14);}
            }}
        b.at={};b.yaw=0;std::fprintf(stderr,"rock: a way round the back, %.0f m, %d posts on it\n",round_,posts);
    }
    // The mouth of a hall in the rock: a deep arch, behind it three storeys of glass, so warm air stays inside.
    void gate(double w){
        ++halls;const double half=w/2+.4,H=d.of(14,17),r=half-2.1,spring=H*.38,rise=H-spring-3;carve(-half,half,-.2,H,-4,8);
        b.arch(0,4,spring,H,half,7,r,rise,Kit::Round,Ashlar);for(int e:{-1,1})b.box(e>0?r:-half,e>0?half:-r,-1,spring,-3,11,Ashlar);
        b.box(-half-.3,half+.3,H-.1,H+.8,-3.5,11,Granite);b.box(-r,r,-.2,.12,-3,7.2,Slab);
        const int n=std::max(2,int(2*r/2.4));const double q=2*r/n,high=spring+rise*.98;
        for(double y=.2;y<high-1;y+=4){const double t=std::min(y+3.5,high);
            for(int i=0;i<n;++i){const double x=-r+q*(i+.5);b.box(x-q/2+.08,x+q/2-.08,y,t,7.0,7.06,Workpane);Rooms::glaze(b.all.back(),int(d.next()%100000),q/2,(t-y)/2,q,Rooms::Craft,1,3.5);}
            b.box(-r,r,t,t+.5,6.6,7.6,Granite);}
        for(int i=0;i<=n;++i)b.box(-r+q*i-.09,-r+q*i+.09,0,high,6.7,7.1,Bronze);
        for(int e:{-1,1}){b.rod({e*r*.5,high*.93,2},{e*r*.5,high*.62,2},.02,Dark);Houses2::hood(b,{e*r*.5,high*.60,2},.26);}
    }
    // How the streets run, and where one gets from one to the next: known before anything is built, so that rails stay open and nothing stands in the way.
    struct Lane {P mid,out;double w,wide;};std::vector<std::vector<Lane>> lane;
    struct Tower {P at,out;double yaw,h,foot;P up;int flights;};std::vector<Tower> tower;std::vector<std::array<double,4>> gap;      // gap: a place where the rail is open, and how wide to each side
    static constexpr double newel=1.6,shell=4.1,walk_=2.85;                    // half widths of a stair tower: the pillar in its middle, its outside, the middle of its flights
    // A street does not follow every notch of the rock: its line is the contour drawn smooth over about 25 m, the notch goes under an arch, the spur is cut away. Until 24 Dec 2026 the houses of one stretch stood across the next.
    std::vector<P> contour(double y,double a0,double a1)const{
        const double da=.01;const int n=std::max(2,int((a1-a0)/da)+1);std::vector<double> r(size_t(n),-1);double mean=0;int m=0;for(int i=0;i<n;++i){r[size_t(i)]=radius(a0+da*i,y);if(r[size_t(i)]>0){mean+=r[size_t(i)];++m;}}if(!m)return {};mean/=m;const int w=std::max(2,int(26/std::max(20.,mean)/da));std::vector<P> v;
        for(int i=0;i<n;++i){if(r[size_t(i)]<0){v.push_back({0,-1e9,0});continue;}double s=0,k=0;for(int j=-2*w;j<=2*w;++j){const int q=i+j;if(q<0||q>=n||r[size_t(q)]<0)continue;const double e=std::exp(-2.*j*j/double(w*w));s+=e*r[size_t(q)];k+=e;}const double a=a0+da*i,R=s/k;v.push_back({std::cos(a)*R,y,std::sin(a)*R});}
        return v;
    }
    double quay()const{return std::max(8.,level.front()-13);}
    P corner_(const Tower& t,int k,double y)const{const int q=((k%4)+4)%4;const double x=q<2?walk_:-walk_,z=(q==0||q==3)?walk_:-walk_,c=std::cos(t.yaw),s_=std::sin(t.yaw);return {t.at.x+c*x+s_*z,y,t.at.z-s_*x+c*z};}      // 0 and 3 lie towards the mountain
    void plan(){
        Dice q(seed*7127ull+3);for(size_t i=0;i<level.size();++i){
            const double y=level[i],reach=.95-.5*double(i)/double(level.size()),mid=face+q.of(-.12,.12),wide=q.of(8.2,11);std::vector<P> p;P last{1e9,0,0};
            for(const P& n:contour(y,mid-reach,mid+reach)){if(n.y<-1e8)continue;if(p.empty()||(n-last).size()>14){p.push_back(n);last=n;}}
            std::vector<Lane> v;for(size_t k=0;k+1<p.size();++k){const P t=p[k+1]-p[k],m=(p[k]+p[k+1])*.5;if(t.size()>40)continue;P out=P{t.z,0,-t.x}.unit();if(out.dot({m.x,0,m.z})<0)out=out*-1.;v.push_back({m,out,t.size(),wide});}
            lane.push_back(v);}
        // Stair towers stand before the edge of the lower street, on their own foot, a bridge at the top. For each step up the mountain the best places, never two close together.
        for(int i=-1;i+1<int(level.size());++i){
            const auto& up=lane[size_t(i+1)];const double y0=i<0?quay():level[size_t(i)],y1=level[size_t(i+1)];std::vector<std::pair<double,Tower>> all;
            const auto offer=[&](P at,P out,double extra){double best=1e9;Tower t{at,out,turnTo(out),y1-y0,0,{0,0,0},0};t.at.y=y0;
                for(const Lane& u:up){const P e=u.mid+u.out*u.wide;const P o{at.x-e.x,0,at.z-e.z};const double free=o.dot(u.out),side=o.size();if(free<shell+.4&&std::abs(o.dot(P{-u.out.z,0,u.out.x}))<u.w/2+shell+1){best=1e9;break;}if(side<best&&side<46){best=side;t.up=e;t.up.y=y1;}}
                if(best>1e8)return;const int f=std::max(3,int(std::lround(t.h/1.9)));t.flights=f;while(t.flights%4!=0&&t.flights%4!=3)++t.flights;double low=1e9;for(int e:{-1,1})for(int o:{-1,1}){const P c=at+out*(e*shell)+P{-out.z,0,out.x}*(o*shell);low=std::min(low,g.at(c.x,c.z));}t.foot=i<0?-1:std::min(-1.,low-y0-3);all.push_back({best+extra,t});};
            if(i<0)for(const Lane& u:up)offer(u.mid+u.out*(u.wide+shell+.9),u.out,q.of(0,14)+40*std::abs(std::remainder(std::atan2(u.mid.z,u.mid.x)-face-.12,2*M_PI)));
            else for(const Lane& u:lane[size_t(i)])if(u.w>9.5)offer(u.mid+u.out*(u.wide+shell+.5),u.out,q.of(0,14));
            std::sort(all.begin(),all.end(),[](const auto& a,const auto& c){return a.first<c.first;});const int want=i<0?1:i<int(level.size())/2?2:1;int made=0;
            for(const auto& c:all){bool near_=false;for(const Tower& t:tower)near_=near_||std::hypot(t.at.x-c.second.at.x,t.at.z-c.second.at.z)<(made?55.:17.);if(near_)continue;tower.push_back(c.second);const Tower& t=tower.back();
                gap.push_back({t.up.x,y1,t.up.z,1.7});if(i>=0){const P f=corner_(t,0,y0)-t.out*2.;gap.push_back({f.x,y0,f.z,1.7});}if(++made==want)break;}
        }
        std::fprintf(stderr,"rock: %zu stair towers\n",tower.size());
    }
    // The outer edge of a street: a low kerb of granite and a rail on it, both open where a stair tower or a bridge arrives.
    void railing(double x0,double x1,double z){
        const int n=std::max(1,int((x1-x0)/1.));const auto shut=[&](double x){const P q=b.at+b.turn({x,0,z});for(const auto& o:gap)if(std::abs(o[1]-q.y)<1&&std::hypot(o[0]-q.x,o[2]-q.z)<o[3])return false;return true;};
        for(int i=0;i<n;){if(!shut(x0+(x1-x0)*(i+.5)/n)){++i;continue;}int e=i;while(e<n&&shut(x0+(x1-x0)*(e+.5)/n))++e;const double a=x0+(x1-x0)*i/n,c=x0+(x1-x0)*e/n;b.box(a,c,0,.35,z-.2,z+.2,Granite);for(double h:{.72,1.12})b.rod({a,h,z},{c,h,z},.035,Dark);for(int k=i;k<=e;k+=2){const double x=x0+(x1-x0)*k/n;b.rod({x,.3,z},{x,1.12,z},.03,Dark);}i=e;}
    }
    // A stair tower: four piers, a stout pillar, flights round it from corner to corner, a lamp on every second landing, a copper roof; at its head a bridge to the street above.
    void climb(const Tower& t){
        b.at=t.at;b.yaw=t.yaw;const double H=shell,N=newel,rise=t.h/t.flights,head=t.h+3.7;carve(-H-1.2,H+1.2,-1,head+4,-H-1.2,H+.9);
        if(t.foot<-1.5){b.loft(t.foot,-.4,{0,0,H+1.1,H+1.1,.4},{0,0,H+.35,H+.35,.3},Quarry);if(t.foot<-9)masonry(-H-.3,H+.3,t.foot+5,-1.4,-H-.75,t.foot);}b.box(-H-.35,H+.35,-.5,0,-H-.35,H+.6,Granite);
        b.box(-N,N,0,head,-N,N,Ashlar);for(int e:{-1,1})for(int o:{-1,1}){b.loft(0,head,{e*(H+.05),o*(H+.05),.55,.55,.1},{e*(H-.02),o*(H-.02),.42,.42,.08},Quarry);b.box(e*H-.65,e*H+.65,0,.9,o*H-.65,o*H+.65,Granite);}
        for(int f=0;f<=t.flights;++f){const int k=f%4;const double y=rise*f,x=k<2?walk_:-walk_,z=(k==0||k==3)?walk_:-walk_,m=walk_-N;b.box(x-m,x+m,y-.3,y,z-m,z+m,Slab);stand(b,x-m,x+m,z-m,z+m,y,y);
            const bool open=f==0||f==t.flights;const double X=x>0?H-.08:-H+.08,Z=z>0?H-.08:-H+.08;for(double h:{.55,1.1}){b.rod({X,y+h,z-m},{X,y+h,z+m},.035,Dark);if(!open)b.rod({x-m,y+h,Z},{x+m,y+h,Z},.035,Dark);}
            if(f%2==0)Houses2::hood(b,{x>0?N+.3:-N-.3,y+2.75,z>0?N+.3:-N-.3},.15);
            if(f==t.flights)break;const int k1=(f+1)%4;const double x1=k1<2?walk_:-walk_,z1=(k1==0||k1==3)?walk_:-walk_;const P a{x,0,z},c{x1,0,z1},dir=(c-a).unit(),side=P{dir.z,0,-dir.x}.dot({x+x1,0,z+z1})>0?P{dir.z,0,-dir.x}:P{-dir.z,0,dir.x};
            const int n=std::max(4,int(std::ceil(rise/.18)));for(int s_=0;s_<n;++s_){const P u=(a+c)*.5+dir*(-N+2*N*(s_+.5)/n);const double hx=std::abs(dir.x)>.5?N/n+.03:m,hz=std::abs(dir.x)>.5?m:N/n+.03,Y=y+rise*(s_+1)/n;b.box(u.x-hx,u.x+hx,Y-.42,Y,u.z-hz,u.z+hz,s_%2?Slab:Granite);}
            {const P keep=b.at;const double kept=b.yaw;const P w0=b.at+b.turn((a+c)*.5-dir*N),dw=b.turn(dir);b.at={w0.x,b.at.y+y,w0.z};b.yaw=std::atan2(-dw.z,dw.x);stand(b,0,2*N,-m,m,0,rise);b.at=keep;b.yaw=kept;}
            const P o=side*(m-.08);for(double h:{.55,1.1})b.rod((a+c)*.5+o-dir*N+P{0,y+h,0},(a+c)*.5+o+dir*N+P{0,y+rise+h,0},.035,Dark);}
        for(double y=rise*4;y<t.h-2;y+=rise*4)for(int e:{-1,1}){b.box(-H,H,y-.55,y-.1,e>0?H-.12:-H-.2,e>0?H+.2:-H+.12,Granite);b.box(e>0?H-.12:-H-.2,e>0?H+.2:-H+.12,y-.55,y-.1,-H,H,Granite);}
        b.box(-H-.6,H+.6,head-.1,head+.5,-H-.6,H+.6,Granite);b.loft(head+.5,head+4.2,{0,0,H+.5,H+.5,.2},{0,0,.4,.4,.1},Copper);b.rod({0,head+4.,0},{0,head+6.,0},.08,Bronze);
        {std::vector<P> v;const P in=t.out*-3.6;if(t.foot<-1.5)v.push_back(corner_(t,0,t.at.y)+in);for(int f=0;f<=t.flights;++f)v.push_back(corner_(t,f,t.at.y+rise*f));const int id=int(&t-&tower[0]);const P up=t.up,back=(P{t.up.x,0,t.up.z}).unit()*-2.6;v.push_back(up+back);
            const P keep=b.at;const double kept=b.yaw;b.at={};b.yaw=0;for(const P& q:v)path("tower",id,0,q);
            // the bridge at the top: from the landing to the edge of the street above
            const P l=corner_(t,t.flights,t.at.y+t.h)-t.out*(walk_-N);const P e=up+back*.35,d_=P{e.x-l.x,0,e.z-l.z};const double len=d_.size();const P f=d_.unit();b.at=l-P{0,.02,0};b.yaw=std::atan2(-f.z,f.x);
            carve(-1,len+1,-1.5,5,-2,2);b.box(-.5,len,-.45,0,-1.45,1.45,Slab);stand(b,-.5,len,-1.45,1.45,0,0);for(int o:{-1,1}){b.box(-.3,len,-1.3,-.3,o*1.1-.22,o*1.1+.22,Granite);const double to=std::max(.4,len-1.6);for(double h:{.55,1.12})b.rod({.2,h,o*1.38},{to,h,o*1.38},.035,Dark);for(double x=.2;x<=to;x+=1.5)b.rod({x,0,o*1.38},{x,1.12,o*1.38},.03,Dark);}
            if(len>9){b.arch(len/2,0,-1.3-std::min(len*.35,6.),-1.2,len/2,1.1,len/2-.9,std::min(len*.32,5.4),Kit::Round,Ashlar);}
            b.at=keep;b.yaw=kept;}
        b.at={};b.yaw=0;
    }
    // The cable station: a stout round tower on the shoulder over the highest street, an open wheel hall under its roof.
    P summit(){
        const double y=std::min(top-6,level.back()+34);P c=on(face,y);const P out{std::cos(face),0,std::sin(face)};c=c-out*9.;
        b.loft(y-22,y+2,{c.x,c.z,15,15,5},{c.x,c.z,12.5,12.5,4},Quarry);b.drum(c.x,c.z,y+2,y+3,13.5,13.5,Granite);
        for(int i=0;i<10;++i){const double a=i*M_PI/5;b.loft(y+3,y+11,{c.x+11*std::cos(a),c.z+11*std::sin(a),1.1,1.1,.3},{c.x+11*std::cos(a),c.z+11*std::sin(a),.8,.8,.3},Granite);}
        b.drum(c.x,c.z,y+11,y+12.4,13.2,13.2,Granite);b.dome(c.x,c.z,y+12.4,y+19,12.6,7,.5,SheetBare);b.drum(c.x,c.z,y+3,y+10,3.2,3.2,Ashlar);
        for(int i=0;i<4;++i){const double a=i*M_PI/2+.4;Houses2::hood(b,{c.x+7*std::cos(a),y+9.3,c.z+7*std::sin(a)},.3);}
        return {c.x,y+8,c.z};
    }
    // Houses on stilts out on the ice, a mast, the line to the station and its cabins.
    void outpost(P from,double a,double r){
        const double lift=d.of(9,15);P c{std::cos(a)*(r+radius(a,0)),0,std::sin(a)*(r+radius(a,0))};const double edge=(g.nx-1)*.5*g.step-60;const double k=std::min(1.,edge/std::max(std::abs(c.x),std::abs(c.z)));c=c*k;
        const double ice=g.at(c.x,c.z),y=ice+lift,R=d.of(17,27);
        b.drum(c.x,c.z,y-1.1,y,R,R,Timber);b.drum(c.x,c.z,y-1.7,y-1.05,R*.93,R*.93,Dark);
        const int legs=6+int(R/6);for(int i=0;i<legs;++i){const double q=i*2*M_PI/legs;const P h{c.x+R*.72*std::cos(q),y-1.5,c.z+R*.72*std::sin(q)},f{c.x+R*.95*std::cos(q),0,c.z+R*.95*std::sin(q)};const double low=g.at(f.x,f.z);b.rod(h,{f.x,low-3,f.z},.42,Rust);b.drum(f.x,f.z,low-1,low+.5,1.5,1.5,Granite);}
        const int rails=int(2*M_PI*R/3);for(int i=0;i<rails;++i){const double p=i*2*M_PI/rails,q=(i+1)*2*M_PI/rails;b.rod({c.x+(R-.2)*std::cos(p),y+1.05,c.z+(R-.2)*std::sin(p)},{c.x+(R-.2)*std::cos(q),y+1.05,c.z+(R-.2)*std::sin(q)},.04,Dark);b.rod({c.x+(R-.2)*std::cos(p),y,c.z+(R-.2)*std::sin(p)},{c.x+(R-.2)*std::cos(p),y+1.05,c.z+(R-.2)*std::sin(p)},.035,Dark);}
        const int n=3+int(d.of(0,2.99));for(int i=0;i<n;++i){const double q=a+.9+i*(2*M_PI-1.8)/(n-1);const P out{std::cos(q),0,std::sin(q)};const double w=d.of(6,9);const P h=c+out*(R*.56);house(kit,b,{h.x,y,h.z},turnTo(out*-1.),w,d.of(6,8),3.4*(1+int(d.of(0,2.5))),i%2?2:0,seed);++houses;}
        const P mast{c.x-std::cos(a)*(R-3),y,c.z-std::sin(a)*(R-3)},head=mast+P{0,14,0};b.loft(y-.5,y+14,{mast.x,mast.z,1.1,1.1,.3},{mast.x,mast.z,.6,.6,.2},Rust);b.drum(mast.x,mast.z,y+13,y+13.6,1.8,1.8,Dark);
        const P rope=head+P{0,-.6,0};const double l=(from-rope).size(),sag=l*.035;const P mid=(from+rope)*.5-P{0,2*sag,0};const P side=P{-std::sin(a),0,std::cos(a)}*1.7;
        for(int e:{-1,1}){if(crag)crag->ropes.push_back({from+side*e,mid+side*e,rope+side*e,.045});const double t=e>0?d.of(.2,.45):d.of(.55,.8);const P q=(from*((1-t)*(1-t))+mid*(2*t*(1-t))+rope*(t*t))+side*e;cabin(q,a);}
    }
    // The well house: a stout vault in the rock beside the quay, its head works above, pipes along the lowest street; then the sledges.
    void well(){
        const double y=std::max(8.,level.front()-13),a=face+.30;if(radius(a,y)<0)return;const P m=on(a,y),out{std::cos(a),0,std::sin(a)};b.at=m;b.yaw=turnTo(out);const double low=g.at(m.x+out.x*20,m.z+out.z*20)-y-4;
        b.box(-15,15,low,0,-17,6,Ashlar);masonry(-15,15,std::max(low,-22.),-.6,-17,std::max(low,-22.));b.arch(0,-5,0,17,15,10,11,14,Kit::Round,Ashlar);b.box(-15.4,15.4,16.8,18,-15.5,6,Granite);b.box(-11,11,0,16,4,5.5,Ashlar);
        for(int i=0;i<3;++i){const double x=-6.5+6.5*i;b.drum(x,-3,0,9.5,1.9,1.9,Copper);b.dome(x,-3,9.5,11.2,1.9,1.7,.2,Copper);for(double h=1.5;h<9;h+=2.4)b.drum(x,-3,h,h+.3,2.05,2.05,Rust);b.pipe({{x,11,-3},{x,13.5,-3},{x,13.5,4}},.4,Rust,1);}
        for(int e:{-1,1}){b.loft(17.5,35,{e*9.,-4,2.2,2.2,2.1},{e*9.,-4,1.3,1.3,1.25},Brick);b.ring(e*9.,-4,33,34.4,1.6,1.6,.3,Rust);b.rod({e*8.,15.8,-12},{e*8.,13.6,-12},.03,Dark);Houses2::hood(b,{e*8.,13.4,-12},.3);}
        b.at={};b.yaw=0;P was{1e9,0,0};for(double s=face-.40;s<a;s+=.01){if(radius(s,y)<0)continue;const P q=on(s,y)+P{std::cos(s),0,std::sin(s)}*1.4+P{0,1.6,0};if(was.x<1e8&&(q-was).size()<40)for(int k=0;k<3;++k)b.rod(was+P{0,k*.95,0},q+P{0,k*.95,0},.32,k?Copper:Rust);was=q;}
        const double r0=front();if(r0<0)return;for(int n=0;n<3;++n){const double A=face+d.of(-.35,.25),R=r0+d.of(38,95);const P dir{-std::sin(A),0,std::cos(A)};{const P m_=P{std::cos(A)*R,0,std::sin(A)*R};tracks_.push_back({m_-dir*62.,m_+dir*36.,m_-dir*14.+P{std::cos(A),0,std::sin(A)}*3.,1.3,.15});}for(int i=0;i<5+int(d.of(0,4));++i){                    // sledge trains: a tractor and its sledges
            const P c=P{std::cos(A)*R,0,std::sin(A)*R}+dir*(i*9.5);const double h=g.at(c.x,c.z);b.at={c.x,h,c.z};b.yaw=std::atan2(-dir.z,dir.x);for(int e:{-1,1}){b.box(-4,4,-.1,.18,e*1.3-.14,e*1.3+.14,Dark);b.rod({4,.05,e*1.3},{4.8,.9,e*1.3},.1,Dark);for(double x:{-3.,0.,3.})b.rod({x,.1,e*1.3},{x,.95,e*1.1},.07,Rust);}b.box(-4,4,.95,1.15,-1.5,1.5,Timber);
            if(i==0){b.loft(1.1,3.4,{0,0,3.3,1.45,.4},{-.3,0,2.7,1.3,.4},SheetOchre);b.box(3.0,3.06,2.0,3.0,-1.0,1.0,Pane);b.drum(-2.6,.8,3.2,4.9,.16,.16,Rust);Houses2::hood(b,{3.3,3.35,0},.14);}
            else if(d.odds(.5))for(int k=0;k<3;++k){const double x=-2.6+2.6*k;const int kind=int(d.of(0,2.99));       // crates of several sizes, barrels on end, or a heap under a lashed sheet
                if(kind==0){for(int u=0;u<2;++u)for(int v=0;v<3;++v){const double cx=x-.55+1.1*u,cz=-.85+.85*v,h=d.of(.55,.80),w=d.of(.36,.50);double y=1.15;for(int n=1+int(d.of(0,2.2));n>0;--n){const double s=d.of(-.04,.04);b.box(cx-w+s,cx+w+s,y,y+h-.02,cz-.38-s,cz+.38-s,Timber);for(int e:{-1,1})b.box(cx-w+s-.02,cx+w+s+.02,y+h*.5+e*h*.33-.05,y+h*.5+e*h*.33+.05,cz-.40-s,cz+.40-s,n%2?Dark:Rust);y+=h;}}}
                else if(kind==1){for(int u=0;u<3;++u)for(int v=0;v<3;++v){if(d.odds(.12))continue;const double cx=x-.8+.8*u,cz=-.82+.82*v;const int m=d.odds(.5)?Rust:d.odds(.5)?SheetOchre:SheetSlate;b.drum(cx,cz,1.15,2.08,.35,.35,m);for(double y:{1.17,1.46,1.75,2.04})b.drum(cx,cz,y,y+.04,.37,.37,m);}}
                else {const double h=d.of(.9,1.4);b.loft(1.15,1.15+h*.62,{x,0,1.15,1.28,.25},{x,d.of(-.1,.1),1.05,1.12,.35},SheetSlate);b.loft(1.15+h*.60,1.15+h,{x,0,1.04,1.10,.35},{x+d.of(-.2,.2),d.of(-.2,.2),.45,.40,.3},SheetSlate);for(double y:{.25,.58})b.loft(1.15+h*y,1.15+h*y+.05,{x,0,1.15-.10*y,1.27-.2*y,.3},{x,0,1.15-.10*y,1.27-.2*y,.3},Dark);}
                for(double o:{-.45,.45})for(int e:{-1,1})b.rod({x+o,1.15,e*1.44},{x+o,1.9,e*1.30},.02,Dark);}else {Solid& s=b.put(Cylinder,{0,2.35,0},{1.2,3.6,1.2},Rust);const P u=b.turn({0,1,0}),v=b.turn({1,0,0});s.v=v;s.u=u;s.w=u.cross(v);
                // a tank as it is built: riveted hoops, dished ends in two steps, a manhole, a tap with its wheel, timbers it lies on and straps that hold it
                for(double x:{-3.45,-1.2,1.2,3.45})b.rod({x-.05,2.35,0},{x+.05,2.35,0},1.235,Dark);for(int e:{-1,1}){b.rod({e*3.58,2.35,0},{e*3.74,2.35,0},1.06,Rust);b.rod({e*3.72,2.35,0},{e*3.85,2.35,0},.72,Rust);}
                b.drum(.0,0,3.45,3.72,.34,.34,Dark);b.drum(.0,0,3.70,3.77,.40,.40,Rust);b.rod({-3.8,1.75,.3},{-4.05,1.75,.3},.06,Bronze);b.rod({-4.0,1.75,.3},{-4.03,1.75,.3},.17,Dark);
                for(double x:{-2.4,0.,2.4})for(int e:{-1,1}){b.box(x-.14,x+.14,1.15,1.62,e*.98-.26,e*.98+.26,Timber);b.rod({x+.3,1.15,e*1.42},{x+.3,2.7,e*1.20},.022,Dark);}}
            b.rod({4,.8,0},{5.5,.8,0},.06,Dark);b.at={};b.yaw=0;}}
    }
    // What lies on a small sledge at the quay: barrels, crates or sacks under a rope.
    void load(double x,double y,double z){
        const int kind=int(d.of(0,2.99));
        if(kind==0)for(int u:{-1,1})for(int v:{-1,1}){const double cx=x+.44*u,cz=z+.40*v;const int m=d.odds(.5)?Rust:SheetOchre;b.drum(cx,cz,y,y+.88,.33,.33,m);for(double h:{.02,.42,.82})b.drum(cx,cz,y+h,y+h+.04,.35,.35,m);}
        else if(kind==1)for(int u:{-1,1})for(int v:{-1,1}){double h=y;for(int n=1+int(d.of(0,1.8));n>0;--n){const double w=d.of(.33,.42),s=d.of(-.04,.04),e=d.of(.42,.62);b.box(x+.45*u-w+s,x+.45*u+w+s,h,h+e-.02,z+.40*v-.35,z+.40*v+.35,Timber);for(double o:{.16,.84})b.box(x+.45*u-w+s-.02,x+.45*u+w+s+.02,h+e*o-.04,h+e*o+.04,z+.40*v-.37,z+.40*v+.37,n%2?Dark:Rust);h+=e;}}
        else for(int n=0;n<9;++n){const double w=n<4?.42:.30,cx=x+(n<6?(n%2?.45:-.45):0)+d.of(-.08,.08),cz=z+(n<6?-.5+.5*(n/2):-.3+.3*(n-6))+d.of(-.05,.05),h=y+(n<6?0:.30);b.loft(h,h+.17,{cx,cz,w,.20,.18},{cx,cz,w+.05,.26,.20},Timber);b.loft(h+.17,h+.34,{cx,cz,w+.05,.26,.20},{cx,cz,w-.08,.13,.12},Timber);}
    }
    void cabin(P q,double a){
        b.at=q-P{0,4.2,0};b.yaw=-a;b.rod({0,2.5,0},{0,4.2,0},.06,Dark);b.loft(-.1,2.5,{0,0,2.1,1.25,.35},{0,0,1.9,1.1,.35},Plate);
        for(int e:{-1,1}){b.box(-1.5,1.5,.95,2.0,e*1.24-.03,e*1.24+.03,Pane);b.box(-2.0,2.0,.8,.92,e*1.27-.04,e*1.27+.04,Bronze);}
        Houses2::hood(b,{0,2.05,0},.10);b.at={};b.yaw=0;
    }
    // At the foot, where the ice breaks against the rock: a quay on arches that keeps clear of it.
    void harbour(){
        const double y=std::max(8.,level.front()-13);std::vector<P> p;for(double a=face-.42;a<face+.42;a+=.004){if(radius(a,y)<0)continue;const P q=on(a,y);if(p.empty()||(q-p.back()).size()>18)p.push_back(q);}
        for(size_t k=0;k+1<p.size();++k){const P t=p[k+1]-p[k],m=(p[k]+p[k+1])*.5;const double w=t.size();if(w>45)continue;P out=P{t.z,0,-t.x}.unit();if(out.dot({m.x,0,m.z})<0)out=out*-1.;b.at=m;b.yaw=turnTo(out);
            const P far=m+out*22.;const double low=g.at(far.x,far.z)-y;b.box(-w/2-1,w/2+1,-1.2,0,-24,3,Slab);stand(b,-w/2-1,w/2+1,-23.5,-11,0,0);const bool steps_=k==p.size()/2;
            // Gates to the vaults under the quay, where sledges go in from the ice: piers up to the spring, a round arch, a dressed wall with its storeys above. Until 22 Dec 2026, 23:00 the arch sprang 4 m under the ice and only its crown showed.
            const double r_=std::min(w/2-2,d.of(4.2,6.4)),spring_=low+std::clamp((-low-5)*.22,.4,3.2),rise_=std::max(1.6,std::min(r_,-spring_-3.));for(double z:{-20.,-9.}){b.arch(0,z,spring_,-1.1,w/2+.8,z<-15?3:2,r_,rise_,Kit::Round,Ashlar);for(int e:{-1,1})b.box(e>0?r_:-w/2-.8,e>0?w/2+.8:-r_,low-4,spring_,z-(z<-15?3:2),z+(z<-15?3:2),Ashlar);}
            masonry(-w/2,w/2,spring_+rise_+.7,-1.6,-23,low-2);for(int e:{-1,1}){b.box(e*(r_+.5)-.62,e*(r_+.5)+.62,low-2,spring_,-23.7,-22.6,Granite);b.box(e*(r_+.5)-.8,e*(r_+.5)+.8,spring_-.1,spring_+.35,-23.9,-22.6,Granite);}
            {const P a=b.at+b.turn({0,0,-19}),c=b.at+b.turn({0,0,-40}),e=b.at+b.turn({(k%2?1.:-1.)*22,0,-72});if(k%2==0)tracks_.push_back({a,e,c,.62,.075});}
            if(crag){const P f=b.at+b.turn({0,0,-22});crag->clear.push_back({f.x,f.z,w/2+13});const P t_=b.turn({1,0,0});for(int e:{-1,1})for(int o=0;o<2;++o){const P q=b.at+b.turn({e*(r_+.8+(w/2-r_)*(.25+.6*o)),0,-24.1-d.of(0,.5)});corner.push_back({q.x,q.z,d.of(1.8,4.2),d.of(.35,1.2),std::atan2(t_.z,t_.x)});}for(int e:{-1,1}){const P u=b.at+b.turn({e*(r_+.3),0,-24.0}),v=b.at+b.turn({e*(w/2+.3),0,-24.0});foot_.push_back({u.x,u.z,v.x,v.z});}}      // drifts along the foot of the wall, the gate stays free
            for(int c=0;c<3;++c)for(int e:{-1,1})b.box(e>0?r_+.05*c:-w/2-.3,e>0?w/2+.3:-r_-.05*c,c?low+.95*c-.02:low-2,low+.95*(c+1),-23.55-.42+.13*c,-22.9,c%2?Ashlar:Granite);      // three courses of great stones, each set back a hand's breadth
            b.rod({0,spring_+rise_+.9,-23.6},{0,spring_+rise_+1.05,-24.7},.035,Dark);Houses2::hood(b,{0,spring_+rise_+.9,-24.7},.17);
            if(k%2==0&&!steps_){b.rod({0,spring_+rise_,-15},{0,spring_+rise_-1.1,-15},.03,Dark);Houses2::hood(b,{0,spring_+rise_-1.2,-15},.22);}if(!steps_)b.place(kit.lib.rail,{-w/2,0,-23.8},0,w/6,1,1);b.box(-w/2-.9,w/2+.9,-.35,.12,-24.35,-23.5,Granite);
            // What a quay needs: bollards on the edge, timbers against the hulls, steps down to the ice, a crane.
            for(double x=-w/2+1.5;x<w/2;x+=5.2){b.drum(x,-23.0,.1,.62,.2,.2,Dark);b.drum(x,-23.0,.58,.74,.3,.3,Dark);}
            for(int e:{-1,1})for(double x:{w/2-.5,w/2-1.3})b.box(e*x-.16,e*x+.16,low+1,-1.2,-24.15,-23.5,Timber);
            // The ice has frozen to the piers and drifts lie between them; icicles under the edge; sledges tied up below, two and two.
            for(double z:{-20.,-9.})for(int e:{-1,1}){const P f=b.at+b.turn({e*(w/2-.6),0,z});const double ice=g.at(f.x,f.z)-y,up=d.of(.7,1.7);if(ice<-3)b.loft(ice-1,ice+up,{e*(w/2-.6),z,d.of(2.3,3.1),z<-15?4.3:3.2,.9},{e*(w/2-.6),z,1.5,z<-15?3.3:2.3,.7},Snow);}
            for(double x=-w/2+.4;x<w/2;x+=d.of(.35,1.3)){const double l=d.of(.25,1.3);b.loft(-1.2-l,-1.15,{x,-23.9,.015,.015,.01},{x,-23.9,.05,.05,.03},Snow);}
            // The quay is a working place: storehouses along its back, freight in rows, people; ice boats with their sails furled lie before every other gate.
            {Dice q(seed*40487ull+unsigned(k)*131u);const P was=b.at;const double spin=b.yaw;const P c=was+b.turn({0,0,-6.5});bool free_=true;for(const Tower& t:tower)free_=free_&&std::hypot(t.at.x-c.x,t.at.z-c.z)>w/2+10;if(w>9&&free_&&q.odds(.75)){b.at={};b.yaw=0;house(kit,b,{c.x,y,c.z},spin,w-q.of(1.5,4),8,3.4*(1+int(q.of(.6,2.6))),2,seed);++houses;b.at=was;b.yaw=spin;}
                if(!steps_)for(int r_=0;r_<2;++r_)for(double x=-w/2+1.6;x<w/2-1.4;x+=2.5)if(q.odds(.45))load(x,0,-13.6-2.6*r_);for(int e=0;e<4;++e)if(q.odds(.7))folk(q.of(-w*.42,w*.42),0,q.of(-22.3,-19.8),q.of(0,6.283));
                if(k%2){const double x=q.of(-2,2),Z=-24-q.of(15,20);const P f=b.at+b.turn({x,0,Z});double ice=-1e9;for(double o:{-4.,0.,4.}){const P v=b.at+b.turn({x+o,0,Z});ice=std::max(ice,g.at(v.x,v.z)-y);}(void)f;if(ice<-2.5)iceboat(x,ice+.05,Z,q.odds(.4)?SheetRed:q.odds(.5)?SheetOchre:SheetSlate);}}
            if(k%2==0)for(int m_=0;m_<2;++m_){const double x=-w/4+m_*w/2+d.of(-.8,.8);const P f=b.at+b.turn({x,0,-28.5});const double ice=g.at(f.x,f.z)-y;if(ice>-2.5)continue;for(int e:{-1,1})b.box(x+e*.9-.09,x+e*.9+.09,ice-.1,ice+.2,-32,-25.4,Dark);b.box(x-1.2,x+1.2,ice+.55,ice+.7,-31.6,-25.8,Timber);for(double z:{-31.,-28.7,-26.4})for(int e:{-1,1})b.rod({x+e*.9,ice+.15,z},{x+e*.8,ice+.58,z},.05,Rust);
                for(int q=0;q<3;++q)if(d.odds(.7))load(x,ice+.7,-30.7+1.9*q);b.rod({x,ice+.7,-25.8},{x+.5,.4,-23.0},.025,Dark);}
            // Down to the ice in two flights on their own solid masonry, a landing where they turn.
            if(steps_){const int n_=std::max(6,int(-low/.19)),half_=n_/2;const double go=.31,x0=-w/2+1,x1=x0+go*half_,mid=-.19*half_;const double zA=-24.95,zB=-27.8;
                // One flight on piers and round arches: every bay as high as its lowest step allows, low ones solid. from: x of the first step, way: +1 or -1, top: height there.
                const auto flight=[&](double from,int way,double top,int steps,double z,double deep){const int bay=11;for(int s=0;s<steps;s+=bay){const int e=std::min(steps,s+bay);const double xa=from+way*go*s,xb=from+way*go*e,l=std::min(xa,xb),h=std::max(xa,xb),over=top-.19*e-.45,half=(h-l)/2,room=over-low;
                        for(int q=s;q<e;++q){const double u=from+way*go*q,v=from+way*(go*(q+1)+.04);b.box(std::min(u,v),std::max(u,v),over-.1,top-.19*(q+1),z-deep,z+deep,Granite);}
                        if(room<3.4||e-s<bay){b.box(l,h,low-2,over,z-deep,z+deep,Ashlar);continue;}
                        const double r=half-.55,rise=std::min(r,room-2.2),spring=over-.55-rise;b.arch((l+h)/2,z,spring,over,half,deep,r,rise,Kit::Round,Ashlar);for(int o:{-1,1}){b.box(o>0?h-.55:l,o>0?h:l+.55,low-2,spring,z-deep,z+deep,Ashlar);b.box(o>0?h-.68:l-.1,o>0?h+.1:l+.68,spring-.12,spring+.16,z-deep-.1,z+deep+.1,Granite);b.box(o>0?h-.8:l-.2,o>0?h+.2:l+.8,low-2,low+1.1,z-deep-.22,z+deep+.1,Granite);}
                        if(room>13)b.box(l,h,low+room*.42,low+room*.42+.5,z-deep*.8,z+deep*.8,Ashlar);}};
                flight(x0,1,0,half_,zA,1.5);flight(x1,-1,mid,n_-half_,zB,1.3);{const P a=b.at+b.turn({x1-go*(n_-half_)+1.5,0,-29.3}),c=b.at+b.turn({x1+2.8,0,-29.4}),e=b.at+b.turn({x1+2.8,0,-24});foot_.push_back({a.x,a.z,c.x,c.z});foot_.push_back({c.x,c.z,e.x,e.z});}
                b.box(x1,x1+2.6,low-2,mid,-29.1,-23.4,Ashlar);b.box(x1-.1,x1+2.75,mid-.3,mid+.02,-29.25,-23.4,Granite);for(double y=low+3.2;y<mid-1;y+=3.4)b.box(x1-.06,x1+2.68,y,y+.24,-29.2,-23.4,Granite);b.box(x1-.25,x1+2.85,low-2,low+1.4,-29.4,-23.4,Granite);
                b.rod({x1+2.3,mid,-28.8},{x1+2.3,mid+3.1,-28.8},.05,Dark);Houses2::hood(b,{x1+2.3,mid+3.1,-28.8},.18);{const double xe=x1-go*(n_-half_)-1.2;b.rod({xe,low-1,-27.8},{xe,low+3.4,-27.8},.06,Dark);Houses2::hood(b,{xe,low+3.4,-27.8},.18);}
                const auto line=[&](P a,P c,int n){b.rod(a+P{0,1,0},c+P{0,1,0},.04,Dark);b.rod(a+P{0,.5,0},c+P{0,.5,0},.025,Dark);for(int s=0;s<=n;++s){const P q=a+(c-a)*(double(s)/n);b.rod(q-P{0,.2,0},q+P{0,1,0},.03,Dark);}};
                line({x0,0,-26.4},{x1,mid,-26.4},std::max(2,half_/6));line({x1,mid,-29},{x1-go*(n_-half_),mid-.19*(n_-half_),-29},std::max(2,half_/6));line({x1,mid,-29},{x1+2.5,mid,-29},2);line({x1+2.5,mid,-29},{x1+2.5,mid,-23.8},3);}
            else if(k%3==0){const double x=d.of(-2,2),turn_=d.of(-.8,.8),c_=std::cos(turn_),s_=std::sin(turn_);const P top_{x,7.4,-19},tip{x+9.5*s_,11.2,-19-9.5*c_};b.drum(x,-19,0,.5,1.7,1.7,Granite);b.loft(.4,3.2,{x,-19,1.2,1.2,.2},{x,-19,1.05,1.05,.2},SheetOchre);b.rod({x,3.0,-19},top_,.26,Rust);
                b.rod({x,3.2,-19},tip,.13,Rust);b.rod(top_,tip,.05,Dark);b.rod(top_,{x-2.6*s_,3.4,-19+2.6*c_},.05,Dark);b.box(x-2.6*s_-.7,x-2.6*s_+.7,2.6,3.6,-19+2.6*c_-.6,-19+2.6*c_+.6,Dark);b.rod(tip,{tip.x,4.2,tip.z},.03,Dark);b.box(tip.x-.9,tip.x+.9,3.0,4.1,tip.z-.7,tip.z+.7,Timber);Houses2::hood(b,{x,6.9,-19.5},.16);}{for(double x:{-w/4,w/4}){b.rod({x,0,-22.4},{x,5,-22.4},.08,Dark);b.rod({x,4.95,-22.4},{x,5.2,-21.4},.04,Dark);Houses2::hood(b,{x,4.8,-21.4},.2);}b.rod({w/2,0,-11.9},{w/2,4.4,-11.9},.07,Dark);b.rod({w/2,4.35,-11.9},{w/2,4.6,-12.9},.04,Dark);Houses2::hood(b,{w/2,4.2,-12.9},.18);      // before the stores
                for(int e:{-1,1}){const P f=b.at+b.turn({e*w/3,0,-34});const double ice=g.at(f.x,f.z)-y;if(ice>-3)continue;b.rod({e*w/3,ice-1.5,-34},{e*w/3,ice+3.6,-34},.09,Timber);b.rod({e*w/3,ice+3.5,-34},{e*w/3,ice+3.7,-33.1},.04,Dark);Houses2::hood(b,{e*w/3,ice+3.3,-33.1},.18);}}}
        b.at={};b.yaw=0;
    }
};
}
