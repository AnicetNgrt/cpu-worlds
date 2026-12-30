#pragma once
#include "life-store.hpp"
#include "smooth.hpp"
#include "land-plants.hpp"
namespace peri::cover {
// Integrate at the physical support of the specimen. This is a fixed
// world length, independent of observer, quality tier and receiver.
inline Block frontier(double x,double y,double z,int depth){
    float isle[3];
    if(biosphere::islandLife&&biosphere::islandLife(x,y,z,isle)){      // bare sand, then a loose edge of trees, then closed forest
        if(biosphere::islandCool){const double l=biosphere::latitude(x,y,z),t=28.7-14.9*l*l-35.3*l*l*l*l-.0055*isle[2],w=std::clamp((t-9.)/6.,0.,1.);const float wood=float(w*w*(3.-2.*w));return Block{.30f-.12f*isle[0],(.72f-.30f*wood)*isle[0],.34f*wood*isle[0]*[](float x){x=std::clamp((.34f-x)*(1.f/.22f),0.f,1.f);return x*x*(3.f-2.f*x);}(biosphere::islandRib),0.f};}
        const float g=isle[0],up=std::clamp((isle[2]-3.f)*.12f,0.f,1.f);const auto grove=biosphere::islandGrove(x,y,z,isle[2]);const float near=float(grove.low-grove.share),in=isle[1]*float(grove.share);
        return Block{.02f+.03f*g,.20f*g,g*(.20f+.42f*up)*(1.f-.6f*near)+.5f*in,0.f};}
    const Block own=populations().filter(map({x,y,z}),depth).area*(1.f/255.f);
    if(!landsheet::on())return own;
    const double l=1./std::sqrt(x*x+y*y+z*z);const auto c=landplants::cover(V(F(float(x*l)),F(float(y*l)),F(float(z*l))));const float in=c.inside.v[0];if(!(in>0.f))return own;
    const float wood=landplants::rooted(c.trees()).v[0],frost=c.frost.v[0],free=(1.f-wood)*(1.f-frost);
    return own*(1.f-in)+Block{c.rock.v[0]*free,c.low().v[0]*free,wood,frost*(1.f-wood)}*in;      // trees stand in the snow
}
// The same root threshold enters the collision sampler, explicit trees
// and the integral over the stand. Keep the double-precision threshold
// in the simulation. The renderer evaluates its expectation in packets.
template<class T> inline T recruitment(T mass,T opening){
    return mass*T(1.146)*(T(1)+T(.569)*(opening-T(.437)));
}
inline double treeChance(double x,double y,double z,double opening){
    const auto m=frontier(x,y,z,9);  // 8.45 m crown support
    return std::clamp(recruitment(double(m[tree-1]),opening),0.,.858);
}
// Colonists take exposed fertile soil and undergrowth. The rock,
// frost and zero-seed masks remain closed. Their individual survival
// test and the carrying ceiling are the ordinary succession law.
inline double fertile(double mass,double rock,double frost){
    auto ramp=[](double x){x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);};
    return ramp(mass/.04)*ramp((.58-rock)/.42)*ramp((.54-frost)/.45);
}
inline double alluvialChance(const double* dir,double opening,double grant,double loss){
    auto area=frontier(dir[0],dir[1],dir[2],9);
    double mass=area[tree-1],rock=area[0],frost=area[3];
    double free=std::max(0.,1.-mass-rock-frost);
    double change=mass*(1.-loss)+free*grant*fertile(mass,rock,frost);
    return std::clamp(recruitment(change,opening),0.,.858);
}
inline double rooted(const double* dir,double opening,double amount){
    if(!active.roots)return .013+.845*amount;
    return treeChance(dir[0],dir[1],dir[2],opening);
}
inline float herbs(const double* dir,float inherited,float* woodland=nullptr,bool running=false){
    if(!active.roots){
        if(woodland)*woodland=0.f;
        return inherited;
    }
    const auto m=frontier(dir[0],dir[1],dir[2],11);
    // The finer populations include an understory in shaded places.
    const float floor=(running?runnerCover:undergrowth)*m[tree-1];
    float lit=1.347f*m[grass-1]+floor;
    if(woodland)*woodland=floor;
    return std::clamp(lit*(.784f+.386f*inherited),0.f,1.f);
}
inline float bend(float a,float b,float x){x=std::clamp((x-a)/(b-a),0.f,1.f);return x*x*(3.f-2.f*x);}
// How steep a cold rocky island is at this point, over 4 m; below 0: no such island here.
inline float crag(const double* dir){
    float q[3];if(!biosphere::islandLife||!biosphere::islandLife(dir[0],dir[1],dir[2],q)||q[1]<=.5f||!biosphere::islandCool)return -1.f;
    const double l=1./std::sqrt(dir[0]*dir[0]+dir[1]*dir[1]+dir[2]*dir[2]),x=dir[0]*l,y=dir[1]*l,z=dir[2]*l,k=1./std::sqrt(std::max(1e-9,x*x+z*z));
    const double way[2][3]={{z*k,0,-x*k},{-x*y*k,(x*x+z*z)*k,-z*y*k}};const float here=q[2];float sum=0;
    for(auto& w:way){biosphere::islandLife(x+w[0]*4.e-7,y+w[1]*4.e-7,z+w[2]*4.e-7,q);const float d=(q[2]-here)*.25f;sum+=d*d;}
    return std::sqrt(sum);
}
inline float pebbles(const double* dir,float shore,float inherited,int layer){
    if(!active.roots)return inherited;
    float isle[3];if(biosphere::islandLife&&biosphere::islandLife(dir[0],dir[1],dir[2],isle)&&isle[1]>.5f&&!biosphere::islandCool)return layer==2?.004f+.02f*isle[0]:.03f+.06f*isle[0];
    const auto m=frontier(dir[0],dir[1],dir[2],layer==2?10:12);
    float soil=std::max(0.f,1.f-total(m));
    float amount=.543f*m[stone-1]+.137f*soil;
    return std::clamp(amount+.392f*shore,0.f,.92f);
}
} // namespace peri::cover
