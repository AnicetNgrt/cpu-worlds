#pragma once
#include "spindle-state.hpp"

namespace peri::lift {
// A captive matrix display in the window sill. All passengers, including
// the reflected ones, see the same timetable and displacement sample.
// The mask contains the individually addressed LEDs, not screen pixels.
struct Dial {
    static constexpr int w=128,h=64;
    std::array<float,w*h> levels{};
    float position=0;
    bool down=false;
    static constexpr uint64_t pattern(char c){
        switch(c){
            case '0':return 0x0e11131519110eull;
            case '1':return 0x040c040404040eull;
            case '2':return 0x0e11010204081full;
            case '3':return 0x1e01010e01011eull;
            case '4':return 0x02060a121f0202ull;
            case '5':return 0x1f10101e01011eull;
            case '6':return 0x0608101e11110eull;
            case '7':return 0x1f010204080808ull;
            case '8':return 0x0e11110e11110eull;
            case '9':return 0x0e11110f01020cull;
            case 'A':return 0x0e11111f111111ull;
            case 'C':return 0x0f10101010100full;
            case 'D':return 0x1e11111111111eull;
            case 'E':return 0x1f10101e10101full;
            case 'K':return 0x11121418141211ull;
            case 'L':return 0x1010101010101full;
            case 'M':return 0x111b1515111111ull;
            case 'R':return 0x1e11111e141211ull;
            case 'S':return 0x0f10100e01011eull;
            case 'T':return 0x1f040404040404ull;
            case '/':return 0x01010204081010ull;
            case '>':return 0x00100804081000ull;
            case '<':return 0x00010204020100ull;
            default:return 0;
        }
    }
    void letter(int x,int y,char c,int size,float bright){
        uint64_t mask=pattern(c);
        for(int j=0;j<7*size;++j)for(int i=0;i<5*size;++i)
            if((mask>>((6-j/size)*8+4-i/size))&1u)levels[(y+j)*w+x+i]=bright;
    }
    void label(int x,int y,const char* s,float bright=1){
        for(;*s;++s,x+=6)letter(x,y,*s,1,bright);
    }
    void number(int x,int y,int value,int digits,int size,float bright=1){
        for(int i=digits-1;i>=0;--i,value/=10)
            letter(x+i*size*6,y,char('0'+value%10),size,bright);
    }
    Dial(int id,double t){
        const auto car=spindle::schedule(id,t);
        down=std::fmod(t+14080.*id/spindle::shuttles,14080.)>=7040.;
        position=float(car.s/spindle::span);
        label(7,5,"ASTER",down?1.f:.54f);
        label(46,5,down?"< < <":"> > >");
        label(80,5,"CALDERA",down?.54f:1.f);
        number(7,25,int(car.s*.001+.5),4,2);
        label(58,32,"KM",.74f);
        number(7,49,int(std::abs(car.v)+.5),4,1);
        label(35,49,"M/S",.72f);
        label(86,49,"CAR",.72f);
        number(110,49,id+1,2,1);
    }
    V light(const colonies::Surface& s,F footprint)const{
        // The printed glass is 320 by 160 mm. Both the passenger
        // console and the repeated spine displays use the same chart.
        F x=w*(.5f+.5f*s.coordinates.x/hi(.001f,s.extents.x));
        F y=h*(.5f-.5f*s.coordinates.y/hi(.001f,s.extents.y));
        F size=hi(.065f,footprint*400.f);
        F u=lo(w-1,hi(0,floorF(x))),v=lo(h-1,hi(0,floorF(y)));
        I at=toI(u+w*v);
#ifdef __AVX512F__
        F entry=_mm512_i32gather_ps(at,levels.data(),4);
#else
        F entry=_mm512_i32gather_ps(levels.data(),at,4);
#endif
        auto coverage=[&](F d){return sat(.5f-d/size);};
        F dotfield=coverage(hi(absF(frac(x)-.5f),absF(frac(y)-.5f))-.437f);
        F text=entry*mix(dotfield,.79f,smooth(.25f,.82f,size));
        F bar=coverage(absF(y-18)-.45f)*coverage(absF(x-64.f)-56);
        F cursor=coverage(absF(x-(8+112*position))+absF(y-18)-2.5f);
        F rule=coverage(absF(y-43.25f)-.15f)*coverage(absF(x-64)-58);
        F ticks=coverage(absF(frac((x-8)*.125f)-.5f)*8-.23f)*coverage(absF(y-18)-1.21f);
        F glow=coverage(absF(x-94.f)-13)*coverage(absF(y-31.f)-7);
        // Ascending / returning direction, visible at a glance and
        // consistent with the end labels when read through reflection.
        F chevron=absF(y-32.f-(down?1.f:-1.f)*(4.f-absF(x-94.f)*.67f));
        F arrow=coverage(chevron-.77f)*glow;
        V base(.002f,.011f,.017f);
        V amber(1.13f,.376f,.065f),ice(.25f,.91f,1.08f);
        V legend=sel((y<13)&(absF(x-54.f)<14),amber,sel(y>46,V(.52f,.751f,.72f),ice));
        V radiance=base+legend*text+ice*(bar*.24f+ticks*.37f+rule*.21f)+amber*(cursor+arrow);
        return mix(radiance,V(.04f,.092f,.106f),smooth(.83f,2.4f,size));
    }
};
}
