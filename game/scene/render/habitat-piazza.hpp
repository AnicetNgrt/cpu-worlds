#pragma once
#include "city-shore.hpp"
#include "habitat-stalls.hpp"
#include "habitat-planting.hpp"
#include "habitat-coves.hpp"

namespace peri::metropolis::piazza {
using plan::Point;
using plan::Island;
using colonies::Pt;
using yard::Kit;
using yard::Axes;

inline unsigned options(){
    static const unsigned field=[](){
        const char* p=std::getenv("PERI_HABITAT_PLAZA");
        return p?unsigned(std::atoi(p)&15):15u;
    }();
    return field;
}

// Encode a 64 m local phase in each chart coordinate with a 1.95 mm
// pitch. Long shore pieces meet at the same expansion joint in all
// views, including secondary rays and clips rendered by a second VM.
inline void calibrate(Kit& out,const Axes& axes,size_t first,unsigned theme,bool shore){
    if(!(options()&8))return;
    auto phase=[](double metres){return unsigned(std::llround(metres*512.))&32767u;};
    for(size_t i=first;i<out.parts.size();i++){
        auto& piece=out.parts[i];
        Pt chart=piece.mid-axes.base;
        unsigned x=phase(chart.dp(axes.x)),z=phase(chart.dp(axes.z));
        piece.origin=float(0x5c0000u|((theme&7u)<<15)|x);
        unsigned id=z|(unsigned(shore)<<15);
        piece.skin=(piece.skin&63)+int(id<<6);
    }
}
// All planning happens in the city chart in metres. The reservation of
// an existing street is its entire sidewalk width plus a clearance for
// stopping, uncertainty at a turn and standing users, in both directions.
struct Apron {
    Point p,e;
    double x,z;
    static Apron of(const Parcel& q){
        return {{q.p.x,q.p.z},plan::direction(-q.yaw),.5*q.width,.5*q.depth};
    }
    static Apron of(const Street& q){
        auto v=q.b-q.a;
        double l=v.length();
        return {(q.a+q.b)*.5,v*(1./std::max(.0001,l)),.5*l,.5*q.width};
    }
    double radius(Point v)const{
        return x*std::abs(v.dot(e))+z*std::abs(v.dot(e.right()));
    }
    bool near(const Apron& b,double gap)const{
        auto d=b.p-p;
        // A separated pair of boxes has at least one separating axis
        // among the two tangent directions and their normals.
        double reach=x+b.x+z+b.z+gap;
        if(std::abs(d.x)>reach||std::abs(d.z)>reach)return false;
        return std::abs(d.dot(e))<x+b.radius(e)+gap&&
               std::abs(d.dot(e.right()))<z+b.radius(e.right())+gap&&
               std::abs(d.dot(b.e))<b.x+radius(b.e)+gap&&
               std::abs(d.dot(b.e.right()))<b.z+radius(b.e.right())+gap;
    }
    bool inside(const Island& m,double margin,double shore)const{
        Point a=m.e,b=a.right(),d=p-m.p;
        if(std::abs(d.dot(b))+radius(b)>m.z-shore)return false;
        if(std::abs(d.dot(a))+radius(a)>m.x-margin)return false;
        if(std::abs(d.dot(b))+radius(b)<m.z-m.turn()-margin&&
           std::abs(d.dot(a))+radius(a)<m.x-m.bow(1)-m.bow(-1)-margin)return true;
        for(int i:{-1,1})for(int j:{-1,1}){
            auto c=d+e*(x*i)+e.right()*(z*j);
            double u=c.dot(a);
            if(std::abs(u)>m.limit(c.dot(b),u>0?1:-1,margin))return false;
        }
        return true;
    }
};

// A small public room can serve a different catchment from the largest
// buildings on a block. Choose the program only after finding a usable
// area, using climate, local use, street traffic and the attainable depth.
enum Role:unsigned { garden,trade,terminal,water,works,square };
inline unsigned choose(const tenancy::Demand& d,bool coast,bool main,double depth,unsigned seed){
    const double area=std::clamp((depth-2.)/6.,0.,1.);
    const double weight[]={
        coast?.22+.773*d.residents+.413*area*d.capital:0.,
        .046+.531*d.exchange+.247*d.frontage+.436*main,
        .031+.742*d.shift+.371*main*d.exchange,
        (coast?.263:.082)+.435*d.exposed+.576*area*d.service,
        .127+.372*!coast+.49*d.shift+.142*d.service,
        .119+.557*d.capital*area+.516*d.residents+.215*d.service
    };
    double sum=0.;
    for(double a:weight)sum+=a;
    double t=d.unit(seed)*sum;
    for(unsigned i=0;i<5;i++){
        t-=weight[i];
        if(t<0.)return i;
    }
    return square;
}

struct Survey {
    const CityFabric& town;
    const plan::Routes& network;
    const land::Belt& belt;
    struct Keep { Apron area;double gap; };
    std::vector<Keep> reserved;
    std::vector<std::vector<Keep>> links;
    explicit Survey(int body):town(fabric(body)),network(plan::routes(body)),belt(land::foreshore(body)){
        // A span can reach a landing at an oblique angle. In addition
        // to the gate below, reserve the exact full swept-width passage
        // including both 12 m approach pieces on the destination decks.
        links.resize(town.decks.size());
        for(const auto& span:network.spans){
            double l=(span.b.p-span.a.p).length();
            auto t=(span.b.p-span.a.p)*(1./std::max(.0001,l));
            Keep strip{{(span.a.p+span.b.p)*.5,t,l*.5+12.,7.4},1.86};
            for(int i:{span.a.deck,span.b.deck})
                if(unsigned(i)<links.size())links[i].push_back(strip);
        }
    }
    void clear(unsigned n){
        const auto& d=town.decks[n];
        reserved.assign(links[n].begin(),links[n].end());
        // Preserve the whole cross streets, including their end caps.
        for(unsigned j=d.firstStreet;j<d.lastStreet;++j)
            reserved.push_back({Apron::of(town.streets[j]),1.26});
        for(int j=d.first;j<d.last;++j)
            reserved.push_back({Apron::of(town.lots[j]),1.86});
        for(unsigned j=belt.first[n]+1;j<belt.first[n+1];++j)
            if(const auto& q=belt.lots[j];q.family<8)
                reserved.push_back({Apron::of(q),1.86});
        // Reserve through routes to all possible transfer portals. A
        // future operating link can then open without moving the plazas.
        for(int j=network.starts[n];j<network.starts[n+1];++j){
            const auto& port=network.portals[j];
            reserved.push_back({{port.p,port.n,d.edge+2.7,8.2},1.66});
        }
    }
    // Sweep the available street depth along each kerb. Each obstacle
    // removes one exact open interval of centre positions from the run.
    // The test is the same four separating axes as Apron::near with
    // the trial centre expressed as p + t*e.
    struct Interval{double a,b;};
    std::vector<Interval> clips;
    static bool trim(Interval& range,double at,double rate,double limit){
        if(std::abs(rate)<1.e-10)return at<limit;
        double t=(limit-at)/rate;
        if(rate>0.)range.b=std::min(range.b,t);
        else range.a=std::max(range.a,t);
        return range.b>range.a;
    }
    template<class Emit> void fill(unsigned n,Emit emit){
        const auto& d=town.decks[n];
        const auto& m=town.islands[n];
        const auto& ward=town.wards[m.ward];
        bool coast=town.id==0;
        clear(n);
        auto demand=tenancy::Demand::publicRealm(town,n,town.id,441,2.*m.x,.61);
        double pull=demand.activity();
        // Keep a public stair at each old landing and a continuous
        // narrow path behind the waterfront rooms at the sea wall.
        auto gate=(town.streets[d.firstStreet+8].a-m.p).dot(m.e);
        for(int s:{-1,1})
            reserved.push_back({{m.world(gate,s*(m.z-3.)),m.e,11.98,3.01},.25});
        Point X=m.e,Z=X.right();
        double bow[2]={m.bow(-1)/m.turn(),m.bow(1)/m.turn()};
        for(unsigned j=d.firstStreet;j<d.lastStreet;j++){
            const auto& lane=town.streets[j];
            auto b=Apron::of(lane);
            if(b.x<6.)continue;
            bool quay=j-d.firstStreet<8;
            for(int side:{-1,1}){
                Point e=b.e*(-side),out=e.right()*(-1.);
                bool coastEdge=quay&&out.dot(b.p-m.p)>0;
                if(coastEdge&&!(tenancy::places()&8))continue;
                uint64_t address=m.seed^(uint64_t(j-d.firstStreet+1)*0xf875cb7a1a1fbb33ull)^
                    (side<0?0x5274c619e557e11bull:0x2ba675545151d01dull);
                plan::Draw sampler{address};
                // The inner path reaches the back of each market door.
                double gap=1.338+.182*sampler.u();
                double gatePitch=(coastEdge?37.:31.)+14.*sampler.u();
                double walk=coastEdge?1.69:1.55;
                double yaw=std::atan2(-e.z,e.x);
                for(double D:{8.96,6.17,4.031,2.77}){
                    Apron line{b.p+out*(b.z+gap+.5*D),e,0.,.5*D};
                    Interval length{-b.x+.537,b.x-.537};
                    // Erode all eight island edges by the actual trial
                    // half-depth. Clipping is exact even at a cut corner.
                    auto edge=[&](Point v,double extent){
                        return trim(length,(line.p-m.p).dot(v),e.dot(v),extent-line.radius(v));
                    };
                    bool valid=true;
                    for(int s:{-1,1}){
                        if(!edge(Z*s,m.z-walk)||!edge(X*s,m.x-walk)){valid=false;break;}
                        double slope=bow[s>0];
                        for(int t:{-1,1}){
                            if(!edge(X*s+Z*(slope*t),m.x+slope*(m.z-m.turn())-
                                                          walk*std::sqrt(1.+slope*slope))){
                                valid=false;break;
                            }
                        }
                    }
                    if(!valid||length.b-length.a<7.8)continue;
                    if(!(tenancy::boulevard()&1)&&D<6.)continue;
                    clips.clear();
                    for(auto& volume:reserved){
                        auto& p=volume.area;
                        auto delta=line.p-p.p;
                        auto banned=length;
                        double reserve=volume.gap+.018;
                        bool block=true;
                        // Parallel frontages are common. Their first
                        // lateral test removes most remote candidates.
                        for(Point u:{out,e,p.e,p.e.right()}){
                            double x=delta.dot(u),dx=e.dot(u);
                            double r=line.radius(u)+p.radius(u)+reserve;
                            if(!trim(banned,x,dx,r)||!trim(banned,-x,-dx,r)){block=false;break;}
                        }
                        if(block)clips.push_back(banned);
                    }
                    std::sort(clips.begin(),clips.end(),[](auto a,auto b){return a.a<b.a;});
                    double last=length.a;
                    auto occupy=[&](double first,double end){
                        double span=end-first;
                        if(span<7.8)return;
                        int groups=std::max(1,int(span/gatePitch+.53));
                        double stride=span/groups;
                        for(int g=0;g<groups;g++){
                            double access=groups>1?std::min(.28*stride,3.55+sampler.u()*(coastEdge?5.4:2.1)):.12;
                            double W=stride-access;
                            if(W<7.6)continue;
                            double origin=first+(g+.5)*stride;
                            int pieces=std::max(1,int(W/22.4+.373));
                            double w=W/pieces;
                            unsigned family=sampler.index(7);
                            double rise=sampler.pick(.76,1.08);
                            bool green=coast&&sampler.u()<(coastEdge?.233:.129);
                            for(int k=0;k<pieces;k++){
                                uint64_t id=sampler.next();
                                plan::Draw vary{id};
                                double u=origin+(k+.5-.5*pieces)*w;
                                Apron a{line.p+e*u,e,.5*w,.5*D};
                                unsigned role=choose(demand,coast,lane.main,D,unsigned(id>>32));
                                if(coastEdge&&role==works)role=water;
                                if(!coast&&role==garden)role=works;
                                if(green)role=garden;
                                bool hall=(tenancy::boulevard()&8)&&w>=8.74&&(pieces>1||w>11.45||D>4.5)&&
                                          (!green||w>16.3);
                                if(!hall&&coast)role=green?garden:role==trade?water:garden;
                                double height=hall?rise*(D>5.43?11.2+vary.pick(0.,3.4):8.98+vary.pick(0.,1.61)):
                                                   std::min(9.43,1.45+D*1.16);
                                if(hall)height=std::max(7.85,height)+(coast?1.374:0.);
                                int style=int(ward.style&127u)|(int(role)<<7)|(int(ward.use&7)<<10)|
                                          (int(15.*demand.capital)<<13)|(int(lane.main)<<17)|
                                          (int(hall)<<18)|(int(coastEdge)<<19)|(int(family)<<20);
                                double fill=std::clamp(.373*demand.fill+.28*pull+.171*lane.main+
                                                    .194*demand.exchange+.201*vary.u(),.21,1.);
                                Parcel plot{id,{a.p.x,d.y,a.p.z},w,D,height,yaw,13,style,fill,4};
                                plot.world=town.id;
                                plot.join=(k?1:0)|(k+1<pieces?2:0);
                                plot.datum=u;
                                emit(plot);
                            }
                            reserved.push_back({{line.p+e*origin,e,.5*W,.5*D},2.223});
                        }
                    };
                    for(auto r:clips){
                        if(r.a>last)occupy(last,r.a);
                        last=std::max(last,r.b);
                    }
                    if(last<length.b)occupy(last,length.b);
                }
            }
        }
    }

};
inline void append(int body,std::vector<Parcel>& lots){
    if(!(options()&1))return;
    Survey planner(body);
    lots.reserve(lots.size()+4*planner.town.islands.size());
    for(unsigned n=0;n<planner.town.islands.size();++n){
        planner.fill(n,[&](const Parcel& q){lots.push_back(q);});
        kerbside::Residual::retain(planner,n);
    }
}

// A court is a room in the public realm. Its long edge follows the
// street from which the reservation was made. Every major mass is rooted
// in the surrounding paving. A small recess holds individual door bays,
// landing steps or a service plenum as the use requires.
struct Court {
    const Parcel& lot;
    Kit& out;
    tenancy::Demand demand;
    bool coast;
    unsigned district,role,grade;
    int stone,masonry,alloy,glow;
    double wealth;
    double unit(unsigned n)const{return demand.unit(n);}
    Court(Kit& out,const Parcel& lot):lot(lot),out(out){
        unsigned metadata=unsigned(lot.style);
        coast=lot.world==0;district=metadata&127u;role=(metadata>>7)&7u;
        grade=std::min(lot.detail,options()&2?4u:2u);
        auto local=lot;local.family=(metadata>>10)&7u;
        demand=tenancy::Demand::parcel(local);
        wealth=demand.capital=((metadata>>13)&15u)*(1./15.);
        if(metadata&(1<<17))demand.exchange=.308+.692*demand.exchange;
        double finish=.43*unit(112)+.34*demand.accent(744)+.23*wealth;
        stone=coast?(finish>.67?tiles:finish>.393?brick:basalt):(finish>.58?rust:basalt);
        masonry=coast?(finish>.39?limestone:enameled):(finish>.521?gunmetal:iron);
        alloy=coast?(finish>.42?patina:bronze):(finish>.688?saffron:bronze);
        glow=coast?(finish>.471?cool:warm):warm;
    }
    void name(const Axes& a,double x,double y,double z,double w,double h,int type){
        out.box(a,letter,{x,y,z},{w,h,.036});out.parts.back().origin=float(type);
    }
    // A closed irrigation basin carries a mixed grove. The high trees
    // are rooted behind the seating edge. Lower, shade-tolerant plants
    // occupy a continuous strip of the same soil all the way to its rim.
    void orchard(Axes a,double w,double h,double d,unsigned k){
        double r=std::min(w*.389,d*.436);
        double height=std::min(h-.074,1.34+2.617*r);
        const double basin=std::min(.479,height*.209);
        const double soil=basin+.038;
        unsigned seed=architecture::choice(lot.seed,k+7);
        out.profile(a,stone,{0.,-.019,0.},{0.,basin,0.},w*.433,d*.46,.971,.879,.142);
        if(grade)
            out.profile(a,alloy,{0.,basin-.137,0.},{0.,basin+.019,0.},w*.415,d*.441,.926,.867,.059);
        out.profile(a,basalt,{0.,basin-.036,0.},{0.,soil,0.},w*.38,d*.352,.961,.946,.01);
        if(options()&4)out.parts.back().origin=float(0x550000u|(seed&65535u));
        auto bed=a.shift({0.,soil,-.031*d});
        double water=std::clamp(.369+.22*wealth+.214*demand.residents+.19*unit(k+271),0.,1.);
        double head=height-soil;
        if((options()&4)&&head>.153){
            // A second leader only fits when the smaller crown still
            // has a meaningful rooting column and headroom of its own.
            int n=std::clamp(int(w/(2.61+.462*head)+.48),1,3);
            double radius=.449*w/n;
            for(int j=0;j<n&&head>1.82;j++){
                unsigned address=k+163*j;
                double x=(2.*j+1.-n)*.391*w/n+.109*radius*(2.*unit(address+212)-1.);
                double z=d*(unit(address+331)-.5)*.117;
                double depth=std::min({.344*d,1.26*radius,.484*head});
                double high=head*(j==0?.947:.694+.219*unit(address+441));
                double base=std::min({.186,.032*high,.107*radius,.124*depth});
                auto root=bed.shift({x,0.,z});
                auto tree=yard::arboretum::Tree{out,root,architecture::choice(lot.seed,address+314),
                    int(grade)-1,radius,depth,high,base,false};
                tree.grow();
            }
            double hedge=std::min(head,.536+.671*water+.327*unit(k+338));
            yard::arboretum::plant(out,bed,{.747*w,hedge,.631*d},seed,grade,water,demand.exposed);
        }else if(head>.153)
            out.oval(bed,moss,{0,.451*head,0},{.681*w,.914*head,.637*d});
        if(grade>1){
            auto inset=a.shift({0.,0.,.401*d});
            int seats=std::clamp(int(w*.49),2,7);
            double pitch=.564*w/seats;
            for(int i=0;i<seats;i++){
                double x=(i+.5-.5*seats)*pitch;
                out.box(inset,stone,{x,.205,0.},{.934*pitch,.427,.401});
                out.box(inset,alloy,{x,.421,0.},{.97*pitch,.082,.473});
                if(options()&4)out.parts.back().origin=float(0x550000u|(architecture::choice(lot.seed,k+1)&65535u));
                if(grade>2)out.box(inset,warm,{x,.291,.202},{pitch*.237,.021,.027});
            }
        }
    }
    // Deep cisterns and flanged wells carry water at Aster. The same
    // public utility on Cinder is a sealed dewar. The thickened heads
    // vary with storage volume, insulation and pressure environment.
    void cistern(Axes a,double w,double h,double d,unsigned k){
        double r=std::min(w,d)*.476;
        double amplitude=(.116+.198*unit(k+17))*r;
        int n=coast?1+int(w/(7.7+unit(k)*2.1)):1+int(w/(3.8+unit(k)*1.8));
        n=std::clamp(n,1,4);
        double pad=std::min(.672,h*.29);
        out.profile(a,stone,{0.,-.037,0.},{0.,pad,0.},w*.461,d*.446,.941,.711,.191);
        if(grade>1)out.profile(a,alloy,{0.,pad-.21,0.},{0.,pad-.032,0.},w*.464,d*.451,.964,.76,.146);
        for(int j=0;j<n;++j){
            double x=(j+.5-.5*n)*w*.77/n;
            double b=std::min(r,.393*w/n);
            double H=h*(.654+.326*unit(k+9*j));
            double cx=x+(2.*unit(k+j+31)-1.)*std::min(.17*b,amplitude);
            double slope=coast?unit(79+k+j):.386;
            double cap=coast?.3+.57*slope:.784;
            double chamber=H-(H-pad)*(coast?.233:.271);
            out.profile(a,coast?patina:masonry,{x,pad-.19,0.},{cx,chamber,.06*b},
                        .746*b,.761*b,.71,cap,.331);
            out.profile(a,coast?masonry:alloy,{cx,chamber-.191,.06*b},{cx,H,.113*b},
                        .892*b,.904*b,cap,.28+.19*unit(112+k+j),.39);
            if(!grade)continue;
            double u=(H-pad)*.079;
            out.profile(a,glow,{cx,chamber-.036,.072*b},{cx,chamber+u,.078*b},
                        .805*b,.832*b,.88,.912,.131);
            if(grade<2)continue;
            double width=h*.111;
            double m=pad+(H-pad)*.223;
            int hoops=2+int(unit(k+117+j)*3.);
            for(int q=0;q<hoops;q++){
                double y=m+(chamber-m)*(q+.25)/hoops;
                double rad=.718+.132*std::sin(plan::tau*.41*(q+1)/hoops);
                double anchor=x+(cx-x)*(y-pad)/(chamber-pad);
                out.profile(a,alloy,{anchor,y,.034*b},{anchor,y+.065,.034*b},b*rad,b*rad,.921,.863,.053);
            }
            if(grade<3)continue;
            out.box(a,iron,{x,m,.672*b},{.348*b,width*2.58,.173*b});
            out.box(a,glow,{x,m,.789*b},{.041*b,width*2.19,.084*b});
            if(grade>=4)for(int mark=0;mark<5;++mark)
                out.box(a,masonry,{x+.097*b,m+(mark-2)*.363*width,.767*b},{.092*b,.019,.046*b});
        }
        if(grade>=3){
            // A flat cast boss receives the identification plate on
            // the curved cistern foot, including its narrow upper lip.
            double width=std::min(w*.49,2.6);
            out.box(a,alloy,{0.,pad*.549,.354*d},{width+.104,.264,.202*d-.012});
            name(a,0.,pad*.549,.455*d,width,.199,coast?pump:clasp);
        }
    }
    // The local use determines the span of a stepped public seat.
    // The marker curls out from the back course as a shell whose lip
    // overhangs its own volume. No separate supporting columns.
    void forum(Axes a,double w,double h,double d,unsigned k){
        double hand=unit(k)>.5?1.:-1.;
        double r=std::min(w*.41,d*.49);
        double span=std::min(w*.728,h*2.761);
        double rise=std::min(5.2,h-.084);
        out.profile(a,stone,{0,-.041,0},{0,.699,0},w*.441,d*.463,.899,.964,.126);
        auto rock=[&](int mat,Kit::Frame lo,Kit::Frame hi){
            out.loft(a,mat,lo,hi);
            if(options()&4)out.parts.back().origin=float(0x560000u|(architecture::choice(lot.seed,k+1)&65535u));
        };
        // One course compresses while the other shears outward. The
        // narrow splay faces the vehicle lane and receives a route line.
        const double heel=.281*r;
        int n=std::clamp(int(1.47+.217*span+1.285*unit(k+17)),2,5);
        for(int i=0;i<n;++i){
            double l=(i+.5)/n;
            double x=(l-.5)*span*hand;
            double peak=rise*(.276+.707*std::sin(l*2.93));
            double base=.588;
            double u=.425*span/n;
            double lean=(l-.29)*.094*span*hand;
            double clip=std::min(.246*peak,.867);
            int mat=i?stone:masonry;
            double rear=hand*(l-.5)*r*.549-.472*r;
            auto cut=[&](double z,double a,double b,double s,double width,double trim){
                return Kit::Frame{z,x+lean*s,.5*(a+b),u*width,.5*(b-a),trim};
            };
            auto seam=cut(rear+heel*.274,base,peak,1.,1.,.317);
            rock(mat,cut(rear-heel,base,.724*peak,0.,.847,.11),seam);
            rock(mat,seam,cut(rear+heel,base,.826*peak,.68,.899,.381));
            if(!grade)continue;
            double front=rear+heel;
            double y=base+.622*(peak-base);
            rock(alloy,cut(front-.156,y-clip*.24,y+.113,.619,.836,.23),
                       cut(front+.074,y-clip*.29,y+.038,.619,.889,.113));
            if(grade<2)continue;
            out.box(a,glow,{x+lean*.619,y-.102*clip,front+.088},{1.481*u,.028,.041});
            if(grade>=3){
                int circles=std::clamp(int(2.8*u+unit(k+31+i)*2.),2,6);
                double step=1.451*u/circles;
                for(int j=0;j<circles;j++){
                    double xx=x+lean*.611+(j+.5-.5*circles)*step;
                    double h1=(y-base)*(.223+.372*unit(k+131*i+17*j));
                    out.box(a,j%2?iron:bronze,{xx,y-.55*h1-.337*clip,front+.036},{.62*step,h1,.091});
                }
            }
        }
        // Public seating follows the bend of the marker's plinth.
        if(grade){
            int seats=std::clamp(int(w/(1.59+.24*unit(k))),2,9);
            double pitch=.672*w/seats;
            for(int j=0;j<seats;++j){
                double t=((j+.5)/seats-.5);
                double x=t*.672*w;
                double z=d*(.369-.426*t*t);
                out.box(a,masonry,{x,.248,z},{.916*pitch,.504,.612});
                if(grade>1){
                    out.box(a,iron,{x,.492,z},{.963*pitch,.057,.623});
                    if(grade>=3)for(int slat=0;slat<3;slat++){
                        out.box(a,alloy,{x,.544,z+.182*(slat-1)},{.921*pitch,.081,.178});
                        if(options()&4)out.parts.back().origin=float(0x550000u|(architecture::choice(lot.seed,k+1)&65535u));
                    }
                }
            }
        }
    }
    // Each quay cart has a cargo cradle and sliding weather shutters.
    // The rack count follows available depth and width. A gap between
    // clusters preserves side access for dock handlers.
    void freight(Axes a,double w,double h,double d,unsigned k){
        double deck=.347;
        out.box(a,alloy,{0.,.132,0.},{w*.931,.316,d*.879});
        out.box(a,iron,{0.,deck,0.},{w*.954,.165,d*.914});
        int cols=std::max(1,std::min(5,int(w/2.63)));
        double pitch=.866*w/cols;
        double size=std::min(d*.85,pitch*.967);
        int n=std::min(4,std::max(1,int((h-.51)/std::max(.87,.86*size))));
        double crate=std::min(.868*size,(h-.51)/n);
        for(int i=0;i<cols;i++){
            double x=(i+.5-.5*cols)*pitch;
            double offsetZ=(unit(k+7+i)-.5)*std::min((d-size)*.6,size);
            int items=std::min(n,1+int(n*unit(k+35+i)));
            for(int j=0;j<items;j++){
                unsigned item=k+761*i+31*j;
                double u=.84+.08*unit(item);
                double l=.401+j*crate;
                auto along=a.shift({x,l,offsetZ});
                int face=unit(item+13)>.419?masonry:unit(item+14)>.517?stone:patina;
                out.loft(along,face,{-.5*size,0,.5*crate,.436*pitch,.5*crate,.15},
                                    { .5*size,0,.5*crate,.471*pitch,.5*crate,.172});
                if(!grade)continue;
                out.box(along,iron,{0,.17*crate,.496*size},{.832*pitch,.121*crate,.089});
                if(grade<2)continue;
                out.box(along,alloy,{0,.59*crate,.498*size},{u*pitch,.431*crate,.079});
                out.box(along,glow,{-.238*pitch,.68*crate,.5*size+.051},{.19*pitch,.071*crate,.074});
                if(grade<3)continue;
                for(int s:{-1,1})
                    out.box(along,iron,{s*.338*pitch,.489*crate,.516*size},{.081,crate*.959,.146});
                if(grade>=4)out.box(along,gunmetal,{.02*pitch,.399*crate,.5*size+.048},{.227*pitch,.058*crate,.079});
            }
        }
        if(grade>=2)out.box(a,glow,{0,.271,.457*d},{.612*w,.043,.033});
    }
    // Each floor owns its own setback and sky access. A deep plot can
    // turn the shop run around the side wall. Shallow workshops instead
    // keep the entire street elevation for their commercial space.
    void bazaar(const Axes& frame,double W,double D,double H){
        const auto demandAt=[&](unsigned tag){
            auto u=demand.trade(tag);
            if(!coast&&u==tenancy::marketHall&&unit(tag+172)>.37)u=tenancy::repair;
            if(role==terminal&&tag==1573)u=coast?tenancy::station:tenancy::dispatch;
            return u;
        };
        double top=std::min(H-.181,3.54+.511*wealth+.306*unit(61));
        double depth=std::min(D-.73,2.966+.178*D);
        double frontage=.473*D;
        double sideLength=D-depth-.722;
        bool wings=sideLength>4.1&&W>7.23;
        auto fit=lot;fit.detail=grade;
        auto a=frame.shift({0,.168,0});
        double shoulder=frontage-depth;
        // The sealed service room extends to a real loading door
        // on the rear edge. Its silhouette remains on the widest chart.
        // Clip the service core against both sets of occupied rooms.
        // Its last surface is behind the workshop's pressure wall, so
        // no ray entering a counter can hit the old opaque centre.
        double tail=-.467*D;
        double width=wings?W*.23:W*.881;
        // Cast the leeward core into the apron. Both the paving and
        // the furnished shop depend on this permanent bearing.
        if(shoulder-tail>.12)out.box(a,stone,{0.,.5*(top-.115),.5*(tail+shoulder)},
            {width,top-.051,shoulder-tail});
        if(grade){
            double split=4.78+3.161*unit(71);
            int total=std::clamp(int(.6+W/split),1,std::max(1,int(W/4.29)));
            auto bay=[&](const Axes& place,double w,double d,unsigned tag){
                unsigned action=demandAt(tag);
                tenancy::Booth shop(out,place,fit,tag,action,demand);
                shop.suite(w,d,top-.065);
            };
            for(int i=0;i<total;i++){
                double w=.955*W/total;
                auto face=a.shift({(i+.5-.5*total)*w,0,frontage});
                bay(face,w-.022,depth,1573+i*53);
            }
            if(wings){
                for(int sign:{-1,1}){
                    auto turn=a.shift({sign*(.482*W),0,shoulder-.5*sideLength-.046}).yaw(.5*sign*tenancy::pi);
                    int n=std::max(1,int(sideLength*.145));
                    for(int i=0;i<n;++i){
                        double pitch=sideLength/n;
                        auto face=turn.shift({(i+.5-n*.5)*pitch,0,0});
                        bay(face,pitch-.07,W*.371,(sign<0?1371:2371)+i*91);
                    }
                }
            }
            if(grade>=2){
                int hand=unit(112)>.5?1:-1;
                // The corner beacon faces along the street, visible
                // where a front-facing board would be edge on.
                auto corner=a.shift({hand*W*.411,top-.667,frontage-.241});
                double high=std::min(1.43,top*.315);
                out.profile(corner,alloy,{0,-.833*high,-.137},{0,.511*high,-.137},
                    .131,.268,1.,.87,.197);
                out.box(corner,glow,{0,-.174*high,.141},{.191,high,.036});
                out.box(corner,glow,{.128*hand,-.174*high,-.137},{.038,high,.393});
                if(grade>=3){
                    for(int j:{-1,0,1})out.box(corner,iron,{0,high*(-.133+j*.191),.154},{.205,.031,.042});
                }
            }
        }
        // Offset pressure loft with a walkable terrace ledge. No
        // unsupported top slab. Glazing follows actual occupied floors.
        double height=H-.182-top;
        if(height<1.38)return;
        double side=unit(811)>.5?1.:-1.;
        double mid=side*W*unit(821)*.074;
        double up=height-.235;
        double k=.326+unit(823)*.061;
        out.profile(a,masonry,{0.,top-.267,-D*.074},{mid,top+.543*up,-D*.12},
            W*.411,D*.328,.99,.822,.276);
        double x=.782*mid;
        out.box(a,alloy,{x,top+.046,-.057*D},{W*.872,.192,D*.72});
        out.box(a,coast&&unit(841)<demand.residents?residence:office,
             {mid,top+.112+.5*up,-.08*D},{2*k*W,up,.613*D});
        double seam=top+height-.085;
        out.profile(a,stone,{mid,seam-.128,-.079*D},{mid,seam+.051,-.079*D},
                      W*(k+.026),D*.332,.983,.913,.167);
        if(grade>0){
            int sections=std::clamp(int(W*.19+.686),2,8);
            for(int i=0;i<=sections;i++){
                double u=mid+(2.*i/sections-1.)*k*W;
                out.box(a,alloy,{u,top+.5*up+.047,D*.231},{.116,up+.089,.148});
            }
            out.box(a,masonry,{mid,top+.311,.291*D},{W*(k*2+.047),.43,.304});
            if(grade>1){
                out.box(a,glow,{mid,top+.347,.291*D+.16},{W*k,.032,.029});
                int trays=std::clamp(int(W*.276),1,7);
                for(int j=0;j<trays;j++){
                    double x=W*k*((j+.5)/trays-.5)*1.84+mid;
                    out.oval(a,coast?moss:iron,{x,top+.564,D*.291},
                       {W*k/trays,.283+.439*unit(710+j),.269});
                }
            }
        }
    }
    void construct(){
        if(lot.style&tenancy::galleryFlag){
            tenancy::Gallery(lot).assemble(out);
            return;
        }
        const double W=lot.width,D=lot.depth,H=lot.height;
        auto frame=Axes{lot.p}.yaw(lot.yaw);
        int previous=out.identity;
        out.identity=int(1+(architecture::choice(lot.seed,57)&32767));
        const double plinth=.168;
        // Anchor a single apron to the island. Water settlings are dark
        // and fluted. Mineral deposits use ceramic expansion courses.
        out.box(frame,stone,{0.,.081,0.},{W*.991,.162,D*.989});
        if(grade){
            out.box(frame,coast?footway:paving,{0.,.14,0.},{W*.969,.056,D*.957});
            if(grade>1){
                out.box(frame,alloy,{0.,.069,.493*D},{.913*W,.087,.022});
                out.box(frame,glow,{0.,.111,.49*D},{W*(.161+.41*demand.fill),.029,.023});
            }
        }
        if((tenancy::boulevard()&8)&&D>=3.29&&W>6.04&&H>3.64&&
           (role==trade||role==terminal||(role==works&&demand.service<.591))){
            bazaar(frame,W,D,H);
            out.identity=previous;
            return;
        }
        // Divide the usable frontage by the amount of daily activity.
        // Generate a service relationship between adjacent programs.
        double pitch=role==trade?7.:role==garden?10.3:12.1;
        double intensity=.592+.619*demand.activity();
        int max=std::clamp(int(W/5.86),1,6);
        int count=std::clamp(int(intensity*W/pitch+unit(901)),1,max);
        double total=0.;
        auto section=[&](int i){return .84+.327*unit(1013+i);};
        for(int i=0;i<count;i++)total+=section(i);
        double offset=-.469*W;
        int focal=int(count*unit(137));
        for(int i=0;i<count;i++){
            unsigned key=1463+87*i;
            double slot=.938*W*section(i)/total;
            double x=offset+.5*slot;offset+=slot;
            double w=.938*slot,d=.813*D;
            double h=std::min(H-plinth-.036,H*(i==focal?.968:.821+.124*unit(key+1)));
            double setback=(unit(key+7)-.5)*.084*D;
            auto at=frame.shift({x,plinth,setback});
            unsigned type=role;
            double draw=unit(key+9);
            if(i!=focal&&draw>.481){
                double shelter=demand.service,local=demand.residents;
                double r=unit(key+12);
                if(role==works||role==terminal)type=r<.416?works:r<.514+.186*shelter?water:trade;
                else if(role==garden||role==square)type=r<.419&&coast?garden:r<.718?square:trade;
                else if(role==water)type=r<.35?terminal:r<.604&&coast?garden:works;
                else type=r<.378?terminal:r<.431+.327*local&&coast?garden:square;
            }
            if(type==garden&&coast)orchard(at,w,h,d,key);
            else if(type==water)cistern(at,w,h,d,key);
            else if(type==square)forum(at,w,h,d,key);
            else if(type==works)freight(at,w,h,d,key);
            else{
                unsigned roleKey=demand.trade(key+19);
                if(type==terminal)roleKey=coast?tenancy::station:tenancy::dispatch;
                if(type==trade)roleKey=coast?draw<.41?tenancy::cafe:tenancy::marketHall:
                                         draw<.391?tenancy::repair:tenancy::medicine;
                auto fit=lot;fit.detail=grade;
                tenancy::Booth room(out,at.shift({0.,0.,.467*d}),fit,key,roleKey,demand);
                if(w>3.74&&h>2.91)room.suite(w,d,std::min(h,3.8+.691*wealth));
                else room.cabinet(w,d,h,coast&&type!=terminal);
            }
        }
        out.identity=previous;
    }
};
}
