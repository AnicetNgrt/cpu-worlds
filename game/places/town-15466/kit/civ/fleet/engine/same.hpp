#pragma once
// Sine, cosine and their like, the same to the last bit on every processor and from every compiler: the system's own differ (with or without FMA), and two
// workers would draw two people. Text of civ/structure/sure.hpp (a2c83e464e2b0024c) in a name space of our own, because a city may bring another copy of it; and the same
// for float. In these headers write same::sin, never std::sin. sqrt, floor, round, fmod and abs are exact and stay. Needs -ffp-contract=off like the city.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
namespace civ::life::same {
    inline std::uint64_t bits(double x){std::uint64_t i;std::memcpy(&i,&x,8);return i;}
    inline double from(std::uint64_t i){double x;std::memcpy(&x,&i,8);return x;}
    inline double sinK(double x,double y){
        const double z=x*x,v=z*x,r=8.33333333332248946124e-03+z*(-1.98412698298579493134e-04+z*(2.75573137070700676789e-06+z*(-2.50507602534068634195e-08+z*1.58969099521155010221e-10)));
        return x-((z*(.5*y-v*r)-y)-v*-1.66666666666666324348e-01);}
    inline double cosK(double x,double y){
        const double z=x*x,r=z*(4.16666666666666019037e-02+z*(-1.38888888888741095749e-03+z*(2.48015872894767294178e-05+z*(-2.75573143513906633035e-07+z*(2.08757232129817482790e-09+z*-1.13596475577881948265e-11)))));
        const double h=.5*z,w=1-h;return w+(((1-w)-h)+(z*r-x*y));}
    // x less the nearest multiple of a quarter turn, as a sum y0+y1; returns which quarter. Good to |x| of about a million.
    inline int quarter(double x,double& y0,double& y1){
        const double k=std::floor(x*6.36619772367581382433e-01+.5),r=x-k*1.57079632673412561417e+00,w=k*6.07710050630396597660e-11,t=r-w,e=k*2.02226624879595063154e-21-((r-t)-w);
        y0=t-e;y1=(t-y0)-e;return int(k-4*std::floor(k/4));}
    inline double wrong(){return std::numeric_limits<double>::quiet_NaN();}
    inline double sin(double x){if(!(std::abs(x)<1e9)){if(!(std::abs(x)<1e300))return wrong();x=std::fmod(x,6.28318530717958647693);}double a,b;const int q=quarter(x,a,b);const double v=q&1?cosK(a,b):sinK(a,b);return q&2?-v:v;}
    inline double cos(double x){if(!(std::abs(x)<1e9)){if(!(std::abs(x)<1e300))return wrong();x=std::fmod(x,6.28318530717958647693);}double a,b;const int q=quarter(x,a,b);const double v=q&1?sinK(a,b):cosK(a,b);return q==1||q==2?-v:v;}
    inline double tan(double x){return sin(x)/cos(x);}
    inline double atan(double x){
        static constexpr double hi[4]={4.63647609000806093515e-01,7.85398163397448278999e-01,9.82793723247329054082e-01,1.57079632679489655800e+00},lo[4]={2.26987774529616870924e-17,3.06161699786838301793e-17,1.39033110312309984516e-17,6.12323399573676603587e-17};
        if(x!=x)return x;const bool minus=x<0;double a=std::abs(x);int k=-1;if(a>1e19)return minus?-hi[3]:hi[3];
        if(a>=.4375){if(a<.6875)k=0,a=(2*a-1)/(2+a);else if(a<1.1875)k=1,a=(a-1)/(a+1);else if(a<2.4375)k=2,a=(a-1.5)/(1+1.5*a);else k=3,a=-1/a;}
        const double z=a*a,w=z*z,s1=z*(3.33333333333329318027e-01+w*(1.42857142725034663711e-01+w*(9.09088713343650656196e-02+w*(6.66107313738753120669e-02+w*(4.97687799461593236017e-02+w*1.62858201153657823623e-02)))));
        const double s2=w*(-1.99999999998764832476e-01+w*(-1.11111104054623557880e-01+w*(-7.69187620504482999495e-02+w*(-5.83357013379057348645e-02+w*-3.65315727442169155270e-02))));
        const double r=k<0?a-a*(s1+s2):hi[k]-((a*(s1+s2)-lo[k])-a);return minus?-r:r;}
    inline double atan2(double y,double x){
        constexpr double pi=3.14159265358979311600e+00,rest=1.22464679914735317720e-16;if(x!=x||y!=y)return wrong();const bool down=std::signbit(y),back=std::signbit(x);
        if(y==0)return back?(down?-pi:pi):y;if(x==0)return down?-pi/2:pi/2;
        const double a=atan(std::abs(y/x)),r=back?pi-(a-rest):a;return down?-r:r;}
    inline double asin(double x){return atan2(x,std::sqrt((1-x)*(1+x)));}
    inline double acos(double x){return atan2(std::sqrt((1-x)*(1+x)),x);}
    inline double exp(double x){
        if(x!=x)return x;if(x>709)return std::numeric_limits<double>::infinity();if(x<-708)return 0;
        const double k=std::floor(x*1.44269504088896338700e+00+.5),hi=x-k*6.93147180369123816490e-01,lo=k*1.90821492927058770002e-10,r=hi-lo,t=r*r;
        const double c=r-t*(1.66666666666666019037e-01+t*(-2.77777777770155933842e-03+t*(6.61375632143793436117e-05+t*(-1.65339022054652515390e-06+t*4.13813679705723846039e-08))));
        const double y=1-((lo-(r*c)/(2-c))-hi);return y*from(std::uint64_t(std::int64_t(k)+1023)<<52);}
    inline double log(double x){
        if(x!=x||x<0)return wrong();if(x==0)return -std::numeric_limits<double>::infinity();if(x>1.7976931348623157e308)return x;
        double k=0;if(x<2.3e-308)x*=18014398509481984.,k=-54;std::uint64_t i=bits(x);k+=double(int(i>>52)-1023);double m=from((i&0xfffffffffffffull)|0x3ff0000000000000ull);if(m>1.41421356237309504880)m*=.5,k+=1;
        const double f=m-1,s=f/(2+f),z=s*s,h=.5*f*f,r=z*(6.666666666666735130e-01+z*(3.999999999940941908e-01+z*(2.857142874366239149e-01+z*(2.222219843214978396e-01+z*(1.818357216161805012e-01+z*(1.531383769920937332e-01+z*1.479819860511658591e-01))))));
        return k*6.93147180369123816490e-01-((h-(s*(h+r)+k*1.90821492927058770002e-10))-f);}
    inline double pow(double x,double y){if(y==2)return x*x;if(y==0)return 1;if(x==0)return y>0?0:std::numeric_limits<double>::infinity();return exp(y*log(x));}   // no whole powers of negative numbers but the square
    inline double cbrt(double x){
        if(x==0||x!=x||std::abs(x)>1.7976931348623157e308)return x;double a=std::abs(x),back=1;if(a<2.3e-308)a*=18014398509481984.,back=1/262144.;
        double t=from(std::uint64_t((bits(a)>>32)/3+715094163)<<32),r=(t*t)*(t/a);t=t*((1.87595182427177009643+r*(-1.88497979543377169875+r*1.621429720105354466140))+((r*r)*r)*(-.758397934778766047437+r*.145996192886612446982));
        t=from((bits(t)+0x80000000ull)&0xffffffffc0000000ull);const double s=t*t;r=a/s;t=(t+t*((r-t)/(t+t+r)))*back;return x<0?-t:t;}
    inline double hypot(double x,double y){return std::sqrt(x*x+y*y);}
    inline double hypot(double x,double y,double z){return std::sqrt(x*x+y*y+z*z);}
    inline float sin(float x){return float(sin(double(x)));}
    inline float cos(float x){return float(cos(double(x)));}
    inline float tan(float x){return float(tan(double(x)));}
    inline float atan(float x){return float(atan(double(x)));}
    inline float asin(float x){return float(asin(double(x)));}
    inline float acos(float x){return float(acos(double(x)));}
    inline float exp(float x){return float(exp(double(x)));}
    inline float log(float x){return float(log(double(x)));}
    inline float atan2(float y,float x){return float(atan2(double(y),double(x)));}
    inline float pow(float x,float y){return y==2?x*x:float(pow(double(x),double(y)));}
}
