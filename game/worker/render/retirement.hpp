#pragma once
#include <cstdlib>
#include <cstdint>

namespace peri::retirement {
// Retire only the distributed town directory and/or orbital convoys.
// Bits 2..6 select ports, stations, Aster, Caldera and transit.
struct Profile {
    unsigned mask,settlements;
    bool armada;
    uint32_t identity;
};
inline const Profile& active(){
    static const Profile value=[]{
        const char* raw=std::getenv("PERI_RETIRE");
        const char* base=std::getenv("PERI_SETTLEMENTS");
        auto enabled=[](const char* name){
            const auto* p=std::getenv(name);
            return p&&p[0]=='1'&&!p[1];
        };
        // Invalid values must never admit a worker under a legacy identity.
        unsigned mask=0;
        if(raw){
            if(!*raw||(*raw=='0'&&raw[1]))mask=255;
            for(const char* p=raw;*p&&mask<=127;++p){
                if(*p<'0'||*p>'9'){mask=255;break;}
                mask=mask*10u+unsigned(*p-'0');
            }
            if(mask>127)mask=255;
        }
        const unsigned settlements=(base?unsigned(std::atoi(base)):15u)&(mask&1?13u:15u);
        const bool armada=1&&!(mask&2);
        // Little-endian hello word. Preserve PHR1 and all request layouts
        // when disabled. Reserve a separate range from auxiliary replies.
        const uint32_t family=mask<4?0x52541000u:0x52550000u;
        const uint32_t id=mask?family|(mask<<8)|(settlements<<4)|
            (1?2u:0u)|unsigned(armada):0u;
        return Profile{mask,settlements,armada,id};
    }();
    return value;
}
inline bool portsClosed(){return (active().mask&4u)!=0;}
inline uint32_t hello(uint32_t original){
    const auto stamp=active().identity;
    return stamp?stamp:original;
}
}
