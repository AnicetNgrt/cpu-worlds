#pragma once
#include "parts.hpp"
#include <memory>
#include "fields.hpp"
#include <array>
#include <cstring>

// Two incident gravity-wave trains drive a variable-depth linear wave
// equation over the actual 3D terrain. The equation is linear in the
// driver, so a four-component harmonic response suffices at every time.
// Different players never share a mutable simulation or an eye-relative
// history buffer. Only the occupied pieces of this global grid are built.
namespace peri::geo::shoal {
constexpr int pitch=256,side=32,count=pitch*pitch,steps=36;
constexpr int block=side*side;
constexpr float dx=1.5f,dt=.14f,origin=side*dx;
constexpr int modes[2]={0,2};
constexpr double tau=6.283185307179586;
inline float ramp(float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);}
struct Key {
    int face,i,j;
    bool station=false;
    bool operator==(const Key& k)const{return face==k.face&&i==k.i&&j==k.j&&station==k.station;}
    static double axis(Vec v,int k){return k==0?v.x:k==1?v.y:v.z;}
    static Key at(const Frame& f,bool station=false){
        const auto& c=f.chart;
        auto get=[&](int dim){
            int k=(c.face/2+dim)%3;
            // Group two sounding blocks along each axis. A pilot
            // moving one block can still use the same harmonic solution.
            int stride=station?1:2;
            return stride*int(std::floor((axis(c.base,k)+axis(c.rest,k))/(stride*double(origin))+.5));
        };
        return {c.face,get(1),get(2),station};
    }
    void radius(double* xyz,int x,int y)const{
        int a=face/2,b=(a+1)%3,c=(a+2)%3;
        xyz[b]=double(i*side+x)*dx;xyz[c]=double(j*side+y)*dx;
        xyz[a]=(face&1?-1.:1.)*std::sqrt(1.e14-xyz[b]*xyz[b]-xyz[c]*xyz[c]);
    }
};
// A terminal river can be at sea level with metres of flowing water
// under it. The terrain solver returns pressure at that aperture. For
// the marine wave and light paths recover the occupied cross section,
// preserving the original head for the hydraulic solver and the rider.
inline F channel(const Frame& f,const Surface& s){
    F pressure=s.raw-f.low;
    F area=smooth(.9f,1.f,s.riverWet)*smooth(.15f,.018f,pressure);
    // Across the offshore lip the pressure surface merges into an
    // already submerged bed. Keep the deeper of the surveyed floors.
    F remaining=hi(0.f,s.riverDepth+lo(0.f,pressure));
    return sel(s.lake>0.f,F(0),area*remaining);
}
// A tributary rises through the tidal prism before its optical load
// belongs entirely to the stream. Retain the actual occupied bed for
// light transport through this transition. The shorter mechanical
// pressure release above still governs geometry and contact.
inline F sounding(const Frame& f,const Surface& s){
    F pressure=s.raw-f.low;
    F area=smooth(.9f,1.f,s.riverWet)*smooth(1.82f,1.44f,pressure);
    F remaining=hi(0.f,s.riverDepth+lo(0.f,pressure));
    return sel(s.lake>0.f,F(0),area*remaining);
}
// The sea and the stream are overlapping receivers. Intersect the dry
// area with the unoccupied part of the tributary and exchange power
// between the two waters only over the remaining aperture. Even a
// falling sea cannot expose the bed of a fully supplied river.
inline void mouth(const Frame& f,const Surface& s,F& shore,F& routed,F significant=-1.f,V n=V(0)){
    F head=s.raw-f.low;
    auto possible=(s.riverWet>0.f)&(s.riverDepth>0.f)&(head<2.14f);
    if(!any(possible))return;
    F wet=sat(s.riverWet);
    F attached=sel(s.lake>0.f,F(0),smooth(0.f,.016f,s.riverDepth));
    F contribution=wet*attached;
    if(!any(possible&(contribution>0.f)))return;
    F fresh=smooth(.04f,1.82f,head);
    // Current momentum flux per unit width versus long-wave radiation
    // stress. The normal-incidence shallow limit is 3 E / 2 with
    // E/rho = g Hs^2 / 16. Limit Hs by the local hydraulic depth.
    // The .24 m/s slip term lets a weak residual jet disperse in calm
    // water. Use only its share in the optical overlap. Both endpoints
    // keep the same pressure, wet banks and advected constituent loads.
    F incoming=fresh;
    if(any(possible&(significant>-.5f)&(head<1.82f))){
        F depth=hi(.016f,s.riverDepth);
        V along=s.stream-n*dot(n,s.stream);
        F jet=depth*dot(along,along);
        F breaker=lo(.56f*depth,hi(0.f,significant));
        F radiation=(9.80665f*(3.f/32.f))*sq(breaker);
        F momentum=jet/(jet+depth*(.24f*.24f)+radiation);
        F open=sat(1.f+lo(0.f,head)/depth);
        F retained=mask(momentum*open,significant>-.5f);
        incoming=fresh+(1.f-fresh)*retained;
    }
    F transfer=contribution*incoming*smooth(2.14f,1.82f,head);
    F dry=shore*((1.f-wet)+(wet-contribution)*(1.f-fresh));
    F area=shore+(1.f-shore)*transfer;
    F ratio=sat(1.f-dry/hi(1.e-12f,area));
    auto active=possible&(contribution>0.f)&(area>0.f);
    routed=sel(active,ratio,routed);
    shore=sel(active,area,shore);
}
// Samples in each bathymetry block share an exact fixed anchor. Two
// overlapping charts solve the same cells, even on adjacent workers.
struct Sounding{
    Key key;
    float depth[block],xx[block],yy[block],xy[block],source[4][block];
    explicit Sounding(Key k):key(k){
        Frame frame;
        double centre[3];k.radius(centre,side/2,side/2);
        frame.init(0,centre[0]*1.e-6,centre[1]*1.e-6,centre[2]*1.e-6);
        if(frame.chart.active)frame.chart.prepare();
        alignas(64) float px[3][block];
        for(int y=0;y<side;y++)for(int x=0;x<side;x++){
            int p=y*side+x;
            double v[3];k.radius(v,x,y);
            for(int j=0;j<3;j++)px[j][p]=float(v[j]-centre[j]);
            // Inverse metric of the orthogonal projection. The face
            // normal is the largest component, so diagonal weights are
            // nonnegative along both of the projected coordinate axes.
            double m=v[(k.face/2+1)%3]*1.e-7,n=v[(k.face/2+2)%3]*1.e-7;
            xx[p]=float(1-m*m-std::abs(m*n));
            yy[p]=float(1-n*n-std::abs(m*n));
            xy[p]=float(-m*n);
            for(int t=0;t<2;t++){
                const auto& carrier=seaModes[modes[t]];
                auto a=carrier.axis;
                double arg=(v[0]*a.x+v[1]*a.y+v[2]*a.z)*carrier.frequency+carrier.seed;
                double phase=(arg-std::floor(arg))*tau;
                source[2*t][p]=float(std::cos(phase));
                source[2*t+1][p]=float(std::sin(phase));
            }
        }
        constexpr int lanes=sizeof(F)/4;
        for(int p=0;p<block;p+=lanes){
            auto lane=[&](int j){F f;std::memcpy(&f.v,px[j]+p,sizeof(F));return f;};
            V point(lane(0),lane(1),lane(2));
            // The elevation-only query omits channel cross sections.
            // Retain it outside the actual catchment envelope.
            F metres;
            if(frame.chart.active&&any(dot(point,point)>frame.chart.empty*frame.chart.empty-.0001f)){
                auto complete=evaluate<true>(frame,point,len(point),.934f);
                metres=(F(7790.f-frame.level)-complete.raw)+channel(frame,complete);
            }else{
                auto height=evaluate<false>(frame,point,len(point),.934f);
                metres=F(7790.f-frame.level)-height.raw;
            }
            std::memcpy(depth+p,&metres.v,sizeof(F));
        }
    }
};
template<class T,int n> struct Cache {
    struct Entry {uint64_t used=0;std::shared_ptr<const T> p;};
    Entry data[n];
    uint64_t stamp=0;
    std::shared_ptr<const T> fetch(Key k){
        Entry* slot=&data[0];
        for(auto& r:data){
            if(r.p&&r.p->key==k){r.used=++stamp;return r.p;}
            if(r.used<slot->used)slot=&r;
        }
        slot->p=std::make_shared<T>(k);
        slot->used=++stamp;
        return slot->p;
    }
};
struct Clock {
    float a[4],b[4];
    void at(double t,float strength){
        for(int i=0;i<2;++i){
            double f=seaModes[modes[i]].rate,d=t*f;
            double phase=(d-std::floor(d))*tau;
            float amplitude=strength*(i?.151f:.242f);
            int k=i*2;
            a[k]=float(std::cos(phase))*amplitude;
            a[k+1]=float(std::sin(phase))*amplitude;
            b[k]=-a[k+1]*float(f*tau);
            b[k+1]=a[k]*float(f*tau);
        }
    }
};
inline const Clock& pulse(double time){
    struct Last {double at=-1.e55;Clock clock;};
    static thread_local Last old;
    if(old.at!=time){old.at=time;old.clock.at(time,1.f);}
    return old.clock;
}
struct Wave {
    F height,velocity;
    V gradient;
};
// Shared coefficients for a water column in both the resolved finite
// patch and the local-slope continuation. Limit the effective depth where
// the incident waves take over from the shallow-water equation.
struct Column {
    float flux,force,drag,gain;
    explicit Column(float h){
        const float depth=std::max(.063f,h+.213f);
        constexpr float scale=9.80665f*(dt/dx)*(dt/dx);
        flux=depth/std::sqrt(1.f+depth*depth*(1.f/25.f))*scale;
        float exposed=ramp((h+.71f)*(1.f/.649f));
        float sea=ramp((h-.193f)*(1.f/2.187f));
        force=exposed*(.013f+.333f*sea);
        drag=.009f+.044f*ramp((.36f-h)*1.71f)+.296f*(1.f-exposed);
        gain=(1.f-force)*exposed;
    }
};
struct Response {
    Key key;
    bool active=false;
    alignas(64) uint32_t signal[count]{};
    int16_t depth512[count]{};
    struct Work{
        alignas(64) float source[4][count],force[count],drag[count],gain[count],column[count];
        alignas(64) float u[count],v[count],plus[count],minus[count];
        alignas(64) float history[3][count];
    };
    static auto& tiles(){
        // A full wave patch needs sixty-four soundings. Keep enough
        // reusable blocks for all sixteen independent camera regions
        // plus the strips entering as their centres move.
        static Cache<Sounding,1024> bath;
        return bath;
    }
    template<int edge> void contour(Work& w){
        auto& bath=tiles();
        float lowest=1.e6f,highest=-1.e6f;
        for(int y=edge;y<pitch-edge;y+=side)for(int x=edge;x<pitch-edge;x+=side){
            const auto part=bath.fetch({key.face,key.i+(x-pitch/2)/side,key.j+(y-pitch/2)/side});
            const auto& s=*part;
            for(int j=0;j<side;j++)for(int i=0;i<side;i++){
                int k=j*side+i,p=x+i+(y+j)*pitch;
                float h=s.depth[k];
                depth512[p]=int16_t(std::clamp(std::lround(512.f*h),-32767l,32767l));
                lowest=std::min(lowest,h);highest=std::max(highest,h);
                const Column layer(h);
                w.column[p]=layer.flux;
                w.force[p]=layer.force;
                w.drag[p]=layer.drag;
                w.gain[p]=layer.gain;
                w.u[p]=s.xx[k];w.v[p]=s.yy[k];
                w.plus[p]=std::max(0.f,s.xy[k]);w.minus[p]=std::max(0.f,-s.xy[k]);
                for(int t=0;t<4;t++)w.source[t][p]=s.source[t][k];
            }
        }
        active=lowest<13.2f&&highest> -11.2f;
        if(!active)return;
        // A shared face flux for each side of the control volume.
        auto join=[&](float* weights,int distance){
            auto apply=[&](int p){
                float a=w.column[p],b=w.column[p+distance];
                weights[p]=(a*b/(a+b))*(weights[p]+weights[p+distance]);
            };
            if constexpr(!edge){
                for(int p=0;p<count-distance;p++)apply(p);
            }else{
                int last=pitch-edge-(distance!=1);
                int start=edge+(distance==pitch-1),stop=pitch-edge-(distance==1||distance==pitch+1);
                for(int y=edge;y<last;y++)for(int x=start;x<stop;x++)apply(y*pitch+x);
            }
        };
        join(w.u,1);join(w.v,pitch);join(w.plus,pitch+1);join(w.minus,pitch-1);
    }
    template<int edge> void integrate(Work& w,int k){
        const auto& carrier=seaModes[modes[k/2]];
        const float* phase=w.source[k];
        const float* quadrature=w.source[k^1];
        float *prev=w.history[0],*now=w.history[1],*next=w.history[2];
        auto harmonic=[&](int epoch){
            double a=epoch*(carrier.rate*tau*dt);
            return std::array<float,2>{float(std::cos(a)),(k&1?1.f:-1.f)*float(std::sin(a))};
        };
        auto pre=harmonic(steps+1),initial=harmonic(steps);
        for(int y=edge;y<pitch-edge;y++)for(int p=y*pitch+edge;p<(y+1)*pitch-edge;p++){
            float ramp=std::min(1.f,2.966f*w.force[p]);
            prev[p]=(pre[0]*phase[p]+pre[1]*quadrature[p])*ramp;
            now[p]=(initial[0]*phase[p]+initial[1]*quadrature[p])*ramp;
            next[p]=0;
        }
        // Unroll a finite impulse history in quadrature. The increasing
        // halo discards every cell touched by an outside dependency.
        constexpr int diagA=pitch+1,diagB=pitch-1;
        for(int h=1;h<=steps;h++){
            int j=h+edge;
            auto a=harmonic(steps-h);
            for(int y=j;y<pitch-j;y++){
                #pragma omp simd
                for(int p=y*pitch+j;p<(y+1)*pitch-j;p++){
                    float q=now[p];
                    float lap=
                        (w.u[p]*(now[p+1]-q)+w.u[p-1]*(now[p-1]-q))+
                        (w.v[p]*(now[p+pitch]-q)+w.v[p-pitch]*(now[p-pitch]-q))+
                        (w.plus[p]*(now[p+diagA]-q)+w.plus[p-diagA]*(now[p-diagA]-q))+
                        (w.minus[p]*(now[p+diagB]-q)+w.minus[p-diagB]*(now[p-diagB]-q));
                    float free=q+(1.f-w.drag[p])*(q-prev[p])+lap;
                    next[p]=w.gain[p]*free+w.force[p]*(a[0]*phase[p]+a[1]*quadrature[p]);
                }
            }
            float* retired=prev;prev=now;now=next;next=retired;
        }
        for(int y=edge+steps;y<pitch-edge-steps;y++)for(int x=edge+steps;x<pitch-edge-steps;x++){
            int p=y*pitch+x;
            unsigned amplitude=unsigned(std::clamp(int(128.5f+now[p]*46.f),0,255));
            signal[p]|=amplitude<<(8*k);
        }
    }
    IN_WATER explicit Response(Key k)
#ifdef PART_WATER
    :key(k){
        std::unique_ptr<Work> w(new Work);
        if(key.station){
            // A station ranges +/-16 cells about its nearest anchor.
            // Add 3 cells for the displaced knots and the quadratic
            // pressure filter, then one cell per integration step.
            constexpr int edge=2*side;
            static_assert(pitch/2-edge>side/2+3+steps);
            contour<edge>(*w);
            if(active)for(int k=0;k<4;k++)integrate<edge>(*w,k);
        }else{
            contour<0>(*w);
            if(active)for(int k=0;k<4;k++)integrate<0>(*w,k);
        }
    }
#else
    ;
#endif
    static std::shared_ptr<const Response> get(const Frame& f,bool station=false){
        if(f.id!=0||!f.chart.active||f.altitude>=7904.f||
           std::abs((f.level-7790.f)+f.raw)>147.f)return {};
        // Keep three charts per pilot across an interleaved sweep.
        // The global solver lock still protects cold construction.
        static Cache<Response,48> charts;
        static std::mutex guard;
        std::lock_guard<std::mutex> hold(guard);
        // The visual chart and a station may have different anchors.
        // Share every sounding block, but keep the two response
        // domains independent of observation and publication order.
        static Cache<Response,24> seats;
        auto p=station?seats.fetch(Key::at(f,true)):charts.fetch(Key::at(f));
        return p->active?p:nullptr;
    }
    struct Birth{float height,speed;Vec gradient;};
    Birth vent(int i,const Clock& c,Vec n)const{
        float surface=0,motion=0,du=0,dv=0;
        for(int j=-1;j<=1;j++){
            float h=0,rate=0,tangent=0;
            for(int k=-1;k<=1;k++){
                uint32_t q=signal[i+j*pitch+k];
                float r=float(int(q&255)-128),g=float(int((q>>8)&255)-128);
                float b=float(int((q>>16)&255)-128),m=float(int(q>>24)-128);
                float e=(r*c.a[0]+g*c.a[1])+(b*c.a[2]+m*c.a[3]);
                float t=(r*c.b[0]+g*c.b[1])+(b*c.b[2]+m*c.b[3]);
                float w=k?.125f:.75f;
                h+=w*e;rate+=w*t;tangent+=(k*.5f)*e;
            }
            float w=j?.125f:.75f;
            surface+=w*h;motion+=w*rate;du+=tangent*w;dv+=h*(j*.5f);
        }
        du*=1.f/(dx*46);dv*=1.f/(dx*46);
        int a=key.face/2;
        Vec gradient=a==0?Vec{0,du,dv}:a==1?Vec{dv,0,du}:Vec{du,dv,0};
        float vertical=gradient.x*n.x+gradient.y*n.y+gradient.z*n.z;
        gradient={gradient.x-vertical*n.x,gradient.y-vertical*n.y,gradient.z-vertical*n.z};
        return {surface*(1.f/46),motion*(1.f/46),gradient};
    }
    inline F influence(const Frame& f,V point,F depth)const{
        int face=key.face/2;
        float a=float(std::abs(Key::axis(f.chart.base,face)));
        float b=float(std::abs(Key::axis(f.chart.base,(face+1)%3)));
        float c=float(std::abs(Key::axis(f.chart.base,(face+2)%3)));
        float seam=ramp((a-std::max(b,c)-190.f)*.0016f);
        float ceiling=ramp((113.f-(f.altitude-7790.f))*.025f);
        float bed=ramp((146.f-std::abs(f.raw+(f.level-7790.f)))*.014f);
        // Keep the full pressure train across the near coast. The
        // working set has room for 135 m from the chart origin
        // less the maximum 48 m to the nearest response anchor.
        F near=smooth(84.f*84.f,69.f*69.f,dot(point,point));
        F coast=smooth(-.659f,-.362f,depth)*smooth(8.7f,3.8f,depth);
        return (seam*ceiling*bed)*near*coast;
    }
    // Phase is shared by all pixels in one render. Contract the four
    // quadrature planes once per chart and active thread at this epoch.
    // The local cache also handles independent views on other threads.
    struct WorkingSet {
        static constexpr int border=steps,extent=pitch-2*border;
        Key chart{-1,0,0};
        Clock phase{};
        alignas(64) float value[extent*extent],velocity[extent*extent];
        void fill(const Response& data,const Clock& c){
            phase=c;chart=data.key;
            int edge=chart.station?side*2:0;
            for(int y=edge;y<extent-edge;y++){
                const auto* q=data.signal+(y+border)*pitch+border;
                #pragma omp simd
                for(int x=edge;x<extent-edge;x++){
                    float r=float(int(q[x]&255)-128),g=float(int((q[x]>>8)&255)-128);
                    float b=float(int((q[x]>>16)&255)-128),m=float(int(q[x]>>24)-128);
                    value[y*extent+x]=(r*c.a[0]+g*c.a[1])+(b*c.a[2]+m*c.a[3]);
                    velocity[y*extent+x]=(r*c.b[0]+g*c.b[1])+(b*c.b[2]+m*c.b[3]);
                }
            }
        }
        inline F gather(const float* a,I index)const{
#ifdef __AVX512F__
            return _mm512_i32gather_ps(index,a,4);
#else
            return _mm512_i32gather_ps(a,index,4);
#endif
        }
    };
    inline Wave sample(const Frame& f,V relative,V normal,const Clock& c)const{
        F u=relative.x,v=relative.y,z=relative.z;
        f.chart.align(u,v,z);
        int a=key.face/2;
        auto offset=[&](int axis,int tile){
            return float(Key::axis(f.chart.base,axis)-double(tile)*origin+Key::axis(f.chart.rest,axis));
        };
        // Compute the interpolation fractions on the same broad chart
        // as a visual observer. Only the integer cell indices change
        // on the restricted pressure domain of an anchored station.
        Key originKey=key.station?Key::at(f):key;
        F x=lo(float(pitch-38),hi(38.f,(u+offset((a+1)%3,originKey.i))*(1.f/dx)+float(pitch/2)));
        F y=lo(float(pitch-38),hi(38.f,(v+offset((a+2)%3,originKey.j))*(1.f/dx)+float(pitch/2)));
        static thread_local const auto activeKept=std::make_unique<WorkingSet>();WorkingSet& activeSet=*activeKept;
        if(!(activeSet.chart==key)||std::memcmp(&activeSet.phase,&c,sizeof(c))!=0)
            activeSet.fill(*this,c);
        return evaluate(activeSet,x,y,originKey,normal);
    }
    // A pressure window owns its phase planes. An eye-relative
    // interpolation and a projection can therefore alternate without
    // pushing each other out of the thread's current chart.
    static inline Wave evaluate(const WorkingSet& activeSet,F x,F y,Key originKey,V normal){
        const auto key=activeSet.chart;
        const int a=key.face/2;
        F i=floorF(x+.5f),j=floorF(y+.5f);
        x=x-i;y=y-j;
        if(key.station){
            i=i+float((originKey.i-key.i)*side);
            j=j+float((originKey.j-key.j)*side);
        }
        F wx[3]={sq(.5f-x)*.5f,.75f-x*x,sq(.5f+x)*.5f};
        F wy[3]={sq(.5f-y)*.5f,.75f-y*y,sq(.5f+y)*.5f};
        F gx[3]={x-.5f,-2.f*x,x+.5f},gy[3]={y-.5f,-2.f*y,y+.5f};
        F surface=0,motion=0,du=0,dv=0;
        I start=toI((i-1-WorkingSet::border)+WorkingSet::extent*(j-1-WorkingSet::border));
        for(int row=0;row<3;row++){
            F h=0,rate=0,tangent=0;
            for(int col=0;col<3;col++){
                int offset=row*WorkingSet::extent+col;
                F e=activeSet.gather(activeSet.value+offset,start);
                F t=activeSet.gather(activeSet.velocity+offset,start);
                h=h+wx[col]*e;rate=rate+wx[col]*t;tangent=tangent+gx[col]*e;
            }
            surface=surface+h*wy[row];motion=motion+rate*wy[row];
            du=du+tangent*wy[row];dv=dv+h*gy[row];
        }
        du=du*(1.f/(dx*46));dv=dv*(1.f/(dx*46));
        V gradient=a==0?V(0,du,dv):a==1?V(dv,0,du):V(du,dv,0);
        gradient=gradient-normal*dot(normal,gradient);
        return {surface*(1.f/46),motion*(1.f/46),gradient};
    }
};
} // namespace peri::geo::shoal
