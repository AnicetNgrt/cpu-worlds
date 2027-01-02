#pragma once
#include "parts.hpp"
// Included in peri::geo after the solar atlas. All light fits use the
// existing atmospheric solution and the same simulation time as the view.
namespace skylight {
using shadeworld::D;
constexpr int lanes=sizeof(F)/4;
inline D point(Vec v){return {v.x,v.y,v.z};}
inline F packet(const float* p){F x;std::memcpy(&x,p,sizeof(F));return x;}
inline void extract(float* p,F x){std::memcpy(p,&x,sizeof(F));}
inline V energy(V c){return c*c;}
inline V display(V c){return V(sqrtF(c.x),sqrtF(c.y),sqrtF(c.z));}
inline V positive(V c){return V(hi(0,c.x),hi(0,c.y),hi(0,c.z));}
inline Weather medium(int id,D up,double height,double time){
    Camera c{};
    D eye=up*(planets[id][0]+height*1.e-6);
    c.nearBody=id;
    c.nearEye[0]=eye.x;c.nearEye[1]=eye.y;c.nearEye[2]=eye.z;
    c.time=float(time);
    // Keep the receiver's world sub-tick in the synthetic weather camera.
    // The calling worker already owns the astronomical time transform.
    auto& clock=c.ships[15];
    clock.id=0x31534d54;
    clock.forward.x=float(time-c.time);
    clock.forward.y=float(time-c.time-clock.forward.x);
    return Weather(c,id);
}
inline V trace(const Weather& sky,V d,F footprint=.0027f){
    V color(0);
    sky.apply(d,128.f,footprint,color,0.f);
    return color;
}
struct Expansion {
    // Radial polynomials and the first three azimuthal orders are
    // orthogonal under uniform t = sqrt(cosine), treating the long
    // optical path at the horizon more densely than the zenith.
    Vec east,north,zenith;
    Vec color[16]{},diffuse[9]{};
    static constexpr int sectors=16;
    static constexpr int rings=8;
    static constexpr double positions[rings]={
        .0198550717512319,.101666761293187,.237233795041836,.408282678752175,
        .591717321247825,.762766204958164,.898333238706813,.980144928248768};
    static constexpr double weights[rings]={
        .0506142681451881,.111190517226687,.156853322938944,.181341891689181,
        .181341891689181,.156853322938944,.111190517226687,.0506142681451881};
    static constexpr int packets=sectors*rings/lanes;
    // The azimuth of the brightest lobe can cross a quadrature cell.
    // Sample its actual angular support before projecting it onto the
    // low-order basis. The radial measure of the projection is d sqrt(z),
    // so the cumulative radial weights partition its whole hemisphere.
    static V receive(const Weather& sky,D n,D u,D v,int i,int first,V d){
        V c=energy(trace(sky,d));
        if(sky.id!=0||!nearsky::there())return c;
        constexpr double turn=shadeworld::tau/sectors;
        const double t=positions[i];
        double loT=0;
        for(int j=0;j<i;j++)loT+=weights[j];
        const double hiT=loT+weights[i];
        const double deltaPhi=turn*std::sqrt(1.-t*t*t*t);
        const double deltaTheta=std::acos(loT*loT)-std::acos(hiT*hiT);
        const double span=std::sqrt(deltaPhi*deltaPhi+deltaTheta*deltaTheta);
        const F dist=lo(1.f-dot(d,sky.light),1.f-dot(d,sunlight()));
        const F adjust=smooth(float(1.-std::cos(span*1.5)),float(1.-std::cos(span*.75)),dist);
        for(unsigned bits=adjust>0.f;bits;bits&=bits-1){
            const int j=__builtin_ctz(bits);
            const double angle=(first+j+.3819660113*i)*turn;
            constexpr double q[]={.0694318442029737,.330009478207572,.669990521792428,.930568155797026};
            constexpr double w[]={.173927422568727,.326072577431273,.326072577431273,.173927422568727};
            V beam(0.f);F weight(0.f);
            for(int y=0;y<4;y++){
                const double t_=loT+weights[i]*q[y],z=t_*t_,r=std::sqrt(std::max(0.,1.-z*z));
                for(int x=0;x<4;x++){
                    const double a=angle+turn*(q[x]-.5);
                    const D sample=n*z+(u*std::cos(a)+v*std::sin(a))*r;
                    const int k=4*y+x;
                    beam.x.v[k]=float(sample.x);beam.y.v[k]=float(sample.y);beam.z.v[k]=float(sample.z);
                    weight.v[k]=float(w[x]*w[y]);
                }
            }
            const V sum=energy(trace(sky,beam))*weight;
            auto blend=[&](F& target,F child){
                target.v[j]+=adjust.v[j]*(_mm512_reduce_add_ps(child.v)-target.v[j]);
            };
            blend(c.x,sum.x);blend(c.y,sum.y);blend(c.z,sum.z);
        }
        return c;
    }
    struct Projection {
        alignas(64) float red[rings][sectors],green[rings][sectors],blue[rings][sectors];
        void sample(const Weather& atmosphere,D n,D pole,int k){
            D u=pole.cross(n).unit(),v=n.cross(u);
            int i=k/(sectors/lanes),first=k*lanes%sectors;
            double t=positions[i],z=t*t,radius=std::sqrt(1-z*z);
            alignas(64) float dx[lanes],dy[lanes],dz[lanes];
            for(int j=0;j<lanes;++j){
                double a=(first+j+.3819660113*i)*shadeworld::tau/sectors;
                D d=n*z+(u*std::cos(a)+v*std::sin(a))*radius;
                dx[j]=float(d.x);dy[j]=float(d.y);dz[j]=float(d.z);
            }
            V d(packet(dx),packet(dy),packet(dz));
            V light=receive(atmosphere,n,u,v,i,first,d);
            extract(red[i]+first,light.x);
            extract(green[i]+first,light.y);
            extract(blue[i]+first,light.z);
        }
    };
    void project(const Weather& weather,D n,D pole=D{0,1,0},const Projection* recorded=nullptr){
        D u=pole.cross(n).unit(),v=n.cross(u);
        east=u.single();north=v.single();zenith=n.single();
        D hemi[16]{},lambert[9]{};
        for(int i=0;i<rings;++i){
            double t=positions[i],z=t*t;
            double radius=std::sqrt(1-z*z),r=std::sqrt(1-z);
            alignas(64) float dx[sectors],dy[sectors],dz[sectors];
            alignas(64) float red[sectors],green[sectors],blue[sectors];
            double ca[sectors],sa[sectors];
            for(int j=0;j<sectors;++j){
                double a=(j+.3819660113*i)*shadeworld::tau/sectors;
                ca[j]=std::cos(a);sa[j]=std::sin(a);
                D d=n*z+(u*ca[j]+v*sa[j])*radius;
                dx[j]=float(d.x);dy[j]=float(d.y);dz[j]=float(d.z);
            }
            if(recorded){
                std::memcpy(red,recorded->red[i],sizeof(red));
                std::memcpy(green,recorded->green[i],sizeof(green));
                std::memcpy(blue,recorded->blue[i],sizeof(blue));
            }else for(int j=0;j<sectors;j+=lanes){
                V d(packet(dx+j),packet(dy+j),packet(dz+j));
                V light=receive(weather,n,u,v,i,j,d);
                extract(red+j,light.x);extract(green+j,light.y);extract(blue+j,light.z);
            }
            for(int j=0;j<sectors;++j){
                D light{red[j],green[j],blue[j]};
                double x=r*ca[j],y=r*sa[j];
                double w=weights[i]/sectors;
                double basis[]={1.,3*(2*t-1),5*(6*t*t-6*t+1),3*x,3*y,
                        (960./19.)*x*(t-.375),(960./19.)*y*(t-.375),
                        3.75*(x*x-y*y),7.5*x*y,
                     -140+1680*t-4200*t*t+2800*t*t*t,
                     x*(96.25-700*t+831.25*t*t),
                     y*(96.25-700*t+831.25*t*t),
                     (x*x-y*y)*(-25.9259259259+82.962962963*t),
                     (2*x*y)*(-25.9259259259+82.962962963*t),
                     (x*(x*x-3*y*y))*(4.375),
                     (y*(3*x*x-y*y))*(4.375)};
                // Diffuse clamped cosine convolution. Sky below the
                // geological horizon is excluded from the sphere.
                double a=dx[j],b=dy[j],c=dz[j];
                double sh[]={1.,2*a,2*b,2*c,1.875*(a*a-c*c),1.875*(b*b-c*c),
                           3.75*a*b,3.75*b*c,3.75*c*a};
                sh[0]+=1.875*(c*c-1./3.);
                for(int k=0;k<16;++k)hemi[k]=hemi[k]+light*(basis[k]*w);
                for(int k=0;k<9;++k){
                    lambert[k]=lambert[k]+light*(t*sh[k]*w);
                }
            }
        }
        for(int i=0;i<16;++i)color[i]=hemi[i].single();
        for(int i=0;i<9;++i)diffuse[i]=lambert[i].single();
    }
    inline V specular(V ray,F width)const{
        F z=sat(dot(ray,V(zenith)));
        // A circular lobe cut by a local horizon is not symmetric.
        // Approximate the first two moments of cos(theta) using a
        // truncated normal and a rational inverse Mills ratio. Sampling
        // the radial terms at the shifted mean avoids a bright wide rim.
        F w=lo(.65f,width),p=sq(w);
        F mean=z*(1-p*(1-.331f*p));
        F variance=p*hi(0,1-sq(z)-p*(1.28f-2.27f*sq(z)));
        F spread=sqrtF(hi(1.e-12f,variance));
        F r=lo(4.5f,mean/spread);
        F mills=.797885f*bell(.606f*r+.649f)/(bell(.649f));
        mills=mills*smooth(4.3f,2.1f,r);
        F corrected=sat(mean+spread*mills);
        F delta=variance*hi(0,1-r*mills-sq(mills));
        F t=sqrtF(corrected)*(1-.132f*sat(delta/(.0000001f+sq(corrected))));
        F inv=(1-p*(1-.331f*p)-z*w*mills)/sqrtF(1+corrected);
        F x=dot(ray,V(east))*inv,y=dot(ray,V(north))*inv;
        V first=V(color[1])*(2*t-1)+V(color[3])*x+V(color[4])*y;
        F cross=t-.375f-.45f*delta/sqrtF(.003f+corrected);
        V second=V(color[2])*(6*(corrected-t)+1)+(V(color[5])*x+V(color[6])*y)*cross
               +(V(color[7])*(x*x-y*y)+V(color[8])*(2*x*y))*(1-p);
        V skew=V(color[9])*((-.05f+.6f*t-1.5f*corrected+t*(corrected+.39f*delta/hi(.001f,corrected)))) +
               V(color[10])*(x*(0.1157894737f-0.8421052632f*t+corrected)) +
               V(color[11])*(y*(0.1157894737f-0.8421052632f*t+corrected)) +
               V(color[12])*((x*x-y*y)*(-0.3125000000f+t)) +
               V(color[13])*((2*x*y)*(-0.3125000000f+t)) +
               V(color[14])*((x*(x*x-3*y*y))) +
               V(color[15])*((y*(3*x*x-y*y)));
        return positive(V(color[0])+first+second+skew*(1/(1+12*p)));
    }
    inline V ambient(V normal)const{
        F x=normal.x,y=normal.y,z=normal.z;
        V beam=V(diffuse[0])+V(diffuse[1])*x+V(diffuse[2])*y+V(diffuse[3])*z;
        beam=beam+(V(diffuse[4])*x+V(diffuse[6])*y+V(diffuse[8])*z)*x;
        beam=beam+(V(diffuse[5])*y+V(diffuse[7])*z)*y;
        return positive(beam);
    }
};
// Continuity at the angular frame's coordinate poles. Rotate all
// nonzero azimuthal orders back into this expansion before blending.
inline void blendAtPole(Expansion& p,const Expansion& q,double weight){
    Vec aligned[16];
    for(int j=0;j<16;++j)aligned[j]=q.color[j];
    double c=point(q.east).scalar(point(p.east));
    double s=point(q.east).scalar(point(p.north));
    auto turn=[&](int i,double x,double y){
        D a=point(q.color[i]),b=point(q.color[i+1]);
        aligned[i]=(a*x-b*y).single();
        aligned[i+1]=(a*y+b*x).single();
    };
    double c2=c*c-s*s,s2=2*s*c;
    turn(3,c,s);turn(5,c,s);turn(10,c,s);
    turn(7,c2,s2);turn(12,c2,s2);
    turn(14,c*c2-s*s2,s*c2+c*s2);
    auto blend=[&](Vec x,Vec y){return (point(x)*(1.-weight)+point(y)*weight).single();};
    for(int j=0;j<16;++j)p.color[j]=blend(p.color[j],aligned[j]);
    for(int j=0;j<9;++j)p.diffuse[j]=blend(p.diffuse[j],q.diffuse[j]);
}
#include "sea-arc.hpp"
struct Dome: Expansion {
    std::unique_ptr<SeaArc> arc;
    float overhead=1;
    struct Location {
        Vec up;
        float altitude;
        double time;
        float phase;
        int id;
        uint32_t version;
        unsigned weather;
        // The same instant and weather can illuminate two different
        // skies. Keep the mechanical time for all physical sampling.
        double stellarDate,stellarRate;
        bool same(const Location& b)const{
            return id==b.id&&altitude==b.altitude&&phase==b.phase&&version==b.version&&weather==b.weather&&time==b.time&&
                  stellarDate==b.stellarDate&&stellarRate==b.stellarRate&&
                  std::memcmp(&up,&b.up,sizeof(Vec))==0;
        }
    };
    // Transmittance between the primary photosphere and this site.
    // Cloud segments and gas scales are the same ones seen by the eye.
    static F transmission(const Weather& sky){
        V d=key();
        F t=-dot(sky.p,d);
        if(!any(t<0))return 0;
        if(sky.id==0&&nearsky::there()){
            // Solar transmission for this station. Give the detector
            // the solid angle of the photosphere and the same three-
            // dimensional water and ice that light the sky dome.
            const F at[2]={0.f,128.f};
            F rows[2*nearsky::fields];
            const float width=1.77245385f*sky.eclipse.apparent;
            nearsky::look(sky.p,sky.altitude,d,d,width,sky.seconds,at,rows,1);
            return rows[nearsky::fields+4];
        }
        V q=sky.p+d*t;
        F r2=dot(q,q);
        F in=hi(0,t+sqrtF(sq(sky.R+sky.inner)-r2));
        F out=hi(in,t+sqrtF(sq(sky.R+sky.outer)-r2));
        F cover=1,range=0;
        V radiance(0);
        sky.column(d,in,out,.00585f,radiance,cover,range);
        if(sky.id==0)return cover;
        F extent=t+sqrtF(sq(sky.R+sky.air)-r2);
        // Composite midpoint rule with squared intervals resolves the
        // short aerosol path immediately above the receiver.
        F tau=0;
        const bool fire=sky.id==3;
        for(int i=0;i<16;++i){
            F a=extent*(i*i/256.f),b=extent*((i+1)*(i+1)/256.f);
            F altitude=hi(0,sqrtF(r2+sq(t-.5f*(a+b)))-sky.R-.0079f);
            F gas=transmit(altitude*(fire?90.f:97.f));
            F dust=transmit(altitude*(fire?248.f:360.f));
            tau=tau+(b-a)*((fire?21.f:14.5f)*gas+(fire?48.f:17.f)*dust);
        }
        F power=cover*transmit(tau);
        return mask(power,t<0);
    }
    // One packet of lattice nodes near the eye.
    struct Nodes {
        alignas(64) float x[lanes],y[lanes],z[lanes];
        int index[lanes];
        int count=0;
    };
    // A window on a global Cartesian lattice. Each site is projected
    // radially onto five heights around the planet, preserving continuity
    // across cube boundaries and over the poles.
    template<int step> struct Field {
        static constexpr int side=8,stride=side*side*side,levels=5;
        static constexpr float spacing=float(step),layer=3072.f,base=1776.f;
        float watts[levels*stride]{};
        Vec origin;
        // The nodes to be lit, in packets. Each packet is independent.
        std::vector<Nodes> nodes(const Weather& sky,D n){
            double scale=sky.R*1.e6/spacing;
            double x0=std::floor(n.x*scale)-3,y0=std::floor(n.y*scale)-3,z0=std::floor(n.z*scale)-3;
            origin={float(x0),float(y0),float(z0)};
            std::vector<Nodes> all;
            if(n.scalar(shadeworld::solar)<-.051)return all;
            // A three-cell receiver halo fits completely inside this block.
            // Skip nodes farther from the eye or the surface than their
            // eight supporting cells, without depending on packet width.
            D eye=n*scale;
            for(int i=0;i<stride;++i){
                D p{x0+(i&7),y0+((i>>3)&7),z0+(i>>6)};
                D delta=p-eye;
                if(delta.scalar(delta)>21.86||std::abs(delta.scalar(n))>1.82)continue;
                D a=p.unit();
                if(all.empty()||all.back().count==lanes)all.emplace_back();
                auto& q=all.back();
                q.x[q.count]=float(a.x);q.y[q.count]=float(a.y);q.z[q.count]=float(a.z);
                q.index[q.count++]=i;
            }
            if(!all.empty()){
                auto& q=all.back();
                for(int i=q.count;i<lanes;i++){
                    q.x[i]=q.x[0];q.y[i]=q.y[0];q.z[i]=q.z[0];
                }
            }
            return all;
        }
        // air: the caller's own copy of the site's weather.
        void light(Weather& air,const Nodes& q){
            V axis(packet(q.x),packet(q.y),packet(q.z));
            for(int level=0;level<levels;level++){
                float h=(base+level*layer)*1.e-6f;
                air.p=axis*(air.R+h);
                air.altitude=h;
                F fraction=transmission(air);
                alignas(64) float part[lanes];extract(part,fraction);
                for(int j=0;j<q.count;++j)watts[level*stride+q.index[j]]=part[j];
            }
        }
        inline F lookup(V n,F h,float r)const{
            auto load=[&](F cell){
#ifdef __AVX512F__
                return F(_mm512_i32gather_ps(toI(cell),watts,4));
#else
                return F(_mm512_i32gather_ps(watts,toI(cell),4));
#endif
            };
            V p=n*(r/spacing)-V(origin);
            auto coordinate=[](F a){return lo(6.f,hi(floorF(a),0));};
            F ix=coordinate(p.x),iy=coordinate(p.y),iz=coordinate(p.z);
            F u=sat(p.x-ix),v=sat(p.y-iy),w=sat(p.z-iz);
            F z=(h-base)*(1/layer);
            F l=lo(3,hi(floorF(z),0)),t=sat(z-l);
            F first=sel(u>v,sel(u>w,1,64),sel(v>w,8,64));
            F second=sel(u>v,sel(v>w,9,65),sel(u>w,9,72));
            F low=lo(lo(u,v),w),high=hi(hi(u,v),w),mid=u+v+w-low-high;
            F i=ix+iy*8+iz*64+l*512;
            auto at=[&](F j){
                F a=load(j),b=load(j+first),c=load(j+second),d=load(j+73);
                return a+(b-a)*high+(c-b)*mid+(d-c)*low;
            };
            return mix(at(i),at(i+512),t);
        }
    };
    Field<4096> fine;
    Field<20480> coarse;
    Location site{};
    std::once_flag ready;
    Expansion low,high;
    static void layerAt(Expansion& p,const Weather& atmosphere,D axis,const Projection* data=nullptr){
        double cap=std::abs(axis.y);
        if(cap>.999)p.project(atmosphere,axis,D{1,0,0},data);
        else{
            p.project(atmosphere,axis,D{0,1,0},data);
            if(cap>.981){
                double w=(cap-.981)/.018;
                Expansion q;
                q.project(atmosphere,axis,D{1,0,0},data?data+1:nullptr);
                blendAtPole(p,q,w*w*(3-2*w));
            }
        }
    }
    // Rendering a narrow strip must not force a single core to trace
    // all three hemispheres and the low-sun reflection patch while the
    // other available cores wait. Existing workers can claim packets of
    // one shared solve. Keep the final basis sum in its original order.
    struct Marine {
        static constexpr int capacity=1+6*packets+SeaArc::packets;
        D axis;
        Weather sky[3];
        std::unique_ptr<Weather> shore;
        Projection fields[3][2];
        SeaArc::Grid specular;
        int layers,air,total;
        std::atomic<int> next{0};
        std::once_flag work[capacity];
        Marine(D n,double time):axis(n),
            sky{medium(0,n,8050.f,time),medium(0,n,5400.f,time),medium(0,n,11100.f,time)}{
            double angle=axis.scalar(shadeworld::solar);
            if(angle>-.207 && angle<.511)
                shore=std::make_unique<Weather>(medium(0,n,7793.f,time));
            double cap=std::abs(axis.y);
            layers=cap>.981&&cap<=.999?6:3;
            air=packets*layers;
            total=1+air+(shore?SeaArc::packets:0);
        }
        void tracePacket(int i,Dome& target){
            std::call_once(work[i],[&](){
                if(!i){target.overhead=transmission(sky[0]).v[0];return;}
                int k=i-1;
                // Submit long grazing paths from both integrals first.
                if(shore){
                    int j=k/2;
                    if(j<air&&j<SeaArc::packets){
                        if(k&1){specular.sample(*shore,axis,j);return;}
                        k=j;
                    }else if(air>SeaArc::packets)k-=SeaArc::packets;
                    else {specular.sample(*shore,axis,k-air);return;}
                }
                int which=k%layers,j=which%3,extra=which/3;
                D pole=extra||std::abs(axis.y)>.999?D{1,0,0}:D{0,1,0};
                fields[j][extra].sample(sky[j],axis,pole,k/layers);
            });
        }
    };
    // The same for Vesper and Glacia: three hemispheres and the two
    // lattices of sunlight, in pieces for all arriving workers.
    struct Inland {
        D axis;
        Weather sky[3];
        Projection fields[3][2];
        std::vector<Nodes> near,wide;
        int layers,air,total;
        Inland(Dome& target,const Location& site):axis(point(site.up).unit()),
            sky{medium(site.id,axis,site.altitude,site.time),medium(site.id,axis,5400.f,site.time),medium(site.id,axis,11100.f,site.time)}{
            near=target.fine.nodes(sky[0],axis);
            wide=target.coarse.nodes(sky[0],axis);
            double cap=std::abs(axis.y);
            layers=cap>.981&&cap<=.999?6:3;
            air=packets*layers;
            total=air+int(near.size()+wide.size());
        }
    };
    std::unique_ptr<Inland> inland;
    pieces::Crew crew;
    std::once_flag start;
    std::atomic<bool> complete{false};
    std::unique_ptr<Marine> marine;
    void collaborate(){
        if(complete.load(std::memory_order_acquire))return;
        ephemeris::Scope scope(site.id,site.time);
        if(site.id!=0){
            std::call_once(start,[&](){inland=std::make_unique<Inland>(*this,site);});
            auto& job=*inland;
            std::optional<Weather> own;
            crew.run(job.total,[&](int i){
                if(i<job.air){                      // the long grazing paths first
                    int which=i%job.layers,j=which%3,extra=which/3;
                    D pole=extra||std::abs(job.axis.y)>.999?D{1,0,0}:D{0,1,0};
                    job.fields[j][extra].sample(job.sky[j],job.axis,pole,i/job.layers);
                    return;
                }
                if(!own)own.emplace(job.sky[0]);
                const size_t k=size_t(i-job.air);
                if(k<job.near.size())fine.light(*own,job.near[k]);
                else coarse.light(*own,job.wide[k-job.near.size()]);
            },[&](){
                layerAt(*this,job.sky[0],job.axis,job.fields[0]);
                layerAt(low,job.sky[1],job.axis,job.fields[1]);
                layerAt(high,job.sky[2],job.axis,job.fields[2]);
                complete.store(true,std::memory_order_release);
            });
            return;
        }
        std::call_once(start,[&](){marine=std::make_unique<Marine>(point(site.up).unit(),site.time);});
        auto& job=*marine;
        for(;;){
            int i=job.next.fetch_add(1,std::memory_order_relaxed);
            if(i>=job.total)break;
            job.tracePacket(i,*this);
        }
        std::call_once(ready,[&](){
            // Acquire every result. A task whose claimant was preempted
            // before entering call_once may also be completed here.
            for(int i=0;i<job.total;i++)job.tracePacket(i,*this);
            layerAt(*this,job.sky[0],job.axis,job.fields[0]);
            layerAt(low,job.sky[1],job.axis,job.fields[1]);
            layerAt(high,job.sky[2],job.axis,job.fields[2]);
            if(job.shore)arc=std::make_unique<SeaArc>(job.axis,job.specular);
            complete.store(true,std::memory_order_release);
        });
    }
    IN_AIR static std::shared_ptr<const Dome> forGround(const Frame& f,double time)
#ifdef PART_AIR
    {
        if(f.id==0){if(f.altitude>=84000.f)return {};}
        else if(f.id<3||f.id>4||f.altitude>=152000.f)return {};
        const auto& state=atmosphere::fields[0];
        Location key{f.up,8050.f,time,state.valid()?state.preciseFraction(time):0,f.id,state.active,::synoptic::revision(),
                     ephemeris::solarTime(time),ephemeris::solarSpeed()};
        struct Cell{std::shared_ptr<Dome> entry;uint64_t used=0;};
        static Cell cells[12];
        static std::mutex guard;
        static uint64_t stamp=0;
        std::shared_ptr<Dome> out;
        {
            std::lock_guard<std::mutex> hold(guard);
            Cell* slot=cells;
            for(auto& c:cells){
                if(c.entry&&c.entry->site.same(key)&&!c.entry->crew.failed()){slot=&c;break;}
                if(c.used<slot->used)slot=&c;
            }
            if(!slot->entry||!slot->entry->site.same(key)||slot->entry->crew.failed()){
                slot->entry=std::make_shared<Dome>();
                slot->entry->site=key;
            }
            slot->used=++stamp;
            out=slot->entry;
        }
        out->collaborate();
        return out;
    }
#else
    ;
#endif
};
struct Illumination {
    V environment,ambient;
};
// The light of Glacia's clear sky on level ground, from the same tables as the air that is seen: so little stands over it that shade is dark and blue, and snow in the sun is white.
inline V thinSky(V up,F h){
    const radiometry::Coefficients air(4);const F high=hi(0.f,h*1.e-6f-radiometry::base(4));
    auto from=[&](V star,V power){const F mu=dot(up,star);return power*air.read(high,mu,radiometry::albedo(4),radiometry::solar<4>().light(F(0.f),mu)).sky;};
    return from(key(),radiometry::primary())+from(sunlight(),radiometry::amber());
}
// Orbital cone transport. The cloud shell and the gas optical heights
// follow Weather::apply. One tangent sample stands for the wider volume
// seen by unresolved specular and ambient lobes.
inline Illumination orbital(const Frame& f,V up,V normal,V ray,F h,F width){
    const bool fire=f.id==3;
    const V k=key();
    const float top=fire?.042f:.0316f,bottom=fire?.0051f:.0078f;
    const float radius=f.r*1.e-6f;
    F height=h*1.e-6f;
    F radial=radius+height;
    F sun=dot(up,k),z=sat(dot(up,ray)),mu=dot(ray,k);
    F day=smooth(-.141f,.077f,sun),dusk=smooth(.214f,-.024f,sun);
    const V base=LightTransport::zenith(f.id),rim=LightTransport::horizon(f.id);
    V primary=mix(V(1,.942f,.821f),V(1.32f,.457f,.117f),dusk);
    F w=sq(width),blur=width*sat(1-sq(z));
    F effective=sat(z*(1-w*(1-.331f*w))+.74f*blur*sq(blur)/hi(1.e-7f,sq(blur)+2*sq(z)));
    F cosine=dot(normal,up);
    F angle=dot(k,normal);
    F delta=hi(0,height-.0079f);
    F gas=transmit((fire?90.f:200.f)*delta);
    F dust=transmit((fire?248.f:400.f)*delta);
    F extra=hi(0,.0079f-height);
    F column=(fire?.01201f:.005f)*gas+extra*1.1f;
    F aerosol=(fire?.00278f:.0025f)*dust+extra*(fire?.733f:1.f);
    F vertical=(fire?21.f:5.9f)*column+(fire?48.f:32.f)*aerosol;
    F exposure=72*column+202*aerosol;
    auto atmosphere=[&](F slope,F scatter,F variance,F haze){
        F sunward=sat(.5f+.5f*scatter);
        F forward=1-scatter;
        F phase=.012f/(.012f+forward+variance)+.12f/(.248f+forward+variance);
        V sunset=mix(rim,V(1,.477f,.239f),dusk*(.28f+.68f*sq(sunward)));
        V sky=mix(base*(.927f+.164f*(sq(scatter)+variance)),sunset,haze);
        sky=sky+primary*(phase*(.214f+.132f*haze));
        sky=mix(V(.007f,.019f,.047f)+base*(.07f+.126f*haze),sky,day);
        F secant=(1+.224f*sq(1-slope))/sqrtF(.00189f+sq(slope));
        F gain=mix(1-transmit(vertical*secant),sqrtF(1-transmit(exposure*secant)),day);
        return sky*gain;
    };
    // Approximate the RMS rim radiance over a truncated Gaussian
    // cone. Tangent rays see the longest path through gas and dust.
    F haze=.093f/(.093f+effective)+(fire?.142f:.109f)*w/(.0153f+w+.615f*sq(z));
    V sky=atmosphere(effective,mu,w,haze);
    F tilt=1-cosine;
    F rimMean=.145f+tilt*(.107f+.011f*tilt);
    F rms=fire?.021f+.035f*tilt:.013f+.017f*tilt;
    V diffuse=atmosphere(.617f-.167f*tilt,.296f*sun+.389f*angle,
                         .189f,rimMean+rms);
    V clear=energy(diffuse);
    if(!fire){
        clear=thinSky(up,h);
        diffuse=display(clear);
    }
    const auto& state=atmosphere::fields[0];
    if(state.valid()){
        F high=hi(.0007f,top-height),low=hi(0,bottom-height);
        F lit=smooth(-.11f,.23f,sun);
        V tint=fire?V(.87f,.52f,.392f):V(.95f,.97f,1);
        V indirect=mix(V(.022f,.038f,.082f),V(.18f,.248f,.394f),lit);
        V fill=mix(V(.076f,.086f,.132f),tint,lit);
        F phase=.027f/(1.06f-mu+w)+.25f*sq(mu);
        V direct=tint*(lit*(.78f+.27f*phase));
        float shift=f.now*.000031f;
        V offset(shift,.12f*shift,-.65f*shift);
        F inv=1/sqrtF(.0057f+sq(effective));
        F measure=(fire?21.8f:55.f)*(high-low);
        V diffuseSource(0);
        F opacity=0;
        for(float fraction:{.631f,.274f}){
            F shell=mix(low,high,fraction),v=radial*effective;
            F disc=shell*(2*radial+shell);
            F t=disc/(sqrtF(v*v+disc)+v);
            V pos=up*radial+ray*t;
            auto cell=met::planet(f.id,state.fraction(f.now),norm(pos),height+shell);
            V body=(pos+offset)*V(9.7f,11.3f,9.7f);
            F lowBand=noise(body);
            F field=1.5f*cell.liquid-.397f+.42f*lowBand+.268f*noise(body*2.9f+V(lowBand,.53f*lowBand,-.6f*lowBand));
            F cloud=smooth(-.209f,.634f,field);
            F path=measure*cloud;
            F overhead=cell.light*transmit(cloud*.68f/(.37f+hi(0,sun)));
            F scatter=.688f+.192f*sqrtF(cell.light);
            V source=indirect*scatter+direct*(.06f+1.12f*overhead)+fill*(.83f*cell.indirect);
            if(fire)source=source+V(.76f,.174f,.026f)*(hi(0,cell.heat-.50f)*(1-fraction)*.68f);
            F flux=transmit(vertical*inv*(fraction+.376f));
            V layer=mix(V(0),sky,.42f+.58f*day);
            sky=mix(sky,mix(layer,source,flux),1-transmit(path*inv));
            F cover=1-transmit(path*1.613f);
            diffuseSource=mix(diffuseSource,source,cover);
            opacity=mix(opacity,1,cover);
        }
        diffuse=diffuse*(1-opacity)+mix(diffuse*(.42f+.58f*day)*opacity,diffuseSource,transmit(vertical*1.19f));

    }
    return {energy(sky),(fire?energy(diffuse):clear)*(.5f+.5f*cosine)};
}

inline Illumination sample(const Frame& f,V dp,V up,V normal,V ray,F h,F width){
    if(!f.dome)return orbital(f,up,normal,ray,h,width);
    // Vertical moments are projected at three altitudes. Interpolate
    // low angular orders at the receiver's true elevation, avoiding
    // a camera-dependent change in illumination on uneven ground.
    F range=dot(dp,dp);
    F local=smooth(47200.f*47200.f,4900.f*4900.f,range)*smooth(84000.f,37000.f,f.altitude);
    if(!any(local>0))return orbital(f,up,normal,ray,h,width);
    auto& p=*f.dome;
    Illumination near{p.specular(ray,width),p.ambient(normal)};
    F lower=sat((8050.f-h)*(1.f/2650.f)),higher=sat((h-8050.f)*(1.f/3050.f));
    auto variation=[&](Vec centre,Vec low,Vec high){
        return (V(low)-V(centre))*lower+(V(high)-V(centre))*higher;
    };
    auto skyDelta=[&](int i){return variation(p.color[i],p.low.color[i],p.high.color[i]);};
    auto fillDelta=[&](int i){return variation(p.diffuse[i],p.low.diffuse[i],p.high.diffuse[i]);};
    F z=sat(dot(ray,V(p.zenith)));
    F t=sqrtF(z+(1-z)*.53f*width);
    V sky=skyDelta(0)+skyDelta(1)*(2*t-1);
    V fill=fillDelta(0)+fillDelta(1)*normal.x+fillDelta(2)*normal.y+fillDelta(3)*normal.z;
    near.environment=positive(near.environment+sky);
    near.ambient=positive(near.ambient+fill);
    if(!any(local<1))return near;
    auto far=orbital(f,up,normal,ray,h,width);
    auto blend=[&](V a,V b){return sel(local<1,mix(b,a,local),a);};
    return {blend(near.environment,far.environment),blend(near.ambient,far.ambient)};
}
inline V mirror(const Frame& f,V dp,V up,V normal,V ray,F h,F width){
    return display(sample(f,dp,up,normal,ray,h,width).environment);
}
// Integrate water against the weather the camera can actually see.
// The distant integral submerges continuously into the local dome,
// so the orbital fallback never depends on which tile evaluates it.
inline V surfaceSky(const Frame& f,V dp,V up,V ray,F h,F width){
    V far=LightTransport::reflection(0,up,ray,width);
    if(!f.dome)return far;
    F local=smooth(47200.f*47200.f,4900.f*4900.f,dot(dp,dp))*smooth(84000.f,37000.f,f.altitude);
    if(!any(local>0))return far;
    auto& p=*f.dome;
    V env=p.specular(ray,width);
    F low=sat((8050.f-h)*(1.f/2650.f)),high=sat((h-8050.f)*(1.f/3050.f));
    auto variation=[&](int i){
        V centre(p.color[i]);
        return (V(p.low.color[i])-centre)*low+(V(p.high.color[i])-centre)*high;
    };
    F z=sat(dot(ray,V(p.zenith)));
    F t=sqrtF(z+(1-z)*.53f*width);
    V sky=positive(env+variation(0)+variation(1)*(2*t-1));
    if(p.arc)sky=p.arc->specular(sky,ray,width,h);
    return sel(local>0,display(energy(far)*(1-local)+sky*local),far);
}
// Atmospheric transmission along the *light* path. Height, gas and
// cloud density are tied to the receiver, even when it is off camera in
// a secondary ray. The chord lengths include planetary curvature.
// What the air alone, without its clouds, leaves of the sun. angle: sine of its height; h: metres.
inline F clearBeam(bool fire,F angle,F h){
    F h0=hi(0,h-7900.f),extra=hi(0,7900.f-h)*1.e-6f;
    F gas=transmit(h0*(fire?.000086f:.0002f));
    F dust=transmit(h0*(fire?.000223f:.000400f));
    F tau=fire?.253f*gas+.207f*dust+69.f*extra:
               .0296f*gas+.08f*dust+37.9f*extra;
    F path=sqrtF(.00146f+sq(angle));
    return transmit(tau/path);
}
IN_ROCKS F directFar(const Frame& f,V n,F h)
#ifdef PART_ROCKS
{
    const bool fire=f.id==3;
    F angle=dot(n,key());
    if(!any(angle>0))return 0;
    F power=clearBeam(fire,angle,h);
    const auto& state=atmosphere::fields[0];
    if(!state.valid())return mask(power,angle>0);
    F height=h*1.e-6f;
    F r=(f.r+h)*1.e-6f;
    F y=r*hi(0,angle);
    auto chord=[&](F dz){
        F disc=dz*(2*r+dz);
        return disc/(sqrtF(y*y+disc)+y+1.e-8f);
    };
    F high=chord(hi(0,(fire?.042f:.0316f)-height));
    F low=chord(hi(0,(fire?.0051f:.0078f)-height));
    float shift=f.now*.000031f;
    V offset(shift,.12f*shift,-.65f*shift);
    F cloud=0;
    for(float a:{.271f,.632f}){
        V p=n*r+key()*mix(low,high,a);
        F radius=len(p);
        auto cell=met::planet(f.id,state.fraction(f.now),p*(1/radius),radius-f.r*1.e-6f);
        V body=(p+offset)*V(9.7f,11.3f,9.7f);
        F base=noise(body);
        F detail=noise(body*2.9f+V(base,.53f*base,-.6f*base));
        F field=1.5f*cell.liquid-.397f+.42f*base+.268f*detail;
        cloud=cloud+smooth(-.209f,.634f,field);
    }
    F cover=transmit((fire?24.f:62.f)*(high-low)*cloud);
    return mask(power*cover,angle>0);
}
#else
;
#endif

inline F direct(const Frame& f,V n,F h,V dp){
    if(!f.dome)return directFar(f,n,h);
    F r2=dot(dp,dp);
    F high=smooth(11520.f*11520.f,2550.f*2550.f,r2)*smooth(42000.f,14800.f,f.altitude);
    F low=smooth(57600.f*57600.f,13940.f*13940.f,r2)*smooth(152000.f,54000.f,f.altitude);
    F fine=any(high>0)?f.dome->fine.lookup(n,h,f.r):F(0);
    if(all(high>.9999999f))return fine;
    F coarse=any(low>0)?f.dome->coarse.lookup(n,h,f.r):F(0);
    F far=any(low<1)?directFar(f,n,h):F(0);
    F behind=sel(low<1,sel(low>0,mix(far,coarse,low),far),coarse);
    return sel(high>.9999999f,fine,sel(high>0,mix(behind,fine,high),behind));
}
// Smith's correlated masking term for an isotropic GGX interface.
// The unresolved slope variance and finite solar radius broaden
// the distribution before evaluating the normalized specular return.
inline F solar(V wi,V wo,V n,F alpha,F variance,float f0){
    F nl=sat(dot(n,wi)),nv=sat(dot(n,wo));
    V half=wi+wo;
    half=half*(1/sqrtF(hi(1.e-10f,dot(half,half))));
    F nh=sat(dot(n,half)),vh=sat(dot(wo,half));
    F a2=hi(.00008f,sq(alpha)+.386f*variance+.0000086f);
    F first=nl*sqrtF(a2+(1-a2)*sq(nv));
    F second=nv*sqrtF(a2+(1-a2)*sq(nl));
    F masking=.5f*nl/hi(.00008f,first+second);
    F fresnel=f0+(1.f-f0)*pow4(1-vh)*(1-vh);
    F density=a2/sq(1+(a2-1)*sq(nh));
    return density*fresnel*masking*smooth(0.f,.087f,nv);
}
} // namespace skylight
