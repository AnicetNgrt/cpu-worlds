#pragma once
// Where a hit lies in the tree of parts, for farglow.hpp. Written only for rays that bring a Path along; as civ/far/farpath.hpp of adf1e8b8b01d8d058, but deeper and optional.
namespace civ{struct Copy;namespace farglow{
struct Step {int part,place;const Copy* copy;};                                                // place: in the part's `order`, which every tree over it shares; copy: the one in this part that leads to the step before
struct Path {static constexpr int most=14;Step s[most];int n=0;void start(int part,int place){s[0]={part,place,nullptr};n=1;}void add(int part,int place,const Copy* c){if(n>0&&n<most)s[n++]={part,place,c};else n=0;}};
}}
