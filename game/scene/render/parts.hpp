#pragma once
// The scene is compiled in parts, side by side: ../parts/*.cpp, joined by game/build.py.
// A part defines PART_X before it includes anything. A function that belongs to a part has its body only there, everywhere else it is a real call:
//
//     IN_WATER V surf(const Frame& f,V d)
//     #ifdef PART_WATER
//     {
//         ...
//     }
//     #else
//     ;
//     #endif
//
// A template has the same #ifdef without the word in front, and its part names every version that others use: template V surf<true>(...);
// Do this with functions that run once per packet of 16 rays or less often. Whatever is not marked, each part compiles for itself.
// A program that is one unit, like land/land-node.cpp, asks for every body with -DPART_ALL.
#ifdef PART_ALL
#define PART_BODY inline
#define PART_FRAME
#define PART_SURFACE
#define PART_BED
#define PART_GROUND
#define PART_WATER
#define PART_ROCKS
#define PART_GARDEN
#define PART_LEAVES
#define PART_TREES
#define PART_AIR
#define PART_GIANT
#define PART_LOFT
#define PART_FAUNA
#define PART_YARD
#define PART_TOWN
#define PART_STREET
#define PART_GLAZE
#define PART_NEWCITY
#define PART_LIFT
#define PART_LIGHT
#define PART_CROWD
#define PART_PLANTING
#define PART_TABLES
#define PART_START
#define PART_CITYLIGHT
#define PART_RAIL
#define PART_SPROUT
#else
#define PART_BODY [[gnu::used,gnu::noinline]] inline
#endif
#ifdef PART_FRAME
#define IN_FRAME PART_BODY
#else
#define IN_FRAME
#endif
#ifdef PART_SURFACE
#define IN_SURFACE PART_BODY
#else
#define IN_SURFACE
#endif
#ifdef PART_BED
#define IN_BED PART_BODY
#else
#define IN_BED
#endif
#ifdef PART_GROUND
#define IN_GROUND PART_BODY
#else
#define IN_GROUND
#endif
#ifdef PART_WATER
#define IN_WATER PART_BODY
#else
#define IN_WATER
#endif
#ifdef PART_ROCKS
#define IN_ROCKS PART_BODY
#else
#define IN_ROCKS
#endif
#ifdef PART_GARDEN
#define IN_GARDEN PART_BODY
#else
#define IN_GARDEN
#endif
#ifdef PART_LEAVES
#define IN_LEAVES PART_BODY
#else
#define IN_LEAVES
#endif
#ifdef PART_TREES
#define IN_TREES PART_BODY
#else
#define IN_TREES
#endif
#ifdef PART_AIR
#define IN_AIR PART_BODY
#else
#define IN_AIR
#endif
#ifdef PART_GIANT
#define IN_GIANT PART_BODY
#else
#define IN_GIANT
#endif
#ifdef PART_LOFT
#define IN_LOFT PART_BODY
#else
#define IN_LOFT
#endif
#ifdef PART_FAUNA
#define IN_FAUNA PART_BODY
#else
#define IN_FAUNA
#endif
#ifdef PART_YARD
#define IN_YARD PART_BODY
#else
#define IN_YARD
#endif
#ifdef PART_TOWN
#define IN_TOWN PART_BODY
#else
#define IN_TOWN
#endif
#ifdef PART_STREET
#define IN_STREET PART_BODY
#else
#define IN_STREET
#endif
#ifdef PART_GLAZE
#define IN_GLAZE PART_BODY
#else
#define IN_GLAZE
#endif
#ifdef PART_NEWCITY
#define IN_NEWCITY PART_BODY
#else
#define IN_NEWCITY
#endif
#ifdef PART_LIFT
#define IN_LIFT PART_BODY
#else
#define IN_LIFT
#endif
#ifdef PART_LIGHT
#define IN_LIGHT PART_BODY
#else
#define IN_LIGHT
#endif
#ifdef PART_CROWD
#define IN_CROWD PART_BODY
#else
#define IN_CROWD
#endif
#ifdef PART_PLANTING
#define IN_PLANTING PART_BODY
#else
#define IN_PLANTING
#endif
#ifdef PART_START
#define IN_START PART_BODY
#else
#define IN_START
#endif
#ifdef PART_CITYLIGHT
#define IN_CITYLIGHT PART_BODY
#else
#define IN_CITYLIGHT
#endif
#ifdef PART_RAIL
#define IN_RAIL PART_BODY
#else
#define IN_RAIL
#endif
#ifdef PART_SPROUT
#define IN_SPROUT PART_BODY
#else
#define IN_SPROUT
#endif
