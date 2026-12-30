// land.node: the added heights of the new landforms, compiled from the picture's own headers. No copy of any rule in here.
//   rise(p)  p: Float64Array(8). In: p[0] body, p[1..3] the point in metres from the planet's centre (unit direction times radius).
//            Out: p[4] metres of solved land (PERI_RANGES, PERI_VALLEYS) and, on Cinder, of craters (PERI_CRATERS=1), p[5] how far inside a solved square, 0 to 1
//   sand(p)  In: p[0..3], p[6] ground, p[8] lake stage, p[9] bank margin in metres, p[10] water cover. Out: p[7] metres of sand (PERI_RAIN)
//   dryness(p)  In: p[0..3]. Out: p[4] how bare the yearly climate leaves the ground of Pelagos, 0 to 1 (PERI_RAIN). Not where the land sheet has plants of its own
#include <node_api.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include "core.h"
#include "terrain.hpp"
namespace peri{using namespace std;}
#include "simd.hpp"
#include "ranges.hpp"
#include "valleys.hpp"
#ifdef WITH_CRATERS
#include "erosion.hpp"
#include "craters.hpp"
#endif
#ifdef WITH_DUNES
#include "dunes.hpp"
#endif
static double* asked(napi_env e,napi_callback_info i,size_t minimum=8){size_t n=1;napi_value a[1];napi_get_cb_info(e,i,&n,a,nullptr,nullptr);napi_typedarray_type t;size_t k=0;void* d=nullptr;if(n<1||napi_get_typedarray_info(e,a[0],&t,&k,&d,nullptr,nullptr)!=napi_ok||t!=napi_float64_array||k<minimum){napi_throw_type_error(e,nullptr,minimum==8?"Float64Array(8)":"Float64Array(11)");return nullptr;}return static_cast<double*>(d);}
static napi_value rise(napi_env e,napi_callback_info i){double* p=asked(e,i);if(!p)return nullptr;const int b=int(p[0]);p[4]=peri::ranges::height(b,p[1],p[2],p[3])+(b==0?peri::valleys::height(p[1],p[2],p[3]):0.);
#ifdef WITH_CRATERS
    // as in put-craters.py: the first lane, straight above the point
    if(b==2&&peri::craters::on()){const double r=1/std::sqrt(p[1]*p[1]+p[2]*p[2]+p[3]*p[3]);const auto hit=peri::craters::field(p+1,peri::V(0.f),peri::V(peri::F(float(p[1]*r)),peri::F(float(p[2]*r)),peri::F(float(p[3]*r))),peri::F(0.f));alignas(64) float own[sizeof(peri::F)/4];__builtin_memcpy(own,&hit.height.v,sizeof(peri::F));p[4]+=own[0];}
#endif
    p[5]=peri::ranges::inside(b,p[1],p[2],p[3]);return nullptr;}
// The new land of Cinder. In: p[0..3], p[4] metres of the older land. Out: p[4] metres of the ground, equal to p[4] around the places.
static napi_value cinder(napi_env e,napi_callback_info i){double* p=asked(e,i);if(!p)return nullptr;static thread_local auto land=std::make_unique<peri::geo::cinder::Land>();p[4]=land->init(p[1],p[2],p[3],p[4]);return nullptr;}
// Cinder's stones. In: p[1..3], p[6] the smallest crater in metres. Out: p[4] how much of the ground young craters threw out, 0 to 1.
static napi_value thrown(napi_env e,napi_callback_info i){double* p=asked(e,i);if(!p)return nullptr;p[4]=peri::geo::cinder::Land::thrown(p[1],p[2],p[3],p[6]);return nullptr;}
static napi_value sand(napi_env e,napi_callback_info i){double* p=asked(e,i,11);if(!p)return nullptr;
#ifdef WITH_DUNES
    p[7]=peri::dunes::height(int(p[0]),p[1],p[2],p[3],p[6],p[8],p[9],p[10]);
#else
    p[7]=0;
#endif
    return nullptr;}
static napi_value dryness(napi_env e,napi_callback_info i){double* p=asked(e,i);if(!p)return nullptr;const double k=1/std::hypot(p[1],p[2],p[3]);
#ifdef WITH_DUNES
    const double d[3]={p[1]*k,p[2]*k,p[3]*k};p[4]=peri::dunes::barren(d[0],d[1],d[2])*(1.-peri::landplants::inside(d));
#else
    p[4]=0;
#endif
    return nullptr;}   // yearly-rain.hpp
