#pragma once
#include <memory>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <cmath>
// THE INTERFACE between render() and everything we build. Plain arrays, no renderer type, no kit type.
// scene.cpp (minutes, gigabytes) is compiled once; civ-city.cpp behind this file compiles in seconds, so forms change quickly.
// Units: metres. Directions and normals: the planet's own axes (as Camera::nearEye), y through its north pole.
#include "../core.h"
#include <memory>
#define CIV_HITS_TOWARD
namespace civcity {
inline namespace v11 {                                      // count up with every change below: old and new object files then refuse to link
constexpr int most=16;                                       // rays in one packet: 8 today, 16 with AVX-512
struct alignas(64) Rays {
    float d[3][most];                                          // unit directions from the eye
    float far[most];                                           // distance to what is already there (the land), huge for sky
    float pixel[most];                                         // width of one pixel per metre of distance
    float from[3][most];bool moved=false;                      // moved: the rays start at the eye plus `from` (metres, planet's axes), t counts from there. Places of interface v9 then answer: nothing hit
};
// Clear window glass (houses agent): what both faces of a pane throw back, by Fresnel, n = 1.52, unpolarised; and the straight-on value that makes the engine's own fresnel() give the same.
inline int glassMirror(){static const int m=[]{const char* q=std::getenv("PERI_CIV_MIRROR");return q?std::atoi(q):0;}();return m;}
inline int glassSpread(){static const int n=[]{const char* q=std::getenv("PERI_CIV_MIRROR_RAYS");return q?std::max(1,std::min(32,std::atoi(q))):6;}();return n;}
inline double glassBoth(double cosine){const double c=std::max(1e-4,std::min(1.,std::abs(cosine))),t=std::sqrt(1-(1-c*c)/(1.52*1.52)),s=(c-1.52*t)/(c+1.52*t),p=(t-1.52*c)/(t+1.52*c);return s*s/(1+s*s)+p*p/(1+p*p);}
inline double glassAhead(double cosine){const double c=std::min(1.,std::abs(cosine)),m=std::pow(1-c,5);return m>.98?1:std::max(.04,(glassBoth(c)-m)/(1-m));}
struct alignas(64) Hits {                                    // surface properties at the nearest hit. No sun, sky or haze in here
    float t[most];                                             // distance
    float flat[3][most],normal[3][most];                       // true outward normal; fine normal with joints and grain
    float colour[3][most];                                     // linear reflectance
    float glow[3][most];                                       // light that leaves the surface by itself: lamps, later rooms behind glass. Linear, white = 1
    float rough[most],metal[most];                             // 0..1
    float bare[most];                                          // share of the pixel where the land behind shows: ragged edges of unpaved ways. 0 = all ours. -0 = all ours and a body of its own (people, vehicles, boats): no weather settles on it. Below 0 = all ours, a piece so many metres wide (its middle size): narrower than a pixel, it gets the mean weather of its faces
    float height[most];                                        // above the planet's radius (sea of Pelagos: 7790)
    float main[most],second[most],sky[most];                   // free share of the main sun, the second sun, the sky, as far as OUR bodies block them
    float bounce[2][3][most];                                  // light from walls around: mean of (their colour x cosine x free share), per sun; times that sun's beam
    float around[3][most];                                     // sky light that comes over walls around: mean of (their colour x their own open share of the sky)
    float aroundLand[3][most];                                  // land that is seen from the walls around: mean of (their colour x their own open share downwards); around then holds sky alone
    float skySeen[most],landSeen[most];                        // PERI_CIV_SHADE: free share of the directions above and below the horizon, each 1 in the open. ALWAYS set them with sky
    float beyond[3][most];                                     // cloth: how much of the sky light on its OTHER face comes through
    float lift[most];                                          // metres the untouched land lies above this point: ask the land's shadow up there
    float shift[3][most];                                      // inside a hall in the rock: metres from this point to the open air before its mouth, planet's axes; ask the land's shadow there
    float dug[most];                                           // 1: the place file takes land away here; ask the land's shadow at the height of the uncut land. Only with PERI_CIV_CUTLIGHT=1
    float hall[most];                                          // 1: in a hall or before its mouth; leave[k] is then the way to the point where sun k's ray gets out, planet's axes
    float leave[2][3][most];
    float share[most],variance[most],edge[3][most],edgeMain[most],edgeSecond[most];   // rounded edge: share of the pixel, its normal, widening of the lobe, free suns
    float toward[3][most];                                     // open share of the sky times the mean direction of its open part, planet's axes. ALWAYS set it with sky
    float mirror[most],mirrorAround[3][most],mirrorLit[2][3][most];   // smooth surfaces: 1 = the mirrored ray leaves our city; else the wall it meets, as around and bounce. ALWAYS set mirror
    float day[3][most],sunIn[2][3][most];                      // a room behind this window: light per sky light at the pane; per beam of each sun that came in
    float pane[most],paneT[most],paneN[3][most];               // clear glass in front of the hit: 1 = there is one; distance, normal towards the eye. What lies behind is already dimmed
    float paneMain[most],paneSecond[most],paneMirror[most],paneAround[3][most],paneLit[2][3][most];    // on that glass: free suns, and mirror as above
};
// Thin layers in front of whatever is there already (r.far), per ray from FAR to NEAR; share 0: no layer. Surface and free suns only, no light.
struct alignas(64) Veil {float t[most],share[most],flat[3][most],colour[3][most],glow[3][most],rough[most],metal[most],height[most],main[most],second[most];};
constexpr int veilsMost=8;
struct View;
// Once per picture. main, second: directions to the suns; their apparent radii in radians. Null: nothing of ours in range.
std::shared_ptr<const View> prepare(const Camera& c,const float main[3],const float second[3],float mainRadius,float secondRadius);
// Nearest hit before r.far. Bit i of the result: ray i meets the city first; only those lanes of h are written.
unsigned trace(const View& v,const Rays& r,int lanes,Hits& h);
int veils(const View& v,const Rays& r,int lanes,Veil out[veilsMost]);      // how many entries of out are used
// Our shadow on the land or a plant at distance r.far, for the lanes in `which`. 1 = free.
void shadow(const View& v,const Rays& r,int lanes,unsigned which,float main[],float second[]);
// Nearest surface of ours from any point, for climbing plants: metres from the planet's centre, planet's axes, true normal.
// holds: something a climber can hold (stone, brick, plaster, concrete, earth, wood), not glass, metal, cloth or lamps. Any thread.
bool touch(const double from[3],const double way[3],double far,double& t,double normal[3],bool& holds);
// Lamps that are on in this picture, in the city's metres: x east, y above the sea, z NORTH. Every one is a body of the kit in a housing.
struct LampSpot {float at[3],power[3],size,aim[3]={0,-1,0},edge=-1,full=-.99f,reach=60;};      // aim, edge, full: beam as in LampLight::Lamp, edge -1 all round. power: light on a white surface facing it 1 m away, 1 = 250 lux
#define CIV_LAMPS_IN
// For cities with too many lamps for a list: every fixed lamp whose light can reach into the box, always in the same order; day: only those that burn by day too. openTo: 1 when nothing fixed stands between two points. A place may lack both.
void lampsIn(const View& v,const double lo[3],const double hi[3],bool day,std::vector<LampSpot>& out);
float openTo(const View& v,const double from[3],const double to[3]);
bool hasLampsAt(const View& v);      // lamps of a form (ark, ship), not in lamps(): light on a white surface at x towards n, with that form's shadows, in the units of LampSpot; x, n in the city's chart, px = width of a pixel there in metres
void lampsAt(const View& v,int count,const float x[3][most],const float n[3][most],const float px[most],float rgb[3][most]);
int lamps(const View& v,const LampSpot*& first);              // the list lives as long as the view
struct Chart {double eye[3];float east[3],up[3],north[3];};  // the eye in the city's metres, its axes in the planet's
Chart chart(const View& v);
bool middle(double (&o)[3]);                                      // the place's origin, metres from the middle of its body
// Rays from anywhere in the city's metres; directions of unit length.
struct alignas(64) Probe {double o[3][most];float d[3][most],far[most];};
unsigned blocked(const View& v,const Probe& p,int count);    // bit i: something between .001 and far, people and craft included
// Share of a lamp's round body (radius in metres, far: distance to where it hangs) that a point does not see, 0..1: soft edges behind hoods and posts.
void shaded(const View& v,const Probe& p,float radius,int count,float hidden[]);
// The same, sooner. live: 0 not asked, up to .75 one ray to the middle, else as shaded(). lamp: its number, only for what to ask first; -1 unknown.
void lampShade(const View& v,const Probe& p,float radius,int count,const float live[],int lamp,float hidden[]);
// Light that hangs in the air (holograms), along each ray up to r.far: linear, white = 1, to be ADDED to what lies behind. False: none at all.
bool air(const View& v,const Rays& r,int lanes,float add[3][most]);
// PERI_CIV_POINTS: lamps smaller than about two pixels, drawn as the engine draws stars: linear light, white = 1, to be ADDED. r.far: the land. bits: rays that meet the city first.
// back: metres to what the pixel shows now. late false: only lamps with that close behind them, before plants and air. late true: the others, after the air; metres: how far away they are.
bool points(const View& v,const Rays& r,int lanes,unsigned bits,const float back[],bool late,float add[3][most],float metres[most]);
// A place that this picture does not draw, as points only. For points() and nothing else. Null: it has none.
std::shared_ptr<const View> distant(const Camera& c,const float a[3],const float b[3],float ra,float rb);
// All such places on this body, but not the one in view.
std::vector<std::shared_ptr<const View>> faraway(const Camera& c,const float a[3],const float b[3],float ra,float rb,const View* but);
// Towns from afar (`light` lines of the list of places). The cone round one: direction and cosine; -2: every pixel. rise: how far its lamps have come up at dusk.
void coneOf(const Camera& c,const View& v,float (&q)[4]);
float riseOf(const View& v);
bool anyLights();
bool lightsAt(int body);float metresTo(const Camera& c,const View& v);std::vector<std::shared_ptr<const View>> lightsFrom(const Camera& c,const float a[3],const float b[3],float ra,float rb);      // the towns of light alone, for a camera in the frame of another world
// One rule for stars and lamps (PERI_CIV_STARRULE=1), see put-rule.py. starSense: iris.starlight of this picture; lineAngle: what one line of a plain picture of 1080 lines covers.
inline thread_local float starSense=0,lineAngle=0;
inline bool starRule(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
inline float asStar(float metres){
    const float full=727.3f*starSense,line=metres*lineAngle;if(!(line>50.f)||!(full>1.f))return 1;
    const float x=std::log2(line/50.f),stops=1.5f*(x<1.f?.5f*x*x:x-.5f);return std::exp2(std::min(stops,std::log2(full)));      // begins without a kink
}
// One measure for all hand-overs: the place's own measured radius in pixels of this picture. The share of its night light a town still sends itself; the rest is its light file's.
// c: the camera in the frame of the place's OWN body (c.nearBody is that body, nearEye the eye there); for any other body the answer is 0. It does not know whether the town is drawn: if it is not, the caller takes 0.
float ownLightShare(int place,const Camera& c);
inline bool allWorlds(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}      // PERI_CIV_WORLDS=1: places on every world, by their size in the picture
inline bool worldsLate(){static const bool on=[]{const char* q=::getenv("PERI_CIV_WORLDSLATE");return q&&*q=='1';}();return on;}      // PERI_CIV_WORLDSLATE=1: another world's places are made by the first ray that passes one of them. Unset: before the picture, as always
struct FarTown {int place;double way[3],half;};      // way: from the eye to its middle, metres
bool farTowns();int seenTowns(const Camera& c,std::vector<FarTown>& to);      // PERI_CIV_FARTOWN=1: the towns behind anySeen(), one by one. -1: not known yet
extern thread_local int onlyPlace;      // while set, no other place answers this thread
int seenBalls(const Camera& c,std::vector<std::array<double,4>>& balls);      // the towns behind anySeen(): way to each (metres) and its half size. -1: not known yet, prepare at once
bool anySeen(const Camera& c);                               // c: the camera in the frame of another world (c.nearBody). Does any place there show at all: a pixel wide, in the picture, not behind the planet
inline thread_local bool elsewhere=false;                    // this thread asks for the places of a world that is not the camera's own
inline thread_local std::vector<int> drawnElsewhere;         // the places this picture really draws on other worlds, see put-share-worlds.py
inline thread_local std::vector<int> drawnNow;      // the places this picture really draws: only their stored light gives way, see put-stay.py
inline thread_local bool lightsAlone=false;inline float sight(const Camera& c){return std::min(1.f,c.tanHalf/.55f);}
float shareOf(const View& v);                                      // PERI_CIV_LIGHTPIXELS: how much of its light this drawn place still sends itself, one number for the picture; below 0: by metres as before
bool handsOver(const View& v);                                     // this drawn place gives its own light up between 25 and 55 km
inline float nearShare(float metres){const float x=metres<25000?1:metres>55000?0:(55000-metres)/30000;return x*x*(3-2*x);}      // the same curve as pts::nearShare
// PERI_CIV_SEVERAL: every other place in the picture that is large enough to be drawn, the largest first.
bool several();
std::vector<std::shared_ptr<const View>> others(const Camera& c,const float a[3],const float b[3],float ra,float rb,const View& but);
// Would a root here (metres from the planet's centre) stand in a house, a foundation or on paving? For the plant side.
bool taken(const double world[3],double radius);
}
}
