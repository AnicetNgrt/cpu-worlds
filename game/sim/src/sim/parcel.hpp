// Two staggered material coordinates advected by the same velocity as the
// Jovian tracer layer. They carry an inverse deformation in world axes,
// in metres. Resetting one when its weight is zero caps accumulated shear.
// The renderer can query both at any position in the pressure column.
struct MaterialFlow {
    static constexpr int w=512,h=256,n=w*h;
    static constexpr int cycle=8;
    struct Pair {Vec a,b;};
    static_assert(sizeof(Pair)==24);
    std::vector<Pair> state,next;
    std::vector<Vec> radial,east,north;
    int tick=0;
    explicit MaterialFlow(const Jets& jets):state(n),next(n),radial(n),east(n),north(n){
        static_assert(w==Jets::w&&h==Jets::h&&w*4==Filaments::w);
        for(int j=0;j<h;++j){
            float phi=((j+.5f)*pi/h-pi*.5f),c=cosf(phi),s=sinf(phi);
            for(int i=0;i<w;++i){
                float angle=i*(2*pi/w)-pi;
                int z=j*w+i;
                Vec base=jets.east*sinf(angle)+jets.zero*cosf(angle);
                east[z]=jets.east*cosf(angle)+jets.zero*(-sinf(angle));
                radial[z]=pole*s+base*c;
                north[z]=pole*c+base*(-s);
            }
        }
    }
    static Vec blend(Vec a,Vec b,float t){
        return {lerp(a.x,b.x,t),lerp(a.y,b.y,t),lerp(a.z,b.z,t)};
    }
    static Pair mix(Pair a,Pair b,float t){
        return {blend(a.a,b.a,t),blend(a.b,b.b,t)};
    }
    Pair prior(float x,float y)const{
        int i=int(floorf(x)),j=std::clamp(int(y),0,h-2);
        int a=(i&(w-1))+w*j,b=((i+1)&(w-1))+w*j;
        return mix(mix(state[a],state[b],x-i),mix(state[a+w],state[b+w],x-i),clamp(y-j));
    }
    void advance(const Filaments& sheet,float seconds,int step){
        // u, v are the tracer solver's actual upstream differences in cells.
        // Area-average a 4x4 parcel. Multiply by zonal scale to recover
        // physical arc lengths before projecting onto Cartesian basis vectors.
        tick=step+1;
        const bool beginA=(step%cycle)==0,beginB=(step%cycle)==cycle/2;
        #pragma omp parallel for schedule(static)
        for(int j=0;j<h;++j)for(int i=0;i<w;++i){
            float u=0,v=0,zonal=0,lift=0;
            for(int dy=0;dy<4;++dy)for(int dx=-1;dx<=2;++dx){
                int y=j*4+dy;
                int k=Filaments::index(i*4+dx,y);
                const auto& cell=sheet.flow[k];
                u+=cell.u;
                zonal+=cell.u*sheet.band[y].scale;
                v+=cell.v;
                lift+=cell.rise*sheet.band[y].gate;
            }
            int q=j*w+i;
            auto p=prior(i-u/64.f,j-v/64.f);
            // Rise is normalized convective exchange, converted here to a
            // subgrid vertical updraft with a 19 m/s cap.
            const Vec dx=(east[q]*zonal+north[q]*v)*(Filaments::length/16.f)
                        +radial[q]*(lift*(seconds*19.f/16.f));
            next[q]={beginA?dx:(p.a+dx),beginB?dx:(p.b+dx)};
        }
        next.swap(state);
    }
    static float maximum(const Vec& v){
        return std::max(std::abs(v.x),std::max(std::abs(v.y),std::abs(v.z)));
    }
    bool sane()const{
        if(tick<1||tick>2000000)return false;
        for(const auto& p:state)
            if(!std::isfinite(p.a.x+p.a.y+p.a.z+p.b.x+p.b.y+p.b.z)||
               maximum(p.a)>810000||maximum(p.b)>810000)return false;
        return true;
    }
    static uint32_t quant(float v){
        // 25 m spacing. Range exceeds the maximum eight-step excursion
        // of a parcel at the solver's horizontal and vertical speed limits.
        return uint32_t(std::clamp(int(std::nearbyint(v*.04f)),-32767,32767)+32768);
    }
    void pack(std::vector<uint32_t>& out)const{
        assert(int(out.size())>=atmosphere::transported&&sane());
        constexpr auto& shape=atmosphere::flow;
        out[atmosphere::radiant]=uint32_t(tick);
        #pragma omp parallel for schedule(static)
        for(int j=0;j<h;++j)for(int i=0;i<=w;++i){
            auto& o=state[j*w+(i&(w-1))];
            int a=shape.offset+j*shape.stride()+i;
            out[a]=quant(o.a.x)|(quant(o.b.x)<<16);
            out[a+shape.plane()]=quant(o.a.y)|(quant(o.b.y)<<16);
            out[a+2*shape.plane()]=quant(o.a.z)|(quant(o.b.z)<<16);
        }
    }
};
