#pragma once
// Inward camera rays with a common closest-approach distance traverse
// the same pressure layers. Sample them in azimuth order, where the long
// tangent marches also have coherent support. No receiver, sensor color
// or pilot-specific geometry is stored in this representation.
struct Orbit {
    static constexpr int lanes=sizeof(F)/sizeof(float),group=16;
    static constexpr int angles=2256;
    static constexpr int base=880,rows=944;
    static constexpr int packets=angles*rows/group;
    // 8 azimuths by 2 chords. Keep both SIMD widths on the same
    // packet and the two copies of the tangent on separate rows.
    static constexpr int shiftX=3;
    static constexpr int shiftY=4-shiftX;
    static constexpr int wide=1<<shiftX,tall=1<<shiftY;
    static constexpr int blocks=angles>>shiftX;
    static inline int lane(int x,int y){return (x&(wide-1))+((y&(tall-1))<<shiftX);}
    static constexpr float step=.0100f;
    static constexpr float tangent=10.00779f;
    static constexpr float turn=6.283185307179586f;
    static constexpr unsigned busy=~0u;
    // Source RGB, transmission and moment at water and at the
    // first two pressure boundaries, 9.30 and 10.65 km above datum.
    static constexpr int fields=15;
    struct Line {float c[fields][group];};
    template<int count> struct Buffer {
        alignas(64) unsigned generation[count];
        alignas(64) Line rays[count];
        Buffer(){std::memset(generation,0,sizeof(generation));}
    };
    using Sheet=Buffer<packets>;
    static constexpr int localRows=24;
    using Local=Buffer<angles*localRows/group>;
    std::unique_ptr<Sheet> sheet;
    unsigned stamp=0;
    bool enabled=false;
    V a,b,inward;
    F radius,pivot;
    float pitch=0.f;
    static constexpr int sectors=31;
    static constexpr double frequency=8.;
    struct Interval {double a,b;float fraction;};
    struct Calendar {
        double time[2];
        Line lines[2];
    };
    struct Archive {
        unsigned stamp[packets]{};
        Calendar entries[packets];
    };
    // A pressure observer may move radially within one world-space
    // float. Both its physical shutter and its shared calendar use
    // the same height as Weather, including the split camera origin.
    static float height(const Camera& c){
        const Vec a=world[0].pos;
        const double x=c.nearBody==0?c.nearEye[0]:double(c.pos.x)-a.x;
        const double y=c.nearBody==0?c.nearEye[1]:double(c.pos.y)-a.y;
        const double z=c.nearBody==0?c.nearEye[2]:double(c.pos.z)-a.z;
        return float(std::sqrt(x*x+y*y+z*z)-world[0].radius);
    }
    struct Identity {
        float x,y,z,pitch,start,inverse,altitude;
        unsigned active,synoptic;
        const uint32_t *from,*to;
        bool operator==(const Identity& other)const{
            return x==other.x&&y==other.y&&z==other.z&&pitch==other.pitch&&
                   altitude==other.altitude&&start==other.start&&inverse==other.inverse&&active==other.active&&
                   synoptic==other.synoptic&&from==other.from&&to==other.to;
        }
    };
    Identity identity{};
    unsigned generation=0;
    bool interval=false;
    Interval clock[sectors]{};
    std::unique_ptr<Archive> archive;
    // At small shutter displacement use two nearby samples of the same
    // atmospheric path. Once travel across an aperture exceeds the
    // optical support they converge continuously on the real shutter.
    static inline Interval bracket(double t,double phase,double travel){
        double m=std::floor(t*frequency-phase);
        double a=(m+phase)/frequency,b=(m+1+phase)/frequency;
        auto edge=[&](double knot){
            if(knot<=t)a=std::max(a,knot);
            else b=std::min(b,knot);
        };
        auto insert=[&](const synoptic::Interval& h){
            if(h.hasPrevious()){edge(h.past.second);edge(h.current.second);}
        };
        insert(synoptic::circulation);
        insert(synoptic::hydrometeors);
        const auto& local=atmosphere::fields[0];
        if(local.inverse>0&&!local.past.empty()){
            edge(local.start);
            double estimate=double(local.start)+1./local.inverse;
            float end=float(estimate);
            bool match=end>local.start&&1.f/(end-local.start)==local.inverse&&local.preciseFraction(end)==1.f;
            edge(match?double(end):estimate);
        }
        double u=b>a?(t-a)/(b-a):0.;
        u=std::clamp(.5+(u-.5)/.43,0.,1.);
        if(travel>0){
            a+=travel*(t-a);
            b+=travel*(t-b);
        }
        if(u>=1.)return {b,b,0};
        return {a,b,float(u*u*(3.-2.*u))};
    }
    void calendar(const Camera& c,V p){
        auto v=c.motion();
        double parallax=std::sqrt(double(v.x)*v.x+double(v.y)*v.y+double(v.z)*v.z);
        double movement=parallax*1.e-6/(frequency*pitch*(radius.v[0]-10.0316));
        double q=std::clamp((movement-.04)/.28,0.,1.);
        interval=q<1.;
        if(!interval)return;
        for(int i=0;i<sectors;i++)clock[i]=bracket(c.preciseTime(),double(i)/sectors,q*q*(3.-2.*q));
        if(sheet&&!archive)archive.reset(new(std::nothrow) Archive);
        const auto& weather=atmosphere::fields[0];
        Identity key{p.x.v[0],p.y.v[0],p.z.v[0],pitch,weather.start,weather.inverse,height(c),
                     weather.active,synoptic::revision(),weather.past.data(),weather.current.data()};
        if(!(key==identity)){
            identity=key;
            if(++generation==0){
                if(archive)for(auto& item:archive->stamp)item=0;
                generation=1;
            }
        }
    }
    // The persistent pair is written only while publishing its own
    // immutable row. Thread-local fallbacks recompute the identical
    // two physical samples without observing an unfinished publication.
    __attribute__((noinline)) void resolve(const Medium& air,Line& line,int block,int row,bool shared)const{
        if(!interval)return issue(air,line,block,row);
        auto limits=clock[(block*13+row*17)%sectors];
        Calendar scratch;
        auto& store=shared&&archive?archive->entries[row*blocks+block]:scratch;
        if(!shared||!archive||archive->stamp[row*blocks+block]!=generation){
            if(shared&&archive)archive->stamp[row*blocks+block]=generation;
            store.time[0]=store.time[1]=-1.e32;
        }
        auto read=[&](double when,int k)->const Line&{
            if(store.time[k]!=when){
                ephemeris::Scope scope(0,when);
                V light=ephemeris::enabled()?lightVector(ephemeris::at(0,when).key):air.light;
                Medium past{air.R,atmosphere::fields[0].preciseFraction(when),when,air.p,light,air.map,
                            nimbus::Stack(when),nimbus::Passage(when),air.eyeHeight};
                issue(past,store.lines[k],block,row);
                store.time[k]=when;
            }
            return store.lines[k];
        };
        int k=store.time[1]==limits.a||(store.time[0]==limits.b&&limits.a!=limits.b)?1:0;
        const auto& left=read(limits.a,k);
        if(limits.fraction<=0){line=left;return;}
        const auto& right=read(limits.b,1-k);
        for(int i=0;i<fields;i++)for(int j=0;j<group;j++){
            float a=left.c[i][j],b=right.c[i][j];
            line.c[i][j]=a+(b-a)*limits.fraction;
        }
    }


