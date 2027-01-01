// Check actual Pelagos sight lines near the sea tangent, through the
// ice cap and through broken low cloud. There are no reference images.
// Run with the same PERI_NEAR_SKY as the worker.
#include <cmath>
#include <cstring>
#include <algorithm>
#include <cstdio>
#include "core.h"
#include "simd.hpp"
#include "daylight.hpp"
#include <atomic>
#include <memory>
#include <mutex>
#include <sched.h>
#include <stdexcept>
#include <string>
#include <vector>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
namespace peri {
#include "airbank.hpp"
#include "near-sky.hpp"
namespace pelagic {
#include "radial.hpp"
}
// Keep the meteorological input fixed while the sample path moves.
namespace nearsky { inline void condensed(I,double,F& low,F& high){low=high=F(1.f);} }
#include "near-sky-read.hpp"
}

using namespace peri;
using namespace peri::nearsky;
namespace {
struct View { double p[3],time;float lens;Vec forward,right,up; };
constexpr View views[]={
    {{-2.1978928671510816,-5.3063942451329789,8.202647849801064},945331,0.550000012f,{0.785375357f,-0.174991325f,0.593770683f},{-0.187517881f,0.84688586f,0.497615665f},{-0.589934409f,-0.502157688f,0.632309258f}}, // ice-under
    {{-2.1880002900292248,-5.3120511141805435,8.206187772661039},945335.5,0.525916159f,{0.757522523f,-0.616046369f,-0.215977937f},{0.619271576f,0.573458731f,0.536328018f},{-0.206548497f,-0.540029585f,0.815907955f}}, // ice-entry-4
    {{-2.1865186267848986,-5.3128711299572293,8.2054963995937467},945336.5,0.520709038f,{0.744723141f,-0.638088405f,-0.195526555f},{0.626484632f,0.567443013f,0.534345746f},{-0.230009645f,-0.520434022f,0.822340548f}}, // ice-entry-5
    {{-2.1835554734146756,-5.3145103725524212,8.2041129707214431},945338.5,0.510449052f,{0.716782272f,-0.680081785f,-0.153986797f},{0.640739143f,0.555260718f,0.530225337f},{-0.275093764f,-0.47872147f,0.833756089f}}, // ice-entry-7
    {{-2.1839617829647309,-5.3019818770196165,8.2066577317690719},945331,0.550000012f,{0.896459579f,-0.36518383f,-0.250999928f},{0.441934198f,0.695288599f,0.566805005f},{-0.0324706621f,-0.619043231f,0.784685373f}}, // fair-edge
    {{-2.1970499983499647,-5.3052213424860204,8.2011542751969522},945331.5,0.539319396f,{0.912979126f,0.405018836f,0.0492831878f},{-0.386001438f,0.8182832f,0.42592895f},{0.132181644f,-0.407887638f,0.903413355f}}, // fair-dive-0
    {{-2.1907824754136596,-5.3021540512716232,8.2008843497274313},945338.5,0.409838408f,{0.845920026f,0.210842401f,0.489862055f},{-0.434662431f,0.80478853f,0.404207855f},{-0.309011191f,-0.554852128f,0.77243197f}}, // fair-dive-7
    {{-4.8229534406676517,-8.6829315533937788,-1.3439427038213154},945241,0.550000012f,{-0.146214485f,0.680804193f,0.717723429f},{-0.673186898f,0.463148445f,-0.576465905f},{-0.724872887f,-0.567449689f,0.390589476f}}, // sink13
    {{-4.820162544411783,-8.6779070053734735,-1.3431650051131814},945241,0.550000012f,{-0.208834931f,0.62875706f,0.749034405f},{-0.673186898f,0.463148445f,-0.576465905f},{-0.70937109f,-0.624626398f,0.326549441f}}, // sink14
    {{-4.8185746206799962,-8.6750482108101981,-1.3427225213654503},945241,0.550000012f,{-0.25780946f,0.583653688f,0.769988716f},{-0.673186898f,0.463148445f,-0.576465905f},{-0.693075538f,-0.66696471f,0.273503989f}}, // sink15
    {{-4.817467885957841,-8.6730557176297332,-1.3424141236018801},945241,0.550000012f,{-0.305527955f,0.535706818f,0.787191749f},{-0.673186898f,0.463148445f,-0.576465905f},{-0.673403323f,-0.706053615f,0.219126031f}}, // sink16
    {{-4.816794221344356,-8.6718428956937963,-1.3422264032240545},945241,0.550000012f,{-0.351757944f,0.485150069f,0.80055964f},{-0.673186898f,0.463148445f,-0.576465905f},{-0.650450408f,-0.741702735f,0.163680539f}}, // sink17
    {{-4.8157885363142245,-8.6700323258037226,-1.3419461635171581},945241,0.550000012f,{-0.544359624f,0.217243612f,0.810233176f},{-0.673186898f,0.463148445f,-0.576465905f},{-0.500491798f,-0.859243095f,-0.105873749f}}, // sink20
    {{10.469292662789519,0.59166324622425259,-0.51740764345318402},451457.2916668469,0.550000012f,{-0.997193694f,-0.0563555621f,0.0492827594f},{0.0501865894f,-0.0147359082f,0.99863112f},{-0.055552192f,0.998301983f,0.0175228491f}}, // footprint-500-0
    {{10.704115771855847,0.60493407620997541,-0.52901294243600816},451457.2916668469,0.550000012f,{-0.997193694f,-0.0563555621f,0.0492827594f},{0.0501865894f,-0.0147359082f,0.99863112f},{-0.055552192f,0.998301983f,0.0175228491f}}, // footprint-750-1
    {{10.845009038979427,0.61289654038807273,-0.53597609225604648},451457.2916668469,0.550000012f,{-0.997193694f,-0.0563555621f,0.0492827594f},{0.0501865894f,-0.0147359082f,0.99863112f},{-0.055552192f,0.998301983f,0.0175228491f}}, // footprint-900-1
    {{10.938937883728482,0.61820484984013757,-0.54061819213607198},451457.2916668469,0.550000012f,{-0.997193694f,-0.0563555621f,0.0492827594f},{0.0501865894f,-0.0147359082f,0.99863112f},{-0.055552192f,0.998301983f,0.0175228491f}}, // footprint-1000-1
    {{8.6655216592963544,-4.209940545088882,2.7960907545147284},451457.2916668469,0.550000012f,{0.356277376f,0.933668852f,-0.0364546813f},{-0.211623833f,0.118631326f,0.970124722f},{0.910099864f,-0.337918818f,0.239852235f}}, // grazing-0
    {{8.6770977450198945,-4.2155645149497927,2.7998259925693625},451457.2916668469,0.550000012f,{0.356277376f,0.933668852f,-0.0364546813f},{-0.211623833f,0.118631326f,0.970124722f},{0.910099864f,-0.337918818f,0.239852235f}}, // grazing-3
    {{11.834525668854321,-5.7507774720769245,3.8156058094714354},993301,0.000549450575f,{-0.908764958f,0.410595983f,-0.0745468885f},{-0.399517298f,-0.90763098f,-0.128809512f},{-0.120549738f,-0.0872747973f,0.988863409f}}, // front-x2
    {{-15.395022928794148,15.398949500584559,10.580706116195458},884371,0.000549450575f,{0.635916054f,-0.636078238f,-0.437052965f},{-0.56640625f,0.0f,-0.824126184f},{0.524208724f,0.771624565f,-0.360278666f}}, // ocean-x2
    {{10.902109229346969,0.61612350949487393,-0.53879806656609752},451457.2916668469,0.550000012f,{-0.997193694f,-0.0563555621f,0.0492827594f},{0.0501865894f,-0.0147359082f,0.99863112f},{-0.055552192f,0.998301983f,0.0175228491f}}, // coverage-7-0-925km
    {{-7.9881490897254261,0.29655872788281423,6.0254456186892815},945301.125,0.550000012f,{0.396330506f,-0.28308323f,0.873376191f},{0.202768341f,0.954777062f,0.217452809f},{-0.895436823f,0.090909861f,0.435807586f}}, // gorge
    {{-2.2014486213259419,-5.3149789372135565,8.2159181050408705},945331,0.550000012f,{0.902899504f,0.429578513f,-0.0153218266f},{-0.382479817f,0.81915158f,0.427434117f},{0.196167409f,-0.380069762f,0.903916657f}}, // monsoon
};
enum Motion { still,zoom,elevation,wind,time_ };
struct Path { int at;Motion change;int x,y,j; };
constexpr Path paths[]={
    {0,zoom,296,1020,10},{0,zoom,552,1020,7},{0,zoom,616,1020,5},
    {0,elevation,616,1020,5},{1,zoom,1800,644,1},{1,zoom,104,700,12},
    {1,wind,1800,644,1},{2,zoom,1864,636,10},{2,zoom,232,644,0},
    {2,zoom,1832,924,14},{2,elevation,1416,612,10},{2,elevation,1352,628,13},
    {2,wind,232,644,0},{2,time_,1352,628,13},{3,zoom,1896,692,15},
    {4,wind,1256,364,8},{5,zoom,1896,164,8},{6,zoom,872,692,8},
    {6,zoom,872,692,10},{6,zoom,872,692,11},{6,zoom,872,692,12},
    {6,zoom,872,692,14},{6,zoom,872,692,15},{6,zoom,1032,692,0},
    {6,zoom,1032,692,6},{7,elevation,168,364,13},{7,wind,488,84,12},
    {8,elevation,392,204,11},{9,zoom,648,60,2},{9,zoom,776,76,14},
    {9,zoom,40,180,10},{9,elevation,744,76,9},{9,elevation,776,76,14},
    {9,elevation,40,180,10},{9,wind,776,76,14},{10,zoom,1320,116,2},
    {10,zoom,712,124,8},{10,elevation,1320,116,2},{11,elevation,1160,172,2},
    {12,zoom,1896,516,10},{12,zoom,1896,516,11},{12,elevation,8,516,4},
    {12,elevation,8,516,5},{13,zoom,968,540,5},{14,zoom,968,540,5},
    {15,zoom,968,540,5},{16,zoom,968,540,5},{17,zoom,968,540,5},
    {18,zoom,968,540,5},{19,zoom,968,540,5},{20,zoom,968,540,5},
    {21,zoom,968,540,5},{22,zoom,968,540,5},{23,zoom,968,540,5},
};
}
namespace {
constexpr int N=6;
struct Reading { F a[N*fields]; };
static Reading trace(const Path& p,Motion motion,bool single,int select=-1,float aperture=0){
    const View& c=views[p.at];
    const double r=std::sqrt(c.p[0]*c.p[0]+c.p[1]*c.p[1]+c.p[2]*c.p[2]);
    const double change=motion==elevation?.25e-6:0.,scale=1.+change/r;
    const V eye(float(c.p[0]*scale),float(c.p[1]*scale),float(c.p[2]*scale));
    const F h(float(r-10.+change));
    const double seconds=c.time+(motion==wind?1./24:motion==time_?.0001:0.);
    const float lens=motion==zoom?float(c.lens*1.00001):c.lens;
    F across;
    for(int k=0;k<16;k++)across.v[k]=float(2*(p.x+(single?select:k))+1-1920);
    const V way=norm(V(c.forward)+V(c.right)*(across*(lens/1080))+V(c.up)*F(float(1079-2*p.y)*lens/1080));
    F width=dot(way,V(c.forward))*(2*lens/1080);
    if(aperture>0)for(int k=0;k<16;k++)
        width.v[k]=aperture*std::exp2(float((single?select:k)-8));
    const F at[N]={.00060f,.003f,.025f,.123f,.5f,1.e3f};
    Reading r0;
    look(eye,h,way,norm(V(sunDir)),width,seconds,at,r0.a,N-1);
    return r0;
}
}
int main(){
    if(!nearsky::there()){std::fprintf(stderr,"Set PERI_NEAR_SKY to the worker volume.\n");return 2;}
    int flips=0,invalid=0,bad=0,channels=0,rays=0;
    float worst=0,focus=0,error=0;
    for(const Path& p:paths){
        const auto start=trace(p,still,false),end=trace(p,p.change,false);
        for(int j=0;j<16;j++){
            const float a=start.a[(N-1)*fields+4].v[j],b=end.a[(N-1)*fields+4].v[j];
            ++rays;
            const float change=std::abs(a-b);
            worst=std::max(worst,change);
            if(j==p.j)focus=std::max(focus,change);
            flips+=std::min(a,b)<.1f&&std::max(a,b)>.9f;
            for(const auto* path:{&start,&end})for(int i=0;i<N;i++){
                for(int l=0;l<fields;l++)invalid+=!std::isfinite(path->a[i*fields+l].v[j]);
                const float t=path->a[i*fields+4].v[j];
                invalid+=!(t>=0.f&&t<=1.f&&(i==0||t<=path->a[(i-1)*fields+4].v[j]+1.e-6f));
            }
        }
        // Include packets split between ordinary and projected column reads.
        for(float width:{0.f,1.e-4f}){
            const auto group=width>0?trace(p,still,false,0,width):start;
            for(int j:{0,7,p.j,15}){
                const auto alone=trace(p,still,true,j,width);
                for(int k=0;k<N*fields;k++){
                    const float delta=std::abs(group.a[k].v[j]-alone.a[k].v[0]);
                    error=std::max(error,delta);bad+=!(delta==0.f);channels++;
                }
            }
        }
    }
    std::printf("Motion %d rays, %d invalid, %d clear/opaque switches, maximum |dT| %.8g, selected %.8g\n",rays,invalid,flips,worst,focus);
    std::printf("Lane independence %d channels, %d different, worst %.8g\n",channels,bad,error);
    // Reject a smaller but visible discontinuity as well as a full flip.
    return int(bool(flips||invalid||bad||worst>.10f||focus>.02f));
}
