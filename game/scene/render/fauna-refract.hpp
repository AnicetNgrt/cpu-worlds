#pragma once
#include "fauna-coat.hpp"

namespace peri::fauna {
// Common optical path used by the ocean, lakes and rivers. The dry packet
// still owns the air path and its surface. Only the segment between that
// surface and its bed can contribute a submerged return.
struct WetRay {
    V entry,ray,origin;
    F start,limit,pixel;
    WetRay(V surface,V through,F meters,F upper,F angle):
      entry(surface),ray(through),origin(surface-through*meters),
      start(meters),limit(lo(F(Roll::visibleWater),upper)),pixel(angle){}
    V point(F distance)const{return origin+ray*distance;}
    template<class M>
    bool trace(const Roll& world,const Roll::Bin& bin,int x,int y,M active,Hit& result)const{
        if(!bin.basin||!any(active))return false;
        const F bias=start+.00026f;
        const F terminal=start+limit;
        const F sampleWidth=pixel*terminal;
        for(auto j:bin.members){
            auto& shape=world.subjects[j];
            if(shape.kind!=Species::tidal||!shape.swim.packet(x,y))continue;
            V aim=V(shape.center)-entry;
            F t=lo(limit,hi(0.f,dot(aim,ray)));
            V miss=aim-ray*t;
            auto near=active&(dot(miss,miss)<sq(shape.radius+sampleWidth));
            if(!any(near))continue;
            for(int g=shape.branches;g<shape.stop;g++){
                auto& pack=world.branches[g];
                auto close=near&pack.overlaps(entry,ray,sampleWidth,F(0));
                if(!any(close))continue;
                for(int i=pack.first;i<pack.last;i++){
                    auto& part=world.parts[i];
                    Part::Sample p{};
                    part.intersect<true>(ray,pixel,terminal,p,origin,bias);
                    p.area=mask(p.area,close);
                    if(any(p.area>.00001f))result.add<true>(p,part,shape,j,i,ray,world.charts.data(),origin);
                }
            }
        }
        if(!result.found)return false;
        if(any(result.bond>pixel*result.t*.388f))
            world.tangent(bin,point(result.t),pixel*result.t,result);
        // Oblique rays fade near the conservative transport limit. The
        // physical attenuation is applied independently per wavelength.
        result.alpha=result.alpha*smooth(Roll::visibleWater,Roll::visibleWater-2.f,result.t-start);
        return any(result.alpha>0.f);
    }
};
}
