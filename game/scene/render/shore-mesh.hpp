#include "parts.hpp"
// Ray intersection with the resolved free surface. The chart uses
// the two absolute coordinates on the dominant planetary face, in SI.
// Vertices are fixed in the world. The observer only chooses a window.
// Cells carry the same wave train, shore response and reflected pressure
// as water shading. Optical facets below this grid stay in the BRDF.
struct ShorePatch {
    static constexpr int pitch=224,size=pitch*pitch,lanes=sizeof(F)/4;
    static constexpr float spacing=.75f,inner=30.f,outer=49.f;
    float x0=0,z0=0,altitude=0,upper=0,lower=0,fade=0,soaked=0;
    int a=0;
    alignas(64) float surface[size],depth[size],discharge[size],memory[size];
    // A swash stain remains fixed to the bed while foam moves with the flow.
    alignas(64) float wash[size];
    struct Cell {F base,seabed,rise,air;V slope;};
    static int policy(){
        static const int stage=[](){auto* s=std::getenv("PERI_WATER_CONTACT");return s?std::atoi(s):0;}();
        return stage;
    }
    inline V xyz(F u,F v,F w)const{
        return a==0?V(w,u,v):a==1?V(v,w,u):V(u,v,w);
    }
    inline F first(V q)const{return a==0?q.y:a==1?q.z:q.x;}
    inline F second(V q)const{return a==0?q.z:a==1?q.x:q.y;}
    inline F influence(V p)const{return fade*smooth(outer*outer,inner*inner,dot(p,p));}
    inline F line(V p)const{return soaked*smooth(79.f*79.f,69.f*69.f,dot(p,p));}
    static inline F fetch(const float* pointer,I index){
#ifdef __AVX512F__
        return _mm512_i32gather_ps(index,pointer,4);
#else
        return _mm512_i32gather_ps(pointer,index,4);
#endif
    }
    static inline F bilinear(const float* p,I idx,F u,F v){
        return mix(mix(fetch(p,idx),fetch(p+1,idx),u),mix(fetch(p+pitch,idx),fetch(p+pitch+1,idx),u),v);
    }
    struct Quad {
        F x,z,u,v;
        I index;
        Quad(F i,F j){
            x=floorF(i);z=floorF(j);
            u=i-x;v=j-z;
            index=toI(x+z*float(pitch));
        }
    };
    inline Quad locate(V p)const{
        F x=x0+first(p)*(1.f/spacing),z=z0+second(p)*(1.f/spacing);
        return Quad(lo(pitch-3.f,hi(1.f,x)),lo(pitch-3.f,hi(1.f,z)));
    }
    inline Cell sample(V p,V n)const{
        auto q=locate(p);
        auto get=[&](const float* b){return bilinear(b,q.index,q.u,q.v);};
        // Continuous projected slopes integrate adjacent cell normals.
        F u=(get(surface+1)-get(surface-1))*(.5f/spacing);
        F v=(get(surface+pitch)-get(surface-pitch))*(.5f/spacing);
        V slope=xyz(u,v,F(0));
        return {get(surface),get(depth),get(discharge),get(memory),slope-n*dot(n,slope)};
    }
    static float bed(const shoal::Response& q,float x,float y){
        int i=int(x),j=int(y);
        float u=x-i,v=y-j;
        auto at=q.depth512+j*shoal::pitch+i;
        float a=float(at[0])+(float(at[1])-float(at[0]))*u;
        float b=float(at[shoal::pitch])+(float(at[shoal::pitch+1])-float(at[shoal::pitch]))*u;
        return (a+(b-a)*v)*(1.f/512.f);
    }
    // Reconstruct retained air from earlier solutions, not the last
    // image. Each breaking front is sampled in upstream material space.
    // The shallow-water characteristic speed bounds the drift over the
    // integration window. Pressure drives entrainment only in wet cells.
    // One row j: each vertex takes the three lags in the same order as before and
    // touches only its own air and wash, so rows can be made in any order.
    inline void history(const Frame& f,const shoal::Response& chart,V n,float gust,int j){
        struct Ring {
            float seconds,weight;
            shoal::Clock phase;
        };
        std::array<Ring,3> past{};
        const float tau=std::clamp(.65f+.45f*gust+.16f*f.sea.weather.height,.8f,2.4f);
        const float upper[4]={0.f,.44f,1.18f,2.96f};
        for(int i=0;i<3;i++){
            Ring& r=past[i];
            r.seconds=.5f*(upper[i]+upper[i+1]);
            r.weight=float(std::exp(-upper[i]/tau)-std::exp(-upper[i+1]/tau));
            r.phase.at(f.sea.epoch-r.seconds,1.f);
        }
        // Estimate the signed current from surface slope and vertical speed.
        // Backtrace with a predictor on the preceding wave tangent.
        for(auto& lag:past){
            for(int i=0;i<pitch;i+=lanes){
                const int k=j*pitch+i;
                F column;std::memcpy(&column.v,depth+k,sizeof(F));
                F shallow=smooth(-.23f,.16f,column)*smooth(4.7f,1.07f,column);
                F strand=smooth(-1.34f,-.41f,column)*smooth(1.f,.23f,column);
                if(!any((shallow>0)|(strand>0)))continue;
                F x;
                for(int l=0;l<lanes;l++)x.v[l]=(float(i+l)-x0)*spacing;
                V p=xyz(x,(float(j)-z0)*spacing,0);
                auto sample=chart.sample(f,p,n,lag.phase);
                F speed=sample.velocity;
                F phase=sample.height;
                if(any(strand>0.f)){
                    // Evaluate the pressure on this grain, before the
                    // backtrace into the earlier parcel for suspended air.
                    auto v=breakAt(f,-column,sample,gust);
                    F prior;
                    std::memcpy(&prior.v,wash+k,sizeof(F));
                    // A sub-step expansion accounts for the upper end of
                    // the interval. Backwash drains down the local slope.
                    F rate=hi(0.f,-v.velocity);
                    F deposited=v.height+lo(.064f,lag.seconds*rate*.35f)-.041f*lag.seconds;
                    F next=prior+strand*hi(0.f,deposited-prior);
                    std::memcpy(wash+k,&next.v,sizeof(F));
                }
                if(!any(shallow>0))continue;
                F local=sqrtF(hi(.1f,9.81f*column));
                F q=lo(1.33f,hi(-1.33f,phase*(9.81f/local)));
                F m=sq(speed)+sq(local)*dot(sample.gradient,sample.gradient);
                V drift=sample.gradient*(q*lag.seconds*speed*local/hi(.003f,.5f*m));
                auto previous=chart.sample(f,p+drift,n,lag.phase);
                F charge=previous.height*1.41f/hi(.14f,.22f+.48f*column);
                F burst=smooth(.145f,.83f,charge)*smooth(-.038f,.347f,previous.velocity);
                F air;std::memcpy(&air.v,memory+k,sizeof(F));
                air=air+(1.f-air)*burst*lag.weight*shallow;
                std::memcpy(memory+k,&air.v,sizeof(F));
            }
        }
    }
    // Limit only the steepest unresolved gravity fronts. Each face
    // transfers the same amount in opposite directions and cannot drain
    // more than one quarter of its donor. Never push into a dry bank.
    static inline F exchange(F here,F other,F volume,F v){
        F delta=other-here;
        F amount=hi(0.f,absF(delta)-spacing*.393f);
        amount=lo(amount,sel(delta>0,v,volume));
        return mask(sel(delta>0,amount,-amount),lo(v,volume)>.006f);
    }
    inline void rollers(){
        alignas(64) static thread_local float next[size];
        auto load=[](const float* p){
            F v;std::memcpy(&v.v,p,sizeof(F));return v;
        };
        auto store=[](float* p,F v){std::memcpy(p,&v.v,sizeof(F));};
        for(int iter=0;iter<2;iter++){
            const float* current=iter?next:surface;
            float* dst=iter?surface:next;
            for(int k=0;k<size;k+=lanes){
                if(k<2*pitch||k>=size-2*pitch){
                    store(dst+k,load(current+k));continue;
                }
                F here=load(current+k),volume=hi(0.f,here+load(depth+k));
                auto flux=[&](int side){
                    F other=load(current+k+side),v=hi(0.f,other+load(depth+k+side));
                    F face=exchange(here,other,volume,v);
                    if(side==-1&&k%pitch==0)face.v[0]=0;
                    if(side==1&&(k+lanes)%pitch==0)face.v[lanes-1]=0;
                    if(side==-pitch&&k<3*pitch)return F(0);
                    if(side==pitch&&k>=size-3*pitch)return F(0);
                    return face;
                };
                F step=.248f*((flux(-1)+flux(1))+(flux(-pitch)+flux(pitch)));
                store(dst+k,here+step);
                if(any(absF(step)>.0005f)){
                    F air=load(memory+k);
                    store(memory+k,air+(1.f-air)*smooth(.006f,.109f,absF(step)));
                }
            }
        }
    }
    // Resolve the same gravity-wave, shallow-water and reflected
    // pressure at a fixed vertex for a scene and a hull's waterline.
    struct Knot { F rise,rate,air; };
    static inline float amplitude(const Frame& f){
        const auto& weather=f.sea.weather;
        const float local=std::sqrt(std::max(.0f,weather.local));
        return std::clamp(.27f+.311f*weather.height+.42f*local,.26f,1.58f);
    }
    static inline Knot knot(const Frame& f,const shoal::Response* chart,V p,V n,F column,
                            float gust,float energy,float altitude){
        F local=runout(f,-column,F(.071f));
        Anchorage wall;
        if(f.boundary)wall=f.boundary.sample(f.boundary.data,p*1.000779f-n*altitude,F(.138f));
        // This fixed vertical sample has zero projected tangent.
        // Each cubic corner derivative is bounded by 1.5 times the
        // full [-1,1] range. Two refractive charts bend each carrier.
        // Even counting all six axes coherently, its entire footprint
        // is on the unit plateau. Without a wall the grid uses only
        // height and horizontal drift. All image waves keep full slopes.
        constexpr float cell=.083f;
        static_assert([]{
            using R=swellfield::Refraction;
            auto size2=[](Vec q){return q.x*q.x+q.y*q.y+q.z*q.z;};
            for(auto q:swellfield::modes)
                if(size2(q.axis)>1.01f||q.frequency*q.frequency>.032f*.032f)return false;
            for(auto q:R::patches){
                const auto& c=projectionTable[0][q.layer];
                for(auto axis:{c.u,c.v,c.w})if(size2(axis)>.0075f*.0075f)return false;
                if(q.gain*q.gain>.75f*.75f)return false;
            }
            for(float q:R::u)if(q*q>1.f)return false;
            for(float q:R::v)if(q*q>1.f)return false;
            float bound=cell*(.032f*1.01f+6.f*3.01f*.0075f*(2.f*.75f));
            return bound*bound<.0047f;
        }());
        auto front=f.boundary?oceanTrain(f,-n,n,p,cell,1.f,-column,&wall):
            swellTrain<false,false,true>(f,-n,n,p,cell,1.f,-column,nullptr);
        F rise=front.height;
        F rate=0,crest=0;
        if(any(local>0)){
            auto surfWave=surf(f,chart,p,n,-column,V(0),true);
            rise=rise+local*surfWave.height;
            rate=local*surfWave.velocity;
            crest=sat(local*rise/hi(.12f,.58f*column+.18f));
        }
        // The first short wind-sea octaves remain geometrically
        // resolvable. Reflect at the same abutments as the swell.
        F ripples=0,flux=0;
        V parcel=p+front.drift;
        if(any(column>-.01f))for(int m=0;m<6;m++){
            const auto& q=seaModes[m];V axis(q.axis);
            F arg=phase(f,m,parcel);
            F value=sinus(.25f-absF(arg));
            F speed=sinus(arg);
            if(f.boundary&&any(wall.coupling>0)){
                F theta=frac(arg+.5f-wall.range*(2.f*q.frequency)*dot(axis,wall.out))-.5f;
                F reflected=wall.coupling*smooth(7.f,.1f,wall.range);
                value=value+reflected*sinus(.25f-absF(theta));
                speed=speed+reflected*sinus(theta);
            }
            ripples=ripples+value*q.height;
            flux=flux+speed*float(shoal::tau*q.rate*q.height);
        }
        F reach=smooth(-.01f,.65f,column);
        F wind=energy*(.3f+.55f*gust)*reach*sqrtF(.108f+.892f*wall.action);
        rise=rise+ripples*wind+wall.wake;
        rate=rate+wall.force;
        rate=rate+flux*wind;
        F air=sat(smooth(.12f,.71f,crest)*smooth(.016f,.49f,rate)
            +wall.coupling*smooth(1.48f,.04f,wall.range)*smooth(.05f,.53f,absF(rate)+absF(front.tilt)));
        return {rise,rate,air};
    }
    static float freeSurface(const Frame& f){
        // The pressure atlas uses geographic Y for its latitude rows.
        // On a seasonal world the spin axis is tilted relative to Y.
        // Keep the liquid mechanics beneath the pack. The thermal
        // contact then raises only the ice supported at this date.
        if(biosphere::seasonal())return 1.f;
        return shoal::ramp((.97f-std::abs(f.up.y))*(1.f/.164f));
    }
    static float surfaceWeight(const Frame& f,double seam){
        const float water=freeSurface(f);
        const float exposed=shoal::ramp((47.f-(f.level+f.raw-7790.f))*(1.f/19.f));
        return shoal::ramp(float((seam-125.)*.004))*water*exposed;
    }
    // The sheet is made by every thread that asks for it. Rows are handed out;
    // what joins them stays one thread's work. Each thread brings its own frame
    // and boundary for the same key, never those of another call.
    float chartU=0,chartV=0;
    int border=0;
    struct Crew {
        std::mutex guard;
        std::condition_variable moved;
        std::atomic<bool> ready{false};
        // 0 open, 1 rows, 2 rollers, 3 rows of retained air, 4 close, 5 done
        int stage=0,next=0,left=0;
        bool busy=false,failed=false;
        float peak[pitch],trough[pitch];
    };
    ShorePatch(){}      // no zeroing: open() and the rows write every vertex
    void open(const Frame& f,const shoal::Response* chart){
        a=f.chart.face/2;
        auto coord=[&](int side){
            return shoal::Key::axis(f.chart.base,side)+shoal::Key::axis(f.chart.rest,side);
        };
        const double eyeX=coord((a+1)%3),eyeZ=coord((a+2)%3);
        double startX=std::floor(eyeX/spacing)*spacing-(pitch/2)*spacing;
        double startZ=std::floor(eyeZ/spacing)*spacing-(pitch/2)*spacing;
        x0=float((eyeX-startX)/spacing);z0=float((eyeZ-startZ)/spacing);
        altitude=f.altitude-7790.f;
        fade=shoal::ramp((36.f-altitude)*(1.f/15.f))*shoal::ramp((altitude-.31f)*3.f);
        // No switchover between the two cube faces on a shared edge.
        double seam=std::abs(coord(a))-std::max(std::abs(eyeX),std::abs(eyeZ));
        soaked=shoal::ramp((88.f-altitude)*(1.f/22.f))*shoal::ramp((altitude-.31f)*3.f);
        const float support=surfaceWeight(f,seam);
        soaked*=support;
        fade*=support;
        if(chart){
            chartU=float((startX-chart->key.i*double(shoal::origin))/shoal::dx+shoal::pitch/2);
            chartV=float((startZ-chart->key.j*double(shoal::origin))/shoal::dx+shoal::pitch/2);
        }else std::fill_n(depth,size,std::clamp(-(f.level-7790.f+f.raw),-60.f,60.f));
        // Exposed ocean needs geometric support only. Keep the larger
        // swash apron on land-water transitions and omit it offshore.
        border=chart?0:32;
        if(border){
            soaked=0.f;
            std::fill_n(surface,size,0.f);
            std::fill_n(discharge,size,0.f);
            std::fill_n(memory,size,0.f);
        }
    }
    void row(const Frame& f,const shoal::Response* chart,int j,float& most,float& least){
        if(chart){
            const float cu=chartU,cv=chartV;
            for(int i=0;i<pitch;i++)
                depth[j*pitch+i]=bed(*chart,cu+i*spacing/shoal::dx,cv+j*spacing/shoal::dx);
        }
        most=-1.e9f;least=1.e9f;
        if(j<border||j>=pitch-border)return;
        const V n(f.up);
        F nu=first(n),nv=second(n);
        float inv=-1.f/float(shoal::Key::axis(f.up,a));
        const float energy=amplitude(f);
        const float gust=f.wind?std::clamp(f.wind->gain,.45f,1.71f):1.f;
        F peak(-1.e9f),trough(1.e9f);
        for(int i=border;i<pitch-border;i+=lanes){
            F x;
            for(int k=0;k<lanes;k++)x.v[k]=(float(i+k)-x0)*spacing;
            F z=(float(j)-z0)*spacing;
            F w=(nu*x+nv*z)*inv;
            // Rationalized curvature of the projection onto the sphere.
            w=w+inv*(sq(x)+sq(z)+sq(w))*(.5f/1.e7f);
            V p=xyz(x,z,w);
            int k=j*pitch+i;
            F column;std::memcpy(&column.v,depth+k,sizeof(F));
            // Beyond the marine sill, wind waves and water motion
            // have zero support. Preserve the later pore calculation.
            if(!f.boundary&&!any(column>-.659f)){
                F zero(0);
                std::memcpy(surface+k,&zero.v,sizeof(F));
                std::memcpy(discharge+k,&zero.v,sizeof(F));
                std::memcpy(memory+k,&zero.v,sizeof(F));
                peak=hi(peak,zero);trough=lo(trough,zero);
                continue;
            }
            auto water=knot(f,chart,p,n,column,gust,energy,altitude);
            F rise=water.rise,rate=water.rate,air=water.air;
            peak=hi(peak,rise);trough=lo(trough,rise);
            std::memcpy(surface+k,&rise.v,sizeof(F));
            std::memcpy(discharge+k,&rate.v,sizeof(F));
            std::memcpy(memory+k,&air.v,sizeof(F));
        }
        for(int i=0;i<lanes;i++){
            most=std::max(most,peak.v[i]);least=std::min(least,trough.v[i]);
        }
    }
    void join(const Crew& crew){
        for(int j=0;j<pitch;j++){upper=std::max(upper,crew.peak[j]);lower=std::min(lower,crew.trough[j]);}
        if(policy()&32)rollers();
        std::copy_n(surface,size,wash);
    }
    void close(){
        upper+=.002f;lower-=.002f;
        // A remote crest above eye level must not suppress the whole
        // sea. Fade only on actual submergence at the observer.
        const auto localCell=locate(V(0));
        F localWater=bilinear(surface,localCell.index,localCell.u,localCell.v);
        soaked*=shoal::ramp((altitude-localWater.v[0]-.024f)*7.5f);
        fade*=shoal::ramp((altitude-localWater.v[0]-.024f)*7.5f);
    }
    // Returns true when the whole sheet is there. Nobody holds the guard while working.
    // An exception leaves with the thread it met. The others get false and begin a new sheet.
    IN_WATER bool help(const Frame& f,const shoal::Response* chart,Crew& crew)
#ifdef PART_WATER
    {
        if(crew.ready.load(std::memory_order_acquire))return true;
        constexpr int bundle=4;
        std::unique_lock<std::mutex> lock(crew.guard);
        auto fail=[&]{lock.lock();crew.failed=true;crew.moved.notify_all();};
        while(crew.stage<5){
            if(crew.failed)return false;
            const int stage=crew.stage;
            if(stage==1||stage==3){
                if(crew.next<pitch){
                    const int from=crew.next,end=std::min(pitch,from+bundle);
                    crew.next=end;
                    lock.unlock();
                    try{
                        if(stage==1)for(int j=from;j<end;j++)row(f,chart,j,crew.peak[j],crew.trough[j]);
                        else{
                            const V n(f.up);
                            const float gust=f.wind?std::clamp(f.wind->gain,.45f,1.71f):1.f;
                            for(int j=from;j<end;j++)history(f,*chart,n,gust,j);
                        }
                    }catch(...){fail();throw;}
                    lock.lock();
                    if(!(crew.left-=end-from)){++crew.stage;crew.moved.notify_all();}
                    continue;
                }
            }else if(!crew.busy){
                crew.busy=true;
                lock.unlock();
                try{
                    if(stage==0)open(f,chart);
                    else if(stage==2)join(crew);
                    else close();
                }catch(...){fail();throw;}
                lock.lock();
                crew.busy=false;crew.next=0;crew.left=pitch;
                // Retained air belongs to the breakers near a surveyed shore.
                crew.stage=stage==2&&!((policy()&32)&&chart)?4:stage+1;
                if(crew.stage==5)crew.ready.store(true,std::memory_order_release);
                crew.moved.notify_all();
                continue;
            }
            crew.moved.wait(lock);
        }
        return true;
    }
#else
    ;
#endif
    // Enter at the highest possible crest. Traverse only the projected
    // cells on the ray. Within a bilinear cell the clearance is exactly
    // quadratic in distance, including the curvature of this planet.
    template<bool relative=false>
    inline F firstContact(V d,V up,F limit,V offset=V(0),F height=0)const{
        F altitude=this->altitude;
        F x0=this->x0,z0=this->z0;
        if constexpr(relative){
            altitude=height;
            x0=x0+first(offset)*(1.f/spacing);
            z0=z0+second(offset)*(1.f/spacing);
        }
        F nv=-dot(d,up);
        V delta=(d+up*nv)*(.99922160f/spacing);
        F u=first(delta),v=second(delta);
        F invU=1.f/hi(.000001f,absF(u)),invV=1.f/hi(.000001f,absF(v));
        F start=hi(0.f,(altitude-upper)/hi(nv,.0001f));
        F stop=lo(limit,(altitude-lower)/hi(nv,.0001f));
        F curve=(1.f-sq(nv))*(.5f/10007790.f);
        F far=128.f,best=far;
        auto active=(nv>.0001f)&(start<stop);
        if(!any(active))return best;
        F t=sel(active,start,F(0));
        F x=x0+t*u,z=z0+t*v;
        F i=floorF(x),j=floorF(z);
        F signU=sel(u>0,F(1),F(-1)),signV=sel(v>0,F(1),F(-1));
        F nextU=t+sel(u>0,1.f-(x-i),x-i)*invU;
        F nextV=t+sel(v>0,1.f-(z-j),z-j)*invV;
        // A ray within 49m crosses < 94 lattice faces. Bounds are
        // rechecked at each advance, including inactive SIMD lanes.
        for(int iter=0;iter<100;iter++){
            auto live=active&(i>-.5f)&(j>-.5f)&(i<float(pitch-1))&(j<float(pitch-1));
            if(!any(live))break;
            I idx=toI(mask(i+j*float(pitch),live));
            F h=fetch(surface,idx),b=fetch(surface+1,idx),c=fetch(surface+pitch,idx);
            F l=fetch(surface+pitch+1,idx);
            F bx=b-h,bz=c-h,cross=(l-b)-bz;
            F du=x0+t*u-i,dv=z0+t*v-j;
            F A=curve-u*v*cross;
            F B=(2.f*curve*t-nv)-(u*(bx+cross*dv)+v*(bz+cross*du));
            F C=(altitude+t*(curve*t-nv))-((h+bx*du)+(bz+cross*du)*dv);
            F end=lo(lo(nextU,nextV),stop);
            F length=end-t;
            F value=C+length*(B+A*length);
            F determinant=sq(B)-4.f*(A*C);
            auto bowl=(B<0.f)&(2.f*A*length>-B)&(determinant>0.f);
            auto crossing=live&((C<.0000001f)|(value<.0000001f)|bowl);
            if(any(crossing)){
                F step=lo(length,hi(0.f,2.f*C/hi(.0000001f,sqrtF(determinant)-B)));
                best=sel(crossing,t+step,best);
            }
            active=live&(best>limit)&(end<stop);
            if(!any(active))break;
            auto edge=nextU<nextV;
            i=sel(edge,i+signU,i);j=sel(edge,j,j+signV);
            nextU=sel(edge,nextU+invU,nextU);nextV=sel(edge,nextV,nextV+invV);
            t=end;
        }
        return best;
    }
    template<class Predictor>
    inline void contact(const Frame& f,V d,Intersection& hit,const Intersection& flat,Predictor&& predict)const{
        if(!(fade>0.f))return predict();
        F distance=flat.t*1.e6f;
        F channel=shoal::channel(f,flat.field);
        F original=f.level-7790.f+flat.field.raw-channel;
        F cone=distance*f.projection*(1.f/2.52f);
        auto allow=(flat.coverage>0.f)&(original<.68f)&(flat.field.lake<.1f)&(cone<.23f);
        V up(f.up);
        F nv=-dot(d,up);
        if(!any(allow&(nv*outer>altitude-upper)))return predict();
        F limit=mask(F(outer),allow);
        F first=firstContact(d,up,limit);
        auto found=allow&(first<limit);
        if(!any(found))return predict();
        F actual=sel(found,first,F(0));
        V p=(d+up*nv)*(actual*.99922160f);
        auto q=locate(p);
        F surfaceH=bilinear(surface,q.index,q.u,q.v);
        F bedH=-bilinear(depth,q.index,q.u,q.v);
        // Keep sub-grid cross-shore detail on the true terrain, with a
        // horizon-independent sounding for large lateral ray movements.
        F slip=actual-distance;
        F estimate=original+dot(flat.field.bedGradient,p-flat.dp);
        F offshore=smooth(2.f,6.f,-original);
        F ground=mix(estimate,mix(bedH,original,offshore),smooth(.43f,2.1f,absF(slip)));
        F wall=smooth(-.015f,.074f,surfaceH-ground);
        F present=mask(fade*smooth(outer,inner,actual)*wall*smooth(.23f,.092f,cone),found);
        // The implicit wave predictor is needed only where the resolved
        // contact is absent or evolving smoothly into the remote surface.
        // Keep the 100%-resolved path independent of packet neighbours.
        if(any(present<1.f))predict();
        F reached=sel(present<1.f,mix(hit.t*1.e6f,actual,present),actual);
        V target=sel(present<1.f,mix(hit.dp,p,present),p);
        // The visibility test used the channel floor. Restore the
        // pressure datum before later calls recover its cross section.
        F bed=(ground+channel)-(f.level-7790.f);
        F raw=sel(present<1.f,mix(hit.field.raw,bed,present),bed);
        hit.t=sel(present>0.f,reached*1.e-6f,hit.t);
        hit.dp=sel(present>0.f,target,hit.dp);
        hit.field.raw=sel(present>0.f,raw,hit.field.raw);
        hit.up=sel(present>0.f,norm(up+target*1.e-7f),hit.up);
    }
    static std::shared_ptr<const ShorePatch> get(const Camera& c,const Frame& f,const Horizon& h,
                                                 const std::shared_ptr<const void>& harbor={}){
        if(!(policy()&1)||c.nearBody!=0||!f.chart.active||!f.sea.weather.active||
            f.altitude<7790.31f||f.altitude>=(h.breakers&&(policy()&32)?7878.f:7826.f)||!freeSurface(f)||
            f.lakeStage>0.f||f.level+f.raw>=7837.f)return {};
        struct Making {ShorePatch sheet;Crew crew;Making(){}};
        struct Entry {
            std::array<double,3> eye{};double t=0.;
            float height=0,local=0;
            bool quay=false;
            std::shared_ptr<Making> state;
            // A reissued exposure can have a different departure knot
            // or atmosphere. A weak owner disambiguates reused addresses
            // without retaining a district's geometry on a worker.
            std::weak_ptr<const void> vessel;
            float wind=0;
            std::array<unsigned char,sizeof(f.sea.weather.waves)> incident{};
        };
        static_assert(sizeof(swellfield::Spectrum::Line)==5*sizeof(float));
        const auto wind=f.wind?std::clamp(f.wind->gain,.45f,1.71f):1.f;
        auto reuse=[&](const Entry& q){
            return q.state&&q.t==c.preciseTime()&&q.height==f.sea.weather.height&&q.local==f.sea.weather.local&&
                q.quay==bool(f.boundary)&&q.eye[0]==c.nearEye[0]&&q.eye[1]==c.nearEye[1]&&q.eye[2]==c.nearEye[2]&&
                q.wind==wind&&!q.vessel.owner_before(harbor)&&!harbor.owner_before(q.vessel)&&
                !std::memcmp(q.incident.data(),f.sea.weather.waves,q.incident.size());
        };
        static thread_local Entry last;
        if(!reuse(last)){
            static Entry frames[8];
            static std::mutex guard;
            static unsigned cursor=0;
            Entry mine,old;                 // old: its memory goes back outside the lock
            for(;;){
                mine=Entry{};
                {
                std::lock_guard<std::mutex> hold(guard);
                for(const auto& e:frames)if(reuse(e)){mine=e;break;}
                if(!mine.state){
                    mine={{c.nearEye[0],c.nearEye[1],c.nearEye[2]},c.preciseTime(),f.sea.weather.height,f.sea.weather.local,bool(f.boundary),std::make_shared<Making>()};
                    mine.vessel=harbor;
                    mine.wind=wind;
                    std::memcpy(mine.incident.data(),f.sea.weather.waves,mine.incident.size());
                    auto& place=frames[(cursor++)%8];
                    old=std::move(place);place=mine;
                }
            }
                auto drop=[&]{std::lock_guard<std::mutex> hold(guard);for(auto& e:frames)if(e.state==mine.state)e.state.reset();};
                try{if(mine.state->sheet.help(f,h.breakers.get(),mine.state->crew))break;}
                catch(...){drop();throw;}
                drop();
            }
            last=std::move(mine);
        }
        return {last.state,&last.state->sheet};
    }
};
