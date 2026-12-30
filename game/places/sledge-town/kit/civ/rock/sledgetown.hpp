#pragma once
#include <initializer_list>
// SLEDGE TOWN (Glacia). The ice moves, so the town moves too: every house stands on a sledge of its own. For the dark season the sledges are drawn up in curved rows,
// backs to the wind, each row in the lee of the one before; the great tractors stand ready at the open end. Between the rows run plank ways on short legs; heat comes from
// the boiler sledge in the middle through lagged pipes on trestles. Upwind a fence of slats catches the drift. Nothing is founded: everything rests on runners on the measured ice.
#include "civ/works/plume.hpp"
#include "ground.hpp"
#include "snowcover.hpp"
#include "driftlaw.hpp"
namespace civ::rock {
struct SledgeTown {
    HouseKit& kit;Record g;unsigned seed;Dice d;Build b;int houses=0,sledges=0,tractors=0,special=0,given=0;bool quiet=false;
    struct Tread {double ax,az,ex,ez,l,half,pitch;};struct Treads {std::vector<Tread> all;std::map<std::array<int,2>,std::vector<int>> cell;
        void add(P a,P b,double half,double pitch){const double x=b.x-a.x,z=b.z-a.z,l=std::max(1e-6,std::hypot(x,z));all.push_back({a.x,a.z,x/l,z/l,l,half,pitch});std::map<std::array<int,2>,int> in;for(double s=-1;s<=l+1;s+=1)for(double o=-half-1;o<=half+1.01;o+=.5)in[{int(std::floor((a.x+x/l*s-z/l*o)/4)),int(std::floor((a.z+z/l*s+x/l*o)/4))}]=1;for(const auto& c:in)cell[c.first].push_back(int(all.size())-1);}
        double at(double x,double z,double px)const{const auto c=cell.find({int(std::floor(x/4)),int(std::floor(z/4))});if(c==cell.end())return .5;double r=2;for(int k:c->second){const Tread& t=all[size_t(k)];const double s=(x-t.ax)*t.ex+(z-t.az)*t.ez,o=std::abs((x-t.ax)*t.ez-(z-t.az)*t.ex);if(s<-.1||s>t.l+.1||o>t.half+.12)continue;
            double q=std::clamp((o/t.half-.42)/.5,0.,1.);if(t.pitch>0){const double j=std::abs(s/t.pitch-std::floor(s/t.pitch+.5))*t.pitch,w=std::max(.022,.6*px);q=std::max(q,(.35+.65*q)*std::exp(-j*j/(w*w))*std::min(1.,.022/w*1.6));}r=std::min(r,q);}return r>1?.5:r;}};
    std::shared_ptr<Treads> treads=std::make_shared<Treads>();Dice own;double wind,yard=0;P lee,side;std::shared_ptr<SnowCover> cover;bool lay=false;double wallNow=0,roofNow=0,beamNow=1;std::vector<std::array<double,2>> tops;DriftLaw drifts;Blown air;std::vector<SnowCover::Track> trails;std::vector<std::array<P,2>> lanes;      // the plank ways, for the trodden snow beside them
    SledgeTown(HouseKit& k,Record r,unsigned s):kit(k),g(std::move(r)),seed(s),d(s*4789ull+43),own(s*7331ull+5){
        cover=snowOf(seed);lay=cover->piece.empty();wind=d.of(0,2*M_PI);air=blown();if(air.known)wind=std::atan2(air.z,air.x);lee={std::cos(wind),0,std::sin(wind)};cover->wind=lee;/* coldWorld */{const auto near_=std::make_shared<Record>(g);footAt=[near_](double x,double z){return near_->at(x,z);};}side={-lee.z,0,lee.x};const int rows=4+int(d.of(0,2.99));
        for(int i=0;i<rows;++i)row(i,rows);yard=(rows-1)/2*38.+19;boiler(on(-14,yard));      // always in the yard between two rows, never in a row: until 23 Dec 2026 its drums ran through two sledges in towns with an even number of rows
        {const auto t_=treads;restAt=[t_](double x,double z,double px){return t_->at(x,z,px);};}
        fence();
        for(int i=0;i<3+int(d.of(0,2.99));++i)tractor(on(rows*22.+95+d.of(0,30),-40.+i*24),d.of(-.12,.12));
        train(-20+d.of(0,25),(rows-1)*38.+27);
        parked(rows);edge(rows);
        if(lay&&!lanes.empty()){      // where people walk every day the ice is not bare: crusted snow with the wind's steps, cracks, a path trodden beside the planks and the ruts of hand sledges; it runs out into the open ice
            double x0=1e9,x1=-1e9,z0=1e9,z1=-1e9;std::vector<SnowCover::Track> path;for(const auto& l:lanes){for(const P& p:l){x0=std::min(x0,p.x-15);x1=std::max(x1,p.x+15);z0=std::min(z0,p.z-15);z1=std::max(z1,p.z+15);}
                path.push_back({l[0],l[1],(l[0]+l[1])*.5,.95,.04});path.push_back({l[0]+lee*2.5,l[1]+lee*2.5,(l[0]+l[1])*.5+lee*2.9,.22,.17});path.push_back({l[0]+lee*5.4,l[1]+lee*5.4,(l[0]+l[1])*.5+lee*5.1,.42,.07});}
            const double most=(g.nx-1)*.5*g.step-10;for(const auto& t:trails)for(const P& p:{t.a,t.b}){x0=std::min(x0,p.x-12);x1=std::max(x1,p.x+12);z0=std::min(z0,p.z-12);z1=std::max(z1,p.z+12);}
            path.insert(path.end(),trails.begin(),trails.end());const auto off=[](double x,double z,const P& a,const P& b){const double ex=b.x-a.x,ez=b.z-a.z,s=std::clamp(((x-a.x)*ex+(z-a.z)*ez)/std::max(1e-6,ex*ex+ez*ez),0.,1.);return std::hypot(x-a.x-s*ex,z-a.z-s*ez);};
            cover->field(std::max(x0,-most),std::min(x1,most),std::max(z0,-most),std::min(z1,most),lee,path,seed*31u+9,[this](double x,double z){return g.at(x,z);},[&](double x,double z){double q=1e9;for(const auto& l:lanes)q=std::min(q,off(x,z,l[0],l[1]));for(const auto& t:trails)q=std::min(q,off(x,z,t.a,t.b)+5);return std::clamp((14-q)/8,0.,1.);});
            // Thin snow farther out, so the town does not stand on a white plate with an edge: the wind drags what it takes from the drifts over the bare ice, in patches that grow fewer. How far (120 m down the wind, 45 m to the sides and against it) is ASSUMED.
            {const double a_=lee.x,b_=lee.z;cover->field(-most,most,-most,most,lee,{},seed*37u+5,[this](double x,double z){return g.at(x,z);},[&](double x,double z){double q=1e9;for(const auto& o:drifts.all){const double ex=x-o.at.x,ez=z-o.at.z,u=ex*a_+ez*b_,v=std::abs(-ex*b_+ez*a_);q=std::min(q,std::hypot(u>0?u/120:u/45,std::max(0.,v-o.half)/45));}
                double w=1e9;for(const auto& l:lanes)w=std::min(w,off(x,z,l[0],l[1]));if(w<11||q>1)return 0.;return std::clamp((w-11)/6,0.,1.)*(1.30-1.25*q);},.5,40);}}
        const P q=on(0,19);std::fprintf(stderr,"rock: street 0 at %.0f %.0f %.0f, the town looks to %.2f %.2f\n",q.x,q.y,q.z,lee.x,lee.z);
    }
    // What wind and sledges leave round a town (fault 311): without it the houses ended in a cut line on bare ice.
    void edge(int rows){
        if(!lay)return;Dice q(seed*52711ull+17);const double half=(g.nx-1)*.5*g.step-20,last=(rows-1)*38.;const auto ground=[this](double a,double c){return g.at(a,c);};
        const auto free=[&](P p,double reach){if(std::abs(p.x)>half-reach||std::abs(p.z)>half-reach)return false;for(const auto& l:lanes){const double ex=l[1].x-l[0].x,ez=l[1].z-l[0].z,t=std::clamp(((p.x-l[0].x)*ex+(p.z-l[0].z)*ez)/std::max(1e-6,ex*ex+ez*ez),0.,1.);if(std::hypot(p.x-l[0].x-t*ex,p.z-l[0].z-t*ez)<reach+3)return false;}return true;};
        drifts.wind=lee;drifts.seed=seed*193u+5;for(const auto& l:lanes)drifts.clear.push_back({l[0],l[1],1.5});
        for(auto& o:drifts.all)for(const auto& r:drifts.all)if(r.row==o.row&&&r!=&o){const double a=(r.at-o.at).dot(o.along);double& on_=a<0?o.before:o.after;on_=std::max(on_,std::abs(a)+r.half-o.half);}
        drifts.lay(*cover,ground);
        // Trails: from, way and length in the town's own directions (u along the rows, v down the wind). A ridge on either side, 3.9 m from the middle as the sledges are wide.
        std::vector<P> goals=air.goals;if(goals.empty())goals={on(-430,60),on(rows*22.+330,-60)};
        for(const P& goal:goals){const Obstacle* from=nullptr;double best=1e18;for(const auto& o:drifts.all){const double r=std::hypot(o.at.x-goal.x,o.at.z-goal.z);if(r<best){best=r;from=&o;}}if(!from)break;
            const P to=P{goal.x-from->at.x,0,goal.z-from->at.z}.unit(),start=from->at+to*(from->half+5);double u=start.dot(side),v=start.dot(lee),a=std::atan2(to.dot(lee),to.dot(side));const double all=std::max(0.,best-from->half-12);
            for(double s=0;s<all;){const double step=q.of(8.5,12);a+=q.of(-.05,.05);{const P h=on(u,v),l{goal.x-h.x,0,goal.z-h.z};a+=.12*std::remainder(std::atan2(l.dot(lee),l.dot(side))-a,2*M_PI);}      // wanders a little, but gets there
                const P dir=(side*std::cos(a)+lee*std::sin(a)).unit(),off=dir.cross({0,1,0});const double left=1-.45*s/all;
                {const P here_=on(u,v),then=here_+dir*step;if(free(here_,1)&&free(then,1))trails.push_back({here_,then,(here_+then)*.5+off*q.of(-.25,.25),3.1,.38});}(void)left;      // two runners, as far apart as those of the sledges
                u+=std::cos(a)*step;v+=std::sin(a)*step;s+=step;}}
    }
    static bool list_(){static const bool on=std::getenv("PERI_ROCK_LIST")!=nullptr;return on;}      // where people can walk, for whoever sets them down: metres of the town
    std::vector<Copy> copies(){std::vector<Copy> r=packed(kit,b);std::fprintf(stderr,"rock: sledge town %u, %d sledges with %d houses, %d special, %d tractors, %zu pieces\n",seed,sledges,houses,special,tractors,r.size());return r;}
    // Drifted snow round x,z in the frame of b: low lobes, each lying on the measured ice under it, so that their rims run out flat. hy: about how high it stands.
    void heap(double x,double z,double hx,double hy,double hz){heap(x,z,hx,hy,hz,d);}
    void heap(double x,double z,double hx,double hy,double hz,Dice& d){
        double sum=0;for(int i=0;i<9;++i){(void)d.of(-.4,.4);sum+=d.of(.8,1.15);(void)d.of(.75,1.1);(void)d.of(-.5,.5);}      // as many throws as before: the town stands where it stood
        const P q=b.at+b.turn({x,0,z}),ex=b.turn({1,0,0});const double along=std::abs(ex.dot(lee));if(lay)cover->drift(q,lee,1.35*(hx*along+hz*(1-along)),1.25*(hz*along+hx*(1-along)),.62*hy*sum/9,snowDice(q).next()>>1,[this](double a,double c){return g.at(a,c);});}
    // One track of a crawler: pads round a flat loop, road wheels inside. half: flat length on the ice, high: height of the loop.
    void belt(double z,double half,double high,double wide){
        const double r=high/2,round=M_PI*r,all=4*half+2*round;const int n=int(all/.21);
        for(int i=0;i<n;++i){double s=all*i/n,x,y,a;if(s<2*half){x=-half+s;y=0;a=0;}else if((s-=2*half)<round){a=s/r;x=half+r*std::sin(a);y=r-r*std::cos(a);}else if((s-=round)<2*half){x=half-s;y=high;a=M_PI;}else{s-=2*half;a=M_PI+s/r;x=-half+r*std::sin(a);y=r-r*std::cos(a);}
            Solid& q=b.put(Box,{x,y,z},{.085,.035,wide},Dark);const P u=b.turn({std::cos(a),std::sin(a),0}),w=b.turn({0,0,1});q.u=u;q.w=w;q.v=w.cross(u);}
        const int m=std::max(3,int(2*half/(1.5*r)));for(int i=0;i<=m;++i){const double x=-half+2*half*i/m,R_=r*(i==0||i==m?.88:.70);Solid& q=b.put(Cylinder,{x,i==0||i==m?r:R_+.04,z},{R_,wide*.72,R_},Rust);const P v=b.turn({0,0,1}),u=b.turn({0,1,0});q.v=v;q.u=u;q.w=u.cross(v);}
        b.box(-half,half,r*.75,r*1.35,z-wide*.35,z+wide*.35,Dark);}
    // Two rows of pressed snow bars behind something on tracks, on the measured ice. from,to: metres behind the middle of b's frame.
    void tracks(double from,double to,double apart,double wide){for(double x=from;x<to;x+=.62)for(int e:{-1,1}){const P q=b.at+b.turn({-x,0,e*apart});const double y=g.at(q.x,q.z)-b.at.y;b.box(-x,-x+.30,y-.15,y+.018,e*apart-wide,e*apart+wide,Snow);}}
    // u along the row (across the wind), v down the wind
    P on(double u,double v)const{const P p=side*u+lee*v;return {p.x,g.at(p.x,p.z),p.z};}
    void runners(double half,double wide,double deck){
        for(int e:{-1,1}){const double z=e*wide;b.box(-half,half,-.25,.12,z-.32,z+.32,Dark);b.rod({half,-.05,z},{half+1.6,1.5,z},.28,Dark);b.box(-half+.4,half-.4,deck-.75,deck-.25,z-.22,z+.22,Rust);
            for(double x=-half+1;x<half;x+=3.4){b.rod({x,.1,z},{x+1.3,deck-.5,z},.13,Rust);b.rod({x+2.6,.1,z},{x+1.3,deck-.5,z},.13,Rust);}}
        for(double x=-half+1.2;x<half;x+=3.4)b.box(x-.16,x+.16,deck-.5,deck-.2,-wide-.6,wide+.6,Rust);b.box(-half,half,deck-.2,deck,-wide-1.1,wide+1.1,Timber);
        // Under the deck a beam runs all round, hung from the deck, low enough that nobody walks in under it. Where the wind and its snow come from, boards close the gap above it: a cold floor is a cold house.
        // On the lee side only some bays are boarded, the ends stay open; runners and struts stay to be seen below: it is a sledge.
        const double edge_=wide+.98;const auto ice=[&](double x,double z){const P q=b.at+b.turn({x,0,z});return g.at(q.x,q.z)-b.at.y;};Dice nail(seed*3571ull+unsigned(std::lround(b.at.x*8))*19ull+unsigned(std::lround(b.at.z*8))*7ull);
        double low=1e9;for(double x=-half;x<=half;x+=1.)for(int e:{-1,1})low=std::min(low,ice(x,e*edge_));for(double z=-edge_;z<=edge_;z+=1.)for(int e:{-1,1})low=std::min(low,ice(e*half,z));
        const double beam=std::min(deck-.62,low+1.2);beamNow=beam;const double top_=deck-.2;const int bays=std::max(2,int((2*half-.2)/3.4+.5));const double bay=(2*half-.2)/bays;
        for(int e:{-1,1}){const double z=e*edge_;const bool weather_=b.turn({0,0,double(e)}).dot(lee)<0;
            for(int k=0;k<bays;++k){const double x=-half+.1+k*bay;b.box(x+.006,x+bay-.006,beam,beam+.15,z-.05,z+.05,Timber);b.box(x-.045,x+.045,beam-.03,top_,z-e*.14-.045,z-e*.14+.045,Timber);}
            const int rows_=int((top_-beam-.15)/.232);
            for(int from=0;from<bays;){int to=weather_?bays:from+1+int(nail.of(0,1.99));to=std::min(to,bays);const bool shut=weather_||nail.odds(.42);
                if(shut)for(int r=0;r<rows_;++r)for(double a=-half+.1+from*bay-nail.of(0,2.4),l=-half+.1+from*bay,h=-half+.1+to*bay;a<h;){const double c=a+nail.of(2.3,3.6),x0=std::max(a,l),x1=std::min(c-.008,h);a=c;if(x1-x0<.05)continue;const double t=.026+.012*nail.of(0,1),y1=top_-.232*r-.004*nail.of(0,1);b.box(x0,x1,y1-.222,y1,z-t,z+t,Timber);}
                from=to;}}
        for(int e:{-1,1})for(int k:{-1,1}){const double x=e*(half-.06);b.box(x-.05,x+.05,beam,beam+.15,k<0?-edge_+.06:.006,k<0?-.006:edge_-.06,Timber);b.box(x-.045,x+.045,beam-.03,top_,k*(edge_*.5)-.045,k*(edge_*.5)+.045,Timber);}
    }
    // One row: sledges end to end along a shallow curve, open towards the lee.
    void row(int i,int rows){
        const double v0=i*38.,bend=d.of(.0016,.0026),reach=62+22.*(1-std::abs(2.*i/(rows-1)-1));P way{1e9,0,0};
        for(double u=-reach;u<reach;){
            const double half=d.of(8.5,12.5),m=u+half;const double v=v0+bend*m*m,t=2*bend*m;P p=on(m,v);const P x=(side+lee*t).unit();{double lo=1e9,hi=-1e9;for(double a:{-1.,-.5,0.,.5,1.})for(double c:{-7.,0.,9.}){const double y=on(m+a*half,v+c).y;lo=std::min(lo,y);hi=std::max(hi,y);}if(hi-lo>2.6){u+=6;way.x=1e9;continue;}}      // no sledge stands across a step or a crevasse
            p.y=.5*(on(m-half*.7,v0+bend*(m-half*.7)*(m-half*.7)).y+on(m+half*.7,v0+bend*(m+half*.7)*(m+half*.7)).y)+.1;
            const double yaw=std::atan2(-x.z,x.x),deck=d.of(1.7,2.1);b.at=p;b.yaw=yaw;runners(half,3.1,deck);++sledges;if(list_()){const P A=b.at+b.turn({-half,deck,0}),B=b.at+b.turn({half,deck,0});std::fprintf(stderr,"LIST deck %.2f %.2f %.2f %.2f %.2f %.2f wide 8.4\n",A.x,A.y,A.z,B.x,B.y,B.z);}
            const double front=b.turn({0,0,-1}).dot(lee)>0?-1:1;                                                       // doors look to the lee
            int extra=-1;for(int k=0;k<3;++k)if(!(given>>k&1)&&i==(k==0?rows/2:k==1?rows-1:std::max(0,rows/2-1))&&m>(k==2?-16:14)){extra=k;given|=1<<k;break;}const int before=houses;std::vector<Solid> keep;const size_t snowKeep=cover->piece.size();if(extra>=0){keep=b.all;quiet=true;}
            for(double a=-half+.5;a<half-4.5;){const double w=std::min(d.of(5.2,8.),half-.3-a);if(w<4.5)break;b.at={};b.yaw=0;const P c=p+turned(yaw,{a+w/2,0,front*-.9});const double wallWas=wallNow,roofWas=roofNow;const bool first=a<-half+.51;if(first)tops.clear();hut({c.x,p.y+deck,c.z},front<0?yaw:yaw+M_PI,w-.15,5.6);tops.push_back({a+w/2,deck+wallNow+roofNow});if(list_()&&!quiet){const P A=p+turned(yaw,{a+w/2,0,front*2.1});std::fprintf(stderr,"LIST house %.2f %.2f %.2f front %.3f %.3f wide %.2f\n",A.x,p.y+deck,A.z,turned(yaw,{0,0,front}).x,turned(yaw,{0,0,front}).z,w-.15);}++houses;b.at=p;b.yaw=yaw;
                if(!first){const double x0=a-.30,x1=a+.10,top=deck+std::min(wallWas,wallNow),up=std::min(roofWas,roofNow)-.12;b.box(x0,x1,deck,top,front*-.9-2.66,front*-.9+2.66,Timber);      // a boarded passage from house to house: without it a slot of 35 cm, too narrow to get out of
                    Solid& s=b.put(Cylinder,{(x0+x1)/2,top,front*-.9},{2.66,(x1-x0)/2,up},SheetSlate);const P u_=b.turn({0,0,1}),v_=b.turn({1,0,0});s.u=u_;s.v=v_;s.w=u_.cross(v_);}
                a+=w+.2;}
            if(extra>=0){b.all=std::move(keep);if(lay)cover->piece.resize(snowKeep);quiet=false;++special;houses=before+1;b.at={p.x,p.y+deck,p.z};b.yaw=front<0?yaw:yaw+M_PI;if(extra==0)kitchen(half);else if(extra==1)workshop(half);else school(half);b.at=p;b.yaw=yaw;}
            treads->add(p+turned(yaw,{-half,0,front*3.05}),p+turned(yaw,{half,0,front*3.05}),1.05,0);const double gapA=-half+.86,gapB=-half+2.54;for(double a=-half;a<half-1;a+=2.4)if(a<gapA-.1||a>gapB+.1)b.rod({a,deck,front*4.05},{a,deck+1.05,front*4.05},.035,Dark);for(double x:{gapA,gapB})b.rod({x,deck,front*4.05},{x,deck+1.05,front*4.05},.04,Dark);b.rod({-half,deck+1.05,front*4.05},{gapA,deck+1.05,front*4.05},.035,Dark);b.rod({gapB,deck+1.05,front*4.05},{half,deck+1.05,front*4.05},.035,Dark);      // open where the stairs come up
            const double lampX=d.of(-half*.6,half*.6);b.rod({lampX,deck,front*4.0},{lampX,deck+3.,front*4.0},.05,Dark);Houses2::hood(b,{lampX,deck+3.,front*4.0},.18);
            // Stairs with closed treads from the deck to the measured ice: no step higher than 21 cm, as many as the ground asks for.
            const double tread=.28;const auto iceAt=[&](double z){const P q=b.at+b.turn({-half+1.7,0,front*z});return g.at(q.x,q.z)-b.at.y;};int steps=5;while(steps<18&&(deck-iceAt(4.12+steps*tread))/steps>.21)++steps;const double footZ=4.12+steps*tread,rise=(deck-iceAt(footZ))/steps,slope=rise/tread;const P stairFoot=b.at+b.turn({-half+1.7,deck-steps*rise,front*footZ});
            if(list_()){const P A=b.at+b.turn({-half+1.7,deck,front*4.1});std::fprintf(stderr,"LIST stairs %.2f %.2f %.2f %.2f %.2f %.2f wide 1.6\n",A.x,A.y,A.z,stairFoot.x,stairFoot.y,stairFoot.z);}
            treads->add(b.at+b.turn({-half+1.7,0,front*4.1}),stairFoot,.80,0);for(int s=1;s<steps;++s){const double z0=4.12+(s-1)*tread,z1=z0+tread+.03,y=deck-s*rise;b.box(-half+.90,-half+2.50,y-rise-.03,y,std::min(front*z0,front*z1),std::max(front*z0,front*z1),Timber);}
            for(double x:{gapA,gapB}){const double run=steps*tread;b.rod({x,deck-.16,front*4.12},{x,deck-.16-slope*(run-.1),front*(4.02+run)},.07,Timber);for(double q:{.5,.94})b.rod({x,deck-slope*run*q-.1,front*(4.12+run*q)},{x,deck-slope*run*q+.98,front*(4.12+run*q)},.03,Dark);b.rod({x,deck+1.02,front*4.05},{x,deck+.96-slope*run*.96,front*(4.12+run*.96)},.03,Dark);}      // cheeks that carry the treads, and a rail on both sides
            // the wind packs snow against the runners on its own side and leaves a short tongue behind the end of the sledge
            const bool lies_=lay;{const bool lies=lay;lay=false;for(int k=0;k<4;++k)heap(-half+(k+.5)*half/2+d.of(-1,1),-front*d.of(4.2,5.4),d.of(2.6,4.6),d.of(.5,1.35),d.of(1.8,3.2));lay=lies;Dice wind_(seed*7121ull+unsigned(i)*67u+unsigned(m+500));
                // no two banks alike: a few lobes of their own height and depth that run into each other, some reach over the gap to the next sledge, some places are swept bare
                lay=false;const int lobes=2+int(wind_.of(0,2.99));for(int k=0;k<lobes;++k){const double w=2*half/lobes,at_=-half+(k+wind_.of(.15,.85))*w+(k==0?-1:k==lobes-1?1:0)*wind_.of(0,1.9),hx=w*wind_.of(.60,1.15),hy=std::pow(wind_.of(.30,1.),1.4)*1.45,hz=wind_.of(1.1,1.7)+1.3*hy,z=wind_.of(4.0,4.5)+.35*hz;if(wind_.odds(.84))heap(at_,-front*z,hx,hy,hz,wind_);}
                // snow blown over the ice in the lee: thin streaks along the wind that end in nothing
                if(lay)for(int k=0;k<8;++k){const P q=b.at+b.turn({wind_.of(-half-2,half+2),0,(wind_.odds(.5)?1:-1)*wind_.of(5.2,10.5)});const double l=wind_.of(1.6,4.2);cover->drift(q,lee,l,l*wind_.of(.22,.42),wind_.of(.07,.13),unsigned(wind_.next()),[this](double a,double c){return g.at(a,c);});}}heap(half+.6,front*d.of(3.,4.2),d.of(1.1,1.7),d.of(.4,.8),d.of(2.4,3.2));
            lay=lies_;b.rod({half+1.2,.9,0},{half+3.,.9,0},.12,Dark);b.at={};b.yaw=0;
            {Obstacle o;o.at=p;o.along=turned(yaw,{1,0,0});o.half=half;o.top=tops;double T=0;for(const auto& t:tops)T+=t[1]/tops.size();o.gap=beamNow/std::max(1.,T);o.row=i;drifts.all.push_back(o);
                drifts.clear.push_back({p+turned(yaw,{-half+1.7,0,front*4.2}),stairFoot,1.1});drifts.clear.push_back({stairFoot,p+lee*8.6,1.0});}
            // the way in the lee of the row: planks on legs, the pipe beside it
            const P w=p+lee*8.6;const P q{w.x,g.at(w.x,w.z)+.55,w.z};if(way.x<1e8){lanes.push_back({way,q});const P f=q-way;const double l=std::hypot(f.x,f.z);b.at=way;b.yaw=std::atan2(-f.z,f.x);const int n=std::max(1,int(l/2));Dice post(seed*9973ull+unsigned(i)*131u+unsigned(u+500));      // dice of its own: the town must not move because of a snow collar
                treads->add(way,q,.95,l/(6*n));
                const double wayIn=(stairFoot-way).dot(b.turn({1,0,0}));      // opposite the stairs the planks are open on both sides
                for(int k=0;k<n;++k){const double x0=l*k/n,x1=l*(k+1)/n,straight=f.y*(k+.5)/n;const P under_=b.at+b.turn({(x0+x1)/2,0,0});const double h=std::max(straight,g.at(under_.x,under_.z)-b.at.y+.32);if(list_()){const P A=b.at+b.turn({x0,h,0}),B=b.at+b.turn({x1,h,0});std::fprintf(stderr,"LIST walk %.2f %.2f %.2f %.2f %.2f %.2f wide 1.9\n",A.x,A.y,A.z,B.x,B.y,B.z);}      // never in the snow: lifted where the ice stands higher between two sledges
                for(int s=0;s<6;++s)b.box(x0+(x1-x0)*s/6+.015,x0+(x1-x0)*(s+1)/6-.015,h-.06,h,-.95+d.of(0,.05),.95-d.of(0,.05),Timber);for(int e:{-1,1}){b.box(x0,x1,h-.24,h-.06,e*.72-.05,e*.72+.05,Dark);if(k%2==0){const P leg=b.at+b.turn({x0+.1,0,e*.72});const double foot=g.at(leg.x,leg.z)-b.at.y;b.rod({x0+.1,std::min(h-.3,foot-.35),e*.72},{x0+.1,h-.1,e*.72},.055,Dark);const double wide_=post.of(.24,.40),high_=post.of(.045,.07),long_=wide_*post.of(1.4,2.1);if(lay)cover->drift(leg+lee*(.32*long_),lee,1.25*long_,1.35*wide_,2.1*high_,unsigned(post.next()),[this](double a,double c){return g.at(a,c);});}}      // down to the measured ice, with the snow that gathers round a post
                if(k%2==0){if(std::abs(x0+.1-wayIn)>.9)b.rod({x0+.1,h,-.98},{x0+.1,h+1.0,-.98},.03,Dark);if(k+2<=n&&(x0+.1>wayIn+.9||x0+.1+2*l/n<wayIn-.9))b.rod({x0+.1,h+.95,-.98},{std::min(l,x0+.1+2*l/n),h+.95,-.98},.022,Cloth);}}
                {      // The pipe rises over the way from the stairs to the planks and down again: such a loop also gives the pipe room when the cold shortens it. Thick joints where it bends and where two lengths meet.
                    const P to=stairFoot-way;const double lx=to.dot(b.turn({1,0,0}));const auto line=[&](double x){return P{x,1.1+f.y*x/l,1.75};};const auto joint=[&](P at){b.put(Oval,at,{.34,.34,.34},Rust);};joint(line(0));joint(line(l));
                    if(lx>2.2&&lx<l-1.8){const double x0=lx-1.35,x1=lx+1.35;const P A=line(x0),B=line(x1),up{0,2.15,0};b.rod(line(0),A,.27,Copper);b.rod(A,A+up,.27,Copper);b.rod(A+up,B+up,.27,Copper);b.rod(B+up,B,.27,Copper);b.rod(B,line(l),.27,Copper);for(const P& q:{A,A+up,B+up,B})joint(q);
                        for(double x:{x0-.45,x1+.45}){const P q=b.at+b.turn({x,0,1.75});b.rod({x,g.at(q.x,q.z)-b.at.y-.3,1.75},{x,line(x).y+.1,1.75},.09,Dark);}
                        const int k=std::clamp(int(lx/l*n),0,n-1);const P under_=b.at+b.turn({l*(k+.5)/n,0,0});const double h=std::max(f.y*(k+.5)/n,g.at(under_.x,under_.z)-b.at.y+.32);for(int e:{-1,1}){b.box(lx-.8,lx+.8,h-.34,h-.27,e>0?.96:-1.38,e>0?1.38:-.96,Timber);for(double x:{lx-.7,lx+.7})b.box(x-.05,x+.05,h-.75,h-.34,e>0?1.05:-1.30,e>0?1.30:-1.05,Dark);}}      // a low step up onto the planks from either side
                    else b.rod(line(0),line(l),.27,Copper);}
                b.at={};b.yaw=0;}
            way=q;u+=2*half+3.4;
        }
    }
    // Snow on a round roof, made by wind and heat. The wind comes over the back (+z): thin and torn there and at the ridge, deep lobes on the lee side (-z), an edge that hangs over the eaves, a hole where a stove pipe
    // melts it (heat: x of the pipes), icicles where the melt runs down. y0,z0: middle of the roof's ellipse, Z half its width, R its rise. s: dice of its own, so the town never moves because of snow.
    void blanket(double x0,double x1,double y0,double z0,double Z,double R,std::initializer_list<double> heat,double heatZ,double deep,Dice& s){
        if(lay)cover->roof(b.at+b.turn({0,y0,z0}),b.turn({1,0,0}),{0,1,0},b.turn({0,0,1}),x0,x1,Z,R,std::vector<double>(heat),heatZ-z0,deep*1.15,unsigned(s.next()));
        eaves(x0,x1,y0+.10,z0-Z-.05,heat,deep,s,false);
    }
    // The snow's edge over the lee eaves and the icicles under it. y,z: where the edge lies.
    void eaves(double x0,double x1,double y,double z,std::initializer_list<double> heat,double deep,Dice& s,bool lip=true){
        if(lip)for(double x=x0+.4;x<x1-.3;x+=s.of(.65,1.2)){if(!s.odds(.84))continue;const double a=std::min(s.of(.55,1.1),std::min(x-x0,x1-x)+.1),h=deep*s.of(.45,.8),c=s.of(.22,.42),up=s.of(-.03,.05);b.put(Oval,{x,y+up,z},{a,h,c},Snow);}
        for(double x=x0+.2;x<x1-.15;x+=s.of(.10,.42)){double q=1e9;for(double h:heat)q=std::min(q,std::abs(x-h));const double warm=std::exp(-q*q/2.6);if(!s.odds(.13+.30*warm))continue;
            const double small=s.of(.05,.15),long_=std::pow(s.of(0,1),2.3)*(.10+.50*warm),off=s.of(-.10,.05),l=small+long_,r=.008+.020*l;b.loft(y-.03-l,y,{x,z+off,.003,.003,.002},{x,z+off,r,r,r*.6},Icicle);}
    }
    Dice snowDice(P at)const{return Dice(seed*6151ull+unsigned(std::lround(at.x*8))*73856093ull+unsigned(std::lround(at.z*8))*19349663ull);}
    // A hut that stands on a sledge: a round back against the wind, thick clad walls, small windows with shutters, a stove; ropes over the roof hold it on the deck.
    void hut(P at,double yaw,double w,double deep){
        const P was=b.at;const double turn=b.yaw;b.at=at;b.yaw=yaw;const double hx=w/2,hz=deep/2;const bool high=d.odds(.34);const double wall=high?d.of(4.7,5.3):d.of(2.1,2.6),R=hz*d.of(.62,.9);
        wallNow=wall;roofNow=R;const int skin_[5]={SheetOchre,SheetSlate,Timber,Rust,SheetBare};const int m=skin_[int(d.of(0,4.99))],trim=m==Timber?SheetSlate:Timber;
        b.box(-hx,hx,0,wall,-hz,hz,m);for(double x=-hx;x<=hx+.01;x+=w/std::max(2,int(w/1.1)))for(int e:{-1,1})b.box(x-.05,x+.05,.05,wall,e*hz-.05,e*hz+.05,trim);b.box(-hx-.06,hx+.06,-.02,.34,-hz-.07,hz+.07,Dark);
        const auto barrel=[&](double x0,double x1,double r,double up,int mat){Solid& s=b.put(Cylinder,{(x0+x1)/2,wall,0},{r,(x1-x0)/2,up},mat);const P u=b.turn({0,0,1}),v=b.turn({1,0,0});s.u=u;s.v=v;s.w=u.cross(v);};
        barrel(-hx,hx,hz+.02,R,m==SheetBare?SheetSlate:SheetBare);for(double f:{.12,.5,.88})barrel(-hx+w*f-.06,-hx+w*f+.06,hz+.09,R+.07,Rust);                       // the roof and its bands
        const double thick=d.of(.12,.34);                              // how much snow this roof has; laid on below, once the stove pipe is known
        for(int e:{-1,1})for(double f:{.12,.88}){b.rod({-hx+w*f,wall+.1,e*(hz+.08)},{-hx+w*f,.05,e*(hz+.55)},.022,Dark);}
        const auto pane=[&](double x,double y,double hw,double hh,int use){const double z=-hz;b.box(x-hw-.12,x+hw+.12,y-hh-.12,y-hh,z-.16,z+.05,trim);b.box(x-hw-.12,x+hw+.12,y+hh,y+hh+.12,z-.22,z+.05,trim);for(int e:{-1,1})b.box(x+e*(hw+.06)-.06,x+e*(hw+.06)+.06,y-hh,y+hh,z-.16,z+.05,trim);
            b.box(x-hw,x+hw,y-hh,y+hh,z-.07,z-.03,Workpane);Rooms::glaze(b.all.back(),int(d.next()%100000),hw,hh,2.6,use,1,2.5);if(d.odds(.6))for(int e:{-1,1})if(d.odds(.8))b.box(x+e*(hw*1.5+.16)-hw*.5,x+e*(hw*1.5+.16)+hw*.5,y-hh-.05,y+hh+.05,z-.11,z-.06,trim);};
        const double door=(d.odds(.5)?1:-1)*(hx-1.15);b.box(door-.62,door+.62,0,2.2,-hz-.5,-hz,trim);b.box(door-.46,door+.46,.06,2.02,-hz-.56,-hz-.48,Timber);b.box(door-.8,door+.8,2.2,2.32,-hz-1.0,-hz+.1,SheetBare);Houses2::hood(b,{door,2.1,-hz-.78},.09);   // a porch box keeps the cold out
        const int n=std::max(1,int((w-2.2)/1.9));for(int i=0;i<n;++i){const double x=door>0?-hx+.9+(w-2.6)*(i+.4)/n:hx-.9-(w-2.6)*(i+.4)/n;pane(x,1.45,d.of(.26,.38),d.of(.28,.4),d.odds(.5)?Rooms::Living:Rooms::Kitchen);}
        if(high){const int k=std::max(2,int(w/2));for(int i=0;i<k;++i)if(d.odds(.8))pane(-hx+w*(i+.5)/k,wall-1.15,.27,.36,Rooms::Sleep);b.box(-hx-.04,hx+.04,2.55,2.67,-hz-.09,hz+.09,trim);}
        const double c=d.of(-.3,.3)*w,q=wall+R*.8;b.drum(c,.5,q-.4,q+1.2,.13,.13,Dark);b.ring(c,.5,q+1.1,q+1.55,.15,.15,.035,Rust);if(!quiet)works::plume(b,"soot","hearth",{c,q+1.57,.5},.22,9,.12);
        {Dice s(seed*4451ull+unsigned(std::lround(at.x*8))*7919ull+unsigned(std::lround(at.z*8))*104729ull);b.yaw=yaw+M_PI;const int posts=std::max(2,int(w/1.1));const double pitch=w/posts;      // the weather side, dice of its own
            const auto lookout=[&](double y,int use){const double x=-hx+pitch*(int(s.of(0,posts-.001))+.5),hw=std::min(.23,pitch*.5-.20),hh=.19,z=-hz;b.box(x-hw-.09,x+hw+.09,y-hh-.09,y-hh,z-.12,z+.05,trim);b.box(x-hw-.09,x+hw+.09,y+hh,y+hh+.09,z-.20,z+.05,trim);for(int e:{-1,1})b.box(x+e*(hw+.045)-.045,x+e*(hw+.045)+.045,y-hh,y+hh,z-.12,z+.05,trim);b.box(x-hw,x+hw,y-hh,y+hh,z-.07,z-.03,Workpane);Rooms::glaze(b.all.back(),int(s.next()%100000),hw,hh,2.6,use,1,2.5);};
            if(s.odds(.62))lookout(1.66,s.odds(.5)?Rooms::Living:Rooms::Kitchen);if(high&&s.odds(.7))lookout(wall-1.0,Rooms::Sleep);b.yaw=yaw;}
        {Dice s=snowDice(at);blanket(-hx+.08,hx-.08,wall,0,hz+.02,R,{c},.5,thick,s);}
        if(d.odds(.45)){const double x=d.of(-.3,.3)*w;b.box(x-.6,x+.6,0,d.of(.8,1.3),hz+.1,hz+.6,Timber);}                                                         // stores on the windward side
        if(d.odds(.3)){b.rod({-c,q,.2},{-c,q+d.of(2.2,4),.2},.03,Dark);}
        b.at=was;b.yaw=turn;
    }
    // ---- Three houses the whole town uses, each filling a sledge. In their frame y = 0 is the deck and -z the lee, where the doors are.
    void vault(double x0,double x1,double y,double r,double up,int m,double z=0){Solid& s=b.put(Cylinder,{(x0+x1)/2,y,z},{r,(x1-x0)/2,up},m);const P u=b.turn({0,0,1}),v=b.turn({1,0,0});s.u=u;s.v=v;s.w=u.cross(v);}
    void glass(double x,double y,double z,double hw,double hh,int use,double tall,int trim,int bars){b.box(x-hw,x+hw,y-hh,y+hh,z-.07,z-.03,Workpane);Rooms::glaze(b.all.back(),int(own.next()%100000),hw,hh,2*hw+.6,use,std::clamp(int(hw),1,3),tall);if(use==Rooms::Tea)b.all.back().s[7]=1;      // the hall where all eat keeps its lamps on by day: in the dark season nobody turns them off
        b.box(x-hw-.12,x+hw+.12,y-hh-.12,y-hh,z-.2,z+.05,trim);b.box(x-hw-.12,x+hw+.12,y+hh,y+hh+.12,z-.24,z+.05,trim);for(int i=0;i<=bars;++i){const double q=x-hw+2*hw*i/bars;b.box(q-.05,q+.05,y-hh,y+hh,z-.14,z+.03,trim);}}
    void door(double x,double z,double w,int m){b.box(x-w-.16,x+w+.16,0,2.35,z-.5,z,Timber);b.box(x-w,x+w,.05,2.1,z-.56,z-.48,m);b.box(x-w-.35,x+w+.35,2.35,2.48,z-1.1,z+.1,SheetBare);Houses2::hood(b,{x,2.24,z-.85},.10);}
    // The kitchen: everybody eats here in the dark season. A long room with a row of wide panes, two big stoves, benches at the door.
    void kitchen(double half){
        const double hx=half-1.2,hz=3.5,wall=3.1;b.box(-hx,hx,0,wall,-hz+1,hz,Timber);b.box(-hx-.07,hx+.07,-.02,.4,-hz+.93,hz+.07,Dark);vault(-hx-.3,hx+.3,wall,hz-.35,2.0,SheetSlate,.5);{Dice s=snowDice(b.at);blanket(-hx-.2,hx+.2,wall,.5,hz-.35,2.0,{-hx*.35,hx*.62},1.2,.26,s);}
        const int n=std::max(3,int((2*hx-4.2)/2.6));for(int i=0;i<n;++i)glass(-hx+3.4+(2*hx-4.2)*(i+.5)/n,1.55,-hz+1,(2*hx-4.2)/n*.5-.22,.72,Rooms::Tea,2.9,SheetOchre,3);door(-hx+1.5,-hz+1,.75,SheetRed);
        for(double x:{-hx*.35,hx*.62}){b.loft(wall+.8,wall+4.3,{x,1.2,.55,.55,.03},{x,1.2,.42,.42,.03},Brick);b.ring(x,1.2,wall+4.2,wall+4.6,.40,.40,.12,Rust);works::plume(b,"soot","kitchen",{x,wall+4.62,1.2},.56,14,.22);}
        for(double x=-hx+3.1;x<hx-.4;x+=own.of(.28,.6)){(void)own.of(.35,.75);(void)own.odds(.6);}      // until 23 Dec 2026 strips of meat hung on a line here: before the warm panes they looked like wooden teeth. The dice still fall, so the town stays as it is
        for(double x:{-hx+3.6,hx*.2}){b.box(x-1,x+1,.42,.5,-hz+.15,-hz+.55,Timber);for(int e:{-1,1})b.box(x+e*.8-.06,x+e*.8+.06,0,.42,-hz+.2,-hz+.5,Timber);}
        for(int i=0;i<9;++i)for(int j=0;j<4-i%2;++j)b.rod({hx-3.6+i*.32,.16+j*.29,hz+.1},{hx-3.6+i*.32,.16+j*.29,hz+.65},.14,Timber);}      // firewood on the weather side
    // The workshop: open to the lee, a beam crane that reaches out over the ice, a crawler's track on its hook, benches under working lamps.
    void workshop(double half){
        const double hx=half-1.6,hz=3.4,wall=4.6;b.box(-hx,hx,0,wall,hz-.25,hz,SheetSlate);for(int e:{-1,1})b.box(e>0?hx-.25:-hx,e>0?hx:-hx+.25,0,wall,-hz+1.2,hz,SheetOchre);b.box(-hx,-hx*.1,0,wall,-hz+1.2,-hz+1.4,SheetRed);
        for(int i=0;i<=4;++i){const double x=-hx+2*hx*i/4;b.box(x-.13,x+.13,0,wall,-hz+1.0,-hz+1.26,Rust);b.box(x-.10,x+.10,wall-.3,wall,-hz+1,hz,Rust);}
        b.loft(wall,wall+.14,{0,.55,hx+.3,hz-.3,.02},{0,.55,hx+.3,hz-.3,.02},SheetBare);b.loft(wall+.14,wall+.36,{0,.55,hx+.05,hz-.55,.1},{0,.55,hx-.5,hz-1.1,.3},Snow);{Dice s=snowDice(b.at);eaves(-hx-.2,hx+.2,wall+.2,.55-hz+.3,{-hx*.6},.26,s);}
        const double cx=hx*.45;for(int e:{-1,1})b.box(cx+e*1.9-.12,cx+e*1.9+.12,wall-.75,wall-.35,-hz-3.4,hz-.3,Rust);for(int e:{-1,1}){b.rod({cx+e*1.9,.1,-hz+.6},{cx+e*1.9,wall-.8,-hz-1.8},.10,Rust);}
        b.box(cx-2.1,cx+2.1,wall-.35,wall-.02,-hz-2.3,-hz-1.8,SheetOchre);b.box(cx-.4,cx+.4,wall-.95,wall-.35,-hz-2.4,-hz-1.7,Dark);b.rod({cx,2.35,-hz-2.05},{cx,wall-.9,-hz-2.05},.025,Dark);b.ring(cx,-hz-2.05,2.2,2.3,.14,.14,.04,Rust);
        {const P at=b.at;b.at=at+b.turn({cx,.35,-hz-2.05});belt(0,.75,1.8,.3);b.at=at;}
        for(double x:{-hx*.1+1.3,hx-1.6})Houses2::hood(b,{x,wall-.55,.4},.2);
        b.box(-hx*.1+.4,hx-.6,.85,.95,hz-1.1,hz-.3,Timber);for(double x=-hx*.1+.6;x<hx-.7;x+=1.6)b.box(x-.07,x+.07,0,.85,hz-1.0,hz-.4,Timber);for(double x=-hx*.1+.7;x<hx-.9;x+=own.of(.4,.9)){const double l=own.of(.12,.3);b.box(x-l,x+l,.95,.95+own.of(.1,.45),hz-.9,hz-.5,own.odds(.5)?Rust:Copper);}
        for(int i=0;i<5;++i)b.rod({-hx*.1+.8+i*.5,1.6+.05*(i%3),hz-.3},{-hx*.1+.8+i*.5,2.5,hz-.3},.03,i%2?Rust:Timber);glass(-hx*.55,1.6,-hz+1.2,hx*.3,.6,Rooms::Craft,3.,Rust,4);door(-hx+1.0,-hz+1.2,.5,Timber);
        b.drum(-hx*.6,1.6,wall,wall+2.5,.2,.2,Dark);works::plume(b,"soot","smithy",{-hx*.6,wall+2.52,1.6},.36,12,.25);b.ring(-hx*.6,1.6,wall+2.3,wall+2.5,.22,.22,.04,Rust);}
    // The school: tall panes to the lee, a bell in an open turret, a weather vane, small sledges of the children by the door.
    void school(double half){
        const double hx=half-2.2,hz=3.0,wall=3.7;b.box(-hx,hx,0,wall,-hz+.6,hz,SheetOchre);b.box(-hx-.07,hx+.07,-.02,.45,-hz+.53,hz+.07,Dark);b.loft(wall,wall+2.5,{0,.3,hx+.35,hz+.1,.02},{0,.3,hx+.1,.12,.02},SheetRed);b.loft(wall+.45,wall+2.62,{0,.25,hx+.05,hz-.42,.02},{0,.28,hx-.1,.16,.02},Snow);{Dice s=snowDice(b.at);eaves(-hx-.3,hx+.3,wall+.12,.2-hz,{hx-2},.24,s);}
        for(int i=0;i<4;++i)glass(-hx+3.6+(2*hx-4.4)*(i+.5)/4,1.95,-hz+.6,(2*hx-4.4)/8-.25,1.05,Rooms::Study,3.4,SheetBare,2);door(-hx+1.5,-hz+.6,.7,SheetSlate);
        const double x=-hx+1.7;for(int a:{-1,1})for(int c:{-1,1})b.box(x+a*.7-.09,x+a*.7+.09,wall+1.2,wall+4.4,.3+c*.7-.09,.3+c*.7+.09,Timber);b.box(x-.85,x+.85,wall+2.55,wall+2.7,-.55,1.15,Timber);b.loft(wall+4.4,wall+6.2,{x,.3,1.05,1.05,.02},{x,.3,.06,.06,.02},SheetSlate);b.dome(x,.3,wall+3.1,wall+3.75,.42,.62,.05,Bronze);b.rod({x,wall+3.7,.3},{x,wall+4.45,.3},.04,Dark);b.rod({x,wall+3.0,.3},{x,wall+3.4,.3},.05,Dark);
        b.rod({x,wall+6.1,.3},{x,wall+7.5,.3},.03,Dark);b.box(x-.7,x+.45,wall+7.2,wall+7.45,.285,.315,Copper);b.drum(hx-2,1.2,wall+1,wall+3.4,.17,.17,Dark);b.ring(hx-2,1.2,wall+3.2,wall+3.4,.19,.19,.04,Rust);works::plume(b,"soot","hearth",{hx-2,wall+3.42,1.2},.3,10,.14);
        for(int i=0;i<4;++i){const double q=-hx+3.2+i*.85,z=-hz-.15+own.of(-.15,.15);for(int e:{-1,1})b.rod({q+e*.16,.04,z-.45},{q+e*.16,.04,z+.45},.02,Rust);b.box(q-.2,q+.2,.16,.2,z-.4,z+.4,i%2?SheetRed:Timber);for(int e:{-1,1})b.box(q+e*.16-.02,q+e*.16+.02,.04,.16,z-.3,z+.3,Timber);}}
    // Small freight sledges as people leave them: beside the ways, at any angle, loaded, half empty or bare.
    void parked(int rows){
        for(int i=0;i<rows;++i)for(int k=0;k<3+int(own.of(0,3));++k){const P q=on(own.of(-52,52),i*38.+own.of(15.5,23)),l=on(q.dot(side)+1.8,q.dot(lee));if(std::abs(l.y-q.y)>.5)continue;if(std::abs(q.dot(side)+14)<18&&std::abs(q.dot(lee)-yard)<7.5)continue;b.at=q;b.yaw=own.of(0,2*M_PI);const double h=own.of(1.5,2.2);
            for(int e:{-1,1}){b.box(-h,h,-.06,.09,e*.7-.06,e*.7+.06,Dark);b.rod({h,.02,e*.7},{h+.5,.55,e*.7},.05,Dark);for(double x:{-h*.7,0.,h*.7})b.rod({x,.05,e*.7},{x,.48,e*.7},.04,Timber);}b.box(-h,h,.48,.55,-.88,.88,Timber);b.rod({h+.5,.55,-.7},{h+.5,.55,.7},.04,Dark);
            const double load=own.of(0,1);if(load<.4){double x=-h+.1;while(x<h-.7){const double w=own.of(.6,1.1);if(own.odds(.8))b.box(x,x+w-.05,.55,.55+own.of(.4,1.0),-.75,.75,own.odds(.5)?Timber:SheetBare);x+=w;}}else if(load<.65)for(int j=0;j<3;++j)b.drum(-h*.6+j*h*.6,0,.55,1.45,.33,.33,j%2?Copper:Rust);
            for(int j=0;j<3;++j)heap(-h*.6+j*h*.6,own.of(-1.1,1.1),own.of(.7,1.2),own.of(.12,.3),own.of(.5,.9),own);b.at={};b.yaw=0;}}
    static P turned(double yaw,P p){return {std::cos(yaw)*p.x+std::sin(yaw)*p.z,p.y,-std::sin(yaw)*p.x+std::cos(yaw)*p.z};}
    // The boiler sledge: two drums lying side by side, stacks, a coal sledge behind it, a wind wheel on its mast.
    void boiler(P p){
        b.at=p;b.yaw=std::atan2(-side.z,side.x);runners(13,4.2,2.2);for(int e:{-1,1}){Solid& s=b.put(Cylinder,{-1,5.0,e*2.3},{2.1,15,2.1},Rust);const P u=b.turn({0,1,0}),v=b.turn({1,0,0});s.v=v;s.u=u;s.w=u.cross(v);for(double x:{-7.,-3.,1.,5.})b.box(x-.15,x+.15,2.2,3.4,e*2.3-1.7,e*2.3+1.7,Granite);b.loft(6.6,15.2,{4,e*2.3,.75,.75,.7},{4,e*2.3,.55,.55,.5},Dark);b.ring(4,e*2.3,15.1,16.1,.62,.62,.16,Rust);works::plume(b,"soot","boiler",{4,16.12,e*2.3},.9,28,.45);}
        b.box(8,12.4,2.2,6.6,-3.6,3.6,SheetSlate);b.box(12.36,12.46,4.2,5.6,-2.6,2.6,Pane);b.loft(6.6,6.92,{10.2,.1,2.12,3.45,.12},{10.3,.35,1.75,2.9,.35},Snow);Houses2::hood(b,{12.9,6.2,0},.22);b.loft(2.2,22,{-11,0,.6,.6,.2},{-11,0,.3,.3,.1},Rust);
        for(int k=0;k<5;++k){const double a=k*2*M_PI/5+.3,twist=.38;const P mid{-11.6,22,0},out{0,std::cos(a),std::sin(a)},chord=P{0,-std::sin(a),std::cos(a)}*std::cos(twist)+P{1,0,0}*std::sin(twist);const auto on=[&](double q,double w){return mid+out*q+chord*w;};      // a sail as millwrights build it: a spar and a frame with battens
            b.rod(mid,on(6.1,0),.09,Timber);for(double w:{-.28,1.02})b.rod(on(1.3,w),on(6.1,w),.035,Timber);for(int i=0;i<=8;++i)b.rod(on(1.3+.6*i,-.28),on(1.3+.6*i,1.02),.028,Timber);
            b.rod(on(1.5,-.20),on(6.0,-.20),.10,Bone);for(int i=0;i<6;++i)b.rod(on(1.8+.8*i,-.20),on(1.88+.8*i,-.20),.115,Dark);      // furled: the cloth rolled up along the frame and lashed, because the wheel stands
            if(std::cos(a)<-.7)b.rod(on(5.9,.3),{-11,9.5,.1*std::sin(a)},.02,Dark);                      // and the lowest sail is tied to the mast
            b.rod(on(3.7,0),mid+P{-1.5,0,0},.016,Dark);}b.rod({-11.6,22,0},{-13.1,22,0},.06,Dark);b.rod({-12,22,0},{-10,22,0},.4,Dark);b.at={};b.yaw=0;++sledges;
    }
    // Slats against the drift, upwind, two staggered lines.
    void fence(){for(int l=0;l<2;++l)for(double u=-95+l*7;u<95;u+=14){const P p=on(u,-34.-13*l);b.at=p;b.yaw=std::atan2(-side.z,side.x);const double lean=d.of(-.15,.15);for(double x:{-5.,0.,5.})b.rod({x,-1,0},{x+lean,3.4,0},.09,Timber);for(int k=0;k<6;++k)b.box(-5.4,5.4,.5+.5*k,.78+.5*k,-.05,.05,Timber);const double to=b.turn({0,0,1}).dot(lee)>0?1:-1;heap(d.of(-2,2),to*d.of(4,6),d.of(6,9),d.of(.7,1.6),d.of(3.2,5));b.at={};b.yaw=0;}}
    // A tractor that can pull a row: tracks, a boiler hood, a cab with lamps, a winch.
    void tractor(P p,double off){
        b.at=p;b.yaw=std::atan2(-lee.z,lee.x)+off;for(int e:{-1,1}){belt(e*3.1,4.7,2.1,.92);b.box(-5.6,5.6,2.28,2.40,e*3.1-1.05,e*3.1+1.05,Rust);}
        b.box(-6,6,1.6,2.5,-2.2,2.2,Rust);b.loft(2.5,4.9,{2.4,0,3.4,1.9,.4},{2.2,0,3.1,1.5,.4},SheetOchre);b.loft(2.5,6.4,{-2.9,0,2.0,2.3,.2},{-2.9,0,1.8,2.1,.2},SheetSlate);b.box(-.98,-.92,4.6,5.9,-1.7,1.7,Pane);
        b.drum(3.6,1.2,4.7,7.4,.24,.24,Dark);tracks(7,58,3.1,.85);for(int e:{-1,1})Houses2::hood(b,{-.7,6.5,e*1.4},.16);b.rod({-5.6,2.9,-1.3},{-5.6,2.9,1.3},.55,Dark);b.at={};b.yaw=0;++tractors;
    }
    // A small crawler on its way along the lee of the last row with four loaded sledges on a tow rope: what the town lives from has to be fetched.
    void train(double u,double v){
        const double yaw=std::atan2(-side.z,side.x);const auto stand=[&](double back){const P q=on(u-back,v);b.at=q;b.yaw=yaw;return q;};
        stand(0);b.at.y-=.06;for(int e:{-1,1}){belt(e*1.15,1.6,.98,.34);b.box(-2.1,2.1,1.12,1.19,e*1.15-.42,e*1.15+.42,Rust);}
        b.box(-2.2,2.2,.6,1.3,-.8,.8,Rust);b.loft(1.3,2.15,{1.25,0,1.,.75,.2},{1.15,0,.9,.6,.2},SheetRed);b.loft(1.24,2.9,{-.7,0,.95,.95,.1},{-.75,0,.8,.8,.1},SheetOchre);b.box(.18,.23,2.0,2.7,-.6,.6,Pane);b.drum(1.6,.45,2.1,3.2,.09,.09,Dark);Houses2::hood(b,{.35,3.0,0},.12);tracks(2.6,44,1.15,.34);
        P from=b.at+b.turn({-2.3,.75,0});
        for(int k=0;k<4;++k){const double back=7.5+k*6.2;const P q=stand(back);for(int e:{-1,1}){b.box(-2.2,2.2,-.06,.09,e*.8-.07,e*.8+.07,Dark);b.rod({2.2,.02,e*.8},{2.75,.6,e*.8},.06,Dark);for(double x:{-1.6,0.,1.6})b.rod({x,.05,e*.8},{x,.5,e*.8},.045,Timber);}b.box(-2.3,2.3,.5,.58,-1.,1.,Timber);
            if(k%2)for(int i=0;i<3;++i){const double r=.42;Solid& s=b.put(Cylinder,{-1.35+i*1.35,.58+r,0},{r,.85,r},i==1?Copper:Rust);const P a=b.turn({0,1,0}),c=b.turn({0,0,1});s.v=c;s.u=a;s.w=a.cross(c);}
            else{double x=-2.1;while(x<1.5){const double l=d.of(.7,1.3);b.box(x,x+l-.05,.58,.58+d.of(.5,1.2),-.85+d.of(0,.15),.85-d.of(0,.15),d.odds(.5)?Timber:SheetBare);x+=l;}}
            for(double x:{-1.2,1.1}){b.rod({x,.55,-1.02},{x,1.62,0},.018,Cloth);b.rod({x,.55,1.02},{x,1.62,0},.018,Cloth);}
            const P to=q+b.turn({2.5,.5,0});b.at={};b.yaw=0;b.tube(from,(from+to)*.5-P{0,.28,0},to,.025,Dark);from=q+turned(yaw,{-2.3,.5,0});}
        b.at={};b.yaw=0;sledges+=4;
        const P q=on(u,v);std::fprintf(stderr,"rock: crawler with its sledges at %.1f %.1f %.1f, heads for %.2f %.2f\n",q.x,q.y,q.z,side.x,side.z);
    }
};
}
