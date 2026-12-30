#pragma once
#include "parts.hpp"
#include "retirement.hpp"
#include "habitat-shutter.hpp"
#include "habitat-wait.hpp"
#include "habitat-window.hpp"
#include <thread>
#include <cstring>
#include "plate-store.hpp"
#include "habitat-glaze.hpp"
#include "habitat-streets.hpp"
#include "habitat-industry.hpp"
#include "habitat-vapor.hpp"
#include "habitat-day.hpp"
#if defined(PERI_CIVIC)
#include "citizens.hpp"
#endif

namespace peri::colonies {
struct District {
    static constexpr int cw=16,ch=8;
    Camera camera;
    colonies::Aperture aperture;
    yard::PlanetLight moons;
    bool coast;
    // Keep sample locations and thresholds fixed across the cluster.
    // Reconstruct from the current ray bundle only. No temporal history.
    bool polish=[](){
        const auto* v="1";
        return v&&v[0]=='1'&&!v[1];
    }();
    Pt tangent(Pt q)const{return camera.nearBody>=2?lotLocal(camera.nearBody,q):coast?coastLocal(q):local(q);}
    V tangent(V q)const{return camera.nearBody>=2?lotLocal(camera.nearBody,q):coast?coastLocal(q):local(q);}
    Plumes vapor;
    Pt eye,f,u,r;
    int nx;
    double zoom;
    const metropolis::City& city;
    yard::SunField broad,fine;
    yard::umbra::Table live,solar;
    yard::umbra::DayChart chart,fixedCompanion,trafficCompanion;
    yard::umbra::Table dawn,mobile;
    const yard::umbra::Table* fixed=nullptr;
    yard::paths::Tree traffic;
    yard::paths::Scene rays;
    yard::paths::BounceMap map;
    metropolis::Lanterns area;
    std::vector<Primitive> pieces;
    struct Range {
        unsigned id;
        int left,right,top,bottom;
        unsigned order=0;
    };
    struct Group {
        unsigned count;
        const unsigned* head;
        auto begin()const{return head;}
        auto end()const{return head+count;}
        bool empty()const{return count==0;}
        unsigned size()const{return count;}
    };
    struct Row {
        std::array<unsigned,257> offset{};
        std::vector<unsigned> flat;
        Group get(int x)const{
            auto k=offset[x],count=offset[x+1]-k;
            return {count,count?flat.data()+k:nullptr};
        }
    };
    std::vector<Row> bins;
    std::vector<Range> ranges;
    std::vector<Form> solids;
    std::atomic<unsigned> next{0},done{0};
    unsigned tasks=0;
    bool parallel=false;
    std::atomic<bool> projected{false};
    static constexpr int page=5;
    Group list(int x,int y)const{return bins[y/ch].get(x/cw);}
    std::vector<std::array<uint64_t,4>> spans;
    IN_STREET explicit District(const Camera& c,bool wait=true)
#ifdef PART_STREET
    :camera(c),moons(c,true),coast(c.nearBody==0),eye(observer(c)),
        f(tangent(point(c.forward))),u(tangent(point(c.up))),r(tangent(point(c.right))),
        nx((c.w+cw-1)/cw),zoom(.5*c.h/c.tanHalf),city(metropolis::City::get(coast,c.nearBody)){
        aperture=colonies::workerFrame.cover(c.w,c.h);
        fixed=&city.occult;
        if(::ephemeris::enabled()){
            // A settlement mesh is immutable, its illumination belongs to
            // this camera's worldSecond. No state persists across epochs.
            const auto sun=::ephemeris::at(c.nearBody,yard::shutter(c));
            broad.aim(tangent(Pt{sun.key.x,sun.key.y,sun.key.z}));
            solar.sunAngle=live.sunAngle=sun.mainAngle;
            auto place=[&](Pt origin,unsigned n,double metres,double pad){
                chart.prepare(solar,city.mesh,city.parts,{broad.a,broad.b,broad.light,origin},n,metres,pad);
            };
            if(c.nearBody==2)place({0,0,0},1856,2.24,2.4);
            else if(coast)place({-192,0,-184},1856,2.24,2.4);
            else place({0,0,-521},2192,4.52,3.75);
            fixed=&solar;
        }
        bins.resize((c.h+ch-1)/ch);
        spans.resize((c.h+ch-1)/ch);
        metropolis::Streets population;
        population.parts.reserve(65536);
        const double seconds=yard::shutter(c);
        if(c.nearBody==2)metropolis::frontier::assembly(population,eye,seconds);
        else if(coast)population.seaside(eye,seconds);
        else population.surroundings(eye,seconds);
        auto emit=[&](const civic::Actor& sample){
            auto state=sample;
            if(coast&&(state.kind==civic::Kind::Person||state.kind==civic::Kind::Van||
                       state.kind==civic::Kind::Freight||state.kind==civic::Kind::Bus)){
                const float grade=6.2f+.066f*std::max(0.f,34.5f-state.p.z);
                if(state.p.z<34.5f&&std::abs(state.p.y-grade)<.22f&&
                   state.action!=civic::Action::Board)state.p.y=grade+.006f;
            }
            population.rider(state);
            const auto v=metropolis::metres(state.p)-eye;
            const double b=state.kind==civic::Kind::Person?2.45:
                           state.kind==civic::Kind::Hauler?(coast?97.:52.):state.kind==civic::Kind::Ferry?62.:18.;
            const double along=f.dp(v);
            bool face=along>-b&&std::abs(v.dp(u))<camera.tanHalf*along+b*1.35&&
                      std::abs(v.dp(r))<camera.tanHalf*along*camera.w/camera.h+b*1.53;
            if(!face&&v.dp(v)>(70.+b)*(70.+b))return;
            if(state.kind==civic::Kind::Person&&v.x*v.x+v.z*v.z<.055&&v.y> -2.05&&v.y<.03)return;
            if(c.nearBody==2)metropolis::frontier::operate(population,state,seconds,eye);
            else if(coast&&state.kind==civic::Kind::Person)population.citizen(state,seconds,eye);
            else population.addActor(state,seconds,eye);
        };
#if defined(PERI_CIVIC)
        using Output=decltype(emit);
        civic::sample(c.nearBody==2?3:coast?2:1,seconds,{float(eye.x),float(eye.y),float(eye.z)},&emit,
            [](void* context,const civic::Actor& state){(*static_cast<Output*>(context))(state);});
#endif
        for(int i=0;i<c.count;i++){
            const Ship& guestView=c.ships[i];
            if(!(guestView.id&portRelative))continue;
            Pt contact=guest(c,guestView);
            bool onFoot=(guestView.id&walkCycle)!=0;
            if(onFoot&&guestView.up.x>=2.f&&guestView.up.x<=9.f)continue;
            if(!onFoot&&(c.nearBody!=1||!walking(contact)))continue;
            auto bearing=tangent(point(guestView.forward));
            double yaw=std::atan2(bearing.x,bearing.z);
            civic::Actor peer;
            peer.id=(guestView.id&65535)+0x10000;
            peer.kind=civic::Kind::Person;
            peer.p={float(contact.x),float(contact.y-1.77),float(contact.z)};
            if(onFoot){
                peer.gait=guestView.up.x;
                peer.speed=guestView.up.y;
                yaw=guestView.up.z;
            }
            peer.forward={float(std::sin(yaw)),0,float(std::cos(yaw))};
            peer.action=peer.speed>0?civic::Action::Travel:civic::Action::Wait;
            emit(peer);
        }
        population.cages();
        if(c.nearBody==1){
            Yard logistics;
            logistics.handling(eye,seconds);
            population.industrial(logistics);
            vapor.vents(seconds,eye,nx*bins.size(),[&](const auto& q,auto receive){project(q,receive);});
        }
        solids=std::move(population.parts);
        parallel=fixed->side!=0;
        if(!parallel){
            indexes();
            const auto original=solids.size();
            obstruction();
            projection(original);
        }
        tasks=(parallel?3:broad.rows.size()+fine.rows.size())+(bins.size()+page-1)/page;
        if(wait)complete();
    }
#else
    ;
#endif
    void indexes(){
        const auto& c=camera;
        if(yard::paths::active()){
            traffic.build(solids);
            area.prepare(eye,city.parts,solids,metropolis::Lanterns::quality());
            area.exposure=moons.watch.unitPower;
            map.prepare(c,f,u,r);
            rays={&city.mesh,&traffic,V(eye.f()),fixed,&live};
            rays.pigment=metropolis::bouncePigment;
            if(yard::umbra::binaryLight()){
                const auto sun=::ephemeris::at(c.nearBody,yard::shutter(c));
                if(sun.amberFlux<=0.)return;
                yard::SunField fill;
                fill.aim(tangent(Pt{sun.amber.x,sun.amber.y,sun.amber.z}));
                dawn.sunAngle=mobile.sunAngle=sun.amberAngle;
                const auto& base=solar.frame;
                auto origin=base.origin;
                double gap=c.nearBody==1?4.52:2.24;
                double pad=c.nearBody==1?3.75:2.4;
                fixedCompanion.prepare(dawn,city.mesh,city.parts,{fill.a,fill.b,fill.light,origin},solar.side,gap,pad);
                rays.secondary=&dawn;
                if(!solids.empty()){
                    trafficCompanion.prepare(mobile,traffic,solids,{fill.a,fill.b,fill.light,eye},512,.61,.41);
                    mobile.margin=18;
                    rays.mobile=&mobile;
                }
            }
        }
    }
    void obstruction(){
        const auto& c=camera;
        if(!fixed->side&&c.nearBody==2&&std::abs(eye.y)<140.){
            // Preserve a second, high-resolution shadow footprint on the
            // ground beneath the visitor. These static parts are drawn once.
            for(const auto& q:city.parts){
                const auto p=q.mid-eye;
                const double r=93.+q.half.x+q.half.z+q.half.y;
                if(p.dp(p)<r*r)solids.push_back(q);
            }
        }
        if(fixed->side){
            const auto& base=::ephemeris::enabled()?broad:city.broad;
            live.build(solids,{base.a,base.b,base.light,eye},512,.61,.41,18.f);
        }else if(!solids.empty()){
            fine.light=city.broad.light;
            fine.a=city.broad.a;
            fine.b=city.broad.b;
            fine.build(solids,eye,928,9.);
        }
    }
    void projection(size_t count){
        pieces.reserve(city.parts.size()+solids.size());ranges.reserve(city.parts.size()+solids.size());
        if(city.visible.count){
            sight::Field field(eye,r,u,f,camera.w,camera.h,zoom,aperture,city.visible.guard);
            city.visible.query(field,[&](unsigned i){add(city.parts[i]);});
        }else for(const auto& q:city.parts)add(q);
        for(size_t id=0;id<count;++id)add(solids[id]);
        // Stable ordering of nonnegative IEEE distances. Insertion order
        // breaks ties, matching the original (distance, primitive) ordering.
        if(ranges.size()<768){
            std::sort(ranges.begin(),ranges.end(),[&](const Range& a,const Range& b){
                float x=pieces[a.id].first,y=pieces[b.id].first;
                return x==y?a.id<b.id:x<y;
            });
        }else{
            constexpr int radix=2048;
            std::array<unsigned,radix> index[3]{};
            std::vector<Range> scratch(ranges.size());
            for(auto& q:ranges){
                uint32_t bits;
                std::memcpy(&bits,&pieces[q.id].first,sizeof bits);
                q.order=bits;
                index[0][bits&2047]++;
                index[1][(bits>>11)&2047]++;
                index[2][bits>>22]++;
            }
            for(int j=0;j<3;j++){
                unsigned sum=0;
                for(auto& count:index[j]){
                    unsigned prior=count;count=sum;sum+=prior;
                }
                for(auto& q:ranges)scratch[index[j][(q.order>>(j*11))&2047]++]=q;
                ranges.swap(scratch);
            }
        }
    }
    // A row of visibility cells uses a compact offset table. Sort the
    // objects once, then stream IDs into already ordered local lists.
    void assign(int first,int last){
        constexpr int width=256;
        std::array<std::array<unsigned,width>,page> pointers{};
        for(const auto& a:ranges){
            int top=std::max(a.top,first),end=std::min(a.bottom+1,last);
            for(int y=top;y<end;++y){
                auto& at=pointers[y-first];
                at[a.left]++;
                if(a.right+1<nx)at[a.right+1]--;
            }
        }
        for(int y=first;y<last;y++){
            auto& at=pointers[y-first];
            auto& row=bins[y];
            unsigned count=0,total=0;
            for(int x=0;x<nx;x++){
                count+=at[x];
                at[x]=total;
                if(count)spans[y][x>>6]|=uint64_t(1)<<(x&63);
                row.offset[x]=total;
                total+=count;
            }
            row.offset[nx]=total;row.flat.resize(total);
        }
        for(const auto& a:ranges){
            int top=std::max(a.top,first),end=std::min(a.bottom+1,last);
            for(int y=top;y<end;y++){
                auto& p=pointers[y-first];
                auto out=bins[y].flat.data();
                for(int k=a.left;k<=a.right;++k)out[p[k]++]=a.id;
            }
        }
    }
    HabitatWait completion;
    // Reuse the renderer's own worker threads. Each stripe has a single
    // writer. The first caller can finish alone if no other thread joins.
    void complete(){
        if(done.load(std::memory_order_acquire)==tasks)return;
        for(;;){
            unsigned job=next.fetch_add(1,std::memory_order_relaxed);
            if(job>=tasks)break;
            if(parallel){
                // All prepasses read the same immutable solids. Buckets
                // depend only on projected bounds. A single thread can
                // complete every task in order without waiting.
                if(job==0)obstruction();
                else if(job==1){
                    projection(solids.size());
                    projected.store(true,std::memory_order_release);
                    completion.publish();
                }else if(job==2)indexes();
                else{
                    completion.until(projected,true);
                    int y=int(job-3)*page;
                    assign(y,std::min(int(bins.size()),y+page));
                }
            }else if(job<broad.rows.size())broad.batch(solids,job);
            else if((job-=broad.rows.size())<fine.rows.size())fine.batch(solids,job);
            else{
                int y=(job-fine.rows.size())*page;
                assign(y,std::min(int(bins.size()),y+page));
            }
            if(done.fetch_add(1,std::memory_order_acq_rel)+1==tasks){
                completion.publish();
                return;
            }
        }
        completion.until(done,tasks);
    }
    void add(const Form& q){
        project(q,[&](int left,int right,int low,int high,int){
            unsigned i=unsigned(pieces.size());
            pieces.emplace_back(q,eye);
            ranges.push_back({i,left,right,low,high});
        });
    }
    template<class Receive> void project(const Form& q,Receive receive){
        Pt origin=q.mid-eye;
        double range=origin.dp(f);
        const Pt a=q.u*q.half.x,b=q.v*q.half.y,c=q.w*q.half.z;
        const double radius=q.half.size();
        if(range+radius<.018||radius*zoom<.237*range)return;
        auto half=[&](Pt d){return std::abs(d.dp(a))+std::abs(d.dp(b))+std::abs(d.dp(c));};
        double x=origin.dp(r),y=origin.dp(u),w=half(r),h=half(u),dz=half(f);
        if(range+dz<.018)return;
        int left=0,right=camera.w-1,top=0,bottom=camera.h-1;
        auto bounds=[&](double center,double width,int extent,int& lo,int& hi){
            double z1=std::max(.01,range-dz),z2=range+dz;
            double low=.5*extent+zoom*(center-width)/(center-width>0?z2:z1);
            double high=.5*extent+zoom*(center+width)/(center+width>0?z1:z2);
            lo=int(std::clamp(low-1.,0.,double(extent)));hi=int(std::clamp(high+1.,-1.,double(extent-1)));
        };
        bounds(x,w,camera.w,left,right);
        bounds(-y,h,camera.h,top,bottom);
        if(!aperture.limit(left,right,top,bottom))return;
        receive(left/cw,right/cw,top/ch,bottom/ch,nx);
    }
    void cover(uint64_t* occupied,int y)const{
        for(int k=0;k<4;k++)occupied[k]|=spans[y/ch][k];
    }
    bool matches(const Camera& c)const{
        if(!aperture.contains(colonies::workerFrame.cover(c.w,c.h)))return false;
        auto eq=[](Vec a,Vec b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
        if(c.count!=camera.count||!eq(c.pos,camera.pos)||c.nearBody!=camera.nearBody)return false;
        for(int i=0;i<c.count;i++){
            const auto& guest=c.ships[i];const auto& prior=camera.ships[i];
            if(guest.id!=prior.id||!eq(guest.pos,prior.pos)||!eq(guest.forward,prior.forward)||!eq(guest.up,prior.up))return false;
        }
        return yard::shutter(camera)==yard::shutter(c)&&camera.w==c.w&&camera.h==c.h&&camera.tanHalf==c.tanHalf&&
               eq(camera.forward,c.forward)&&eq(camera.up,c.up)&&eq(camera.right,c.right)&&
               camera.nearEye[0]==c.nearEye[0]&&camera.nearEye[1]==c.nearEye[1]&&camera.nearEye[2]==c.nearEye[2];
    }
    // In the charted port, cut-and-fill ground is level with the quay
    // seaward and climbs 6.6% inland. The space above both planes inside
    // the surveyed bounds is convex. A segment whose two ends lie inside
    // cannot cross the sea, terrain or rooted vegetation. All other rays
    // retain the full terrain pipeline. The margin absorbs float error.
    bool berth()const{
        // The entire Cinder bench is an affine slab with bounded
        // small-scale detail. Leave a guard for ray foot and float error.
        if(camera.nearBody==2&&fixed->side){
            const auto& g=geo::terrace::sites[0];
            return eye.y>.448&&eye.y<2600.&&std::abs(eye.x)<g.width-16.&&std::abs(eye.z)<g.depth-16.;
        }
        const auto* chart=plates::pelagos().header;
        return coast&&chart&&chart->check==2191971266U&&
               eye.x>-1052.&&eye.x<671.&&eye.z>-727.&&eye.z<1450.&&
               eye.y>6.15+.066*std::max(0.,34.5-eye.z);
    }
    bool enclosed(V dir,F depth)const{
        if(!all(depth<.0039f))return false;
        if(camera.nearBody==2&&fixed->side){
            const auto& g=geo::terrace::sites[0];
            const V p=V(eye.f())+lotLocal(2,dir)*(depth*1.e6f);
            return all((absF(p.x)<float(g.width-16.))&(absF(p.z)<float(g.depth-16.))&(p.y>.448f));
        }
        const V p=V(eye.f())+coastLocal(dir)*(depth*1.e6f);
        return all((p.x>-1052.f)&(p.x<671.f)&(p.z>-727.f)&(p.z<1450.f)&
                   (p.y>6.15f+.066f*hi(0.f,34.5f-p.z)));
    }
    IN_STREET static std::shared_ptr<const District> get(const Camera& c)
#ifdef PART_STREET
    {
        if(retirement::portsClosed())return {};
        if(c.nearBody==0&&!plates::pelagos().bed)return {};
        if((c.nearBody<0||c.nearBody>2)||c.w<32||c.h<24||c.w>4096||c.h>8192||c.tanHalf<=0||observer(c).size()>(c.nearBody==0?43800.:c.nearBody==2?63000.:94000.))return {};
        static std::array<std::shared_ptr<District>,5> cache;
        static std::mutex lock;
        static unsigned next=0;
        static thread_local std::weak_ptr<District> recent;
        if(auto p=recent.lock();p&&p->matches(c))return p;
        std::shared_ptr<District> q;
        {
            std::lock_guard<std::mutex> hold(lock);
            for(auto& p:cache)if(p&&p->matches(c)){q=p;break;}
            if(!q){
                q=std::make_shared<District>(c,false);
                cache[next++%cache.size()]=q;
            }
        }
        q->complete();
        recent=q;
        return q;
    }
#else
    ;
#endif
    F lightAt(V p,V n,F width)const{
        if(fixed->side){
            F staticKey=fixed->visibility(p,n,width);
            if(!any(staticKey>0))return staticKey;
            return lo(staticKey,live.visibility(p,n,width));
        }
        return lo(city.broad.visibility(p,n),fine.visibility(p,n));
    }
    __attribute__((noinline)) void one(int x,int y,V dir,F width,V& color,F& depth,F* need=nullptr)const{
        auto group=list(x,y);
        auto cell=(y/ch)*nx+x/cw;
        bool haze=!vapor.mist.empty()&&!vapor.mist[cell].empty();
        if(group.empty()&&!haze)return;
        V d=tangent(dir);
        Surface s(depth*1.e6f);
        for(unsigned id:group){
            if(!any(s.t>pieces[id].first))break;
            s.sample<true>(pieces[id],d);
        }
        auto hit=s.skin>0;
        if(!any(hit)){
            if(haze)vapor.apply(cell,d,s.t,color);
            return;
        }
        F t=mask(s.t,hit);
        V p=V(eye.f())+d*t;
        if(need){
            F size=width*t;
            F side=hi(.161f,-dot(unitOrZero(s.n),d));
            F edge=smooth(1.79f,.31f,hi(0,s.bevel)*side/hi(.000053f,size));
            F rim=mask(smooth(.39f,.033f,side),s.kind>.5f);
            F far=smooth(.062f,.218f,size);
            *need=sel(hit,hi(far,hi(rim,edge)),1.f);
        }
        F visibility=lightAt(p,unitOrZero(s.n),width*t);
        V lit=metropolis::Glaze{coast,camera.nearBody,&moons,&rays,&map,x,y,&area,&city.avenue}.shade(s,d,width*t,visibility);
        color=sel(hit,lit,color);
        depth=sel(hit,t*1.e-6f,depth);
        if(haze)vapor.apply(cell,d,s.t,color);
    }

    IN_STREET bool draw(int x,int y,V dir,F width,V& color,F& depth,bool verify=false,F* coverage=nullptr)const
#ifdef PART_STREET
    {
        if(camera.nearBody==2&&any(depth<.068f)){
            V p=V(eye.f())+tangent(dir)*(depth*1.e6f);
            auto onGrade=(absF(p.x)<1710.f)&(absF(p.z)<930.f)&(absF(p.y)<.42f);
            if(any(onGrade)){
                F light=lightAt(p,V(0,1,0),width*depth*1.e6f);
                color=sel(onGrade,color*(.407f+.593f*light),color);
            }
        }
        if(!polish){
            F prior=depth;
            one(x,y,dir,width,color,depth);
            if(coverage)*coverage=mask(1,depth<prior);
            return verify&&enclosed(dir,depth);
        }
        if(list(x,y).empty()){
            if(!vapor.mist.empty())one(x,y,dir,width,color,depth);
            return false;
        }
        V point=color;
        F z=depth,need=1;
        one(x,y,dir,width,point,z,&need);
        if(verify&&!enclosed(dir,z))return false;
        F centre=mask(1,z<depth),covered(0);
        if(!any(need>0)){
            if(coverage)*coverage=centre;
            color=point;depth=z;return true;
        }
        // Three points on a rotated triangle plus the central ray.
        // At flat faces the central tap already integrates procedural
        // details. Additional taps cover rims and unresolved geometry.
        F near=z;
        V sum(0);
        static constexpr float sx[]={-.301f,.421f,-.12f},sy[]={-.337f,-.081f,.418f};
        for(int i=0;i<3;i++){
            V d=norm(dir+V(camera.right)*(sx[i]*width)+V(camera.up)*(sy[i]*width));
            V tap=color;
            F z=depth;
            one(x,y,d,width*.56f,tap,z);
            // In a mixed packet the full terrain pass clips taps to
            // the central ray's depth. Confirm both bounds so that a
            // wider neighbour cannot change a tap near a distant floor.
            if(verify&&(!enclosed(d,z)||!enclosed(dir,z)))return false;
            sum=sum+tap;
            if(coverage)covered=covered+mask(1,z<depth);
            near=lo(near,z);
        }
        if(coverage)*coverage=mix(centre,(covered+centre)*.25f,need);
        color=mix(point,(sum+point)*.25f,need);
        // The centre ray owns depth in mixed silhouette packets.
        // Uncovered sky has no meaningful urban depth. Keep the
        // nearest finite tap there for foreground weather.
        depth=sel(z<depth,z,near);
        return true;
    }
#else
    ;
#endif

};
}
