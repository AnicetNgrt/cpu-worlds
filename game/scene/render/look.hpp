// Temporal quadrature of the distant gas transfer in the circular frame.
// Included inside Aurelia. Source, transmission and optical depth are from
// fresh solves at the two surrounding physical times. The slots are only
// a memo table. Neither scheduling nor the last frame affects the result.
#ifndef PERI_GAS_HZ
#define PERI_GAS_HZ 5
#endif
struct Angular {
    using D=ringsim::D;
    static constexpr int bins=32,rays=1920/lanes;
    // The overlap of two consecutive windows is one knot. Time offsets
    // are distributed among packets to avoid bursts at the knot cadence.
    static constexpr double hz=PERI_GAS_HZ,dt=1./hz;
    static constexpr double radius=25,height=.000094;
    static constexpr int nx=1920/lanes,ny=1080;
    struct Key {
        uint32_t version,elapsed,rate,tanHalf;
        int phase;
        bool operator==(const Key& q)const{
            return phase==q.phase&&version==q.version&&elapsed==q.elapsed&&rate==q.rate&&tanHalf==q.tanHalf;
        }
    };
    struct Slot {
        unsigned char lock=0,next=0;
        Key mode{};
        uint32_t previous=0;
        int index[2]{};
        double solar[2]{};
        Transfer values[2];
    };
    struct Pose {
        Vec at,forward,up,right;
        double time;
        int index;
    };
    struct Window {
        Pose knot[2];
        float f;
    };
    Slot* data=nullptr;
    int ways=1;
    static int capacity(){
        static const int n=[](){
            const char* text=std::getenv("PERI_RING_VIEWS");
            return text&&*text>='2'&&*text<='4'&&!text[1]?int(*text-'0'):1;
        }();
        return n;
    }
    // A native worker can see several different guided longitudes
    // between adjacent pressure knots. Retain the same two live knots
    // per longitude. A single longitude requires no extra storage.
    // The detector packet's first record owns the lock for all ways.
    Slot* reserve(Slot* first)const{
        auto same=[&](Slot* s){
            return key.phase==s->mode.phase&&key.tanHalf==s->mode.tanHalf;
        };
        if(!first||ways==1||!first->mode.version||same(first))return first;
        static std::unique_ptr<Slot[]> extra[nx*ny];
        auto& p=extra[first-data];
        if(!p){
            p.reset(new(std::nothrow) Slot[ways-1]);
            if(!p)return first;
        }
        for(int i=0;i<ways-1;i++){
            Slot* slot=p.get()+i;
            if(!slot->mode.version||same(slot))return slot;
        }
        const int i=first->next;
        first->next=(i+1==ways?0:i+1);
        return i==0?first:p.get()+i-1;
    }
    Key key{};
    Window table[bins];
    bool enabled=false;
    static unsigned word(float v){unsigned k;std::memcpy(&k,&v,4);return k;}
    static Slot* storage(){
        // No compulsory copy of the raster. The application still works
        // with no storage or an unavailable slot, at the same sample sites.
        static Slot s[nx*ny]{};
        return s;
    }
    void open(const Camera& c){
        const auto& f=atmosphere::fields[1];
        const double now=c.preciseTime();
        if(c.nearBody!=1||c.w!=1920||c.h!=1080||!f.valid()||!f.hasDecks()||f.inverse>.25f||
            !(now>=0.&&now*(hz*bins)<2147483647.-bins)||!f.active||!(f.inverse>.001f))return;
        const D p=ringsim::local(c),n=D(-.28,.94,.20).unit();
        const D basis=n.cp({0,1,0}).unit(),south=n.cp(basis);
        const double h=p.dp(n);
        if(std::abs(h-height)>1.e-9)return;
        const D a=p-n*h;
        if(std::abs(a.length()-radius)>2.e-8)return;
        static const bool match=[](){
            const char* text="1";
            return text&&*text=='1'&&!text[1];
        }();
        // The serialized local eye follows the material to the rounded
        // float clock. The camera axes still face the precise shutter.
        // Match Ring before checking them. Both frame weights are one at
        // this verified radius and height. Legacy packets have zero shift.
        const double turn=match?ringsim::omega(a.length())*(double(c.time)-now):0.;
        const D wire=a.unit();
        const D r=turn==0.?wire:wire*std::cos(turn)-n.cp(wire)*std::sin(turn);
        const D t=n.cp(r);
        const D heading=(t-r*.601-n*.162).unit();
        const D lateral=n.cp(heading).unit();
        const D upright=heading.cp(lateral);
        if((D(c.forward)-heading).length()>1.1e-5||(D(c.up)-upright).length()>1.1e-5||
           (D(c.right)-lateral).length()>1.1e-5)return;
        const double rate=ringsim::omega(radius)+.044*height/radius;
        // The guide has a small extra along-track drift beyond the
        // Keplerian wire rotation. Recover its launch longitude at the
        // same time as the corrected eye, including that drift.
        constexpr int subdivisions=1<<24;
        const double origin=std::atan2(r.dp(south),r.dp(basis))-rate*(match?now:double(c.time));
        const int phase=int(std::llround(origin*(subdivisions/ringsim::twoPi))&(subdivisions-1));
        key={f.active,word(f.start),word(f.inverse),word(c.tanHalf),phase};
        const double theta0=phase*(ringsim::twoPi/subdivisions);
        auto pose=[&](int i){
            const double time=i*(dt/bins);
            const double theta=theta0+rate*time;
            const D x=basis*std::cos(theta)+south*std::sin(theta);
            const D y=n.cp(x);
            const D forward=(y-x*.601-n*.162).unit();
            const D right=n.cp(forward).unit();
            return Pose{(x*radius+n*height).f(),forward.f(),forward.cp(right).f(),right.f(),time,i};
        };
        // One contiguous table of overlapping knot ranges per strip.
        const int k=int(std::floor(now*(hz*bins)));
        for(int i=0;i<bins;i++){
            int b=k-((k-i)&(bins-1));
            Window& w=table[i];
            w.knot[0]=pose(b);
            w.knot[1]=pose(b+bins);
            w.f=float((now*(hz*bins)-b)*(1./bins));
        }
        enabled=true;
        ways=capacity();
        data=storage();
    }
    static int bin(int x,int y){
        return ((x/16)*11+y*17+(y>>4)*3)&(bins-1);
    }
};
static inline Transfer compress(Transfer t){
    F shoulder=hi(0,maxComp(t.source)-.756f);
    t.source=t.source*((.756f+shoulder/(1+3.33f*shoulder))/(.756f+shoulder));
    return t;
}
inline Transfer available(V d,F w)const{
    V b(0);F z=100000;
    Transfer t{b,1,z};
    march<Outer>(d,w,b,z,&t,nullptr);
    return compress(t);
}
__attribute__((noinline)) Transfer angular(const Angular& sky,const Camera& cam,int x,int y,F u,V d,F w)const{
    using Slot=Angular::Slot;
    const auto& f=atmosphere::fields[1];
    const int bin=Angular::bin(x,y);
    const auto& window=sky.table[bin];
    // Taper acquisition across packets after a weather revision.
    if(cam.preciseTime()-f.start<(.42*bin/Angular::bins))return available(d,w);
    const V q=o-d*dot(d,o);
    F core=sq(R+bottom)-dot(q,q);
    F use=smooth(8.f,9.25f,core);
    if(!any(use>0))return available(d,w);
    // Always use the actual instant around an active 3D discharge.
    for(int k=0;k<arcs.count;k++){
        const Arc& event=arcs.items[k];
        const V v=event.at-o;
        F dist=len(v-d*dot(d,v));
        // The transferred contribution includes the halo in Pulse::begin,
        // which can extend well beyond the last emitting voxel.
        float reach=std::max(21.3f*event.cell,event.radius);
        float end=std::max(23.8f*event.cell,event.radius+2.5f*event.cell);
        use=use*smooth(reach,end,dist);
    }
    if(!any(use>0))return available(d,w);
    Slot* ptr=sky.data&&unsigned(x)<1920&&unsigned(y)<1080?sky.data+y*Angular::nx+x/lanes:nullptr;
    if(ptr&&__atomic_test_and_set(&ptr->lock,__ATOMIC_ACQUIRE))ptr=nullptr;
    Slot* const owner=ptr;
    ptr=sky.reserve(owner);
    if(ptr&&(!(ptr->mode==sky.key)||ptr->previous!=f.previousActive)){
        ptr->previous=f.previousActive;
        ptr->mode=sky.key;
        ptr->index[0]=ptr->index[1]=-1;
    }
    auto evaluate=[&](const Angular::Pose& p){
        int i=(p.index/Angular::bins)&1;
        // The orbital position and weather knot use simulation time.
        // Accelerating the sky can illuminate the same knot at a new
        // stellar epoch while both of those identities stay unchanged.
        const double solar=incidentDate(p.time);
        if(ptr&&ptr->index[i]==p.index&&ptr->solar[i]==solar)return ptr->values[i];
        const float s=cam.tanHalf/cam.h;
        const V row=V(p.forward)+V(p.up)*((cam.h-2*y-1)*s);
        const V dir=norm(row+V(p.right)*(u*s));
        const F width=2*s*dot(dir,V(p.forward));
        // Avoid touching the thread's current lightning channel graph.
        Aurelia gas(cam,false);
        gas.lightAtTime(p.time);
        gas.o=V(p.at);
        gas.travel=met::Transport(f,p.time);
        Transfer t=gas.available(dir,width);
        if(ptr){ptr->values[i]=t;ptr->solar[i]=solar;ptr->index[i]=p.index;}
        return t;
    };
    Transfer a=evaluate(window.knot[0]);
    Transfer b=evaluate(window.knot[1]);
    if(owner)__atomic_clear(&owner->lock,__ATOMIC_RELEASE);
    auto blend=[](Transfer p,Transfer q,F u){
        return Transfer{mix(p.source,q.source,u),mix(p.trans,q.trans,u),mix(p.depth,q.depth,u)};
    };
    Transfer t=blend(a,b,window.f);
    if(any(use<1)){
        const Transfer exact=available(d,w);
        const Transfer q=blend(exact,t,use);
        t={sel(use<1,q.source,t.source),sel(use<1,q.trans,t.trans),sel(use<1,q.depth,t.depth)};
    }
    return t;
}
