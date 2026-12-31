#pragma once
#include "voxel.hpp"
// Angular integral over the same moving columns for rough ice and snow.
// Each strip is long compared with the angular field of a surface site.
// Integrating H/(H*H + x*x + s*s)^(3/2) along s gives 2H/(H*H+x*x).
// We retain the near-arc direction for orientation and specular response.
namespace peri::polarLight {
inline bool active(){
    const auto& f=atmosphere::fields[0];
    return f.valid()&&f.current.size()>=atmosphere::boreal;
}
struct Strip {
    static constexpr int W=256,stride=W+1,N=stride*6;
    static constexpr auto ring=atmosphere::oval;
    uint32_t data[4*N];
    uint32_t stamp=0;
    float phase=-1;
    struct Site {
        float x,g,r,b;
        Site operator+(Site t)const{return {x+t.x,g+t.g,r+t.r,b+t.b};}
        Site operator*(float v)const{return {x*v,g*v,r*v,b*v};}
    };
    void build(const atmosphere::Field& f,float t){
        stamp=f.active;phase=t;
        auto get=[](const uint32_t* p){
            auto a=p[0],b=p[ring.plane()];
            auto square=[](float x){return x*x;};
            float width=float((a>>16)&255)*(.024f/255.f);
            return Site{float(a&65535)*(1.024f/65535.f)-.512f,
                        width*64.f*square(float(b&255)/255.f),width*64.f*square(float((b>>8)&255)/255.f),
                        width*48.f*square(float((b>>16)&255)/255.f)};
        };
        auto store=[](uint32_t& v,float u){std::memcpy(&v,&u,4);};
        for(int j=0;j<6;j++){
            Site tmp[W];
            for(int i=0;i<W;++i){
                Site sum{};
                for(int k=0;k<8;k++){
                    int cell=ring.offset+j*ring.stride()+((8*i+k-4)&(ring.w-1));
                    auto a=get(f.current.data()+cell);
                    if(t<1)a=a*t+get(f.past.data()+cell)*(1-t);
                    sum=sum+a;
                }
                tmp[i]=sum*.125f;
            }
            for(int i=0;i<=W;i++){
                Site q=tmp[i&(W-1)]*.47f+(tmp[(i-1)&(W-1)]+tmp[(i+1)&(W-1)])*.211f+
                       (tmp[(i-2)&(W-1)]+tmp[(i+2)&(W-1)])*.054f;
                int at=j*stride+i;
                store(data[at],q.x);
                store(data[N+at],q.g);
                store(data[N*2+at],q.r);
                store(data[N*3+at],q.b);
            }
        }
    }
    static const Strip& get(float time){
        const auto& f=atmosphere::fields[0];
        float t=f.past.size()>=atmosphere::boreal?f.fraction(time):1;
        static thread_local Strip warm;
        if(warm.stamp!=f.active||warm.phase!=t)warm.build(f,t);
        return warm;
    }
};
inline V pole(){return V(-.339191011f,-.80499817f,-.486751895f);}
inline V down(V n,V face,V out,F height,F gloss,float time){
    V axis=pole();
    F north=dot(n,axis);
    F y=absF(north);
    F coordinate=(.91636273f-y)*(11.00741f/.400349033f);
    F gate=smooth(2.08f,1.38f,absF(coordinate));
    V star=ephemeris::enabled()?lightVector(ephemeris::at(4,time).key):key();
    gate=gate*(1.f-smooth(-.12f,.12f,dot(n,star)));      // daylight on the ground drowns it
    if(!any(gate>0))return V(0);
    V east=norm(cross(axis,star));
    V noon=cross(east,axis);
    V normal=n*y-sel(north>0,axis,-axis);
    normal=normal*(1/sqrtF(hi(.000001f,dot(normal,normal))));
    F angle=frac(met::angle(dot(n,east),dot(n,noon))*.15915494309f)*Strip::W;
    F i=lo(Strip::W-1,floorF(angle)),u=angle-i;
    I base=toI(i+sel(north>0,0,float(3*Strip::stride)));
    const auto& table=Strip::get(time);
    F h=hi(.055f,.129f-height);
    F elevation=dot(n,face),meridian=dot(normal,face);
    F reflectUp=dot(n,out),reflectAcross=dot(normal,out);
    V flux(0);
    for(int j=0;j<3;j++){
        auto read=[&](int k){
            auto ptr=table.data+j*Strip::stride+k*Strip::N;
            auto at=[&](int offset){auto q=met::word(ptr+offset,base);F v;std::memcpy(&v,&q,sizeof(q));return v;};
            return mix(at(0),at(1),u);
        };
        F dist=read(0)+.0267f-coordinate;
        F a=hi(0,h-sq(dist)*.0454f);
        F radius=1/sqrtF(sq(h)+sq(dist));
        F dotLight=hi(0,(a*elevation+dist*meridian)*radius);
        F angle=sat((reflectUp*a+reflectAcross*dist)*radius);
        F shine=gloss*pow16(angle);
        F energy=radius*(dotLight+shine*1.76f);
        F green=read(1)*.172f;
        F blue=read(3)*.108f;
        F red=read(2)*.034f;
        flux=flux+V(.041f*green+red+.33f*blue,green+.039f*red,.21f*green+.89f*blue+.56f*red)*energy;
    }
    return flux*gate;
}
}
