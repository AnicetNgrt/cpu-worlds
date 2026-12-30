#pragma once
// Included in peri::sunshower. The S4 surface slot carries a deposition
// flux. Every other slot carries independently transported condensate,
// rain and aggregate snow mass per volume. Recover fallout using the
// settling law of the precipitation solver at the same pressure altitude.
struct Fallout {
    static constexpr int bins=9;
    static constexpr float z[bins]={320.f,1060.f,2055.f,3400.f,5190.f,7545.f,10640.f,14800.f,17200.f};
    static constexpr float radius=10007790.f;
    float rain=0,snow=0,ceiling=0,peak=0;
    float surfaceRain=0,surfaceSnow=0;
    float knot[bins],jump[bins]{};
    bool available=false;
    static float squaredHeight(float x){return x*(1.f+x*(.5f/radius));}
    void prepare(V n,double time,float altitude,float through,const nimbus::Chart* loft=nullptr){
        const float h=altitude*1.e6f-7790.f;
        float profile[bins]{};
        float previousRain=0,previousSnow=0;
        for(int i=0;i<bins;i++){
            float r=0,s=0;
            if(i<bins-1){
                auto flux=nimbus::deposit(n,time,i);
                r=flux.c.v[0];s=flux.d.v[0];
                if(i){
                    float adjust=std::min(1.37f,std::exp(z[i]/27440.f));
                    float water=r/(6.1f*3.6f);
                    float terminal=(4.07f+3.46f*water/(.178f+water))*adjust;
                    r*=terminal/6.1f;
                    s*=adjust;
                }
                r=std::min(161.f,r*through);
                s=std::min(61.f,s*through);
                if(i==0){
                    // Local fallout follows the suspended parcel. Actual
                    // ground accumulation stays at the receiver beneath it.
                    if(loft){
                        auto bed=nimbus::deposit(n,time);
                        surfaceRain=std::min(161.f,bed.c.v[0]*through);
                        surfaceSnow=std::min(61.f,bed.d.v[0]*through);
                    }else{surfaceRain=r;surfaceSnow=s;}
                }
                // Area moments of the liquid spectrum and a lower-density
                // population of snow aggregates with increasing size.
                profile[i]=.74f*(.00018233f*std::pow(r,.63f)+.000653f*std::pow(s,.84f));
                peak=std::max(peak,profile[i]);
            }
            // Use the same linear pressure interpolation as nimbus::Stack
            // over the measured levels. The final taper meets the cloud
            // integrator at 17.2 km with zero density and zero slope.
            float f=i==0?1.f:i==bins-1?smoothf(z[i-1],z[i],h):
                std::clamp((h-z[i-1])/(z[i]-z[i-1]),0.f,1.f);
            rain+=f*(r-previousRain);snow+=f*(s-previousSnow);
            previousRain=r;previousSnow=s;
            knot[i]=squaredHeight(z[i])-squaredHeight(h);
            if(i){
                float gradient=(profile[i]-profile[i-1])/(knot[i]-knot[i-1]);
                jump[i]-=gradient;
                jump[i-1]+=gradient;
            }
        }
        rain=std::max(0.f,rain);
        snow=std::max(0.f,snow);
        ceiling=(7790.f+z[bins-1])*1.e-6f;
        available=true;
    }
    // Linear interpolation against squared radius is quadratic in metric
    // distance along a ray. Express the profile as a sum of clipped ramps,
    // then integrate each ramp only inside its spherical pressure shell.
    // The aligned first moment is measured from the front clip plane.
    inline F column(F cosine,F cameraAltitude,F start,F finish,F& centroid)const{
        F slope=cosine*(1.f+(cameraAltitude-.00779f)*(1.e6f/radius));
        F square=sq(slope),u=absF(slope);
        F optical=0,moment=0;
        F span=finish-start;
        for(int j=0;j<bins;++j){
            if(jump[j]==0.f)continue;
            F d=sqrtF(hi(0.f,square+(2.f/radius)*knot[j]));
            F small=(2.f*knot[j])/hi(1.e-13f,u+d);
            F far=(u+d)*radius;
            F loEdge=sel(slope<0,-small,-far);
            F hiEdge=sel(slope<0,far,small);
            F a=hi(start,loEdge),b=hi(a,lo(finish,hiEdge));
            F length=b-a;
            F mid=.5f*(a+b);
            F y=knot[j]-mid*(slope+mid*(.5f/radius))-sq(length)*(1.f/(24.f*radius));
            F weight=length*jump[j];
            optical=optical+weight*y;
            moment=moment+weight*((mid-start)*y-(slope+mid*(1.f/radius))*sq(length)*(1.f/12.f));
        }
        F depth=lo(peak*span,hi(0.f,optical));
        F mean=lo(span,hi(0.f,moment/hi(1.e-9f,depth)));
        centroid=mix(.5f*span,mean,smooth(.00015f,.003f,depth));
        return depth;
    }
};
