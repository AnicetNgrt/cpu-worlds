#pragma once
#include "parts.hpp"
// Local eruptive plumes. A vent is the physical center of a shield on
// the terrain, found by undoing the same domain warp as the scalar field.
// All source positions are fixed in the planet's three-dimensional frame.
namespace peri::geo::igneous {
struct Vent {
    Vec base,up;
    float scale,heat,activity;
    int level;
    uint32_t seed;
    float steam=0,glow=1,open=0;      // open: a mouth of a solved volcano
};
struct Eruptions {
    struct Parcel {
        Vec center,axis;
        float radius,depth,height,metric;
        Vec tint;
        float age,phase,efficiency;
        int left,right,lo,hi;
        unsigned layer;
        float arcHalfSpan,arcRadius,lower;
        float steam=0;
    };
    Camera view{};
    AshShadow shadow;
    unsigned weatherVersion=0,layer=0;
    float steamNow=0;
    int body()const{return view.nearBody==0?0:3;}
    int stride=0;
    std::vector<std::vector<unsigned>> tiles;
    std::vector<Parcel> parcels;
    std::vector<Vent> events;
    std::vector<beacons::Seed> sources;
    static float dp(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
    static Vec dir(Vec v){
        float s=1.f/std::sqrt(dp(v,v)+1.e-28f);
        return {v.x*s,v.y*s,v.z*s};
    }
    static Vec along(Vec a,Vec b,float t){return {a.x+b.x*t,a.y+b.y*t,a.z+b.z*t};}
    static Vec normal(Vec a,Vec b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
    static float random(uint32_t s){
        s=(s^(s>>16))*0x7feb352du;
        s=(s^(s>>15))*0x846ca68bu;
        return float((s^(s>>16))>>8)*(1.f/16777216.f);
    }
    static float fade(float a){a=std::clamp(a,0.f,1.f);return a*a*(3.f-2.f*a);}
    static constexpr int binWidth=64,binHeight=32;
    void add(Vec center,float radius,float depth,Vec tint,float age,float phase,float emission=0.f,Vec axis={},float stretch=1.f,float halfSpan=0,float core=0){
        float z=dp(view.forward,center);
        float bound=radius*std::max(1.f,stretch);
        if(z+bound<=0.f||depth<.000043f)return;
        float f=.5f*view.h/view.tanHalf;
        float x=dp(view.right,center),y=-dp(view.up,center);
        int x0=0,x1=view.w,y0=0,y1=view.h;
        // A tangent plane with screen coordinate q has normal
        // (1,0,-q) or (0,1,-q). Solve its dual quadric against the
        // actual ellipsoid, then pad for float camera orthogonality.
        {
            double axisZ=dp(axis,view.forward);
            double rr=double(radius)*radius*1.000092;
            double m=double(stretch)*stretch-1.;
            double aa=double(z)*z-rr*(1.+m*axisZ*axisZ);
            if(z>0&&aa>0){
                auto extent=[&](double p,double a,int span,int& lo,int& hi){
                    double pq=p*z-rr*m*a*axisZ;
                    double cc=p*p-rr*(1.+m*a*a);
                    double r=std::sqrt(std::max(0.,pq*pq-aa*cc));
                    double start=(pq-r)*(f/aa)+.5*span-1.6;
                    double end=(pq+r)*(f/aa)+.5*span+1.6;
                    if(end<0||start>span)return false;
                    lo=int(std::max(0.,start));hi=int(std::min(double(span),1.+end));
                    return true;
                };
                if(!extent(x,dp(axis,view.right),view.w,x0,x1))return;
                if(!extent(y,-dp(axis,view.up),view.h,y0,y1))return;
            }
        }
        // Exact conservative frustum clip for volumes at the eye.
        if(z<=bound){
            float h=view.tanHalf,w=h*view.w/view.h;
            if(std::abs(x)>z*w+bound*std::sqrt(1+w*w)+.003f)return;
            if(std::abs(y)>z*h+bound*std::sqrt(1+h*h)+.003f)return;
        }
        parcels.push_back({center,axis,radius,depth,bound,1.f/(stretch*stretch)-1.f,tint,age,phase,emission,x0,x1,y0,y1,layer,halfSpan,core,
                           .99983f*std::sqrt(dp(center,center))-1.00017f*bound-.0007f,steamNow});
    }
#include "effusion.hpp"
    void plume(const Vent& v,float importance){
        ++layer;steamNow=v.steam;
        Vec up=v.up;
        Vec east=dir(normal(up,std::abs(up.y)<.924f?Vec{0,1,0}:Vec{1,0,0}));
        Vec north=normal(east,up);
        // The large scale crosswind is tangent to the sphere. The finer
        // motion of each newly emitted cloudlet follows its birth seed.
        Vec wind=dir(along(east,north,.29f+.48f*up.x-.32f*up.z));
        Vec across=normal(wind,up);
        float flux=v.heat*v.activity*importance;
        float vent=v.scale;
        float peak=vent*(v.level==8?.613f:v.level==5?.178f:.102f)*(.481f+.637f*v.heat);
        float foot=peak*(v.level==8?.062f:v.level==5?.128f:.179f);

        const Vec sunward=body()==3?Vec{-.82f,.34f,-.085f}:shadeworld::solar.single();
        float daylight=fade((dp(up,dir(sunward))+.144f)*4.19f);
        float seed=random(v.seed);
        // The hot throat lights the immediate rock and lower gas column.
        Vec mouth=along(v.base,up,foot*.72f);
        beacons::Fountain furnace(beacons::from(mouth));
        furnace.add(beacons::from(mouth),foot*1.27,{2.41,.917,.221},flux);
        add(mouth,foot*2.7f,.87f*flux*v.glow,{1.71f,.428f,.039f},0.f,seed,.317f);
        column(v,importance,peak,foot,mouth,daylight,furnace);
        // Ballistic fragments in the immediate vicinity. A constant
        // vertical acceleration sets the entire flight and impact time.
        furnace.submit(sources,v.seed,foot*2.62);
        ++layer;
        if(v.level!=8)return;
        float dist=std::sqrt(dp(v.base,v.base));
        float visible=fade((535.f-dist)/181.f);
        if(visible<=0)return;
        constexpr float gravity=11.35f;
        for(int i=0;i<31;i++){
            uint32_t z=v.seed+uint32_t(i)*0xf37a66c3u;
            float height=(.124f+.458f*random(z))*peak;
            float duration=std::sqrt(8.f*height/gravity);
            double frame=view.preciseTime()/duration+random(z+1);
            int epoch=int(std::floor(frame));
            uint32_t b=z+uint32_t(epoch)*0x7a45d4cbu;
            float age=float(frame-epoch);
            float seed=random(b),r=random(b+1);
            float angle=6.2831853f*random(b+2);
            float offset=age*height*(.339f+1.164f*seed);
            float h=4.f*age*(1.f-age)*height;
            float size=(.079f+.277f*r*r);
            Vec position=along(along(along(v.base,up,h),wind,offset*std::cos(angle)),across,offset*std::sin(angle));
            float lensDistance=std::sqrt(dp(position,position));
            float width=.934f*lensDistance*view.tanHalf/view.h;
            float extent=std::sqrt(size*size+width*width);
            float area=size*size/(extent*extent);
            // During a finite exposure, the fragment spreads along its
            // instantaneous ballistic velocity. Preserve integrated
            // energy and taper direct glare when it crosses the lens.
            float drift=height*(.339f+1.164f*seed)/duration;
            Vec velocity=along(along(along({},wind,drift*std::cos(angle)),across,drift*std::sin(angle)),
                               up,4*height*(1-2*age)/duration);
            float speed=std::sqrt(dp(velocity,velocity));
            float blur=speed*(1.f/120.f)/extent;
            float spread=std::sqrt(1.f+.75f*blur*blur);
            float glare=fade((lensDistance-size)/(size*14.27f+.077f*speed));
            float life=fade(age*13.f)*fade((1.f-age)*5.f);
            float intensity=2.49f*visible*flux*area*life;
            Vec tint={1.94f-.873f*age,.818f-.57f*age,.211f-.17f*age};
            double radiance=visible*flux*life;
            auto emission=beacons::from(tint);
            if(radiance>0)sources.push_back({z,beacons::from(position),size,
                {radiance*emission.x*emission.x,radiance*emission.y*emission.y,radiance*emission.z*emission.z}});
            add(position,extent,intensity*glare/spread,tint,age,seed,.911f,dir(velocity),spread);
        }
    }
    // The mouths of solved volcanoes, in the same hot gas, ash and light as every other vent.
    void solved(const Camera& c){
        const int id=body();const double radius=planets[id][0]*1.e6,x=c.nearEye[0]*1.e6,y=c.nearEye[1]*1.e6,z=c.nearEye[2]*1.e6;
        for(size_t k=0;k<volcano::book.of.size();k++){
            const auto& q=ranges::active.list[k];if(q.body!=id)continue;
            unsigned turn=0;
            for(const auto& m:volcano::book.of[k].mouths){
                ++turn;const bool steam=m[3]<0.f;const float size=std::abs(m[3])*(steam?.40f+1.15f*random(0x77e1u+uint32_t(k)*0x9e3779b1u+turn*0x51ed27u):1.f);      // no two steam holes are alike
                const double up=std::sqrt(std::max(0.,radius*radius-double(m[0])*m[0]-double(m[1])*m[1])),r=1.+m[2]/radius;
                double p[3];for(int a=0;a<3;a++)p[a]=(up*q.c[a]+m[0]*q.e[a]+m[1]*q.f[a])*r;
                Vec to{float(p[0]-x),float(p[1]-y),float(p[2]-z)};
                const float seen=fade((22.f*size-std::sqrt(dp(to,to)))/(8.f*size));
                if(seen<=0.f)continue;
                const double s=1./std::sqrt(p[0]*p[0]+p[1]*p[1]+p[2]*p[2]);
                Vent v{to,{float(p[0]*s),float(p[1]*s),float(p[2]*s)},size,.93f,.9f,5,0x51f3a1u+uint32_t(k)*0x9e3779b1u+turn*0x2c1b3c6du,steam?1.f:0.f,steam?(size>1000.f?.12f:0.f):id==0?.16f:1.f,1.f};
                events.push_back(v);plume(v,seen);
            }
        }
    }
    IN_ROCKS void source(const Camera& c,int layer,int first,int last)
#ifdef PART_ROCKS
    {
        if(layer==5&&first==-5&&volcano::enabled())solved(c);
        if(c.nearBody!=3)return;
        if(types[3][layer]!=13)return;
        const double radius=planets[3][0]*1.e6;
        const double length=wavelength[layer];
        const auto& b=basis[layer];
        double x=c.nearEye[0]*1.e6,y=c.nearEye[1]*1.e6,z=c.nearEye[2]*1.e6;
        double eye=std::sqrt(x*x+y*y+z*z);
        if(std::abs(eye-radius)>17800.+length*4.)return;
        auto initial=[&](int a){return int(std::floor((x*b[a]+y*b[a+1]+z*b[a+2])*radius/(length*eye)));};
        int i0=initial(0),j0=initial(3),k0=initial(6);
        for(int i=i0+first;i<i0+last;++i)for(int j=j0-5;j<=j0+5;++j)for(int m=k0-5;m<=k0+5;++m){
            uint32_t hash=uint32_t(i)*pitchX+uint32_t(j)*pitchY+uint32_t(m)*pitchZ+
                             uint32_t(int(planets[3][3])+layer*231)*0x29184e6du;
            double ex=i+.5+.132*corner(hash),ey=j+.5+.132*corner(hash+pitchX),ez=m+.5+.132*corner(hash+pitchY);
            double span=std::sqrt(ex*ex+ey*ey+ez*ez);
            if(std::abs(span-radius/length)>.238)continue;
            double a=ex,h=ey,jj=ez;
            double u=0,v=0,w=0;
            auto place=[&](){
                double factor=1./std::sqrt(a*a+h*h+jj*jj);
                u=(a*b[0]+h*b[3]+jj*b[6])*factor;
                v=(a*b[1]+h*b[4]+jj*b[7])*factor;
                w=(a*b[2]+h*b[5]+jj*b[8])*factor;
            };
            place();
            Vec guide{float(u*eye-x),float(v*eye-y),float(w*eye-z)};
            if(dp(guide,guide)>17.64*length*length)continue;
            // The converged terrain vent remains fixed as the wind,
            // camera and thermal age advance. Key it by the full lattice
            // address, including scale. Reuse the exact double root.
            struct Outlet {
                int i,j,k,layer;
                double x,y,z;
                Vec up;
                float heat;
            };
            thread_local auto roots=std::make_unique<Outlet[]>(1024);
            auto& root=roots[(unsigned(hash*0x7feb352du)>>22)];
            if(root.layer!=layer||root.i!=i||root.j!=j||root.k!=m){
                Frame site;
                for(int step=0;step<4;++step){
                    site.init(3,u,v,w);
                    if(step==3)break;
                    double shift=.075*site.layers[layer-1].origin;
                    a=ex-.391*shift;h=ey+.277*shift;jj=ez-.197*shift;
                    place();
                }
                double base=radius+site.scalarHeight*1.e6;
                root={i,j,m,layer,u*base,v*base,w*base,site.up,site.layers[layer].originTint};
                if((layer==8||(layer==5&&!lakes::pit(layer,i,j,m)))&&lakes::inside(u*radius,v*radius,w*radius))root.heat=0.f;       // drowned in a lake of melt
            }
            float heat=root.heat;
            if(heat<.017f)continue;
            Vec relative{float(root.x-x),float(root.y-y),float(root.z-z)};
            float dist=std::sqrt(dp(relative,relative));
            float far=fade(float((4.*length-dist)/(1.31*length)));
            if(far<=0.f)continue;
            float activity=fade((random(hash+43219u)+.37f*heat-.46f)*1.67f);
            if(activity<=0.f)continue;
            if(volcanism::valid()){
                auto state=volcanism::sample<true>(V(root.up),view.preciseTime());
                float rate=state.discharge().v[0];
                // Preserve trajectories and birth clocks. Only the mass
                // of suspended ash and the glowing fraction respond.
                activity*=.493f+1.664f*rate;
            }
            Vent vent{relative,root.up,float(length),heat,activity,layer,hash};
            // A lake of melt throws up no ash: thin pale gas leaves it over the upwelling, three times as high as the lake is wide.
            if(const auto* pit=layer==8?nullptr:lakes::pit(layer,i,j,m)){vent.scale=6.f*pit->radius/((layer==5?.178f:.102f)*(.481f+.637f*heat));vent.activity*=.30f;vent.steam=.35f;vent.open=1.f;vent.glow=0.f;}
            events.push_back(vent);
            plume(vent,far);
        }
    }
#else
    ;
#endif
#include "ventpool.hpp"
#include "ashstack.hpp"
    IN_ROCKS void draw(int x,int y,V d,F width,F depth,V& color,const Weather& atmosphere,pelagic::Beam& beams,const Camera& camera)const
#ifdef PART_ROCKS
    {
        const auto& bin=tiles[(y/binHeight)*stride+x/binWidth];
        if(bin.empty())return;
        thread_local Layers layers;
        layers.clear();
        Accumulator group;
        unsigned active=0;
        // Irregular fine ash at 550 nm. Match the first angular moment
        // and a representative 5 to 173 degree laboratory steepness.
        F cosine=lo(1,hi(-1,dot(d,key())));
        auto hg=[&](float g){
            F q=1+g*g-2*g*cosine;
            return (1-g*g)/(q*sqrtF(q));
        };
        constexpr float g=.8866f,h=-.19f,a=.705926064f,b=1-a;
        F first=.96f*(a*hg(g)+b*hg(h));
        // Convolution multiplies Legendre moments of each phase lobe.
        F twice=.9216f*(a*a*hg(g*g)+2*a*b*hg(g*h)+b*b*hg(h*h));
        F single=sqrtF(first/(1.f+.296f*first));
        F second=sqrtF(twice/(1.f+.326f*twice));
        for(unsigned id:bin){
            const auto& v=parcels[id];
            if(x>=v.right||x+int(sizeof(F)/4)<=v.left||y<v.lo||y>=v.hi)continue;
            if(!any(depth*1.e6f>v.lower))continue;
            V center(v.center);
            V axis(v.axis);
            F alongRay=dot(d,axis),alongCenter=dot(center,axis);
            F inv=1.f/(1.f+v.metric*sq(alongRay));
            F t=(dot(d,center)+v.metric*alongRay*alongCenter)*inv;
            F maximum=depth*1.e6f;
            auto possible=(t> -v.height)&(t<maximum+v.height);
            if(!any(possible))continue;
            V dp=d*t-center;
            F closest=dot(dp,dp)+v.metric*sq(dot(dp,axis));
            F support=mask(sat(1.f-closest*(1.f/(v.radius*v.radius))),possible);
            if(!any(support>0.f))continue;
            // Integrate the compact parabolic density between the eye
            // and the terrain. The uncut center ray has unit mass.
            F half=v.radius*sqrtF(hi(support,.0000001f)*inv);
            F a=-1,b=1,total=1;
            auto cdf=[](F q){F e=q*q;return q*((15.f/16.f)+e*(-.625f+e*.1875f));};
            const auto clipped=(t<half)|(maximum-t<half);
            if(any(clipped)){
                a=hi(-1,lo(1,-t/half));
                b=hi(-1,lo(1,(maximum-t)/half));
                total=hi(0,cdf(b)-cdf(a));
            }
            F weight=v.depth*sq(support)*(half*(1.f/v.radius))*total;
            if(!any(weight>0.f))continue;
            if(active!=v.layer){
                layers.accept(group);
                group={};
                active=v.layer;
            }
            if(v.arcHalfSpan>0.f){
                // Signed distance to a finite conducting segment, with
                // the core broadened by the pixel cone. The outer glow
                // falls off continuously at the segment's screen bound.
                F u=(alongRay*dot(d,center)-alongCenter)/hi(.000001f,1-sq(alongRay));
                F point=hi(-v.arcHalfSpan,lo(v.arcHalfSpan,u));
                V site=center+axis*point;
                F distance=dot(d,site);
                V offset=d*distance-site;
                F r2=dot(offset,offset);
                F spread=sq(.461f*width*hi(0.f,distance));
                F line=v.arcRadius*v.arcRadius;
                F variance=line+spread;
                F soft=sqrtF(variance);
                F length=sqrtF(sat(1-sq(alongRay)))*(2*v.arcHalfSpan);
                F angular=sat(length/soft);
                F cutoff=smooth(2.1f,-2.1f,(distance-maximum)/soft)*smooth(0.f,3.8f,distance/soft);
                F current=(1.87f*transmit(.5f*r2/variance)
                        +.119f*transmit(.5f*r2/(49*line+spread)));
                F edge=smooth(0.f,.097f,support);
                F power=angular*cutoff*edge*current*(v.arcRadius/soft)*v.depth;
                F load=.163f*power;
                group.add(load,hi(0,distance),soft);
                group.sparks=group.sparks+V(v.tint)*power;
                continue;
            }
            // The first moment of the same clipped kernel used for
            // extinction places the local participating segment on a
            // view ray, including when the lens intersects a cloudlet.
            auto cubic=[](F q){F e=1.f-q*q;return e*e*e;};
            F moment=0;
            if(any(clipped))moment=.15625f*(cubic(a)-cubic(b))/hi(.00001f,total);
            F centerRay=hi(0,t+half*hi(a,lo(b,moment)));
            if(v.efficiency>0){
                F load=.063f*weight;
                group.add(load,centerRay,half);
                group.sparks=group.sparks+V(v.tint)*weight*v.efficiency;
                continue;
            }
            weight=hi(0,weight-.007f);      // the rim of a thin veil, too faint to see
            if(!any(weight>0.f))continue;
            const auto& ink=lighting[id];
            const V at=dp+d*(centerRay-t);
            V q=(at+axis*(dot(at,axis)*ink.shift))*ink.invRadius;
            V tangent=d+axis*(dot(d,axis)*ink.shift);
            // Material coordinates rotate and expand with the thermal.
            // Filter in a three-chord cone transverse to its vorticity.
            auto spin=[&](V u){
                return u*ink.cosTilt+cross(axis,u)*ink.sinTilt+axis*((1-ink.cosTilt)*dot(u,axis));
            };
            V offsetPosition=V(v.phase*11.7f,9.81f*v.phase,4.24f*v.age);
            V material=at*ink.invRadius;
            V qspin=spin(material+(q-material)*.19f);
            V p=qspin*1.939f+offsetPosition;
            V step=spin(d+(tangent-d)*.19f)*(half*(.61f*ink.invRadius)*(b-a));
            // The footprint includes suspended material crossing the
            // exposure and unresolved optical depth down the chord.
            F spatial=width*centerRay*ink.invRadius;
            F extent=half*(b-a)*ink.invRadius;
            F near=extent/hi(.00001f,extent+.741f*centerRay*ink.invRadius);
            F longitudinal=std::min(.89f,44.1f*ink.shutter)*sq(sq(near));
            F cone=sqrtF(sq(spatial)+ink.shutter*ink.shutter+sq(longitudinal));
            F curl=noise(p);
            // Whirls press their air outwards, so smoke stands in round heads with folds between them, and each head carries smaller ones.
            // Old thin smoke has lost its whirls and hangs in soft wisps. The folds are filled with smoke, so no line is seen in them.
            const float young=.7f*fade((v.depth-.5f)/3.f);
            const auto heads=[&](V u){const F n=noise(u);return n+(2.6f*sqrtF(n*n+.07f)-1.02f-n)*young;};
            const auto turn=[](V u){return V(.36f*u.x+.48f*u.y-.8f*u.z,.6f*u.y-.8f*u.x,.48f*u.x+.64f*u.y+.6f*u.z);};      // each size of whirl lies its own way
            const V small=turn(p)*2.381f+V(7.119f,.42f,21.5f)+V(-curl,.6f*curl,curl)*.62f;
            F roll=heads(small);
            F coarse=.5f*(noise(p+step)+curl);
            p=p+V(roll,curl,-roll)*.137f;
            const F seen=smooth(.91f,.174f,cone),held=smooth(.42f,.085f,cone);
            F churn=(coarse+.523f*roll*held)*seen;
            F fine=0;
            const V tiny=turn(turn(p))*5.869f;
            if(any(cone<.13f))fine=noise(tiny)*smooth(.13f,.031f,cone);
            if(any(cone<.052f))fine=fine+.483f*noise(p*14.19f)*smooth(.052f,.016f,cone);
            if(any(cone<.019f))fine=fine+.226f*noise(p*32.1f)*smooth(.019f,.007f,cone);
            const float knit=volcano::enabled()?.42f:1.f;
            churn=churn+.369f*knit*fine;
            F density=hi(.137f,1.f+1.47f*churn);
            // Contract or open the compact support. The projected
            // kernel's cross-sectional mass scales as (1-delta)^3.5.
            F erode=sat(.26f-(.46f*coarse+.17f*roll*held)*seen-.22f*fine)*.70f;      // the small heads grow out of the big ones, none stands alone
            F widthScale=1/(1-erode);
            F supportScale=sat((support-erode)*widthScale/hi(.00001f,support));
            // The air in a head is well mixed: it thins out only near its edge.
            F shape=sq(supportScale)*sqrtF(supportScale)*widthScale*(6.f/7.f)/sqrtF(hi(.01f,support*supportScale));
            F mass=weight*shape*density;
            if(!any(mass>0.f))continue;
            // Shift the scattering point toward the observer in thick
            // chords. The floor is the clipped near end of the support.
            F offset=(hi(a,lo(b,moment))-a)*mass/(10.51f+1.53f*mass);
            F shift=half*offset;
            q=q-tangent*(shift*ink.invRadius);
            F mu=dot(q,V(ink.beam));
            F chord=sqrtF(hi(.000001f,1-dot(q,q)+sq(mu)));
            F h=hi(-1,lo(1,mu/chord));
            F self=(v.depth*ink.invBeam)*sq(sq(chord))*chord*(.5f-cdf(h));
            F shade=ink.shadow.at(q);
            V beam=spin(V(ink.beam));
            F rime=0;
            if(any(cone<.42f))rime=.6f*(heads(small+turn(beam)*.52f)-roll)*held;
            if(any(cone<.13f))rime=rime+.8f*(noise(tiny+turn(turn(beam))*.579f)*smooth(.13f,.031f,cone)-fine);
            F light=sat(transmit(self*(.311f+.296f*density))*shade*(1.f-.337f*rime));
            F direct=ink.daylight*light;
            F bounce=ink.daylight*sqrtF(light)*(1-light);
            V diffuse=V(.031f,.029f,.046f)+V(.087f,.079f,.104f)*ink.daylight;
            V sunlight=V(ink.tint)*.912f+V(.117f,.124f,.154f);
            if(body()==0){diffuse=mix(V(.006f,.007f,.010f)+V(.115f,.135f,.170f)*ink.daylight,V(.010f,.011f,.014f)+V(.300f,.325f,.360f)*ink.daylight,v.steam);sunlight=sunlight*mix(.84f,1.45f,v.steam);}
            else if(volcano::enabled()){
                // Ash under a red sky is brown grey, not blue: it stands in the light of sky and lava.
                diffuse=V(.036f,.026f,.021f)+V(.118f,.080f,.064f)*ink.daylight;sunlight=V(ink.tint)*.912f+V(.150f,.108f,.086f);
            }
            if(body()==3&&v.steam>0.f){diffuse=diffuse*(1.f+1.6f*v.steam);sunlight=sunlight*mix(V(1),V(1.36f,1.12f,.98f),v.steam);}      // steam takes the colour of the light it stands in
            V daylight=sunlight*(.683f*single*direct+.526f*second*bounce);
            V thermal=V(v.tint)*(.54f+.649f*shade)*(.128f+1.36f*sat(.507f+.633f*churn+.161f*fine));
            if(volcano::enabled()){diffuse=diffuse*(.42f+.58f*transmit(.55f*mass));const F fold=.62f+.62f*smooth(-.42f,.50f,coarse+.35f*roll*held);diffuse=diffuse*fold;daylight=daylight*(.70f+.46f*fold)*(1.f-.45f*transmit(1.6f*mass));}      // billows stand out from the folds between them
            V body=(diffuse+daylight)*(.961f+.35f*knit*churn+.194f*knit*fine)+thermal;
            if(ink.ember>.004f){
                // Colours are roots of light, so the glow falls with the distance, not with its square. The ash between takes the yellow first.
                const V to=V(ink.melt)-at;const F r2=dot(to,to),r=sqrtF(r2),way=transmit(r*ink.dim);
                const F facing=.40f+.60f*sat(.5f+.9f*dot(at,to)/hi(1.f,r)*ink.invRadius);
                body=body+V(1.32f,.12f+.32f*way,.02f+.09f*way)*(ink.ember*facing*hi(.08f,.58f+1.15f*churn)*way/sqrtF(1.f+r2*ink.near));
            }
            if(ink.gain>0){
                V off=V(ink.flash)-at;
                F pulse=ink.gain/(1.f+ink.falloff*dot(off,off));
                body=body+V(.376f,.434f,.771f)*(pulse*(.927f+.219f*churn));
            }
            group.add(mass,hi(0.f,centerRay-shift),half);
            group.source=group.source+body*mass;
        }
        layers.accept(group);
        layers.finish(color,depth,d,width,atmosphere,beams,camera,x,y);
    }
#else
    ;
#endif
};
} // namespace peri::geo::igneous
