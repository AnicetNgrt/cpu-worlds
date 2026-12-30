#pragma once
#include "parts.hpp"
// Included in peri::geo before Frame. Islands of the warm deep sea, from one list that the game server reads too (server/isles.mjs, same numbers).
// A line of the list: x y z (unit direction) R (radius of the reef ring, m) H (height of the mountain, m; 0 = atoll) core (share of R that is mountain) seed.
// All else follows from the seed: outline, passes, sand islets on the ring, sandbars, reef heads, valleys. Off (no list): nothing is asked.
namespace isles {
struct Isle {double x,y,z;float R,H,core;uint32_t seed;float sea;bool cool;Vec east,north;float reach,sink,width,shift,pass,ox,oy,wx,wy;float a[6],b[6],c[6],d[6],px[3],py[3];};
inline float part(uint32_t seed,uint32_t k){uint32_t q=(seed^(k*0x9e3779b9u))*0x85ebca6bu;q^=q>>13;q*=0xc2b2ae35u;q^=q>>16;return float(q>>8)*(1.f/16777216.f);}
struct Chart {
    static constexpr int N=256;
    std::vector<Isle> all;std::vector<std::array<uint16_t,14>> lists;      // small islands stand close: more than six can reach into one cell
    std::vector<uint16_t> cell;
    static int at(double x,double y,double z){
        const double a[3]={x,y,z};int m=std::abs(x)>std::abs(y)?(std::abs(x)>std::abs(z)?0:2):(std::abs(y)>std::abs(z)?1:2);
        const double q=1./std::max(1.e-9,std::abs(a[m]));const auto k=[&](double v){return std::clamp(int((v*q+1.)*.5*N),0,N-1);};
        return ((m*2+(a[m]<0))*N+k(a[(m+1)%3]))*N+k(a[(m+2)%3]);
    }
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
    inline int candidates(const double* xyz,V p,uint16_t (&use)[28])const{
        int count=0;
        auto collect=[&](int k){
            const auto l=cell[k];
            if(!l)return;
            for(auto id:lists[l]){
                if(!id)break;
                bool have=false;
                for(int j=0;j<count;++j)have=have||use[j]==id;
                if(!have&&count<28)use[count++]=id;
            }
        };
#ifdef __AVX512F__
        // Existing overlapping islands blend in first-encounter order.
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
        return count;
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
        char line[400];lists.push_back({});cell.assign(6*N*N,0);
        while(std::fgets(line,sizeof line,f)){Isle s{};unsigned seed;s.sea=26.f;if(line[0]=='#'||std::sscanf(line,"%lf %lf %lf %f %f %f %u %f",&s.x,&s.y,&s.z,&s.R,&s.H,&s.core,&seed,&s.sea)<7)continue;s.cool=s.sea<21.f;anyCool=anyCool||s.cool;
            const double n=1./std::sqrt(s.x*s.x+s.y*s.y+s.z*s.z);s.x*=n;s.y*=n;s.z*=n;s.seed=seed;
            const double e=1./std::sqrt(s.x*s.x+s.z*s.z);const double ex=s.z*e,ez=-s.x*e;s.east={float(ex),0.f,float(ez)};s.north={float(s.y*ez),float(s.z*ex-s.x*ez),float(-s.y*ex)};
            s.reach=2.2f*s.R+2400.f;s.sink=std::clamp(2.5f+.0013f*s.R,3.f,11.f);s.width=std::clamp(.075f*s.R,110.f,460.f);s.shift=std::min(220.f,.06f*s.R);s.pass=60.f+90.f*part(seed,50);{const float p=6.2831853f*part(seed,51),q=6.2831853f*part(seed,52),off=.30f*s.R*(1.f-s.core)*part(seed,53);s.ox=off*std::cos(p);s.oy=off*std::sin(p);s.wx=std::cos(q);s.wy=std::sin(q);}
            for(int k=0;k<6;++k){const float p=6.2831853f*part(seed,k),q=6.2831853f*part(seed,k+8);s.a[k]=std::cos(p)*.5f/(k+2);s.b[k]=std::sin(p)*.5f/(k+2);s.c[k]=std::cos(q)*.5f/(k+1);s.d[k]=std::sin(q)*.5f/(k+1);}
            for(int k=0;k<3;++k){const float p=6.2831853f*(part(seed,20+k)*.7f+k)/3.f;s.px[k]=std::cos(p);s.py[k]=std::sin(p);}
            const uint16_t id=uint16_t(all.size());all.push_back(s);
            for(int i=-14;i<=14;++i)for(int j=-14;j<=14;++j){const double u=i*s.reach/14./1.e7,v=j*s.reach/14./1.e7;
                auto& c=cell[at(s.x+s.east.x*u+s.north.x*v,s.y+s.north.y*v,s.z+s.east.z*u+s.north.z*v)];
                if(!c){if(lists.size()>65000){std::fprintf(stderr,"PERI_ISLES: too many cells\n");continue;}c=uint16_t(lists.size());lists.push_back({});}
                bool in_=false;for(auto& q:lists[c]){if(q==id+1){in_=true;break;}if(!q){q=uint16_t(id+1);in_=true;break;}}if(!in_)std::fprintf(stderr,"PERI_ISLES: island %d has no room in its cell\n",int(id));}}
        bundle();biosphere::islandLife=&living;
        std::fclose(f);std::fprintf(stderr,"PERI_ISLES: %zu islands in %zu cells\n",all.size(),lists.size()-1);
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
struct Ground {F h,w,sand,rib;};
inline F share(F x){return x/(1.f+x);}
// Height over the sea at (u,v) metres east and north of the middle.
IN_FRAME Ground ground(const Isle& s,F u,F v,F width,bool centre=false)
#ifdef PART_FRAME
{
    const auto n=[&](float size,uint32_t k){return grain(u*(1.f/size),v*(1.f/size),s.seed*2654435761u+k*0x3c6ef372u)*smooth(1.2f,.3f,width*(1.f/size));};
    const F r=sqrtF(sq(u)+sq(v)+1.f),c=u/r,t=v/r;F x=c,y=t,ring=0;
    for(int k=0;k<5;++k){const F a=x*c-y*t;y=x*t+y*c;x=a;ring=ring+(x*s.a[k]+y*s.b[k]);}
    // The mountain stands where the vent was, not in the middle of the ring.
    const F mu=u-s.ox,mv=v-s.oy,mr=sqrtF(sq(mu)+sq(mv)+1.f),mc=mu/mr,mt=mv/mr;x=mc;y=mt;F hill=mc*s.c[0]+mt*s.d[0];
    for(int k=0;k<5;++k){const F a=x*mc-y*mt;y=x*mt+y*mc;x=a;hill=hill+(x*s.c[k+1]+y*s.d[k+1]);}
    const F bend=n(900.f,1)+.5f*n(310.f,2);
    const F e=r-(s.R*(1.f+.42f*ring)+s.shift*bend);                                                                  // metres outside the reef's edge
    // Only the centre sample decides whether this island is in
    // the packet. Its two derivative taps still need the exact heights
    // just outside the island when their centre is inside.
    if(centre&&!any(e<500.f+.8f*s.R+1500.f))return {};
    const F edge=s.R*s.core*(1.f+.42f*hill)+.6f*s.shift*(n(700.f,3)+.5f*n(230.f,4)+.10f*n(90.f,34)),d=s.core>0.f?edge-mr:F(-1.e6f);      // metres inside the mountain's shore
    F mountain=0,creek=0;
    F rib=0;                                                                                                     // 1 on the crests between the valleys, 0 on their floors
    if(s.core>0.f&&any(d>0.f)){
        const F in_=hi(0.f,d),up=sat((in_/hi(1.f,edge)-.10f)*(1.f/.90f)),bow=.35f*n(700.f,3);
        // Ridges that branch: each finer set of valleys is cut into the slopes of the coarser one and leaves the valley floors alone. Streams run outwards.
        const F dome=.7f*ease(up)+.3f*up*(2.f-up);      // rounded top, no horn
        const float K=s.seed%2?3.1f:4.3f;const F spur=1.f-absF(2.f*grain(mc*K+bow+17.f,mt*K+bow+9.f,s.seed+5u)),out=smooth(.10f,.45f,mr/hi(1.f,edge));
        const float big=s.R*s.core;const F r1=sq(1.f-absF(1.5f*n(.62f*big,10)+.4f*bow)),r2=sq(1.f-absF(1.6f*n(.27f*big,11)))*sat(r1*1.5f),r3=sq(1.f-absF(1.6f*n(.115f*big,14)))*sat(r2*1.6f),r4=(1.f-absF(1.6f*n(.05f*big,15)))*sat(r3*1.6f);
        const F peak=1.45f*s.H*dome*(.20f+.42f*r1+.22f*r2+.10f*r3+.045f*r4+.16f*(spur-.5f)*out);
        rib=mask(sat(.46f*r1+.30f*sat(r2*1.4f)+.24f*sat(r3*1.6f)+.16f*spur*out),d>0.f);
        const F rough=1.3f*n(60.f,12)*smooth(60.f,200.f,in_)+.22f*n(14.f,13)*smooth(20.f,80.f,in_);
        // Streams wind on their way to the sea, and their mouths open where the waves work at them.
        const float fan=3.6f;const F wind=(34.f*n(170.f,31)+13.f*n(61.f,32))/mr,cc=mc-mt*wind,ct=mt+mc*wind;
        const F line=absF(2.f*grain(cc*fan+.6f*bow+53.f,ct*fan+.6f*bow+53.f,s.seed+61u))*mr*(1.f/(2.f*fan));      // about the metres to the nearest creek
        const F vale=ease(sat((30.f+.22f*in_-line)/(25.f+.17f*in_)))*smooth(.80f,.45f,up),mouth=1.f+1.6f*sq(sat(1.f-in_*(1.f/45.f)));
        creek=ease(sat((9.f*mouth-line)/(5.5f*mouth)))*smooth(260.f,90.f,in_);
        const F land_=2.4f*share(in_/(25.f+16.f*n(260.f,33)))+.012f*lo(in_,400.f)+peak+rough,cut=land_-.62f*vale*hi(0.f,land_-1.6f-.02f*in_);
        rib=rib*(1.f-.8f*vale);mountain=cut;
    }
    const F w=smooth(500.f+.8f*s.R+1500.f,500.f,e);
    // Above the sand line, an inland packet sees only the mountain.
    // Shore crossings still need both the lagoon and the valley forms.
    if(all((d>0.f)&(mountain>5.6f)))return {mix(mountain,F(-.45f),creek),w,0,rib};
    const F throat=s.pass*(1.f+1.1f*sat(absF(e+.55f*s.width)*(1.f/(.8f*s.width))));
    F open=0;for(int k=0;k<3;++k)open=hi(open,mask(ease(sat((throat-absF((c*s.py[k]-t*s.px[k])*r+70.f*bend))/(.85f*throat))),c*s.px[k]+t*s.py[k]>0.f));      // a winding channel, wider at both ends
    const F inner=hi(0.f,-e-s.width+48.f*n(190.f,25)+17.f*n(55.f,26)),away=hi(0.f,-d),in=share(sq(inner*(1.f/(26.f*s.sink)))),off=share(sq(away*(1.f/(20.f*s.sink)))),quiet=share(inner*(1.f/(10.f*s.sink)));      // wide bright shallows first, then the basin
    F h=-.8f*sat(away*(1.f/30.f))-s.sink*in*off;                                                                    // flat and lagoon
    // Sandbars where the currents leave the sand, reef heads that grow up to the light.
    const F calm=quiet*sat(away*.02f)*sat(inner*.01f);
    const F bar=smooth(.40f,.66f,grain((u*s.wx+v*s.wy+260.f*bend)*(1.f/1150.f),(v*s.wx-u*s.wy+420.f*bend)*(1.f/330.f),s.seed+77u)*smooth(1.2f,.3f,width*(1.f/330.f))+.17f*n(120.f,23)+.08f*n(37.f,24))*sat(quiet*3.f*sat(inner*.01f));
    h=mix(h,.80f+.5f*n(90.f,5),bar);const F shoal=h;      // a sandbar joins the beach it leans on
    F heads=0;
    if(any(calm>0.f)){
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
    if(any((e>-90.f)&(e<220.f))){
        const float comb=s.R*(1.f/31.f);const F end=n(130.f,29),wind=(15.f*n(83.f,27)+6.f*n(29.f,28))/r,cc=c-t*wind,ct=t+c*wind;
        const F force=.25f+.75f*smooth(-.6f,.7f,c*s.wx+t*s.wy+.7f*n(420.f,30)),zone=smooth(-44.f,14.f,e+34.f*end)*smooth(165.f,70.f,e+60.f*end);
        const F wide=smooth(.25f,1.f,1.f-absF(2.2f*grain(cc*comb+31.f,ct*comb+31.f,s.seed+91u)))*smooth(1.2f,.3f,width*(1.f/31.f));
        const F fine=smooth(.25f,1.f,1.f-absF(2.2f*grain(cc*comb*2.7f+11.f,ct*comb*2.7f+11.f,s.seed+92u)))*smooth(1.2f,.3f,width*(1.f/11.5f));
        cut=zone*force*sat(wide+.45f*fine);living=smooth(-70.f,0.f,e+20.f*end)*smooth(190.f,110.f,e)*(1.f-cut);
        h=h-2.1f*cut;
    }
    h=h+.35f*sq(sat(1.f-sq((e+18.f)*(1.f/26.f))));                                                               // the living rim stands highest
    const F q=(-e-.6f*s.width)*(1.f/(.42f*s.width)),land=smooth(-.16f,.16f,n(1400.f,8)+.45f*n(420.f,9));
    h=h+5.4f*sq(sat(1.f-q*q))*land;                                                                              // islets of sand on the ring
    const F gate=open*smooth(-s.width-420.f,-s.width-20.f,e)*smooth(160.f,40.f,e);h=mix(h,lo(h,-3.f-.7f*s.sink),gate);
    if(any(d>0.f)){const F beach=hi(mountain,shoal);h=sel(d>0.f,mix(beach,lo(beach,F(-.45f)),creek),h);}
    return {h,w,w*smooth(5.6f,3.f,h)*(1.f-.8f*smooth(.12f,.5f,heads)*(1.f-bar))*(1.f-.6f*living),rib};
}
#else
;
#endif
// An island of the cool sea: no reef grows, so the waves cut the rock itself. Cliffs on the weather side, bays where valleys drown, ledges of old lava flows, skerries and stacks before the shore.
IN_FRAME Ground crag(const Isle& s,F u,F v,F width,bool centre=false)
#ifdef PART_FRAME
{
    const auto n=[&](float size,uint32_t k){return grain(u*(1.f/size),v*(1.f/size),s.seed*2654435761u+k*0x3c6ef372u)*smooth(1.2f,.3f,width*(1.f/size));};
    const F r=sqrtF(sq(u)+sq(v)+1.f),c=u/r,t=v/r;F x=c,y=t,ring=c*s.c[0]*.6f+t*s.d[0]*.6f,run=c*s.d[0]*.6f-t*s.c[0]*.6f;
    for(int k=0;k<5;++k){const F a=x*c-y*t;y=x*t+y*c;x=a;ring=ring+(x*s.a[k]+y*s.b[k]);run=run+float(k+2)*(x*s.b[k]-y*s.a[k]);}
    const F bend=n(900.f,1)+.5f*n(310.f,2)+.22f*n(105.f,3);
    const float fan=2.7f;const F ray=absF(2.f*grain(c*fan+.10f*bend+53.f,t*fan+.10f*bend+53.f,s.seed+61u)),bay=smooth(.30f,.02f,ray);      // drowned valley mouths
    const F edge=s.R*(1.f+.42f*ring)*(1.f-.12f*bay)+1.5f*s.shift*bend,d=edge-r,e=0.f-d;                                                   // metres inside the shore, metres outside
    // Only the centre sample decides whether this island is in
    // the packet. Its two derivative taps still need the exact heights
    // just outside the island when their centre is inside.
    if(centre&&!any(e<500.f+.8f*s.R+1500.f))return {};
    const float tall=14.f+.17f*s.H;const F line=ray*r*(1.f/(2.f*fan)),lee=smooth(4.f*tall+60.f,10.f,line);      // line: metres from the middle of the nearest valley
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
        const F peak=1.42f*s.H*dome*(.22f+.42f*r1+.24f*r2+std::min(1.f,.07f*s.R/s.H)*(.11f*r3+.05f*r4));
        const F vale=ease(sat((52.f+.34f*in_-line)/(46.f+.30f*in_)))*smooth(.85f,.45f,up);
        const F part=sat((.30f-ray)*(1.f/.28f)),turn=.12f*s.R*(1.f+.42f*ring)*part*(1.f-part)*(12.f*fan/.28f)/r,side=.42f*s.R*run/r,near_=in_/sqrtF(1.f+sq(turn)+sq(side));      // along the side of a bay the shore runs inland: the true way to it is shorter than the way outwards
        const F cliff=wall*smooth(0.f,1.f,(near_+gully*storm)/(9.f+1.45f*wall)),foot=(1.f-storm)*(3.2f*share(in_*(1.f/26.f))+.035f*lo(in_,600.f));
        h=cliff+foot+peak+1.2f*n(60.f,12)*smooth(20.f,120.f,in_)+.30f*n(14.f,13)*smooth(4.f,40.f,in_);
        h=h-.66f*vale*hi(0.f,h-2.f-.03f*in_)*(1.f-.55f*storm*smooth(260.f,40.f,in_));                                                         // on the weather side the valleys end above the sea
        if(any((width<.6f*17.f)&(h>9.f))){
            const float flow=17.f;const F lift=(h+.055f*(u*s.wx+v*s.wy)+34.f*n(1300.f,19)+13.f*n(290.f,16)+5.f*n(83.f,18))*(1.f/flow),low=floorF(lift),tread=low+smooth(.14f,.86f,lift-low),own=smooth(-.05f,.45f,grain(low*.73f+.5f,(u*s.wy-v*s.wx)*(1.f/230.f),s.seed+403u));h=h+flow*.40f*own*smooth(.10f,.62f,n(350.f,17)+.45f*n(92.f,20))*(tread-lift)*smooth(9.f,30.f,h)*smooth(.6f*flow,.2f*flow,width);      // old flows lie tilted and are broken: every flow ends somewhere (own), so ledges never stand in even steps
        }
        rib=mask(sat(.46f*r1+.30f*sat(r2*1.4f)+.24f*sat(r3*1.6f))*(1.f-.8f*vale),d>0.f);
        h=h+hi(F(-1.4f),F(-1.4f)+.12f*in_)*smooth(12.f,0.f,in_)*(1.f-storm);
    }
    if(!all(d>0.f)){
        // the sea floor before it
        const F shelf=-1.4f-.022f*lo(e,420.f)-.10f*hi(0.f,e-420.f)-.55f*sq(hi(0.f,e-420.f))/(hi(0.f,e-420.f)+240.f);
        const F shore=smooth(210.f,10.f,e),skerry=5.2f*smooth(.30f,.85f,n(58.f,31)+.35f*n(19.f,32))*shore*(.35f+.65f*storm);
        const F stand=smooth(.36f,.80f,n(128.f,33)+.12f*n(31.f,34))*smooth(18.f,45.f,e)*smooth(330.f,190.f,e)*storm,stack=stand*(1.4f+.50f*wall*(1.f+.25f*n(23.f,35)));
        const F out=shelf+skerry+stack+.6f*n(11.f,36)*shore;
        h=sel(d>0.f,h,out);
    }
    return {h,smooth(500.f+.8f*s.R+1500.f,500.f,e),F(0.f),rib};
}
#else
;
#endif
// Sets the height of the ground (over the sea) where an island stands. head: the height without it. Returns the island's share.
template<bool slopes> inline F raise(const double* xyz,V p,F width,F& head,V* g,F& sand,F* rib=nullptr,F* cool=nullptr){
    const auto& all=chart();
    struct Free {float at[3]{1.e9f,1.e9f,1.e9f},way=0.f;};static thread_local Free seen[256];      // a cube of 4 km round the eye, and how far from its middle the first island begins
    const float cube[3]={float(std::floor(xyz[0]*2.5e-4)),float(std::floor(xyz[1]*2.5e-4)),float(std::floor(xyz[2]*2.5e-4))};
    Free& open=seen[(uint32_t(int(cube[0]))*73856093u^uint32_t(int(cube[1]))*19349663u^uint32_t(int(cube[2]))*83492791u)>>7&255u];
    if(open.at[0]!=cube[0]||open.at[1]!=cube[1]||open.at[2]!=cube[2]){double way=1.e7;for(const auto& s:all.all){const double x=(cube[0]+.5)*4000.-s.x*1.e7,y=(cube[1]+.5)*4000.-s.y*1.e7,z=(cube[2]+.5)*4000.-s.z*1.e7;way=std::min(way,std::sqrt(x*x+y*y+z*z)-double(s.reach));}
        open={{cube[0],cube[1],cube[2]},float(way*.999-3480.)};}
    if(open.way>0.f&&!any(dot(p,p)>open.way*open.way))return F(0.f);
    uint16_t use[28];
    int count=all.candidates(xyz,p,use);
    F share_(0);
    for(int j=0;j<count;++j){const auto& s=all.all[use[j]-1];
        const V to=p+V(float(xyz[0]-s.x*1.e7),float(xyz[1]-s.y*1.e7),float(xyz[2]-s.z*1.e7));if(!any(dot(to,to)<s.reach*s.reach))continue;
        const F u=dot(V(s.east),to),v=dot(V(s.north),to);const auto shape=[&](F a,F b,bool centre=false){
            return s.cool?crag(s,a,b,width,centre):ground(s,a,b,width,centre);
        };
        const auto a=shape(u,v,true);
        if(!any(a.w>0.f))continue;if(cool&&s.cool)*cool=hi(*cool,mask(F(1.f),a.w>0.f));
        if constexpr(slopes){const float t=.4f;const auto b=shape(u+t,v),c=shape(u,v+t);
            const V dh=V(s.east)*((b.h-a.h)*(1.f/t))+V(s.north)*((c.h-a.h)*(1.f/t)),dw=V(s.east)*((b.w-a.w)*(1.f/t))+V(s.north)*((c.w-a.w)*(1.f/t));
            for(int k=0;k<4;++k)g[k]=sel(a.w>0.f,g[k]*(1.f-a.w)+dh*a.w+dw*(a.h-head),g[k]);}
        head=sel(a.w>0.f,mix(head,a.h,a.w),head);share_=hi(share_,a.w);sand=hi(sand,a.sand);if(rib)*rib=hi(*rib,a.rib*a.w);
    }
    return share_;
}
// Which island is in reach of these rays: fn(isle, metres east, metres north, near enough).
template<class Fn> inline void each(const double* xyz,V p,Fn fn){
    const auto& all=chart();
    uint16_t use[28];
    int count=all.candidates(xyz,p,use);
    for(int j=0;j<count;++j){const auto& s=all.all[use[j]-1];const V to=p+V(float(xyz[0]-s.x*1.e7),float(xyz[1]-s.y*1.e7),float(xyz[2]-s.z*1.e7));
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
// Lava beds in the bare walls of such an island: x light and dark, y the rusty crust between two flows. They thin out before they are finer than the picture.
inline void beds(const double* xyz,V p,F up,F width,F& tone,F& rust){
    tone=F(0);rust=F(0);if(!chart().anyCool)return;
    each(xyz,p,[&](const Isle& s,F u,F v,F in){if(!s.cool)return;
        const auto n=[&](float size,uint32_t k){return grain(u*(1.f/size),v*(1.f/size),s.seed*2654435761u+k*0x3c6ef372u)*smooth(1.2f,.3f,width*(1.f/size));};
        const F level=up+.055f*(u*s.wx+v*s.wy)+9.f*n(290.f,16)+3.f*n(83.f,18)+.8f*n(19.f,41),along=(u*s.wy-v*s.wx)*(1.f/520.f);
        const F thick=grain(level*(1.f/11.f),along,s.seed+301u)*smooth(1.f,.25f,width*(1.f/11.f)),thin=grain(level*(1.f/3.1f),along*2.3f,s.seed+302u)*smooth(1.f,.25f,width*(1.f/3.1f));
        tone=sel(in>0.f,.62f*thick+.42f*thin,tone);rust=sel(in>0.f,smooth(.34f,.62f,thick+.35f*thin),rust);});
}
// Ground of an island that holds soil: 0 on bare sand. h: metres over the sea.
inline F soil(F h){return smooth(2.9f,4.4f,h);}
// Palms and the first creepers stand on the sand itself, above the highest wash.
inline F shrub(F h){return smooth(1.55f,3.3f,h);}
// The same for one point, for roots, seeds and stones. out: green share, island share, height over the sea. False: no island here.
inline bool Chart::living(double x,double y,double z,float* out){
    static thread_local double old[3]{};static thread_local float kept[3]{};static thread_local bool cold=false;static thread_local float crest=0;
    if(old[0]!=x||old[1]!=y||old[2]!=z){old[0]=x;old[1]=y;old[2]=z;kept[0]=kept[1]=kept[2]=0;cold=false;
        const double k=1.e7/std::sqrt(x*x+y*y+z*z),q[3]={x*k,y*k,z*k};
        if(chart().cell[at(q[0],q[1],q[2])]){F head(-4000.f),sand(0),chill(0),ribs(0);const F w=raise<false>(q,V(0.f),F(0.f),head,nullptr,sand,&ribs,&chill),g=w*sel(chill>0.f,smooth(5.f,16.f,head),shrub(head));
            float a[sizeof(F)/4];std::memcpy(a,&g,sizeof a);kept[0]=a[0];std::memcpy(a,&w,sizeof a);kept[1]=a[0];std::memcpy(a,&head,sizeof a);kept[2]=a[0];
            std::memcpy(a,&chill,sizeof a);cold=a[0]>0.f;std::memcpy(a,&ribs,sizeof a);crest=a[0];if(kept[1]>0.f&&!cold)kept[0]=std::max(kept[0],kept[1]*float(biosphere::islandGrove(x,y,z,kept[2]).share));}}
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
template<class Pools> inline void settle(V n,Pools& g){
    const double zero[3]={0,0,0};F head(-4000.f),sand(0),chill(0);const F w=raise<false>(zero,n*1.e7f,F(8.f),head,nullptr,sand,nullptr,&chill);if(!any(w>0.f))return;
    if(any((chill<.5f)&(w>0.f)))settle<F>(g,soil(head),mask(w,chill<.5f));if(any(chill>0.f))settleCool<F>(g,smooth(5.f,16.f,head),mask(w,chill>0.f),sq(biosphere::latitude(n)));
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
