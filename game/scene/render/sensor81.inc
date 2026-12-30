// Include at file scope in the generated wide scene after peri::observing.
// This is an input adapter. The camera, raw time and the solar record are
// copied byte-for-byte. The receiver draws linear light and develops it.
#pragma once
#include <cstring>
namespace peri::rt57 {
inline void sensor(const Camera& c,int y0,int y1,const meter::Iris& iris,
                   const LightTransport::Binary& pair,uint8_t* out){
    static_assert(sizeof(Camera)==736 && sizeof(float)==4 && sizeof(int)==4);
    std::memcpy(out,&c,736);
    std::memcpy(out+736,&y0,4);
    std::memcpy(out+740,&y1,4);
    float stars[21];
    const auto emit=[](float* p,const LightTransport::Disk& s){
        p[0]=s.axis.x.v[0]; p[1]=s.axis.y.v[0]; p[2]=s.axis.z.v[0];
        p[3]=s.radius; p[4]=s.area; p[5]=s.flux; p[6]=s.visible;
#ifdef PERI_SOLAR_WING
        p[7]=s.wingFlux;
#else
        p[7]=s.visible;
#endif
    };
    emit(stars,pair.main); emit(stars+8,pair.amber);
    stars[16]=pair.mid.x.v[0]; stars[17]=pair.mid.y.v[0]; stars[18]=pair.mid.z.v[0];
    stars[19]=pair.reach2; stars[20]=pair.first?1.f:0.f;
    std::memcpy(out+744,stars,sizeof stars);
    const bool n=iris.neutral;
    const float p[13]={iris.gain,iris.response,iris.sensitivity,iris.latitude,iris.mesopic,
        0.f,0.f,n?.155f:0.f,n?.44f:0.f,n?1.f/.44f:0.f,1.f,1.f,0.f};
    std::memcpy(out+828,p,sizeof p);
    // Word 16 is the stellar background sensitivity. Word 18 distinguishes
    // this calibrated record from an archived S9 request and carries compact.
    uint32_t tail[7]={uint32_t(n),0u,0u,
        0u,uint32_t(y0),0x52543500u|uint32_t(ephemeris::compact()),16u};
    std::memcpy(tail+3,&iris.starlight,4);
    std::memcpy(out+880,tail,sizeof tail);
}
}
// Standalone metering before a native tile. Inside the prepared wide scene
// call peri::rt57::sensor directly with the final forest-adjusted iris.
extern "C" int peri_rt_sensor(const Camera* input,int y0,int y1,uint8_t* out){
    if(!input||!out||y0<0||y1<=y0||y1>input->h||input->count<0||
       input->count>16||input->nearBody>5||input->nearBody==-2)return 0;
    using namespace peri;
    const Camera& c=*input;
    const ephemeris::SolarScope solarClock(c);
    const int observer=observing(c);
    ephemeris::bind(observer,c.preciseTime());
    float lamp[3]{};
    const float lamps=cabledraw::lamplight(c,lamp)?
        .2126f*lamp[0]+.7152f*lamp[1]+.0722f*lamp[2]:0.f;
    meter::Iris iris(c,observer,lamps);
    
    orbitmap::observer.begin(c,observer,iris.starlight);
    rt57::sensor(c,y0,y1,iris,orbitmap::observer.sources,out);
    return 1;
}
