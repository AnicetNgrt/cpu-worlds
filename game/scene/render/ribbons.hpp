#pragma once
// Direct rays have independent projected pupils. In a long grazing
// pressure crossing, grouping neighbouring detector rows can reduce
// the range of shell lengths and wind coordinates inside one vector.
// No arithmetic is moved across the atmospheric transfer.
#if defined(PERI_PACKED_SKY) && defined(__AVX512F__)
namespace peri::pelagic {
struct Ribbons {
    static constexpr int lanes=16,rows=8,columns=4;
    struct Record {
        V direction,color;
        F depth,pixel,celestial,illuminated;
    };
    Record group[columns][rows];
    unsigned ready[columns];
    static bool enabled(){
        static const bool on=[](){
            const char* p="1";
            return p&&p[0]=='1'&&!p[1];
        }();
        return on;
    }
    void begin(){for(auto& mask:ready)mask=0;}
    void push(int dx,int dy,V d,V color,F depth,F pixel,F celestial,F illuminated){
        group[dx/lanes][dy]={d,color,depth,pixel,celestial,illuminated};
        ready[dx/lanes]|=1u<<dy;
    }
    // A pressure chart is selected by the native projected width at
    // shell entry. A mixed packet keeps all of its original neighbours.
    static bool direct(const Weather& air,const Record& r){
        const F t=-dot(air.p,r.direction);
        const V q=air.p+r.direction*t;
        const F r2=dot(q,q);
        const Radial ray(air.R,air.altitude,t);
        const F chord=ray.root(air.outer,r2);
        const F enter=ray.enter(air.outer,chord);
        return !any((chord>0.f)&(t+chord>0.f)&(enter*r.pixel<.0003562f));
    }
    // The projected foot is proportional to the derivative of
    // impact radius for equal horizontal and vertical pixel steps.
    // Quantize only the packing order. Apply transfer on each original
    // direction with its own detector angle and its own foreground.
    static int gradient(const Weather& air,const Camera& c,const Record& r){
        const V foot=air.p-r.direction*dot(air.p,r.direction);
        const float u=dot(foot,V(c.right)).v[8],v=-dot(foot,V(c.up)).v[8];
        float f=std::abs(u)/(std::abs(u)+std::abs(v)+.0001f);
        return (u*v>=0?0:33)+std::clamp(int(f*32+.5f),0,32);
    }
    template<int levels> struct Order {
        __m512i path[66][levels];
        Order(){
            static_assert(sizeof(Record)==sizeof(float)*lanes*10);
            constexpr int pitch=sizeof(Record)/sizeof(float);
            for(int sign=0;sign<66;++sign){
                int a=sign%33;
                int b=(32-a)*(sign>=33?-1:1);
                auto distance=[&](int i){return (i%16)*a+(i/16)*b;};
                alignas(64) int indices[16*levels];
                for(int i=0;i<16*levels;++i)indices[i]=i;
                std::sort(indices,indices+16*levels,[&](int p,int q){
                    if(distance(p)!=distance(q))return distance(p)<distance(q);
                    return p<q;
                });
                for(auto& i:indices)i=(i/16)*pitch+i%16;
                for(int j=0;j<levels;++j)path[sign][j]=_mm512_load_si512(indices+16*j);
            }
        }
    };
    template<int levels> static void ordered(int key,Record* src,const nightglow::Transfer& path,
                                    Beam& beams,const Camera& camera,int x,int y){
        static const Order<levels> order;
        const auto* indices=order.path[key];
        for(int p=0;p<rows;p+=levels){
            Record& base=src[p];
            for(int j=0;j<levels;++j){
                Record a;
                auto idx=indices[j];
                auto get=[&](F& d,F& f){d.v=_mm512_i32gather_ps(idx,&f.v,4);};
                get(a.direction.x,base.direction.x);get(a.direction.y,base.direction.y);get(a.direction.z,base.direction.z);
                get(a.depth,base.depth);get(a.pixel,base.pixel);get(a.celestial,base.celestial);get(a.illuminated,base.illuminated);
                get(a.color.x,base.color.x);get(a.color.y,base.color.y);get(a.color.z,base.color.z);
                apply(a,path,beams,camera,x,y+p);
                auto put=[&](F& d,F& f){_mm512_i32scatter_ps(&d.v,idx,f.v,4);};
                put(base.color.x,a.color.x);put(base.color.y,a.color.y);put(base.color.z,a.color.z);
            }
        }
    }
    static __attribute__((noinline)) void apply(Record& r,const nightglow::Transfer& path,
                         Beam& beams,const Camera& camera,int x,int y){
        path.apply(r.direction,r.depth,r.pixel,r.color,r.celestial,&beams,&camera,x,y,r.illuminated);
    }
    template<int n> static void tile(Record* src,const nightglow::Transfer& path,Beam& beams,
                                    const Camera& camera,int x,int y){
        constexpr int width=lanes/n;
        for(int top=0;top<rows;top+=n){
            for(int left=0;left<lanes;left+=width){
                Record a;
                for(int j=0;j<n;++j){
                    Record& s=src[top+j];
                    auto get=[&](F& d,F& f){std::memcpy(&d.v[j*width],&f.v[left],width*sizeof(float));};
                    get(a.direction.x,s.direction.x);get(a.direction.y,s.direction.y);get(a.direction.z,s.direction.z);
                    get(a.depth,s.depth);get(a.pixel,s.pixel);get(a.celestial,s.celestial);get(a.illuminated,s.illuminated);
                    get(a.color.x,s.color.x);get(a.color.y,s.color.y);get(a.color.z,s.color.z);
                }
                apply(a,path,beams,camera,x,y+top);
                for(int j=0;j<n;++j){
                    Record& s=src[top+j];
                    auto put=[&](F& d,F& f){std::memcpy(&d.v[left],&f.v[j*width],width*sizeof(float));};
                    put(s.color.x,a.color.x);put(s.color.y,a.color.y);put(s.color.z,a.color.z);
                }
            }
        }
    }
    __attribute__((noinline)) void finish(const Weather& air,float energy,Beam& beams,
                            const Camera& camera,int start,int band,uint8_t* rgb,int stride,const meter::Iris& iris){
        ephemeris::Scope scope(0,camera.preciseTime());
        const nightglow::Transfer path{air,energy};
        for(int i=0;i<columns;i++){
            const unsigned flags=ready[i];
            if(!flags)continue;
            Record* src=group[i];
            const int x=start+i*lanes;
            int key=flags==255u?gradient(air,camera,src[4]):0;
            int slope=key%33;
            int n=slope<3?1:slope<6?2:slope<13?4:8;
            if(n>1)for(int j=0;j<rows;++j){
                if(!direct(air,src[j])){n=1;break;}
            }
            if(n==8&&slope>21)tile<8>(src,path,beams,camera,x,band);
            else if(n==8)ordered<8>(key,src,path,beams,camera,x,band);
            else if(n==4)ordered<4>(key,src,path,beams,camera,x,band);
            else if(n==2)ordered<2>(key,src,path,beams,camera,x,band);
            for(int j=0;j<rows;++j)if(flags&(1u<<j)){
                if(n==1)apply(src[j],path,beams,camera,x,band+j);
                iris.capture(rgb+(j*stride+i*lanes)*3,src[j].color,x,band+j,std::min(lanes,camera.w-x));
            }
        }
    }
};
}
#endif
