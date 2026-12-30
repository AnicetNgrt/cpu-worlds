#pragma once
// Included by swell.hpp in namespace peri::geo, before swellfield. The sea state comes from a planet-wide solution that knows new land
// (PERI_RANGES) only as open sea. Behind islands, in fjords and on lakes waves have a short way to grow: height follows the square root of
// the free way over water (fetch), averaged over sixteen directions; the open sea counts 300 km. Solved once per land at program start.
namespace newland {
struct Shelter {
    static constexpr int M=128;
    struct Land {const ranges::Range* q;std::vector<float> open;bool walls=false;std::vector<float> flour;};
    std::vector<Land> lands;
};
inline Shelter shelter;      // filled by ranges-life.hpp, once the solver of heights is known
// Share of the open sea's wave height at a direction; exactly 1 away from new land.
inline F openness(V n){
    F all=1.f;
    if(shelter.lands.empty())return all;
    constexpr int lanes=sizeof(F)/sizeof(float);
    for(const auto& l:shelter.lands){
        const auto& q=*l.q;
        F up=n.x*float(q.c[0])+n.y*float(q.c[1])+n.z*float(q.c[2]);
        F u=(n.x*float(q.e[0])+n.y*float(q.e[1])+n.z*float(q.e[2]))*float(1e7),v=(n.x*float(q.f[0])+n.y*float(q.f[1])+n.z*float(q.f[2]))*float(1e7);
        auto in=(up>0.f)&(absF(u)<float(q.half))&(absF(v)<float(q.half));
        if(!any(in))continue;
        for(int k=0;k<lanes;k++){
            if(!(up.v[k]>0.f&&std::abs(u.v[k])<q.half&&std::abs(v.v[k])<q.half))continue;
            const float x=std::clamp(float((u.v[k]/q.half+1.)*.5*Shelter::M-.5),0.f,Shelter::M-1.001f),y=std::clamp(float((v.v[k]/q.half+1.)*.5*Shelter::M-.5),0.f,Shelter::M-1.001f);
            const int i=int(x),j=int(y);const float a=x-i,b=y-j;const float* o=&l.open[size_t(j)*Shelter::M+i];
            all.v[k]*=(o[0]*(1-a)+o[1]*a)*(1-b)+(o[Shelter::M]*(1-a)+o[Shelter::M+1]*a)*b;
        }
    }
    return all;
}
// What the land gives to the water beside it: x flour, y peat, both 0 to 1; z unused.
inline V burden(V n){
    V out(0.f);
    if(shelter.lands.empty())return out;
    constexpr int lanes=sizeof(F)/sizeof(float);
    F shut=1.f-openness(n);
    if(!any(shut>0.f))return out;
    shut=smooth(.12f,.78f,shut);
    for(const auto& l:shelter.lands){
        const auto& q=*l.q;
        F up=n.x*float(q.c[0])+n.y*float(q.c[1])+n.z*float(q.c[2]);
        F u=(n.x*float(q.e[0])+n.y*float(q.e[1])+n.z*float(q.e[2]))*float(1e7),v=(n.x*float(q.f[0])+n.y*float(q.f[1])+n.z*float(q.f[2]))*float(1e7);
        F here=mask(shut,(up>0.f)&(absF(u)<float(q.half))&(absF(v)<float(q.half)));
        if(!l.walls||l.flour.empty()){(l.walls?out.x:out.y)=hi(l.walls?out.x:out.y,here);continue;}
        // Flour comes from ice alone. Water without it is clear and only a little brown from the soil of the woods.
        F milk(0.f);
        for(int k=0;k<lanes;k++){
            if(!(here.v[k]>0.f))continue;
            const float x=std::clamp(float((u.v[k]/q.half+1.)*.5*Shelter::M-.5),0.f,Shelter::M-1.001f),y=std::clamp(float((v.v[k]/q.half+1.)*.5*Shelter::M-.5),0.f,Shelter::M-1.001f);
            const int i=int(x),j=int(y);const float a=x-i,b=y-j;const float* o=&l.flour[size_t(j)*Shelter::M+i];
            milk.v[k]=(o[0]*(1-a)+o[1]*a)*(1-b)+(o[Shelter::M]*(1-a)+o[Shelter::M+1]*a)*b;
        }
        out.x=hi(out.x,here*milk);out.y=hi(out.y,here*(.30f*(1.f-milk)));
    }
    return out;
}
}
