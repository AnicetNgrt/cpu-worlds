// Draws pieces of pictures for the dealer (stream/deal.hpp). The world comes from the gateway, see world.hpp.
#pragma once
#include "crew.hpp"
#include "pieces.hpp"
#include "strip.hpp"
#include "depth-edges.hpp"
#include "../scene/render/between-target.hpp"
#include "stand.hpp"
namespace puller {
struct Picture {uint32_t number=0,view=0;picture_state::Stamp world{};Camera camera;};
using Crew=crew::Crew<Picture,peri_glow::Grid>;

// A machine that stood still or was cut off can miss that the other side has ended the connection, and would wait for ever. So a silent
// connection is knocked at: one that is gone answers at once, and after `gone` seconds without an answer it counts as gone. With something still
// on its way the system does not knock but sends again, each time after twice the wait, for many minutes. So that too ends then (`silent`, ms).
static void knock(int fd,int gone=11){
    const int on=1,idle=5,every=2,times=(gone-idle)/every,silent=1000*gone;
    setsockopt(fd,IPPROTO_TCP,TCP_USER_TIMEOUT,&silent,sizeof silent);
    setsockopt(fd,SOL_SOCKET,SO_KEEPALIVE,&on,sizeof on);
    setsockopt(fd,IPPROTO_TCP,TCP_KEEPIDLE,&idle,sizeof idle);
    setsockopt(fd,IPPROTO_TCP,TCP_KEEPINTVL,&every,sizeof every);
    setsockopt(fd,IPPROTO_TCP,TCP_KEEPCNT,&times,sizeof times);
}
// While the way is broken the system waits twice as long after every try. So a try lasts 2 s at most, and the next one is new. A send may last `then`.
static bool reach(int fd,const sockaddr* to,socklen_t n,timeval then={}){
    const timeval brief{2,0};
    setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&brief,sizeof brief);
    if(connect(fd,to,n))return false;
    return !setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&then,sizeof then);
}
static bool get(int fd,void* to,size_t n){
    for(auto* p=static_cast<uint8_t*>(to);n;){const ssize_t k=recv(fd,p,n,0);if(k<=0)return false;p+=k;n-=size_t(k);}
    return true;
}
static void tile(Crew::Piece& a,unsigned x0,unsigned x1,unsigned y0,unsigned y1){
    const Camera& c=a.of->camera;
    omp_set_num_threads(1);
    peri::colonies::Aperture all{};all.include({0,c.w,0,c.h});
    peri::colonies::workerFrame=all;peri::geo::gardenPieces={};peri::geo::gardenBand={0,c.h,0,c.w};
    {
        const peri_glow::Scope light(&a.light);
        const between::Scope distances({a.depth.get(),int(a.x),int(a.y),int(a.w),int(a.h)});
        for(unsigned y=y0;y<y1;y+=8)renderStrided(c,int(x0),int(x1),int(y),int(std::min(y1,y+8)),a.rgb.get()+3*(size_t(y-a.y)*a.w+x0-a.x),int(a.w));
    }
    peri::geo::gardenBand={};peri::colonies::workerFrame={};
}
static Bytes packed(const Crew::Piece& a){
    const size_t n=size_t(a.w)*a.h;
    Bytes planes(n*3/2+64),body;
    peri_live_convert(a.rgb.get(),int(3*a.w),planes.data(),int(a.w),planes.data()+n,int(a.w/2),planes.data()+n+n/4,int(a.w/2),int(a.w),int(a.h));
    strip::write(body,planes.data(),a.w,a.h);
    if(a.depth){
        const auto& c=a.of->camera;
        depth_edges::write(body,a.depth.get(),a.x,a.y,a.w,a.h,c.w,c.h,c.tanHalf,a.side);
    }
    strip::light(body,a.light.encode());
    return body;
}

static_assert(sizeof(Camera)==pieces::camera);
// A piece of a view with a direction that is no number takes minutes, for no edge is found in it. The gateway sends none, see sound() in zoom.mjs.
static bool sound(const Camera& c){
    for(const Vec& v:{c.pos,c.forward,c.right,c.up})if(!std::isfinite(v.x)||!std::isfinite(v.y)||!std::isfinite(v.z))return false;
    return std::isfinite(c.tanHalf);
}

class Puller {
    world_line::World& world;
    const uint32_t cores;
    std::mutex gate,line; // line: one answer at a time
    sockaddr_storage where{};
    socklen_t size=0;
    uint32_t number=0;
    int fd=-1;
    std::atomic<bool> over{false};
    Crew crew;
    std::thread reader;

