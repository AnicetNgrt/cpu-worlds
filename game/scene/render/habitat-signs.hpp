#pragma once
#include "habitat-craft.hpp"
namespace peri::metropolis {
// Painted and backlit boarding signs. The dimensions are in the same frame
// as doors, glass and people, down to individual LED apertures.
enum Legend:int {
    quay,departures,arrivals,exchange,market,forge,clinic,tramway,platformA,
    platformB,lift,gate01,gate02,gate03,gate04,linesNorth,linesSouth,assist,
    service,customs,exit,transit,freight,lowRail,hall,coffee,entry,storage,
    havenReach,harborFish,harborTrain,pelagos,marina,cityExchange,mill,brickworks,silk,
    shipping,yards,ramp,moor,upperYard,seaside,coaster,fishbar,pharmacy,wing,petrol,tea,
    pharmacyWalk,porter,atlas,museum,inn,glassware,grove,peak,garden,coastRoad,routeEast,routeWest,
    ravelYard,locks,polarLab,oreRail,blastDoor,pump,turbine,factoryWest,quarters,stores,
    sunFarm,clasp,cutter,lantern,drillA,drillB,redRock,greenRoom,habNorth,habSouth,groundControl,airPort,
    blueCup,brassKettle,cafeMira,freshFruit,dailyGoods,gearHouse,latheShop,parcelHall,
    tideSurvey,northStar,manorLodge,rigging,toolHire,suitKits,airFilters,airFill,coolantBay,
    promenade,concourse,waitRoom,tickets,utility
};
inline constexpr const char* text[]={
    "SOLENNE QUAY","DEPARTURES","ARRIVALS","EXCHANGE","MARKET","BLUE FURNACE","CLINIC","TRAM",
    "A 01","B 02","LIFT","GATE 01","GATE 02","GATE 03","GATE 04","01  NORTH","02  SOUTH","SERVICE DESK",
    "CREW ONLY","CUSTOMS","EXIT","TRANSFER","CARGO","SHUTTLE","TRANSIT HALL","CAFE","BOARDING","FREIGHT",
    "HAVEN REACH","FISH MARKET","OCEAN TRAM","PELAGOS","MARINA","SALT EXCHANGE","TIDEMILL",
    "CLAY WORKS","CLOTH MERCHANTS","COAST FREIGHT","SHIP YARDS","BOARD HERE","PORT AUTHORITY",
    "PIER OFFICE","MARINE TRADE","SEA SHUTTLE","SALT AND COD","DISPENSARY","AIR TERMINAL",
    "FERRY SERVICE","TEA ROOM","APOTHECARY","HARBOUR HOTEL","CHARTS","THE MUSEUM",
    "THE OLD PIER","GLASS WORKS","OAK LANE","UPPER TOWN","GARDEN","THE STRAND","02  INLET","01  BASIN",
    "RAVEL","AIR LOCK","CORE LAB","ORE LINE","BLAST GATE","PUMP","TURBINE 01","WEST WORKS",
    "QUARTERS","STORES","SOLAR FIELD","PRESSURE","CUTTER 04","LANTERN","DRILL 01","DRILL 02",
    "RAVEL MINE","NURSERY","NORTH HAB","SOUTH HAB","CONTROL","SPACEPORT",
    "BLUE CUP","BRASS KETTLE","CAFE MIRA","FRESH FRUIT","DAILY GOODS","GEAR HOUSE","LATHE SHOP",
    "PARCEL HALL","TIDE SURVEY","NORTH STAR","MANOR LODGE",
    "RIGGING","TOOL HIRE","SUIT KITS","FILTERS","AIR FILL","COOLANT",
    "PROMENADE","CONCOURSE","WAITING ROOM","TICKETS","MAINTENANCE"
};
// Include the left bearing and right margin. Pack each complete
// inscription once. Long names fit their own band without wrapping
// through the next row of a fixed-width distance atlas.
inline constexpr int labelAdvance(const char* label){
    int total=5;
    for(;*label;++label)total+=(*label==' '||*label=='I')?5:12;
    return total;
}
struct Signs {
    // The light sampler and the visible lettering decode the same
    // spectrum. Tristimulus intensities are linear, peak channel 1.
    static bool tenant(float origin){
        return origin>=4194304.f&&origin<4718592.f&&(unsigned(origin)&256u);
    }
    inline static constexpr float red[8]={1.f,.31f,.483f,1.f,1.f,.689f,1.f,.445f};
    inline static constexpr float green[8]={.497f,1.f,1.f,.681f,.389f,.797f,.729f,.863f};
    inline static constexpr float blue[8]={.164f,.673f,.943f,.196f,.159f,1.f,.371f,1.f};
    static colonies::Pt shopTint(float origin){
        unsigned kind=(unsigned(origin)>>9)&7u;
        return {red[kind],green[kind],blue[kind]};
    }
    // Metre-space signs use distances to the original centre lines. All
    // lettering follows the same cap height, advance rules and stroke weight.
    static constexpr int pitch=3,height=22*pitch;
    static constexpr int width=[](){
        int span=0;
        for(auto label:text)span+=labelAdvance(label);
        return span*pitch;
    }();
    static_assert(width*height<16777216);
    static constexpr int count=sizeof(text)/sizeof(text[0]);
    std::array<float,width*height> pixels{};
    std::array<float,count> lengths{},starts{};
    Signs(){
        static constexpr const char* paths[]={
            /* A */ "0c408c 2979",
            /* B */ "0c0050718384655606 5677898a7b5c0c",
            /* C */ "8271603011020a1b3c6c7b8a",
            /* D */ "0c0040617284897a6b4c0c",
            /* E */ "80000c8c 0666",
            /* F */ "80000c 0666",
            /* G */ "8271603011020a1b3c6c7b8a8656",
            /* H */ "000c 808c 0686",
            /* I */ "404c",
            /* J */ "20808a7b5c2c1b09",
            /* K */ "000c 8008 368c",
            /* L */ "000c8c",
            /* M */ "0c0048808c",
            /* N */ "0c008c80",
            /* O */ "306071828a7b6c3c1b09031130",
            /* P */ "0c0050718284655707",
            /* Q */ "306071828a7b6c3c1b09031130 589d",
            /* R */ "0c0050718284755707 478c",
            /* S */ "8271503011020415266778898a7b5c2c1b0a",
            /* T */ "0080 404c",
            /* U */ "00091b3c5c7b8980",
            /* V */ "004c80",
            /* W */ "002c456c80",
            /* X */ "008c 800c",
            /* Y */ "004680 464c",
            /* Z */ "00800c8c",
            "305071828a7b5c3c1b09031130 2666",
            "13404c 1c7c",
            "02113060718284750c8c",
            "02113060718284755636 5677898a7b6c3c1b0a",
            "6c600989",
            "8000053575898a7b5c2c1b0a",
            "8271503011020a1b3c5c7b8a8865351708",
            "00802c",
            "36150402113050718284755636 36170a1b3c5c7b8a7756",
            "0a1b3c5c7b8a827150301102041536567585"
        };
        auto digit=[](char c){return c<='9'?c-'0':10+c-'a';};
        pixels.fill(4.f);
        int band=0;
        for(int i=0;i<count;i++){
            int u=4;
            for(const char* p=text[i];*p;p++){
                if(*p==' '){u+=5;continue;}
                bool narrow=*p=='I';
                int k=*p>='A'?*p-'A':26+*p-'0';
                const char* src=paths[k];
                float ax=0,ay=0;
                bool trace=false;
                for(;*src;){
                    if(*src==' '){trace=false;src++;continue;}
                    float bx=u+digit(*src++)-(narrow?4:0),by=4.5f+digit(*src++);
                    if(trace){
                        float dx=bx-ax,dy=by-ay;
                        float inv=1.f/std::max(.01f,dx*dx+dy*dy);
                        float weight=std::abs(dx)>std::abs(dy)?.793f:.895f;
                        int lo=int(pitch*(std::min(ax,bx)-2.5f));
                        int hi=int(pitch*(std::max(ax,bx)+2.5f))+1;
                        int top=int(pitch*(std::min(ay,by)-2.5f));
                        int end=int(pitch*(std::max(ay,by)+2.5f))+1;
                        for(int y=top;y<end;y++)for(int x=lo;x<hi;x++){
                            float ex=(x+.5f)/pitch-ax,ey=(y+.5f)/pitch-ay;
                            float q=std::clamp(inv*(ex*dx+ey*dy),0.f,1.f);
                            ex-=q*dx;ey-=q*dy;
                            float distance=std::sqrt(ex*ex+ey*ey)-weight;
                            auto& field=pixels[y*width+band+x];
                            field=std::min(field,distance);
                        }
                    }
                    ax=bx;ay=by;trace=true;
                }
                u+=narrow?5:12;
            }
            lengths[i]=float(u+1);
            starts[i]=float(band);
            band+=(u+1)*pitch;
        }
    }
    static F fetch(const float* ptr,I at){
#ifdef __AVX512F__
        return F(_mm512_i32gather_ps(at,ptr,4));
#else
        return F(_mm512_i32gather_ps(ptr,at,4));
#endif
    }
    static F tap(F id,F u,F v,F fw){
        static const Signs signs;
        id=lo(count-1,hi(0,id));
        F len=fetch(signs.lengths.data(),toI(id));
        F start=fetch(signs.starts.data(),toI(id));
        F x=lo(len*pitch-2,hi(0,(len*(.5f+.5f*u))*pitch-.5f));
        F y=lo(height-2,hi(0,(10.5f-10.5f*v)*pitch-.5f));
        F i=floorF(x),j=floorF(y);
        I address=toI(j*width+i+start);
        const float* p=signs.pixels.data();
        F a=mix(fetch(p,address),fetch(p+1,address),x-i);
        F b=mix(fetch(p+width,address),fetch(p+1+width,address),x-i);
        F distance=mix(a,b,y-j);
        F core=sat(.5f-distance/hi(.091f,fw*2.03f));
        return mix(core,.183f,smooth(1.047f,3.8f,fw));
    }
};
}
