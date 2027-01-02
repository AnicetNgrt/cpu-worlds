#pragma once
#include "parts.hpp"
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <unordered_map>
// Included in peri::geo before Frame. Islands of the warm deep sea, shared with the game server through land.node.
// A line of the list: x y z (unit direction) R (radius of the reef ring, m) H (height of the mountain, m; 0 = atoll) core (share of R that is mountain) seed.
// All else follows from the seed: outline, passes, sand islets on the ring, sandbars, reef heads, valleys. Off (no list): nothing is asked.
namespace isles {
// The ground of an island as planets/simulate/island.hpp has grown it, from the file PERI_ISLAND (planets/live/isles.cpp writes it): 16 words, 16 words for each island, then its cells.
// An island with land has a word a cell: metres inside the shore in 16 bits, the root of its height in 12, the stream 0 to 15. Then each island has cells twice as wide: metres outside the reef's edge in 16 bits, rain in 32nds of a metre a year, how young the lava is 0 to 255.
struct Grown {uint32_t seed;float left,low;int32_t wide,tall;float cell,pass[6],wind[2];uint32_t from;uint32_t rest;};
struct Lay {F e,d,h,stream,rain,lava;};
struct Isle {double x,y,z;float R,H,core;uint32_t seed;float sea;bool cool;Vec east,north;float reach,sink,width,shift,pass,ox,oy,wx,wy;float a[6],b[6],c[6],d[6],px[3],py[3];const Grown* grown=nullptr;const uint32_t* cells=nullptr;std::shared_ptr<runoff::Publication> drains=std::make_shared<runoff::Publication>();};
inline float part(uint32_t seed,uint32_t k){uint32_t q=(seed^(k*0x9e3779b9u))*0x85ebca6bu;q^=q>>13;q*=0xc2b2ae35u;q^=q>>16;return float(q>>8)*(1.f/16777216.f);}
struct Chart {
    static constexpr int N=256;
    std::vector<Isle> all;
    using Index=footprint::SurfaceIndex<N>;
    Index index;
    static int at(double x,double y,double z){return Index::faceCell(x,y,z);}
#ifdef __AVX512F__
    // Keep the scalar chart's double translation, reciprocal and
    // cube-face tie order. A seam can run through the middle of a ray
    // packet even when the island itself occupies a single chart cell.
    static inline I tiles(const double* base,V p){
        using D=__m512d;
        auto half=[&](int first){
            auto axis=[&](F value,double bias){
                __m256 q;
                std::memcpy(&q,reinterpret_cast<const char*>(&value.v)+first*sizeof(float),sizeof(q));
                return _mm512_cvtps_pd(q)+bias;
            };
            const D x=axis(p.x,base[0]),y=axis(p.y,base[1]),z=axis(p.z,base[2]);
            const D a=_mm512_abs_pd(x),b=_mm512_abs_pd(y),c=_mm512_abs_pd(z);
            const auto xy=_mm512_cmp_pd_mask(a,b,_CMP_GT_OQ);
            const auto left=xy&_mm512_cmp_pd_mask(a,c,_CMP_GT_OQ);
            const auto up=(~xy)&_mm512_cmp_pd_mask(b,c,_CMP_GT_OQ);
            auto select=[&](D i,D j,D k){
                return _mm512_mask_blend_pd(left,_mm512_mask_blend_pd(up,k,j),i);
            };
            const D w=select(x,y,z);
            const D r=_mm512_set1_pd(1.)/_mm512_max_pd(_mm512_abs_pd(w),_mm512_set1_pd(1.e-9));
            auto cell=[&](D v){
                auto i=_mm512_cvttpd_epi32((v*r+1.)*(.5*N));
                return _mm256_min_epi32(_mm256_set1_epi32(N-1),_mm256_max_epi32(_mm256_setzero_si256(),i));
            };
            D face=select(_mm512_setzero_pd(),_mm512_set1_pd(2.),_mm512_set1_pd(4.));
            face=_mm512_mask_add_pd(face,_mm512_cmp_pd_mask(w,_mm512_setzero_pd(),_CMP_LT_OQ),face,_mm512_set1_pd(1.));
            auto m=_mm512_cvttpd_epi32(face),u=cell(select(y,z,x)),v=cell(select(z,x,y));
            return _mm256_add_epi32(_mm256_slli_epi32(_mm256_add_epi32(_mm256_slli_epi32(m,8),u),8),v);
        };
        static_assert(N==256);
        return _mm512_inserti64x4(_mm512_castsi256_si512(half(0)),half(8),1);
    }
#endif
    inline auto candidates(const double* xyz,V p,F radius=F(0))const{
        constexpr int rays=int(sizeof(F)/sizeof(float));
        float r=0;
        for(int i=0;i<rays;i++)r=std::max(r,radius.v[i]);
        Index::Query<rays> sections(index,r*1.00001e-7);
        auto collect=[&](int bin){sections.add(bin);};
#ifdef __AVX512F__
        // Visit each intersected cell once, in any lane order.
        const I key=tiles(xyz,p);
        const I prev=_mm512_permutexvar_epi32(_mm512_setr_epi32(0,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14),key);
        unsigned pending=1u|_mm512_cmpneq_epi32_mask(prev,key);
        alignas(64) int address[16];
        _mm512_store_si512(address,key);
        do{
            collect(address[__builtin_ctz(pending)]);
            pending&=pending-1;
        }while(pending);
#else
        int last=-1;
        for(int i=0;i<int(sizeof(F)/4);++i){
            const int k=at(xyz[0]+p.x.v[i],xyz[1]+p.y.v[i],xyz[2]+p.z.v[i]);
            if(k!=last)collect(last=k);
        }
#endif
        return sections;
    }
    static bool living(double x,double y,double z,float* out);
    struct Group {double x,y,z,r;uint32_t from,to;};      // sphere around some neighbours, in planet radii
    std::vector<Group> groups;double widest=0;bool anyCool=false;
    void bundle(){
        for(size_t i=0;i<all.size();){
            Group g{0,0,0,0,uint32_t(i),uint32_t(i)};
            for(;g.to<all.size()&&g.to<i+8;++g.to){const auto& s=all[g.to],&f=all[i];const double a=s.x-f.x,b=s.y-f.y,c=s.z-f.z;if(a*a+b*b+c*c>.05*.05)break;g.x+=s.x;g.y+=s.y;g.z+=s.z;}
            const double n=1./(g.to-g.from);g.x*=n;g.y*=n;g.z*=n;
            for(auto k=g.from;k<g.to;++k){const auto& s=all[k];const double a=s.x-g.x,b=s.y-g.y,c=s.z-g.z;g.r=std::max(g.r,std::sqrt(a*a+b*b+c*c)+s.reach*1.001e-7);}
            widest=std::max(widest,g.r);groups.push_back(g);i=g.to;}
        std::sort(groups.begin(),groups.end(),[](const Group& a,const Group& b){return a.y<b.y;});
    }
    IN_FRAME Chart()
#ifdef PART_FRAME
    {
        const char* name=std::getenv("PERI_ISLES");if(!name||!*name)return;std::FILE* f=std::fopen(name,"r");
        if(!f){std::fprintf(stderr,"PERI_ISLES: cannot read the list\n");return;}
        // Read only and shared by all processes, as the other maps.
        std::unordered_map<uint32_t,const Grown*> lands;const uint32_t* all_=nullptr;
        if(const char* path=std::getenv("PERI_ISLAND");path&&*path){
            const int d=::open(path,O_RDONLY|O_CLOEXEC);struct stat st{};const bool there=d>=0&&!::fstat(d,&st)&&st.st_size>=64;
            const void* map=there?::mmap(nullptr,size_t(st.st_size),PROT_READ,MAP_SHARED,d,0):MAP_FAILED;if(d>=0)::close(d);
            if(map!=MAP_FAILED)all_=static_cast<const uint32_t*>(map);
            if(!all_||all_[0]!=0x444c5349u||all_[1]!=2||size_t(all_[3])*4!=size_t(st.st_size)){all_=nullptr;std::fprintf(stderr,"PERI_ISLAND: no ground of islands in %s, they get simple shapes\n",path);}
        }
        if(all_){
            static_assert(sizeof(Grown)==64);for(uint32_t k=0;k<all_[2];++k){const auto* g=reinterpret_cast<const Grown*>(all_+16+16*k);lands[g->seed]=g;}
        }
        char line[400];
        while(std::fgets(line,sizeof line,f)){Isle s{};unsigned seed;s.sea=26.f;if(line[0]=='#'||std::sscanf(line,"%lf %lf %lf %f %f %f %u %f",&s.x,&s.y,&s.z,&s.R,&s.H,&s.core,&seed,&s.sea)<7)continue;s.cool=s.sea<21.f;anyCool=anyCool||s.cool;
            const double n=1./std::sqrt(s.x*s.x+s.y*s.y+s.z*s.z);s.x*=n;s.y*=n;s.z*=n;s.seed=seed;
            const double e=1./std::sqrt(s.x*s.x+s.z*s.z);const double ex=s.z*e,ez=-s.x*e;s.east={float(ex),0.f,float(ez)};s.north={float(s.y*ez),float(s.z*ex-s.x*ez),float(-s.y*ex)};
            s.reach=2.2f*s.R+2400.f;s.sink=std::clamp(2.5f+.0013f*s.R,3.f,11.f);s.width=std::clamp(.075f*s.R,110.f,460.f);s.shift=std::min(220.f,.06f*s.R);s.pass=60.f+90.f*part(seed,50);{const float p=6.2831853f*part(seed,51),q=6.2831853f*part(seed,52),off=.30f*s.R*(1.f-s.core)*part(seed,53);s.ox=off*std::cos(p);s.oy=off*std::sin(p);s.wx=std::cos(q);s.wy=std::sin(q);}
            for(int k=0;k<6;++k){const float p=6.2831853f*part(seed,k),q=6.2831853f*part(seed,k+8);s.a[k]=std::cos(p)*.5f/(k+2);s.b[k]=std::sin(p)*.5f/(k+2);s.c[k]=std::cos(q)*.5f/(k+1);s.d[k]=std::sin(q)*.5f/(k+1);}
            for(int k=0;k<3;++k){const float p=6.2831853f*(part(seed,20+k)*.7f+k)/3.f;s.px[k]=std::cos(p);s.py[k]=std::sin(p);}
            if(const auto g=lands.find(s.seed);g!=lands.end()){s.grown=g->second;s.cells=all_+g->second->from;s.wx=g->second->wind[0]*-1.f;s.wy=g->second->wind[1]*-1.f;s.shift=.35f*g->second->cell;s.sink=std::clamp(2.5f+.0013f*s.R,3.f,38.f);s.width=std::clamp(.05f*s.R,130.f,800.f);for(int k=0;k<3;++k){s.px[k]=g->second->pass[2*k];s.py[k]=g->second->pass[2*k+1];}}
            all.push_back(s);
        }
        index.build(all,[](const Isle& s){
            return Index::Ball{s.x,s.y,s.z,s.reach*1.00001e-7};
        });
        bundle();biosphere::islandLife=&living;
        std::fclose(f);std::fprintf(stderr,"PERI_ISLES: %zu islands, %zu bytes for the support index\n",all.size(),index.bytes());
    }
#else
    ;
#endif
};
inline const Chart& chart(){static const Chart c;return c;}
inline bool on(){static const bool v=!chart().all.empty();return v;}
// Is an island within `extent` metres of this point of the sphere? The proof of deep water asks it.
inline bool near(double x,double y,double z,double extent){
    const double q=1./std::sqrt(x*x+y*y+z*z);
    const auto& c_=chart();x*=q;y*=q;z*=q;const double e=std::max(0.,extent)*1.e-7,wide=e+c_.widest;
    for(auto g=std::lower_bound(c_.groups.begin(),c_.groups.end(),y-wide,[](const Chart::Group& a,double v){return a.y<v;});g!=c_.groups.end()&&g->y<=y+wide;++g){
        const double a=x-g->x,b=y-g->y,c=z-g->z,d=e+g->r;if(a*a+b*b+c*c>=d*d)continue;
        for(auto k=g->from;k<g->to;++k){const auto& s=c_.all[k];const double a=x-s.x,b=y-s.y,c=z-s.z,d=(extent+s.reach)*1.e-7;if(a*a+b*b+c*c<d*d)return true;}
    }
    return false;
}
// Value noise on a square lattice, -1..1. Finer than the pixel: its mean, which is zero.
inline F grain(F x,F y,uint32_t salt){
    const F i=floorF(x),j=floorF(y),u=ease(x-i),v=ease(y-j);const I p=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),ivec(int32_t(salt)));
    return mix(mix(corner(p),corner(addi(p,ivec(pitchX))),u),mix(corner(addi(p,ivec(pitchY))),corner(addi(p,ivec(int32_t(uint32_t(pitchX)+uint32_t(pitchY))))),u),v);
}
// Smooth between the cells: each point takes nine of them, so that no shore runs straight from cell to cell.
enum Part{LAND=1,REEF=2};
IN_FRAME Lay lay(const Isle& s,F u,F v,int parts)
#ifdef PART_FRAME
{
    // Nine cells of a grid with their weights.
    const auto over=[&](int from,int wide,int tall,float cell,auto&& take){
        const float per=1.f/cell;const F x0=(u-s.grown->left)*per,y0=(v-s.grown->low)*per,x=hi(F(1.f),lo(F(float(wide-2)),x0)),y=hi(F(1.f),lo(F(float(tall-2)),y0));
        const F i=floorF(x+.5f),j=floorF(y+.5f),a=x-i,b=y-j;const F wx[3]={.5f*sq(.5f-a),.75f-sq(a),.5f*sq(.5f+a)},wy[3]={.5f*sq(.5f-b),.75f-sq(b),.5f*sq(.5f+b)};
        const I at=addi(muli(toI(j),wide),toI(i));const int* base=reinterpret_cast<const int*>(s.cells)+from;
        for(int q=0;q<3;++q)for(int p=0;p<3;++p)take(_mm512_i32gather_epi32(addi(at,ivec((q-1)*wide+p-1)),base,4),wx[p]*wy[q]);
        return sqrtF(sq(x0-x)+sq(y0-y))*cell;      // metres outside the grid
    };
    const auto low=[](I k){return toF(_mm512_srai_epi32(_mm512_slli_epi32(k,16),16));};const auto bits=[](I k,int from,int mask){return toF(_mm512_and_epi32(_mm512_srl_epi32(k,_mm_cvtsi32_si128(from)),ivec(mask)));};
    const Grown& g=*s.grown;const bool land=s.H>0.f;Lay o{F(0),F(-1.e4f),F(0),F(0),F(0),F(0)};
    F far(0);if(parts&REEF)far=over(land?g.wide*g.tall:0,g.wide/2+1,g.tall/2+1,2.f*g.cell,[&](I k,F w){o.e=o.e+w*low(k);o.rain=o.rain+w*bits(k,16,255);o.lava=o.lava+w*bits(k,24,255);});
    if(land&&parts&LAND){o.d=F(0);const F out=over(0,g.wide,g.tall,g.cell,[&](I k,F w){o.d=o.d+w*low(k);o.h=o.h+w*sq(bits(k,16,4095));o.stream=o.stream+w*bits(k,28,15);});o.d=o.d-out;o.h=o.h*(6000.f/(4095.f*4095.f))-.3f*out;}
    o.e=o.e+far;o.stream=o.stream*(1.f/15.f);o.rain=o.rain*(1.f/32.f);o.lava=o.lava*(1.f/255.f);return o;
}
#else
;
#endif
// A volcano is a pile of old flows, some 17 m thick, that lie tilted. Each ends in a wall of hard rock, and on its top lies rubble and soil: walls and benches. Every flow ends somewhere, so they never stand in even steps. some: how far they come out, 0 to 1.
inline F uneven(const Isle& s,F h,F along){return 9.f*grain(h*(1.f/53.f),along*(1.f/700.f),s.seed+406u);}      // no two flows are equally thick
inline F flows(const Isle& s,F u,F v,F h,F some,F width){
    const float flow=17.f,sheet=2.9f;some=some*smooth(.6f*flow,.2f*flow,width);if(!any(some>0.f))return h;
    const auto n=[&](float size,uint32_t k){return grain(u*(1.f/size),v*(1.f/size),s.seed*2654435761u+k*0x3c6ef372u);};
    const F shift=.055f*(u*s.wx+v*s.wy)+34.f*n(1300.f,19)+13.f*n(290.f,16)+5.f*n(83.f,18)+uneven(s,h,u*s.wy-v*s.wx),along=u*s.wy-v*s.wx;
    const auto step=[&](F lift,float high,float wide,uint32_t salt){const F low=floorF(lift);const F own=grain(low*.73f+.5f,along*(1.f/wide),s.seed+salt);return high*(s.cool?.12f+.88f*smooth(-.25f,.50f,own):smooth(-.10f,.60f,own))*some*(low+smooth(.52f,.86f,lift-low)-lift+.19f);};
    F out=h+step((h+shift+1.2f*n(19.f,26))*(1.f/flow),.72f*flow,170.f,403u);
    const F fine=smooth(.28f*sheet,.08f*sheet,width);if(any(fine>0.f))out=out+fine*step((out+shift+.9f*n(7.f,48))*(1.f/sheet),.42f*sheet,31.f,404u);      // each flow is itself built of thin sheets
    return out;
}
// The land inside the shore, from the grown cells, and what is finer than they are: gullies as deep as the slope they lie on lets them be, none on fresh lava and none on the floors where streams have laid their gravel.
struct Slope {F h,rib;};
IN_FRAME Slope slope(const Isle& s,const Lay& q,F u,F v,F d,F strand,F width)
#ifdef PART_FRAME
{
    const auto n=[&](float size,uint32_t k){const F shown=smooth(1.2f,.3f,width*(1.f/size));return any(shown>0.f)?grain(u*(1.f/size),v*(1.f/size),s.seed*2654435761u+k*0x3c6ef372u)*shown:F(0);};
    const float cell=s.grown->cell;      // the cells know the shore only to their own width: the land rises behind the strand
    const F in_=hi(0.f,d),foot=hi(0.f,d-strand),up=hi(0.f,q.h)*(foot/(foot+.35f*cell))*(foot/(foot+14.f)),steep=lo(1.f,up/(in_+.5f*cell)*3.f),free=steep*smooth(0.f,1.2f*cell,in_)*(1.f-.85f*smooth(.25f,.7f,q.stream))*(1.f-.8f*q.lava);
    const F one=1.f-absF(1.6f*n(1.3f*cell,14)),two=(1.f-absF(1.6f*n(.55f*cell,15)))*sat(one*1.5f),three=(1.f-absF(1.6f*n(.23f*cell,16)))*sat(two*1.6f);
    const F shape=up+free*cell*(.15f*(one-.55f)+.07f*(two-.35f)+.03f*(three-.25f));
    return {flows(s,u,v,shape,(s.cool?smooth(2.f,7.f,shape)*smooth(1.9f,.8f,up/(in_+.5f*cell)):smooth(6.f,26.f,shape))*smooth(.16f,.45f,up/(in_+.5f*cell))*(1.f-smooth(.25f,.7f,q.stream))*(1.f-.8f*q.lava),width)+(1.3f*n(60.f,12)*smooth(60.f,200.f,in_)+.22f*n(14.f,13)*smooth(20.f,80.f,in_))*(1.f-.6f*q.stream),sat(1.05f-1.5f*q.stream)*(.45f+.55f*one)};
}
#else
;
#endif
// The shore is measured with the terrain generator after runoff.
// These are conditional moments. Land and water are lit separately,
// so adding a dry rock never replaces the radiance of every wet ray.
struct Far {
    F coarse=0,land=0,wet=0,depth=0,rain=0,lava=0;
    F shallow=0,deep=0,first=0,sand=0,second=0;
};
inline F share(F x){return x/(1.f+x);}
struct Ground {F h,w,sand,rib;Far far;};
// Height over the sea at (u,v) metres east and north of the middle.
// Farther inland than this no form of the shore reaches: there only the grown land counts, which is most of what a ray meets.
inline float inland(const Isle& s){return std::max(900.f,6.f*s.grown->cell);}
// full: with what the wide footprint and the plants ask, not for a ray under way.
IN_FRAME Ground ground(const Isle& s,F u,F v,F width,bool centre=false,bool full=false)
#ifdef PART_FRAME
{
    const auto n=[&](float size,uint32_t k){const F shown=smooth(1.2f,.3f,width*(1.f/size));return any(shown>0.f)?grain(u*(1.f/size),v*(1.f/size),s.seed*2654435761u+k*0x3c6ef372u)*shown:F(0);};
    const bool grown=s.grown;Lay land_of{};F deep(0);
    if(grown){
        land_of=lay(s,u,v,LAND);const float far_=inland(s);deep=smooth(.4f*far_,far_,land_of.d);
        if(s.H>0.f&&all(land_of.d>F(far_))){
            const Slope top=slope(s,land_of,u,v,land_of.d,F(0),width);const F high=2.4f*share(land_of.d*.2f)+top.h+4.8f;
            if(all(high>5.6f)){Far o{};if(full){const Lay q=lay(s,u,v,REEF);o.rain=q.rain;o.lava=q.lava;}return {high,F(1),F(0),top.rib,o};}
        }
        const Lay q=lay(s,u,v,REEF);land_of.e=q.e;land_of.rain=q.rain;land_of.lava=q.lava;
    }
    const F r=sqrtF(sq(u)+sq(v)+1.f),c=u/r,t=v/r;F x=c,y=t,ring=0;
    if(!grown)for(int k=0;k<5;++k){const F a=x*c-y*t;y=x*t+y*c;x=a;ring=ring+(x*s.a[k]+y*s.b[k]);}
    // The mountain stands where the vent was, not in the middle of the ring.
    const F mu=u-s.ox,mv=v-s.oy,mr=sqrtF(sq(mu)+sq(mv)+1.f),mc=mu/mr,mt=mv/mr;x=mc;y=mt;F hill=mc*s.c[0]+mt*s.d[0];
    if(!grown)for(int k=0;k<5;++k){const F a=x*mc-y*mt;y=x*mt+y*mc;x=a;hill=hill+(x*s.c[k+1]+y*s.d[k+1]);}
    const F bend=n(900.f,1)+.5f*n(310.f,2);
    // Reef flats are wider where the swell feeds the coral, and grow out and stay behind along the way.
    const F weather=grown?sat(.5f+.6f*(c*s.wx+t*s.wy)):F(.5f),wide=grown?s.width*(.60f+.75f*weather)*(1.f+.55f*n(3700.f,41)+.25f*n(1300.f,42)):F(s.width);
    const F lobe=grown?s.grown->cell*(1.5f*n(11.f*s.grown->cell,43)+.8f*n(4.6f*s.grown->cell,44))*(1.f-deep):F(0);
    const F e=grown?land_of.e-lobe-s.shift*bend:r-(s.R*(1.f+.42f*ring)+s.shift*bend);                                                                  // metres outside the reef's edge
    // Only the centre sample decides whether this island is in
    // the packet. Its two derivative taps still need the exact heights
    // just outside the island when their centre is inside.
    if(centre&&!any(e<500.f+.8f*s.R+1500.f))return {};
    const F edge=s.R*s.core*(1.f+.42f*hill)+.6f*s.shift*(n(700.f,3)+.5f*n(230.f,4)+.10f*n(90.f,34)),d=s.core>0.f?(grown?land_of.d+lobe+.6f*s.shift*(1.f-deep)*(n(700.f,3)+.5f*n(230.f,4)+.10f*n(90.f,34)):edge-mr):F(-1.e6f);      // metres inside the mountain's shore
    const F strip=smooth(-.16f,.16f,n(1400.f,8)+.45f*n(420.f,9)+(grown?.9f*weather-.62f:F(0)));      // where the ring carries islets
    // Away from the swell coral grows slowly, and long reaches of the rim have stayed some metres under water.
    const F stands=grown?hi(strip,smooth(-.20f,.24f,.9f*weather-.40f+.75f*n(4300.f,51)+.35f*n(1500.f,52))):F(1);
    Far far{};if(grown){far.rain=land_of.rain;far.lava=land_of.lava;}
    F mountain=0,sandy(1);
    F rib=0;                                                                                                     // 1 on the crests between the valleys, 0 on their floors
    if(grown&&any(d>0.f)){
        // Behind a wide lagoon the shore is stones and roots, with a little sand in its coves; where the reef is near its sand feeds one long beach.
        const F fed=hi(smooth(1500.f,300.f,0.f-e),smooth(.45f,.75f,land_of.stream))*(1.f-deep),cove=smooth(-.05f,.50f,n(260.f,33)+.5f*n(83.f,36)),strand=mix(3.f+16.f*cove,30.f+16.f*n(260.f,33),fed);sandy=mix(cove,F(1),fed);const Slope top=slope(s,land_of,u,v,d,.8f*strand*fed,width);rib=mask(top.rib,d>0.f);
        mountain=2.4f*share(hi(0.f,d)/strand)+top.h+lo(40.f,hi(0.f,d))*.12f*(1.f-fed);
    }else if(s.core>0.f&&any(d>0.f)){
        const F in_=hi(0.f,d),up=sat((in_/hi(1.f,edge)-.10f)*(1.f/.90f)),bow=.35f*n(700.f,3);
        // Ridges that branch: each finer set of valleys is cut into the slopes of the coarser one and leaves the valley floors alone. Streams run outwards.
        const F dome=.7f*ease(up)+.3f*up*(2.f-up);      // rounded top, no horn
        const float K=s.seed%2?3.1f:4.3f;const F spur=1.f-absF(2.f*grain(mc*K+bow+17.f,mt*K+bow+9.f,s.seed+5u)),out=smooth(.10f,.45f,mr/hi(1.f,edge));
        const float big=s.R*s.core;const F r1=sq(1.f-absF(1.5f*n(.62f*big,10)+.4f*bow)),r2=sq(1.f-absF(1.6f*n(.27f*big,11)))*sat(r1*1.5f),r3=sq(1.f-absF(1.6f*n(.115f*big,14)))*sat(r2*1.6f),r4=(1.f-absF(1.6f*n(.05f*big,15)))*sat(r3*1.6f);
        const F peak=1.45f*s.H*dome*(.20f+.42f*r1+.22f*r2+.10f*r3+.045f*r4+.16f*(spur-.5f)*out);
        rib=mask(sat(.46f*r1+.30f*sat(r2*1.4f)+.24f*sat(r3*1.6f)+.16f*spur*out),d>0.f);
        const F rough=1.3f*n(60.f,12)*smooth(60.f,200.f,in_)+.22f*n(14.f,13)*smooth(20.f,80.f,in_);
        mountain=2.4f*share(in_/(25.f+16.f*n(260.f,33)))+.012f*lo(in_,400.f)+peak+rough;
    }
    const F w=smooth(500.f+.8f*s.R+1500.f,500.f,e);
    // Above the sand line, an inland packet sees only the mountain.
    // Shore crossings still need both the lagoon and the valley forms.
    if(all((d>0.f)&(mountain>5.6f)))return {mountain,w,0,rib,far};
    const F throat=s.pass*(1.f+1.1f*sat(absF(e+.55f*wide)*(1.f/(.8f*wide))));
    F open=0;for(int k=0;k<3;++k)open=hi(open,mask(ease(sat((throat-absF((c*s.py[k]-t*s.px[k])*r+70.f*bend))/(.85f*throat))),c*s.px[k]+t*s.py[k]>0.f));      // a winding channel, wider at both ends
    const F inner=hi(0.f,-e-wide+48.f*n(190.f,25)+17.f*n(55.f,26)),away=hi(0.f,-d),in=share(sq(inner*(1.f/(26.f*s.sink)))),off=share(sq(away*(1.f/(20.f*s.sink)))),quiet=share(inner*(1.f/(10.f*s.sink)));      // wide bright shallows first, then the basin
    F h=-.8f*sat(away*(1.f/30.f))-s.sink*in*off;                                                                    // flat and lagoon
    // Sandbars where the currents leave the sand, reef heads that grow up to the light.
    const F calm=quiet*sat(away*.02f)*sat(inner*.01f);
    const F bar=smooth(.40f,.66f,grain((u*s.wx+v*s.wy+260.f*bend)*(1.f/1150.f),(v*s.wx-u*s.wy+420.f*bend)*(1.f/330.f),s.seed+77u)*smooth(1.2f,.3f,width*(1.f/330.f))+.17f*n(120.f,23)+.08f*n(37.f,24))*sat(quiet*3.f*sat(inner*.01f))*(grown?smooth(2600.f,700.f,inner):F(1.f));      // sand drifts in from the reef and does not get far
    h=mix(h,.80f+.5f*n(90.f,5),bar);const F shoal=h;      // a sandbar joins the beach it leans on
    F heads=0;
    if(grown&&any((inner>200.f)&(away>200.f))){      // patch reefs: old knolls on the floor of the lagoon that kept up with the sea, steep and flat on top
        const F a=.8f*u+.6f*v,b=.8f*v-.6f*u;const float size=640.f;const F turned=grain(a*(1.f/size),b*(1.f/size),s.seed*2654435761u+0x51u)*smooth(1.2f,.3f,width*(1.f/size)),field=.72f*(n(size,45)+turned)+.30f*n(210.f,46)+.12f*n(67.f,47)+.62f*n(5200.f,48)-.12f;      // two lattices at an angle: one alone grows square ones
        const F stand=smooth(.50f,.80f,field)*smooth(200.f,500.f,inner)*smooth(200.f,500.f,away);h=mix(h,hi(h,-1.3f-4.5f*smooth(1.05f,.62f,field)+.6f*n(90.f,5)),stand);
    }
    if(any((calm>0.f)&(width<46.f))){
        // Two lattices at an angle to each other: one alone grows square heads.
        const F a=.8f*u+.6f*v,b=.8f*v-.6f*u;const auto round=[&](float size,uint32_t k){const uint32_t salt=s.seed*2654435761u+k*0x3c6ef372u;return .74f*(grain(u*(1.f/size),v*(1.f/size),salt)+grain(a*(1.f/size),b*(1.f/size),salt+77u))*smooth(1.2f,.3f,width*(1.f/size));};
        heads=lo(.9f,sat(calm*2.f)*(1.3f*smooth(.2f,.95f,round(38.f,6))*smooth(-.1f,.55f,n(260.f,17))+.7f*smooth(.2f,.9f,round(15.f,18))*smooth(-.05f,.6f,n(170.f,19))));
    }
    h=h+hi(0.f,-1.1f-h)*heads;                                                                                      // coral heads in gardens, steep but round, darker than the sand
    const F over=hi(0.f,e-70.f),fall=-.8f-.06f*hi(0.f,e)-.75f*over*over/(over+60.f)+.5f*n(26.f,7)*sat(e*.05f);
    h=sel(e>0.f,fall,h);
    // Spurs and grooves on the slope to the open sea. Breakers wash sand back down the reef and cut the grooves; coral grows on the spurs between them.
    // So they are deepest where the weather comes from, they bend, and each ends where it ends.
    F cut=0,living=0;
    if(any((e>-90.f)&(e<220.f)&(width<37.f))){
        const float comb=s.R*(1.f/31.f);const F end=n(130.f,29),wind=(15.f*n(83.f,27)+6.f*n(29.f,28))/r,cc=c-t*wind,ct=t+c*wind;
        const F force=.25f+.75f*smooth(-.6f,.7f,c*s.wx+t*s.wy+.7f*n(420.f,30)),zone=smooth(-44.f,14.f,e+34.f*end)*smooth(165.f,70.f,e+60.f*end);
        const F wide=smooth(.25f,1.f,1.f-absF(2.2f*grain(cc*comb+31.f,ct*comb+31.f,s.seed+91u)))*smooth(1.2f,.3f,width*(1.f/31.f));
        const F fine=smooth(.25f,1.f,1.f-absF(2.2f*grain(cc*comb*2.7f+11.f,ct*comb*2.7f+11.f,s.seed+92u)))*smooth(1.2f,.3f,width*(1.f/11.5f));
        cut=zone*force*sat(wide+.45f*fine);living=smooth(-70.f,0.f,e+20.f*end)*smooth(190.f,110.f,e)*(1.f-.6f*cut);
        h=h-1.4f*cut;
    }
    // The outer flat is brown pavement of dead and living coral, swept clean by the breakers; the sand they grind lies behind it, in tongues.
    if(grown&&any((e<0.f)&(e>-1.2f*wide)))living=hi(living,.85f*smooth(-.74f,-.20f,e/wide+.34f*n(420.f,30)+.18f*n(130.f,29)+.08f*n(37.f,24))*mask(1.f-bar,e<0.f));
    h=h+.35f*sq(sat(1.f-sq((e+18.f)*(1.f/26.f))));                                                               // the living rim stands highest
    const F q=grown?(-e-wide*(.60f+.20f*n(900.f,53)+.10f*n(310.f,54)))/(wide*(.33f+.16f*n(1300.f,55)+.07f*n(210.f,56))):(-e-.6f*wide)*(1.f/(.42f*wide));
    h=h+5.4f*sq(sat(1.f-q*q))*strip;                                                                              // islets of sand on the ring
    if(grown){const F sand=h*h;h=sel(h>0.f,h+2.6f*sand/((sand+.6f)*(1.f+.12f*sand))*smooth(5.f,60.f,away),h);}   // storms throw the sand of an islet up to a beach; behind it the ground lies high enough for a wood
    if(grown)h=h-6.5f*(1.f-stands)*smooth(-1.5f,-.9f,e/wide)*smooth(260.f,60.f,e)*smooth(60.f,300.f,away);
    const F gate=open*smooth(-420.f,-20.f,e+wide)*smooth(160.f,40.f,e);h=mix(h,lo(h,-3.f-.7f*s.sink),gate);
    if(any(d>0.f)){const F beach=hi(mountain,shoal);h=sel(d>0.f,beach,h);}
    return {h,w,w*mix(F(1),lo(1.f,45.f/hi(1.f,width)),mask(F(1.f),d>0.f))*smooth(5.6f,3.f,h)*(1.f-.8f*smooth(.12f,.5f,heads)*(1.f-bar))*(1.f-.6f*living)*mix(F(1),sandy*(grown?smooth(240.f,70.f,d):F(1)),mask(F(1.f),d>0.f)),rib,far};
}
#else
;
#endif
// An island of the cool sea: no reef grows, so the waves cut the rock itself. Cliffs on the weather side, bays where valleys drown, ledges of old lava flows, skerries and stacks before the shore.
IN_FRAME Ground crag(const Isle& s,F u,F v,F width,bool centre=false,bool full=false)
#ifdef PART_FRAME
{
    const auto n=[&](float size,uint32_t k){const F shown=smooth(1.2f,.3f,width*(1.f/size));return any(shown>0.f)?grain(u*(1.f/size),v*(1.f/size),s.seed*2654435761u+k*0x3c6ef372u)*shown:F(0);};
    const bool grown=s.grown;Lay land_of{};F deep(0);
    if(grown){
        land_of=lay(s,u,v,LAND);const float far_=inland(s);deep=smooth(.4f*far_,far_,land_of.d)*smooth(90.f,150.f,land_of.h);
        if(all((land_of.d>F(far_))&(land_of.h>F(150.f)))){
            const Slope top=slope(s,land_of,u,v,land_of.d,F(0),width);Far o{};if(full){const Lay q=lay(s,u,v,REEF);o.rain=q.rain;o.lava=q.lava;}
            return {top.h,F(1),F(0),top.rib,o};
        }
        const Lay q=lay(s,u,v,REEF);land_of.e=q.e;land_of.rain=q.rain;land_of.lava=q.lava;
    }
    const F r=sqrtF(sq(u)+sq(v)+1.f),c=u/r,t=v/r;F x=c,y=t,ring=c*s.c[0]*.6f+t*s.d[0]*.6f,run=c*s.d[0]*.6f-t*s.c[0]*.6f;
    if(!grown)for(int k=0;k<5;++k){const F a=x*c-y*t;y=x*t+y*c;x=a;ring=ring+(x*s.a[k]+y*s.b[k]);run=run+float(k+2)*(x*s.b[k]-y*s.a[k]);}
    const F bend=n(900.f,1)+.5f*n(310.f,2)+.22f*n(105.f,3);
    const float fan=2.7f;const F ray=grown?F(1):absF(2.f*grain(c*fan+.10f*bend+53.f,t*fan+.10f*bend+53.f,s.seed+61u)),bay=smooth(.30f,.02f,ray);      // drowned valley mouths
    const F edge=s.R*(1.f+.42f*ring)*(1.f-.12f*bay)+1.5f*s.shift*bend,d=grown?land_of.d+s.shift*bend*(1.f-deep):edge-r,e=0.f-d;                                                   // metres inside the shore, metres outside
    // Only the centre sample decides whether this island is in
    // the packet. Its two derivative taps still need the exact heights
    // just outside the island when their centre is inside.
    if(centre&&!any(e<500.f+.8f*s.R+1500.f))return {};
    const float tall=grown?std::min(70.f,14.f+.03f*s.H):14.f+.17f*s.H;const F line=grown?mix(F(1.e4f),F(0),smooth(.35f,.7f,land_of.stream)):ray*r*(1.f/(2.f*fan)),lee=smooth(4.f*tall+60.f,10.f,line);      // line: metres from the middle of the nearest valley
    const F storm=sat(.52f+.42f*(u*s.wx+v*s.wy)/sqrtF(sq(u)+sq(v)+.06f*s.R*s.R)+.55f*n(640.f,21)-.75f*lee);                                                                // how hard the sea cuts here
    const F wall=tall*storm*(1.f+.30f*n(210.f,22));
    // Eroded ridges and offshore stacks have disjoint support.
    // Shore crossings still calculate both shapes before selection.
    F h=0,rib=0;
    if(any(d>0.f)){
        const F gully=8.f*n(97.f,25)+3.5f*n(43.f,23)+n(17.f,24);      // the wall is cut by gullies and stands forward in ribs
        // the land
        const F in_=hi(0.f,d),up=sat(in_/hi(1.f,edge)),dome=.55f*ease(up)+.45f*up*(2.f-up),bow=.35f*n(700.f,4);
        const float big=.62f*s.R;const F r1=sq(1.f-absF(1.5f*n(.62f*big,10)+.4f*bow)),r2=sq(1.f-absF(1.6f*n(.27f*big,11)))*sat(r1*1.5f),r3=sq(1.f-absF(1.6f*n(.115f*big,14)))*sat(r2*1.6f),r4=(1.f-absF(1.6f*n(.05f*big,15)))*sat(r3*1.6f);
        const F bench=grown?12.f+storm*(8.f+9.f*n(170.f,37)):F(0);      // before the cliff lies the bench of rock that the waves have cut; the mountain begins behind it
        const Slope top=grown?slope(s,land_of,u,v,d,(24.f*(1.f-storm)+bench)*(1.f-deep),width):Slope{};
        const F peak=grown?top.h:1.42f*s.H*dome*(.22f+.42f*r1+.24f*r2+std::min(1.f,.07f*s.R/s.H)*(.11f*r3+.05f*r4));
        const F vale=grown?F(0):ease(sat((52.f+.34f*in_-line)/(46.f+.30f*in_)))*smooth(.85f,.45f,up);
        const F part=sat((.30f-ray)*(1.f/.28f)),turn=.12f*s.R*(1.f+.42f*ring)*part*(1.f-part)*(12.f*fan/.28f)/r,side=.42f*s.R*run/r,near_=in_/sqrtF(1.f+sq(turn)+sq(side));      // along the side of a bay the shore runs inland: the true way to it is shorter than the way outwards
        const F cliff=wall*smooth(0.f,1.f,(near_-bench+(grown?.6f:1.f)*gully*storm)/(grown?4.f+.42f*wall:9.f+1.45f*wall)),foot=(1.f-storm)*(3.2f*share(in_*(1.f/26.f))+.035f*lo(in_,600.f))+(grown?storm*2.3f*share(in_*(1.f/7.f)):F(0));
        if(grown){      // the sea cuts back what is lower than its cliff; behind it the land goes on as it is
            const F low=cliff+foot,lift=.5f*(low-peak+sqrtF(sq(low-peak)+sq(.3f*low)))*(1.f-deep);h=flows(s,u,v,peak+lift,sat(lift*.12f)*(s.cool?.40f:1.f)*smooth(9.f,30.f,peak+lift),width);
        }else{
        h=cliff+foot+peak+1.2f*n(60.f,12)*smooth(20.f,120.f,in_)+.30f*n(14.f,13)*smooth(4.f,40.f,in_);
        h=h-.66f*vale*hi(0.f,h-2.f-.03f*in_)*(1.f-.55f*storm*smooth(260.f,40.f,in_));                                                         // on the weather side the valleys end above the sea
        h=flows(s,u,v,h,smooth(.10f,.62f,n(350.f,17)+.45f*n(92.f,20))*smooth(9.f,30.f,h),width);
        }
        rib=mask(grown?top.rib:sat(.46f*r1+.30f*sat(r2*1.4f)+.24f*sat(r3*1.6f))*(1.f-.8f*vale),d>0.f);
        h=h+hi(F(-1.4f),F(-1.4f)+.12f*in_)*smooth(12.f,0.f,in_)*(1.f-storm);
    }
    if(!all(d>0.f)){
        // the sea floor before it: it begins at the height where the land ends, and what stands in the water stands away from the shore
        const F shelf=-1.4f*(1.f-storm*smooth(6.f,0.f,e))-.022f*lo(e,420.f)-.10f*hi(0.f,e-420.f)-.55f*sq(hi(0.f,e-420.f))/(hi(0.f,e-420.f)+240.f);
        const F shore=smooth(210.f,10.f,e),skerry=5.2f*smooth(.30f,.85f,n(58.f,31)+.35f*n(19.f,32))*shore*smooth(3.f,24.f,e)*(.35f+.65f*storm);
        const F stand=smooth(.36f,.80f,n(128.f,33)+.12f*n(31.f,34))*smooth(18.f,45.f,e)*smooth(330.f,190.f,e)*storm,stack=stand*(1.4f+.50f*wall*(1.f+.25f*n(23.f,35)));
        const F out=shelf+skerry+stack+.6f*n(11.f,36)*shore*smooth(0.f,8.f,e);
        h=sel(d>0.f,h,out);
    }
    Far far{};if(grown){far.rain=land_of.rain;far.lava=land_of.lava;}
    return {h,smooth(500.f+.8f*s.R+1500.f,500.f,e),F(0.f),rib,far};
}
#else
;
#endif
// Both a root at one site and a ray across the island stand on
// the same thickness of clasts above the coral bed.
inline F retainedClasts(F coral){return 1.f-.92f*coral;}
// Sample the terrain and rainfall before any incision or screen filter.
// This path is shared by the land server, the pressure search and the
// shaded ray. It uses no eye position, camera time or material palette.
#ifdef PART_FRAME
inline runoff::Network survey(const Isle& s){
    const auto *g=s.grown;
    const float r=g?.5f*std::max(g->wide,g->tall)*g->cell+2.f*g->cell:
                      (1.55f*s.core*s.R+2.f*s.shift+80.f);
    const float x=g?g->left+.5f*(g->wide-1)*g->cell:s.ox;
    const float y=g?g->low+.5f*(g->tall-1)*g->cell:s.oy;
    const int size=std::clamp(16*int(std::ceil((2.f*r/12.f)/16.f)),96,240);
    const float step=2.f*r/size;
    runoff::Network map(size,step);
    alignas(64) float row[16],col[16],height[16],rain[16],loss[16];
    constexpr int lanes=sizeof(F)/sizeof(float);
    for(int j=0;j<size;j++)for(int i=0;i<size;i+=lanes){
        // Vary the sampling points within their own control volumes so
        // flow on a nearly level beach has no preferred grid azimuth.
        for(int k=0;k<lanes;k++){
            const uint32_t id=uint32_t(j*size+i+k);
            col[k]=x-r+step*(float(i+k)+.24f+.52f*part(s.seed,2*id));
            row[k]=y-r+step*(float(j)+.24f+.52f*part(s.seed,2*id+1));
        }
        F u,v;std::memcpy(&u,col,sizeof(F));std::memcpy(&v,row,sizeof(F));
        const auto dry=s.cool?crag(s,u,v,F(0),false,true):ground(s,u,v,F(0),false,true);
        const F h=dry.h;
        // The archived map includes rain on old lava. A surveyed place
        // that predates it has wind, temperature and topography instead.
        // Windward ascent raises rainfall. Fresh lava admits more water
        // to the aquifer before it can feed a surface stream.
        const F side=((u-x)*s.wx+(v-y)*s.wy)/(r*.6f);
        const F rainHere=g?dry.far.rain:(1.f+smooth(0.f,740.f,h))*(1.15f+.94f*sat(.5f+.5f*side));
        const F absorption=sat(.65f+.29f*dry.far.lava+.17f*dry.sand);
        std::memcpy(height,&h,sizeof(F));std::memcpy(rain,&rainHere,sizeof(F));std::memcpy(loss,&absorption,sizeof(F));
        for(int k=0;k<lanes;k++)map.at[j*size+i+k]={col[k],row[k],height[k],rain[k],loss[k]};
    }
    map.route();
    return map;
}
inline void route(const Isle& s,const runoff::Network& net,runoff::Channels& out){
    out.build(net,[&](std::vector<runoff::Channels::Station>& samples){
        constexpr int lanes=sizeof(F)/sizeof(float);
        for(size_t i=0;i<samples.size();i+=lanes){
            F u,v;
            const int count=std::min<size_t>(samples.size()-i,lanes);
            for(int j=0;j<lanes;j++){
                const auto& p=samples[i+std::min(j,count-1)];
                u.v[j]=p.x;v.v[j]=p.y;
            }
            const auto bed=s.cool?crag(s,u,v,F(0),false,true):ground(s,u,v,F(0),false,true);
            for(int j=0;j<count;j++){
                auto& p=samples[i+j];p.z=bed.h.v[j];p.sand=bed.sand.v[j];
            }
        }
    });
}
#endif
// A longitudinal section's bank has a smooth cubic cross section.
// Integrate the same profile over the receiver instead of turning
// channels off when they get narrower than a pixel.
struct Reach {
    F wet=0,cover=0,margin=0,depth=0,half=0,cut=0,volume=0;
    V velocity{0};
};
IN_FRAME const runoff::Channels& drainage(const Isle& s)
#ifdef PART_FRAME
{
    auto& p=*s.drains;
    std::call_once(p.once,[&]{if(s.H>0.f&&s.core>0.f)route(s,survey(s),p.water);});
    return p.water;
}
#else
;
#endif

