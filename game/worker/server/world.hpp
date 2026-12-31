// What the gateway says about the world: weather, wind, rain, cable, moving stones, sliding ice, traffic. In order, on the TLS connection.
// A message waits until the crew changes to a picture that needs it. So all pieces of a picture show one state, whichever VM draws them.
#pragma once
namespace world_line {
constexpr uint32_t magic=0x31524850; // PHR1, little endian
constexpr uint32_t field=0x344c4341, dealer=0x4c414544; // ACL4: a weather file becomes valid. DEAL: where the pieces are given out
struct Cmd {uint32_t magic,id,cams,tiles,quality,grain;}; // tiles: bytes that follow
static_assert(sizeof(Cmd)==24);
struct Event {Cmd q;Bytes body;Clock::time_point came;};

static bool receive(SSL* s,void* p,int n){
    auto* out=static_cast<uint8_t*>(p);
    while(n>0){int k=SSL_read(s,out,n);if(k<=0)return false;out+=k;n-=k;}
    return true;
}
template<class T> static bool as(const Event& e,T& out){
    if(e.body.size()!=sizeof(T))return false;
    std::memcpy(&out,e.body.data(),sizeof(T));return true;
}
// What a message does to the state, without doing it. True: it can change what a stamp says.
static bool note(picture_state::State& s,const Event& e){
    const auto& q=e.q;
    if(q.quality==field){
        float t[3];
        if(q.grain<2&&as(e,t))s.field(q.grain,q.id,t[0],t[1],t[2]<=0&&s.weather[q.grain].now);
        return true;
    }
    const bool stones=q.quality==kestrel::command,ice=q.quality==braid::command+1;
    if(stones||ice){
        double from;
        if(e.body.size()<sizeof from)return false;
        std::memcpy(&from,e.body.data(),sizeof from); // both begin with it
        s.near[ice].add(from);
        return true;
    }
    if(q.quality!=worker_models::cached||q.grain<3||q.grain>5)return false;
    worker_models::Commit c;
    if(as(e,c))s.model(q.grain,picture_state::sample(c.session,q.id,c.crc,c.when),c.reset!=0);
    return true;
}
// Does it. Only while nobody draws.
static bool apply(const Event& e){
    const auto& q=e.q;
    if(q.quality==kestrel::command){static kestrel::Record r;return as(e,r)&&kestrel::timeline.insert(r);}
    if(q.quality==braid::command){
        void* to=braid::timeline.prepare(q.id,q.grain,q.tiles);
        if(to)std::memcpy(to,e.body.data(),e.body.size());
        return to;
    }
    if(q.quality==braid::command+1){double start;return as(e,start)&&braid::timeline.activate(q.id,start);}
    if(q.quality==worker_models::cached){worker_models::Commit c;return as(e,c)&&worker_models::apply(q.grain,q.id,c);}
    float t[3];
    return q.quality==field&&q.grain<2&&as(e,t)&&atmosphere::fields[q.grain].load(q.grain,q.id,t[0],t[1],t[2]>0,field_ahead::read);
}

class World {
    std::mutex gate;
    std::condition_variable came;
    std::deque<Event> line;
    picture_state::State state; // of what was applied
    bool broken=false;
    bool take(size_t n){
        while(n--){
            if(!apply(line.front()))return !(broken=true);
            note(state,line.front());
            line.pop_front();
        }
        return true;
    }
public:
    void reset(){
        std::lock_guard l(gate);
        line.clear();state={};broken=false;
        kestrel::timeline.used=0;worker_models::clear();braid::timeline.reset();
    }
    void add(Event e){{std::lock_guard l(gate);line.push_back(std::move(e));}came.notify_all();}
    bool good(){std::lock_guard l(gate);return !broken;}
    // Goes on to the state of the stamp, and past it as far as nothing that the stamp names changes. A message on its way is waited for.
    // False: this state is over here, or it did not come. Nothing has changed then.
    bool reach(const picture_state::Stamp& stamp,double t){
        const auto until=Clock::now()+chrono::milliseconds(60);
        std::unique_lock l(gate);
        for(;;){
            auto next=state;
            bool fits=next.fits(stamp,t);
            size_t n=0,last=0;
            for(const auto& e:line){
                ++n;
                if(note(next,e)){if(const bool now=next.fits(stamp,t);fits&&!now)break;else fits=now;}
                if(fits)last=n;
            }
            if(fits||last)return take(last);
            if(broken||came.wait_until(l,until)==std::cv_status::timeout)return false;
        }
    }
    // Nobody has drawn for a while: what is a second old counts.
    bool due(){std::lock_guard l(gate);return !line.empty()&&Clock::now()-line.front().came>chrono::seconds(1);}
    void settle(){
        std::lock_guard l(gate);
        size_t n=0;
        while(n<line.size()&&Clock::now()-line[n].came>chrono::seconds(1))++n;
        take(n);
    }
};
} // namespace world_line
