#pragma once
// civ/far: where a hit lies in the tree of parts; see farmean.hpp. Apart from it, because steps.hpp needs it before its own types are complete.
namespace civ{struct Copy;namespace farmean{
struct Step {int part,node;const Copy* copy;};                                                 // copy: the one in this part that leads to the step before
struct Path {Step s[8];int n=0;void start(int part,int node){s[0]={part,node,nullptr};n=1;}void add(int part,int node,const Copy* c){if(n>0&&n<8)s[n++]={part,node,c};else n=0;}};
}}
