#pragma once
#include "fauna-reserve.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>

// Generated conservatively from the published places manifest. Each place
// is a body-fixed spherical exclusion until an exact build mask is supplied.
// Source SHA-256 085e07094fd098ca55bb2affb58c25c3fc2d40bb94a610bb844fcd78df92fa39
namespace peri::fauna::space {
struct Exclusion {
    const char* name;
    int body;
    D centre;
    double radius;
};
inline constexpr Exclusion catalog[]={
    {"gorge",0,{-7988014.9809999997,296439.97399999999,6025570.1890000002},6000},
    {"harbour",0,{5080589.9160000002,8274255.4110000003,-2426115.1310000001},3000},
    {"pass-city",0,{-8058670.1289999997,231692.899,5936829.6979999999},5000},
    {"river-plain",0,{9222805.3570000008,924130.97199999995,-3775205.4920000001},7000},
    {"shipstreet",0,{-7995176.,302923.9,6016736.2},300},
    {"hamlet",0,{-7994734.1600000001,303385.18199999997,6017372.8700000001},300},
    {"harbour-ship",0,{-8012641.574,247091.16099999999,6157512.8619999997},60000},
    {"ocean-capital",0,{5623349.4100000001,6091961.8609999996,-5623349.4100000001},200000},
    {"moon-capital",2,{-810382.30700000003,-877914.16599999997,810382.30700000003},30000},
    {"ark",0,{-9763327.4670000002,-465335.88699999999,2161159.4399999999},30000},
    {"lava-bridge",3,{12968018.310000001,1412132.6200000001,-5100045.4000000004},1500},
    {"bow",3,{-12606493.02,-3423700.3799999999,5055619.8899999997},1500},
    {"cliff-city",3,{10495454.369999999,-9273787.9100000001,308635.53999999998},1500},
    {"cave-foundry",3,{47241.879999999997,-10918947.18,-8777569.2799999993},1500},
    {"sledge-town",4,{5392347.0099999998,8406823.1999999993,4626678.2699999996},1000},
    {"rock-island",4,{1454241.5,8860716.9800000004,6367262.9500000002},1500},
    {"elevator-ring",0,{10569849.25,11435496.282,-10615009.278999999},60000},
    {"pass-town",0,{-7769280.6809999999,6012417.335,-1919916.216},1500},
    {"garden-town",0,{346536.48300000001,4589433.3430000003,-8889210.1449999996},1500},
    {"cloud-ring",1,{-7040805.8629999999,3763951.625,-14005341.345000001},6000},
    {"cloud-mast",1,{-7039670.3269999996,3763344.577,-14003082.573000001},6000},
    {"wheel",1,{-9527416.693,1848609.1869999999,-22059378.901000001},4000},
    {"ring-yard",1,{-9528523.4140000008,1852274.5859999999,-22058636.295000002},1500},
    {"boulder-village",1,{-9528547.1359999999,1852279.1980000001,-22058691.213},800},
    {"hot-quay",0,{-574722.84299999999,3612401.3100000001,-9315374.8819999993},500},
    {"warm-beach",0,{4351109.8760000002,8818142.7990000006,-1861225.186},500},
    {"lagoon",0,{-7462379.4859999996,-830282.59199999995,6617937.4790000003},500},
    {"steep-shore",0,{9519679.1089999992,-1285021.548,-2807202.8879999998},500},
};
struct Reserves {
    Exclusion list[sizeof(catalog)/sizeof(*catalog)];
    int count=0;
    Reserves(){
        const char* active="1";
        if(!active||std::strcmp(active,"1"))return;
        const char* index=std::getenv("PERI_CIV_PLACES");
        FILE* file=index&&*index?std::fopen(index,"r"):nullptr;
        bool found[sizeof(catalog)/sizeof(*catalog)]{};
        bool unknown=!file;
        if(file){
            char line[1024],name[96];
            while(std::fgets(line,sizeof(line),file)){
                if(std::sscanf(line," place %95s",name)!=1)continue;
                bool known=false;
                for(size_t i=0;i<sizeof(catalog)/sizeof(*catalog);++i){
                    if(!std::strcmp(name,catalog[i].name)){found[i]=true;known=true;break;}
                }
                unknown=unknown||!known;
            }
            unknown=unknown||std::ferror(file);
            std::fclose(file);
        }
        for(size_t i=0;i<sizeof(catalog)/sizeof(*catalog);++i)
            if(unknown||found[i])list[count++]=catalog[i];
    }
    bool built(int body,D anchor,double excursion)const{
        for(int i=0;i<count;++i){
            const auto& e=list[i];
            if(body!=e.body)continue;
            double radius=e.radius+excursion;
            if((e.centre-anchor).sq()<=radius*radius)return true;
        }
        return false;
    }
};
inline bool built(int body,D anchor,double excursion){
    static const Reserves protection;
    return protection.built(body,anchor,excursion);
}
}