static napi_value brook(napi_env e,napi_callback_info i){double* p=asked(e,i);if(!p)return nullptr;const double x=p[1],y=p[2],z=p[3];p[4]=peri::ranges::soaked(x,y,z);p[5]=peri::ranges::gathered(x,y,z);return nullptr;}      // metres, as in watershed.hpp
// Read the actual scalar contact in metres, including brooks and the dry
// sides of a cut. The frame stores distance in game units. Bootstrapping
// the river table never calls the complete surface via this entry.
static napi_value footing(napi_env e,napi_callback_info i){
    double* p=asked(e,i,12); if(!p)return nullptr;
    using namespace peri;
    if(p[0]!=0||!plates::pelagos().bed){p[4]=NAN;return nullptr;}
    const double r=std::hypot(p[1],p[2],p[3]);
    if(!(r>0&&std::isfinite(r))){p[4]=NAN;return nullptr;}
    static thread_local auto h=std::make_unique<geo::Frame>();
    const double ratio=(10.+.0178+std::max(0.,p[6]))/r;
    h->init(0,p[1]*ratio,p[2]*ratio,p[3]*ratio);
    p[4]=h->scalarHeight*1.e6;
    p[5]=p[4]-h->desertRise+h->bedOffset;
    p[6]=h->steps.own;
    p[7]=h->desertRise;
    p[8]=h->riverCover;p[9]=h->riverDepth;p[10]=h->riverWet;p[11]=h->lakeStage;      // of the still water here, metres over the sea; 0: none
    return nullptr;
}
// One seed of a tree, with the picture's own functions in the order of stands.hpp.
//   roots(p)  In: p[0] how open the wood is here, p[1..3] the point. Out: p[0] height, m, p[1] wet, p[2] footing, p[3] the chance of a tree, 0: none, and nothing else is told,
//             p[4] what the height leaves of it, p[6..7] share and age of gaps, p[8..17] the stand, succession::Site
static napi_value roots(napi_env e,napi_callback_info i){
    double* p=asked(e,i,18); if(!p)return nullptr;
    using namespace peri;using namespace peri::geo;
    const double k=1/std::hypot(p[1],p[2],p[3]),d[3]={p[1]*k,p[2]*k,p[3]*k},opening=p[0];constexpr double R=planets[0][0]*1.e6;
    auto stand=succession::settle(d[0]*R,d[1]*R,d[2]*R,opening);
    double chance=cover::rooted(d,opening,stand.amount);
    p[3]=chance;p[6]=p[7]=0;
    if(!(chance>0.))return nullptr;
    static thread_local auto site=std::make_unique<Frame>();
    site->init<true>(0,d[0],d[1],d[2]);
    p[0]=site->scalarHeight*1.e6;p[1]=site->riverWet;
    const float footing=alluvial::rooting(*site)*newland::stand(*site,d);
    p[2]=footing;
    alluvial::Site<double> ward{};
    if(cover::active.roots&&alluvial::active()){
        auto supply=alluvial::at(*site);
        alluvial::substrate(supply,double(footing),p[0]);
        if(supply.change()>0.){
            auto guilds=ecology::region(d[0]*R,d[1]*R,d[2]*R);ward=alluvial::establish(guilds,supply);
            p[3]=cover::alluvialChance(d,opening,ward.available,ward.loss);
            if(ward.change()>0.)stand=succession::settle(d[0]*R,d[1]*R,d[2]*R,opening,&ward);
        }
    }
    const float known=landplants::inside(d);
    const float t=std::clamp(float((10390.-p[0])/923.),0.f,1.f);p[4]=known+(1.f-known)*(t*t*(3.f-2.f*t));      // the sheet knows its own tree line
    if(cover::active.roots&&regrowth::active()){const auto gaps=regrowth::sample(*site,float(stand.dry),float(ward.available));p[6]=gaps.share;p[7]=gaps.gap;}
    const double all[]={stand.amount,stand.wild,stand.mature,stand.pine,stand.broad,stand.pioneer,stand.soil,stand.litter,stand.dry,stand.grant};
    std::copy(all,all+10,p+8);
    return nullptr;
}
static napi_value state(napi_env e,napi_callback_info){napi_value o,v;napi_create_object(e,&o);napi_create_uint32(e,uint32_t(peri::ranges::active.list.size()),&v);napi_set_named_property(e,o,"squares",v);
    napi_create_uint32(e,peri::valleys::on(),&v);napi_set_named_property(e,o,"valleys",v);
#ifdef WITH_DUNES
    const uint32_t count=peri::dunes::active.occupied;
    napi_create_uint32(e,count,&v);
#else
    napi_create_uint32(e,0,&v);
#endif
    napi_set_named_property(e,o,"deserts",v);
#ifdef WITH_CRATERS
    napi_create_uint32(e,peri::craters::on(),&v);
#else
    napi_create_uint32(e,0,&v);
#endif
    napi_set_named_property(e,o,"craters",v);return o;}
NAPI_MODULE_INIT(){napi_value f;napi_create_function(env,"cinder",6,cinder,nullptr,&f);napi_set_named_property(env,exports,"cinder",f);napi_create_function(env,"thrown",6,thrown,nullptr,&f);napi_set_named_property(env,exports,"thrown",f);napi_create_function(env,"footing",7,footing,nullptr,&f);napi_set_named_property(env,exports,"footing",f);napi_create_function(env,"brook",5,brook,nullptr,&f);napi_set_named_property(env,exports,"brook",f);napi_create_function(env,"rise",4,rise,nullptr,&f);napi_set_named_property(env,exports,"rise",f);napi_create_function(env,"sand",4,sand,nullptr,&f);napi_set_named_property(env,exports,"sand",f);napi_create_function(env,"dryness",7,dryness,nullptr,&f);napi_set_named_property(env,exports,"dryness",f);napi_create_function(env,"roots",5,roots,nullptr,&f);napi_set_named_property(env,exports,"roots",f);napi_create_function(env,"state",5,state,nullptr,&f);napi_set_named_property(env,exports,"state",f);return exports;}
