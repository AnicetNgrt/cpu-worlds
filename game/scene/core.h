#pragma once
#include <cstdint>
#define PERI_MOTION 1
struct Vec { float x,y,z; };
struct Ship { Vec pos, forward, up; int id; };
struct Camera {
    int w,h;
    float time,tanHalf;
    Vec pos,forward,right,up;
    int count;
    Ship ships[16]{};
    // V2 camera suffix. Preserve residuals at the scale of gravel even
    // when the camera is tens of millions of metres from the origin.
    int nearBody=-1;
    double nearEye[3]{};
    // At 16 remote pilots every slot belongs to a ship. With a free slot,
    // the sender can supply the actual world-space shutter velocity (m/s).
    // Unused entries in all earlier wire and offline fixtures are zero.
    // A non-moving camera can also carry the time residual (TMS1).
    // Both tags are read only in a genuinely unoccupied slot. Older
    // motion-only (MOT1) records have an all-zero spare forward axis.
    double preciseTime() const {
        const auto& q=ships[15];
        if(count>=16||(q.id!=0x31544f4d&&q.id!=0x31534d54))return time;
        return double(time)+(double(q.forward.x)+double(q.forward.y));
    }
    Vec motion() const {
        return count<16&&ships[15].id==0x31544f4d?ships[15].pos:Vec{0,0,0};
    }
};
struct Body { Vec pos; float radius; const char *name; };
inline constexpr Body world[] = {
    {{-17,-10,36},10,"Pelagos"},
    {{24,6,69},16,"Aurelia"},
    {{-5,3,24},1.42f,"Cinder"},
    {{55,-22,-48},14,"Vesper"},
    {{-68,24,-24},11,"Glacia"},
};
inline constexpr Vec sunDir={-.39f,.20f,1};
inline constexpr Body meridian={{.12f,-1.67f,7.3f},.000941f,"Meridian"};
inline constexpr Vec ringNormal={-.28f,.94f,.20f};
inline constexpr float shipSize=.0000116f; // 11.6 m broad phase
void warmSettlements();
int surveyTowns();
void render(const Camera& c,int y0,int y1,uint8_t* rgb);
// Same camera and global pixel centres. Column bounds must be aligned
// to 16-pixel packets and the destination is tightly packed.
void renderWindow(const Camera& c,int x0,int x1,int y0,int y1,uint8_t* rgb);
// The first output byte addresses (x0,y0). Stride is measured in pixels.
void renderStrided(const Camera& c,int x0,int x1,int y0,int y1,uint8_t* rgb,int stride);
