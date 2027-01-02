#pragma once
#include "civ-city.hpp"
// Several places in one program: civ-places.cpp stands between the renderer and one private copy of the city program per place.
//   PERI_CIV_PLACES=FILE  one line per place: place NAME FOLDER      (FOLDER beside the file; in it settings.txt with NAME=VALUE, @/x = file x of that folder)
//   without it: one place, all its settings from the environment, built at the first picture (the picture tool)
namespace civcity {
// A city with a source-only entry point refines just its luminous
// solids. Otherwise refine glow, including reflections and rooms,
// by the full material trace. All other hit channels are unspecified.
bool sourceOnly(const View& v);
unsigned traceEmission(const View& v,const Rays& r,int lanes,Hits& out);
// Additional glowing faces in custom geometry. A bound is a centre and
// three half-axes in the same east, up, north chart as a LampSpot. It
// describes where a ray may hit a luminous object, never its occlusion.
// Source centre, three transformed half axes, support kind
// (box 0, ellipsoid 1, cylinder 2) and the spatial sampling pitch of
// the emitting material in metres (zero for uniform), then the emitted
// scene radiance for visibility quadrature (zero for varying or unknown).
// Light always comes from a material trace. The returned lamps() prefix
// is represented here. Dynamic or unregistered lamps still follow.
using EmitterVisit=void(*)(void*,const double box[15]);
int emitterBounds(const View& v,void* context,EmitterVisit visit);
bool searches(const View& v);                                   // this place has lampsIn()
bool opens(const View& v);                                      // and openTo()
std::shared_ptr<void>& keptFor(const View& v,int which);        // two things that belong to the place and go with it (0, 1: its lamp cells by night and by day). The caller locks
int numberOf(const View& v);                                    // which place of the list
bool middle(const View& v,double (&middle)[3]);                 // the origin of this view's place, metres from the middle of its body. False: a town that is there only as light
bool stands(const View& v,const double from[3],const double way[3],double far,double* at=nullptr);      // a standing body of this view's place on the way, and how far along; people and craft under way are not seen; metres from the planet's centre, planet's axes
int bodyOf(const View& v);                                      // 0 Pelagos, 1 Aurelia, 2 Cinder, 3 Vesper, 4 Glacia
const char* nameOf(const View& v);
const char* placeName(int place);                               // by its number
float ownRise(int place,const Camera& c,const float a[3],const float b[3]);      // how much of its own light the drawn town gives now: lamps risen, less what the light file shows of them
const char* setting(const View& v,const char* name);            // as getenv, but for this view's place
bool placeAt(int index,int& body,double (&middle)[3],double& half);      // the index-th place that is ready; never loads anything
bool prepareAll();                                              // builds every place of the list; once, before the first picture. False: at least one place failed
bool ready();                                                   // false: pictures show untouched nature
const char* report();                                           // one line per place
const char* plantedNext(int k);                                 // place file of the k-th further place on Pelagos: the ground is closed for wild plants there too; null: no more
const char* plantedBeds(int k);                                 // beds of that further place; null: it has none, its ground is only closed
bool planted(const char*& place,const char*& beds);             // the first place on Pelagos
}