    void answer(pieces::Answer a,const Bytes& body){
        if(a.size!=pieces::begun)a.size=uint32_t(body.size());
        Bytes m(sizeof a+body.size());
        std::memcpy(m.data(),&a,sizeof a);
        if(!body.empty())std::memcpy(m.data()+sizeof a,body.data(),body.size());
        std::lock_guard l(line);
        for(size_t at=0;at<m.size();){const ssize_t n=send(fd,m.data()+at,m.size()-at,MSG_NOSIGNAL);if(n<=0){shutdown(fd,SHUT_RDWR);return;}at+=size_t(n);}
    }
    void orders(){
        std::deque<std::shared_ptr<const Picture>> known;
        for(pieces::Order o;get(fd,&o,sizeof o);){
            if(o.kind==pieces::look){
                auto p=std::make_shared<Picture>();
                p->number=o.picture;
                if(o.size!=sizeof p->world+sizeof(Camera)||!get(fd,&p->world,sizeof p->world)||!get(fd,static_cast<void*>(&p->camera),sizeof(Camera)))return;
                if(!sound(p->camera)){std::fputs("An order with a view that is no number, refused\n",stderr);return;}
                p->view=pieces::sum(&p->camera,sizeof(Camera),pieces::sum(&p->world,sizeof p->world));
                known.push_back(std::move(p));
                if(known.size()>pieces::known)known.pop_front();
                continue;
            }
            if(o.kind==pieces::forget){
                if(crew.forget(o.picture,o.x,o.y))answer({0,o.picture,o.x,o.y,o.w,o.h,0,0,0},{});
                continue;
            }
            const auto at=std::find_if(known.begin(),known.end(),[&](const auto& p){return p->number==o.picture;});
            if(at==known.end()||o.kind!=pieces::draw)return;
            const Camera& c=(*at)->camera;
            if(o.w<32||o.h<32||o.w%16||o.x%16||o.h%2||o.y%2||o.x+o.w>c.w||o.y+o.h>c.h)return;
            if(o.size&&(o.size<2||o.size>4||o.w%o.size||o.h%o.size||o.x%o.size||o.y%o.size))return;
            crew.ask(*at,o.x,o.y,o.w,o.h,o.size);
        }
    }
    void run(){
        while(!over){
            sockaddr_storage to{};socklen_t n=0;uint32_t me=0;
            {std::lock_guard l(gate);to=where;n=size;me=number;}
            if(!n){this_thread::sleep_for(chrono::milliseconds(20));continue;}
            {std::lock_guard l(gate);fd=socket(to.ss_family,SOCK_STREAM,0);}
            const int one=1,room=8<<20;
            setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&one,sizeof one);
            knock(fd);
            setsockopt(fd,SOL_SOCKET,SO_SNDBUF,&room,sizeof room);
            const pieces::Hello h{pieces::magic,cores,me};
            if(!over&&reach(fd,reinterpret_cast<const sockaddr*>(&to),n)&&send(fd,&h,sizeof h,MSG_NOSIGNAL)==sizeof h)orders();
            crew.clear();
            {std::lock_guard l(gate);close(fd);fd=-1;}
            if(!over)this_thread::sleep_for(chrono::milliseconds(100));
        }
    }
public:
    Puller(world_line::World& w,int threads):world(w),cores(uint32_t(threads)),crew(unsigned(threads),{
        [this](const Picture& p){
            if(!world.reach(p.world,p.camera.preciseTime()))return false;
            omp_set_num_threads(int(cores));
            renderBeamBegin(&p.camera,1);
            return true;
        },
        tile,
        [this](const Crew::Piece& a){answer({pieces::begun,a.of->number,uint16_t(a.x),uint16_t(a.y),uint16_t(a.w),uint16_t(a.h),0,0,a.of->view},{});},
        [this](Crew::Piece& a){answer({0,a.of->number,uint16_t(a.x),uint16_t(a.y),uint16_t(a.w),uint16_t(a.h),uint32_t(a.cpu),uint32_t(a.idle),a.of->view},a.drawn?packed(a):Bytes{});}
    }),reader([this]{run();}){}
    // Returns when nobody draws any more.
    ~Puller(){
        over=true;
        {std::lock_guard l(gate);if(fd>=0)shutdown(fd,SHUT_RDWR);}
        reader.join();
    }
    // The dealer is on the gateway's machine.
    void from(const sockaddr_storage& gateway,socklen_t n,uint16_t port,uint32_t me){
        std::lock_guard l(gate);
        where=gateway;size=n;number=me;
        if(where.ss_family==AF_INET)reinterpret_cast<sockaddr_in&>(where).sin_port=htons(port);
        else reinterpret_cast<sockaddr_in6&>(where).sin6_port=htons(port);
    }
    double longest(){return crew.longest();}
    void rest(){if(world.due())crew.rest([this]{world.settle();});}
};

// One connection to the gateway, until it ends.
static void work(SSL* s,int cores){
    world_line::World world;
    world.reset();
    const uint32_t hello[]={peri::retirement::hello(world_line::magic),uint32_t(cores)};
    if(SSL_write(s,hello,sizeof hello)!=sizeof hello)return;
    Puller puller(world,cores);
    std::atomic<bool> over{false};
    std::thread rest([&]{while(!over){this_thread::sleep_for(chrono::milliseconds(200));stand::watch(puller.longest());puller.rest();if(!world.good())shutdown(SSL_get_fd(s),SHUT_RDWR);}});
    for(world_line::Event e;world_line::receive(s,&e.q,sizeof e.q)&&e.q.magic==world_line::magic&&!e.q.cams&&e.q.tiles<=1u<<20;){
        e.body.resize(e.q.tiles);
        if(!world_line::receive(s,e.body.data(),int(e.q.tiles)))break;
        if(e.q.quality==world_line::dealer){
            sockaddr_storage peer{};socklen_t n=sizeof peer;
            if(getpeername(SSL_get_fd(s),reinterpret_cast<sockaddr*>(&peer),&n))break;
            puller.from(peer,n,uint16_t(e.q.id),e.q.grain);
            continue;
        }
        e.came=Clock::now();
        world.add(std::move(e));
        e={};
    }
    over=true;rest.join();
}
} // namespace puller
