#pragma once
#include "fields.hpp"

namespace peri::geo::climate {
// Annual means on a spherical finite-volume grid. All longitudes are
// periodic. Height here is an area average of the collision terrain.
// Individual shores and mountain slopes still come from the ray hit.
struct Planet {
    static constexpr int width=384,height=193,stride=width+1,count=width*height;
    std::vector<uint32_t> grid;
    struct Parcel {
        float elevation,land,temp,humidity,polar,tropic,shower,dry;
        int upstreamX,upstreamY,drain;
        float east,north,rate,capacity,recharge,flow;
        float rain,wet,cloud;
    };
    static int cell(int x,int y){
        int j=std::clamp(y,0,height-1);
        return j*width+(x<0?x+width:x>=width?x-width:x);
    }
    static float clamp(float x){return std::clamp(x,0.f,1.f);}
    static float ramp(float x){float q=clamp(x);return q*q*(3.f-2.f*q);}
    static unsigned byte(float v){return unsigned(255.f*clamp(v)+.5f);}
    static double elevation(double x,double y,double z){
        constexpr double r=planets[0][0]*1.e6;
        double h=planets[0][1]-planets[0][2],plate=0,previous=0;
        for(int k=0;k<2;k++){
            Stratum field;
            previous=field.setup(0,k,r*x,r*y,r*z,previous,{});
            h+=amplitude(0,k)*previous;
            plate+=previous*basinWeight[k];
        }
        for(int k=2;k<octaves;k++){
            h+=spectra[0][k].mean*amplitude(0,k);
            if(k<4)plate+=spectra[0][k].mean*basinWeight[k];
        }
        double folded=0.;
        for(int k=3;k<=(plates::pelagos().bed?8:6);k++)folded+=spectra[0][k].mean*amplitude(0,k);
        h+=lithosphere::adjust(r*x,r*y,r*z,folded);
        double b=std::clamp((plate-basinEdge)/basinRange,0.,1.);
        return h+basinDepth*(b*b*(3.-2.*b)-1.)+terrane::height(r*x,r*y,r*z,plate);
    }
    Planet() : grid(stride*height) {
        constexpr double pi=3.14159265358979323846;
        double sn[width],cs[width];
        for(int x=0;x<width;x++){
            double a=pi*(2.*x/width-1.);
            sn[x]=std::sin(a);cs[x]=std::cos(a);
        }
        std::vector<Parcel> parcels(count);
        std::vector<float> now(count),next(count);
        for(int y=0;y<height;y++){
            double a=pi*(double(y)/(height-1)-.5);
            double sy=std::sin(a),c=std::cos(a);
            for(int x=0;x<width;x++){
                int i=y*width+x;
                auto& p=parcels[i];
                double nx=sn[x]*c,nz=cs[x]*c;
                float z=float(elevation(nx,sy,nz)*.001);
                p.elevation=z;p.land=ramp(.5f+.31f*z);
                float heat=clamp(float(.994-.942*sy*sy+.046*nx-.041*nz));
                p.temp=heat;
                // The convergence line bends across the two hemispheres.
                // Dry subsiding air gives way to moist mid-latitude fronts.
                float lat=float(sy+.074*nx-.053*nz+.147*nx*nz+.068*sy*(nx*nx-nz*nz));
                float la=std::abs(lat);
                p.tropic=ramp((.346f-la)*3.73f);
                p.dry=ramp(1.29f-std::abs(la-.456f)*5.31f);
                p.shower=ramp(1.16f-std::abs(la-.759f)*4.91f);
                p.polar=ramp((la-.833f)*6.f);
                float east=.617f*(2*ramp((la-.407f)*4.4f)-1)-.97f*p.polar;
                float north=(lat<0?-1.f:1.f)*(.493f*ramp((la-.293f)*3.86f)
                                 -.268f*ramp(la*8.f)-.514f*ramp((la-.721f)*5.41f));
                north+=float(c*(.198*sn[x]*cs[x]+.113*nz+.134*nx*sy));
                east+=float(.139*nz-.141*nx*sy);
                p.upstreamX=cell(x+(east>0?-1:1),y);
                p.upstreamY=cell(x,y+(north>0?-1:1));
                float speed=std::max(1.f,(std::abs(east)+std::abs(north))/.943f);
                p.east=std::abs(east)/speed;p.north=std::abs(north)/speed;
                now[i]=(.873f-.446f*p.land)*(.32f+.68f*heat);
            }
        }
        for(int i=0;i<count;i++){
            auto& p=parcels[i];
            float h=std::max(0.f,p.elevation);
            float lift=p.east*(h-std::max(0.f,parcels[p.upstreamX].elevation))+
                       p.north*(h-std::max(0.f,parcels[p.upstreamY].elevation));
            p.rate=.018f+.165f*p.tropic+.112f*p.shower+.37f*clamp(2.4f*lift);
            p.capacity=(.268f+.789f*p.temp)/(1.f+.251f*h);
            p.recharge=(1-p.land)*(.197f+.165f*p.temp)+.013f*p.land;
            p.humidity=(.389f+.611f*p.temp)*(1-.19f*p.dry);
        }
        // Advect vapour, remove condensed water, then replenish from
        // open seas. Jacobi steps give a deterministic order at all seams.
        for(int step=0;step<24;step++){
            for(int i=0;i<count;i++){
                auto& p=parcels[i];
                float q=now[i]+p.east*(now[p.upstreamX]-now[i])+p.north*(now[p.upstreamY]-now[i]);
                float rain=p.rate*q+.49f*std::max(0.f,q-p.capacity);
                float remaining=q-rain-.072f*p.dry*q;
                next[i]=remaining+p.recharge*(p.humidity-remaining);
                if(step==23)p.rain=rain;
            }
            now.swap(next);
        }
        // Overland flow follows the steepest of eight downslope links.
        // Fine river locations remain in the metre-scale watershed solve.
        for(int y=0;y<height;y++)for(int x=0;x<width;x++){
            int i=y*width+x;auto& p=parcels[i];
            float moisture=.419f*now[i]+.671f*std::sqrt(8.7f*p.rain)+.227f*p.tropic+
                           .174f*p.shower-.303f*p.dry-.074f;
            p.wet=clamp(moisture*(1.223f-.245f*p.temp));
            p.cloud=clamp(.24f*now[i]+.521f*std::sqrt(8.1f*p.rain)+.236f*p.shower+.13f*p.tropic);
            float best=.0f;p.drain=-1;
            if(p.elevation>0){
                for(int u=-1;u<=1;u++)for(int v=-1;v<=1;v++)if(u||v){
                    int j=cell(x+u,y+v);
                    float slope=(p.elevation-parcels[j].elevation)*(u&&v?.70710678f:1.f);
                    if(slope>best){best=slope;p.drain=j;}
                }
            }
            now[i]=p.flow=p.rain*p.land*(.32f+clamp(1.63f*best));
        }
        for(int step=0;step<9;step++){
            for(int i=0;i<count;i++)next[i]=parcels[i].flow;
            for(int i=0;i<count;i++){
                int j=parcels[i].drain;
                if(j>=0)next[j]+=.742f*now[i];
            }
            now.swap(next);
        }
        // Spread suspended load into coastal and upwelling currents.
        for(int i=0;i<count;i++){
            auto& p=parcels[i];p.flow=now[i]=clamp(4.29f*now[i]+.14f*p.shower+.064f*p.tropic);
        }
        for(int step=0;step<7;step++){
            for(int i=0;i<count;i++){
                auto& p=parcels[i];
                float plume=.53f*now[p.upstreamX]+.27f*now[p.upstreamY]+.2f*now[i];
                next[i]=std::max(p.flow,.76f*plume);
            }
            now.swap(next);
        }
        for(int y=0;y<height;y++){
            for(int x=0;x<width;x++){
                int i=y*width+x;auto& p=parcels[i];
                grid[y*stride+x]=byte(p.wet)|(byte(p.temp)<<8)|(byte(now[i])<<16)|(byte(p.cloud)<<24);
            }
            grid[y*stride+width]=grid[y*stride];
        }
    }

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
