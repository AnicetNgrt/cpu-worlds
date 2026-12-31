#pragma once
// The file PERI_DUNES: beds of sand grown by the wind, one for every kind of wind and amount of sand, and which of them lies where.
// Written by planets/live/dunes.cpp, read by dunes.hpp. 32 words of head, then the stations, then the beds, 1/512 of a cell high.
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace peri::dunes {
struct Axis {
    double x{},y{},z{};
    Axis operator+(const Axis& a)const{return {x+a.x,y+a.y,z+a.z};}
    Axis operator-(const Axis& a)const{return {x-a.x,y-a.y,z-a.z};}
    Axis operator*(double k)const{return {x*k,y*k,z*k};}
    double inner(Axis a)const{return x*a.x+y*a.y+z*a.z;}
    Axis perpendicular(Axis a)const{return {y*a.z-z*a.y,z*a.x-x*a.z,x*a.y-y*a.x};}
    double get(int i)const{return i==0?x:i==1?y:z;}
    Axis direction()const{
        double norm2=inner(*this);
        return (norm2>0.&&std::isfinite(norm2))?(*this)*(1./std::sqrt(norm2)):Axis{};
    }
};
namespace depot {
inline constexpr uint32_t magic=0x454e5544,version=1;
inline constexpr int steps=160,size=1024,winds=4,amounts=4,count=winds*amounts,stations=6*(steps+1)*(steps+1); // stations a side of a face of the cube; cells a side of a bed
struct Head {uint32_t magic,version,steps,size,beds;float turned[count];uint32_t rest[32-5-count];};     // turned: the way of the sand on each bed, radians from its rows
struct Place {uint16_t turn;uint8_t bed,fines;float cell;};     // turn: the way of the sand over a year, a whole turn is 65536, from east to north. bed: 255, no wind. cell: m, dunes are as large as the sand allows
inline constexpr size_t bytes=sizeof(Head)+stations*sizeof(Place)+size_t(count)*size*size*2;
static_assert(sizeof(Head)==128&&sizeof(Place)==8);
}
inline constexpr int W=depot::size,K=depot::steps,Stride=K+1;
// Whole numbers, so that a station on the edge of two faces is the same on both.
inline Axis corner(int k){
    const int a=2*(k%Stride)-K,b=2*((k/Stride)%Stride)-K,face=k/(Stride*Stride),m=(face&1)?-K:K;
    return {double(face<2?m:a),double(face<2?a:face<4?m:b),double(face>=4?m:b)};
}
inline Axis direction(int k){return corner(k).direction();}
// East and north at a station, as the game's axes stand.
inline Axis eastward(Axis n){return n.x*n.x+n.z*n.z>0.?Axis{n.z,0.,-n.x}.direction():Axis{1.,0.,0.};}
}
