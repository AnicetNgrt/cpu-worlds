#pragma once
#include "parts.hpp"
#include "metro-live.hpp"
#include <atomic>
#if __has_include("habitat-terraces.hpp")
#include "habitat-terraces.hpp"
#endif
namespace peri::metropolis::metro {
// A local two-way walk is one closed orbit, traversed in arclength.
// Resolved bodies use the identical clock and gait in primary images,
// mirror paths and local-light occluders. Move at cruise between shops,
// reduce speed on the last metres and take a half turn without teleporting.
struct Concourse {
    double half,radius,v0,v1,ramp,constant,arc,halfPeriod,distance;
    double acceleration,lead,trim,bend,straight,steps;
    Concourse(double extent,double offset,double speed):
        half(extent),radius(offset),v0(std::sqrt(1.13*offset)),v1(std::max(speed,v0+.001)){
        ramp=std::min((v1-v0)/.79,2.*extent/(v0+v1));
        constant=(2.*extent-ramp*(v0+v1))/v1;
        arc=plan::tau*.5*radius/v0;
        halfPeriod=arc+constant+2*ramp;
        distance=2.*half+radius*plan::tau*.5;
        acceleration=(v1-v0)/ramp;
        lead=accelerating(ramp);
        trim=v1/(.57*(1.+v1));
        bend=v0/(.57*(1.+v0));
        straight=2.*lead+constant*trim;
        steps=straight+bend*arc;
    }
    // The stride controller in Rig chooses a metric stride
    // 0.57 * (1 + velocity). Integrate its reciprocal over the
    // acceleration ramps too, without a discontinuity at the turn.
    double accelerating(double t)const{
        return (t-std::log1p(acceleration*t/(1.+v0))/acceleration)/.57;
    }
    double gait(double seconds)const{
        auto lap=std::floor(seconds/halfPeriod);
        double t=seconds-lap*halfPeriod;
        double phase=steps*lap;
        if(t<=ramp)return phase+accelerating(t);
        if(t<=ramp+constant)return phase+lead+(t-ramp)*trim;
        if(t<=halfPeriod-arc)return phase+straight-accelerating(halfPeriod-arc-t);
        return phase+straight+bend*(t-halfPeriod+arc);
    }
    // Invert the monotone phase to obtain the time at which a sole
    // would be below its hip. A footprint is now an event on the path,
    // independent of the frame time requesting it.
    double when(double phase)const{
        double lap=std::floor(phase/steps),u=phase-lap*steps;
        double start=lap*halfPeriod;
        if(u>=straight)return start+halfPeriod-arc+(u-straight)/bend;
        if(u>=lead&&u<=straight-lead)return start+ramp+(u-lead)/trim;
        bool braking=u>.5*straight;
        if(braking)u=straight-u;
        double t=ramp*(u/lead);
        for(int i=0;i<4;i++){
            double v=v0+acceleration*t;
            t-=(accelerating(t)-u)*.57*(1.+v)/v;
        }
        return start+(braking?halfPeriod-arc-t:t);
    }
    struct Step{double x,z,heading,speed,d;};
    Step travel(double seconds)const{
        auto lap=std::floor(seconds/halfPeriod);
        bool returning=bool(int64_t(lap)&1);
        double turn=returning?plan::tau*.5:0.;
        double sign=returning?-1.:1.;
        double t=seconds-lap*halfPeriod;
        double walked=distance*lap;
        if(t>halfPeriod-arc){
            double s=(t-halfPeriod+arc)*v0;
            double a=s/radius;
            return {sign*(half+radius*std::sin(a)),sign*radius*std::cos(a),turn+a,v0,walked+2.*half+s};
        }
        bool finish=t>.5*(halfPeriod-arc);
        if(finish)t=halfPeriod-arc-t;
        double speed=v1;
        double along=.5*(v0+v1)*ramp+(t-ramp)*v1;
        if(t<ramp){
            speed=v0+acceleration*t;
            along=.5*(v0+speed)*t;
        }
        if(finish)along=2.*half-along;
        return {sign*(along-half),sign*radius,turn,speed,walked+along};
    }
};
// Each passing event and each bend has a time on the same circular
// schedule. A companion moves abreast in free space, falling behind
// before meeting another group. A sorted array bounds the work even
// on the longest streets. No neighbour query depends on the camera.
struct Companions {
    const Concourse& path;
    double origin[81]{};
    int groups;
    // Broad avenues have room for a third file. Only a second
    // approaching pair then needs both companions to draw in.
    double pairs[81]{};
    int pairCount=-1;
    double shear=0,phase=0;
    static constexpr double lag=1.169;
    double following()const{return pairCount<0?lag:1.470;}
    // The local path and its opposite meet after half the sum of
    // their clock offsets. Look on both sides of zero in the cyclic
    // list, skipping the walker themself at either turning point.
    double passing(double t,int index)const{
        if(groups<2)return 0.;
        double period=2.*path.halfPeriod;
        double aim=origin[index]-2.*t-path.arc;
        aim-=std::floor(aim/period)*period;
        int ahead=int(std::lower_bound(origin,origin+groups,aim)-origin);
        if(ahead==groups)ahead=0;
        int before=ahead?ahead-1:groups-1;
        if(ahead==index)ahead=ahead+1==groups?0:ahead+1;
        if(before==index)before=before?before-1:groups-1;
        double right=origin[ahead]-aim,left=aim-origin[before];
        if(right<0.)right+=period;
        if(left<0.)left+=period;
        return ease01((1.83-.5*std::min(left,right))/.97);
    }
    struct Space{double width,rate;};
    Space clearance(double t,int index)const{
        double period=2.*path.halfPeriod;
        // Two opposing walkers meet when their local times sum to
        // minus the bend period modulo a complete lap.
        // Centre the clearance interval between the leader crossing and
        // the trailing companion crossing. Their times differ by lag.
        double aim=origin[index]-2.*t-path.arc+following();
        aim-=std::floor(aim/period)*period;
        auto list=pairCount>0?pairs:origin;
        int n=pairCount>0?pairCount:groups;
        auto at=std::lower_bound(list,list+n,aim);
        double left=(at==list?list[n-1]-period:at[-1])-aim;
        double right=(at==list+n?list[0]+period:*at)-aim;
        double q=t+.5*path.arc;
        q-=std::floor(q/path.halfPeriod+.5)*path.halfPeriod;
        // Blend the previous and upcoming meetings. Switching from one
        // nearest event to another would reverse lateral velocity during
        // crowded passages and snap the walker's shoulders sideways.
        auto window=[](double d,double reserve){
            double u=std::clamp((std::abs(d)-reserve)/2.18,0.,1.);
            return Space{u*u*(3.-2.*u),std::copysign(6.*u*(1.-u)/2.18,d)};
        };
        auto both=[](Space a,Space b){
            return Space{a.width*b.width,a.width*b.rate+b.width*a.rate};
        };
        if(pairCount>0&&n==1)return window(q,.5*path.arc+path.ramp+following()+.32);
        return both(window(q,.5*path.arc+path.ramp+following()+.32),
                    both(window(.5*left,1.01),window(.5*right,1.01)));
    }
    struct Track {
        const Companions& lane;
        int index;
        bool companion;
        double phase;
        double gain()const{
            return lane.pairCount<0?.777:std::max(.204,lane.path.v1*lane.following()-(.979+.136*phase));
        }
        double cycles()const{
            return lane.pairCount<0?.494:gain()/(.57*(1.+lane.path.v1));
        }
        Concourse::Step track(double t)const{
            auto u=lane.path.travel(t);
            if(!companion)return u;
            auto room=lane.clearance(t+lane.following(),index);
            if(room.width==0.)return u;
            double sign=u.z>0?1.:-1.;
            double width=lane.pairCount<0?.75:.613;
            double advance=gain()*room.width;
            u.x+=sign*advance;
            u.z-=sign*width*room.width;
            u.d+=advance;
            double along=u.speed+gain()*room.rate,across=width*room.rate;
            u.heading+=std::atan2(across,along);
            u.speed=std::sqrt(along*along+across*across);
            return u;
        }
        Concourse::Step position(double t)const{
            auto u=track(t);
            if(lane.shear==0.)return u;
            // A common smooth displacement of the footway preserves
            // separation at a meeting. Its derivative turns the torso
            // and its value is also evaluated at each sole's plant time.
            double a=lane.phase+.183*u.x,b=.427*u.x-lane.phase*.71;
            double dz=lane.shear*(.71*std::sin(a)+.29*std::sin(b));
            double rise=lane.shear*(.12993*std::cos(a)+.12383*std::cos(b));
            double c=std::cos(u.heading),s=std::sin(u.heading)-rise*c;
            u.z+=dz;
            u.heading=std::atan2(s,c);
            u.speed*=std::hypot(s,c);
            return u;
        }
        double gait(double t)const{
            return phase+lane.path.gait(t)+(companion?cycles()*lane.clearance(t+lane.following(),index).width:0.);
        }
        double timeAt(double cycle)const{
            double t=lane.path.when(cycle-phase);
            if(!companion)return t;
            for(int j=0;j<(lane.pairCount<0?4:8);j++){
                auto r=lane.clearance(t+lane.following(),index);
                auto& p=lane.path;
                // The expanded portion lies entirely on a straight run.
                if(r.width==0.&&j==0)break;
                double slope=cycles();
                t-=(p.gait(t)+slope*r.width-(cycle-phase))/(p.trim+slope*r.rate);
            }
            return t;
        }
        void plant(Gesture& g,double cycle,const Concourse::Step& p,unsigned id)const{
            const auto& path=lane.path;
            if(lane.shear==0.&&!companion&&std::abs(p.x)<path.half-1.6-.5*(path.v0+path.v1)*path.ramp)return;
            double s=std::sin(p.heading),c=std::cos(p.heading);
            double scale=(1.552+.370*((seed(id,81)%201)/200.))/1.810;
            for(int k=0;k<2;k++){
                double local=count(cycle+.5*k);
                double event=cycle+.268-local;
                auto place=[&](double phase){
                    auto a=position(timeAt(phase));
                    double stride=(2*k-1)*.092*scale;
                    double dx=a.x-p.x-stride*std::sin(a.heading);
                    double dz=a.z-p.z-stride*std::cos(a.heading);
                    double angle=a.heading-p.heading;
                    angle-=std::floor(angle/tau+.5)*tau;
                    return Pt{-s*dx-c*dz,angle,c*dx-s*dz};
                };
                auto sole=place(event);
                if(local>.6){
                    auto next=place(event+1.);
                    next.y-=std::floor((next.y-sole.y)/tau+.5)*tau;
                    sole=blend(sole,next,ease01((local-.6)/.4));
                }
                g.contact[k]={float(sole.x),float(sole.z),float(sole.y)};
            }
            g.planted=true;
        }
    };
};
template<class Emit> inline void walkway(const CityFabric& town,unsigned lane,Emit run){
    auto& line=town.streets[lane];auto& deck=town.decks[line.deck];
    double extent=(line.b-line.a).length(),half=extent*.5;
    // Keep these intersections identical to Construction::thoroughfare.
    // The customer and counter must share a location down to the tile.
    double start=-half+std::min(extent*.28,4.5),end=-start;
    if(end-start<5.4)return;
    auto e=(line.b-line.a)*(1./extent),center=(line.a+line.b)*.5;
    std::array<std::pair<double,double>,32> gaps;
    size_t count=0;
    for(unsigned j=deck.firstStreet;j<deck.lastStreet;j++){
        if(j==lane)continue;
        auto& next=town.streets[j];
        auto axis=next.b-next.a;
        double length=axis.length();
        axis=axis*(1./length);
        double sine=e.dot(axis.right());
        if(std::abs(sine)<1.e-7)continue;
        double offset=(next.a-center).dot(axis.right())/sine;
        double t=(center+e*offset-next.a).dot(axis);
        if(t< -line.width||t>length+line.width)continue;
        double gap=.25+(.5*next.width+.5*line.width*std::abs(axis.dot(e)))/std::abs(sine);
        if(count==gaps.size())return;
        gaps[count++]={offset-gap,offset+gap};
    }
    std::sort(gaps.begin(),gaps.begin()+count);
    for(unsigned j=0;j<count;++j){
        auto [a,b]=gaps[j];
        if(std::min(end,a)-start>=5.4)run(start,std::min(end,a),j);
        start=std::max(start,b);if(start>=end)return;
    }
    if(end-start>=5.4)run(start,end,unsigned(count));
}
// Static counter and market coordinates come from the same civic
// functions used by on-demand occupancy. A record is an instruction to
// place one group. Clock, eye, gait, dialogue and
// the moving walkways remain freshly evaluated for every shutter.
struct Berths {
    using U=uint32_t;
    static constexpr U staff=0x80000000u,kindMask=0x007fffffu;
    std::array<double,256> height{};
    U heights=0;
    struct Event {
        Pt at;
        double yaw;
        U key,code;
    };
    struct Passage {double width,depth;};
    struct Begin {U event,motion;};
    std::vector<Event> events;
    std::vector<Passage> paths;
    std::vector<Begin> table;
    std::vector<uint16_t> people;
    std::unique_ptr<std::atomic<uint16_t>[]> road;
    U roads=0;
    const int body;
    static U mode(){
        static const U bits=[]{
            const char* p=std::getenv("PERI_BERTHS");
            return p?U(std::atoi(p)&31):0u;
        }();
        return bits;
    }
    static bool market(U code){return !(code&staff)&&((code&kindMask)==1||(code&kindMask)==2);}
    size_t bytes()const{
        return sizeof(*this)+events.capacity()*sizeof(Event)+paths.capacity()*sizeof(Passage)+
            table.capacity()*sizeof(Begin)+people.capacity()*sizeof(uint16_t)+roads*sizeof(std::atomic<uint16_t>);
    }
    explicit Berths(int world):body(world){}
    template<class City> bool train(const City& city)
#ifdef PART_STREET
    {
        size_t n=city.lots.size();
        if(n>2000000||!n)return false;
        // A previous live roster gives only a capacity hint. It can
        // never supply a pose, change the number drawn, or suppress work.
        if(mode()&8){
            for(const auto& q:city.lots)if(q.family==9&&q.seed<n)
                roads=std::max(roads,U(q.seed+1));
            road=std::make_unique<std::atomic<uint16_t>[]>(roads);
            for(U k=0;k<roads;++k)road[k].store(0,std::memory_order_relaxed);
        }
        table.resize(n+1);people.resize(n);
        bool valid=true;
        size_t event=0,motion=0;
        for(int pass=0;pass<2;++pass){
            if(pass){
                if(event*sizeof(Event)+motion*sizeof(Passage)+bytes()>(64u<<20))return false;
                events.resize(event);paths.resize(motion);
                event=motion=0;
            }
            for(size_t i=0;i<n;++i){
                auto& q=city.lots[i];
                if(pass){
                    if(table[i].event!=event||table[i].motion!=motion)return false;
                }else table[i]={U(event),U(motion)};
                if(q.family>=8&&q.family!=13&&(q.family!=12||body))continue;
                U actors=0;
                auto add=[&](Pt at,double yaw,U key,double width,double depth,U code,double seat){
                    if(code&~(kindMask|staff)){valid=false;return;}
                    auto k=code&kindMask;
                    if(market(code)){
                        if(pass){
                            if(motion>=paths.size()){valid=false;return;}
                            paths[motion]={width,depth};
                        }
                        ++motion;
                    }
                    if(pass){
                        if(event>=events.size()){valid=false;return;}
                        U slot=0;
                        while(slot<heights&&std::memcmp(&height[slot],&seat,sizeof seat))++slot;
                        if(slot==heights){
                            if(heights==height.size()){valid=false;return;}
                            height[heights++]=seat;
                        }
                        events[event]={at,yaw,key,code|(slot<<23)};
                    }else if(!(code&staff)&&k==2&&width>4.5&&depth>=1.15){
                        double r=std::clamp(.5*depth-.437,.173,.46);
                        double roll=(architecture::choice(key,8)>>8)*(1./16777216.);
                        actors+=r<.309?1:std::clamp(int(1.+width/13.+roll),1,11);
                    }else if(!(code&staff)&&k==1&&width>1.92&&depth>1.){
                        actors+=depth>1.935&&width>2.65&&architecture::choice(key,7)%3?3:2;
                    }else ++actors;
                    ++event;
                };
                if(q.family<8){
#if __has_include("habitat-terraces.hpp")
                    yard::planting::terraceLife(q,add);
#endif
                    if(!body)tenancy::attendants(q,[&](Pt p,double yaw,U key,U use,double seat){
                        if(use>kindMask)valid=false;
                        add(p,yaw,key,0.,0.,use|staff,seat);
                    });
                }else if(q.family==12){
                    yard::Kit empty;
                    civil::Construction(empty,q).quayVisitors(add);
                }else tenancy::publicLife(q,add);
                if(!valid||actors>65535||event>=U(1)<<30)return false;
                if(!pass)people[i]=uint16_t(actors);
            }
            if(!pass)table[n]={U(event),U(motion)};
            else if(event!=events.size()||motion!=paths.size())return false;
        }
        return true;
    }
#else
    ;
#endif
    template<class Visit,class Employee> void play(U id,Visit visit,Employee employee)const{
        auto span=table[id];auto end=table[id+1].event;
        for(U j=span.event;j<end;++j){
            auto& e=events[j];
            double seat=height[(e.code>>23)&255];
            if(e.code&staff)employee(e.at,e.yaw,e.key,e.code&kindMask,seat);
            else{
                auto p=market(e.code)?paths[span.motion++]:Passage{};
                visit(e.at,e.yaw,e.key,p.width,p.depth,e.code&kindMask,seat);
            }
        }
    }
};
template<class City> inline bool prepareBerths(const City& city,int body){
    if(!(Berths::mode()&1)||city.residences.empty())return false;
    auto registry=std::make_shared<Berths>(body);
    if(!registry->train(city))return false;
    city.berthBytes=registry->bytes();
    city.berths=std::move(registry);
    return true;
}

// Occurrences belong to a physical address, rather than a camera radius.
// A material, reflected or shadow query may be the first to ask for a
// parcel. The first read publishes one immutable roster for this shutter.
template<class Library>
struct Neighbourhood final:Board::District {
    using Group=Board::Group;
    const Board& traffic;
    const Library& source;
    int body;
    Pt eye;
    double zoom,seconds;
    struct Address {
        uint64_t seed;
        int family;
        bool operator==(const Address& other)const noexcept{return seed==other.seed&&family==other.family;}
        size_t hash()const{return size_t((seed^(seed>>33))*0xa0761d6478bd642full+unsigned(family));}
    };
    struct Hash {size_t operator()(Address a)const{return a.hash();}};
    struct Slot {std::once_flag ready;Group actors;};
    struct Shelf {std::mutex guard;std::unordered_map<Address,Slot,Hash> entries;};
    mutable std::array<Shelf,64> cache;
    // Only the static address is shared. Every shutter owns its own
    // actors, pose data and publication flags. Page faults and untouched
    // districts do not require a complete city-sized working directory.
    static constexpr unsigned block=32;
    struct Row {
        std::atomic<Slot*> data{nullptr};
        ~Row(){delete[] data.load(std::memory_order_relaxed);}
    };
    std::unique_ptr<Row[]> rows;
    Slot* destination(unsigned id)const{
        if(id==~0u||!rows)return nullptr;
        auto& current=rows[id/block].data;
        auto p=current.load(std::memory_order_acquire);
        if(!p){
            auto fresh=std::make_unique<Slot[]>(block);
            if(current.compare_exchange_strong(p,fresh.get(),std::memory_order_acq_rel))p=fresh.release();
        }
        return p+id%block;
    }