IN_FRAME Reach channel(const Isle& s,const runoff::Channels& map,F u,F v,F width,Ground& base)
#ifdef PART_FRAME
{
    Reach found;
    if(!map.n)return found;
    const bool narrow=::peri::all(width<.125f*map.step);
    const int n=narrow?4*map.n:map.n;
    const auto& begin=narrow?map.first:map.start;
    const auto& ids=narrow?map.near:map.index;
    const float inv=(narrow?4.f:1.f)/map.step;
    const F x=(u-map.x0)*inv,y=(v-map.y0)*inv;
    Mask pending=(x>0.f)&(x<float(n))&(y>0.f)&(y<float(n))&(base.w>0.f);
    if(!pending)return found;
    const F bin=floorF(x)+floorF(y)*float(n);
    const F span=hi(.0002f,width);
    F contact(1.e20f),reach(0),stage(0),bank(0),tx(0),ty(0),speed(0);
    while(pending){
        const int i=int(bin.v[__builtin_ctz(unsigned(pending))]);
        const Mask group=pending&(absF(bin-float(i))<.5f);
        pending&=~group;
        for(uint32_t k=begin[i];k<begin[i+1];++k){
            const auto& q=map.segments[ids[k]];
            const F a=u-q.a.x,b=v-q.a.y;
            const F t=sat((a*q.dx+b*q.dy)*q.inv);
            const F d2=sq(a-t*q.dx)+sq(b-t*q.dy);
            auto along=[&](float l,float r){return l+(r-l)*t;};
            const F half=along(q.a.half,q.b.half),side=2.2f*along(q.a.cut,q.b.cut);
            // Equal bin overlaps use the identical segment order.
            Mask take=group&(d2<sq(half+side+lo(.5f*span,F(map.step))))&(half>0.f);
            if(!take)continue;
            const F distance=sqrtF(d2)-half;
            take&=distance<contact;
            if(!take)continue;
            contact=sel(take,distance,contact);
            reach=sel(take,half,reach);
            bank=sel(take,side,bank);
            stage=sel(take,along(q.a.z,q.b.z),stage);
            found.depth=sel(take,along(q.a.depth,q.b.depth),found.depth);
            speed=sel(take,along(q.a.speed,q.b.speed),speed);
            tx=sel(take,F(q.tx),tx);ty=sel(take,F(q.ty),ty);
        }
    }
    const Mask active=reach>0.f;
    if(!active)return found;
    // Signed primitive of the strip. Integrate both banks, even when
    // both cross a single receiver. A zero width is a point sample.
    F away=mask(contact+reach,active),loEdge=away-.5f*span,hiEdge=away+.5f*span;
    auto integral=[&](F a){
        const F d=absF(a),t=sat((d-reach)/hi(.0001f,bank));
        const F side=bank*(t-t*t*t*(1.f-.5f*t));
        return sel(a>0.f,lo(reach,d)+side,0.f-(lo(reach,d)+side));
    };
    const F sharp=ease(sat(1.f-contact/hi(.0001f,bank)));
    F wet=sat((lo(reach,hiEdge)-hi(0.f-reach,loEdge))/span);
    F weight=sel(width>0.f,sat((integral(hiEdge)-integral(loEdge))/span),sharp);
    // Receiving area cannot exceed the length of the contributing
    // reach. Very wide footprints are held by the surface integral.
    // The sea already occupies a submerged cross-section. As its
    // column becomes as deep as the inflow, release that section to
    // the receiving tide. Never build an artificial bank above it.
    const F dilute=ease(sat((0.f-base.h)/hi(.0001f,found.depth)));
    const F length=lo(1.f,map.step/span)*(1.f-dilute);
    found.cover=mask(hi(wet,weight)*length,active);
    found.wet=mask(wet*length,active);
    found.half=reach;
    found.margin=mask(contact,active);
    found.volume=mask(2.f*hi(0.f,reach-found.depth)*found.depth*speed,active);
    found.velocity=(V(s.east)*tx+V(s.north)*ty)*speed;
    const F relief=lo(stage,hi(0.f,base.h+.18f))-base.h;
    found.cut=mask(found.cover*relief,active);
    base.h=base.h+found.cut;
    base.rib=base.rib*(1.f-found.cover);
    base.sand=base.sand*(1.f-found.wet);
    return found;
}
#else
;
#endif
// Bound the precomputation by the size of the source chart. The
// underlying field has no distant colours or estimated reef cover.
// Each interval is partitioned into real, equal-area sample columns.
// The same two endpoints that cut the bed deposit the area of
// water and both banks in every crossed surface cell. The first
// moments travel with their own area, even for sub-cell headwaters.
struct ChannelIntegral {
    double wet=0,cover=0,level=0,depth=0,width=0,east=0,north=0,volume=0;
    using Ribbon=footprint::Ribbon;
    static Ribbon make(const runoff::Segment& s){
        return {{s.a.x,s.a.y},{s.b.x,s.b.y},s.a.half,s.b.half,2.2*s.a.cut,2.2*s.b.cut};
    }
    void add(const runoff::Segment& s,Ribbon::Integral m){
        const auto both=m.inside+m.fringe;
        wet+=m.inside.area();cover+=both.area();
        level+=both.apply(s.a.z,s.b.z);
        width+=m.inside.apply(s.a.half,s.b.half);
        depth+=m.inside.apply(s.a.depth,s.b.depth);
        const double rate=m.inside.apply(s.a.speed,s.b.speed);
        east+=rate*s.tx;north+=rate*s.ty;
        volume+=m.inside.apply(s.a.flux(),s.b.flux());
    }
    template<class Put> static void sweep(const runoff::Channels& map,double extent,int n,Put&& put){
        const double pitch=2.*extent/n;
        auto cell=[&](double v){return std::clamp(int(std::floor((v+extent)/pitch)),0,n-1);};
        for(const auto& row:map.segments){
            const auto bar=make(row);const auto bounds=bar.bounds();
            const int x0=cell(bounds.x0),x1=cell(bounds.x1),y0=cell(bounds.y0),y1=cell(bounds.y1);
            for(int j=y0;j<=y1;++j)for(int i=x0;i<=x1;++i){
                const double x=i*pitch-extent,y=j*pitch-extent;
                const auto m=bar.measure({x,y,x+pitch,y+pitch});
                if(m.inside.area()+m.fringe.area()>0.)put(i,j).add(row,m);
            }
        }
    }
};
struct Soundings {
    static constexpr int side=64,sub=4;
    using Sheet=footprint::AreaSheet<19>;
    Sheet table;
    double lowest=1.,highest=0.;
    static float pitch(const Isle& s){return 2.f*s.reach/side;}
    Soundings(const Isle& s,const runoff::Channels& map){
        const float spacing=pitch(s)/sub;
        constexpr int lanes=sizeof(F)/sizeof(float);
        static_assert((side*sub)%lanes==0);
        std::vector<ChannelIntegral> water(side*side);
        ChannelIntegral::sweep(map,s.reach,side,[&](int i,int j)->ChannelIntegral&{return water[j*side+i];});
        const double inv=1./(double(pitch(s))*pitch(s));
        table=Sheet(side,side,[&](int row,Sheet::Value* out){
            for(int j=0;j<sub;j++)for(int x=0;x<side*sub;x+=lanes){
                alignas(64) float columns[16];
                for(int l=0;l<lanes;l++)columns[l]=(x+l+.5f)*spacing-s.reach;
                F a;std::memcpy(&a,columns,sizeof(F));
                const F b((row*sub+j+.5f)*spacing-s.reach);
                Ground q=s.cool?crag(s,a,b,F(0),false,true):ground(s,a,b,F(0),false,true);

                for(int l=0;l<lanes;l++){
                    auto& p=out[(x+l)/sub];
                    const double cover=q.w.v[l]/double(sub*sub);
                    const double u=columns[l],v=b.v[l];
                    if(u*u+v*v>=double(s.reach)*s.reach)continue;
                    if(!(cover>0.))continue;
                    const double height=q.h.v[l],sand=q.sand.v[l];
                    if(height>0.){
                        p[0]+=cover;
                        p[1]+=cover*height;
                        p[2]+=cover*sand;
                        p[3]+=cover*q.far.rain.v[l];
                        p[4]+=cover*q.far.lava.v[l];
                        p[5]+=cover*q.rib.v[l];
                    }else{
                        const double h=-height;
                        // Bounded depth coordinate resolves the first
                        // few metres even across a very deep channel.
                        const double t=1./(1.+h*.125);
                        lowest=std::min(lowest,t);highest=std::max(highest,t);
                        p[6]+=cover;p[7]+=cover*h;
                        p[8]+=cover*t;p[9]+=cover*t*t;
                        p[10]+=cover*t*t*t;p[11]+=cover*sand;
                    }
                }
            }
            // Contacts are an area, not another colour on the bed.
            // At a junction the same square metre can only occur once.
            for(int i=0;i<side;i++){
                auto& p=out[i];const auto& bank=water[row*side+i];
                if(!(bank.cover>0.))continue;
                const double dry=p[0],domain=dry+p[6];
                const double rate=std::min(inv,domain/bank.cover);
                const double wet=bank.wet*rate,cover=bank.cover*rate;
                if(!(cover>0.))continue;
                const double take=std::max(0.,wet-dry);
                if(take>0.&&p[6]>0.){
                    const double retain=std::max(0.,1.-take/p[6]);
                    for(int j=6;j<12;j++)p[j]*=retain;
                    p[0]+=take;
                }
                const double keep=dry>0.?std::max(0.,1.-cover/dry):0.;
                p[1]=p[1]*keep+rate*bank.level;
                p[2]*=dry>0.?std::max(0.,1.-wet/dry):0.;
                p[5]*=keep;
                p[12]=wet;p[13]=cover;p[14]=rate*bank.depth;p[15]=rate*bank.width;
                p[16]=rate*bank.east;p[17]=rate*bank.north;p[18]=rate*bank.volume;
            }
        });
    }
};
IN_FRAME void measure(const Isle& s,const runoff::Channels& map,F u,F v,F width,Ground& base,Reach& flow)
#ifdef PART_FRAME
{
    const float inv=1.f/Soundings::pitch(s);
    // Transition in units of measured support, never distance to the eye.
    const F blend=smooth(.5f,1.5f,width*inv);
    const Mask active=blend>0.f;
    if(!active)return;
    auto& p=*s.drains;
    std::call_once(p.buildSheet,[&]{p.sheet=std::make_shared<Soundings>(s,map);});
    const auto& chart=*static_cast<const Soundings*>(p.sheet.get());
    unsigned bits=unsigned(active);
    while(bits){
        const int l=__builtin_ctz(bits);bits&=bits-1;
        const double x=double(u.v[l])*inv+.5*Soundings::side,y=double(v.v[l])*inv+.5*Soundings::side;
        const double radius=.5*double(width.v[l])*inv;
        const auto m=chart.table.sum(x-radius,y-radius,x+radius,y+radius);
        const double area=4.*radius*radius;
        const double dry=std::clamp(m[0],0.,area),sea=std::clamp(m[6],0.,area-dry);
        const double occupied=dry+sea;
        base.w.v[l]+=blend.v[l]*(float(occupied/area)-base.w.v[l]);
        if(occupied<1.e-10)continue;
        auto& f=base.far;
        const float amount=blend.v[l];
        auto put=[&](F& value,double measured){
            const float out=value.v[l];value.v[l]=out+amount*(float(measured)-out);
        };
        // The remaining area is the background, including the open sea
        // beyond the edge of this chart. It carries no island colour.
        f.coarse.v[l]=amount;
        f.land.v[l]=float(dry/area);
        f.wet.v[l]=float(sea/std::max(1.e-10,area-dry));
        const double inverse=1./std::max(1.e-10,dry+sea);
        put(base.h,(m[1]-m[7])*inverse);
        put(base.rib,m[5]*inverse);
        if(dry>1.e-10){
            put(f.rain,m[3]/dry);put(f.lava,m[4]/dry);
            put(base.sand,m[2]/dry);
        }else put(base.sand,m[11]*inverse);
        if(sea>1.e-10&&chart.lowest<=chart.highest){
            f.depth.v[l]=float(m[7]/sea);
            f.sand.v[l]=float(std::clamp(m[11]/sea,0.,1.));
            // Positive two-node Gaussian rule for the optical path.
            // Its first three moments are the sums of the same columns,
            // including the between-column variance at mixed depths.
            const double a=std::clamp(m[8]/sea,chart.lowest,chart.highest),b=m[9]/sea,c=m[10]/sea;
            const double var=std::max(0.,b-a*a);
            double near=a,far=a,first=1.;
            if(var>1.e-10){
                const double trace=(c-a*b)/var;
                const double delta=std::sqrt(std::max(0.,trace*trace-4.*(trace*a-b)));
                near=std::clamp(.5*(trace+delta),a,chart.highest);
                far=std::clamp(.5*(trace-delta),chart.lowest,a);
                if(near>far)first=(a-far)/(near-far);
            }
            auto depth=[](double t){return float(8.*(1./t-1.));};
            f.shallow.v[l]=depth(near);f.deep.v[l]=depth(far);f.first.v[l]=float(first);
        }
        put(flow.wet,m[12]*inverse);put(flow.cover,m[13]*inverse);
        if(m[12]>1.e-10){
            put(flow.depth,m[14]/m[12]);put(flow.half,m[15]/m[12]);
            const V velocity=(V(s.east)*float(m[16])+V(s.north)*float(m[17]))*float(1./m[12]);
            put(flow.velocity.x,velocity.x.v[l]);put(flow.velocity.y,velocity.y.v[l]);put(flow.velocity.z,velocity.z.v[l]);
            put(flow.volume,m[18]/m[12]);
        }
    }
}
#else
;
#endif
// Sets the height of the ground (over the sea) where an island stands. head: the height without it. Returns the island's share.
template<bool slopes> inline F raise(const double* xyz,V p,F width,F& head,V* g,F& sand,F* rib=nullptr,F* cool=nullptr,Far* far=nullptr,Reach* river=nullptr){
    const auto& all=chart();
    struct Free {float at[3]{1.e9f,1.e9f,1.e9f},way=0.f;};static thread_local Free seen[256];      // a cube of 4 km round the eye, and how far from its middle the first island begins
    const float cube[3]={float(std::floor(xyz[0]*2.5e-4)),float(std::floor(xyz[1]*2.5e-4)),float(std::floor(xyz[2]*2.5e-4))};
    Free& open=seen[(uint32_t(int(cube[0]))*73856093u^uint32_t(int(cube[1]))*19349663u^uint32_t(int(cube[2]))*83492791u)>>7&255u];
    if(open.at[0]!=cube[0]||open.at[1]!=cube[1]||open.at[2]!=cube[2]){double way=1.e7;for(const auto& s:all.all){const double x=(cube[0]+.5)*4000.-s.x*1.e7,y=(cube[1]+.5)*4000.-s.y*1.e7,z=(cube[2]+.5)*4000.-s.z*1.e7;way=std::min(way,std::sqrt(x*x+y*y+z*z)-double(s.reach));}
        open={{cube[0],cube[1],cube[2]},float(way*.999-3480.)};}
    // Include the furthest corner of the footprint. A pixel with
    // its centre in open water can still contain a whole island.
    const F reach=width*.70710683f;
    if(open.way>0.f&&::peri::all(dot(p,p)<sq(hi(0.f,F(open.way)-reach))))return F(0.f);
    auto sources=all.candidates(xyz,p,reach);
    F share_(0);
    uint32_t id;
    while(sources.next(id)){const auto& s=all.all[id];
        const V to=p+V(float(xyz[0]-s.x*1.e7),float(xyz[1]-s.y*1.e7),float(xyz[2]-s.z*1.e7));
        const F d2=dot(to,to);
        const auto centre=d2<sq(F(s.reach));
        const auto wide=(d2<sq(F(s.reach)+reach))&(width>.5f*Soundings::pitch(s));
        if(!any(centre|wide))continue;
        const F u=dot(V(s.east),to),v=dot(V(s.north),to);const auto shape=[&](F a,F b,bool centre=false){
            return s.cool?crag(s,a,b,width,centre,centre&&far):ground(s,a,b,width,centre,centre&&far);
        };
        auto a=shape(u,v,true);
        a.w=mask(a.w,centre);
        if(!any((a.w>0.f)|wide))continue;
        const auto& map=drainage(s);
        Reach q=channel(s,map,u,v,width,a);
        measure(s,map,u,v,mask(width,wide),a,q);
        if(!any(a.w>0.f))continue;
        if(cool&&s.cool)*cool=hi(*cool,mask(F(1.f),a.w>0.f));
        const F own=mix(head,a.h,a.w),take=sel(own>head,F(1.f),1.f-smooth(0.f,.3f,share_));      // where two islands meet the higher ground stands
        if constexpr(slopes){const F t=hi(.4f,.35f*width),per=1.f/t;auto b=shape(u+t,v),c=shape(u,v+t);
            Reach bx=channel(s,map,u+t,v,width,b),by=channel(s,map,u,v+t,width,c);
            measure(s,map,u+t,v,width,b,bx);measure(s,map,u,v+t,width,c,by);
            const V dh=V(s.east)*((b.h-a.h)*per)+V(s.north)*((c.h-a.h)*per),dw=V(s.east)*((b.w-a.w)*per)+V(s.north)*((c.w-a.w)*per);      // over the width of the footprint: what is finer than that evens out
            for(int k=0;k<4;++k)g[k]=sel(a.w>0.f,mix(g[k],g[k]*(1.f-a.w)+dh*a.w+dw*(a.h-head),take),g[k]);}
        if(river){
            const auto replace=(a.w>0.f)&(take>0.f);
            const F selected=mask(a.w*take,replace);
            river->cover=mix(river->cover,q.cover,selected);
            river->wet=mix(river->wet,q.wet,selected);
            river->cut=mix(river->cut,q.cut,selected);
            river->half=sel(replace,q.half,river->half);
            river->depth=sel(replace,q.depth,river->depth);
            river->volume=sel(replace,q.volume,river->volume);
            river->margin=sel(replace,q.margin,river->margin);
            river->velocity=sel(replace,q.velocity,river->velocity);
        }
        head=sel(a.w>0.f,mix(head,own,take),head);share_=hi(share_,a.w);sand=hi(sand,mask(a.sand,a.w>0.f));if(rib)*rib=hi(*rib,a.rib*a.w);
        if(far){
            // The same exposed owner supplies height, wet area and
            // optical moments when the charts of two islands overlap.
            const F own=mask(take,a.w>0.f);
            far->rain=mix(far->rain,a.far.rain,own);
            far->lava=mix(far->lava,a.far.lava,own);
            const F total=mix(far->coarse,a.far.coarse,own);
            const F part=(own*a.far.coarse)/hi(1.e-12f,total);
            far->coarse=total;
            far->land=mix(far->land,a.far.land,part);
            far->wet=mix(far->wet,a.far.wet,part);
            far->depth=mix(far->depth,a.far.depth,part);
            far->shallow=mix(far->shallow,a.far.shallow,part);
            far->deep=mix(far->deep,a.far.deep,part);
            far->sand=mix(far->sand,a.far.sand,part);
            far->first=mix(far->first,a.far.first,part);
        }
    }
    return share_;
}
// Which island is in reach of these rays: fn(isle, metres east, metres north, near enough).
template<class Fn> inline void each(const double* xyz,V p,Fn fn){
    const auto& all=chart();
    auto sources=all.candidates(xyz,p);
    uint32_t id;
    while(sources.next(id)){const auto& s=all.all[id];const V to=p+V(float(xyz[0]-s.x*1.e7),float(xyz[1]-s.y*1.e7),float(xyz[2]-s.z*1.e7));
        const F in=sel(dot(to,to)<s.reach*s.reach,F(1.f),F(0.f));if(any(in>0.f))fn(s,dot(V(s.east),to),dot(V(s.north),to),in);}
}
// Share of the open sea's waves that the reef keeps out: calm behind the ring, less so opposite a pass.
inline F calm(const double* xyz,V p){
    F still(0);if(!on())return still;
    each(xyz,p,[&](const Isle& s,F u,F v,F in){
        if(s.cool)return;
        const F r=sqrtF(sq(u)+sq(v)+1.f),c=u/r,t=v/r;F x=c,y=t,ring=0;
        for(int k=0;k<5;++k){const F a=x*c-y*t;y=x*t+y*c;x=a;ring=ring+(x*s.a[k]+y*s.b[k]);}
        const F e=r-s.R*(1.f+.42f*ring);F open=0;for(int k=0;k<3;++k)open=hi(open,mask(smooth(2.2f*s.pass,.5f*s.pass,absF(c*s.py[k]-t*s.px[k])*r),c*s.px[k]+t*s.py[k]>0.f));
        still=hi(still,in*smooth(-40.f-.25f*s.width,-1.1f*s.width,e)*(1.f-.55f*open*smooth(-6.f*s.width,-s.width,e)));});
    return still;
}
// 1 where the ground belongs to an island of the cool sea.
inline F cool(const double* xyz,V p){F got(0);if(chart().anyCool)each(xyz,p,[&](const Isle& s,F,F,F in){if(s.cool)got=hi(got,in);});return got;}
// The colour of the old flows in a bare wall, the same ones that flows() lets stand out: each has its own tone, a dark solid body and a top of rusty rubble, thin sheets run through them. wall: how bare and steep it is. They thin out before they are finer than the picture.
inline V beds(V rock,const double* xyz,V p,F up,F width,F wall){
    const float flow=17.f,sheet=2.9f;const F thick=smooth(.7f*flow,.2f*flow,width),thin=smooth(.8f*sheet,.2f*sheet,width);if(!any((wall>0.f)&(thick>0.f)))return rock;
    F tone(0),rust(0);
    each(xyz,p,[&](const Isle& s,F u,F v,F in){if(!s.cool&&!s.grown)return;
        const auto n=[&](float size,uint32_t k){return grain(u*(1.f/size),v*(1.f/size),s.seed*2654435761u+k*0x3c6ef372u);};
        const F level=up+.055f*(u*s.wx+v*s.wy)+34.f*n(1300.f,19)+13.f*n(290.f,16)+5.f*n(83.f,18)+uneven(s,up,u*s.wy-v*s.wx),along=(u*s.wy-v*s.wx)*(1.f/170.f),fine=grain(level*(1.f/sheet),along*1.7f,s.seed+302u)*thin;
        const F lift=level*(1.f/flow)+.07f*fine,low=floorF(lift),t=lift-low,own=grain(low*.73f+.5f,along*.8f,s.seed+301u),top=smooth(.76f,.84f,t)*smooth(1.f,.97f,t);
        tone=sel(in>0.f,(.75f*own+.45f*top-.09f)*thick+.40f*fine,tone);rust=sel(in>0.f,top*smooth(.05f,.65f,own)*thick,rust);});
    const V bare=rock*(1.f+.42f*wall*tone);return mix(bare,bare*V(1.42f,1.02f,.80f),.45f*rust*wall);
}
// Ground of an island that holds soil: 0 on bare sand. h: metres over the sea.
inline F soil(F h){return smooth(2.9f,4.4f,h);}
// Palms and the first creepers stand on the sand itself, above the highest wash.
inline F shrub(F h){return smooth(1.55f,3.3f,h);}
// A planted root and the integrated ground use the same height and
// the same dry or cool establishment curve. On a low beach the palms
// can claim a larger fraction than the exposed soil.
inline F initialGrowth(F head,F chill){
    return sel(chill>0.f,smooth(5.f,16.f,head),shrub(head));
}
inline float livingShare(float head,float green,double x,double y,double z){
    if(green>=1.f)return green;
    return std::max(green,float(biosphere::islandGrove(x,y,z,head).share));
}
// The same for one point, for roots, seeds and stones. out: green share, island share, height over the sea. False: no island here.
inline bool Chart::living(double x,double y,double z,float* out){
    static thread_local double old[3]{};static thread_local float kept[3]{};static thread_local bool cold=false;static thread_local float crest=0;
    if(old[0]!=x||old[1]!=y||old[2]!=z){old[0]=x;old[1]=y;old[2]=z;kept[0]=kept[1]=kept[2]=0;cold=false;
        const double k=1.e7/std::sqrt(x*x+y*y+z*z),q[3]={x*k,y*k,z*k};
        if(chart().index.occupied(at(q[0],q[1],q[2]))){F head(-4000.f),sand(0),chill(0),ribs(0);const F w=raise<false>(q,V(0.f),F(0.f),head,nullptr,sand,&ribs,&chill),g=initialGrowth(head,chill);
            float a[sizeof(F)/4];std::memcpy(a,&g,sizeof a);kept[0]=a[0];std::memcpy(a,&w,sizeof a);kept[1]=a[0];std::memcpy(a,&head,sizeof a);kept[2]=a[0];
            std::memcpy(a,&chill,sizeof a);cold=a[0]>0.f;std::memcpy(a,&ribs,sizeof a);crest=a[0];if(kept[1]>0.f&&!cold)kept[0]=livingShare(kept[2],kept[0],x,y,z);
            kept[0]*=kept[1];}}
    out[0]=kept[0];out[1]=kept[1];out[2]=kept[2];biosphere::islandCool=cold;biosphere::islandRib=crest;return kept[1]>0.f;
}
inline double ecologyRamp(double a){a=std::clamp(a,0.,1.);return a*a*(3.-2.*a);}
inline F ecologyRamp(F a){return ease(sat(a));}
// Plants of the wet tropics instead of the empty sea floor of the plant map.
// lat2: square of the sine of the latitude; only the cool islands ask it. Tussock grass and moss; light wood only where the year is mild.
template<class T,class Pools> inline void settleCool(Pools& g,T green,T share_,T lat2){
    const T t=T(28.7)-T(14.9)*lat2-T(35.3)*lat2*lat2,mild=ecologyRamp((t-T(1.))*T(1./8.)),wood=ecologyRamp((t-T(9.))*T(1./6.));
    const auto put=[&](auto& v,T want){v=v+(green*want-v)*share_;};
    put(g.conifer,T(.16)*wood);put(g.deciduous,T(.22)*wood);put(g.humid,T(0.));put(g.savanna,T(0.));put(g.grass,T(.16)+T(.52)*mild-T(.26)*wood);put(g.tundra,T(.58)-T(.50)*mild);put(g.scrub,T(.03)+T(.07)*mild);put(g.sedges,T(.13));
}
template<class T,class Pools> inline void settle(Pools& g,T green,T share_){
    const auto put=[&](auto& v,float want){v=v+(green*T(want)-v)*share_;};
    put(g.conifer,0.f);put(g.deciduous,.06f);put(g.humid,.76f);put(g.savanna,.05f);put(g.grass,.10f);put(g.tundra,0.f);put(g.scrub,.02f);put(g.sedges,.06f);
}
template<class Pools> inline void settle(V n,Pools& g,const double* origin,V dp){
    // Use the very same metre chart as the hit. Converting a normal to
    // a ten-million-metre float coordinate drops up to a metre of detail
    // before the first vegetation test, at any camera magnification.
    F head(-4000.f),sand(0),chill(0);
    const F w=raise<false>(origin,dp,F(0.f),head,nullptr,sand,nullptr,&chill);
    if(!any(w>0.f))return;
    F green=initialGrowth(head,chill);
    unsigned palms=(chill<.5f)&(w>0.f)&(green<1.f);
    while(palms){
        const int i=__builtin_ctz(palms);palms&=palms-1u;
        green.v[i]=livingShare(head.v[i],green.v[i],origin[0]+dp.x.v[i],
                                      origin[1]+dp.y.v[i],origin[2]+dp.z.v[i]);
    }
    if(any((chill<.5f)&(w>0.f)))settle<F>(g,green,mask(w,chill<.5f));
    if(any(chill>0.f))settleCool<F>(g,green,mask(w,chill>0.f),sq(biosphere::latitude(n)));
}
template<class Pools> inline void settle(V n,Pools& g){
    constexpr double zero[3]={};
    settle(n,g,zero,n*1.e7f);
}
}
namespace rockCoast {
struct Spot {F crag=F(0.f),storm=F(0.f);};      // crag: belongs to such a coast; storm: 0 lee side, 1 open to the weather
inline Spot at(const double* xyz,V p){
    Spot o;if(!isles::on()||!isles::chart().anyCool)return o;
    isles::each(xyz,p,[&](const isles::Isle& s,F u,F v,F in){if(!s.cool)return;
        const F side=sat(.52f+.42f*(u*s.wx+v*s.wy)/sqrtF(sq(u)+sq(v)+.06f*s.R*s.R));
        o.crag=hi(o.crag,in);o.storm=sel(in>0.f,side,o.storm);});
    return o;
}
} // namespace rockCoast
