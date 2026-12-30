#pragma once
// Included in peri::geo::hydro. Distances are x/W across the stream,
// vertical depth is h/Hc, and velocity is u/sqrt(g*Hc). The unit of
// discharge is W*Hc*sqrt(g*Hc), exactly the supplied bankfull flow.
namespace plunge {
struct Source {
    uint32_t key=0;
    float width=1.f,critical=1.f,speed=1.f,length=1.f;
    float jet[19]{},bed[19]{},impact[19]{},launch[19]{};
};
struct Budget {
    double start=0,inflow=0,outflow=0,end=0,maxDeficit=0;
    float speed=0,error=0,foam=0,minDepth=10000.f,crest=0,eta=0,time=0;
    int cells=0,steps=0;
};
struct Flux {
    float h,x,y,a;
};
struct Velocity {float u,v,phi,speed;};
inline float sat01(float u){return std::max(0.f,std::min(1.f,u));}
inline float cap(float v){float s=std::max(0.f,1.f-v*v);return s*s;}
inline float ease(float v){float x=sat01(v);return x*x*(3.f-2.f*x);}
inline float bump(float t){return t/(1.f+std::abs(t));}
template<int scale=1> struct Field {
    static constexpr int nx=30*scale,ny=26*scale,n=nx*ny;
    static constexpr float dx=.05f/scale,inv=20.f*scale;
    // The impact station is zero. Its toe and the last part of the jet
    // are both represented in this finite volume.
    static constexpr float originX=6.f*scale-.5f,originY=.5f*(ny-1);
    alignas(64) float head[n],u[n],v[n],air[n];
    inline static float interpolate(const float* table,float c){
        int i=std::max(0,std::min(17,int(c)));
        return table[i]+sat01(c-i)*(table[i+1]-table[i]);
    }
    inline static float texture(float x,float y,uint32_t key){
        int i=int(x),j=int(y);
        float tx=ease(x-i),ty=ease(y-j);
        auto at=[&](int a,int b){
            return float(random01(key+uint32_t(a)*0x153d2a23u+uint32_t(b)*0x7932e971u));
        };
        float a=at(i,j),b=at(i+1,j),c=at(i,j+1),d=at(i+1,j+1);
        return (a+tx*(b-a))*(1.f-ty)+(c+tx*(d-c))*ty;
    }
    // Local Lax-Friedrichs flux with Audusse hydrostatic reconstruction.
    // The equilibrium pressure of each cell cancels between its two
    // opposite faces. Subtract it here so water at rest remains at rest
    // even at the boundary with an emerged gravel bar.
    template<bool xface>
    inline static void face(const Flux& p,const Flux& q,const Velocity& l,const Velocity& r,
                            float zp,float zq,Flux& a,Flux& b,float delta){
        const float ledge=std::max(zp,zq);
        const float h=std::max(0.f,(p.h+zp)-ledge);
        const float k=std::max(0.f,(q.h+zq)-ledge);
        const float cp=std::max(l.speed,r.speed);
        const float fa=delta*h*((xface?l.u:l.v)+cp);
        const float fb=delta*k*((xface?r.u:r.v)-cp);
        const float mass=fa+fb;
        const float x=fa*l.u+fb*r.u,y=fa*l.v+fb*r.v;
        const float tracer=fa*l.phi+fb*r.phi;
        const float pressure=(.5f*delta)*(k*k-h*h);
        a.h-=mass; b.h+=mass;
        a.x-=x+(xface?pressure:0.f);b.x+=x-(xface?pressure:0.f);
        a.y-=y+(xface?0.f:pressure);b.y+=y-(xface?0.f:pressure);
        a.a-=tracer;b.a+=tracer;
    }

    template<bool audit=false>
    void solve(const Source& inlet,Budget* book=nullptr,float until=.59f,bool isolated=false){
        alignas(64) Flux a[n],b[n];
        alignas(64) Velocity state[n];
        alignas(64) float bed[n],jet[n],shoot[n],tau[n];
        const float swift=inlet.critical;
        const float height=swift*swift*(1.f/9.81f);
        const float gust=inlet.speed/swift;
        const float rough=std::min(.51f,.044f*inlet.width/std::max(.23f,height));
        float section=0,q=0;
        for(int j=0;j<ny;j++){
            const float across=(j-originY)*dx;
            const float c=9.f+16.f*across;
            const float toe=inlet.length*interpolate(inlet.impact,c)/inlet.width;
            const float split=interpolate(inlet.bed,c);
            const float pour=interpolate(inlet.jet,c)*ease((.54f-std::abs(across))/.103f);
            const float along=interpolate(inlet.launch,c);
            const float rim=across*across;
            for(int i=0;i<nx;i++){
                const float alongStation=(i-originX)*dx;
                const float offset=alongStation-toe;
                const int m=j*nx+i;
                const float lens=cap((offset-.088f)*3.49f);
                const float bars=texture(7.4f+alongStation*5.8f,9.7f+across*6.66f,inlet.key);
                const float ripple=texture(11.f+alongStation*11.1f,11.31f+across*12.98f,inlet.key+0x78136f97u);
                const float loam=(bars-.5f)*.84f+(ripple-.5f)*.37f;
                const float scoured=.37f+.143f*std::min(6.f,gust);
                const float z=-1.342f+.216f*alongStation+15.31f*rim*rim+
                      loam+split*.526f*lens-scoured*lens*std::min(1.5f,pour);
                bed[m]=z;
                tau[m]=rough*(.631f+.783f*bars);
                const float h=std::max(-z,0.f);
                jet[m]=pour*cap(offset/(.075f+.023f*std::min(1.8f,gust)));
                shoot[m]=along;
                q+=jet[m];
                if(i==nx-1)section+=h;
                a[m]={h,0,0,0};
                if constexpr(audit) book->start+=double(h)*dx*dx;
            }
        }
        // Enforce the supplied flux after quadrature, including the
        // width of every transverse cell and the finite plunge footprint.
        const float flux=isolated?0.f:1.f/std::max(dx*dx*q,1.e-9f);
        const float bulk=isolated?0.f:1.f/std::max(section*dx,.09f);
        const float sourceAir=.72f+.27f*ease((gust-.35f)/3.f);
        const float dissolve=std::min(6.f,.581f*inlet.width/swift);
        for(int m=0;m<n;m++){
            a[m].x=a[m].h*bulk*ease(((m%nx-originX)*dx+.047f)*4.27f);
            jet[m]*=flux;
        }
        float time=0;
        for(int iteration=0;iteration<256*scale&&time<until;++iteration){
            float maxC=1;
            for(int m=0;m<n;m++){
                const auto p=a[m];
                const float r=1.f/std::max(p.h,1.e-5f);
                const float u=p.x*r,v=p.y*r;
                const float speed=std::sqrt(std::max(p.h,0.f))+std::max(std::abs(u),std::abs(v));
                maxC=std::max(maxC,speed);
                state[m]={u,v,sat01(p.a*r),speed};
                b[m]=p;
            }
            const float dt=std::min(.398f*dx/maxC,until-time);
            const float ratio=.5f*dt*inv;
            // Each interface contributes equal and opposite mass and
            // tracer flux. Momentum additionally feels the bed reaction.
            for(int j=0;j<ny;++j){
                int first=j*nx,last=first+nx-1;
                for(int m=first;m<last;++m)
                    face<true>(a[m],a[m+1],state[m],state[m+1],bed[m],bed[m+1],b[m],b[m+1],ratio);
                auto wall=state[first];
                wall.u=-wall.u;
                Flux mirror{};
                face<true>(a[first],a[first],wall,state[first],bed[first],bed[first],mirror,b[first],ratio);
                if(!isolated){
                    const float outgoing=(2.f*ratio)*std::max(0.f,a[last].x);
                    b[last].h-=outgoing;
                    b[last].x-=outgoing*state[last].u;
                    b[last].y-=outgoing*state[last].v;
                    b[last].a-=outgoing*state[last].phi;
                    if constexpr(audit)book->outflow+=double(outgoing)*dx*dx;
                }
            }
            for(int m=0;m<n-nx;++m)
                face<false>(a[m],a[m+nx],state[m],state[m+nx],bed[m],bed[m+nx],b[m],b[m+nx],ratio);
            for(int i=0;i<nx;++i){
                const int hi=n-nx+i;
                auto lower=state[i],upper=state[hi];
                lower.v=-lower.v;upper.v=-upper.v;
                Flux mirror{};
                face<false>(a[i],a[i],lower,state[i],bed[i],bed[i],mirror,b[i],ratio);
                face<false>(a[hi],a[hi],state[hi],upper,bed[hi],bed[hi],b[hi],mirror,ratio);
            }
            for(int m=0;m<n;m++){
                Flux p=b[m];
                const float input=dt*jet[m];
                p.h+=input;
                p.x+=input*shoot[m];
                p.a+=input*sourceAir;
                const float drag=1.f/(1.f+dt*tau[m]*std::sqrt(p.x*p.x+p.y*p.y)/std::max(.0049f,p.h*p.h));
                p.x*=drag;p.y*=drag;
                p.a*=1.f/(1.f+dt*dissolve);
                if constexpr(audit){
                    book->minDepth=std::min(book->minDepth,p.h);
                    book->inflow+=double(input)*dx*dx;
                    book->maxDeficit=std::max(book->maxDeficit,double(std::max(-p.h,0.f))*dx*dx);
                }
                if(p.h<1.e-5f){
                    p.h=std::max(0.f,p.h);p.x=p.y=p.a=0.f;
                }
                a[m]=p;
            }
            time+=dt;
            if constexpr(audit){book->speed=std::max(book->speed,maxC);book->time=time;book->steps++;}
        }
        for(int m=0;m<n;++m){
            const auto p=a[m];
            const float wet=ease(p.h*4.21f);
            const float r=1.f/std::max(.0001f,p.h);
            const float excess=p.h+bed[m];
            head[m]=wet*.316f*height*bump(excess*1.72f);
            u[m]=swift*p.x*r;
            v[m]=swift*p.y*r;
            air[m]=wet*sat01(p.a*r);
            if constexpr(audit){
                book->end+=double(p.h)*dx*dx;
                book->error=std::max(book->error,std::abs(wet*excess));
                book->eta+=wet*excess;
                book->crest=std::max(book->crest,std::abs(head[m]));
                book->foam=std::max(book->foam,air[m]);
                book->cells++;
            }
        }
    }
};
}
