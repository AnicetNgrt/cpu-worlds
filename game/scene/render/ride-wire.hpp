#pragma once
// Reads the elevator cars out of the free pilot slots 12, 11, 10 of a Camera (core.h; 15, 14 and 13 carry the clock, the next moment and the exposure view). Written by server/cars.mjs. Nothing there: count 0.
#include "../core.h"
#include <cmath>
namespace peri::ridewire {
struct Car {int lane=-1,type=0;unsigned seed=0;double height=0,roll=0;bool own=false,waiting=false;};
struct Cars {Car car[9];int count=0;const Car* mine()const{return count&&car[0].own?&car[0]:nullptr;}};
inline Cars read(const Camera& c){
    Cars r;
    for(int slot=12;slot>=10&&c.count<=slot&&c.ships[slot].id==0x31524143;--slot){
        const float* f=&c.ships[slot].pos.x;                              // pos, forward, up: nine floats in a row
        for(int i=0;i<3;++i){
            const double code=f[3*i],rest=f[3*i+2];if(!(code>=1&&code<8193)||!std::isfinite(f[3*i+1])||!std::isfinite(rest))continue;
            const unsigned v=unsigned(code)-1;const int lane=int(v&7),type=int(v>>3&3);if(lane>5||type>2)continue;
            const double k=std::floor((rest+8)/16);Car& q=r.car[r.count++];
            q.lane=lane;q.type=type;q.seed=v>>5&63;q.own=v>>11&1;q.waiting=v>>12&1;q.height=double(f[3*i+1])+rest-16*k;q.roll=k/4096*3.14159265358979323846;
        }
    }
    return r;
}
}
