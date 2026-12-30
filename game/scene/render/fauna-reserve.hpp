#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <vector>

// Cell addresses are geodetic. No screen, aim, sender or LOD participates in
// dispersal, anatomy, the ground survey, or the mechanical clock of an animal.
namespace peri::fauna {
namespace stride {
inline bool enabled(){
    static const bool live=[](){
        const char* s="1";
        return s&&s[0]=='1'&&!s[1];
    }();
    return live;
}
}
constexpr double tau=6.2831853071795864769;
struct D {
    double x=0,y=0,z=0;
    D operator+(D b)const{return {x+b.x,y+b.y,z+b.z};}
    D operator-(D b)const{return {x-b.x,y-b.y,z-b.z};}
    D operator-()const{return {-x,-y,-z};}
    D operator*(double t)const{return {x*t,y*t,z*t};}
    double dp(D q)const{return x*q.x+y*q.y+z*q.z;}
    D cross(D q)const{return {y*q.z-z*q.y,z*q.x-x*q.z,x*q.y-y*q.x};}
    double sq()const{return dp(*this);}
    double length()const{return std::sqrt(sq());}
    D unit()const{return *this*(1./std::sqrt(sq()+1.e-30));}
    Vec f32()const{return {float(x),float(y),float(z)};}
    double at(int i)const{return i==0?x:i==1?y:z;}
};
inline D wide(Vec v){return {v.x,v.y,v.z};}
inline D lerp(D a,D b,double t){return a+(b-a)*t;}
inline double cap(double x){return std::clamp(x,0.,1.);}
inline double ease(double x){x=cap(x);return x*x*(3.-2.*x);}
inline double frac(double t){return t-std::floor(t);}
inline double fold(double angle){return angle-tau*std::floor(angle/tau);}
inline unsigned scramble(unsigned h){
    h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;return h^(h>>16);
}
struct Genome {
    unsigned id;
    double draw(unsigned gene)const{return (scramble(id+0x9e3779b9u*gene)>>8)*(1./16777216.);}
    double swing(unsigned gene)const{return 2.*draw(gene)-1.;}
};
struct Basis {
    D u,v,w;
    D xyz(double x,double y,double z)const{return u*x+v*y+w*z;}
    D rotate(double a)const{return u*std::cos(a)+w*std::sin(a);}
    static Basis forward(D forward,D above){
        D x=forward.unit(),z=x.cross(above);
        if(z.sq()<1.e-16)z=x.cross(std::abs(x.y)<.8?D{0,1,0}:D{1,0,0});
        z=z.unit();return {x,z.cross(x),z};
    }
    static Basis tangent(D above,double angle){
        D u=(std::abs(above.y)<.86?D{0,1,0}:D{0,0,1}).cross(above).unit();
        Basis a{u,above,u.cross(above)};
        return forward(a.rotate(angle),above);
    }
};
// A cloven shoe uses the same dimensions for tracing and contact.
// The low point of a tilted ellipsoid lies off its footprint centre.
struct HoofTip {
    D centre,grain,extent,heel,tip;
    HoofTip(D pad,D ahead,D across,D up,int side,bool snow){
        centre=pad+ahead*.005+across*(.014*side)-up*.01;
        grain=ahead-up*.37+across*(.066*side);
        extent={snow?.048:.044,.032,.0165};
        heel=centre-ahead*.029+up*.005;
        tip=centre+ahead*.034-up*.014;
    }
    D low(D up,D vertical)const{
        const auto axis=Basis::forward(grain,up);
        D projection{axis.u.dp(vertical)*extent.x,axis.v.dp(vertical)*extent.y,axis.w.dp(vertical)*extent.z};
        return centre-axis.xyz(projection.x*extent.x,projection.y*extent.y,projection.z*extent.z)*(1./projection.length());
    }
    D callus(D up,D vertical)const{
        const auto axis=Basis::forward(tip-heel,up);
        const D scale{1.,1.23,.881};
        const D dot{axis.u.dp(vertical),axis.v.dp(vertical)*scale.y,axis.w.dp(vertical)*scale.z};
        const D support=axis.xyz(dot.x,dot.y*scale.y,dot.z*scale.z)*(1./dot.length());
        D rear=heel-support*.021,front=tip-support*.015;
        return (rear-front).dp(vertical)<0?rear:front;
    }
};
enum class Species : uint8_t {
    vacant,reedrunner,tidal,scythe,crest,thermal,cloudwhale,crucible,
    kilnwing,basaltback,shoalwing,snowhoof
};
// Survey values for the same vertical line that supplies terrain contact.
// Radius is independent of the current ray footprint. Sea and river level
// here are mean water, before the time-dependent wave displacement.
struct Habitat {
    double elevation=0,wetDepth=0,food=0,trees=0,temperature=0,moisture=0,stress=0;
    bool water=false,coast=false,settled=false,jointed=false;
};
struct Cell {
    int body=0,side=0,u=0,v=0,layer=0;
    bool operator==(const Cell& b)const{
        return body==b.body&&side==b.side&&u==b.u&&v==b.v&&layer==b.layer;
    }
    Genome seed()const{
        unsigned a=unsigned(u)*0x9ddfea08u+unsigned(v)*0xc2b2ae35u;
        unsigned b=unsigned(layer)*0x85ebca6bu+unsigned(1+side+6*body)*0x27d4eb2du;
        return {scramble(scramble(a)^b)};
    }
};
constexpr double radial[5]={10.e6,16.e6,1.42e6,14.e6,11.e6};
// Same gravitational parameters as orbit integration. The gaseous
// atmosphere spans a measurable gravity gradient over 254 km.
constexpr double gm[5]={9.80665*10007790.*10007790.,1.145e15,
    2.716*1427683.174*1427683.174,11.35*1.4e7*1.4e7,8.18*1.1e7*1.1e7};
struct Address {
    Cell cell;
    D up;
    double pitch;
    double level;
    // The true clearance to the four boundaries of the angular
    // cell. Project the whole route into this prism, including the
    // outward stroke of the last member on the outside of a turn.
    double inside()const{
        const double radius=radial[cell.body];
        const int n=int(std::ceil(.25*tau*radius/pitch));
        const double step=.25*tau/n;
        const int polar=cell.side/2;
        double d=std::abs(up.at(polar)),limit=1.;
        for(int k=0;k<2;k++){
            double x=up.at((polar+k+1)%3);
            int j=k?cell.v:cell.u;
            double lo=(j-.5*n)*step,hi=lo+step;
            limit=std::min({limit,x*std::cos(lo)-d*std::sin(lo),
                            d*std::sin(hi)-x*std::cos(hi)});
        }
        double floor=radius-(cell.body==1?71000.:3000.);
        return std::max(.193*pitch,limit*floor-.041);
    }
};
// Equiangular cube cells on all six faces. Inverse angle derivative along
// an individual axis is bounded by sqrt(3) on the face. The narrow halo at
// edges and corners therefore inspects every face reached by the search.
template<class Work> inline void scan(int body,D eye,D pole,double span,double reach,
                                      int layer,double level,Work&& work){
    const double r=radial[body];
    const int size=int(std::ceil(.25*tau*r/span));
    const double step=.25*tau/size;
    const double bound=reach/(r-3000.);
    const int range=int(std::ceil((bound*1.86)/step))+2;
    const double gate=bound*bound;
    for(int face=0;face<6;face++){
        int i=face/2,j=(i+1)%3,k=(i+2)%3;
        double sign=(face&1)?-1.:1.,z=sign*pole.at(i);
        if(z<.5773502691-bound||std::abs(pole.at(j))>z+2*bound||std::abs(pole.at(k))>z+2*bound)continue;
        int u0=int(std::floor(.5*size+std::atan(pole.at(j)/z)/step));
        int v0=int(std::floor(.5*size+std::atan(pole.at(k)/z)/step));
        for(int v=std::max(0,v0-range);v<=std::min(size-1,v0+range);v++){
            for(int u=std::max(0,u0-range);u<=std::min(size-1,u0+range);u++){
                Cell c{body,face,u,v,layer};auto h=c.seed();
                if(h.draw(1)>.75)continue;
                double x=std::tan((u+.5+.216*h.swing(2)-.5*size)*step);
                double y=std::tan((v+.5+.216*h.swing(3)-.5*size)*step);
                D q=i==0?D{sign,x,y}:i==1?D{y,sign,x}:D{x,y,sign};
                D n=q.unit();
                if((n-pole).sq()>gate)continue;
                work(Address{c,n,span,level});
            }
        }
    }
    (void)eye;
}
struct Range {
    int layer;
    double pitch,fade,start;
};
inline Range ground(int b){
    double span=b==0?42.:b==2?51.:b==3?66.:54.;
    return {0,span,3.8*span,2.35*span};
}
inline Range sky(int b){
    double span=b==0?235.:b==1?1550.:b==3?351.:297.;
    return {1,span,2.67*span,1.60*span};
}
struct Grounds {
    // All lengths and gradients of the food patch are in metres.
    double h=0,head=0;
    D normal;
    bool water=false;
    int thermal=0;
};
// Every point in a group is the same geocentric query as bed(point).
// The production ground sampler overloads this function to pack columns.
template<class Survey>
inline void contacts(const Survey& terrain,const D* point,Grounds* surface,int count){
    for(int j=0;j<count;++j)surface[j]=terrain.bed(point[j]);
}
}
#include "fauna-social.hpp"
namespace peri::fauna {
struct Home {
    static constexpr int steps=24,maxlegs=6;
    D point;
    Basis axes;
    Species kind=Species::vacant;
    Habitat habitat;
    double size=0,anchor=0,gravity=0,centroid=0,highest=0,route=0,pace=0,feedLimit=1.;
    double thermalLift=0.;
    int flock=1,legs=0;
    bool snow=false,sidling=false;
    D strideAxis{};
    double length=1.,width=1.,bow=0.,hand=1.;
    Genome genome{};
    // A companion owns its own contacts and food. The shared cue names
    // the same alert event, with a different response time per animal.
    struct Group {
        D bearing;
        Genome cue{};
        double response=0.,young=0.;
        bool member=false;
        social::Trail trail{};
    } group;
    std::unique_ptr<Home> next;
    struct Incline {
        int16_t east=-32768,north=0;
        D up(Basis axes)const{
            return (axes.v+axes.u*(double(east)/16384.)+axes.w*(double(north)/16384.)).unit();
        }
        bool known()const{return east!=-32768;}
        void record(D normal,Basis axes){
            double rise=normal.dp(axes.v);
            if(!(rise>.52))return;
            auto encode=[&](D a){return int16_t(std::round(16384.*normal.dp(a)/rise));};
            east=encode(axes.u);north=encode(axes.w);
        }
    };
    struct Step {D foot[maxlegs];double height=0;Incline grade[maxlegs];};
    // A vacant address, a school and an airborne group have no planted
    // feet. A stationary grazer has one surveyed support polygon. Store
    // a full contact ring only when the animal actually moves along it.
    struct Footplan {
        std::unique_ptr<Step[]> cells;
        Step origin;
        unsigned kept=31;
        void beginRoute(bool walk,bool side=false){
            kept=side?3:31;
            if(walk)cells=std::make_unique<Step[]>(side?3:steps-1);
            else cells.reset();
        }
        Step& operator[](unsigned i){i&=kept;return (cells&&i)?cells[i-1]:origin;}
        const Step& operator[](unsigned i)const{i&=kept;return (cells&&i)?cells[i-1]:origin;}
    };
    Footplan rests{};
    // At a feeding patch the animal can move one hoof to a second print.
    // Keep only valid contacts, independent of stance or observation time.
    struct Adjustment { D point;Incline grade;int leg=-1; } alternate;
    void digit(D root,Basis pose,D* contacts)const{
        const auto vertical=root.unit();
        const auto pad=pose.v*.046;
        for(int i=0;i<2;i++){
            HoofTip tip{pad,pose.u,pose.w,pose.v,i?1:-1,snow};
            contacts[i]=root+tip.callus(pose.v,vertical)*size;
        }
    }
    template<class Survey> static bool clears(const Survey& terrain,const D* feet,int count){
        D probes[maxlegs*2];Grounds support[maxlegs*2];
        for(int i=0;i<count;i++)probes[i]=feet[i].unit();
        contacts(terrain,probes,support,count);
        for(int i=0;i<count;i++){
            double gap=feet[i].length()-terrain.radius-support[i].h;
            if(support[i].water||gap<-.014)return false;
        }
        return true;
    }
    // Narrow hot seams can separate two cold pads. Try the ordinary
    // print, then short fore/aft and lateral placements within reach
    // of the same leg. Ground under a suspended rib is not a contact.
    template<class Survey> bool stone(const Survey& terrain,Basis line,D& base,Incline& grade,
                                      D seed,const Grounds& first,int tries=9)const{
        const D offsets[9]={{},{.066,0.,0.},{-.066,0.,0.},{0.,0.,.061},{0.,0.,-.061},
            {.067,0.,.059},{-.067,0.,.059},{.067,0.,-.059},{-.067,0.,-.059}};
        D origin=seed*(terrain.radius+first.h);
        for(int i=0;i<tries;i++){
            D pivot=origin;
            if(i){
                auto off=offsets[i];
                D n=(pivot+line.xyz(off.x,0.,off.z)*size).unit();
                auto s=terrain.bed(n);
                if(s.water||s.thermal==2||std::abs(s.h-first.h)>.071*size)continue;
                pivot=n*(terrain.radius+s.h);
            }else if(first.thermal==2)continue;
            D flanks[2];bool open=false;
            for(int j=0;j<2;j++){
                D n=(pivot+line.xyz(.065,0.,j?.028:-.028)*size).unit();
                auto s=terrain.bed(n);
                if(s.thermal==2||s.water){open=true;break;}
                flanks[j]=n*(terrain.radius+s.h)-pivot;
            }
            if(open)continue;
            D normal=(flanks[1]-flanks[0]).cross(flanks[0]+flanks[1]).unit();
            if(!(normal.dp(axes.v)>.846))continue;
            Incline sign;sign.record(normal,axes);
            normal=sign.up(axes);
            Basis pad=Basis::forward(line.u-normal*normal.dp(line.u),normal);
            // Confirm the tips at the final angle of the tarsus and
            // the back of the pad. Axial probes are not enough here.
            constexpr D test[]={{.081,.010,-.027},{.081,.010,.027},
                                {.065,0.,-.028},{.065,0.,.028},{-.036,0.,0.}};
            for(auto q:test){
                D check=pivot+pad.xyz(q.x,q.y,q.z)*size;
                auto s=terrain.bed(check.unit());
                if(s.thermal==2||s.water||check.length()-terrain.radius-s.h<-.006){
                    open=true;break;
                }
            }
            if(open)continue;
            base=pivot-point;grade=sign;
            return true;
        }
        return false;
    }
    template<class Survey> void replant(const Survey& terrain){
        D probes[8];Grounds ground[8];
        const auto& bed=rests[0];
        const double toe=legs==6?.065:.046,side=legs==6?.028:.018;
        for(int i=0;i<2;i++){
            D start=point+bed.foot[i];
            // Exchange the resting stagger rather than reaching farther
            // ahead into unsurveyed ground. Splay the transferring digit.
            double reach=bed.foot[i].dp(axes.u)/size-hip(i,legs);
            double stride=std::copysign((legs==6?.078:.145)*(.78+.36*genome.draw(449+i)),-reach);
            D stroke=axes.xyz(stride,0.,i?.018:-.018)*size;
            probes[i*4]=(start+stroke).unit();
            probes[i*4+1]=(start+stroke+axes.xyz(toe,0.,-side)*size).unit();
            probes[i*4+2]=(start+stroke+axes.xyz(toe,0.,side)*size).unit();
            probes[i*4+3]=(start+stroke*.5).unit();
        }
        contacts(terrain,probes,ground,8);
        for(int choice=0;choice<2;choice++){
            int i=choice^(genome.draw(451)<.5);
            int j=i*4;
            if(ground[j].water||ground[j+1].water||ground[j+2].water||ground[j+3].water)continue;
            D start=point+bed.foot[i];
            D end=probes[j]*(terrain.radius+ground[j].h);
            D travel=end-start;
            if(std::abs(travel.dp(axes.v))>.041*size)continue;
            D centre=probes[j+3]*(terrain.radius+ground[j+3].h);
            if(std::abs((centre-(start+travel*.5)).dp(axes.v))>.018*size)continue;
            D a=probes[j+1]*(terrain.radius+ground[j+1].h)-end;
            D b=probes[j+2]*(terrain.radius+ground[j+2].h)-end;
            D normal=(b-a).cross(a+b).unit();
            if(!(normal.dp(axes.v)>.843))continue;
            if(habitat.jointed){
                if(!stone(terrain,axes,alternate.point,alternate.grade,probes[j],ground[j],1))continue;
                alternate.leg=i;
                return;
            }
            if(legs==4){
                D toes[2];
                Basis candidate=Basis::forward(axes.u-normal*normal.dp(axes.u),normal);
                digit(end,candidate,toes);
                if(!clears(terrain,toes,2))continue;
            }
            alternate.point=end-point;
            alternate.leg=i;
            alternate.grade.record(normal,axes);
            return;
        }
    }
    bool inhabited()const{return kind!=Species::vacant;}
    // Closed route with identified, planted feet. Longitude, not frame
    // count, selects stance. Wrapped phase unwinds exactly at step zero.
    static constexpr double haltPhase=.774;
    int mealStride()const{return sidling?2:group.trail.steps?group.trail.steps:4+2*int(genome.draw(61)*3.);}
    double stance(int step,int leg)const{
        // A halt lies in a single stance cycle of each leg. Only extend
        // the supports which would otherwise be off the ground then.
        // The duty fraction is fixed for the duration of a complete step.
        double duty=legs==4?.671:.682;
        if(step%mealStride()==0)
            duty=std::max(duty,haltPhase-delay(leg,legs)+.013);
        return duty;
    }
    static double delay(int index,int legs){
        // A slow lateral-sequence walk. The hind hoof leads on its side
        // so the body's weight shifts onto two neighbours during swing.
        if(legs==4)return (index<2?.25:0.)+((index&1)?.5:0.);
        return ((index/2+index%2)&1)*.5+(legs==6?.046*(index/2):0.);
    }
    static double hip(int index,int legs){return (legs==6?.42:.418)*(1.-2.*(index/2)/(legs/2-1));}
    static double beam(int index,int legs){
        return ((index&1)?1.:-1.)*(legs==6?.378:.137);
    }
    double spread(int i)const{
        if(legs!=6||route<=0.||sidling||!stride::enabled())return 0.;
        // A tripod turn sweeps the outside legs farther than the
        // shoulder spacing. Give the middle pad its own track before
        // probing the bed, so the trailing claws miss the front pad.
        double side=(i&1)?1.:-1.;
        if(side==hand)return 0.;
        return side*(i/2==1?.093:-.051)*ease((route-1.28)/.39);
    }
    double turn(double ticks)const{return route>0?hand*ticks*(tau/steps):0.;}
    D track(double t)const{
        if(route<=0)return {};
        if(sidling)return strideAxis*((.5-.5*std::cos(.25*tau*(t-haltPhase)))*route*size);
        double a=turn(t),c=std::cos(a),s=std::sin(a);
        return axes.xyz(c*length+bow*(2.*c*c-1.),0.,s*width+bow*c*s)*(route*size);
    }
    Basis trackFrame(double t)const{
        if(route<=0||sidling)return axes;
        double a=turn(t),c=std::cos(a),s=std::sin(a);
        D forward=axes.xyz(-s*(length+4.*bow*c),0.,c*width+bow*(2.*c*c-1.))*hand;
        return Basis::forward(forward,axes.v);
    }
    double ambit(bool tight)const{
        // A grazing turn must leave room between the inner forefoot
        // and the planted hind foot. Abbreviate the arc on a small
        // clearing, without rescaling its animal or slide distance.
        if(tight)return (legs==6?1.126:.956)+.127*genome.draw(234);
        return 1.683+.272*genome.draw(53);
    }
    double budget(bool tight)const{
        double extra=tight?.068:.147;
        double appeal=tight?.031:.053;
        return ambit(tight)*(1.+extra*genome.draw(55)+std::abs(appeal*genome.swing(57)));
    }
    template<class Survey> bool footing(const Survey& terrain,bool walk,bool tight=false){
        route=walk?ambit(tight):0.;
        hand=group.trail.sense?group.trail.sense:genome.draw(54)<.5?-1.:1.;
        length=1.+(tight?.068:.147)*genome.draw(55);
        width=1.-(tight?.078:.164)*genome.draw(56);
        bow=(tight?.031:.053)*genome.swing(57);
        if(!terrain.clear(axes.v,habitat,size,route*(length+std::abs(bow))))return false;
        rests.beginRoute(walk);
        int count=walk?steps:1;
        double high=-1.e6,low=1.e6;
        // Begin at opposite ends of the candidate route. An excessive
        // grade or a wet bank is normally evident after two to four
        // contacts. Accepted routes keep every original foothold.
        constexpr int sequence[24]={0,12,6,18,3,15,9,21,1,13,7,19,4,16,10,22,2,14,8,20,5,17,11,23};
        static_assert(steps==24);
        unsigned ready=0;
        for(int order=0;order<count;order++){
            int k=sequence[order];
            Step& s=rests[k];
            D probes[1+maxlegs];
            Grounds ground[1+maxlegs];
            probes[0]=(point+track(double(k))).unit();
            for(int i=0;i<legs;i++){
                double t=k+delay(i,legs)+.5*stance(k,i);
                Basis a=trackFrame(t);
                // Parked animals retain the last uneven stride. Choose
                // the offset here so each hoof has its own surveyed bed.
                double park=0;
                if(!walk){
                    double reach=(legs==6?.032:(i<2?.089:.079))*(.536+.624*genome.draw(427+i/2));
                    park=(genome.draw(430)<.5?-1.:1.)*((i&1)?1.:-1.)*(i<2?reach:-reach);
                }
                D reach=track(t)+a.xyz(hip(i,legs)+park,0.,beam(i,legs)+spread(i))*size;
                if(!walk&&legs==6)reach=reach+a.w*((i&1)?1.:-1.)*(i/2==1?.053:.013)*size;
                probes[i+1]=(point+reach).unit();
            }
            contacts(terrain,probes,ground,1+legs);
            auto b=ground[0];
            if(b.water)return false;
            s.height=b.h-habitat.elevation;
            if(std::abs(s.height)>.42*size)return false;
            high=std::max(s.height,high);low=std::min(s.height,low);
            for(int i=0;i<legs;i++){
                D n=probes[i+1];
                Grounds q=ground[i+1];
                if(q.water)return false;
                s.foot[i]=n*(terrain.radius+q.h)-point;
                s.grade[i]=Incline{};
                if(habitat.jointed){
                    Basis contact=trackFrame(k+delay(i,legs)+.5*stance(k,i));
                    if(!stone(terrain,contact,s.foot[i],s.grade[i],n,q))return false;
                }
                const double amount=s.foot[i].dp(axes.v);
                if(std::abs(amount-s.height)>.216*size)return false;
                high=std::max(high,amount);low=std::min(low,amount);
            }
            if(high-low>.399*size)return false;
            if(walk){
                for(int j:{(k+steps-1)%steps,(k+1)%steps})if(ready&(1u<<j)){
                    const Step& next=rests[j];
                    if(std::abs(s.height-next.height)>.21*size)return false;
                    for(int i=0;i<legs;i++)
                        if(std::abs((s.foot[i]-next.foot[i]).dp(axes.v))>.19*size)return false;
                }
                ready|=1u<<k;
            }
        }
        if(!walk){
            // Grazing sweeps a patch ahead of the planted toes. A slope can
            // miss every foot yet cut right across the animal's lowered jaw.
            D fore=rests[0].foot[0]+rests[0].foot[1];
            D aft=rests[0].foot[legs-1]+rests[0].foot[legs-2];
            double lean=.562*std::clamp(.56*(fore-aft).dp(axes.v)/size,-.31,.31);
            double rise=0.;
            D probes[9];
            Grounds ground[9];
            for(int i=0;i<3;i++)for(int j=-1;j<=1;j++){
                double front=legs==6?.472+.129*i:.586+.183*i;
                double side=j*(legs==6?.131:.174);
                probes[i*3+j+1]=(point+axes.xyz(front,0.,side)*size).unit();
            }
            contacts(terrain,probes,ground,9);
            for(int i=0;i<9;i++){
                double front=legs==6?.472+.129*(i/3):.586+.183*(i/3);
                Grounds q=ground[i];
                if(q.water)return false;
                rise=std::max(rise,(q.h-habitat.elevation)/size-front*lean);
                if(q.thermal==2)rise=std::max(rise,.129);
            }
            if(rise>(legs==6?.134:.43))return false;
            feedLimit=legs==6?cap((.151-rise)/.127):cap(1.-1.83*(rise-.077));
        }else{
            feedLimit=legs==6?.41:std::max(.405,.927-1.39*(high-low)/size);
        }
        // A toe can touch a bank the other three hooves cannot see.
        // Resolve its cap at the two front supports, then fit a physical
        // tangent from their geocentric endpoints and the heel pivot.
        for(int k=0;k<count;k++){
            Step& stance=rests[k];
            if(habitat.jointed)continue;
            // Compare the relief across a foot width to the compressible
            // depth of the contact. Flat patches already have the tangent
            // supplied by the standing polygon and need no extra solve.
            D fore=stance.foot[0]+stance.foot[1];
            D aft=stance.foot[legs-1]+stance.foot[legs-2];
            double pitch=std::abs((fore-aft).dp(axes.v))/(4.*hip(0,legs)*size);
            double crown=std::abs((fore+aft).dp(axes.v)*.25-stance.height)/(.42*size);
            double roll=0;
            for(int i=0;i<legs;i+=2){
                double slope=std::abs((stance.foot[i+1]-stance.foot[i]).dp(axes.v));
                roll=std::max(roll,slope/(2.*std::abs(beam(i,legs))*size));
            }
            if(legs==6&&(pitch+roll+crown)*size*.086<(walk?.0125:.0047))continue;
            D probes[maxlegs*2];
            Grounds support[maxlegs*2];
            for(int i=0;i<legs;i++){
                D root=point+stance.foot[i];
                Basis contact=trackFrame(k+delay(i,legs)+.5*this->stance(k,i));
                double front=legs==6?.065:.046,side=legs==6?.028:.018;
                for(int s=0;s<2;s++)
                    probes[2*i+s]=(root+contact.xyz(front,0.,s?side:-side)*size).unit();
            }
            contacts(terrain,probes,support,legs*2);
            for(int i=0;i<legs;i++){
                D low[2];
                for(int s=0;s<2;s++){
                    int j=2*i+s;
                    if(support[j].water)return false;
                    low[s]=probes[j]*(terrain.radius+support[j].h)-(point+stance.foot[i]);
                }
                D normal=(low[1]-low[0]).cross(low[0]+low[1]).unit();
                if(!(normal.dp(axes.v)>.763))return false;
                stance.grade[i].record(normal,axes);
            }
            if(legs==4){
                D toes[maxlegs*2];
                for(int i=0;i<legs;i++){
                    Basis contact=trackFrame(k+delay(i,legs)+.5*this->stance(k,i));
                    D normal=stance.grade[i].up(axes);
                    contact=Basis::forward(contact.u-normal*normal.dp(contact.u),normal);
                    digit(point+stance.foot[i],contact,toes+2*i);
                }
                if(!clears(terrain,toes,legs*2))return false;
            }
        }
        alternate.leg=-1;
        if(!walk)replant(terrain);
        highest=high;return true;
    }
    double territory()const{
        // A union over the complete orbit and the full reach of the
        // muzzle, horns, tail and kneeling body, in tangent metres.
        return (route*(length+std::abs(bow))+1.353)*size+.12;
    }
    // A six-legged collector on a vent often cannot turn a circle
    // around its food. Survey two tripod transfers to the next cold
    // patch and the same contacts on the way back. This keeps both
    // stances and their support plane fixed between observers.
    template<class Survey> void sidestep(const Survey& terrain){
        if(legs!=6||route>0.)return;
        const auto& base=rests[0];
        for(int attempt=0;attempt<3;attempt++){
            double span=(.231+.093*genome.draw(559))*(attempt==2?.647:1.);
            if(!terrain.clear(axes.v,habitat,size,span)){
                if(!attempt)++attempt;
                continue;
            }
            const double yaw=genome.swing(563+attempt)*.514;
            D slide=axes.rotate(yaw+((attempt+(genome.draw(565)<.5))%2?.25:-.25)*tau);
            Step stepsOut[2];
            bool okay=true;
            double peak=0.;
            for(int j:{1,0}){
                auto& s=stepsOut[j];
                D move=slide*(size*span*(j?1.:.5));
                D sites[maxlegs+1];
                Grounds sampled[maxlegs+1];
                sites[0]=(point+move).unit();
                for(int l=0;l<legs;++l)sites[l+1]=(point+base.foot[l]+move).unit();
                contacts(terrain,sites,sampled,legs+1);
                s.height=sampled[0].h-habitat.elevation;
                if(sampled[0].water||std::abs(s.height)>.127*size){okay=false;break;}
                for(int l=0;l<legs;l++){
                    if(!stone(terrain,axes,s.foot[l],s.grade[l],sites[l+1],sampled[l+1])){okay=false;break;}
                    const double h=s.foot[l].dp(axes.v);
                    peak=std::max(peak,h);
                    if(std::abs(h-s.height)>.165*size||std::abs(h-base.foot[l].dp(axes.v))>.19*size){
                        okay=false;break;
                    }
                    if(j)continue;
                    for(const Step* endpoint:{&base,static_cast<const Step*>(&stepsOut[1])}){
                        D delta=s.foot[l]-endpoint->foot[l];
                        if(delta.sq()>.298*.298*size*size||std::abs(delta.dp(axes.v))>.13*size){
                            okay=false;break;
                        }
                    }
                    if(!okay)break;
                }
                if(!okay)break;
            }
            if(!okay)continue;
            // The returning tripod revisits exactly the outbound pads.
            // Store one period, shared over all six repetitions.
            rests.beginRoute(true,true);
            rests[1]=rests[3]=stepsOut[0];
            rests[2]=stepsOut[1];
            sidling=true;
            strideAxis=slide;
            length=width=1.;bow=0.;
            alternate.leg=-1;highest=std::max(highest,peak);
            route=span;
            return;
        }
    }
    static bool clawSupport(){
        static const bool active=[](){
            const char* p="1";
            return p&&p[0]=='1'&&p[1]==0;
        }();
        return active;
    }
    // A broad stance can straddle a small ridge. Measure each claw at
    // the actual low point of its tapered end, in the surveyed pad frame.
    // Pitch the pad around the existing contact on the loaded side.
    // Route, placement, timing and population are untouched.
    template<class Survey> void alignPads(const Survey& terrain){
        constexpr double reach=.0804279037086364,sole=.0046173010606272;
        const int count=route>0.?(sidling?4:steps):1;
        for(int k=0;k<count;k++){
            Step& s=rests[k];
            Basis pad[maxlegs];
            D column[2*maxlegs];
            Grounds stone[2*maxlegs];
            double base[2*maxlegs];
            for(int i=0;i<legs;i++){
                double t=k+delay(i,legs)+.5*stance(k,i);
                Basis line=trackFrame(t);
                D n;
                if(s.grade[i].known())n=s.grade[i].up(axes);
                else{
                    D right=s.foot[i|1]-s.foot[i&~1];
                    D forward=s.foot[i&1]-s.foot[legs-2+(i&1)];
                    n=right.cross(forward).unit();
                    if(n.dp(line.v)<.79)n=line.v;
                }
                pad[i]=Basis::forward(line.u-n*n.dp(line.u),n);
                for(int sign=0;sign<2;sign++){
                    const int j=i*2+sign;
                    D q=point+s.foot[i]+pad[i].xyz(reach,sole,sign?.027:-.027)*size;
                    double radius=q.length();
                    column[j]=q*(1./radius);
                    base[j]=radius-terrain.radius;
                }
            }
            contacts(terrain,column,stone,legs*2);
            for(int i=0;i<legs;i++){
                int j=i*2;
                double drive=std::max(stone[j].h-base[j],stone[j+1].h-base[j+1]);
                if(!(drive>.003))continue;
                double pitch=std::min(.34,(drive-.0024)/(reach*size));
                D normal=(pad[i].v-pad[i].u*pitch).unit();
                if(normal.dp(axes.v)>.72)s.grade[i].record(normal,axes);
            }
        }
    }
    template<class Survey> void accompany(const Address& cell,const Survey& terrain){
        if(!legs||!inhabited())return;
        // An equiangular cell with jitter bounded by .216 remains at
        // least .284 angular steps from each border. A cubed-sphere
        // face shrinks that distance by at worst sqrt(2). Leave a
        // margin below .2008 steps to account for the radial relief.
        const bool shared=social::enabled();
        const double budget=shared?std::min(.221*cell.pitch,cell.inside()):.193*cell.pitch;
        const double food=cap(habitat.food);
        const double offer=(legs==6?.742:.881)*food*(.727+.273*food);
        if(genome.draw(122)>offer)return;
        const int children=1+int(genome.draw(123)<.54*food)+int(genome.draw(124)<.23*food);
        double phase=tau*genome.draw(125);
        const double outer=territory();
        Home* last=this;
        for(int i=0;i<children;++i){
            Genome g{scramble(genome.id+0x50c5c159u*unsigned(i+1))};
            double young=g.draw(151)<(i?.378:.597)?ease(.59+.39*g.draw(152)):0.;
            double scale=young>0.?(.508+.22*g.draw(153)):(.824+.216*g.draw(154));
            double body=size*scale;
            bool mobile=g.draw(157)<(shared?(route>0.?.878:.343):(route>0.?.696:.379));
            // Prospective home centres lie on fresh grass beyond all
            // footholds of the leading animal, even on a narrow bend.
            double room=budget-(1.353*body+.12);
            double spacing=outer+1.353*body+.29;
            if(spacing>room)continue;
            // Allocate an individual bend to a mobile follower only
            // when the entire swept volume fits its own patch of soil.
            // If not, leave room for a planted forager as before.
            if(shared&&mobile){
                double arc=(legs==6?1.126:.956)+.127*g.draw(234);
                double extra=arc*(1.+.068*g.draw(55)+std::abs(.031*g.swing(57)))*body;
                double left=spacing-.103+extra,right=room-extra;
                if(left<=right){spacing=left;room=right;}
            }
            double reach=spacing+(room-spacing)*g.draw(159);
            D forward=axes.rotate(phase+2.2917*i+.43*g.swing(161));
            D toward=(point+forward*reach).unit();
            Habitat site=terrain.at(toward,cell.pitch,false);
            if(site.water||site.settled||site.food<.143)continue;
            D anchor=toward*(terrain.radius+site.elevation);
            if(std::abs(site.elevation-habitat.elevation)>.274*reach)continue;
            if(terrain.occupied(anchor,24.))continue;
            auto fits=[&](double reserve){
                if(reach+reserve>budget)return false;
                for(const Home* n=this;n;n=n->next.get()){
                    D off=anchor-n->point;
                    double radius=reserve+n->territory()+.059;
                    if(off.sq()-std::pow(off.dp(axes.v),2)<radius*radius)return false;
                }
                return true;
            };
            double safe=1.353*body+.12;
            if(!fits(safe))continue;
            auto peer=std::make_unique<Home>();
            peer->genome=g;peer->habitat=site;
            peer->point=anchor;
            peer->size=body;peer->legs=legs;peer->snow=snow;
            const double yaw=g.swing(162)*(shared&&mobile&&route>0.&&!sidling?.192:young>.5?.922:2.763);
            D turn=axes.rotate(yaw);
            peer->axes=Basis::forward(turn-toward*toward.dp(turn),toward);
            peer->gravity=gm[cell.cell.body]/anchor.sq();
            peer->group={-forward,genome,.19+.21*g.draw(148)+.07*reach,young,true};
            if(shared&&mobile)social::pair(*peer,*this);
            if(!(mobile&&fits(safe+peer->budget(false)*body)&&peer->footing(terrain,true))&&
               !(mobile&&fits(safe+peer->budget(true)*body)&&peer->footing(terrain,true,true))&&
               !peer->footing(terrain,false))continue;
            if(!fits(peer->territory()))continue;
            peer->kind=kind;
            peer->pace=std::sqrt(peer->gravity/body)*(.257+.137*g.draw(12));
            if(!group.member)group={forward,genome,0.,0.,true};
            last->next=std::move(peer);
            last=last->next.get();
        }
    }
    static bool possible(const Address& cell){
        int id=cell.cell.body;
        if(id==1)return true;
        return cell.cell.seed().draw(7)<=(cell.cell.layer?(id==0?.979:id==3?.691:.629):.861);
    }
    // The analytic turn radius contains two radial variations with
    // amplitudes .064 and .071. Reserve both before allocating a row.
    void fitTurn(const Address& cell,double sideways,double minimum){
        const double room=cell.inside();
        for(;;){
            double reserve=sideways*(flock/2);
            double required=(minimum+reserve)*size/.865;
            double available=(room-(1.001+reserve)*size)/1.135;
            if(required<=std::min(route,available)){
                route=std::min(route,available);
                return;
            }
            if(flock==1){
                route=std::min(route,available);
                return;
            }
            flock=std::max(1,2*(flock/2)-1);
        }
    }
    template<class Survey> void establish(const Address& cell,const Survey& terrain,const Habitat* sampled=nullptr){
        int id=cell.cell.body;genome=cell.cell.seed();
        axes=Basis::tangent(cell.up,tau*genome.draw(5));
        const double mass=genome.draw(6),gate=genome.draw(7);
        if(id==1){
            // Gas-filled bladders hold a pressure shelf. This is a true
            // three-dimensional niche, not a population on a solid sphere.
            double belt=std::abs(cell.up.dp(wide(ringNormal).unit()));
            double base=cell.level+cell.pitch*.33*genome.swing(10);
            if(base<-70000.||base>184000.)return;
            double nutrients=.53+.35*std::sin(belt*28.+2.4e-5*base);
            if(gate>.41+.51*nutrients)return;
            point=cell.up*(terrain.radius+base);
            gravity=gm[id]/point.sq();
            if(terrain.occupied(point,.38*cell.pitch))return;
            kind=Species::cloudwhale;flock=1+int(2.78*genome.draw(8));
            size=19.+45.*mass;route=cell.pitch*(.107+.059*genome.draw(12));
            fitTurn(cell,1.19,1.31);
            pace=(7.+16.*genome.draw(9))/route;
            habitat.moisture=nutrients;return;
        }
        // A draw outside the maximum ecological acceptance envelope
        // cannot survive any actual habitat below. The upper bounds
        // include sea colonies and the most fertile wet forests.
        if(!possible(cell))return;
        habitat=sampled?*sampled:terrain.at(cell.up,cell.pitch,cell.cell.layer!=0);
        if(habitat.settled)return;
        point=cell.up*(terrain.radius+habitat.elevation);
        gravity=gm[id]/point.sq();
        if(terrain.occupied(point,cell.cell.layer?cell.pitch+24.:33.))return;
        if(cell.cell.layer){
            double density=id==0?.24+.542*habitat.food+.196*habitat.moisture:
                           id==3?std::min(.69,.271+.47*habitat.food+.323*habitat.stress):.195+.433*habitat.food;
            if(id==2||gate>density)return;
            bool sea=id==0&&habitat.water;
            // Keep the outside of turns above all eight surveyed slopes.
            // In broken country the available thermals are higher.
            double reach=cell.pitch*(.103+.043*genome.draw(9));
            double top=0,rough=0;
            int vents=0;
            D probes[8];
            Grounds ground[8];
            for(int i=0;i<8;i++)probes[i]=(point+axes.rotate(tau*i/8.)*reach).unit();
            contacts(terrain,probes,ground,8);
            for(int i=0;i<8;i++){
                Grounds q=ground[i];
                vents+=q.thermal==2;
                double h=q.h-habitat.elevation;
                top=std::max(top,h);rough=std::max(rough,std::abs(h));
            }
            if(rough>1.3*reach)return;
            anchor=top+.54*rough+(sea?12.:41.)+22.*genome.draw(18);
            // Rising air over warm basalt supports the broadest soaring
            // wing. The flock and the swept turn still use actual span.
            size=(id==0?1.449:id==3?2.74:1.824)*(.73+.552*mass);
            route=reach;
            flock=1+int((2.+6.*habitat.food+1.5*genome.draw(11))*genome.draw(8));
            if(id==3){
                // Open fractures feed narrow convective columns. The
                // strongest can support a much broader soaring morph.
                double supply=cap(.57*habitat.food+.211*vents+.469*habitat.stress);
                thermalLift=ease((supply-.224)/.651);
                double plume=ease((thermalLift+.282*genome.swing(581)-.251)/.594);
                size+=plume*(2.362+1.585*mass);
                if(size>3.512)flock=std::min(flock,5);
            }
            fitTurn(cell,1.207,1.68);
            if(id==3){
                // The outside wing tip and the inner edge of the bank
                // sweep different terrain. Survey both before committing
                // to the lower glide, independent of flight phase.
                double reserve=size*(.81+1.207*(flock/2));
                double high=1.135*route+reserve,low=std::max(0.,.865*route-reserve);
                for(int band=0;band<2;band++){
                    for(int i=0;i<8;i++){
                        D dir=axes.rotate(tau*(i+.467*band)/8.);
                        probes[i]=(point+dir*(band?high:low)).unit();
                    }
                    contacts(terrain,probes,ground,8);
                    for(auto& q:ground){
                        double h=q.h-habitat.elevation;
                        top=std::max(top,h);rough=std::max(rough,std::abs(h));
                    }
                }
                if(rough>1.3*reach)return;
                anchor=top+.703*rough+19.+14.*genome.draw(18)+.37*size;
            }
            pace=(.692+.447*genome.draw(13))*std::sqrt(gravity/route)*.65;
            if(id==3)pace*=1.+.179*thermalLift;
            kind=id==0?(sea?Species::scythe:habitat.trees>.49?Species::crest:Species::thermal):
                         id==3?Species::kilnwing:Species::shoalwing;
            return;
        }
        if(id==0&&habitat.water){
            if(habitat.wetDepth<6.2||gate>.192+.339*habitat.food)return;
            // Check the whole corridor, including flank swimmers and
            // the tail in the outside row. The centreline alone misses
            // narrow headlands and submerged ends of sand bars.
            route=cell.pitch*.146;
            size=1.36+1.12*mass;flock=2+int(3.21*genome.draw(8));
            fitTurn(cell,.73,.816);
            double extent=1.135*route+size*(1.001+.73*(flock/2));
            D probes[24];
            Grounds ground[24];
            for(int i=0;i<8;i++)probes[i]=(point+axes.rotate(tau*(i+.25)/8.)*route).unit();
            for(int i=0;i<16;i++)probes[i+8]=(point+axes.rotate(tau*i/16.)*extent).unit();
            contacts(terrain,probes,ground,24);
            for(int i=0;i<24;i++){
                Grounds h=ground[i];
                if(!h.water||h.head<4.2||std::abs(h.h-habitat.elevation)>.061)return;
            }
            pace=std::sqrt(gravity*route)*(.468+.183*genome.draw(9))/route;
            kind=Species::tidal;
            return;
        }
        if(habitat.water||gate>.22+.64*habitat.food)return;
        size=(id==0?1.163:id==2?1.175:id==3?1.407:1.249)*(.76+.59*mass);
        // A crown is not a solid standing at the centre of its shadow.
        // Let the measured stems and terrain constrain the available
        // path, while high canopy selects for a smaller browsing body.
        if(id==0)size*=1.-.232*ease((habitat.trees-.233)/.43);
        legs=(id==2||id==3)?6:4;
        snow=id==4;
        bool grazing=genome.draw(13)<.758;
        if(!(grazing&&footing(terrain,true))&&!(grazing&&footing(terrain,true,true))&&
           !footing(terrain,false))return;
        if(grazing&&legs==6&&route<=0.)sidestep(terrain);
        kind=id==0?Species::reedrunner:id==2?Species::crucible:
             id==3?Species::basaltback:Species::snowhoof;
        pace=std::sqrt(gravity/size)*(.257+.137*genome.draw(12));
        accompany(cell,terrain);
        if(kind==Species::crucible&&clawSupport())
            for(Home* animal=this;animal;animal=animal->next.get())animal->alignPads(terrain);
        if(next&&social::enabled())social::arrange(*this);
    }
};
// Exact cell identity, including domain and vertical stratum. A collision in
// the small resident cache can only trigger a repeat solve of identical input.
struct Admission {
    const void* item;
    bool (*visible)(const void*,const Address&,const Habitat&,double);
};
template<class Survey> inline std::shared_ptr<const Home> survey(const Address& a,const Survey& surface,
                                                               const Admission* filter=nullptr){
    struct Entry {
        Cell address;
        std::shared_ptr<const Home> home;
        uint64_t stamp=0;
        Habitat site{};
    };
    struct Bucket {
        std::mutex guard;
        Entry entry[4];
        uint64_t tick=0;
        Entry* find(const Cell& c){
            for(auto& elem:entry)
                if(elem.stamp&&c==elem.address){
                    elem.stamp=++tick;
                    return &elem;
                }
            return nullptr;
        }
    };
    static Bucket buckets[1024];
    static const std::shared_ptr<const Home> empty=std::make_shared<Home>();
    if(!Home::possible(a))return empty;
    auto& s=buckets[a.cell.seed().id>>22];
    Habitat site{};
    std::shared_ptr<const Home> warmed;
    bool known=false;
    {
        std::lock_guard<std::mutex> l(s.guard);
        if(auto* p=s.find(a.cell)){
            warmed=p->home;
            if(warmed&&(!filter||warmed==empty||a.cell.body==1))return warmed;
            site=warmed?warmed->habitat:p->site;
            known=true;
        }
    }
    // A zoom pass may need only elevation and the water state. Remember
    // the site as an unexpanded candidate. It remains occupied or vacant
    // regardless of the pose of any observer, even on a different worker.
    bool pause=false;
    if(filter&&a.cell.body!=1){
        const bool repeat=known;
        if(!known)site=surface.at(a.up,a.pitch,a.cell.layer!=0);
        known=true;
        pause=!filter->visible(filter->item,a,site,surface.radius);
        if(pause&&repeat)return empty;
    }
    if(warmed)return pause?empty:warmed;
    // Arithmetic is outside the mutex. A cold negative site reuses a
    // single immutable vacancy instead of allocating a dozen foot poses.
    std::shared_ptr<const Home> h;
    if(!pause){
        Home fresh;
        fresh.establish(a,surface,known?&site:nullptr);
        h=fresh.inhabited()?std::make_shared<Home>(std::move(fresh)):empty;
    }
    std::lock_guard<std::mutex> l(s.guard);
    if(auto* p=s.find(a.cell)){
        if(pause)return empty;
        if(!p->home)p->home=h;
        return p->home;
    }
    auto* victim=s.entry;
    for(auto& candidate:s.entry)if(candidate.stamp<victim->stamp)victim=&candidate;
    *victim={a.cell,h,++s.tick,site};
    return pause?empty:h;
}
}
