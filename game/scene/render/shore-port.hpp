#pragma once
#include "parts.hpp"
// Intersect the actual quays, piles and pressure hulls with the physical
// water plane. In harbour coordinates +Y is local up. The cuts depend on
// the common city graph and replicated vessel poses, never a camera image.
namespace peri::metropolis::portwater {
using Source=colonies::Form;
using Gauge=tide::Tide;
using Edge=Gauge::Edge;
struct Plan {
    struct Point { double x,z; };
    std::vector<Edge> segments;
    static constexpr float reach=17.f;
    struct Cell { unsigned begin=0,end=0; };
    std::vector<Cell> bins;
    std::vector<unsigned> index;
    float x0=0,z0=0,scale=0;
    int nx=0,nz=0;
    float pitch=0;
    // The local tangent approximation is within a millimetre over a
    // 170 m feeder. Evaluating it at each section reduces that error.
    void cut(const Source& p){
        auto h=p.half;
        double gap=-(p.mid.x*p.mid.x+p.mid.z*p.mid.z)*(.5/10007790.)-p.mid.y;
        double slopeX=-p.mid.x/10007790.,slopeZ=-p.mid.z/10007790.;
        auto rise=[&](auto q){return q.y-slopeX*q.x-slopeZ*q.z;};
        if(std::abs(gap)>std::abs(rise(p.u))*h.x+std::abs(rise(p.v))*h.y+std::abs(rise(p.w))*h.z||
            std::min({h.x,h.y,h.z})<.012||p.type>3)return;
        // Intersect in section coordinates to avoid area loss far from
        // the port origin. Pressure lofts use all ten material planes.
        double size=h.x+h.y+h.z;
        Point r0[48]={{-size,-size},{size,-size},{size,size},{-size,size}},r1[48];
        Point* a=r0;Point* b=r1;
        int n=4;
        auto plane=[&](double u,double v,double w,double k){
            if(!n)return;
            auto normal=p.u*(u/h.x)+p.v*(v/h.y)+p.w*(w/h.z);
            double x=normal.x+normal.y*slopeX,z=normal.z+normal.y*slopeZ;
            double offset=k-normal.y*gap;
            auto room=[&](Point p){return offset-x*p.x-z*p.z;};
            int m=0;Point last=a[n-1];double before=room(last);
            for(int j=0;j<n;j++){
                Point pt=a[j];double after=room(pt);
                if((before<0)!=(after<0)){
                    double t=before/(before-after);
                    b[m++]={last.x+t*(pt.x-last.x),last.z+t*(pt.z-last.z)};
                }
                if(after>=0)b[m++]=pt;
                before=after;last=pt;
            }
            n=m;std::swap(a,b);
        };
        plane(0,1,0,1);plane(0,-1,0,1);
        if(p.type==1||p.type==2){
            // Circumscribed radial sections. Ellipsoid floats in this
            // harbour have vertical axes; scale the slice to its height.
            double width=p.type==1?1.:std::sqrt(std::max(.0,1.-gap*gap/(h.y*h.y)));
            if(width<.01)return;
            constexpr int steps=32;
            for(int i=0;i<steps;i++){
                double t=i*(6.283185307179586/steps);
                plane(std::cos(t),0,std::sin(t),width);
            }
        }else{
            auto k=p.section;
            for(double x:{-1.,1.}){
                plane(x,-k.dx-k.ox*x,0,k.x);
                plane(0,-k.dz-k.oz*x,x,k.z);
            }
            if(p.type==3)for(double x:{-1.,1.})for(double z:{-1.,1.})
                plane(x,-k.dx-k.dz+k.dc-k.ox*x-k.oz*z,z,k.x+k.z-k.cut);
        }
        if(n<3)return;
        double area=0,arc=0;
        for(int i=0;i<n;i++){
            Point p=a[i],q=a[(i+1)%n];
            area+=p.x*q.z-p.z*q.x;
            arc+=std::hypot(q.x-p.x,q.z-p.z);
        }
        if(area<.012||arc<.29)return;
        // A bore sharper than its diameter scatters towards many angles.
        // Use hydraulic width rather than camera distance for loss.
        float width=float(2.*area/arc);
        float rho=(p.type==3?.81f:p.type==0?.66f:.48f)*std::sqrt(width/(width+1.6f));
        for(int i=0;i<n;i++){
            Point here=a[i],end=a[(i+1)%n];
            double dx=end.x-here.x,dz=end.z-here.z;
            double d=std::sqrt(dx*dx+dz*dz);
            if(d>.0001)segments.push_back({float(p.mid.x+here.x),float(p.mid.z+here.z),
                float(dx/d),float(dz/d),float(d),rho});
        }
    }
    template<class Yield> void cells(const Edge& e,Yield&& emit)const{
        float ex=e.x+e.ux*e.length,ez=e.z+e.uz*e.length;
        int x=std::clamp(int((std::min(e.x,ex)-reach-x0)*scale),0,nx-1);
        int z=std::clamp(int((std::min(e.z,ez)-reach-z0)*scale),0,nz-1);
        int x1=std::clamp(int((std::max(e.x,ex)+reach-x0)*scale),0,nx-1);
        int z1=std::clamp(int((std::max(e.z,ez)+reach-z0)*scale),0,nz-1);
        for(int j=z;j<=z1;j++)for(int i=x;i<=x1;i++){
            float r,s;
            float d=Gauge::range2(e,x0+(i+.5f)*pitch,z0+(j+.5f)*pitch,r,s);
            emit(i+j*nx,d);
        }
    }
    explicit Plan(const std::vector<Source>& parts){
        for(const auto& part:parts)cut(part);
        if(segments.empty())return;
        float a=1.e7f,b=1.e7f,c=-1.e7f,d=-1.e7f;
        for(const auto& e:segments){
            a=std::min(a,e.x);b=std::min(b,e.z);
            c=std::max(c,e.x);d=std::max(d,e.z);
        }
        x0=a-reach-.12f;z0=b-reach-.12f;
        float w=c-a+2.f*reach+.24f,h=d-b+2.f*reach+.24f;
        pitch=std::max(3.5f,std::max(w,h)/1024.f);scale=1.f/pitch;
        nx=1+int(w*scale);nz=1+int(h*scale);
        bins.resize(nx*nz);
        // Distance to a segment is 1-Lipschitz. Reject it for a whole
        // bin only if it cannot be nearest anywhere, even in a corner.
        std::vector<float> r(nx*nz,(reach+.71f*pitch)*(reach+.71f*pitch));
        for(auto& e:segments)cells(e,[&](int i,float d){r[i]=std::min(r[i],d);});
        for(auto& q:r){float d=std::sqrt(q)+1.42f*pitch;q=d*d;}
        for(auto& e:segments)cells(e,[&](int i,float d){if(d<=r[i])bins[i].end++;});
        unsigned count=0;
        for(auto& q:bins){unsigned n=q.end;q.begin=q.end=count;count+=n;}
        index.resize(count);
        for(unsigned j=0;j<segments.size();j++)
            cells(segments[j],[&](int i,float d){if(d<=r[i])index[bins[i].end++]=j;});
    }
    // Coherent rays visit the same hydraulic cell. Stream its compact
    // edge range once and use a strict nearest test in insertion order,
    // preserving corner ties including ties with a moving pressure hull.
    struct Closest {F d=reach*reach,u=0,v=0,rho=0;};
    void at(F x,F z,F pixel,Closest& best)const{
        if(!nx)return;
        F i=(x-x0)*scale,j=(z-z0)*scale;
        auto active=(pixel<6.f)&(i>-1.f)&(j>-1.f)&(i<float(nx))&(j<float(nz));
        if(!any(active))return;
        F cell=sel(active,toF(addi(toI(i),muli(toI(j),nx))),F(-1));
        for(unsigned n=0;n<sizeof(F)/4;n++){
            float id=cell.v[n];
            if(!(id>=0.f))continue;
            auto group=absF(cell-id)<.5f;
            auto r=bins[unsigned(id)];
            for(unsigned k=r.begin;k<r.end;k++){
                const Edge& e=segments[index[k]];
                F dx=x-e.x,dz=z-e.z;
                F a=lo(e.length,hi(0.f,dx*e.ux+dz*e.uz));
                F u=dx-a*e.ux,v=dz-a*e.uz;
                F sqr=u*u+v*v;
                auto nearer=group&(sqr<best.d);
                best.d=sel(nearer,sqr,best.d);
                best.u=sel(nearer,u,best.u);
                best.v=sel(nearer,v,best.v);
                best.rho=sel(nearer,F(e.rho),best.rho);
            }
            if(all(group))break;
            cell=sel(group,F(-1),cell);
        }
    }
};
// Finite-depth gravity-wave response in the instantaneous hull frame.
// A steady pressure source excites modes satisfying
//    (U k cos theta)^2 = g k tanh(k h).
// The two end pressure distributions superpose before lighting. The
// group velocity sets each mode's support and along-track spreading.
// Propeller wash is short-lived air in the water, not white emission.
struct Wake {
    using Actor=civic::Actor;
    static constexpr int W=112,H=312,lanes=sizeof(F)/4;
    static constexpr float cell=.75f,bow=46.97f,halfBeam=10.36f,head=59.25f;
    static constexpr float gravity=9.81f;
    float x,z,u,v,speed;
    alignas(64) float elevation[H*W]{},air[H*W]{};
    static float depthAt(const Actor& a){
        using namespace civic::haven;
        auto at=up*(civic::haven::radius*1.e-6)+east*(a.p.x*1.e-6)+seaward*(a.p.z*1.e-6);
        geo::Frame f;
        f.init(0,at.x,at.y,at.z);
        return std::clamp(7790.f-f.level-f.bedOffset,1.f,160.f);
    }
    // Motion is independent of the direction the ferry's bow happens
    // to point in. The common solver runs double-ended sea shuttles.
    static int travel(const Actor& a,double t){
#if defined(PERI_CIVIC)
        const auto q=civic::traffic::timeline(2).window(t);
        if(!q.before.stats.sequence)return 0;
        const unsigned tag=a.id|(unsigned(a.kind)<<28);
        auto where=[&](const auto& frame)->const civic::traffic::Stamp*{
            auto i=std::lower_bound(frame.people.begin(),frame.people.end(),tag,
                [](const auto& p,unsigned key){return p.tag<key;});
            return i==frame.people.end()||i->tag!=tag?nullptr:&*i;
        };
        auto* p=where(q.before);
        auto* r=where(q.now);
        if(p&&r){
            float along=(r->x-p->x)*a.forward.x+(r->z-p->z)*a.forward.z;
            return along>1.f?1:along< -1.f?-1:0;
        }
#endif
        return 0;
    }
    explicit Wake(const Actor& actor,int direction):x(actor.p.x),z(actor.p.z),
        u(direction*actor.forward.x),v(direction*actor.forward.z),speed(actor.speed){
        const double sub=depthAt(actor);
        const double fr2=speed*speed/(gravity*sub);
        const double pressure=std::min(.89f,.149f*speed*speed/gravity);
        const double taper=geo::shoal::ramp((speed-.78f)/1.07f);
        // Sum angular pressure modes with separated horizontal basis.
        constexpr int rays=56;
        struct Wave { float lateral[W],axial[H],strength; };
        alignas(64) static thread_local Wave bands[rays];
        float norm=0;
        double wedge=0;
        for(int i=0;i<rays;++i){
            auto& m=bands[i];m.strength=0;
            const double a=(i+.5)*(1.203/rays),c=std::cos(a),s=std::sin(a);
            double b=fr2*c*c;
            if(b>=1||b<=0)continue;
            double kh=1./b;
            for(int j=0;j<7&&kh<16.;++j){
                double t=std::tanh(kh);
                kh-= (b*kh-t)/(b-1+t*t);
            }
            double k=kh/sub,kx=k*c,ky=k*s;
            double cg=.5*(1.+(kh<16.?2.*kh/std::sinh(2.*kh):0.));
            wedge=std::max(wedge,cg*s*c/(1.-cg*c*c));
            // The broad shoulder and the bulb filter the smallest ripples.
            double gain=std::exp(-.5*(1.63*1.63*ky*ky+.69*.69*kx*kx));
            gain*=geo::shoal::ramp(float((3.83-k)*.97));
            if(gain<.0001)continue;
            m.strength=float(gain);
            norm+=m.strength;
            // Phase recurrence prevents trig tables growing with area.
            auto phase=[](float* out,int n,double angle,double step){
                double c=std::cos(angle),s=std::sin(angle);
                const double u=std::cos(step),v=std::sin(step);
                for(int j=0;j<n;++j){
                    out[j]=float(c);double old=c;
                    c=c*u-s*v;s=s*u+old*v;
                }
            };
            phase(m.lateral,W,0.,ky*cell);
            phase(m.axial,H,kx*(bow-head)-.48,kx*cell);
        }
        const float strength=float(pressure*taper)/std::max(10.f,norm);
        constexpr int gap=int(2*bow/cell+.5f);
        const float widening=float(std::min(1.71,wedge));
        for(int j=0;j<H;++j){
            float aft=j*cell-head;
            float b=aft+bow,r=aft-bow;
            float decay=1.f/std::sqrt(1.f+std::max(0.f,b)*.025f);
            float filter=geo::shoal::ramp((167.f-aft)/39.f);
            float nose=geo::shoal::ramp((b+6.f)/8.f)*decay;
            float tail=geo::shoal::ramp((r+3.f)/7.f)*.69f;
            float amount=filter*strength;
            for(int i=0;i<W;i+=lanes){
                F across;
                for(int k=0;k<lanes;k++)across.v[k]=(i+k)*cell;
                F a=0,c=0;
                for(auto& m:bands)if(m.strength>0){
                    F side;std::memcpy(&side.v,m.lateral+i,sizeof(F));
                    a=a+side*(m.axial[j]*m.strength);
                    if(j>=gap)c=c+side*(m.axial[j-gap]*m.strength);
                }
                // Groups propagate downhill from the hull shoulder.
                F envelope=smooth(7.f,-4.f,across-(halfBeam+b*widening));
                F after=smooth(7.f,-4.f,across-(halfBeam+r*widening));
                F lift=(a*nose*envelope-c*tail*after)*amount;
                F shoulder=across-smooth(-.12f,11.02f,F(b))*4.4f-5.96f;
                F bowWave=1.f/(1.f+sq((shoulder-.37f*b)*.54f));
                F spray=bowWave*float(.72*std::exp(-std::abs(b)*.064));
                // Two azimuth thrusters. Keep the bow pressure and
                // inject their decaying air in a separate material pass.
                float age=std::max(0.f,r)/std::max(1.f,speed);
                float width=std::sqrt(1.38f+2.f*.76f*age+.074f*age*age);
                F wash=smooth(2.94f,1.f,(across-5.61f)/width)*smooth(-3.f,3.f,F(r));
                F dip=smooth(3.1f,0.f,absF(across-5.61f)/width);
                lift=lift-float(pressure*.153f*std::exp(-age*.23f))*dip*wash;
                F hull=1.f/(1.f+sq(shoulder*.81f));
                F crest=lift+bowWave*float(.47*pressure*taper*std::exp(-std::abs(b)*.052));
                F turbulence=sat((spray+.19f*hull*float(std::exp(-std::abs(aft)/31.f)))*
                    float(filter*taper*std::min(1.,speed/5.)));
                std::memcpy(elevation+j*W+i,&crest.v,sizeof(F));
                std::memcpy(air+j*W+i,&turbulence.v,sizeof(F));
            }
        }
    }
    inline void sample(geo::Anchorage& a,F xx,F zz,F pixel)const{
        F dx=xx-x,dz=zz-z;
        F across=dx*v-dz*u,aft=-(dx*u+dz*v);
        F i=absF(across)*(1.f/cell),j=(aft+head)*(1.f/cell);
        auto live=(i<float(W-3))&(j>1.f)&(j<float(H-3))&(pixel<6.7f);
        if(!any(live))return;
        i=mask(i,live);j=sel(live,j,2.f);
        F ix=floorF(i),iz=floorF(j);
        using Patch=geo::littoral::ShorePatch;
        const I k=toI(ix+iz*float(W));
        auto get=[&](int side){return Patch::fetch(elevation,addi(k,ivec(side)));};
        auto blend=[&](F a,F b,F c,F d){return mix(mix(a,b,i-ix),mix(c,d,i-ix),j-iz);};
        // Reuse the same four samples across the central-difference
        // stencil and the height lookup. Evaluate the same interpolation
        // polynomial and derivatives on both sides of each face.
        F p00=get(0),p01=get(1),p10=get(W),p11=get(W+1);
        F eta=blend(p00,p01,p10,p11);
        F weight=mask(smooth(6.7f,1.3f,pixel),live);
        F left=blend(get(-1),p00,get(W-1),p10);
        F right=blend(p01,get(2),p11,get(W+2));
        F lower=blend(get(-W),get(1-W),p00,p01);
        F upper=blend(p10,p11,get(W*2),get(W*2+1));
        F lateral=sel(across<0,F(-1),F(1))*(right-left)*(.5f/cell)*smooth(0,1.6f,i);
        F slope=(upper-lower)*(.5f/cell);
        using namespace civic::haven;
        a.wake=a.wake+weight*eta;
        a.force=a.force+weight*slope*speed;
        a.turbulence=hi(a.turbulence,weight*blend(Patch::fetch(air,k),Patch::fetch(air+1,k),
                                            Patch::fetch(air+W,k),Patch::fetch(air+W+1,k)));
        F jet=weight*smooth(-2.87f,2.4f,aft-bow)*smooth(157.f,104.f,aft)*
            smooth(37.f,24.f,absF(across))*smooth(.91f,5.1f,F(speed));
        auto first=jet>a.jet;
        a.crossJet=sel(first,across,a.crossJet);
        a.jetAge=sel(first,hi(0.f,aft-bow)/hi(speed,F(.83f)),a.jetAge);
        a.jet=hi(a.jet,jet);
        a.wakeGradient=a.wakeGradient+
            (V(east.f())*(lateral*v-slope*u)+V(seaward.f())*(-lateral*u-slope*v))*weight;
    }
};
struct Harbor {
    std::vector<std::unique_ptr<Wake>> waves;
    const Plan& fixed;
    Plan live;
    float x,z;
    static const Plan& chart(const colonies::District& district){
        static const Plan contact(district.city.parts);
        return contact;
    }
    explicit Harbor(const colonies::District& d):fixed(chart(d)),live(d.solids),
        x(float(d.eye.x)),z(float(d.eye.z)){
#if defined(PERI_CIVIC)
        if(geo::littoral::ShorePatch::policy()&64){
            auto take=[&](const civic::Actor& a){
                if(a.kind!=civic::Kind::Ferry||std::abs(a.p.y)>1.9f||a.speed<.78f)return;
                float dx=a.p.x-x,dz=a.p.z-z;
                if(dx*dx+dz*dz>1650.f*1650.f)return;
                int dir=Wake::travel(a,yard::shutter(d.camera));
                if(dir)waves.emplace_back(std::make_unique<Wake>(a,dir));
            };
            using Output=decltype(take);
            civic::sample(2,yard::shutter(d.camera),{x,float(d.eye.y),z},&take,
                [](void* context,const civic::Actor& state){(*static_cast<Output*>(context))(state);});
        }
#endif
    }
    IN_RAIL static std::shared_ptr<Harbor> get(const std::shared_ptr<const colonies::District>& d)
#ifdef PART_RAIL
    {
        struct Record {
            std::weak_ptr<const colonies::District> key;
            std::shared_ptr<Harbor> field;
        };
        static std::mutex guard;
        static std::array<Record,5> slots;
        static size_t hand=0;
        std::lock_guard<std::mutex> hold(guard);
        for(auto& q:slots)if(q.key.lock()==d)return q.field;
        auto& next=slots[(hand++)%slots.size()];
        next={d,std::make_shared<Harbor>(*d)};
        return next.field;
    }
#else
    ;
#endif
    // A pier is an occluder for the wave and for both stars. Shadow
    // queries use the exact same fixed / moving geometry as the district.
    static std::array<F,2> occlusion(const colonies::District& district,V d,F t,F width,V up,F alpha){
        std::array<F,2> out{F(1),F(1)};
        auto valid=(alpha>0)&(t>0)&(t<.009f);
        if(!any(valid)||!district.rays.ready())return out;
        F range=mask(t*1.e6f,valid);
        V p=district.rays.eye+district.tangent(d)*range;
        V n=sel(valid,district.tangent(up),V(0));
        F cone=range*width;
        out[0]=district.lightAt(p,n,cone);
        out[1]=district.rays.companion(p,n,cone);
        return out;
    }
    IN_RAIL static V mirror(const void* ptr,V ambient,V location,V beam,V normal,
                                               F pixel,F roughness,F coverage)
#ifdef PART_RAIL
    {
        const auto& d=*static_cast<const colonies::District*>(ptr);
        if(!d.rays.ready())return ambient;
        V p=d.rays.eye+d.tangent(location),ray=d.tangent(beam);
        F elevation=dot(normal,beam);
        auto useful=(coverage>.0001f)&(pixel<8.f)&(elevation>.0001f)&(dot(p,p)<sq(F(7100.f)));
        if(!any(useful))return ambient;
        // Start on the resolved water surface, using district metres and
        // the court's actual moving vessels. Misses preserve the incident
        // sky or terrain radiance. Only the water BRDF applies Fresnel.
        p=p+ray*.0015f;
        colonies::Surface hit(mask(lo(5100.f,930.f/hi(.001f,ray.y)),useful));
        d.rays.trace<true>(hit,p,ray);
        auto seen=useful&(hit.skin>.5f)&(hit.t>.002f);
        if(!any(seen))return ambient;
        F travel=mask(hit.t,seen);
        V target=p+ray*travel;
        F cone=sqrtF(sq(pixel)+sq((.78f*roughness+.00031f)*travel));
        F light=d.lightAt(target,unitOrZero(hit.n),cone);
        yard::paths::Contact where{&d.rays,target};
        V L=Glaze{true,0,&d.moons}.shade(hit,ray,cone,light,true,&where);
        V surface=displayMetal(L*1.59f);
        F fade=mask(smooth(5100.f,3200.f,travel)*smooth(.0f,.011f,elevation)*
                    smooth(8.f,3.f,pixel)*smooth(7100.f*7100.f,5900.f*5900.f,dot(p,p)),seen);
        return sel(seen,daylight::root(mix(ambient*ambient,surface*surface,fade)),ambient);
    }
#else
    ;
#endif
    static geo::Anchorage ask(const void* ptr,V ray,F pixel){
        const auto& h=*static_cast<const Harbor*>(ptr);
        using namespace civic::haven;
        V v=colonies::coastLocal(ray);
        F u=v.x+h.x,w=v.z+h.z;
        geo::Anchorage out;
        Plan::Closest hit;
        h.fixed.at(u,w,pixel,hit);
        h.live.at(u,w,pixel,hit);
        if(any(hit.rho>0.f)){
            out.range=sel(hit.rho>0.f,sqrtF(hit.d),out.range);
            out.out=(V(east.f())*hit.u+V(seaward.f())*hit.v)*(1.f/hi(.0007f,out.range));
            F rho=hit.rho*smooth(6.f,.39f,pixel)*smooth(Plan::reach,1.3f,out.range);
            // Sheltered sectors lose incoming energy, while waves arriving
            // from the exposed water retain their incident amplitude.
            out.action=1.f-.41f*rho;
            out.first=out.out*(-.473f*rho);
            out.coupling=rho;
        }
        for(auto& wake:h.waves)wake->sample(out,u,w,pixel);
        return out;
    }
};
}