    Neighbourhood(const Board& board,const Library& city,int world,Pt view,double focal,double t):
        traffic(board),source(city),body(world),eye(view),zoom(focal),seconds(t){
        if((source.residenceMode()&1)&&!source.residences.empty())
            rows=std::make_unique<Row[]>((source.lots.size()+block-1)/block);
    }
    // Before resolving a public survey, bound the places at which
    // its distant inhabitants can be drawn. This only handles upright
    // authored citizens. All boarded, street and real traffic stays
    // on the ordinary path. Only vertical separation certifies the
    // distant representation, independently of the observer direction.
    bool limit(unsigned id,const Parcel& q,Pt& low,Pt& high)const override{
        if(!(q.family<8||q.family==13)||id>=source.lots.size()||
           &q!=&source.lots[id]||!(zoom>0.&&zoom<1.e9)||
           !(std::abs(seconds)<1.e9)||source.residence(q)!=id)return false;
        auto ticket=source.berths.get();
        if(!ticket||ticket->body!=body||!ticket->people[id]||ticket->people[id]>48)return false;
        auto first=ticket->table[id],last=ticket->table[id+1];
        low={1.e12,1.e12,1.e12};high={-1.e12,-1.e12,-1.e12};
        for(auto j=first.event;j<last.event;j++){
            auto& e=ticket->events[j];
            if(!(std::abs(e.at.y-eye.y)*920.>zoom*610.))return false;
            auto p=e.at-q.p;
            if(!(std::abs(p.x)<65536.&&std::abs(p.y)<65536.&&std::abs(p.z)<65536.))return false;
            double size=.55;
            if(Berths::market(e.code)){
                auto d=ticket->paths[first.motion++];
                if((e.code&Berths::kindMask)==1){
                    // Local conversation offsets are at most .67 in x,
                    // .48 in z, and rotate in the horizontal plane.
                    if(d.width>1.92&&d.depth>1.)size+=.85;
                }else if(d.width>4.5&&d.depth>=1.15){
                    // The single-file track's half-length is width/2
                    // less .568 and its turn radius. On each end cap x
                    // can grow by that radius, and |z| remains <= .46.
                    if(!(d.width<65536.&&d.depth<65536.))return false;
                    size+=.5*d.width+.25;
                }
            }
            double seat=ticket->height[(e.code>>23)&255];
            if(!(seat>=0.&&seat<=1.4))return false;
            low.x=std::min(low.x,p.x-size);high.x=std::max(high.x,p.x+size);
            low.z=std::min(low.z,p.z-size);high.z=std::max(high.z,p.z+size);
            low.y=std::min(low.y,p.y-.04);high.y=std::max(high.y,p.y+2.5);
        }
        return first.event<last.event;
    }
    const Group* find(const Parcel& lot)const override{
        if(lot.family>=8&&lot.family!=9&&lot.family!=13&&(lot.family!=12||body)){
            if(lot.family!=10&&lot.family!=14&&lot.family!=15)return nullptr;
            return traffic.platform(lot.seed);
        }
        auto id=source.residence(lot);
        if(auto ticket=source.berths.get()){
            if((Berths::mode()&4)&&ticket->body==body&&lot.family!=9&&id!=~0u&&ticket->people[id]==0){
                auto& full=source.lots[id];
                if(&lot==&full||((source.residenceMode()&2)&&lot.detail<4&&
                   lot.p.x==full.p.x&&lot.p.z==full.p.z)||
                   !std::memcmp(&lot,&full,offsetof(Parcel,world)+sizeof(int)))return nullptr;
            }
        }
        Slot* slot=destination(id);
        if(!slot){
            Address address{lot.seed,lot.family};
            auto& store=cache[address.hash()%cache.size()];
            std::lock_guard<std::mutex> hold(store.guard);
            slot=&store.entries[address];
        }
        std::call_once(slot->ready,[&]{
            std::atomic<uint16_t>* hint=nullptr;
            size_t vehicles=0;
            if(lot.family==9){
                auto at=traffic.visible.find(Board::roadMask|lot.seed);
                if(at!=traffic.visible.end())vehicles=at->second.size();
                if(auto list=source.berths.get();list&&list->body==body&&lot.seed<list->roads){
                    hint=&list->road[lot.seed];
                    if(auto size=hint->load(std::memory_order_relaxed))slot->actors.reserve(vehicles+size);
                }
                if(at!=traffic.visible.end())slot->actors=at->second;
            }
            // Shadow construction can pass a reduced-detail copy of a
            // parcel. Always recover its authored survey for occupancy.
            const Parcel* q=&lot;
            if(lot.detail<4&&(source.residenceMode()&2)&&id!=~0u&&
               lot.p.x==source.lots[id].p.x&&lot.p.z==source.lots[id].p.z){
                q=&source.lots[id];
            }else if(lot.detail<4){
                source.swept({1,0,0},{0,0,1},lot.p.x,lot.p.z,.05,.05,[&](unsigned index){
                    auto& original=source.lots[index];
                    if(original.family==lot.family&&original.seed==lot.seed)q=&original;
                });
            }
            // The address is only a hint. A differing caller may own
            // another fixture with that address, so compare its survey.
            auto ticket=source.berths.get();
            if(ticket&&ticket->body==body&&lot.family!=9&&id!=~0u&&
               (q==&source.lots[id]||!std::memcmp(q,&source.lots[id],offsetof(Parcel,world)+sizeof(int)))){
                if(Berths::mode()&2)slot->actors.reserve(ticket->people[id]);
                populate(*q,slot->actors,ticket,id);
            }else populate(*q,slot->actors);
            if(hint&&slot->actors.size()-vehicles<=65535)
                hint->store(uint16_t(slot->actors.size()-vehicles),std::memory_order_relaxed);
        });
        return slot->actors.empty()?nullptr:&slot->actors;
    }
    void populate(const Parcel& q,Group& group,const Berths* ticket=nullptr,unsigned lotId=0)const{
        auto meet=[&](Pt p,double yaw,unsigned key,Action action,double speed,double phase,double seat,bool indoor=false)->Unit&{
            double range=(p-eye).size()*920./zoom;
            auto& out=group.emplace_back(Unit{p,yaw,0.,.61,key,Kind::Person,float(speed),float(phase),1.f,0,
                                              seconds,range,nullptr,action,float(seat)});
            if(range<128.)out.pose=std::make_shared<Unit::Pose>();
            out.indoor=indoor;
            return out;
        };
        auto dialogue=[&](Unit& citizen,double beat,double gaze){
            auto& g=citizen.gesture;
            g.looking=float(gaze);
            g.speaking=float(.0001+.9998*ease01(.5+.838*beat));
        };
        auto publicLife=[&](Pt at,double yaw,unsigned key,double width,double depth,unsigned kind,double seat){
            auto base=Axes{at}.yaw(yaw);
            auto choice=[&](unsigned n){return architecture::choice(key,n);};
            auto roll=[&](unsigned n){return (choice(n)>>8)*(1./16777216.);};
            bool indoor=q.family<8;
            double rhythm=seconds*(.953+.349*roll(4))+roll(5)*tau;
            if(kind==2&&width>4.5&&depth>=1.15){
                // Walk the length of the sheltered arcade, linger at
                // the outlook and walk back. The dwell eases to rest at
                // the centre of the turn, where the view opens out.
                double r=std::clamp(.5*depth-.437,.173,.46);
                Concourse path(.5*width-r-.568,r,.917+.28*roll(6));
                double dwell=1.69+3.83*roll(7),ramp=.787;
                double leg=path.halfPeriod+dwell+ramp,period=2.*leg;
                int countHere=r<.309?1:std::clamp(int(1.+width/13.+roll(8)),1,11);
                Companions stream{path,{},countHere};
                for(int j=0;j<countHere;j++){
                    double t=seconds+period*(roll(9)+double(j)/countHere);
                    double step=std::floor(t/leg),u=t-step*leg;
                    double clock=step*path.halfPeriod-.5*path.arc;
                    double x=std::max(.0,u-dwell);
                    double w=std::clamp(std::min(x,leg-u)/ramp,0.,1.);
                    double advance=x<ramp?.5*x*x/ramp:leg-u<ramp?
                        path.halfPeriod-.5*(leg-u)*(leg-u)/ramp:x-.5*ramp;
                    clock+=advance;
                    unsigned who=choice(110+j);
                    Companions::Track walk{stream,j,false,roll(130+j)};
                    auto here=walk.position(clock);
                    auto cycle=walk.gait(clock);
                    auto& a=meet(base.at({here.x,0.,here.z}),yaw+here.heading,who,Action::Travel,
                                 here.speed*w,count(cycle),0.,indoor);
                    if(a.perceived<135.&&w>.0){
                        walk.plant(a.gesture,cycle,here,who);
                        for(int k=0;k<2;k++){
                            auto& contact=a.gesture.contact[k];
                            contact.z*=float(w);contact.yaw*=float(w);
                            contact.x=float(contact.x*w+(1.-w)*(.103*(2*k-1)));
                        }
                    }
                    a.gesture.looking=float(.63*(1.-w)*std::sin(rhythm+j));
                }
                return;
            }
            if(kind==1&&width>1.92&&depth>1.)
            {
                // A pair facing across a conversation, with a third
                // neighbour at the open edge of deeper shopfronts.
                bool three=depth>1.935&&width>2.65&&choice(7)%3;
                double x=std::min(.67,.46*width-.39);
                double l=std::min(.27,.5*depth-.443)*(2.*roll(8)-1.);
                Pt places[3]={{-x,0.,three?-.307:l},{x,0.,three?-.307:-l},{.031,0.,.48}};
                for(int j=0;j<(three?3:2);j++){
                    Pt p=places[j];
                    Pt aim=three?Pt{0.,0.,-.032}:places[1-j];
                    double angle=std::atan2(p.z-aim.z,aim.x-p.x);
                    unsigned who=choice(190+j);
                    auto& person=meet(base.at(p),yaw+angle,who,Action::Talk,0.,roll(30+j),0.,indoor);
                    double beat=std::sin(rhythm+(three?tau/3.:.5*tau)*j);
                    dialogue(person,beat,.401*std::sin(.431*rhythm+j));
                }
                return;
            }
            Action act=seat>0.?Action::Sit:choice(4)%3?Action::Talk:Action::Wait;
            auto& person=meet(at,yaw-.25*tau,key,act,0.,roll(201),seat,indoor);
            dialogue(person,std::sin(rhythm),.46*std::sin(rhythm*.433));
        };
        auto staff=[&](Pt p,double yaw,unsigned key,unsigned use,double seat){
            Action action=seat>0?Action::Sit:use==tenancy::repair?Action::Repair:
                use==tenancy::dispatch||use==tenancy::medicine?Action::Inspect:Action::Talk;
            auto& actor=meet(p,yaw-tau*.25,key,action,0.,0.,seat,true);
            double beat=.786*seconds+(key%4357)*.352;
            dialogue(actor,std::sin(beat),.51*std::sin(.631*beat));
        };
        if(ticket){
            ticket->play(lotId,publicLife,staff);
            return;
        }
        if(q.family<8){
#if __has_include("habitat-terraces.hpp")
            yard::planting::terraceLife(q,publicLife);
#endif
#if __has_include("habitat-shoprooms.hpp")
            if(!body)tenancy::attendants(q,staff);
#endif
            return;
        }
        if(q.family==12&&!body){
            yard::Kit empty;
            civil::Construction(empty,q).quayVisitors(publicLife);
            return;
        }
        if(q.family==13){
#if __has_include("habitat-marketfloors.hpp")
            tenancy::publicLife(q,publicLife);
#endif
            return;
        }
        if(q.family==9)travellers(q,meet,dialogue);
    }
    template<bool distant=false,class Meet,class Speak>
    void travellers(const Parcel& q,Meet meet,Speak dialogue)const{
        const auto& town=fabric(body);
        unsigned index=unsigned(q.seed);
        if(index>=town.streets.size())return;
        auto& r=town.streets[index];auto& d=town.decks[r.deck];
        unsigned n=index-d.firstStreet;
        bool quay=n<8;
        double half=.5*q.depth;
        double curb=quay?3.11:r.main?4.7:1.75;
        double top=.1+(quay?.032:r.main?.018:.009),width=half-curb;
        auto demand=tenancy::Demand::publicRealm(town,r.deck,body,n,q.width,r.main?.924:quay?.703:.332);
        auto frame=Axes{q.p}.yaw(q.yaw);
        bool avenue=r.main&&width>2.42;
        double rho=avenue?.625:.313;
        double center=curb+(avenue?1.361:.908);
        double pace=(body?22.:18.)/(.528+.571*demand.exchange+.547*demand.residents+
                                    .371*demand.activity()+.247*demand.fill);
        walkway(town,index,[&](double a,double b,unsigned sequence){
            double end=.5*(b-a)-rho-.573;
            for(int side:{-1,1}){
                uint64_t link=demand.address^((2ull*sequence+(side>0?7:8))*0x5d84ec722653919bull);
                plan::Draw sampler{link};
                double v=sampler.pick(1.082,1.492)*(body?.841:1.);
                Concourse path(end,rho,v);
                double pitch=pace*(avenue?1.085:1.);
                int number=std::clamp(int(2.*path.distance/pitch+sampler.u()),1,81);
                double day=seconds+sampler.u()*2.*path.halfPeriod;
                Companions lane{path,{},number};
                lane.shear=avenue?.106:.024;
                lane.phase=sampler.u()*tau;
                lane.pairCount=0;
                auto paired=[&](int j){return avenue&&end>5.9&&architecture::choice(link,j+4927)%17u<10u;};
                for(int j=0;j<number;j++){
                    double slot=j+.5+sampler.pick(-.263,.263);
                    lane.origin[j]=2.*path.halfPeriod*slot/number;
                    if(paired(j))lane.pairs[lane.pairCount++]=lane.origin[j];
                }
                for(int j=0;j<number;j++){
                    unsigned id=architecture::choice(link,j+13427);
                    bool couple=paired(j);
                    // The speed fluctuation is a reparametrisation of
                    // the route. An anchored shoe stays in world space.
                    double beat=seconds*(.319+.037*(id%5))+(id%731)*.103;
                    double t=day+lane.origin[j]+.316*std::sin(beat);
                    double rate=1.+.316*(.319+.037*(id%5))*std::cos(beat);
                    for(int member=0;member<=int(couple);++member){
                        unsigned key=member?architecture::choice(link,j+37337):id;
                        double time=t-member*lane.following();
                        Companions::Track route{lane,j,bool(member),double(key%4096)/4096.};
                        auto u=route.position(time);
                        auto p=frame.at({.5*(a+b)+u.x,top-.004,center*side+u.z});
                        Action action=couple?Action::Talk:key%11?Action::Travel:Action::Carry;
                        if constexpr(distant)meet(p,q.yaw+u.heading,key,action,0.,0.,0.);
                        else{
                            double cycle=route.gait(time);
                            auto& actor=meet(p,q.yaw+u.heading,key,action,u.speed*rate,count(cycle),0.);
                            if(actor.perceived>135.)continue;
                            // Settle the elbows before passing, then let
                            // the natural arm swing recover behind them.
                            double passing=lane.passing(time,j);
                            if(member)passing+=(1.-passing)*lane.passing(t,j);
                            actor.gesture.narrow=.941*passing;
                            actor.gesture.lean.x=-.022*passing;
                            if(!avenue){
                                actor.gesture.lean.x=-.028*passing;
                                actor.gesture.pivot=-.17*passing;
                            }
                            if(couple){
                                auto room=lane.clearance(t,j);
                                actor.gesture.narrow=std::max(actor.gesture.narrow,.53*room.width);
                                double answer=std::sin(t*(1.17+.007*(id%31)));
                                dialogue(actor,member?-answer:answer,(member?-1.:1.)*room.width);
                            }
                            route.plant(actor.gesture,cycle,u,key);
                        }
                    }
                }
#if __has_include("habitat-frontage.hpp")
                tenancy::customers(q,.5*(a+b),b-a,width,top,side,curb,r.main,demand,
                    [&](Pt p,double yaw,unsigned key,unsigned use,double seat){
                    Action action=seat>0?Action::Sit:use==tenancy::repair?Action::Inspect:
                        use==tenancy::dispatch?Action::Wait:key%3?Action::Talk:Action::Inspect;
                    meet(p,yaw-tau*.25,key,action,0.,0.,seat);
                });
#endif
            }
        });
    }
    bool direct(unsigned id,const Parcel& q)const override{
        if(!(Berths::mode()&16)||q.family!=9||!source.berths||
           source.berths->body!=body||id>=source.lots.size()||
           &q!=&source.lots[id]||source.residence(q)!=id||
           q.seed>=source.berths->roads||!(source.residenceMode()&2)||
           !std::isfinite(q.yaw)||!(std::abs(q.p.y)<1.e8)||
           !(std::abs(eye.y)<1.e12&&zoom>0.&&zoom<1.e9))return false;
        // Walkers stand on a horizontal road, its kiosk floor or a
        // bench at most .132 m above the surveyed datum. Even allowing
        // an extra metre leaves every range above the distant threshold.
        if(!(std::abs(q.p.y-eye.y)*920.>zoom*610.+920.))return false;
        auto found=traffic.visible.find(Board::roadMask|q.seed);
        return found==traffic.visible.end()||found->second.empty();
    }
    bool pavement(const Parcel& q,Pt& strip)const override{
        // Demand controls occupancy, not the physical limits of a path.
        // Each run lies inside the base street. Include both end turns,
        // the faster companion's advance, and the person's half-width.
        const auto& town=fabric(body);
        if(q.seed>=town.streets.size()||!(std::abs(seconds)<1.e9&&q.depth>=0&&q.depth<=65536.&&
           std::abs(q.p.x)<1.e8&&std::abs(q.p.z)<1.e8&&std::abs(q.yaw)<32.))return false;
        const auto& r=town.streets[q.seed];
        double extent=(r.b-r.a).length();
        if(!(extent>=0&&extent<=65536.))return false;
        bool quay=q.seed-town.decks[r.deck].firstStreet<8;
        double curb=quay?3.11:r.main?4.7:1.75;
        double width=.5*q.depth-curb;
        double centre=curb+(r.main&&width>2.42?1.361:.908);
        // Kiosks can occur only on a main street, at least .78 m
        // deep beyond the 2.99 m public way. Their stance never extends
        // beyond the surveyed road by more than a person's half-width.
        bool retail=q.detail>=2&&r.main&&width>=3.76;
        strip={.5*extent+3.1,centre,retail?.5*q.depth:0.};
        return true;
    }
    void pedestrians(Kit& out,const Parcel& q)const override{
        auto n=source.berths->road[q.seed].load(std::memory_order_relaxed);
        if(n)out.parts.reserve(out.parts.size()+n);
        auto first=out.parts.size();
        // A distant unposed pedestrian emits exactly one fitted oval.
        // Match the rounded rig axes and seat input before forming the
        // coefficients. The motion path and the heading remain current.
        auto meet=[&](Pt p,double yaw,unsigned key,Action activity,double,double,double seat){
            auto frame=Axes{p-q.p}.yaw(yaw).roll(0.);
            auto point=[](Pt p){return civic::Point{float(p.x),float(p.y),float(p.z)};};
            civic::Actor subject;
            subject.id=key;subject.action=activity;subject.variant=civic::traffic::variant(key);
            auto axis=Axes::from({},metres(point(frame.x)),metres(point(frame.y)));
            Clothes::silhouette(out,axis,subject,float(seat),q.style==0);
            auto& shape=out.parts.back();
            shape.mid=shape.mid+frame.base;
            shape.origin=shape.origin<=-33000.f?5300000.f+(-33000.f-shape.origin):5300016.f;
        };
        travellers<true>(q,meet,[](Unit&,double,double){});
        auto count=out.parts.size()-first;
        if(!n&&count<=65535)source.berths->road[q.seed].store(uint16_t(count),std::memory_order_relaxed);
    }
};
template<class Library>
inline void promenade(Board& board,const Library& library,int body,Pt eye,double zoom,double seconds){
    if(tenancy::boulevard()&4)
        board.local=std::make_shared<Neighbourhood<Library>>(board,library,body,eye,zoom,seconds);
}
}
