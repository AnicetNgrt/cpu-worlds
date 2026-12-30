#pragma once
#include <cstdlib>

namespace peri::metropolis::kerbside {
inline unsigned streets(){
    static const unsigned value=[](){
        const char* p=std::getenv("PERI_HABITAT_STREETS");
        return p?unsigned(std::atoi(p)&15):15u;
    }();
    return value;
}
// A terminal has at most this many addressable roads. Leave one
// complete palette of regional plates above it. The half-step denotes
// the opposite pavement, exact both under -(tag+1) and on recovery.
// The road and shoulder retain their original section for drainage.
constexpr unsigned reserve=32736;
constexpr unsigned terminal=reserve-32;
inline float chart(unsigned section,unsigned street,int hand){
    return float(0x580000u|(section<<15)|street)+(hand<0?.5f:0.f);
}
}