    static inline bool active(const Camera& c){
        if(c.w!=1920||c.h!=1080||!maritime::available()||!nimbus::water()||!nimbus::synopticWind())return false;
        float pitch=2.f*c.tanHalf/c.h;
        if(!(pitch>.00070f&&pitch<.0016f))return false;
        V p=c.nearBody==0?V(float(c.nearEye[0]),float(c.nearEye[1]),float(c.nearEye[2])):V(c.pos)-V(world[0].pos);
        float h=len(p).v[0]-10.f;
        return h>.097f&&h<.54f;
    }
    void bind(const Camera& c,bool share){
        enabled=active(c);
        if(!enabled)return;
        if(share&&!sheet)sheet.reset(new(std::nothrow) Sheet);
        V p=c.nearBody==0?V(float(c.nearEye[0]),float(c.nearEye[1]),float(c.nearEye[2])):V(c.pos)-V(world[0].pos);
        radius=len(p);
        inward=norm(p)*-1.f;
        // The oceanic north chart is tapered to zero on approach
        // to its pole. A near-polar camera uses the native integral.
        if(std::abs(inward.y.v[0])>=.95f){enabled=false;return;}
        a=norm(cross(V(0,1,0),inward));
        b=norm(cross(inward,a));
        pitch=2.f*c.tanHalf/c.h;
        pivot=sqrtF(sq(radius)-tangent*tangent);
        calendar(c,p);
        if(++stamp==busy){
            if(sheet)std::memset(sheet->generation,0,sizeof(sheet->generation));
            stamp=1;
        }
    }
    // Duplicate the exact tangent. Its sky side integrates the far
    // chord. Its ocean side ends at the near water surface. The two
    // arcs are never interpolated across the silhouette.
    __attribute__((noinline)) void issue(const Medium& air,Line& line,int block,int row)const{
        F cone(pitch*.78f);
        for(int i=0;i<group;i+=lanes){
            F x,y,shift;
            for(int j=0;j<lanes;j++){
                int k=row*tall+((i+j)>>shiftX);
                shift.v[j]=(k-base+(k<base?1:0))*step;
                float angle=(block*wide+((i+j)&(wide-1)))*(turn/angles);
                x.v[j]=std::cos(angle);y.v[j]=std::sin(angle);
            }
            F cs=lo(.99999f,(pivot-shift)/radius),sn=sqrtF(1-sq(cs));
            V d=norm(inward*cs+(a*x+b*y)*sn);
            F mid=-dot(air.p,d);
            V q=air.p+d*mid;
            F impact=dot(q,q);
            F half=sqrtF(sq(10.0316f)-impact);
            F start=mid-half;
            F cut=sel(shift<0,mid-sqrtF(sq(tangent)-impact),mid);
            Flux item{V(0),F(1),F(0)};
            Flux pressure[Medium::cells+1];
            air.column(d,start,cut,cone,item.source,item.clear,item.moment,pressure);
            if(row*tall>=base&&any(item.clear>.00012f)){
                Flux far{V(0),F(1),F(0)};
                air.column(d,mid,sel(item.clear>.00012f,mid+half,mid),cone,far.source,far.clear,far.moment);
                item.source=item.source+far.source*item.clear;
                item.moment=item.moment+far.moment*item.clear;
                item.clear=item.clear*far.clear;
            }
            auto write=[&](int k,const Flux& p){
                F first=(p.moment-mid*(1-p.clear))/hi(.00001f,half);
                std::memcpy(&line.c[k][i],&p.source.x,sizeof(F));
                std::memcpy(&line.c[k+1][i],&p.source.y,sizeof(F));
                std::memcpy(&line.c[k+2][i],&p.source.z,sizeof(F));
                std::memcpy(&line.c[k+3][i],&p.clear,sizeof(F));
                std::memcpy(&line.c[k+4][i],&first,sizeof(F));
            };
            write(0,item);
            write(5,pressure[1]);
            write(10,pressure[2]);
        }
    }
    // A worker can render an unregistered pilot or overtake another
    // publisher. Keep a local strip of rows in either case. Four adjacent
    // addresses cannot alias while assembling an interpolation stencil.
    __attribute__((noinline)) const Line& missing(const Medium& air,int block,int row,
                         unsigned prior,std::unique_ptr<Local>& local)const{
        int k=block+blocks*row;
        if(sheet&&prior!=busy&&__atomic_compare_exchange_n(sheet->generation+k,&prior,busy,
                                                  false,__ATOMIC_ACQUIRE,__ATOMIC_ACQUIRE)){
            resolve(air,sheet->rays[k],block,row,true);
            __atomic_store_n(sheet->generation+k,stamp,__ATOMIC_RELEASE);
            return sheet->rays[k];
        }
        if(sheet&&prior==stamp)return sheet->rays[k];
        if(!local)local=std::make_unique<Local>();
        k=block+blocks*(row%(localRows>>shiftY));
        if(local->generation[k]!=unsigned(row+1)){
            resolve(air,local->rays[k],block,row,false);
            local->generation[k]=unsigned(row+1);
        }
        return local->rays[k];
    }
    inline const Line& need(const Medium& air,int x,int y,std::unique_ptr<Local>& local)const{
        int block=x>>shiftX;
        y>>=shiftY;
        int k=block+blocks*y;
        unsigned old=sheet?__atomic_load_n(sheet->generation+k,__ATOMIC_ACQUIRE):0;
        if(old==stamp)return sheet->rays[k];
        return missing(air,block,y,old,local);
    }


