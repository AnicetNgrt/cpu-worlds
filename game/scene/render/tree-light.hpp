#include "parts.hpp"
// Orthographic light-space density of the actual branch scaffold and
// crown volumes. Projection is anchored to the planet, independent of
// the camera orientation, screen band and preparation worker count.
struct SolarKnot {ephemeris::Vector a,b;};
struct GladeSize {static constexpr int side=288,count=side*side;};
struct ReceiverSize {int side=0,count=0;};
template<int Rate,bool Local=false>
struct SolarMap:std::conditional_t<Local,ReceiverSize,GladeSize> {
    using Size=std::conditional_t<Local,ReceiverSize,GladeSize>;
    using Size::side;
    using Size::count;
    static constexpr float rate=float(Rate);
    float x0=0,y0=0,light=0,exposure=1,burst=0,star=0;
    // The solar field only receives directions inside this worker's
    // frustum. Bound the raw projection onto each solar axis over
    // the four corners, then conservatively bound normalized rays.
    // The wider field also needs an unprojected 26-cell disk around
    // the viewer for the aerosol density estimate.
    float ax0=0,ay0=0,ax1=0,ay1=0;
    void restrictTo(const Camera& c){
        const auto band=gardenBand.clipped(c.h,c.w);
        float pitch=c.tanHalf/c.h;
        float lx=(2.f*band.left-c.w-4)*pitch,rx=(2.f*band.right-c.w+4)*pitch;
        float ly=(c.h-2.f*band.last-4)*pitch,ry=(c.h-2.f*band.first+4)*pitch;
        auto at=[&](Vec axis,float start,float& low,float& high){
            float delta=dot3(axis,c.forward);
            float x=dot3(axis,c.right),y=dot3(axis,c.up);
            float lo=delta+std::min(lx*x,rx*x)+std::min(ly*y,ry*y);
            float hi=delta+std::max(lx*x,rx*x)+std::max(ly*y,ry*y);
            constexpr float distance=Rate==8?18.5f:73.f;
            constexpr float fixed=Rate==8?0.f:27.f;
            low=std::max(0.f,start+std::min(-fixed,distance*rate*lo)-3.f);
            high=std::min(float(side-1),start+std::max(fixed,distance*rate*hi)+3.f);
        };
        at(a,x0,ax0,ax1);at(b,y0,ay0,ay1);
    }
    bool reaches(Vec center,float bound)const{
        if(burst<=0.f)return false;
        if constexpr(Rate==2)if(twin&&ember->reaches(center,bound))return true;
        float x=x0+rate*dot3(center,a),y=y0+rate*dot3(center,b);
        float m=bound*rate;
        if(x+m>=ax0&&x-m<=ax1&&y+m>=ay0&&y-m<=ay1)return true;
        if(phase<=0.f)return false;
        x=pair->x0+rate*dot3(center,a);y=pair->y0+rate*dot3(center,b);
        return x+m>=pair->ax0&&x-m<=pair->ax1&&y+m>=pair->ay0&&y-m<=pair->ay1;
    }
    Vec a{},b{},sun{};
    bool filled=false;
    std::vector<float> moments;
    // Optical depth, its two depth moments and its power, texel by texel.
    std::vector<float> packed;
    int row0=0,row1=-1,sealed0=0,sealed1=-1;
    // Convert each optical depth to power once before adjacent
    // texels are integrated. The depth moments remain unmodified.
    void seal(){
        if constexpr(Rate==2)if(twin)ember->seal();
        if(phase>0.f)pair->seal();
        if(!filled)return;
        // Only rows that hold a caster are written. Rows written last
        // time are cleared, all others are already empty.
        const size_t size=4*size_t(count);
        if(packed.size()!=size)packed.assign(size,0.f);
        else if(sealed1>=sealed0)std::fill(packed.begin()+4*size_t(sealed0)*side,packed.begin()+4*size_t(sealed1+1)*side,0.f);
        sealed0=row0;sealed1=row1;
        sealRows(row0,row1);
    }
    void sealRows(int from,int to){
        const float* m=moments.data();
        for(int i=from*side,end=(to+1)*side;i<end;){
#if defined(__AVX512F__)
            if(i+16<=end){
                const F tau(_mm512_loadu_ps(m+i));
                __m512 q[4];
                planes(tau.v,_mm512_loadu_ps(m+count+i),_mm512_loadu_ps(m+2*count+i),power(tau).v,q);
                // planes() leaves texels 0,4,8,12 in the first register.
                const __m512 a=_mm512_shuffle_f32x4(q[0],q[1],0x88),b=_mm512_shuffle_f32x4(q[2],q[3],0x88);
                const __m512 c=_mm512_shuffle_f32x4(q[0],q[1],0xdd),d=_mm512_shuffle_f32x4(q[2],q[3],0xdd);
                float* to=packed.data()+4*size_t(i);
                _mm512_storeu_ps(to,_mm512_shuffle_f32x4(a,b,0x88));
                _mm512_storeu_ps(to+16,_mm512_shuffle_f32x4(c,d,0x88));
                _mm512_storeu_ps(to+32,_mm512_shuffle_f32x4(a,b,0xdd));
                _mm512_storeu_ps(to+48,_mm512_shuffle_f32x4(c,d,0xdd));
                i+=16;continue;
            }
#endif
            float* to=packed.data()+4*size_t(i);
            to[0]=m[i];to[1]=m[count+i];to[2]=m[2*count+i];to[3]=power(m[i]);
            ++i;
        }
    }
    template<class T> static T power(T t){
        return 1.f-1.f/(1.f+t*(1.f+t*(.5f+t*(.16666667f+t*(.041666667f+.008333333f*t)))));
    }
#if defined(__AVX512F__)
    // Exchange element and register inside each group of four.
    static inline void planes(__m512 a,__m512 b,__m512 c,__m512 d,__m512* out){
        const __m512 p=_mm512_unpacklo_ps(a,b),q=_mm512_unpackhi_ps(a,b);
        const __m512 r=_mm512_unpacklo_ps(c,d),s=_mm512_unpackhi_ps(c,d);
        out[0]=_mm512_shuffle_ps(p,r,0x44);out[1]=_mm512_shuffle_ps(p,r,0xee);
        out[2]=_mm512_shuffle_ps(q,s,0x44);out[3]=_mm512_shuffle_ps(q,s,0xee);
    }
#endif
    std::unique_ptr<SolarMap> pair,ember;
    bool twin=false;
    float phase=0,z0=0;
    template<class Site> void begin(const Camera& c,const Site& frame,Vec key,float skyShade,bool next=false,
                                    bool red=false,SolarKnot* knots=nullptr){
        twin=false;noting=false;stamps.clear();
        filled=false;phase=0.f;z0=.5f;
        light=smooth1((dot3(frame.up,key)+.021f)*6.f)*smooth1((87.f-frame.clearance)*.037f);
        if(light<.001f)light=0.f;
        if constexpr(Rate==2){
            // Carry exactly the same resolved clumps through the
            // companion's stellar footprint and shutter. Its support
            // fades with the surrounding primary map at the horizon.
            if(!next&&!red&&foliage::landEnabled()&&ephemeris::enabled()){
                auto companion=ephemeris::sun().amber;
                Vec l{float(companion.x),float(companion.y),float(companion.z)};
                if(!ember)ember=std::make_unique<SolarMap>();
                ember->begin(c,frame,l,skyShade,false,true,knots);
                twin=ember->light>0.f;
            }
        }
        // A visible companion needs its own view of the canopy even
        // while the primary is below the local horizon.
        if(light==0.f&&!twin)return;
        exposure=1.f-.564f*skyShade;
        // The stellar disc broadens the average clump footprint as
        // the rays approach the horizon. Bound the very long paths.
        float tangent=1.f/std::max(.098f,dot3(frame.up,key));
        star=(Rate==8?0.002100f:0.002500f)*tangent;

        // Orthographic geometry always follows the true star. The two
        // sampling lattices are anchored to fixed solar positions over
        // this interval. Blend their filtered extinction in solar time.
        // Thus translation follows all three observer coordinates while
        // a moving light never drags a planet-sized lever across a leaf.
        if(ephemeris::enabled()){
            sun=key;
            const ephemeris::Vector eye{c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
            const double moment=ephemeris::solarTime(c.preciseTime())/2.38;
            const double tick=std::floor(moment);
            auto chart=[&](ephemeris::Vector l){
                auto x=ephemeris::polar.cross(l).unit(),y=l.cross(x).unit();
                return std::pair<ephemeris::Vector,ephemeris::Vector>{x,y};
            };
            auto now=chart({sun.x,sun.y,sun.z});
            a={float(now.first.x),float(now.first.y),float(now.first.z)};
            b={float(now.second.x),float(now.second.y),float(now.second.z)};
            float weight=float(moment-tick);
            auto directions=ephemeris::atSolar(0,(tick+(next||weight>=1.f?1.:0.))*2.38);
            auto anchor=red?directions.amber:directions.key;
            auto basis=chart(anchor);
            if(knots)knots[int(red)*2+int(next)]={basis.first,basis.second};
            auto fraction=[](double t){return float(t-std::floor(t));};
            x0=.5f*side+fraction(rate*eye.dot(basis.first));
            y0=.5f*side+fraction(rate*eye.dot(basis.second));
            z0=fraction(.25*eye.dot(anchor));
            if(!next&&weight<1.f){
                phase=weight;
                if(phase>0.f){
                    if(!pair)pair=std::make_unique<SolarMap>();
                    pair->begin(c,frame,key,skyShade,true,red,knots);
                }
            }
        }else{
            sun=key;
            // Transport local east to the stellar tangent plane by the shortest
            // rotation. The radial axis maps to the sun, preserving both lengths
            // and orthogonality. Center the receiver grid on geodesic cells. A
            // moving star must not sweep an entire planet through the leaf mask.
            Vec east=unit(cross3(std::abs(frame.up.y)>.999f?Vec{1,0,0}:Vec{0,1,0},frame.up));
            float inv=1.f/(1.f+dot3(frame.up,sun));
            a=unit(step(east,add(frame.up,sun),-dot3(east,sun)*inv));
            b=cross3(sun,a);
            const auto* eye=c.nearEye;
            constexpr double tau=6.2831853071795864769,referenceRadius=10008200.;
            // The complete parallel is an integral number of cells, so the
            // longitude wrap has exactly the same sampling phase.
            constexpr double period=double(int64_t(referenceRadius*rate*tau+.5));
            double x=std::atan2(eye[0],eye[2])*(period/tau);
            double y=std::atan2(eye[1],std::sqrt(eye[0]*eye[0]+eye[2]*eye[2]))*(referenceRadius*rate);
            int ix=int(std::floor(x)),iy=int(std::floor(y));
            x0=.5f*side+float(x-ix);y0=.5f*side+float(y-iy);
            double depth=(sun.x*eye[0]+sun.y*eye[1]+sun.z*eye[2])*250000.;
            z0=float(depth-std::floor(depth));
        }
        restrictTo(c);
    }
    bool active()const{return filled||(phase>0.f&&pair->filled)||(twin&&ember->active());}
    void merge(const SolarMap& patch){
        if constexpr(Rate==2)if(twin&&patch.twin)ember->merge(*patch.ember);
        if(phase>0.f)pair->merge(*patch.pair);
        if(!patch.filled)return;
        if(!filled){moments=patch.moments;row0=patch.row0;row1=patch.row1;filled=true;return;}
        row0=std::min(row0,patch.row0);row1=std::max(row1,patch.row1);
        int left=int(ax0),right=int(ax1);
        for(int c=0;c<3;c++)for(int y=int(ay0);y<=int(ay1);y++){
            int first=c*count+y*side;
            #pragma omp simd
            for(int x=left;x<=right;x++)moments[first+x]+=patch.moments[first+x];
        }
    }
    void deposit(int i,float z,float m,float spread){
        moments[i]+=m;
        moments[count+i]+=z*m;
        moments[2*count+i]+=(z*z+spread)*m;
    }
    // The pore field lives on the branch in metres. A coarse texel uses
    // the mean optical opening of several leaves in one crown.
    // The fine map retains individual holes at stable local coordinates.
    static constexpr float frequency=3.8f,contrast=1.56f;
    static float leafPore(uint32_t code,float p,float q){
        float x=p*frequency,y=q*frequency;
        int i=int(std::floor(x)),j=int(std::floor(y));
        float u=smooth1(x-i),v=smooth1(y-j);
        uint32_t address=code+uint32_t(i)*pitchX+uint32_t(j)*pitchY;
        auto at=[&](uint32_t delta){return float(mixBits(address+delta)>>8)*(1.f/16777216.f);};
        float a=at(0),b=at(pitchY);
        a+=(at(pitchX)-a)*u;
        b+=(at(uint32_t(pitchX)+pitchY)-b)*u;
        return (.5f-.5f*contrast)+(a+(b-a)*v)*contrast;
    }
    static F leafPore(uint32_t code,F p,float q){
        F x=p*frequency;
        float y=q*frequency;
        F i=floorF(x),u=ease(x-i);
        int j=int(std::floor(y));
        float v=smooth1(y-j);
        I address=addi(ivec(int32_t(code+uint32_t(j)*pitchY)),muli(toI(i),pitchX));
        auto at=[&](uint32_t delta){return peri::rand(addi(address,ivec(int32_t(delta))));};
        F a=at(0),b=at(pitchY);
        a=a+(at(pitchX)-a)*u;
        b=b+(at(uint32_t(pitchX)+pitchY)-b)*u;
        return (.5f-.5f*contrast)+(a+(b-a)*v)*contrast;
    }
    void cast(Vec center,Vec axis,float r,float l,float strength,uint32_t code){
        if constexpr(Local&&Rate==2){
            // align() copies today's axes and optical dimensions into
            // both live knots. Only the sub-cell registration differs.
            // A dormant primary can have an uninitialized second chart.
            if(phase>0.f&&light>0.f){
                projectLobe<true>(center,axis,r,l,strength,code);
                return;
            }
        }
        if(phase>0.f)pair->projectLobe(center,axis,r,l,strength,code);
        if constexpr(Rate==2)if(twin)ember->cast(center,axis,r,l,strength,code);
        projectLobe(center,axis,r,l,strength,code);
    }
    struct ProjectedLobe {
        float z,u,v,width,height,metric,slope,inv,dz2,strength;
    };
    // Trees grown side by side note their lobes. The map is painted
    // afterwards in bands of rows, each by one thread and in the order of
    // growth, so that nothing depends on who grew what.
    struct Stamp {float x,y;ProjectedLobe lobe;uint32_t code;};
    std::vector<Stamp> stamps;
    bool noting=false;
    void note(){
        noting=true;
        if(phase>0.f)pair->note();
        if constexpr(Rate==2)if(twin)ember->note();
    }
    void openBands(const std::vector<const SolarMap*>& all){
        if(phase>0.f)pair->openBands(inner(all,false));
        if constexpr(Rate==2)if(twin)ember->openBands(inner(all,true));
        noting=false;filled=false;
        for(const auto* q:all)filled|=!q->stamps.empty();
        if(!filled)return;
        moments.resize(3*size_t(count));packed.resize(4*size_t(count));
        row0=sealed0=0;row1=sealed1=side-1;
    }
    void band(const std::vector<const SolarMap*>& all,int part,int of){
        if(phase>0.f)pair->band(inner(all,false),part,of);
        if constexpr(Rate==2)if(twin)ember->band(inner(all,true),part,of);
        if(!filled)return;
        const int from=side*part/of,to=side*(part+1)/of-1;
        for(int c=0;c<3;c++)std::fill(moments.begin()+c*count+from*side,moments.begin()+c*count+(to+1)*side,0.f);
        for(const auto* q:all)for(const auto& s:q->stamps){
            const int y0=std::max(from,int(s.y-s.lobe.height)),y1=std::min(to,int(s.y+s.lobe.height));
            if(y0<=y1)paint(s.x,s.y,s.lobe,s.code,y0,y1);
        }
        sealRows(from,to);
    }
    static std::vector<const SolarMap*> inner(const std::vector<const SolarMap*>& all,bool red){
        std::vector<const SolarMap*> next;next.reserve(all.size());
        for(const auto* q:all)next.push_back(red?q->ember.get():q->pair.get());
        return next;
    }
    template<bool paired=false>
    void projectLobe(Vec center,Vec axis,float r,float l,float strength,uint32_t code){
        // Keep the original accumulation order even when only one
        // shutter sample intersects this receiver.
        auto companion=[&](){
            if constexpr(paired)if(twin)ember->cast(center,axis,r,l,strength,code);
        };
        float z=dot3(center,sun);
        if(z<-.5f*side/rate-l-r){companion();return;}
        const float px=rate*dot3(center,a),py=rate*dot3(center,b);
        float x=x0+px,y=y0+py;
        float u=dot3(axis,a),v=dot3(axis,b);
        const float r2=r*r,l2=l*l,d=l2-r2;
        const float extra=star+(Rate==8?0.46000f:0.59000f)/(rate*rate);
        const float radial=r2+extra,axial=l2+extra;
        // Test the exact convolved bounds before the projected area
        // ratio, reciprocal depths or inverse metric are needed.
        float width=rate*std::sqrt(std::max(.0f,radial+u*u*d));
        float height=rate*std::sqrt(std::max(.0f,radial+v*v*d));
        auto touches=[&](float x,float y){
            if constexpr(!Local)
                if(x+width<ax0||x-width>ax1||y+height<ay0||y-height>ay1)return false;
            return !(x+width<=0||x-width>=side-1||y+height<=0||y-height>=side-1);
        };
        const bool here=touches(x,y);
        float otherX=0.f,otherY=0.f;
        bool there=false;
        if constexpr(paired){
            otherX=pair->x0+px;otherY=pair->y0+py;
            there=touches(otherX,otherY);
        }
        if(!here&&!there){companion();return;}
        const float minor=r2+d*(u*u+v*v);
        const float ratio=r2*minor/(radial*(minor+extra));
        const float resolved=strength*std::sqrt(std::max(.0f,ratio));
        const float w=dot3(axis,sun);
        const float h=radial/axial-1.f,metric=h/(1.f+h*w*w),slope=-w*metric;
        const float inv=1.f/radial;
        const float dz2=.216f*radial/(1.f+h*w*w);
        const ProjectedLobe lobe{z,u,v,width,height,metric,slope,inv,dz2,resolved};
        if constexpr(paired){
            if(there)pair->rasterize(otherX,otherY,lobe,code);
            companion();
        }
        if(here)rasterize(x,y,lobe,code);
    }
    void rasterize(float x,float y,const ProjectedLobe& lobe,uint32_t code){
        if(noting){stamps.push_back({x,y,lobe,code});return;}
        int y0=std::max(0,int(y-lobe.height)),y1=std::min(side-1,int(y+lobe.height));
        if(!filled){moments.assign(3*count,0.f);filled=true;row0=y0;row1=y1;}
        else{row0=std::min(row0,y0);row1=std::max(row1,y1);}
        paint(x,y,lobe,code,y0,y1);
    }
    void paint(float x,float y,const ProjectedLobe& lobe,uint32_t code,int y0,int y1){
        const auto [z,u,v,width,height,metric,slope,inv,dz2,strength]=lobe;
        int x0=std::max(0,int(x-width)),x1=std::min(side-1,int(x+width));
#ifdef __AVX512F__
        // Update complete rows in 16-texel groups. The density test masks
        // optical weight, so untouched cells retain their exact moments.
        // Clipping the packet's right edge to side-16 keeps each read
        // within the same row, including a one-column final footprint.
        if(x1-x0>=6){
            const I lanes=_mm512_setr_epi32(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15);
            for(int j=y0;j<=y1;j++){
                float q=(j-y)/rate,sy=q*q;
                for(int lo=x0;lo<=x1;lo+=16){
                    int first=std::min(side-16,lo);
                    I ix=addi(ivec(first),lanes);
                    F p=(toF(ix)-x)*(1.f/rate);
                    F proj=p*u+q*v;
                    F length=1.f-inv*(p*p+sy+metric*proj*proj);
                    unsigned inside=unsigned(_mm512_cmp_ps_mask(length.v,_mm512_setzero_ps(),_CMP_GT_OQ));
                    unsigned keep=inside&((1u<<std::min(16,x1+1-first))-1u)&(65535u<<(lo-first));
                    if(!keep)continue;
                    F pore=code?(Rate==8?leafPore(code,p,q):F(.507f)):F(.881f);
                    F coverage=ease(sat(1.38f*length+1.23f*pore-.887f));
                    F mass=strength*length*(.075f+1.71f*coverage);
                    F depth=z+slope*proj;
                    auto offer=[&](int layer,F value){
                        float* m=moments.data()+j*side+first+count*layer;
                        _mm512_mask_storeu_ps(m,keep,_mm512_add_ps(_mm512_loadu_ps(m),value.v));
                    };
                    offer(0,mass);offer(1,depth*mass);
                    offer(2,(depth*depth+dz2*length)*mass);
                }
            }
            return;
        }
#endif
        for(int j=y0;j<=y1;j++){
            float q=(j-y)/rate,sy=q*q;
            for(int i=x0;i<=x1;i++){
                float p=(i-x)/rate;
                float proj=p*u+q*v;
                float length=1.f-inv*(p*p+sy+metric*proj*proj);
                if(length<=0.f)continue;
                float pore=code?(Rate==8?leafPore(code,p,q):.507f):.881f;
                float coverage=smooth1(1.38f*length+1.23f*pore-.887f);
                float mass=strength*length*(.075f+1.71f*coverage);
                deposit(j*side+i,z+slope*proj,mass,dz2*length);
            }
        }
    }
    void limb(Vec p,Vec q,float radius){
        if(burst<=0.f||radius<(Rate==8?.027f:.095f))return;
        Vec d=diff(q,p);
        float length=std::sqrt(dot3(d,d));
        if(length<=.055f)return;
        cast(blend(p,q,.5f),scale(d,1.f/length),radius+.504f/rate,
             length*.656f,burst*std::min(5.f,14.4f*radius),0);
    }
    void lobe(Vec p,Vec axis,float radius,float height,float fade,uint32_t seed){
        if(burst<=0.f)return;
        cast(p,axis,radius,height,burst*fade*1.41f,seed);
    }
    inline F extinction(V d,F dist,F pixel,F weight)const{
        if(!any(weight>0.f))return F(0);
        if(!filled&&!(phase>0.f&&pair->filled))return F(0);
        auto project=[&](const SolarMap& g){
            V offset=d*lo(.5f*g.side/rate,dist);
            return V(dot(offset,V(g.a)),dot(offset,V(g.b)),dot(offset,V(g.sun)));
        };
        // The two lattices move independently. Their viewing axes are
        // both those of the current sun. Keep each dormant primary's
        // axes independent during a companion-only twilight.
        const V axis=project(*this);
        F initial=absorb(axis,dist,pixel,weight);
        if(!(phase>0.f))return initial;
        const V next=light>0.f?axis:project(*pair);
        return mix(initial,pair->absorb(next,dist,pixel,weight),phase);
    }
    inline F absorb(V axis,F dist,F pixel,F weight)const{
        if(!filled)return F(0);
        F x=lo(side-1.01f,hi(x0+rate*axis.x,0.f));
        F y=lo(side-1.01f,hi(y0+rate*axis.y,0.f));
        I ix=toI(x),iy=toI(y),base=addi(ix,muli(iy,side));
        F u=x-toF(ix),v=y-toF(iy);
        int first;
        __builtin_memcpy(&first,&base,sizeof(first));
        // One texel keeps its four optical values side by side. All
        // corners of a ray come from two short reads, one on each row.
        F mass,depth,squared,covered;
        const float* t=packed.data();
#if defined(__AVX512F__)
        static_assert(sizeof(I)==64);
        const bool same=all(_mm512_cmpeq_epi32_mask(base,ivec(first)));
#else
        const bool same=all(absF(toF(xori(base,ivec(first))))<.5f);
#endif
        if(same){
            const float *p=t+4*first,*q=p+4*side;
            auto cell=[&](int k) __attribute__((always_inline)){
                return mix(mix(F(p[k]),F(p[k+4]),u),mix(F(q[k]),F(q[k+4]),u),v);
            };
            mass=cell(0);
            if(!any(mass>0.f))return F(0);
            depth=cell(1);squared=cell(2);covered=cell(3);
        }else{
#if defined(__AVX512F__)
            // A 4 by 4 block holds all four corners of a 3 by 3 group of
            // cells. Its four rows are four registers for all planes.
            const int left=_mm_extract_epi32(_mm512_extracti32x4_epi32(ix,1),3)-1;
            const int top=_mm_extract_epi32(_mm512_extracti32x4_epi32(iy,1),3)-1;
            const I tx=_mm512_sub_epi32(ix,ivec(left)),ty=_mm512_sub_epi32(iy,ivec(top));
            __m512 plane[4];
            if(unsigned(left)<=unsigned(side-4)&&unsigned(top)<=unsigned(side-4)&&
               all(_mm512_cmplt_epu32_mask(_mm512_max_epu32(tx,ty),ivec(3)))){
                const float* p=t+4*(left+top*side);
                planes(_mm512_loadu_ps(p),_mm512_loadu_ps(p+4*side),
                       _mm512_loadu_ps(p+8*side),_mm512_loadu_ps(p+12*side),plane);
                // After the exchange a column of the block is contiguous.
                const I slot=addi(ty,_mm512_slli_epi32(tx,2));
                const I right=addi(slot,ivec(4)),below=addi(slot,ivec(1)),across=addi(slot,ivec(5));
                auto tile=[&](int k) __attribute__((always_inline)){
                    auto at=[&](const I& q) __attribute__((always_inline)){return F(_mm512_permutexvar_ps(q,plane[k]));};
                    return mix(mix(at(slot),at(right),u),mix(at(below),at(across),u),v);
                };
                mass=tile(0);
                if(!any(mass>0.f))return F(0);
                depth=tile(1);squared=tile(2);covered=tile(3);
            }else{
                alignas(64) int at[16];
                _mm512_store_si512(at,_mm512_slli_epi32(base,2));
                const int row=4*side;
                auto two=[&](int a,int b,int down) __attribute__((always_inline)){
                    return _mm512_castpd_ps(_mm512_insertf64x4(
                        _mm512_castps_pd(_mm512_castps256_ps512(_mm256_loadu_ps(t+at[a]+down))),
                        _mm256_castps_pd(_mm256_loadu_ps(t+at[b]+down)),1));
                };
                auto pair=[&](int a,int b) __attribute__((always_inline)){
                    const __m512i who=_mm512_inserti64x4(_mm512_set1_epi32(a),_mm256_set1_epi32(b),1);
                    return mix(F(two(a,b,0)),F(two(a,b,row)),F(_mm512_permutexvar_ps(who,v.v)));
                };
                auto four=[&](int k,__m512 share) __attribute__((always_inline)){
                    const F l=pair(k,k+4),h=pair(k+8,k+12);
                    return mix(F(_mm512_shuffle_f32x4(l.v,h.v,0x88)),F(_mm512_shuffle_f32x4(l.v,h.v,0xdd)),F(share)).v;
                };
                planes(four(0,_mm512_permute_ps(u.v,0x00)),four(1,_mm512_permute_ps(u.v,0x55)),
                       four(2,_mm512_permute_ps(u.v,0xaa)),four(3,_mm512_permute_ps(u.v,0xff)),plane);
                mass=F(plane[0]);
                if(!any(mass>0.f))return F(0);
                depth=F(plane[1]);squared=F(plane[2]);covered=F(plane[3]);
            }
#else
            const I start=muli(base,4);
            auto gather=[&](int k) __attribute__((always_inline)){
                const float *p=t+k,*q=p+4*side;
                return mix(mix(SunBrush::gather(p,start),SunBrush::gather(p+4,start),u),
                           mix(SunBrush::gather(q,start),SunBrush::gather(q+4,start),u),v);
            };
            mass=gather(0);
            if(!any(mass>0.f))return F(0);
            depth=gather(1);squared=gather(2);covered=gather(3);
#endif
        }
        F inv=1.f/hi(.00001f,mass);
        F mean=depth*inv,spread=sqrtF(hi(0,squared*inv-sq(mean)));
        F incidence=mean-axis.z-.034f-.78f*dist*pixel;
        F front=sat(.5f+incidence/(.126f+2.16f*spread));
        if(!any(front<1.f))return weight*covered;
        F tau=mass*front;
        // A zero partial depth contributes exactly zero. A fully
        // covered beam already has its power in the fourth plane.
        if(!any((front<1.f)&(tau>0.f)))return weight*sel(front<1.f,F(0),covered);
        auto absorb=[](F t){return 1.f-1.f/(1.f+t*(1.f+t*(.5f+t*(.16666667f+t*(.041666667f+.008333333f*t)))));};
        F correction=covered/hi(.00001f,absorb(mass));
        return weight*sel(front<1.f,absorb(tau)*correction,covered);
    }
};
// Two nested, sun-fixed grids resolve different depths. The first
// retains leaf gaps. The second follows whole moving sprays over the
// shaded understory, upper branches, cones and trunks. Their footprints
// overlap by 6.8 metres. Both receive the same world-space geometry.
#include "timber-light.hpp"
struct TreeLight {
    SolarWood timber;
    // In the sheltered air, illuminate the aerosol column along the
    // observer ray, sampling the same finite canopy as the surface.
    // The solar grid is centred on integral metre coordinates. Values
    // represent the direct term after extinction, not a screen filter.
    struct Veil {
        static constexpr int n=120,layers=17,plane=n*n;
        std::vector<float> direct;
        float density=0,x0=0,y0=0,z0=0;
        std::unique_ptr<Veil> alternate;
        void fill(const SolarMap<2>& g,const Camera& c,float mist,float cloud,float clearance){
            if(g.phase>0.f){
                if(!alternate)alternate=std::make_unique<Veil>();
                alternate->fill(*g.pair,c,mist,cloud,clearance);
            }
            density=0;
            if(!g.filled||g.light<=0.f||clearance>=38.f)return;
            using Grid=SolarMap<2>;
            constexpr int side=Grid::side;
            constexpr int offset=(side-n)/2;
            x0=g.x0-offset;y0=g.y0-offset;
            z0=g.z0+.5f*(layers-1);
            // Representative projected cover in an area around the eye.
            float support=0,area=0;
            for(int y=34;y<86;y++)for(int x=34;x<86;x++){
                float a=x-x0,b=y-y0;
                float w=std::max(0.f,1.f-(a*a+b*b)*.0016f);
                float tau=g.moments[(y+offset)*side+x+offset];
                support+=w*tau/(1.f+tau);area+=w;
            }
            float cover=smooth1((support/area-.041f)*2.87f);
            density=cover*smooth1((38.f-clearance)*.056f)*g.light*g.exposure*
                    (.00277f+.00438f*mist+.00419f*cloud);
            if(density<.00002f){density=0;return;}
            direct.resize(plane*layers);
            alignas(64) float weight[n],mean[n],radius[n];
            for(int y=0;y<n;y++){
                const float* row=g.moments.data()+(y+offset)*side+offset;
                for(int x=0;x<n;x++){
                    float tau=row[x],inv=1.f/std::max(.00001f,tau);
                    float z=row[Grid::count+x]*inv;
                    float width=1.f/std::sqrt(std::max(3.21f,3.21f+row[2*Grid::count+x]*inv-z*z));
                    weight[x]=tau;mean[x]=z;radius[x]=.343f*width;
                }
                for(int l=0;l<layers;l++){
                    float along=(float(l)-z0)*4.f;
                    float* dst=direct.data()+y*n+l*plane;
                    #pragma omp simd
                    for(int x=0;x<n;x++){
                        float m=weight[x]*smooth1(.5f+(mean[x]-along)*radius[x]);
                        dst[x]=1.f/(1.f+m*(1.f+.432f*m));
                    }
                }
            }
        }
        inline F sample(F x,F y,F z)const{
            F u=frac(x),v=frac(y),w=frac(z);
            I index=addi(toI(x),addi(muli(toI(y),n),muli(toI(z),plane)));
            // A whole ray packet often lies in one octant of the solar
            // voxel. Broadcast that voxel's coefficients directly. The
            // more general path covers silhouette and high-angle steps.
            int first;
            __builtin_memcpy(&first,&index,sizeof(first));
            if(all(absF(toF(xori(index,ivec(first))))<.5f)){
                auto same=[&](int layer){
                    const float* t=direct.data()+layer*plane+first;
                    return mix(mix(F(t[0]),F(t[1]),u),mix(F(t[n]),F(t[n+1]),u),v);
                };
                return mix(same(0),same(1),w);
            }
            auto at=[&](int layer){
                const float* t=direct.data()+layer*plane;
                return mix(mix(SunBrush::gather(t,index),SunBrush::gather(t+1,index),u),
                           mix(SunBrush::gather(t+n,index),SunBrush::gather(t+n+1,index),u),v);
            };
            return mix(at(0),at(1),w);
        }
        inline void transport(const SolarMap<2>& g,V d,F dist,V& color)const{
            V shifted=color;
            integrate(g,d,dist,color);
            if(g.phase>0.f&&alternate){
                alternate->integrate(*g.pair,d,dist,shifted);
                color=mix(color,shifted,g.phase);
            }
        }
        inline void transportPair(const SolarMap<2>& g,V d,F far,V& back,F front,V& local)const{
            V next=back,near=local;
            integrate<true>(g,d,far,back,front,&local);
            if(g.phase>0.f&&alternate){
                alternate->integrate<true>(*g.pair,d,far,next,front,&near);
                back=mix(back,next,g.phase);
                local=mix(local,near,g.phase);
            }
        }
        template<bool split=false>
        inline void integrate(const SolarMap<2>& g,V d,F dist,V& color,F front=0.f,V* local=nullptr)const{
            if(density==0.f)return;
            F cosine=dot(d,V(g.sun));
            F x=2.f*dot(d,V(g.a)),y=2.f*dot(d,V(g.b)),z=.25f*cosine;
            F column=0,inner=0;
            // Each daylit interval is integrated only as far as the
            // winning opaque surface. A clipped last bin shrinks in
            // length and slides its midpoint continuously with depth.
            auto count=[&](float start,float width){
                F length=lo(width,hi(dist-start,0.f));
                F close=0.f;
                if constexpr(split)close=lo(width,hi(front-start,0.f));
                if(!any((length>0.f)|(close>0.f)))return;
                F t=start+.5f*length;
                F sun=sample(x0+x*t,y0+y*t,z0+z*t);
                column=column+length*sun;
                if constexpr(split){
                    // Both sightlines share every whole interval. Only
                    // a clipped interval needs another trilinear sample.
                    if(!any(close>0.f))return;
                    if(any((close>0.f)&(absF(close-length)>0.f))){
                        t=start+.5f*close;
                        sun=sample(x0+x*t,y0+y*t,z0+z*t);
                    }
                    inner=inner+close*sun;
                }
            };
            count(0.f,1.4f);count(1.4f,1.8f);count(3.2f,2.1f);
            count(5.3f,2.4f);count(7.7f,2.9f);count(10.6f,3.6f);
            count(14.2f,4.7f);count(18.9f,5.2f);
            F r=1.f/sqrtF(hi(.1f,1.2704f-1.04f*cosine));
            F phase=.267f+1.553f*(.7296f*r*r*r);
            auto path=[&](V& c,F range,F lit){
                F depth=lo(24.1f,range)*density,transmission=1.f/(1.f+depth);
                V scattering=foliage::flux.sunRGB*V(.917f,.784f,.487f)*(lit*(phase*density))+
                             foliage::flux.fill*V(.245f,.319f,.379f)*depth;
                c=(c+scattering)*transmission;
            };
            path(color,dist,column);
            if constexpr(split)path(*local,front,inner);
        }
    };
    Veil veil;
    SolarMap<8> near;
    SolarMap<2> glade;
    float light=0;
    // A reused part can skip begin() above the local canopy. Either
    // sun admits this map, and both shutter samples can carry mist.
    // Keep the storage while retiring the previous projection.
    void retire(){
        light=0.f;
        glade.twin=false;
        veil.density=0.f;
        if(veil.alternate)veil.alternate->density=0.f;
    }
    void begin(const Camera& c,const Frame& frame,Vec key,float skyShade){
        retire();
        timber.begin();
        near.begin(c,frame,key,skyShade);
        glade.begin(c,frame,key,skyShade);
        light=near.light;
    }
    void tree(float dist){
        near.burst=light>0.f?smooth1((55.f-dist)*.076f):0.f;
        glade.burst=(light>0.f||glade.twin)?smooth1((127.f-dist)*.028f):0.f;
        if(glade.twin)glade.ember->burst=glade.burst;
    }
    void note(){near.note();glade.note();}
    void openBands(const std::vector<const TreeLight*>& all){near.openBands(maps(all,&TreeLight::near));glade.openBands(maps(all,&TreeLight::glade));}
    void band(const std::vector<const TreeLight*>& all,int part,int of){
        near.band(maps(all,&TreeLight::near),part,of);
        glade.band(maps(all,&TreeLight::glade),part,of);
    }
    template<class Map> static std::vector<const Map*> maps(const std::vector<const TreeLight*>& all,Map TreeLight::*which){
        std::vector<const Map*> found;found.reserve(all.size());
        for(const auto* q:all)found.push_back(&(q->*which));
        return found;
    }
    void merge(const TreeLight& patch){
        timber.merge(patch.timber);
        near.merge(patch.near);
        glade.merge(patch.glade);
    }
    void limb(Vec p,Vec q,float radius){
        timber.add(near,p,q,radius);
        glade.limb(p,q,radius);
    }
    void lobe(Vec p,Vec axis,float radius,float height,float fade,uint32_t seed){
        near.lobe(p,axis,radius,height,fade,seed);
        glade.lobe(p,axis,radius,height,fade,seed);
    }
    F emberGate(F dist)const{
        return glade.twin?glade.ember->light*smooth(66.f,44.f,dist):F(0);
    }
    F gate(F dist)const{
        return light*smooth(66.f,44.f,dist);
    }
    bool active()const{
        return (light>0.f||glade.twin)&&(near.active()||glade.active()||!timber.links.empty());
    }
    inline std::pair<F,F> attenuationAt(V d,F z,F pixel)const{
        if(!any(z<66.f))return {F(0),F(0)};
        F high=smooth(17.43f,10.6f,z);
        F leaves=near.extinction(d,z,pixel,high);
        F primary=(mix(leaves,high,timber.opacity(near,d,z,pixel,high))+
            glade.extinction(d,z,pixel,1.f-high))*gate(z);
        F companion=glade.twin?glade.ember->extinction(d,z,pixel,emberGate(z)):F(0);
        return std::pair<F,F>{primary,companion};
    }
    // The same air in front of something drawn after the wood.
    inline void air(V d,F metres,V& color)const{
        if(active())veil.transport(glade,d,metres,color);
    }
    static bool separateMist(){
        static const bool active=[]{
            const char* value="1";
            return value&&std::atoi(value)!=0;
        }();
        return active;
    }
    // Transport the leaf and its opening independently. A common
    // scattering term on the mixed pixel would later be divided by
    // coverage when recovering the foreground for planetary air.
    IN_LIGHT void passage(V d,F depth,V& color,foliage::Layers& layer)const
#ifdef PART_LIGHT
    {
        const F coverage=layer.maskAlpha;
        const auto split=coverage>0.f;
        if(!any(split)){veil.transport(glade,d,depth*1.e6f,color);return;}
        V remote=sel(split,layer.back,color);
        V local=foliage::display((color*color-layer.back*layer.back*(1.f-coverage))*(1.f/hi(.000001f,coverage)));
        veil.transportPair(glade,d,sel(split,layer.base,depth)*1.e6f,remote,layer.front*1.e6f,local);
        const V out=foliage::display(mix(remote*remote,local*local,coverage));
        color=sel(split,out,remote);
        layer.back=sel(split,remote,layer.back);
        // Keep the conditional colour intact through Layers::transport,
        // even at night with an emitter behind a sliver of the leaf.
        layer.street=local;
        layer.streetMask=mask(F(1),split);
        layer.hasStreet=true;
    }
#else
    ;
#endif
    inline void receive(V d,F depth,F pixel,V& color,bool* splitMist=nullptr)const{
        if(!active())return;
        F dist=depth*1.e6f;
        bool haze=veil.density!=0.f||(glade.phase>0.f&&veil.alternate&&veil.alternate->density!=0.f);
        auto& field=foliage::flux;
        const bool defer=haze&&splitMist&&separateMist()&&
            any((field.coverage>.000016f)&(field.coverage<.999984f));
        if(defer)*splitMist=true;
        if(field.resolve){
            F bed=field.bedRange(dist);
            if(!haze&&!any(bed<66.f))return;
            auto base=attenuationAt(d,bed,pixel);
            V back=color*(V(1)-V(.678f,.578f,.489f)*base.first)+field.fill*V(.056f,.079f,.088f)*base.first;
            field.screenBed(color,V(1),back,base.first,base.second,false);
            if(haze&&!defer)veil.transport(glade,d,dist,color);
            return;
        }
        if(!haze&&!any(dist<66.f))return;
        F high=smooth(17.43f,10.6f,dist);
        F leaves=near.extinction(d,dist,pixel,high);
        F shade=(mix(leaves,high,timber.opacity(near,d,dist,pixel,high))
                 +glade.extinction(d,dist,pixel,1.f-high))*gate(dist)*near.exposure;
        // Sky fill is bluer than the direct beam. The green spectral
        // valley carries light transmitted through more than one leaf.
        V background=color*(V(1)-V(.678f,.578f,.489f)*shade)+foliage::flux.fill*V(.056f,.079f,.088f)*shade;
        foliage::flux.intercept(color,shade,V(.969f,.915f,.974f),background);
        if(haze&&!defer)veil.transport(glade,d,dist,color);
    }
};
TreeLight dapple;

// A stand assigns both the seed of the stem and the habit selected
// by its location. The seed fixes the lean and bark. The habit fixes
// its exact branching pattern, down to the terminal blades. Every
// projection and every shadow donor receives this same immutable tree.
struct BranchSource {
    uint32_t seed,habit;
    float hue;
    Vec up;
    float height,girth,type,amount,spread,leaning,drought;
    int species;
    uint8_t family;
    // The bank is only an index. A replacement tree in the same world
    // slot may even share the seed and habit of its predecessor.
    bool operator==(const BranchSource& q)const{
        return seed==q.seed&&habit==q.habit&&hue==q.hue&&species==q.species&&family==q.family&&
               up.x==q.up.x&&up.y==q.up.y&&up.z==q.up.z&&height==q.height&&girth==q.girth&&
               type==q.type&&amount==q.amount&&spread==q.spread&&leaning==q.leaning&&drought==q.drought;
    }
};

// A distant membrane keeps its parent light-space coordinates even
// after it leaves the near grove. Store only the subtree visible in
// this command, but include every caster attached to that root.
// The shade inside one crown, kept with the tree. It is cast from the tree's
// still pose in metres from its own root, for a sun that stands at a fixed tick
// of solar time. No camera, wind or picture enters it, so every picture of this
// process reads the same map. Two ticks are blended as the sun moves on. Ticks
// of different trees fall at different moments: they are renewed in turn.
struct CrownShade;
struct CrownKeep {
    // Between two ticks the sun turns by this angle: at the far end of the
    // 48 m of neighbours its shadow moves by a quarter of a texel.
    static double interval(){return .0024/std::abs(ephemeris::tide);}
    double root[3]{};
    BranchSource key{};
    long long tick=0;
    SolarMap<2,true> first,second;      // white star, amber star
    // A birch that stands large in the picture has slimmer leaf clusters.
    // Where one casts here, the slim end is kept beside the full one.
    SolarMap<2,true> slimFirst,slimSecond;
    bool birch=false;
    uint64_t used=0;
    size_t bytes=0;
    bool failed=false;
    std::atomic<bool> ready{false};
    std::mutex gate;
    std::condition_variable open;
    // How to cast it, until it is cast. A map is made when the first shoot
    // asks for its light, by the thread that asks. A tree nobody looks at
    // from here costs nothing, and no block of the picture waits for it.
    std::shared_ptr<CrownShade> job;
    void hand(std::shared_ptr<CrownShade> q){
        {std::lock_guard<std::mutex> hold(gate);if(!ready.load(std::memory_order_relaxed))job=std::move(q);}
        open.notify_all();
    }
    void publish(){
        std::shared_ptr<CrownShade> over;
        {std::lock_guard<std::mutex> hold(gate);over.swap(job);ready.store(true,std::memory_order_release);}
        open.notify_all();
    }
    IN_LIGHT void wait()
#ifdef PART_LIGHT
    {
        if(ready.load(std::memory_order_acquire))return;
        std::unique_lock<std::mutex> hold(gate);
        open.wait(hold,[&]{return job||ready.load(std::memory_order_acquire);});
        if(ready.load(std::memory_order_acquire))return;
        const auto mine=job;
        hold.unlock();
        mine->run();
        hold.lock();
        open.wait(hold,[&]{return ready.load(std::memory_order_acquire);});
    }
#else
    ;
#endif
    struct Bank {
        std::mutex guard;
        uint64_t clock=0;
        std::vector<std::shared_ptr<CrownKeep>> list;
    };
    static constexpr int banks=256;
    // A tall birch holds .56 MiB per tick and needs two ticks. 500 trees in
    // view must fit, or each picture casts again what the last one lost.
    static constexpr size_t share=size_t(4)<<20;      // 1 GiB in all
    static Bank& bank(const BranchSource& key,long long tick){
        static Bank all[banks];
        return all[mixBits(key.seed^key.habit^uint32_t(tick)*2654435761u)%banks];
    }
    // The longest unused ones make room. Whoever still reads one holds it.
    static constexpr size_t most=128;                 // for those never cast
    static void trim(Bank& b,const std::shared_ptr<CrownKeep>& q){
        size_t all=0;
        for(auto& e:b.list)all+=e->bytes;
        while((all>share||b.list.size()>most)&&b.list.size()>2){
            size_t old=b.list.size();
            for(size_t i=0;i<b.list.size();i++)
                if(b.list[i]!=q&&(old==b.list.size()||b.list[i]->used<b.list[old]->used))old=i;
            if(old==b.list.size())break;
            all-=b.list[old]->bytes;
            b.list[old]=std::move(b.list.back());b.list.pop_back();
        }
    }
    // The first who asks has to say how it is cast (mine). Nobody waits here.
    static std::shared_ptr<CrownKeep> take(const double* root,const BranchSource& key,long long tick,bool& mine){
        auto& b=bank(key,tick);
        std::lock_guard<std::mutex> hold(b.guard);
        mine=false;
        for(auto& q:b.list)if(!q->failed&&q->key==key&&q->tick==tick&&q->root[0]==root[0]&&q->root[1]==root[1]&&q->root[2]==root[2]){
            q->used=++b.clock;
            return q;
        }
        auto q=std::make_shared<CrownKeep>();
        for(int i=0;i<3;i++)q->root[i]=root[i];
        q->key=key;q->tick=tick;q->used=++b.clock;q->bytes=sizeof(CrownKeep)+256;
        b.list.push_back(q);
        if(b.list.size()>most)trim(b,q);
        mine=true;
        return q;
    }
    // Its size is known now.
    static void settle(const std::shared_ptr<CrownKeep>& q,bool good){
        auto& b=bank(q->key,q->tick);
        {
            std::lock_guard<std::mutex> hold(b.guard);
            q->failed=!good;
            q->bytes=sizeof(CrownKeep)+sizeof(float)*(q->first.packed.capacity()+q->second.packed.capacity()+
                                                         q->slimFirst.packed.capacity()+q->slimSecond.packed.capacity());
            trim(b,q);
        }
        q->publish();
    }
};
// The tree whose maps are to be cast. One thread takes it, once.
struct CrownShade {
    double root[3]{};
    BranchSource born{};
    bool moving=false;
    double turn=0.;
    long long tick=0;
    std::weak_ptr<CrownKeep> kept[2];
    std::atomic<bool> taken{false};
    void run(){
        if(taken.exchange(true))return;
        static thread_local std::unique_ptr<Garden> hand;
        if(!hand)hand=std::make_unique<Garden>();
        hand->castShade(*this);
    }
};
struct CrownBeam {
    // One caster of a tree: a cluster of leaves, or a length of bough (code
    // 0). give0 and give1 hold the symmetric matrix that turns the sway of
    // the whole tree into the way this part goes with it.
    struct Bud {
        Vec p,axis;float r,h,s;uint32_t code;
        Vec give0{},give1{};
        float slim=1.f;      // width of a birch cluster in a large view
        Vec carried(Vec wind)const{
            return {p.x+give0.x*wind.x+give0.y*wind.y+give0.z*wind.z,
                    p.y+give0.y*wind.x+give1.x*wind.y+give1.y*wind.z,
                    p.z+give0.z*wind.x+give1.y*wind.y+give1.z*wind.z};
        }
    };
    // A clump is a solar caster even when the image represents its
    // leaves through a filtered projection. Use the light grid's
    // half-cell and quarter-cell widths, independently of leaf detail.
    static constexpr float cutoff=.5f/SolarMap<2>::rate;
    static constexpr float full=.25f/SolarMap<2>::rate;
    // The local inventory ends at the 184 m transfer to remote stems.
    // Once a tree belongs to that inventory, a lens change must not
    // replace its optical depth while it is still nearby. Blend from
    // the end of the local sky donor radius to the remote leaf model.
    static constexpr float donor=127.f,stand=184.f;
    static constexpr float remoteCut=2.f*12.8f*(1.1f/1080.f);
    static constexpr float remoteFull=1.35f*12.8f*(1.1f/1080.f);
    static float limit(float distance2,float support){
        float reach=stand+support;
        return distance2>=reach*reach?remoteCut:cutoff;
    }
    std::shared_ptr<CrownKeep> now,next;
    float phase=0.f,light=0.f,ember=0.f,fine=0.f;
    // Where the middle of the still tree lies for this one shoot. The
    // wind has carried the shoot, its place in the map stays the same.
    Vec centre;
    void receive(V p,F distance,F pixel,F& first,F& second)const{
        if(!now)return;
        // The glade supplies the complementary weight through 66 m.
        // Transfer to the statistical canopy when the detector spans
        // a sizable fraction of the finite solar integration footprint.
        F width=distance*pixel;
        F aperture=mix(smooth(cutoff,full,width),smooth(remoteCut,remoteFull,width),
                       smooth(donor,stand,distance));
        F onset=smooth(44.f,66.f,distance)*aperture;
        if(!any(onset>0.f))return;
        now->wait();
        if(next)next->wait();
        V dp=p-V(centre);
        // A unit displacement argument leaves dp unchanged, and the
        // physical cone diameter is still measured at this leaf.
        auto one=[&](const CrownKeep& k,bool amber,float power){
            const auto& wide=amber?k.second:k.first;
            if(!k.birch||fine<=0.f)return wide.extinction(dp,F(1),width,F(power));
            const auto& slim=amber?k.slimSecond:k.slimFirst;
            F q=slim.extinction(dp,F(1),width,F(power));
            return fine<1.f?mix(wide.extinction(dp,F(1),width,F(power)),q,fine):q;
        };
        auto both=[&](bool amber,float power){
            F q=one(*now,amber,power);
            return next?mix(q,one(*next,amber,power),phase):q;
        };
        if(light>0.f)first=first+onset*both(false,light);
        if(ember>0.f)second=second+onset*both(true,ember);
    }
};
// Every tree casts the same clusters and boughs, in every picture and on every
// crown near it. They follow from its place and its form alone: grown once, in
// the still pose and in metres from the root, and read by all threads.
struct TreeKeep {
    using Buds=std::vector<CrownBeam::Bud>;
    struct Tree {double root[3];BranchSource key;uint64_t used;std::shared_ptr<const Buds> buds;};
    struct Bank {
        std::mutex guard;
        uint64_t clock=0;
        size_t bytes=0;
        std::vector<Tree> list;
        std::shared_ptr<const Buds> at(const double* root,const BranchSource& key){
            for(auto& q:list)if(q.key==key&&q.root[0]==root[0]&&q.root[1]==root[1]&&q.root[2]==root[2]){
                q.used=++clock;
                return q.buds;
            }
            return {};
        }
    };
    static constexpr int banks=256;
    static constexpr size_t share=size_t(256)<<10;      // 64 MiB in all, about 9,000 trees
    static Bank& bank(const BranchSource& key){
        static Bank all[banks];
        return all[mixBits(key.seed^key.habit)%banks];
    }
    static std::shared_ptr<const Buds> find(const double* root,const BranchSource& key){
        auto& b=bank(key);
        std::lock_guard<std::mutex> hold(b.guard);
        return b.at(root,key);
    }
    // Two who grew the same tree found the same. The first one stays.
    static std::shared_ptr<const Buds> keep(const double* root,const BranchSource& key,std::shared_ptr<const Buds> buds){
        auto& b=bank(key);
        std::lock_guard<std::mutex> hold(b.guard);
        if(auto q=b.at(root,key))return q;
        auto size=[](const Tree& q){return sizeof(Tree)+q.buds->size()*sizeof(CrownBeam::Bud);};
        b.list.push_back({{root[0],root[1],root[2]},key,++b.clock,buds});
        b.bytes+=size(b.list.back());
        while(b.bytes>share&&b.list.size()>1){
            size_t old=0;
            for(size_t i=1;i<b.list.size();i++)if(b.list[i].used<b.list[old].used)old=i;
            b.bytes-=size(b.list[old]);
            if(old+1<b.list.size())b.list[old]=std::move(b.list.back());
            b.list.pop_back();
        }
        return buds;
    }
};
struct CrownCollector {
    bool initialized=false;
    bool tracing=false;
    bool requested=false;
    bool admitted=false;
    float pitch=0.f;
    static bool enabled(){
        static const bool allow=[](){
            const char* v="1";
            return v&&v[0]=='1'&&v[1]==0;
        }();
        return allow&&foliage::landEnabled();
    }
    SolarMap<2> origin;
    std::vector<CrownBeam> done;
    std::vector<CrownBeam::Bud> sources;
    // How the part at hand goes with the wind, see Bud.
    Vec give0{},give1{};
    // The tree being drawn: the middle of its still pose, how far the wind
    // has carried the shoot at hand, and the first of its receivers.
    bool open=false,seen=false;
    Vec centre{},shift{};
    float fine=0.f,slim=1.f;
    size_t opened=0;
    void reset(const Camera& c){
        initialized=tracing=requested=admitted=open=seen=false;
        done.clear();
        if(!enabled())return;
        pitch=2.f*c.tanHalf/c.h;
        // coneAngle is pitch times the forward cosine. The widest ray
        // angle in the complete detector bounds that cosine below.
        // Include eight extra pixels on every edge for the aperture.
        const float u=(.5f*c.w+8.f)*pitch,v=(.5f*c.h+8.f)*pitch;
        admitted=44.f*pitch<CrownBeam::cutoff*std::sqrt(1.0001f+u*u+v*v);
    }
    void accept(const Camera& camera,Vec p,float support){
        if(!open)return;
        // The clipped branch hull encloses every rasterized primitive.
        // Controls at its far and near edges must both be eligible.
        float radius2=dot3(p,p);
        requested=radius2>std::max(0.f,44.f-support)*std::max(0.f,44.f-support)
                 &&(dot3(camera.forward,p)-support)*pitch<CrownBeam::limit(radius2,support);
    }
    void prepare(const Camera& c,Vec radial,Vec sun,Vec middle,float distance,float height,bool hidden){
        open=seen=false;
        if(hidden||!admitted)return;
        float support=height*3.5f+3.f;
        if((dot3(middle,c.forward)-support)*pitch>=CrownBeam::limit(dot3(middle,middle),support))return;
        if(distance+height*3.f+3.f<44.f)return;
        if(!initialized){
            struct Receiver {Vec up;float clearance;};
            origin.begin(c,Receiver{radial,0.f},sun,0.f);
            initialized=true;
        }
        if(origin.light<=0.f&&!origin.twin)return;
        open=true;centre=middle;shift={};
        opened=done.size();
        requested=false;
    }
    // Only a tree that is traced for its shade leaves its parts here.
    void tip(Vec p,Vec axis,float r,float h,uint32_t code){
        if(tracing)sources.push_back({p,axis,r,h,1.41f,code,give0,give1,slim});
    }
    void branch(Vec a,Vec b,float radius){
        if(!tracing||radius<.095f)return;
        Vec d=diff(b,a);
        float length=std::sqrt(dot3(d,d));
        if(length<=.055f)return;
        sources.push_back({blend(a,b,.5f),scale(d,1.f/length),radius+.252f,length*.656f,
                           std::min(5.f,14.4f*radius),0,give0,give1});
    }
    uint32_t attach(){
        if(!open||!requested)return 0;
        seen=true;
        CrownBeam q;
        q.centre=add(centre,shift);
        q.light=origin.light;
        q.fine=fine;
        q.ember=origin.twin?origin.ember->light:0.f;
        done.push_back(std::move(q));
        return uint32_t(done.size());
    }
    const CrownBeam* lookup(uint32_t slot)const{
        return slot?&done[slot-1]:nullptr;
    }
} collector;
