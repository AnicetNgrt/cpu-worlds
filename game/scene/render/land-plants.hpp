#pragma once
#include "land-sheet.hpp"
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
// One fixed eye over the middle of the widest square: a place has the same plants from wherever it is seen.
inline const landsheet::Eye& middle(){
    static const landsheet::Eye eye=[]{landsheet::Eye e;if(landsheet::on()){const double* c=landsheet::active.list[0].c;e.init(c[0]*1.e7,c[1]*1.e7,c[2]*1.e7);}return e;}();return eye;
}
inline landsheet::Here at(V n,F footprint){const double* c=landsheet::active.list[0].c;return middle().at((n-V(float(c[0]),float(c[1]),float(c[2])))*1.e7f,footprint);}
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
    const F kept=here.has(sand)?1.f-smooth(.1f,.5f,here(sand))*(1.f-here(sand_grass)):F(1.f);
    const F all=kept*here(landsheet::cover),crowns=lo(all,kept*here(tree_cover)),needles=here(needle_share),shrubs=here(shrub_share),dry=1.f-here(plant_health),warm=here(warmth),winter=warm-here(warmth_swing);
    const F leaves=crowns*(1.f-needles),green=smooth(283.f,291.f,winter)*smooth(.6f,.3f,dry),thorn=(1.f-green)*smooth(288.f,295.f,warm)*smooth(.45f,.75f,dry);
    o.conifer=crowns*needles;o.humid=leaves*green;o.savanna=leaves*thorn;o.deciduous=leaves*(1.f-green-thorn);
    const F open=(all-crowns)/hi(.05f,1.f-crowns),blades=open*(1.f-shrubs),cold=smooth(276.f,271.f,warm),wet=smooth(.55f,.85f,here(wetness));
    o.scrub=open*shrubs*(1.f-cold);o.tundra=open*cold;o.sedges=blades*(1.f-cold)*wet;o.grass=blades*(1.f-cold)*(1.f-wet);
    o.frost=sat(here(snow)*(1.f/.12f));o.rock=(1.f-open)*(here.has(loose)?smooth(.5f,.05f,here(loose)):F(.2f));return o;
}
// The day of the year, from -1 in midwinter to 1 in midsummer for the northern half, as the air feels it: it lags the sun by three weeks. New leaves take three weeks more. The planet leans by 41 degrees.
struct Yearly {float air,leaf;};
inline std::atomic<double> date{0.};      // of the newest picture. Threads that grow trees ahead have no clock of their own
inline Yearly yearly(double solar){
    using namespace ephemeris;
    static const double year=tau*std::sqrt(std::pow(sea.a*au,3.)/totalMu)/fast,weeks=year*(3./55.);      // seconds of the game's clock. A year is 55 weeks
    static thread_local struct {double at=-1.;Yearly value{};} last;
    const auto side=[](double t){return float(sampleSolar(0,t).key.dot(polar)/.656);};
    if(last.at!=solar)last={solar,{side(solar-weeks),side(solar-2.*weeks)}};
    return last.value;
}
// Roots and buds wake with the warmth of these weeks, each at a share of what its own summer brings, and earlier over ground water. In the heat the water that falls is soon gone, and grass turns to straw.
inline void today(F warm,F swing,F rain,F wet,F side,F& green,F& leaves){
    const F mean=warm-273.15f,t=mean+swing*side,best=mean+swing,wakes=lo(7.f,hi(1.f,.3f*best)),grown=lo(15.f,hi(4.f,.85f*best)),fed=smooth(.6f,.9f,wet);
    const F thirst=rain*(1.f/12.f)/hi(4.f,5.6f*t);      // mm in a month against what the air of that month drinks
    const F awake=(t-wakes)/(grown-wakes);
    green=ease(sat(awake+.5f*fed))*hi(fed,smooth(.15f,.75f,thirst));leaves=ease(sat(awake-.12f));
}
// How much of the low plants is alive this day, how much of the leaves is on the broad trees, how much ground is white and how much snow the crowns hold.
struct Day {
    F inside=0.f,green=1.f,leaves=1.f,white=0.f,held=0.f;
    template<class Column> void dress(Column& c)const{c.bare=inside*(1.f-leaves);c.white=inside*white;c.held=inside*held;}
};
inline Day day(V n,F footprint=0.f){
    using namespace landsheet;Day o;if(!on())return o;const Here here=at(n,footprint);o.inside=here.inside;if(!any(o.inside>0.f))return o;
    const Yearly side=yearly(date.load(std::memory_order_relaxed));const F north=n.x*float(ephemeris::polar.x)+n.y*float(ephemeris::polar.y)+n.z*float(ephemeris::polar.z);
    const F half=2.f*smooth(-.05f,.05f,north)-1.f,mean=here(warmth),swing=here(warmth_swing);
    today(mean,swing,here(landsheet::rain),here(wetness),half*side.leaf,o.green,o.leaves);o.white=sat(here(snow)*(1.f/.12f));
    o.leaves=F(1.f);      // the crowns of the game cannot drop a leaf yet, they only paint it brown, and a wood in winter then looks dead: broad trees stay evergreen until they can
    o.held=o.white*smooth(274.f,266.f,mean+swing*half*side.air);return o;      // it falls off when the air thaws
}
// Grass that sleeps this day looks as grass that thirsts.
inline F asleep(V n,F dry){if(!landsheet::on())return dry;const Day d=day(n);return hi(dry,d.inside*(1.f-d.green));}
inline float asleep(Vec up,float dry){return landsheet::on()?asleep(V(up),F(dry)).v[0]:dry;}
// One blade. The old maps make grass lusher near the sea and in patches of living turf: here it is never less thirsty than its land.
inline float asleep(Vec up,float dry,float land){return landsheet::on()?asleep(up,std::max(dry,land*inside(V(up)).v[0])):dry;}
// Crowns hide less ground than their roots take, because they overlap.
inline F rooted(F crowns){return lo(.86f,1.3f*crowns);}
}
