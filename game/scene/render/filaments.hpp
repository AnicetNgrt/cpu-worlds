// Included from rings.hpp inside peri::ringsim.
// A one-dimensional distribution of semimajor axes. Build it once per
// worker. The distant ring, eclipses on the planet, and the population of
// solid fragments all read this same distribution, at their own footprint.
struct Spectrum {
    static constexpr int n=1<<16;
    static constexpr float left=18.75f,span=16.5f,step=span/n;
    alignas(64) int optical[2*n],mineral[2*n];
    struct Moment {float intercept,square,ice,dust;};
    static float clamp(float x){return std::clamp(x,0.f,1.f);}
    static float ease(float x){x=clamp(x);return x*x*(3-2*x);}
    static int word(float x,float y){
        unsigned a=unsigned(clamp(x)*65535.f+.5f),b=unsigned(clamp(y)*65535.f+.5f);
        return int(a|(b<<16));
    }
    Spectrum(){
        std::vector<float> transport(n),flour(n);
        uint32_t state=0x9efd445u;
        auto unit=[&](){
            state^=state<<13;state^=state>>17;state^=state<<5;
            return float(state>>8)*(1.f/16777216);
        };
        // A displacement of material must have shoulders on either side.
        // Its radial derivative (1-x^2)^2 (1-7 x^2) integrates to zero
        // separately on each side, even for asymmetric inner/outer widths.
        for(float s=.68f;s>.00078f;s*=.448f){
            for(float c=0;c<span;c+=s*(.28f+.94f*unit())){
                float width=s*(.47f+1.52f*unit()),skew=.28f*(unit()-.5f);
                float left=width*(1-skew),right=width*(1+skew);
                float power=.42f+.36f*std::min(1.f,s*3.f);
                float flow=(unit()-.61f)*power*(.81f+.38f*unit());
                float dust=(unit()-.5f)*.265f;
                int a=std::max(0,int((c-left)/step)),b=std::min(n,int((c+right)/step+1));
                for(int i=a;i<b;++i){
                    float x=(i+.5f)*step-c;
                    float r=x/(x<0?left:right),w=std::max(0.f,1-r*r);
                    transport[i]+=flow*w*w*(1-7*r*r);
                    flour[i]+=dust*w*w;
                }
            }
        }
        // Each resonance launches a compression wave. The wavelength
        // shortens along its direction of travel until damping wins.
        struct Source{float pole,range,cycles,depth;};
        constexpr Source emitters[]={
            {21.523f,.406f,13,.26f},{22.017f,-.328f,22,.24f},
            {23.885f,-.794f,31,.32f},{24.165f,.178f,15,.41f},
            {25.567f,-.543f,28,.32f},{25.826f,.195f,9,.34f},
            {27.013f,.694f,31,.43f},{27.814f,.341f,27,.38f},
            {29.275f,-.24f,18,.48f},{30.697f,.636f,33,.28f},
            {32.722f,-.536f,19,.49f},{32.871f,.348f,11,.38f},
            {33.149f,.27f,13,.29f},{34.419f,-.258f,23,.32f}
        };
        for(auto q:emitters){
            int a=int((q.pole-left)/step),d=q.range>0?1:-1;
            for(int j=0;j*step<std::abs(q.range);j++){
                float u=j*step/std::abs(q.range);
                float v=std::sin((6.2831853f*q.cycles)*u*(.155f+.845f*u));
                transport[a+j*d]+=q.depth*ease(13*u)*(1-u)*(1-u)*(v+.22f-.44f*v*v);
            }
        }
        std::vector<Moment> moments(n);
        for(int i=0;i<n;++i){
            float r=left+(i+.5f)*step;
            auto edge=[&](float a,float b){return ease((r-a)/(b-a));};
            auto lane=[&](float a,float b,float w){
                return ease((r-a)/w+.5f)-ease((r-b)/w+.5f);
            };
            float c=lane(21.508f,23.889f,.139f),b=lane(24.162f,29.272f,.049f);
            float a=lane(30.733f,34.417f,.054f),v=lane(19.087f,21.55f,.49f);
            float halo=lane(19.009f,34.85f,.31f);
            float column=.0021f*halo+v*(.026f+.094f*edge(19.3f,21.47f))+.27f*c;
            column+=b*(.879f+1.176f*edge(24.39f,27.23f))+a*(.563f+.512f*edge(31.3f,33.41f));
            column*=(1-.91f*lane(25.54f,25.837f,.036f))*(1-.83f*lane(27.705f,27.832f,.064f))
                   *(1-.69f*lane(28.733f,28.887f,.152f))*(1-.82f*lane(31.267f,31.388f,.143f))
                   *(1-.998f*lane(32.716f,32.865f,.017f))*(1-.985f*lane(33.897f,34.006f,.009f));
            column+=.081f*lane(20.677f,20.829f,.048f)+.28f*lane(23.978f,24.035f,.023f)
                   +.135f*lane(29.501f,29.555f,.019f)+.19f*lane(30.238f,30.426f,.13f)
                   +.259f*lane(34.717f,34.761f,.027f);
            const float movement=transport[i]*(1.16f+.28f*c-.17f*b);
            float tau=std::min(5.99f,column*std::max(.036f,1+movement));
            float ice=clamp(.127f+.328f*c+b*(.794f-.33f*edge(24.92f,28.99f))
                            +.692f*a+.233f*movement+.74f*flour[i]);
            float dust=halo*(.00068f+.0064f*clamp(.17f+tau))*(1+.29f*flour[i]);
            float intercept=1-std::exp(-tau);
            moments[i]={intercept,intercept*intercept,ice*intercept,dust};
            optical[i]=word(tau/6,1);
            mineral[i]=word(ice,dust*100);
        }
        // Merge intercepted area and its second moment, not optical depth.
        // For a two-component fit, A*q=<q> and A*q^2=<q^2>. Sparse opaque
        // gaps then transmit the correct sky at normal and grazing incidence.
        for(int size=n/2;size;size/=2){
            const int start=2*n-2*size;
            for(int i=0;i<size;++i){
                auto a=moments[2*i],b=moments[2*i+1];
                auto m=moments[i]=Moment{(a.intercept+b.intercept)*.5f,(a.square+b.square)*.5f,
                                         (a.ice+b.ice)*.5f,(a.dust+b.dust)*.5f};
                float q=m.square/std::max(1.e-10f,m.intercept);
                float area=m.intercept/std::max(1.e-10f,q);
                float tau=-std::log(1-q);
                optical[start+i]=word(tau/6,area);
                mineral[start+i]=word(m.ice/std::max(1.e-10f,m.intercept),m.dust*100);
            }
        }
    }
    static const Spectrum& get(){static const Spectrum disc;return disc;}
    // A solid body samples the same normal-intercept map as its neighbours.
    // Interpolate over its own projected support, independent of the camera.
    // Equivalent projected area of one complete layer of fractured
    // grains, measured by sampling the support ellipses and cleavage
    // planes over all 32,768 sizes. Quantile selection cross-fades over
    // a fixed interval, whose integral stays continuous at both ends.
    static constexpr float layer=.6906f,transition=.046875f;
    static F represented(F tau,F){
        F x=sat(tau*(1/layer)),y=lo(x,1-x)*(1+transition);
        F u=sat(y*(1/transition));
        F tail=transition*cube(u)*(1-.5f*u);
        F amount=sel(y>transition,y-.5f*transition,tail);
        // The ensemble tumbles about independent axes. Its projected
        // area is nearly isotropic at the sampled inclinations.
        return layer*sel(x>.5f,1-amount,amount);
    }
    float resolved(double radius,float* ice=nullptr)const{
        double x=(radius-left)*(1./step)-.5;
        int i=std::clamp(int(x),0,n-2);
        float a=float(optical[i]&65535),b=float(optical[i+1]&65535);
        float u=clamp(float(x-i));
        if(ice){
            float l=float(mineral[i]&65535),r=float(mineral[i+1]&65535);
            *ice=(l+(r-l)*u)*(1.f/65535.f);
        }
        return clamp((a+(b-a)*u)*(6.f/(layer*65535.f)));
    }
    float occupation(double radius,double scale,float* ice=nullptr)const{
        int size=n;
        while(size>2&&scale>span/size*1.5)size/=2;
        float x=float((radius-left)*(size/span)-.5);
        int i=std::clamp(int(x),0,size-2);
        auto at=[&](int k){
            uint32_t q=uint32_t(optical[2*n-2*size+k]);
            return (q>>16)*(1.f/65535.f)*(1-std::exp(-float(q&65535u)*(6.f/65535.f)));
        };
        float a=at(i),b=at(i+1),u=clamp(x-i);
        if(ice){
            int index=2*n-2*size+i;
            float l=float(mineral[index]&65535),r=float(mineral[index+1]&65535);
            *ice=(l+(r-l)*u)*(1.f/65535.f);
        }
        return a+(b-a)*u;
    }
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
inline Zone coreZone(F r,F width){return zone(r,width);}
