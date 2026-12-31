#pragma once
#include "core.h"
#include "simd.hpp"
#include <cstdlib>
#include <optional>
namespace peri::metropolis {
// Linear diffuse-white response on the two sides of a surface. The shared
// visibility test is on the physical segment from the receiver to a light.
// p is camera-relative in metres, vectors in world axes, view to observer.
struct LampFlux { V front=V(0),back=V(0); };
struct LampScope {
    using Sample=LampFlux(*)(const void*,V,V,V,F);
    // A non-negative body identifies a world-space provider. The
    // older two-argument scope retains the finite scene's clipping.
    struct Query { const void* owner; Sample sample; int body; };
    static inline thread_local Query current{nullptr,nullptr,-1};
    Query previous;
    explicit LampScope(const void* owner=nullptr,Sample sample=nullptr,int body=-1)
            :previous(current){ current={owner,sample,body}; }
    ~LampScope(){ current=previous; }
    LampScope(const LampScope&)=delete;
    LampScope& operator=(const LampScope&)=delete;
};
// Water shows every lamp in its waves. Whoever draws it sets this around its question for lamp light: back() says how much of the light from `way` (a lamp that looks `wide`
// radians across) the waves send to the eye. The answer adds up in sum, with the same shadows as the matte light.
struct LampMirror {
    static inline thread_local LampMirror* now=nullptr;
    const void* owner;F(*back)(const void*,V way,F wide);V sum=V(0);bool bare;LampMirror* before;      // bare: without shadows, for who knows them already; costs no ray
    LampMirror(const void* o,F(*b)(const void*,V,F),bool bare_=false):owner(o),back(b),bare(bare_),before(now){now=this;}~LampMirror(){now=before;}
    LampMirror(const LampMirror&)=delete;LampMirror& operator=(const LampMirror&)=delete;
};
// Who asks for lamp light: 0 walls and paving, 1 soil, 2 grass and leaves. PERI_CIV_LAMPFEW=2: one shadow ray per lamp for 1 and 2, always to the middle of the lamp; 3: none at all for 2.
struct PlantsAsk {static inline thread_local int now=0;int before;explicit PlantsAsk(int k):before(now){now=k;}~PlantsAsk(){now=before;}};
// Which rays of the group need an answer. Set by whoever asks, only around the question. An unwanted ray asks no lamp and sends no shadow ray;
// the caller must drop its value. PERI_CIV_LAMPMASK=1 switches it on; not set or 0: every ray is answered, as before.
struct LampWanted {
    static inline thread_local const LampWanted* now=nullptr;
    F live;int who;const LampWanted* before;bool always=false;      // always: counts without PERI_CIV_LAMPMASK too
    template<class M> explicit LampWanted(M use,int who_=0):live(mask(F(1),use)),who(who_),before(now){if(before&&before->always){live=live*before->live;always=true;}now=this;}
    static inline thread_local unsigned covered=0;struct Hidden {};      // PERI_CIV_LAMPHIDDEN: rays whose ground the town covers for certain; set by City::covers(), used once by planet()
    explicit LampWanted(Hidden):live(1),who(30),before(now),always(covered!=0){for(int i=0;i<int(sizeof(F)/4);++i)if(covered>>i&1)live.v[i]=0;covered=0;now=this;}
    ~LampWanted(){now=before;}
    LampWanted(const LampWanted&)=delete;LampWanted& operator=(const LampWanted&)=delete;
    static bool on(){static const bool q=[]{const char* t="1";return t&&std::atoi(t)!=0;}();return q;}
};
// PERI_CIV_SHIPLAMPS: owner is the provider that also knows the lamps of a ship; skip is set around the ship's own surfaces, which already carry that light.
struct ShipLight {static inline thread_local const void* owner=nullptr;static inline thread_local bool skip=false;bool before;ShipLight():before(skip){skip=true;}~ShipLight(){skip=before;}
    static bool here(){return owner&&LampScope::current.owner==owner;}};
// A thin layer that asks for lamp light: only its front counts; limit: light below this cannot change the dot. PERI_CIV_VEILLAMP
struct VeilAsk {static inline thread_local const VeilAsk* now=nullptr;F limit;const VeilAsk* before;explicit VeilAsk(F l):limit(l),before(now){if(level())now=this;}~VeilAsk(){now=before;}
    VeilAsk(const VeilAsk&)=delete;VeilAsk& operator=(const VeilAsk&)=delete;
    static int level(){static const int q=[]{const char* t=std::getenv("PERI_CIV_VEILLAMP");return t?std::atoi(t):0;}();return q;}
    static float faint(){static const float q=[]{const char* t=std::getenv("PERI_CIV_VEILFAINT");return t?float(std::atof(t)):1.f/512;}();return q;}
};
inline bool lampReady(){ return LampScope::current.sample!=nullptr; }
inline bool worldLamps(int body){
    return lampReady()&&LampScope::current.body==body;
}
inline bool pelagosLamps(){
    return lampReady()&&LampScope::current.body<=0;
}
inline LampFlux lampLight(V p,V n,V view=V(0),F rough=F(1)){
    auto q=LampScope::current;
    return q.sample?q.sample(q.owner,p,n,view,rough):LampFlux{};
}
// A solid surface: only the light on the side n points to. Lamps behind it are neither weighed nor asked for a shadow.
struct SolidAsk {static inline thread_local bool now=false;bool before;SolidAsk():before(now){now=true;}~SolidAsk(){now=before;}
    SolidAsk(const SolidAsk&)=delete;SolidAsk& operator=(const SolidAsk&)=delete;
};
inline V lampFront(V p,V n,V view=V(0),F rough=F(1)){const SolidAsk solid;return lampLight(p,n,view,rough).front;}
}
