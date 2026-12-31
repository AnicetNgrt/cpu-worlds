// Included from rings.hpp inside peri::ringsim.
// The rings from the planet outward, at every width. The distant ring, its shadow on
// the planet and the blocks beside the eye all read this, each at its own footprint.
struct Spectrum {
    static constexpr int n=1<<16;
    static constexpr float left=18.75f,span=16.5f,step=span/n;
    alignas(64) int optical[2*n],mineral[2*n];float slope[2*n];      // slope: how steeply the sheet rises outward, in bending waves
    struct Moment {float intercept,filled,ice,dust;};
    static float clamp(float x){return std::clamp(x,0.f,1.f);}
    static int word(float x,float y){
        unsigned a=unsigned(clamp(x)*65535.f+.5f),b=unsigned(clamp(y)*65535.f+.5f);
        return int(a|(b<<16));
    }
    // Shade, share of clean ice and powder, every 252 m, worked out by planets/simulate/rings.cpp.
    Spectrum(){
        const auto& line=Pieces::get().profile;std::vector<Moment> moments(n);
        for(int i=0;i<n;++i){
            const float tau=line[4*size_t(i)]*(6.f/65535),ice=line[4*size_t(i)+1]*(1.f/65535),dust=line[4*size_t(i)+2]*(.02f/65535);slope[i]=line[4*size_t(i)+3]*(.5f/65535)-.25f;
            float intercept=1-std::exp(-tau);
            moments[i]={intercept,std::min(1.f,tau*50),ice*intercept,dust};
            optical[i]=word(tau/6,1);
            mineral[i]=word(ice,dust*100);
        }
        // Merge intercepted area and the share that is not a gap, not optical depth.
        // Light from straight above is then right, and at a grazing angle only true
        // gaps let the sky through, not every thin ringlet.
        for(int size=n/2;size;size/=2){
            const int start=2*n-2*size;
            for(int i=0;i<size;++i){
                auto a=moments[2*i],b=moments[2*i+1];
                auto m=moments[i]=Moment{(a.intercept+b.intercept)*.5f,(a.filled+b.filled)*.5f,
                                         (a.ice+b.ice)*.5f,(a.dust+b.dust)*.5f};
                float area=std::max(m.filled,m.intercept);
                float q=std::min(.9999f,m.intercept/std::max(1.e-10f,area));
                float tau=-std::log(1-q);
                slope[start+i]=.5f*(slope[start-4*size+2*i]+slope[start-4*size+2*i+1]);
                optical[start+i]=word(tau/6,area);
                mineral[start+i]=word(m.ice/std::max(1.e-10f,m.intercept),m.dust*100);
            }
        }
    }
    F lean(F radius,F width)const{
        const I level=addi(shr(_mm512_castps_si512(lo(16384,hi(1,width*(.91f/step))).v),23),ivec(-127)),count=_mm512_srlv_epi32(ivec(n),level);
        const F a=hi(0,lo(toF(count)-1,sat((radius-left)*(1.f/span))*toF(count)-.5f));const I j=toI(lo(a,toF(count)-2)),i=addi(addi(ivec(2*n),muli(count,-2)),j);return mix(fetch(slope,i),fetch(slope+1,i),a-toF(j));
    }
    static const Spectrum& get(){static const Spectrum disc;return disc;}
    float at(double radius)const{const double x=(radius-left)*(1./step)-.5;if(!(x>0&&x<n-1))return 0;const int i=int(x);const float a=float(optical[i]&65535),b=float(optical[i+1]&65535);return (a+(b-a)*float(x-i))*(6.f/65535.f);}
    // The full planetary radius has metre-sized float increments.
    // Close to the eye, split the optical index before adding metre-
    // scale ray offsets. Most packets use one pair of table entries.
    inline Zone local(double radius,F dr)const{
        double cell=(radius-left)*(1./step)-.5;
        int base=int(cell);
        F u=dr*(1.f/step)+float(cell-base);
        F a,b,c;
        if(!any((u<0)|(u>1))){
            a=mix(float(optical[base]&65535),float(optical[base+1]&65535),u);
            b=mix(float(mineral[base]&65535),float(mineral[base+1]&65535),u);
            c=mix(float(unsigned(mineral[base])>>16),float(unsigned(mineral[base+1])>>16),u);
        }else{
            F i=floorF(u);
            I index=addi(ivec(base),toI(i));
            u=u-i;
            auto fetch=[&](const int* data){
#ifdef __AVX512F__
                return _mm512_i32gather_epi32(index,data,4);
#else
                return _mm512_i32gather_epi32(data,index,4);
#endif
            };
            auto word=[](I value){return toF(_mm512_and_si512(value,ivec(65535)));};
            a=mix(word(fetch(optical)),word(fetch(optical+1)),u);
            I l=fetch(mineral),r=fetch(mineral+1);
            b=mix(word(l),word(r),u);
            c=mix(toF(shr(l,16)),toF(shr(r,16)),u);
        }
        return {a*(6.f/65535.f),b*(1.f/65535.f),c*(.01f/65535.f),1.f};
    }
    inline Zone read(F radius,F width)const{
        // Decompose the power-of-two interval directly. Adjacent footprints
        // share exactly the same endpoint, including across packet boundaries.
        F extent=lo(16384,hi(1,width*(.91f/step)));
        I level=addi(shr(_mm512_castps_si512(extent.v),23),ivec(-127));
        I count=_mm512_srlv_epi32(ivec(n),level);
        F f=toF(count),w=extent*(1.f/n)*f-1;
        F x=sat((radius-left)*(1.f/span))*f;
        auto sample=[&](I size,F cells,F at){
            F a=hi(0,lo(cells-1,at-.5f));
            I j=toI(lo(a,cells-2));
            I start=addi(ivec(2*n),muli(size,-2));
            I index=addi(start,j);
            F fraction=a-toF(j);
            auto load=[&](const int* data){
#ifdef __AVX512F__
                return _mm512_i32gather_epi32(index,data,4);
#else
                return _mm512_i32gather_epi32(data,index,4);
#endif
            };
            auto pair=[&](const int* data,F& first,F& second){
                I l=load(data),r=load(data+1);
                first=mix(toF(_mm512_and_si512(l,ivec(65535))),toF(_mm512_and_si512(r,ivec(65535))),fraction);
                second=mix(toF(shr(l,16)),toF(shr(r,16)),fraction);
            };
            Zone q;
            pair(optical,q.tau,q.area);pair(mineral,q.ice,q.dust);
            return q;
        };
        Zone a=sample(count,f,x);
        if(!any(w>0))return {a.tau*(6.f/65535.f),a.ice*(1.f/65535.f),
                             a.dust*(.01f/65535.f),a.area*(1.f/65535.f)};
        Zone b=sample(shr(count,1),f*.5f,x*.5f);
        return {mix(a.tau,b.tau,w)*(6.f/65535.f),mix(a.ice,b.ice,w)*(1.f/65535.f),
                mix(a.dust,b.dust,w)*(.01f/65535.f),mix(a.area,b.area,w)*(1.f/65535.f)};
    }
};
inline Zone zone(F r,F width){return Spectrum::get().read(r,width);}
