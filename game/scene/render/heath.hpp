// Within peri::geo after ecology.hpp. An open community replaces
// part of its grass pigment with red tissue and blue-reflecting wax.
// Its equilibrium is fixed in the world, even under cloud or at night.
// Blade colour and its unresolvable district have the same response.
namespace heath {
template<class T> struct Dye {
    T red,wax;
    template<class P> P apply(const P& p)const{
        // Non-negative, black-preserving transfer. Each gain uses
        // only remaining reflectance. The two fractions sum to <=1.
        return {p.x+(.67f*red*p.y)*(1.f-p.x)-(.46f*wax)*p.x,
                p.y+(.17f*wax*p.x)*(1.f-p.y)-(.39f*red)*p.y,
                p.z+(.177f*red*p.x+.69f*wax*p.y)*(1.f-p.z)};
    }
};
template<class T> inline Dye<T> colony(const ecology::Pools<T>& p,T latitude){
    T cold=ecology::ease1((latitude*latitude-T(.213))*T(2.31));
    T summer=ecology::ease1(T(2.71)*ecology::drought(p)-T(.502));
    T meadow=p.shrubs();
    T open=T(1)-ecology::ease1((p.tree()-T(.078))*T(3.21));
    T cover=open*ecology::ease1((meadow-T(.024))*T(5.43))/(T(.072)+meadow);
    T red=T(.93)*p.tundra+T(.683)*p.scrub*(T(1)-cold)+T(.79)*cold*p.sedges;
    T wax=T(.91)*p.grass*(T(.19)+T(.81)*summer)+T(.83)*(T(1)-cold)*p.sedges+T(.59)*cold*p.scrub;
    return {cover*red,cover*wax};
}
// Store both fractions in the existing four-byte alignment gap of
// the rooted plant. This is the only quantisation before shading.
inline uint32_t pack(const ecology::Pools<double>& p,double latitude){
    const auto c=colony(p,latitude);
    return uint32_t(c.red*65535.+.5)|(uint32_t(c.wax*65535.+.5)<<16);
}
inline Dye<float> unpack(uint32_t q){
    return {float(q&65535u)*(1.f/65535.f),float(q>>16)*(1.f/65535.f)};
}
}
#include "herb-region.hpp"
