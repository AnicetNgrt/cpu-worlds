// Included in Aurelia. Integrate the shared photon estimate on the camera
// ray inside the cloud volume. No analytic glow is painted on the image.
#include "stroke.hpp"
struct Arc {
    V at;
    float power;
    const unsigned char* voxels;
    float cell;
    const Channel* graph;
    float escape,radius,albedo;
    float first,last;
    unsigned stamp;
    template<int n> inline F level(V local,const unsigned char* src)const{
        auto axis=[](F p){
            const F u=lo(n-1,hi(0,p*float(n/24.)+.5f*(n-1)));
            F x=lo(n-2,floorF(u));
            return std::pair<I,F>(toI(x),u-x);
        };
        const auto u=axis(local.x),v=axis(local.y),w=axis(local.z);
        const I x=u.first,y=v.first,z=w.first;
        const F a=u.second,b=v.second,c=w.second;
        const I address=addi(x,addi(muli(y,n),muli(z,n*n)));
        auto row=[&](int offset){
            const I k=addi(address,ivec(offset));
#if defined(__AVX512F__)
            I pair=_mm512_i32gather_epi32(k,src,1);
#else
            I pair=_mm512_i32gather_epi32(reinterpret_cast<const int*>(src),k,1);
#endif
            const F left=toF(pair&ivec(255)),right=toF(shr(pair,8)&ivec(255));
            return mix(sq(left),sq(right),a);
        };
        return mix(mix(row(0),row(n),b),mix(row(n*n),row(n*n+n),b),c);
    }
    inline F sample(V p,F width)const{
        const V q=(p-at)*(1.f/cell);
        const F radius=hi(absF(q.x),hi(absF(q.y),absF(q.z)));
        if(!any(radius<12.f))return 0;
        const F cone=width*(1.f/cell);
        const F mid=smooth(.74f,1.9f,cone),far=smooth(1.9f,3.8f,cone);
        F v=0;
        if(any(mid<1))v=level<24>(q,voxels)*(1-mid);
        if(any((mid>0)&(far<1)))v=v+level<12>(q,voxels+24*24*24)*(mid-far);
        if(any(far>0))v=v+level<6>(q,voxels+24*24*24+12*12*12)*far;
        return v*smooth(12.f,10.5f,radius)*smooth(9.f,4.2f,cone)*(power*(28.5f/65025.f));
    }
};
static bool storeFlashes(){
    static constexpr bool active=false;
    return active;
}
static bool stagger(){
    static constexpr bool active=false;
    return active;
}
struct Arcs {
    static_assert(atmosphere::sparks<=32);
    Arc items[3*atmosphere::sparkLanes];
    int count=0;
    unsigned signature=0;
    int total=0,volume=0;
    Arcs()=default;
    const Arcs& support(double time,int rate,Arcs& selected,float exposure=0)const{
        if(!total)return *this;
        const auto& f=atmosphere::fields[1];
        const float u=f.preciseFraction(time)*atmosphere::sparkGroups;
        // Preserve the guard for legacy cameras without a split timestamp.
        const float half=(exposure>0?exposure:(.5f/rate+.0157f))*f.inverse*atmosphere::sparkGroups;
        for(int j=0;j<total;++j){
            const auto& a=items[j];
            if(!(a.power>0.f||((a.first<u+half)&&(a.last>u-half))))continue;
            if(selected.count==atmosphere::sparkLanes)return *this;
            auto& out=selected.items[selected.count++];
            out=a;
            selected.signature|=a.stamp;
        }
        // Keep the basis in stable chronological order from either
        // side of the shared pressure epoch.
        if(selected.count>1&&selected.items[0].stamp>selected.items[selected.count-1].stamp){
            for(int j=1;j<selected.count;j++){
                for(int k=j;k>0&&selected.items[k-1].stamp>selected.items[k].stamp;k--)
                    std::swap(selected.items[k-1],selected.items[k]);
            }
        }
        return selected;
    }
    explicit Arcs(const Camera& c,bool strikes=true){
        if(!strikes)return;
        const auto& f=atmosphere::fields[1];
        if(!f.hasFlashes())return;
        const float u=f.preciseFraction(c.preciseTime())*atmosphere::sparkGroups;
        if(!(u>0&&u<atmosphere::sparkGroups))return;
        auto gather=[&](int group){
        for(int j=0;j<atmosphere::sparkLanes;j++){
            auto p=f.current.data()+atmosphere::extended+atmosphere::glowWords*(group*atmosphere::sparkLanes+j);
            atmosphere::Flash flash;
            std::memcpy(&flash,p,sizeof(flash));
            if(!(flash.power>0&&flash.power<=2.f&&flash.width>.006f&&flash.width<.024f))continue;
            const float t=u-group-.16f*flash.delay;
            // Deliberately lengthen the pulse in presentation time. The
            // source and its first derivative vanish at both epoch edges.
            auto ramp=[](float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);};
            const float strength=ramp(t/.158f)*ramp((.81f-t)/.632f);
            // Keep each lane's transfer throughout its event group,
            // including the short intervals before ignition and after
            // decay. Changing power must never move a response slot.
            if(strength>0.f||storeFlashes()){
                auto& event=items[count++];
                event.first=group+.16f*flash.delay;
                event.last=event.first+.81f;
                event.stamp=1u<<(group*atmosphere::sparkLanes+j);
                signature|=event.stamp;
                event.at=V(flash.x,flash.y,flash.z);
                event.power=flash.power*strength;
                event.voxels=reinterpret_cast<const unsigned char*>(p+16);
                event.cell=flash.width;
                // The solver measures the fraction of Monte Carlo paths
                // which exit the local photon box. Redistribute only this
                // part of the energy into the surrounding pressure field.
                float leak=std::clamp(flash.escape,0.f,1.f);
                event.escape=ephemeris::enabled()?leak*event.power*0.04100000f:0.f;
                event.albedo=ephemeris::enabled()?leak*0.041f:0;
                event.radius=event.albedo>0?0.31900000f+0.32700000f*leak:0.f;
                event.graph=Channel::fetch(p+atmosphere::channelStart,group*atmosphere::sparkLanes+j);
            }
        }
        };
        int group=int(u);
        gather(group);
        total=volume=count;
        if(!storeFlashes()||!stagger()||f.inverse>.2f)return;
        // Pressure intervals are staggered in world direction. A knot
        // may see the tail of one group and the first channels of the
        // next. Prepare both for the small overlap, never two solves.
        const float phase=u-group;
        int other=group+(phase<.5f?-1:1);
        const int before=count;
        const unsigned mask=signature;
        const bool extended=Slab::eligible(c);
        if(unsigned(other)<atmosphere::sparkGroups&&(extended||std::min(phase,1-phase)<=.32f)){
            gather(other);
            if(std::min(phase,1-phase)<=.32f)total=count;
        }
        // The slowest transport knot spans less than one charge
        // interval. Retain its complete neighbours so that a new
        // interval cannot invalidate all projected pressure packets.
        const int opposite=group+(group-other);
        if(extended&&unsigned(opposite)<atmosphere::sparkGroups)gather(opposite);
        volume=count;
        count=before;
        signature=mask;
    }
};
// Source factors of a linear participating medium. The camera, gas
// and projected channels are fixed for the duration of a pressure knot.
// Each pulse has its own continuous emitted power within that interval.
struct Responses {
    F glow[atmosphere::sparkLanes],scatter[atmosphere::sparkLanes],wire[atmosphere::sparkLanes];
    void clear(){
        for(int i=0;i<atmosphere::sparkLanes;i++)glow[i]=scatter[i]=wire[i]=0.f;
    }
    V light(const Arcs& arcs)const{
        F a=0,b=0,c=0;
        for(int i=0;i<arcs.count;i++){
            const float p=arcs.items[i].power;
            a=a+glow[i]*p;b=b+scatter[i]*p;c=c+wire[i]*p;
        }
        return V(.83f,.864f,1.0f)*a+V(.709f,.861f,1.11f)*b+V(.948f,.932f,1.f)*c;
    }
};
Responses* response=nullptr;
struct Crossing {
    const Arc* light;
    F start,end;
    int index,first,limit;
};
struct Pulse {
    int count=0;
    Crossing crossed[atmosphere::sparkLanes];
    Strokes leaders;
    inline void begin(const Arcs& arcs,V o,V d,F start,F end,F pixel,bool front){
        for(int k=0;k<arcs.count;k++){
            const Arc& a=arcs.items[k];
            if(!(a.power>0))continue;
            const V q=a.at-o;
            const F t=dot(q,d);
            const V nearest=q-d*t;
            F disc=sq(std::max(a.cell*21.05f,a.radius))-dot(nearest,nearest);
            if(!any(disc>0))continue;
            const F l=sqrtF(hi(0,disc));
            const F low=hi(start,t-l),high=lo(end,t+l);
            if(any(low<high)){
                auto& crossing=crossed[count++];
                crossing={&a,low,high,k,leaders.count,leaders.count};
                // All endpoints lie inside a 56 km sphere. This test
                // includes room for the widest supported reconstruction.
                F reach=front?lo(high,start+.0101f):high;
                if(any((dot(nearest,nearest)<.076f*.076f)&(t+.076f>low)&(t-.076f<reach)))
                    leaders.connect(*a.graph,q,d,t,pixel,low,reach,a.power);
                crossing.limit=leaders.count;
            }
        }
    }
    inline F conduct(F low,F end,F opacity,F remain,Responses* separate)const{
        if(!separate)return leaders.within(low,end,opacity,remain);
        for(int k=0;k<count;k++){
            const auto& v=crossed[k];
            if(v.limit>v.first){
                F q=leaders.within(low,end,opacity,remain,v.first,v.limit);
                separate->wire[v.index]=separate->wire[v.index]+q;
            }
        }
        return 0.f;
    }
    inline V light(V p,F t,F width,F pathLength,V d,F opacity,F intercepted,Responses* separate)const{
        F diffuse=0;
        F emission=0;
        for(int k=0;k<count;k++){
            const auto& v=crossed[k];
            auto inside=(t>v.start)&(t<v.end)&(pathLength>0);
            if(!any(inside))continue;
            F glow=mask(v.light->sample(p,width),inside);
            if(separate)separate->glow[v.index]=separate->glow[v.index]+glow*pathLength;
            else emission=emission+glow;
            const auto& arc=*v.light;
            if(arc.escape>0){
                // Reproject escaping energy as a diffuse surface source.
                // An isotropic shell has a constant interior irradiance.
                // It cannot cast the six faces of the solver's box into
                // the clouds in front of the lightning channel.
                V q=arc.at-p;
                F distance2=dot(q,q);
                F edge=sat(1.f-distance2*(1.f/sq(arc.radius)));
                if(!any((edge>0)&inside))continue;
                // Match the radius to the 10.5-cell inner edge of the
                // MC taper. Its dipole tends to zero at the centre.
                const float source2=110.250000f*arc.cell*arc.cell;
                F x=distance2-source2;
                F soft=.5f*(distance2+source2+sqrtF(sq(x)+sq(0.950000f*source2)));
                F range=sqrtF(soft);
                F mu=dot(q,d)/range;
                F lobe=.528f+.422f/(1.16f-.784f*mu*0.930000f);
                F outside=0.760000f+0.240000f*smooth(0.f,source2*2.7f,distance2);
                // The angular lobe, the field's scattering coefficient
                // and the segment's intercepted energy now share the
                // same effective source range at every viewing angle.
                F escape=transmit((.39f+.176f*opacity)*range);
                // One global power calibration for the new return path.
                F intensity=(arc.escape*.708f*lobe*escape*sq(edge))/(.0098f+soft);
                F scatter=mask(intercepted*outside*intensity,inside);
                if(separate)separate->scatter[v.index]=separate->scatter[v.index]+scatter;
                else diffuse=diffuse+scatter;
            }
        }
        // Cool light from the discharge undergoes the same camera
        // extinction as the sun and diffuse sky on this exact segment.
        return V(.83f,.864f,1.0f)*(pathLength*emission)+V(.709f,.861f,1.11f)*diffuse;
    }
};
Arcs arcs;