    inline F probe(const Medium& air,V d,F pixel,F start,F finish,F center,F impact,F depth,
                   std::unique_ptr<Local>& local,Flux& result)const{
        if(!enabled)return 0.f;
        F half=sqrtF(sq(10.0316f)-impact);
        F ground=sqrtF(sq(tangent)-impact);
        F y=(pivot-center)*(1.f/step);
        F trim=center-sqrtF(sq(10.0093f)-impact);
        F shore=center-ground;
        F ridge=center-sqrtF(sq(10.01065f)-impact);
        auto sky=(y>-.000001f)&(depth>center+half-.00001f);
        auto sea=(y<0.f)&(finish>ridge)&(finish<shore+.00001f)&(depth<center);
        // Keep the native march at extreme incidence and for foreground
        // geometry above the lower pressure interface. Taper according to
        // the ray's projected physical footprint, including lens edges.
        F elevation=sqrtF(impact+sq(center-finish))-air.R;
        F coverage=smooth(.66f,.643f,ground/air.R);
        F altitude=(radius-10.0316f)*pixel;
        coverage=coverage*smooth(.000165f,.000151f,altitude);
        coverage=coverage*smooth(.00070f,.00095f,pitch)*smooth(.0016f,.00138f,pitch);
        coverage=coverage*smooth(.097f,.122f,radius-10.f);
        coverage=coverage*smooth(.95f,.91f,absF(inward.y));
        coverage=coverage*smooth(float(5-base),float(16-base),y);
        coverage=coverage*sel(sea,smooth(.01065f,.01055f,elevation)*smooth(.000010f,.0000075f,finish-shore),F(1));
        F support=mask(coverage*smooth(.000135f,.000145f,start*pixel),
                     (finish>start)&(sky|sea)&(y>float(5-base))&(y<float(rows-base-3)));
        if(!any(support>0.f))return 0.f;
        Flux upper{V(0),F(0),F(0)};
        F clip=mask(F(1),sea&(finish<shore-.000001f));
        // The clipped ray carries its own lower pressure interval.
        // Never reconstruct through a ridge from the occluded ocean.
        auto higher=finish<trim;
        F level=mask(F(1),higher);
        shore=sel(higher,trim,shore);
        trim=sel(higher,ridge,trim);
        F u=dot(d,a),v=dot(d,b);
        for(int j=0;j<lanes;j++){
            if(support.v[j]<=0)continue;
            float az=std::atan2(v.v[j],u.v[j])*(angles/turn);
            if(az<0)az+=angles;
            if(az>=angles)az=0;
            int x=int(az),x1=x+1==angles?0:x+1;
            float t=y.v[j]+(y.v[j]>=0?base:base-1);
            int k=int(t),k1=k+1;
            if(y.v[j]<0&&k==base-1)k1=k;
            const auto& ll=need(air,x,k,local);
            const auto& lr=need(air,x1,k,local);
            const auto& hl=need(air,x,k1,local);
            const auto& hr=need(air,x1,k1,local);
            float wx=az-x,wy=t-k;
            auto sample=[&](int i){
                float lo=ll.c[i][lane(x,k)]*(1-wx)+lr.c[i][lane(x1,k)]*wx;
                float hi=hl.c[i][lane(x,k1)]*(1-wx)+hr.c[i][lane(x1,k1)]*wx;
                return lo*(1-wy)+hi*wy;
            };
            auto read=[&](Flux& f,int i){
                f.source.x.v[j]=sample(i);
                f.source.y.v[j]=sample(i+1);
                f.source.z.v[j]=sample(i+2);
                f.clear.v[j]=sample(i+3);
                f.moment.v[j]=center.v[j]*(1-f.clear.v[j])+half.v[j]*sample(i+4);
            };
            int index=clip.v[j]>0?5*int(level.v[j]):0;
            read(result,index);
            if(clip.v[j]>0)read(upper,index+5);
        }
        // Native land and foreground cuts keep their actual pressure
        // endpoint. Resolve the last interval in full where it affects
        // extinction. The thin alternative uses its two known transfers.
        auto near=(clip>0)&(support>0.f);
        if(any(near)){
            F t=sat((finish-trim)/hi(.000001f,shore-trim));
            F layer=hi(0,upper.clear-result.clear);
            F extinction=sat(layer/hi(.000001f,upper.clear));
            F w=t+t*(1-t)*extinction*(.50f+.238f*extinction);
            auto blend=[&](auto u,auto v){return sel(near,mix(u,v,w),v);};
            result={blend(upper.source,result.source),blend(upper.clear,result.clear),blend(upper.moment,result.moment)};
            F exact=mask(smooth(.001f,.018f,layer)*smooth(1.f,.986f,t),near);
            if(any(exact>0)){
                Flux q{V(0),F(1),F(0)};
                air.column(d,trim,sel(exact>0,finish,trim),pixel,q.source,q.clear,q.moment);
                auto combine=[&](auto x,auto y){return sel(exact>0,mix(x,y,exact),x);};
                result={combine(result.source,upper.source+q.source*upper.clear),
                        combine(result.clear,q.clear*upper.clear),
                        combine(result.moment,upper.moment+q.moment*upper.clear)};
            }
        }
        return support;
    }
};



