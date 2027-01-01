#pragma once
// Ice blocks of the rings: a few square pieces of ring, simulated block by block (planets/simulate/ring_blocks.cpp), laid side by side.
// One state for all distances: near the eye each block is a solid; where blocks get smaller than a pixel, the same piece is a cloud of the
// same density; from afar it is that cloud's average by angle. Metres; x away from the planet, y forward along the orbit, z along the axis.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#ifndef PERI_RING_TRY
#include "maps.hpp"
#endif
namespace peri::ringsim {
constexpr double SIDE=512;                       // width of a simulated piece
constexpr float CELL=8,DEEP=4;                   // cells of its blocks; layers of cells on each side of the middle
constexpr int CELLS=64,LAYERS=8,MAP=256;         // MAP: columns of the density map
constexpr float SMALL=.5f,OCTAVE=8;              // the smallest simulated block; each finer population is 8 times smaller
inline F fetch(const float* p,I i){
#ifdef __AVX512F__
    return F(_mm512_i32gather_ps(i,p,4));
#else
    return F(_mm512_i32gather_ps(p,i,4));
#endif
}
inline I fetchI(const int* p,I i){
#ifdef __AVX512F__
    return _mm512_i32gather_epi32(i,p,4);
#else
    return _mm512_i32gather_epi32(p,i,4);
#endif
}
inline I both(I a,int m){return _mm512_and_si512(a,ivec(m));}
inline I selI(Mask m,I a,I b){return _mm512_mask_blend_epi32(m,b,a);}
inline F expn(F x){                              // e^-x for x >= 0
    F y=lo(30.f,hi(0.f,x))*(-1.f/64.f);y=1+y*(1+y*(.5f+y*(.16666667f+y*.04166667f)));
    y=sq(sq(sq(y)));return sq(sq(sq(y)));
}
inline F spread(F a){                             // ln(1 + a) / a: how much less a sheet hides when its shade is uneven, a: variance times shade
    const F x=1+a,m=F(_mm512_getmant_ps(x.v,_MM_MANT_NORM_p75_1p5,_MM_MANT_SIGN_zero)),e=F(_mm512_getexp_ps((x*(1/.75f)).v)),q=m-1,w=q/(m+1),l=.69314718f*e+2*w*(1+sq(w)*(.33333333f+.2f*sq(w)));
    return sel(a<.01f,1-.5f*a,l/hi(a,1e-3f));
}
inline uint32_t mixed(uint32_t v){v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;return v^(v>>16);}
inline float part(uint32_t v){return float(mixed(v)>>8)*0x1p-24f;}

// Shapes: lumps of ice that stuck together, some broken along a plane. Distance to the surface on a grid, for a lump of mean radius 1.
struct Shapes {
    static constexpr int kinds=8,n=32;static constexpr float reach=1.5f;      // the grid spans -reach..reach
    std::vector<float> field;std::vector<int> face;      // face: slope, and how open the surface is there, 8 bits each
    Shapes():field(kinds*n*n*n),face(kinds*n*n*n){
        for(int kind=0;kind<kinds;kind++){
            struct Ball{float x,y,z,r;};std::vector<Ball> balls;uint32_t s=mixed(977u*uint32_t(kind)+13u);auto draw=[&]{s=mixed(s+0x9e3779b9u);return float(s>>8)*0x1p-24f;};
            auto way=[&](float& x,float& y,float& z){z=2*draw()-1;const float a=6.2831853f*draw(),q=std::sqrt(1-z*z);x=q*std::cos(a);y=q*std::sin(a);};
            const float sx=.76f+.26f*draw(),sy=.74f+.24f*draw(),sz=.68f+.24f*draw();
            balls.push_back({0,0,0,.62f});
            for(int i=0;i<70;i++){float x,y,z;way(x,y,z);const float r=std::min(.42f,.11f/std::sqrt(draw()+.03f)),q=.80f-.55f*r;balls.push_back({x*q*sx,y*q*sy,z*q*sz,r});}
            struct Cut{float x,y,z,d;};Cut cuts[12];const int broken=kind&1?7+int(5*draw()):2+int(3*draw());for(int i=0;i<broken;i++){auto& c=cuts[i];way(c.x,c.y,c.z);c.d=.46f+.32f*draw();}
            float* out=&field[size_t(kind)*n*n*n];double shade=0;
            for(int c=0;c<n;c++)for(int b=0;b<n;b++)for(int a=0;a<n;a++){
                const float h=2*reach/(n-1),x=a*h-reach,y=b*h-reach,z=c*h-reach;float d=9;
                for(auto& q:balls){const float e=std::sqrt((x-q.x)*(x-q.x)+(y-q.y)*(y-q.y)+(z-q.z)*(z-q.z))-q.r,w=std::max(.035f-std::fabs(d-e),0.f);d=std::min(d,e)-w*w*7.14f;}
                for(int i=0;i<broken;i++)d=std::max(d,x*cuts[i].x+y*cuts[i].y+z*cuts[i].z-cuts[i].d);
                out[(c*n+b)*n+a]=d;
            }
            for(int b=0;b<n;b++)for(int a=0;a<n;a++){bool hit=false;for(int c=0;c<n;c++)hit|=out[(c*n+b)*n+a]<0;shade+=hit;}
            const float size=std::sqrt(float(shade)/(n*n)*4*reach*reach/3.14159265f);      // same shade as a ball of radius 1
            std::vector<float> old(out,out+n*n*n);
            for(int c=0;c<n;c++)for(int b=0;b<n;b++)for(int a=0;a<n;a++){
                auto at=[&](float v,int& i,float& f){v=std::clamp(((v-(n-1)*.5f)*size+(n-1)*.5f),0.f,n-1.001f);i=int(v);f=v-i;};
                int i,j,l;float u,v,w;at(a,i,u);at(b,j,v);at(c,l,w);auto g=[&](int x,int y,int z){return old[((l+z)*n+j+y)*n+i+x];};
                auto row=[&](int y,int z){return g(0,y,z)+(g(1,y,z)-g(0,y,z))*u;};const float p=row(0,0)+(row(1,0)-row(0,0))*v,q=row(0,1)+(row(1,1)-row(0,1))*v;
                const float h=2*reach/(n-1),x=a*h-reach,y=b*h-reach,z=c*h-reach;
                out[(c*n+b)*n+a]=std::max((p+(q-p)*w)/size,std::sqrt(x*x+y*y+z*z)-1.33f);      // nothing reaches out of its bounds
            }
            const float k=(n-1)/(2*reach);
            auto sample=[&](float x,float y,float z){
                auto at=[&](float v,int& i){v=std::clamp(v,0.f,n-1.001f);i=int(v);return v-i;};int i,j,l;const float u=at(x,i),v=at(y,j),w=at(z,l);const float* o=out+(l*n+j)*n+i;
                auto row=[&](const float* q){return q[0]+(q[1]-q[0])*u;};const float p=row(o)+(row(o+n)-row(o))*v,q=row(o+n*n)+(row(o+n*n+n)-row(o+n*n))*v;return p+(q-p)*w;
            };
            for(int c=0;c<n;c++)for(int b=0;b<n;b++)for(int a=0;a<n;a++){
                const float e=.8f;float x=sample(a+e,b,c)-sample(a-e,b,c),y=sample(a,b+e,c)-sample(a,b-e,c),z=sample(a,b,c+e)-sample(a,b,c-e);const float l=1/std::max(1e-6f,std::sqrt(x*x+y*y+z*z));x*=l;y*=l;z*=l;
                float open=1;for(const float far:{.14f,.35f,.7f})open*=std::clamp(.35f+.65f*(sample(a+x*far*k,b+y*far*k,c+z*far*k)-out[(c*n+b)*n+a])/far,.2f,1.f);
                auto byte=[](float v){return uint32_t(std::lround(v*127+128));};face[size_t(kind)*n*n*n+size_t((c*n+b)*n+a)]=int(byte(x)|byte(y)<<8|byte(z)<<16|byte(open)<<24);
            }
        }
    }
    struct Spot {I i;F x,y,z;};
    static Spot spot(I kind,V p){
        const float k=(n-1)/(2*reach);F x=lo(n-1.001f,hi(0,(p.x+reach)*k)),y=lo(n-1.001f,hi(0,(p.y+reach)*k)),z=lo(n-1.001f,hi(0,(p.z+reach)*k));
        const F a=floorF(x),b=floorF(y),c=floorF(z);return {addi(addi(muli(kind,n*n*n),muli(toI(c),n*n)),addi(muli(toI(b),n),toI(a))),x-a,y-b,z-c};
    }
    F at(I kind,V p)const{                       // distance to the surface
        const Spot s=spot(kind,p);auto row=[&](int o){return mix(fetch(field.data()+o,s.i),fetch(field.data()+o+1,s.i),s.x);};
        return mix(mix(row(0),row(n),s.y),mix(row(n*n),row(n*n+n),s.y),s.z);
    }
    V side(I kind,V p,F& open)const{             // the way out of the surface, not of unit length
        const Spot s=spot(kind,p);V sum(0.f);open=0;
        for(int k=0;k<8;k++){const I q=fetchI(face.data()+(k&1)+(k&2?n:0)+(k&4?n*n:0),s.i);const F w=(k&1?s.x:1-s.x)*(k&2?s.y:1-s.y)*(k&4?s.z:1-s.z);auto byte=[&](int b){return (toF(both(shr(q,b),255))-128.f)*(1/127.f);};sum=sum+V(byte(0),byte(8),byte(16))*w;open=open+byte(24)*w;}
        return sum;
    }
    static const Shapes& get(){static const Shapes s;return s;}
};

// Blocks in cells, with every block listed in each cell that it reaches into.
struct Store {
    std::vector<int> first;std::vector<float> x,y,z,r,rank;std::vector<int> id;
    struct Block{float x,y,z,r;int id;};
    static float place(int id){return part(uint32_t(id)*2654435761u+99u);}      // where the ring is thinner, blocks above a rank are left out
    void fill(std::vector<std::vector<Block>>& cells,bool bySize){      // the order lets a search stop early: at blocks too small to see, or above the rank
        if(first.empty())first.assign(1,0);      // pieces stand one after another
        for(auto& c:cells){std::sort(c.begin(),c.end(),[&](const Block& a,const Block& b){return bySize?a.r>b.r:place(a.id)<place(b.id);});for(auto& b:c){rank.push_back(place(b.id));x.push_back(b.x);y.push_back(b.y);z.push_back(b.z);r.push_back(b.r);id.push_back(b.id);}first.push_back(int(x.size()));}
    }
};
struct Patch {
    std::vector<float> radii;
    float shade=0,thick=6,loose=0;          // shade: covered area per area of its blocks; thick: half height of the sheet's profile (1 - (z/H)^2)^2; loose: variance of the shade over 16 m that comes from clumps, not from single blocks
    std::vector<float> map[7];                   // shade of the columns against the mean, 2 m to 128 m wide
    void load(const float* b,int n,double slide,Store& blocks){
        double area=0,z2=0,grain=0;for(int i=0;i<n;i++){const double a=3.14159265*b[4*i+3]*b[4*i+3];area+=a;grain+=a*a;z2+=b[4*i+2]*double(b[4*i+2]);}
        shade=float(area/(SIDE*SIDE));thick=float(std::sqrt(7*z2/n))+1;
        std::vector<std::vector<Store::Block>> cells(size_t(CELLS)*CELLS*LAYERS);map[0].assign(MAP*MAP,0);
        auto turn=[](double v){return v-SIDE*std::floor(v/SIDE);};
        for(int i=0;i<n;i++){
            const float r=b[4*i+3]*1.03f,reach=r*1.35f+.05f;radii.push_back(r);const double x=b[4*i],y=turn(b[4*i+1]+slide*x/SIDE),z=std::clamp<double>(b[4*i+2],-CELL*DEEP+reach,CELL*DEEP-reach);
            for(int c=int(std::floor((z-reach)/CELL+DEEP));c<=int(std::floor((z+reach)/CELL+DEEP));c++)for(int q=int(std::floor((y-reach)/CELL));q<=int(std::floor((y+reach)/CELL));q++)for(int p=int(std::floor((x-reach)/CELL));p<=int(std::floor((x+reach)/CELL));p++){
                if(c<0||c>=LAYERS)continue;
                cells[(size_t(c)*CELLS+(q&(CELLS-1)))*CELLS+(p&(CELLS-1))].push_back({float(x-CELL*p),float(y-CELL*q),float(z-CELL*(c-DEEP)),r,i});      // place against the cell's corner
            }
            const float w=float(SIDE/MAP);const int h=int(std::ceil(r/w+.5f));      // its disc on the map
            float sum=0;for(int pass=0;pass<2;pass++)for(int q=-h;q<=h;q++)for(int p=-h;p<=h;p++){
                const int u=int(std::floor(x/w))+p,v=int(std::floor(y/w))+q;const double dx=(u+.5)*w-x,dy=(v+.5)*w-y;const float k=std::max(0.f,1-float(dx*dx+dy*dy)/((r+w)*(r+w)));
                if(!pass)sum+=k;else map[0][size_t(v&(MAP-1))*MAP+(u&(MAP-1))]+=k/sum*3.14159265f*r*r/(w*w)/shade;
            }
        }
        blocks.fill(cells,true);
        for(int l=1,m=MAP/2;l<7;l++,m/=2){map[l].resize(size_t(m)*m);for(int j=0;j<m;j++)for(int i=0;i<m;i++)map[l][size_t(j)*m+i]=.25f*(map[l-1][size_t(4)*j*m+2*i]+map[l-1][size_t(4)*j*m+2*i+1]+map[l-1][size_t(4)*j*m+2*m+2*i]+map[l-1][size_t(4)*j*m+2*m+2*i+1]);}
        double v=0;for(const float q:map[3])v+=(q-1)*(q-1);loose=float(std::max(0.,v/double(map[3].size())-grain/(area*area)*double(map[3].size())));
    }
};
// A finer population: the same sizes, 8 or 64 times smaller, spread by chance in a cube that repeats. The big blocks stir it; where the sheet is
// thinner some are left out, so it follows clumps and gaps.
struct Grit {
    std::vector<float> radii;
    static constexpr int cells=24;float cell=0,density=0;      // width of a cell in m; shade per metre of path
    Store blocks;
    void make(float small,int seed){
        const float many=3;cell=std::cbrt(many*small*small*small*340);      // so wide that few blocks reach over a border
        const int n=int(many*cells*cells*cells);std::vector<std::vector<Store::Block>> list(size_t(cells)*cells*cells);double area=0;const float side=cells*cell;
        for(int i=0;i<n;i++){
            const float q=(i+.5f)/n,r=small/std::sqrt(1-q*(1-1/(OCTAVE*OCTAVE))),x=side*part(uint32_t(i)*4u+seed),y=side*part(uint32_t(i)*4u+1u+seed),z=side*part(uint32_t(i)*4u+2u+seed),reach=1.35f*r;area+=3.14159265*r*r;radii.push_back(r);
            for(int c=int(std::floor((z-reach)/cell));c<=int(std::floor((z+reach)/cell));c++)for(int b=int(std::floor((y-reach)/cell));b<=int(std::floor((y+reach)/cell));b++)for(int a=int(std::floor((x-reach)/cell));a<=int(std::floor((x+reach)/cell));a++){
                auto w=[](int v){return size_t((v%cells+cells)%cells);};list[(w(c)*cells+w(b))*cells+w(a)].push_back({x-a*cell,y-b*cell,z-c*cell,r,i});
            }
        }
        density=float(area/(double(side)*side*side));blocks.fill(list,false);
    }
};
}
