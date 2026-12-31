#pragma once
// Inside peri. The air of Vesper is solved in cells of longitude and latitude. They shrink to slivers at the poles, and what differs from sliver to sliver shows as rays from afar.
// So each new state is evened out once, before the first tile of a picture: every row over the length of a cell at the equator.
namespace poles {
// `cells`: how many cells at the equator. The bits in `kept` stay as they are. A channel is the bits between two entries of `bit`.
template<int channels> inline void even(const uint32_t* from,uint32_t* to,const atmosphere::Shape& s,bool centred,float cells,uint32_t kept,const int (&bit)[channels]){
    const int w=s.w,h=s.h;
    #pragma omp parallel for schedule(static)
    for(int z=0;z<s.d;z++){
        std::vector<float> all(size_t(w)*h*(channels-1)),sum(size_t(w)+1),line(w);
        for(int c=0;c+1<channels;c++){
            float* a=all.data()+size_t(w)*h*c;const uint32_t mask=uint32_t((uint64_t(1)<<(bit[c+1]-bit[c]))-1);
            for(int j=0;j<h;j++)for(int i=0;i<w;i++)a[j*w+i]=float((from[z*s.plane()+j*s.stride()+i]>>bit[c])&mask);
            if(cells>1.f)for(int turn=0;turn<3;turn++){
                std::copy_n(a,w,line.data());
                for(int j=0;j<h;j++)for(int i=0;i<w;i++){const float own=a[j*w+i];a[j*w+i]=.25f*line[i]+.5f*own+.25f*a[std::min(j+1,h-1)*w+i];line[i]=own;}
            }
            for(int j=0;j<h;j++){
                const float lat=3.14159265f*((centred?(j+.5f)/h:float(j)/(h-1))-.5f),wide=std::min(float(w),cells/std::max(1.e-3f,std::cos(lat)));
                if(wide<1.05f)continue;
                float* row=a+j*w;
                for(int turn=0;turn<2;turn++){
                    sum[0]=0;for(int i=0;i<w;i++)sum[i+1]=sum[i]+row[i];
                    const auto until=[&](float x){const float round=std::floor(x/w);x-=round*w;const int i=std::min(w-1,int(x));return round*sum[w]+sum[i]+(x-i)*row[i];};
                    for(int i=0;i<w;i++)line[i]=(until(i+.5f+.5f*wide)-until(i+.5f-.5f*wide))/wide;
                    std::copy_n(line.data(),w,row);
                }
            }
        }
        for(int j=0;j<h;j++)for(int i=0;i<=w;i++){
            const size_t at=z*s.plane()+j*s.stride()+i;uint32_t v=0;for(int c=0;c+1<channels;c++)v|=uint32_t(all[size_t(w)*h*c+j*w+i%w]+.5f)<<bit[c];
            to[at]=(from[at]&kept)|v;
        }
    }
}
// Clouds, the moisture of the wind and the volcanic sheet. The sheet's cells also open one by one, so its heat spreads to the neighbours: see volcanism::wide.
inline void clouds(std::vector<uint32_t>& air,std::vector<uint32_t>& sheet){
    using namespace atmosphere;
    static constexpr int cloud[]={0,8,16,22,27,32},moist[]={24,32},heat[]={0,8,16,24,32};
    if(air.empty()){sheet.clear();return;}
    even(air.data()+basalt.offset,air.data()+basalt.offset,basalt,false,1.f,0u,cloud);
    if(air.size()>=gusted){auto* wind=air.data()+windPlane(3);even(wind,wind,Shape{sea.w,sea.h,1,0,0,1},false,1.f,0xffffffu,moist);}
    sheet.resize(air.size()>=molten?basaltFlow.size():0);
    if(!sheet.empty())even(air.data()+basaltFlow.offset,sheet.data(),basaltFlow,true,3.f,0u,heat);
}
// The fronts: the moisture of the wide circulation, and the edges made from it.
inline void fronts(synoptic::Field& f){
    static constexpr int moist[]={0,8,16,24,32};
    auto* air=f.raw.data()+3*synoptic::cells;
    even(air,air,atmosphere::Shape{int(synoptic::width),int(synoptic::height),1,0,0,1},false,4.f,0u,moist);
    if(f.edges.size()<3*synoptic::cells)return;
    auto node=[&](unsigned i){const uint32_t v=air[i];return std::array<float,4>{float(v&255u),float((v>>8)&255u),nimbus::droplets.q[(v>>16)&255u],nimbus::droplets.q[v>>24]};};
    #pragma omp parallel for schedule(static)
    for(unsigned i=0;i<synoptic::cells-1;i++){const auto a=node(i),b=node(i+1);f.edges[2*synoptic::cells+i]={a[0],a[1],a[2],a[3],b[0]-a[0],b[1]-a[1],b[2]-a[2],b[3]-a[3]};}
}
inline void settle(){
    static uint64_t seen=0;static unsigned front=0;
    auto& f=atmosphere::fields[0];auto& wide=volcanism::wide;
    // The same version can come again, fresh from its file, and the buffers go round: only the count of arrivals tells what is new.
    if(f.valid()&&f.arrivals!=seen){
        // The state before is the one evened out last time, unless some came in between or it had no volcanic sheet.
        if(!f.past.empty()&&f.arrivals==seen+1&&wide.current.empty()==(f.past.size()<atmosphere::molten)){wide.past.swap(wide.current);f.column.swap(f.pastColumn);}
        else{clouds(f.past,wide.past);if(!f.past.empty()){f.past.swap(f.current);f.columnDepth();f.past.swap(f.current);}}
        clouds(f.current,wide.current);f.columnDepth();
        seen=f.arrivals;
    }
    auto& c=synoptic::circulation;unsigned newest=front;
    for(auto* q:{&c.past,&c.current})if(q->header.sequence&&q->provenance>front){fronts(*q);newest=std::max(newest,q->provenance);}
    front=newest;
}
}