// The pressure image of a spherical shell is independent of the pilot's
// lens direction, roll, foreground claims and cut. Match its origin,
// angular scale and physical clock. The speed enters only the aperture
// support rule. Keep at most four resident directions per process.
struct Receivers {
    struct Path {
        float x,y,z,pitch,altitude;
        double when,speed;
        bool operator==(const Path&)const=default;
        bool coincident(const Path& other)const{
            return x==other.x&&y==other.y&&z==other.z&&pitch==other.pitch&&altitude==other.altitude;
        }
        static Path key(const Camera& c){
            const auto v=c.motion();
            double q=double(v.x)*v.x+double(v.y)*v.y+double(v.z)*v.z;
            Vec p=c.nearBody==0?Vec{float(c.nearEye[0]),float(c.nearEye[1]),float(c.nearEye[2])}:
                Vec{c.pos.x-world[0].pos.x,c.pos.y-world[0].pos.y,c.pos.z-world[0].pos.z};
            return {p.x,p.y,p.z,c.tanHalf,Orbit::height(c),c.preciseTime(),q};
        }
    };
    struct Slot {
        Orbit observer;
        Path path{};
        unsigned idle=0;
        bool active=false;
    };
    static auto& rooms(){
        static Slot slots[4];
        return slots;
    }
    static void prepare(const Camera* c,int count){
        for(auto& room:rooms()){
            if(!room.active&&room.observer.sheet&&++room.idle>24)room=Slot{};
            room.active=false;
        }
        for(int i=0;i<count;i++){
            if(!Orbit::active(c[i]))continue;
            Path key=Path::key(c[i]);
            Slot* spare=nullptr;
            int best=-1;
            for(auto& room:rooms()){
                if(room.active){
                    if(room.path==key){spare=nullptr;break;}
                    continue;
                }
                int rank=room.path.coincident(key)?100:!room.observer.sheet?50:int(room.idle);
                if(rank>best){best=rank;spare=&room;}
            }
            if(!spare)continue;
            spare->path=key;
            spare->active=true;
            spare->idle=0;
            spare->observer.bind(c[i],true);
        }
    }
    static inline const Orbit* find(const Camera& c){
        if(c.w==1920&&c.h==1080){
            auto key=Path::key(c);
            for(const auto& room:rooms())if(room.active&&room.path==key)return &room.observer;
        }
        return nullptr;
    }
};
