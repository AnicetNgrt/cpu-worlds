#pragma once
#include "land-river.hpp"
#include "ephemeris.hpp"
#include <atomic>
// What grows where the land sheet knows the land: the shares of ground under each group of plants, from the layers of step 7 (planets/live/plants.cpp).
// Trees, grass and the colour from far away all ask here, so they tell one story. Outside the sheet and round built places the planet's own plant map decides.
namespace peri::landplants {
struct Cover {
    F inside=0.f;                                             // 0 outside, 1 inside
    F conifer,deciduous,humid,savanna,grass,tundra,scrub,sedges;    // shares of the ground: the first four under crowns, the others of what lies open between them
    F rock,frost;
    F trees()const{return conifer+deciduous+humid+savanna;}
    F low()const{return grass+tundra+scrub+sedges;}
};
// One fixed eye, over the middle of the widest square if there is one: a place has the same plants from wherever it is seen.
inline const double* over(){static constexpr double top[3]={0,1,0};return landsheet::active.count?landsheet::active.list[0].c:top;}
inline const landsheet::Eye& middle(){
    static const landsheet::Eye eye=[]{landsheet::Eye e;const double* c=over();e.init(c[0]*1.e7,c[1]*1.e7,c[2]*1.e7);return e;}();return eye;
}
inline landsheet::Here at(V n,F footprint){const double* c=over();return middle().at((n-V(float(c[0]),float(c[1]),float(c[2])))*1.e7f,footprint);}
inline F inside(V n){return landsheet::on()?at(n,F(0.f)).inside:F(0.f);}
inline float inside(const double* d){return landsheet::on()?inside(V(F(float(d[0])),F(float(d[1])),F(float(d[2])))).v[0]:0.f;}
// Where roots may stand by height alone. The sheet knows its own tree line.
inline F under(V n,F h){const F old=smooth(10390.f,9467.f,h);return landsheet::on()?mix(old,F(1.f),inside(n)):old;}
// The same for grass.
inline float alpine(const double* d,float h){const float old=std::clamp((11110.f-h)/1310.f,0.f,1.f);return std::max(old*old*(3.f-2.f*old),inside(d));}
inline Cover cover(V n,F footprint=0.f){
    using namespace landsheet;Cover o{};if(!on())return o;
    const Here here=at(n,footprint);o.inside=here.inside;if(!any(o.inside>0.f)||!here.has(landsheet::cover))return o.inside=0.f,o;
    // On blown sand only the plants stand that grew on it (planets/simulate/dunes.cpp).
    F kept=here.has(sand)?1.f-smooth(.1f,.5f,here(sand))*(1.f-here(sand_grass)):F(1.f);
    // Nothing takes root in the water, on the bars that every flood turns over, nor on a fresh cut bank.
    if(any(footprint<8.f)&&beside(here)){V no;F ground=here.height<false>(no);kept=kept*(1.f-rivers<false>(here,ground,no).bank.bare);}
    const F all=kept*here(landsheet::cover),crowns=lo(all,kept*here(tree_cover)),needles=here(needle_share),shrubs=here(shrub_share),dry=1.f-here(plant_health),warm=here(warmth),winter=warm-here(warmth_swing);
    const F leaves=crowns*(1.f-needles),green=smooth(283.f,291.f,winter)*smooth(.6f,.3f,dry),thorn=(1.f-green)*smooth(288.f,295.f,warm)*smooth(.45f,.75f,dry);
    o.conifer=crowns*needles;o.humid=leaves*green;o.savanna=leaves*thorn;o.deciduous=leaves*(1.f-green-thorn);
    const F open=(all-crowns)/hi(.05f,1.f-crowns),blades=open*(1.f-shrubs),cold=smooth(276.f,271.f,warm),wet=smooth(.55f,.85f,here(wetness));
    o.scrub=open*shrubs*(1.f-cold);o.tundra=open*cold;o.sedges=blades*(1.f-cold)*wet;o.grass=blades*(1.f-cold)*(1.f-wet);
    o.frost=sat(here(snow)*(1.f/.12f));o.rock=(1.f-open)*(here.has(loose)?smooth(.5f,.05f,here(loose)):F(.2f));return o;
}
// The day of the year, from -1 in midwinter to 1 in midsummer for the northern half, as the air feels it: it lags the sun by three weeks. The planet leans by 41 degrees.
inline std::atomic<double> date{0.};      // of the newest picture. Threads that grow trees ahead have no clock of their own
inline float yearly(double solar){
    using namespace ephemeris;
    static const double year=tau*std::sqrt(std::pow(sea.a*au,3.)/totalMu)/fast,weeks=year*(3./55.);      // seconds of the game's clock. A year is 55 weeks
    static thread_local struct {double at=-1.;float value=0.f;} last;
    const auto side=[](double t){return float(sampleSolar(0,t).key.dot(polar)/.656);};
    if(last.at!=solar)last={solar,side(solar-weeks)};
    return last.value;
}
// 1 in the northern half and -1 in the southern: while one has late winter the other has late summer.
inline F half(V n){return 2.f*smooth(-.05f,.05f,n.x*float(ephemeris::polar.x)+n.y*float(ephemeris::polar.y)+n.z*float(ephemeris::polar.z))-1.f;}
// How much of the low plants is green, how much of the leaves is on the broad trees, how much ground is white and how much snow the crowns hold.
// The green share is the one of in_season() in materials/material.hpp. The colour of the land from far away is made with it once and knows one season, late winter in the north:
// blades that followed the clock stood green in brown land.
struct Day {
    F inside=0.f,green=1.f,leaves=1.f,white=0.f,held=0.f;
    template<class Column> void dress(Column& c)const{c.bare=inside*(1.f-leaves);c.white=inside*white;c.held=inside*held;}
};
// These four terms belong to the root. Only the current temperature
// changes while the same stand stays in memory. Keep the two products
// in the same order as day() followed by the root's map coverage.
struct CrownClimate {
    float known=0.f,white=0.f,mean=0.f,swing=0.f;
    float stress(float drought,float air)const{
        const float u=std::clamp(((mean+swing*air)-274.f)*(-.125f),0.f,1.f);
        const float held=known*(white*(u*u*(3.f-2.f*u)));
        return held>drought?-held:drought;
    }
};
inline Day day(V n,F footprint=0.f,CrownClimate* root=nullptr){
    using namespace landsheet;Day o;if(!on())return o;const Here here=at(n,footprint);o.inside=here.inside;if(!any(o.inside>0.f))return o;
    const float air=yearly(date.load(std::memory_order_relaxed));const F mean=here(warmth),swing=here(warmth_swing)*half(n);
    o.green=hi(here(plant_health)*(.15f+.85f*smooth(277.f,289.f,mean-swing)),.5f*smooth(.6f,.9f,here(wetness))*smooth(270.f,276.f,mean-swing));o.white=sat(here(snow)*(1.f/.12f));
    o.leaves=F(1.f);      // the crowns of the game cannot drop a leaf yet, they only paint it brown, and a wood in winter then looks dead: broad trees stay evergreen until they can
    if(root){root->white=o.white.v[0];root->mean=mean.v[0];root->swing=swing.v[0];}
    o.held=o.white*smooth(274.f,266.f,mean+swing*air);return o;      // it falls off when the air thaws
}
// Grass that sleeps this day looks as grass that thirsts, and past 1 nothing in the ground wakes it: community::sleeping().
inline F asleep(V n,F dry){if(!landsheet::on())return dry;const Day d=day(n);return hi(dry,d.inside*lo(1.5f,1.7f*(1.f-d.green)));}
inline float asleep(Vec up,float dry){return landsheet::on()?asleep(V(up),F(dry)).v[0]:dry;}
// One blade. The old maps make grass lusher near the sea and in patches of living turf: here it is never less thirsty than its land.
inline float asleep(Vec up,float dry,float land){return landsheet::on()?asleep(up,std::max(dry,land*inside(V(up)).v[0])):dry;}
// Crowns hide less ground than their roots take, because they overlap.
inline F rooted(F crowns){return lo(.86f,1.3f*crowns);}
}
