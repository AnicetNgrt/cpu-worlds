#pragma once
#include "city-terraces.hpp"
#include "habitat-pages.hpp"
#include "city-transfer.hpp"

namespace peri::metropolis::conurbation {
// Secondary spill uses a broad 262 m return. Integrate the static
// window areas once per page directory, then apply the local time at
// each sample. Direct and unresolved primary rays still visit the actual
// geometry and the conserved footprint hierarchy respectively.
struct Book : paging::Library {
    Point origin;
    double step;
    int nx,nz;
    struct Return {float home,job,shop,lamp;};
    std::vector<Return> neighborhood;
    explicit Book(const Town& t):paging::Library(parcels(t)){
        auto& root=t.power.nodes.front().sheet;
        constexpr double blur=262.;
        step=std::max(108.,std::max(root.x,root.z)/64.);
        origin={root.p.x-root.x-blur,root.p.z-root.z-blur};
        nx=1+int(std::ceil((2.*root.x+2.*blur)/step));
        nz=1+int(std::ceil((2.*root.z+2.*blur)/step));
        neighborhood.reserve(nx*nz);
        for(int j=0;j<nz;j++)for(int i=0;i<nx;i++){
            auto p=t.power.sample({origin.x+i*step,origin.z+j*step},blur,blur);
            float projected=float(p.aperture(.72));
            neighborhood.push_back({projected*p.home,projected*p.job,projected*p.shop,p.lamp*.8208f});
        }
    }
    Pt spill(double x,double z,const Watch& w)const{
        x=(x-origin.x)/step;z=(z-origin.z)/step;
        if(!(x>=0.&&z>=0.&&x<nx-1&&z<nz-1))return {};
        int i=int(x),j=int(z);x-=i;z-=j;
        const auto* p=&neighborhood[i+nx*j];
        auto mix=[&](float Return::*field){
            return (1.-z)*((1.-x)*(p[0].*field)+x*(p[1].*field))+
                        z*((1.-x)*(p[nx].*field)+x*(p[nx+1].*field));
        };
        return Power::spectrum(w,mix(&Return::home),mix(&Return::job),
                               mix(&Return::shop),mix(&Return::lamp));
    }
};
// The planet catalog owns each stable Town pointer for the lifetime of
// the worker. Hold two working views as before. On a tour, old charts
// retain their solved terraces, lot boundaries and lighting return grid
// only while they fit in the *shared* reserve. Live lens references are
// discoverable even after the working set rotates.
struct ChartRegister {
    using Handle=std::shared_ptr<const Book>;
    struct Job {
        std::once_flag ready;
        Handle result;
    };
    struct Ticket {
        std::weak_ptr<const Book> live;
        std::shared_ptr<Job> build;
    };
    struct Visit {
        const Town* site;
        Handle chart;
        size_t charge;
    };
    std::mutex guard;
    std::unordered_map<const Town*,Ticket> tickets;
    std::list<Visit> visits;
    size_t reserve;
    size_t used=0;
    explicit ChartRegister(size_t bytes):reserve(bytes){}
    // Include allocated capacity, caster geometry, guards and ownership
    // records. Transient state such as traffic, emitters and view-dependent
    // lighting is owned by individual observers outside this registry.
    static size_t charge(const Book& b){
        size_t n=sizeof(Book)+b.index.bytes()+b.neighborhood.capacity()*sizeof(Book::Return)+4096;
        auto inspect=[&](auto& bucket,auto& mutex){
            std::lock_guard<std::mutex> hold(mutex);
            n+=bucket.used+128*bucket.stored.size()+sizeof(void*)*bucket.stored.bucket_count()+1024;
        };
        for(auto& q:b.bank)inspect(q,q.lock);
        for(auto& q:b.casting.buckets)inspect(q,q.guard);
        return n;
    }
    void lower(std::list<Visit>& retired){
        if(visits.size()<=2)return;
        auto last=std::next(visits.begin(),2);
        // An observer which still owns this view can keep adding pages.
        // Leave it under weak ownership and charge only dormant views.
        if(last->chart.use_count()!=1||(last->charge=charge(*last->chart))>reserve){
            retired.splice(retired.end(),visits,last);
            return;
        }
        used+=last->charge;
        while(used>reserve){
            auto tail=std::prev(visits.end());
            used-=tail->charge;
            retired.splice(retired.end(),visits,tail);
        }
    }
    Handle acquire(const Town& site){
        // Destruction may free many pages, and is always outside the
        // directory mutex. Builds on unrelated towns are independent.
        std::list<Visit> retired;
        std::shared_ptr<Job> task;
        {
            std::lock_guard<std::mutex> hold(guard);
            for(auto it=visits.begin();it!=visits.end();++it)if(it->site==&site){
                bool promoted=it->charge!=0;
                used-=it->charge;it->charge=0;
                visits.splice(visits.begin(),visits,it);
                if(promoted)lower(retired);
                return visits.front().chart;
            }
            auto& record=tickets[&site];
            if(auto p=record.live.lock()){
                visits.push_front({&site,p,0});
                lower(retired);
                return p;
            }
            if(!record.build)record.build=std::make_shared<Job>();
            task=record.build;
        }
        std::call_once(task->ready,[&](){task->result=std::make_shared<const Book>(site);});
        {
            std::lock_guard<std::mutex> hold(guard);
            auto& record=tickets[&site];
            if(record.build==task){
                record.live=task->result;
                record.build.reset();
                visits.push_front({&site,task->result,0});
                lower(retired);
            }
        }
        return task->result;
    }
    // A view can outlive both working slots. The driver retains three
    // lenses even for displaced pilots. If the last observer of such a
    // town departs, move its chart under the same byte reserve as a hot
    // eviction. The dormant list owns the Book directly, never this loan.
    void checkin(std::list<Visit>& lease){
        std::list<Visit> retired;
        {
            std::lock_guard<std::mutex> hold(guard);
            if(lease.front().chart.use_count()!=1){
                lease.front().chart.reset();
                return;
            }
            auto where=visits.size()>2?std::next(visits.begin(),2):visits.end();
            visits.splice(where,lease);
            lower(retired);
        }
    }
    struct Loan {
        std::shared_ptr<ChartRegister> pool;
        std::list<Visit> lease;
        Loan(std::shared_ptr<ChartRegister> p,const Town& t):pool(std::move(p)){
            lease.push_front({&t,pool->acquire(t),0});
        }
        ~Loan(){pool->checkin(lease);}
    };
    static Handle checkout(const std::shared_ptr<ChartRegister>& reg,const Town& site){
        auto loan=std::make_shared<Loan>(reg,site);
        auto* book=loan->lease.front().chart.get();
        return Handle(loan,book);
    }
    static size_t budget(){
        static const size_t bytes=[]{
            const char* s=std::getenv("PERI_TOWN_MIB");
            unsigned mib=0;
            if(s)for(;*s;++s){
                if(*s<'0'||*s>'9'||mib>768)return size_t(0);
                mib=10*mib+unsigned(*s-'0');
            }
            return size_t(mib<=768?mib:0)<<20;
        }();
        return bytes;
    }
};

// Multiple pilots and crops can share the same immutable directory.
// Retain the last two towns. Live Skylines extend their own page lifetime.
inline std::shared_ptr<const Book> book(const Town& town){
    if(size_t cap=ChartRegister::budget()){
        static auto charts=std::make_shared<ChartRegister>(cap);
        return ChartRegister::checkout(charts,town);
    }
    struct Slot {
        const Town* owner=nullptr;
        std::shared_ptr<const Book> library;
    };
    static Slot slots[2];
    static unsigned write=0;
    static std::mutex guard;
    std::lock_guard<std::mutex> hold(guard);
    for(auto& q:slots)if(q.owner==&town)return q.library;
    auto data=std::make_shared<const Book>(town);
    slots[write++&1]={&town,data};
    return data;
}

// Catchment traffic uses closed paths in actual street coordinates.
// Direction, clock phase, occupancy and gait are independent of camera.
// Only the level of joint and coach detail depends on angular resolution.
struct Service : metro::Board::District {
    using Group=metro::Board::Group;
    struct Slot {
        const Parcel* address=nullptr;
        mutable std::once_flag ready;
        mutable Group actors;
    };
    Pt eye;
    double zoom,time;
    // Visitors to an occupied upper floor have the same fixed address,
    // support, walking clock and lazy publication as in the two ports.
    // Only the route system differs in a freestanding settlement.
    metro::Neighbourhood<LotIndex> residents;
    std::unordered_map<uint64_t,Slot> pages;
    Service(const paging::Atlas& chart,Pt eye,double zoom,double time):
        eye(eye),zoom(zoom),time(time),
        residents(chart.traffic,chart.city,chart.city.lots.empty()?0:chart.city.lots.front().world,eye,zoom,time){
        auto& lots=chart.city.lots;
        pages.reserve(lots.size()/5+32);
        for(auto& q:lots){
            if(q.family!=14&&q.family!=15)continue;
            pages[q.seed].address=&q;
        }
    }
    const Group* find(const Parcel& q)const override{
        if(q.family<8)return residents.find(q);
        auto it=pages.find(q.seed);
        if(it==pages.end())return nullptr;
        auto& slot=it->second;
        std::call_once(slot.ready,[&]{depart(*slot.address,slot.actors);});
        return slot.actors.empty()?nullptr:&slot.actors;
    }
    void depart(const Parcel& lot,Group& group)const{
        using metro::Companions;
        using civic::Action;
        using metro::Concourse;
        using metro::Unit;
        using civic::Kind;
        if(lot.family<8){
            residents.populate(lot,group);
            return;
        }
        if(lot.family!=14&&lot.family!=15)return;
        auto at=yard::Axes{lot.p}.yaw(lot.yaw);
        double value=lot.occupancy;
        Draw rng{lot.seed^0x5257eb50317a13cdull};
        auto unit=[&](Pt p,uint32_t id,Kind role,double yaw,double grade,double length,double speed,double cycle)->Unit*{
            double range=(p-eye).size();
            auto& actor=group.emplace_back(Unit{p,yaw,grade,length,id,role,float(speed),float(cycle-std::floor(cycle)),
                               float(value),0,time,range*920./zoom});
            if(role==Kind::Person&&actor.perceived<146.)actor.pose=std::make_shared<Unit::Pose>();
            return &actor;
        };
        if(lot.family==15){
            Incline guide(lot);
            auto ride=guide.now(time,rng.u());
            bool paired=Incline::needed(lot);
            {
                group.reserve(paired?16:16+int(guide.length*.18));
                for(int side:{-1,1}){
                    if(side<0&&!paired)continue;
                    auto floor=guide.floor(ride.s,side);
                    auto key=architecture::choice(lot.seed,635+side);
                    auto* car=unit(at.at(floor),key,Kind::Shuttle,lot.yaw,guide.grade,
                                   guide.hull,ride.speed,0.);
                    car->side=side;car->cycle=float(ride.door);
                    for(int end:{-1,1}){
                        auto point=guide.terminal(end,side);
                        auto gateID=architecture::choice(lot.seed,706+side*2+end);
                        auto* gate=unit(at.at(point),gateID,Kind::Shuttle,lot.yaw,0.,1.912,0.,0.);
                        bool here=ride.dock(side)==end;
                        gate->side=2*side;
                        gate->cycle=here?float(ride.door):0.f;
                        gate->load=here?float(ride.sill):0.f;
                    }
                    if(!(metro::Saloon::policy()&2))continue;
                    for(int j:{-1,1}){
                        auto id=architecture::choice(lot.seed,751+side*2+j);
                        auto seat=floor+Pt{j*1.392,0.,-side*.578};
                        auto* operatorSeat=unit(at.at(seat),id,Kind::Person,
                            lot.yaw-side*.25*plan::tau,0.,.61,0.,0.);
                        operatorSeat->activity=Action::Sit;
                        operatorSeat->load=float(id&255)*(1.f/255.f);
                    }
                    Rotation shift{guide,ride,side};
                    for(int post=0;post<3;post++){
                        auto rider=shift.passenger((ride.leg-post+3)%3);
                        auto* person=unit(at.at(rider.p),rider.key,Kind::Person,lot.yaw+rider.yaw,
                                          0.,.61,rider.speed,rider.cycle);
                        person->gesture=rider.gesture;
                    }
                }
                if(paired)return;
            }
            // Walk in physical arclength on the tilted ramp, including
            // when a pedestrian turns at either end of the rail.
            auto ramp=at.shift({0.,lot.west+.5*guide.rise,0.}).roll(guide.grade);
            {
                Concourse path(.5*guide.length-1.6,.492,rng.pick(1.04,1.35)*(lot.world?.83:1.));
                int number=std::clamp(int(guide.length*(.054+.102*value)),1,48);
                Companions stream{path,{},number};
                double clock=time+2.*rng.u()*path.halfPeriod;
                for(int j=0;j<number;j++){
                    unsigned id=architecture::choice(lot.seed,803+j);
                    double t=clock+2.*path.halfPeriod*(j+.5+rng.pick(-.092,.092))/number;
                    Companions::Track walk{stream,j,false,double(id%4096)/4096.};
                    auto step=walk.position(t);
                    double cycle=walk.gait(t);
                    auto* actor=unit(ramp.at({step.x,.019/std::cos(guide.grade),-3.568+step.z}),
                        id,Kind::Person,lot.yaw,guide.grade,step.heading,step.speed,cycle);
                    actor->side=3;
                    walk.plant(actor->gesture,cycle,step,id);
                }
            }
            return;
        }
        at=at.shift({0.,lot.datum,0.});
        double half=.5*lot.width;
        double rate=5.3+2.7*value;
        Concourse feeder(half-8.5,2.01,rate);
        int motor=1+int(value*lot.width/78.);
        double phase=rng.u();
        for(int j=0;j<motor;j++){
            auto u=feeder.travel(time+(j+phase)*2.*feeder.halfPeriod/motor);
            auto key=architecture::choice(lot.seed,691+j);
            auto role=key%5==1?Kind::Bus:key%5==2?Kind::Freight:Kind::Van;
            double length=role==Kind::Bus?5.96:role==Kind::Freight?5.16:4.19;
            unit(at.at({u.x,.015,u.z}),key,role,lot.yaw+u.heading,0.,length,
                 u.speed,u.d/(.324*plan::tau));
        }
        // The fixed lamp plinth ends at 5.36 m. The first bench
        // begins at 7.27 m. Leave shoulders on either side of both
        // directions of travel, even when a pair walks abreast.
        for(int side:{-1,1})for(int end:{-1,1}){
            double left=9.4,right=half-6.;
            double speed=rng.pick(1.09,1.48)*(lot.world?.83:1.);
            Concourse path(.5*(right-left)-.65,.43,speed);
            double clock=time+2.*rng.u()*path.halfPeriod;
            int number=std::clamp(int((right-left)*(.048+.113*value)),2,81);
            Companions lane{path,{},number};
            for(int j=0;j<number;j++)
                lane.origin[j]=2.*(j+.5+rng.pick(-.13,.13))*path.halfPeriod/number;
            for(int j=0;j<number;j++){
                unsigned address=unsigned(702+53*(end+1)+102*(side+1)+j);
                auto tenant=architecture::choice(lot.seed,address);
                bool pair=tenant%13u<3u;
                double start=clock+lane.origin[j];
                for(int member=0;member<=int(pair);++member){
                    auto key=member?architecture::choice(lot.seed,address+1774):tenant;
                    Companions::Track walk{lane,j,bool(member),double(key%4096)/4096.};
                    double t=start-member*Companions::lag;
                    auto u=walk.position(t);
                    Pt p=at.at({end*.5*(left+right)+u.x,0.,side*6.31+u.z});
                    double cycle=walk.gait(t);
                    auto* actor=unit(p,key,Kind::Person,lot.yaw+u.heading,0.,.61,u.speed,cycle);
                    actor->activity=pair?Action::Talk:key%11?Action::Travel:Action::Carry;
                    auto& cue=actor->gesture;
                    if(pair){
                        cue.looking=float((member?-1.:1.)*lane.clearance(start,j).width);
                        double turn=std::sin(start*(1.17+.007*(tenant%31)));
                        cue.speaking=float(.5001+.4999*(member?-turn:turn));
                    }
                    walk.plant(cue,cycle,u,key);
                }
            }
        }
    }
};
inline void travel(paging::Atlas& chart,Pt eye,double zoom,double time){
    if(policy()&4)chart.traffic.local=std::make_shared<Service>(chart,eye,zoom,time);
}
}
