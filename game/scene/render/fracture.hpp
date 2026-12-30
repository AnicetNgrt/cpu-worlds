#pragma once
// The fractured basement is a superposition of non-commensurate
// displacement modes. Their phases are reduced in the double precision
// body chart. Camera-relative metres retain all fine variation in SIMD.
// The periodic polynomial and its first derivative agree at +/- 0.5.
namespace basement {
struct Band {double u,v,w;};
inline constexpr Band fracture[]={
    {.293127161,-.286393831,.083252711},
    {-.157382911,.268299357,.382933757},
    {-.342923833,-.176534893,-.306471881},
    {.261396733,.397113113,-.167281987},
    {-.214673587,.424318291,.158335637},
    {.467148643,-.182173781,-.341275583},
    {.027924371,-.081131671,.573312163},
    {-.249171643,-.394412713,.237171969},
};
template<class T> struct Shape {T value,x,y,z;};
inline F fraction(F x){return x-floorF(x+.5f);}
inline double fraction(double x){return x-std::floor(x+.5);}
template<bool grad,class T> inline Shape<T> terrain(float* anchor,const float* local,T x,T y,T z){
    Shape<T> result{0,0,0,0};
    Shape<T> distortion{0,0,0,0};
    #pragma GCC unroll 8
    for(int i=0;i<8;i++){
        if(i==4)distortion=result;
        const auto& d=fracture[i];
        T t=x*d.u+y*d.v+z*d.w;
        if(local)t=t+local[i];
        if constexpr(std::is_same_v<T,double>){if(anchor)anchor[i]=float(fraction(t));}
        T p=fraction(i>=4?t+.071*distortion.value:t);
        T a=impactAbs(p);
        T f=p*(8-16*a);
        T b=impactAbs(f);
        result.value=result.value+f*(.775+.225*b);
        if constexpr(grad){
            T g=(8-32*a)*(.775+.45*b);
            result.x=result.x+g*(d.u+.071*distortion.x);
            result.y=result.y+g*(d.v+.071*distortion.y);
            result.z=result.z+g*(d.w+.071*distortion.z);
        }
    }
    T gain=0.164;
    return {gain*result.value,gain*result.x,gain*result.y,gain*result.z};
}
}
