// The hanging city as it is: no switches. Every value it was tested with stands here; place data alone is read from the place's folder.
#pragma once
#include <cstdlib>
#include <stdlib.h>
#include <cstring>
namespace std{
static inline char* fixed27(const char* name){
  static const char* const is[][2]={
    {"PERI_CIV_AHEADPOOL", "1"},
    {"PERI_CIV_BOXES", "0"},
    {"PERI_CIV_BURNFEW", "3"},
    {"PERI_CIV_CLIMB", "0"},
    {"PERI_CIV_CUTGRID", "1"},
    {"PERI_CIV_EVEN", "1"},
    {"PERI_CIV_EVENWIDTH", "1"},
    {"PERI_CIV_HELD", "1"},
    {"PERI_CIV_HOURS", "1"},
    {"PERI_CIV_LAMPRAY", "1"},
    {"PERI_CIV_LAMPREUSE", "1"},
    {"PERI_CIV_LAMPS", "1"},
    {"PERI_CIV_LAMPWIDE", "2"},
    {"PERI_CIV_MEANS", "1"},
    {"PERI_CIV_MIRROR", "1"},
    {"PERI_CIV_MORE", "0"},
    {"PERI_CIV_ONEKIT", "1"},
    {"PERI_CIV_OPEN", "1"},
    {"PERI_CIV_OWNAXIS", "1"},
    {"PERI_CIV_POINTS", "0"},
    {"PERI_CIV_SETT", "1"},
    {"PERI_CIV_SETTCOPY", "1"},
    {"PERI_CIV_SHADE", "2"},
    {"PERI_CIV_STORE", "0"},
    {"PERI_CIV_SUN", "1"},
    {"PERI_CIV_SUNLIST", "0"},
    {"PERI_CIV_TURN", "1"},
    {"PERI_CIV_UNTIMED", "1"},
    {"PERI_CIV_UNUSED", "1"},
    {"PERI_CIV_WIDEFORMS", "1"},
    {"PERI_COMPACT", "1"},
    {"PERI_SOLAR", "1"},
  };
  static const char* const data[]={
    "PERI_BIOSPHERE",
    "PEOPLE_AIR",
    "PERI_CITY_SUN",
    "PERI_CIV_BEDS",
    "PERI_CIV_BODY",
    "PERI_CIV_CRAFTS",
    "PERI_CIV_EXTRA",
    "PERI_CIV_PEOPLE",
    "PERI_CIV_PLACE",
    "PERI_CIV_REACH",
    "PERI_CIV_TONE",
    "PERI_CIV_WORKS",
  };
  for(const auto& e:is)if(!std::strcmp(e[0],name))return const_cast<char*>(e[1]);
  for(const char* n:data)if(!std::strcmp(n,name))return ::getenv(name);
  return nullptr;
}
}
using std::fixed27;
#define getenv fixed27
