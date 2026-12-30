#pragma once
#include "parts.hpp"
#include "fields.hpp"
#include "yearly-rain.hpp"

namespace peri::geo::climate {
// The yearly climate in a coarse table for the sky, the weather and the core: means of rain::yearly() over each cell, a byte each.
struct Planet {
    static constexpr int width=384,height=193,stride=width+1;
    std::vector<uint32_t> grid;
    static float ramp(float x){float q=std::clamp(x,0.f,1.f);return q*q*(3.f-2.f*q);}
    static unsigned byte(double v){return unsigned(255.*std::clamp(v,0.,1.)+.5);}
    IN_FRAME Planet()
#ifdef PART_FRAME
    : grid(stride*height) {
        constexpr double pi=3.14159265358979323846;
        for(int y=0;y<height;y++){
            for(int x=0;x<width;x++){
                rain::Year<double> all{};
                for(int k=0;k<16;k++){
                    const double a=2.*pi*((x+(k%4-1.5)*.25)/width-.5),b=std::clamp(pi*((y+(k/4-1.5)*.25)/(height-1)-.5),-.5*pi,.5*pi);
                    const auto one=rain::yearly(std::sin(a)*std::cos(b),std::sin(b),std::cos(a)*std::cos(b));
                    all.rain+=one.rain;all.evaporation+=one.evaporation;all.warmth+=one.warmth/16.;all.mud+=one.mud/16.;all.cloud+=one.cloud/16.;
                }
                // rain 0.07 is desert and 0.42 closed ground, warmth 0.05 is -21.5 C and 0.99 is 28.7 C, as the rules that read them expect
                grid[y*stride+x]=byte(1.-std::exp(-.83*all.rain/std::max(1.,all.evaporation)))|(byte(.052+.942*(all.warmth+21.5)/50.2)<<8)|(byte(all.mud)<<16)|(byte(all.cloud)<<24);
            }
            grid[y*stride+width]=grid[y*stride];
        }
    }
#else
    ;
#endif

    struct State {float rain,temperature,sediment,convergence;};
    State at(int x,int y,int w,int h)const{
        return at(float(x*width)/w,float(y*(height-1))/(h-1));
    }
    State at(float fx,float fy)const{
        int i=std::min(int(fx),width-1),j=std::min(int(fy),height-2);
        auto lookup=[&](int bit){
            auto line=[&](int row){
                int first=row*stride+i;
                unsigned a=(grid[first]>>bit)&255u,b=(grid[first+1]>>bit)&255u;
                return float(a)+(float(b)-float(a))*(fx-i);
            };
            float a=line(j),b=line(j+1);
            return (a+(b-a)*(fy-j))*(1.f/255.f);
        };
        return {lookup(0),lookup(8),lookup(16),lookup(24)};
    }
    float drought(Vec n)const{
        float fx=width*(.5f+.15915494309f*std::atan2(n.x,n.z));
        float fy=(height-1)*(.5f+.31830988618f*std::atan2(n.y,std::sqrt(n.x*n.x+n.z*n.z)));
        State zone=at(std::clamp(fx,0.f,float(width)),std::clamp(fy,0.f,float(height-1)));
        return ramp((.419f-zone.rain)/.349f)*ramp((zone.temperature-.334f)/.291f);
    }
};
inline const Planet& annual(){
    static const Planet chart;
    return chart;
}
}
