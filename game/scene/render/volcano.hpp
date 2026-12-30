#pragma once
#include "parts.hpp"
// Rock of solved volcanoes: age, ash, heat and sulphur, on the grid of the range record that carries the shape (ranges.hpp).
// File: 16 words head, then 16 words a record, then levels of one word per cell (age 8 bits, ash 8, heat 5, sulphur 4, form 7: 0 gully floor .. 64 slope .. 127 crest or fresh debris), each level the mean of the one before.
// The footprint of the ray alone chooses the mean. PERI_VOLCANO unset: nothing is read and nothing changes.
#include "ranges.hpp"
#include "earth.hpp"
#include <array>
#include <vector>
namespace peri::volcano {
struct Rec {int n=0,levels=0,start[14]{};std::vector<std::array<float,4>> mouths;const int* data=nullptr;};
struct Book {
    std::vector<Rec> of;           // one entry for each range, n = 0: that range has no rock of its own
    IN_FRAME explicit Book(const char* path)
#ifdef PART_FRAME
    {
        if(!path||!*path)return;
        size_t bytes=0;const uint32_t* h=ranges::Map::open(path,bytes);const size_t size=bytes/4;      // mapped like the heights: only squares somebody looks at are in memory
        uint32_t sum=h[3];if(const char* q=std::getenv("PERI_RANGES_CHECK");q&&*q=='1'){sum=0x811c9dc5u;for(size_t i=4;i<size;i++)sum=(sum^h[i])*0x01000193u;}
        if(h[0]!=0x314c4f56u||h[1]!=2||h[2]<1||h[2]>65535u||size<16+size_t(h[2])*16||h[3]!=sum)throw std::runtime_error("PERI_VOLCANO schema or data mismatch");
        of.resize(ranges::active.list.size());
        for(uint32_t k=0;k<h[2];k++){
            const uint32_t* r=h+16+size_t(k)*16;double d[4];std::memcpy(d,r+4,sizeof d);Rec q;q.n=int(r[1]);q.levels=int(r[2]&255);
            if(q.n<64||q.n>8192||q.levels<1||q.levels>13||(q.n>>(q.levels-1))<4)throw std::runtime_error("PERI_VOLCANO bad record");
            size_t used=0;for(int l=0;l<q.levels;l++){q.start[l]=int(used);used+=size_t(q.n>>l)*size_t(q.n>>l);}
            if(size_t(r[3])+used>size)throw std::runtime_error("PERI_VOLCANO short data");
            q.data=reinterpret_cast<const int*>(h+r[3]);
            // Mouths: metres east, metres on, metres high, length of the plume (negative: white steam where lava meets water).
            const size_t many=r[2]>>8;if(size_t(r[3])+used+4*many>size)throw std::runtime_error("PERI_VOLCANO short mouths");
            for(size_t i=0;i<many;i++){std::array<float,4> m;std::memcpy(m.data(),h+r[3]+used+4*i,sizeof m);q.mouths.push_back(m);}
            for(size_t i=0;i<of.size();i++){const auto& a=ranges::active.list[i];if(a.body==int(r[0])&&a.n==q.n&&a.cell==d[0]&&a.c[0]==d[1]&&a.c[1]==d[2]&&a.c[2]==d[3])of[i]=q;}
        }
    }
#else
    ;
#endif
};
inline const Book book(std::getenv("PERI_VOLCANO"));
inline bool enabled(){return !book.of.empty();}
// Is a smoking mouth near enough to be seen?
inline bool smoking(int body,double R,const double* eye){
    for(size_t k=0;k<book.of.size();k++){const auto& a=ranges::active.list[k];if(a.body!=body)continue;for(const auto& m:book.of[k].mouths){
        const double up=std::sqrt(std::max(0.,R*R-double(m[0])*m[0]-double(m[1])*m[1])),g=1.+m[2]/R;double d=0;for(int i=0;i<3;i++){const double q=(up*a.c[i]+m[0]*a.e[i]+m[1]*a.f[i])*g-eye[i]*1.e6;d+=q*q;}
        const double far=22.*std::abs(m[3]);if(d<far*far)return true;}}
    return false;
}
struct Rock {F cover=0,age=1,ash=0,heat=0,sulphur=0,form=0;bool any=false;};
inline I cell(const int* base,I at){
#ifdef __AVX512F__
    return _mm512_i32gather_epi32(at,base,4);
#else
    return _mm512_i32gather_epi32(base,at,4);
#endif
}
template<int k> inline F channel(I w){
    constexpr int from[5]={0,8,16,21,25},mask_[5]={255,255,31,15,127};
#ifdef __AVX512F__
    return toF(_mm512_and_si512(_mm512_srli_epi32(w,from[k]),_mm512_set1_epi32(mask_[k])));
#else
    return toF(_mm512_and_si512(_mm512_srli_epi32(w,from[k]),_mm512_set1_epi32(mask_[k])));
#endif
}
inline Rock at(const ranges::Origin& o,V p,F footprint){
    using O=ranges::Origin;Rock out;
    if(!enabled())return out;
    o.each(p,[&](const O::Local& a,F du,F dv){
        const Rec& q=book.of[size_t(a.q-ranges::active.list.data())];
        if(!q.n)return;
        F w=footprint*float(1.25/a.q->cell),l=0,part=0;
        if(any(w>1.f)){
            const F top=float(q.levels-1);F r=hi(1.f,w),e=0;
            for(int z=0;z<q.levels-1;z++){auto big=r>1.9999999f;r=sel(big,r*.5f,r);e=sel(big,e+1.f,e);}
            l=lo(top,e);part=sel(e>top-.5f,F(0.f),lo(1.f,hi(0.f,r-1.f)));
        }
        F sum[5];for(auto& s:sum)s=0.f;
        F inside=0;
        for(int pass=0;pass<2;pass++){
            const F share=pass?part:1.f-part;if(!any(share>0.f))continue;
            const F ll=pass?lo(float(q.levels-1),l+1.f):l;const I t=toI(ll);
            alignas(64) int ns[O::F_LANES],os[O::F_LANES];alignas(64) float ls[O::F_LANES];O::put(ls,ll);
            for(int z=0;z<O::F_LANES;z++){const int m=int(ls[z]+.5f);ns[z]=q.n>>m;os[z]=q.start[m];}
            const I stride=O::get(ns),origin=O::get(os);const F n=toF(stride);
            const F u=O::table(a.fu,t)+du*O::table(a.inv,t),v=O::table(a.fv,t)+dv*O::table(a.inv,t),i=floorF(u),j=floorF(v),s=u-i,r=v-j,x=O::table(a.bi,t)+i,y=O::table(a.bj,t)+j;
            const auto live=(x>.5f)&(y>.5f)&(x<n-2.5f)&(y<n-2.5f);
            const I c=addi(origin,addi(toI(lo(n-2.f,hi(0.f,x))),O::mull(toI(lo(n-2.f,hi(0.f,y))),stride)));
            const I c00=cell(q.data,c),c10=cell(q.data,addi(c,ivec(1))),c01=cell(q.data,addi(c,stride)),c11=cell(q.data,addi(addi(c,stride),ivec(1)));
            const F w00=(1.f-s)*(1.f-r),w10=s*(1.f-r),w01=(1.f-s)*r,w11=s*r,g=mask(share,live);
            sum[0]=sum[0]+g*(channel<0>(c00)*w00+channel<0>(c10)*w10+channel<0>(c01)*w01+channel<0>(c11)*w11);
            sum[1]=sum[1]+g*(channel<1>(c00)*w00+channel<1>(c10)*w10+channel<1>(c01)*w01+channel<1>(c11)*w11);
            sum[2]=sum[2]+g*(channel<2>(c00)*w00+channel<2>(c10)*w10+channel<2>(c01)*w01+channel<2>(c11)*w11);
            sum[3]=sum[3]+g*(channel<3>(c00)*w00+channel<3>(c10)*w10+channel<3>(c01)*w01+channel<3>(c11)*w11);
            sum[4]=sum[4]+g*(channel<4>(c00)*w00+channel<4>(c10)*w10+channel<4>(c01)*w01+channel<4>(c11)*w11);
            inside=inside+g;
        }
        const F age=(sum[0]+(1.f-inside)*255.f)*(1.f/255.f),cover=sat((1.f-age)*6.f);
        const auto mine=cover>out.cover;
        out.age=sel(mine,age,out.age);out.ash=sel(mine,sum[1]*(1.f/255.f),out.ash);out.heat=sel(mine,sum[2]*(1.f/31.f),out.heat);out.sulphur=sel(mine,sum[3]*(1.f/15.f),out.sulphur);out.form=sel(mine,hi(-1.f,sum[4]*(1.f/63.f)-1.016f*inside),out.form);out.cover=hi(out.cover,cover);
        out.any=out.any||any(cover>0.f);
    });
    return out;
}
// The towns of Vesper were planned and lit by the open melt round them: the lake of the lava bridge, the river of the bow city and the field of the
// sulphur works stay molten for 5 km although the plains beyond crust over.
inline F plain(V n){
    F out(1.f);for(const V& at:{V(.925875495936f,.100821395666f,-.364128565482f),V(0.879865539f,-0.065908874f,-0.470630060f),V(-0.900000507f,-0.244390601f,0.360932571f)}){const V d=(n-at)*14000.f;out=out*smooth(25.f,64.f,dot(d,d));}
    return out;
}
// The engine's ground patterns are read on the sphere under a point, so on a cliff they run down it as streaks. Here the point keeps its height.
inline V solid(V dp,V up,F h){return dp+up*(h-7000.f);}
// Light of open melt on the ground round it. Two rings, 45 and 160 m, tell how much of what stands round a point is open lava, four looks on which side it lies;
// a bank that faces it takes more, and the rock sends back what its own darkness leaves.
inline V melt(const ranges::Origin& o,V p,F footprint,V up,V ng){
    const Rock a=at(o,p,hi(footprint,45.f)),b=at(o,p,hi(footprint,160.f));
    const F ha=a.heat*a.cover,hb=b.heat*b.cover;if(!any(hb>.008f))return V(0);
    const auto open=[](F h){return .05f*h+smooth(.22f,.80f,h);};
    const F lit=.62f*open(ha)+.38f*open(1.6f*hb);
    const F one=1.f/sqrtF(hi(1e-6f,up.x*up.x+up.z*up.z));const V e=V(up.z*-1.f,F(0.f),up.x)*one,f=V(up.y*up.x,(up.z*up.z+up.x*up.x)*-1.f,up.y*up.z)*one;
    const auto look=[&](V q){const Rock r=at(o,p+q,hi(footprint,45.f));return r.heat*r.cover;};
    const F gx=look(e*70.f)-look(e*-70.f),gy=look(f*70.f)-look(f*-70.f),size=sqrtF(gx*gx+gy*gy+1e-5f);
    const F facing=(dot(ng,e)*gx+dot(ng,f)*gy)/size*smooth(.01f,.10f,size);
    return V(.088f,.068f,.056f)*(.32f*lit*sat(.19f+.66f*facing));      // a share of the power that leaves the melt
}
// Share of the ground that young rock, sliding ash or beach sand keeps free of plants.
template<class T> inline T step3(T a,T b,T x){T t=(x-a)*(T(1.f)/(b-a));if constexpr(sizeof(T)==8)t=std::min(T(1),std::max(T(0),t));else t=sat(t);return t*t*(T(3.f)-T(2.f)*t);}
template<class T> inline T bare(T age,T ash,T cover){return cover*(T(1.f)-step3<T>(T(.34f),T(.74f),age)*(T(1.f)-T(.96f)*step3<T>(T(.30f),T(.80f),ash)));}
// What is left of the common soil here: 0 on young rock and loose ash.
inline F wild(const ranges::Origin& o,V p,F footprint){const Rock r=at(o,p,footprint);return r.any?1.f-bare<F>(r.age,r.ash,r.cover):F(1.f);}
// The same question for one plant: dir is the unit direction of its root. A thin stand keeps the same plants for every eye.
// Lies this spot on a solved volcano (0..1)? For loose stones, which are then basalt.
inline float share(int body,double R,const double* d){
    float best=0;if(!enabled())return best;
    for(size_t k=0;k<book.of.size();k++){
        const Rec& q=book.of[k];const auto& a=ranges::active.list[k];if(!q.n||a.body!=body||d[0]*a.c[0]+d[1]*a.c[1]+d[2]*a.c[2]<=0)continue;
        const int i=int(std::floor(((d[0]*a.e[0]+d[1]*a.e[1]+d[2]*a.e[2])*R+a.half)/a.cell)),j=int(std::floor(((d[0]*a.f[0]+d[1]*a.f[1]+d[2]*a.f[2])*R+a.half)/a.cell));
        if(i<0||j<0||i>q.n-1||j>q.n-1)continue;best=std::max(best,std::min(1.f,(255-(uint32_t(q.data[size_t(j)*q.n+i])&255))*(6.f/255)));
    }
    return best;
}
// Nothing to graze and hot stones underfoot: animals keep off young lava, ash and craters.
inline bool barren(int body,double R,const double* d){
    if(!enabled())return false;
    for(size_t k=0;k<book.of.size();k++){
        const Rec& q=book.of[k];const auto& a=ranges::active.list[k];if(!q.n||a.body!=body||d[0]*a.c[0]+d[1]*a.c[1]+d[2]*a.c[2]<=0)continue;
        const int i=int(std::floor(((d[0]*a.e[0]+d[1]*a.e[1]+d[2]*a.e[2])*R+a.half)/a.cell)),j=int(std::floor(((d[0]*a.f[0]+d[1]*a.f[1]+d[2]*a.f[2])*R+a.half)/a.cell));
        if(i<0||j<0||i>q.n-1||j>q.n-1)continue;const uint32_t w=uint32_t(q.data[size_t(j)*q.n+i]);const double age=(w&255)/255.,ash=(w>>8&255)/255.;
        if((w>>16&31)||bare<double>(age,ash,std::min(1.,(1.-age)*6.))>.55)return true;
    }
    return false;
}
inline bool closed(int body,double R,const double* d){
    if(!enabled())return false;
    for(size_t k=0;k<book.of.size();k++){
        const Rec& q=book.of[k];const auto& a=ranges::active.list[k];
        if(!q.n||a.body!=body)continue;
        if(d[0]*a.c[0]+d[1]*a.c[1]+d[2]*a.c[2]<=0)continue;
        const double u=((d[0]*a.e[0]+d[1]*a.e[1]+d[2]*a.e[2])*R+a.half)/a.cell-.5,v=((d[0]*a.f[0]+d[1]*a.f[1]+d[2]*a.f[2])*R+a.half)/a.cell-.5;
        const int i=int(std::floor(u)),j=int(std::floor(v));if(i<0||j<0||i>q.n-2||j>q.n-2)continue;
        double age=0,ash=0;for(int m=0;m<2;m++)for(int l=0;l<2;l++){const uint32_t w=uint32_t(q.data[size_t(j+m)*q.n+i+l]);const double s=(l?u-i:1-u+i)*(m?v-j:1-v+j)/255.;age+=s*(w&255);ash+=s*(w>>8&255);}
        const double b=bare<double>(age,ash,std::min(1.,(1.-age)*6.));if(b<=0)continue;
        uint32_t h=uint32_t(int64_t(std::floor(u*a.cell*8)))*0x9e3779b1u^uint32_t(int64_t(std::floor(v*a.cell*8)))*0x7feb352du;h=(h^h>>15)*0x846ca68bu;h^=h>>13;
        if((h>>8)*(1./16777216.)<b)return true;
    }
    return false;
}
// How well a tree does here, 1 = as elsewhere: thin soil, falling ash and heat keep trees small and far apart for some hundred metres round open lava and ash.
// scorch is the part killed or burnt by the flow beside it. Means over about 60 and 350 m, read between cells, so no step shows.
struct Tree {float vigour=1,scorch=0;};
inline Tree tree(int body,double R,const double* d){
    Tree out;if(!enabled())return out;
    for(size_t k=0;k<book.of.size();k++){
        const Rec& q=book.of[k];const auto& a=ranges::active.list[k];
        if(!q.n||a.body!=body||d[0]*a.c[0]+d[1]*a.c[1]+d[2]*a.c[2]<=0)continue;
        const double x=(d[0]*a.e[0]+d[1]*a.e[1]+d[2]*a.e[2])*R+a.half,y=(d[0]*a.f[0]+d[1]*a.f[1]+d[2]*a.f[2])*R+a.half;
        float open[2]{},heat=0;bool in=true;
        for(int t=0;t<2&&in;t++){
            int l=0;while(l<q.levels-1&&a.cell*double(1<<l)<(t?350.:60.)*.71)++l;
            const double c=a.cell*double(1<<l),u=x/c-.5,v=y/c-.5;const int n=q.n>>l,i=int(std::floor(u)),j=int(std::floor(v));
            if(i<0||j<0||i>n-2||j>n-2){in=false;break;}
            for(int m=0;m<2;m++)for(int o=0;o<2;o++){const uint32_t w=uint32_t(q.data[size_t(q.start[l])+size_t(j+m)*n+i+o]);const float s=float((o?u-i:1-u+i)*(m?v-j:1-v+j)),age=(w&255)/255.f;
                open[t]+=s*float(bare<double>(age,(w>>8&255)/255.,std::min(1.,(1.-age)*6.)));if(!t)heat+=s*float(w>>16&31)/31.f;}
        }
        if(!in)continue;
        const auto rise=[](float a,float b,float x){const float t=std::min(1.f,std::max(0.f,(x-a)/(b-a)));return t*t*(3.f-2.f*t);};
        const float strain=1.f-(1.f-.62f*rise(.02f,.55f,open[0]))*(1.f-.52f*rise(.10f,.75f,open[1]));
        out.vigour=std::min(out.vigour,1.f-strain);out.scorch=std::max(out.scorch,std::max(rise(.10f,.60f,open[0])*.65f,rise(.01f,.12f,heat)));
    }
    return out;
}
// Colour of the rock as the square root of its reflectance, by what it is: glassy black lava, rust on older clinker, grey ash in beds, red cinder cones,
// yellow sulphur round the vents, black sand by the sea; with rain and air (alive=1) grey lichen first, then moss in the hollows of old flows.
// broad and mid are patches of about 130 and 30 m, both 0 when a pixel no longer resolves them.
inline V rockOf(const float* k,float s=1.f){return V(std::sqrt(k[0])*s,std::sqrt(k[1])*s,std::sqrt(k[2])*s);}
// Colour follows causes: gully floors are dark and damp, crests and fresh slides pale, crater walls show their beds; patches of 30 to 600 m only bend these borders.
inline F wave(F x){x=x-floorF(x);x=absF(x-.5f)*2.f;return x*x*(3.f-2.f*x);}
inline F lot(F k){const F q=k*.6180340f+k*k*.0731f;return q-floorF(q);}
inline F beds(F u,F px){const F k=floorF(u),q=u-k,b=.18f+.64f*lot(k+7.f),w=px+.05f;return mix(lot(k),lot(k+1.f),sat((q-b+w)/(2.f*w)));}
inline F wall(const Rock& r,F slope){return smooth(.92f,1.38f,slope)*(1.f-smooth(.86f,.93f,r.ash));}
inline V colour(const Rock& r,F grain,F fine,F broad,F mid,float alive,F wide,F h,F slope,F footprint){
    // The basalt of these volcanoes keeps the row it was tuned with, whatever soil table the tree carries.
    static constexpr struct {float rock[3],rock2[3],soil[3],sand[3];} B{{.070f,.068f,.070f},{.135f,.092f,.074f},{.112f,.084f,.064f},{.092f,.088f,.088f}};static const V face=rockOf(B.rock),burnt=rockOf(B.rock2),earthy=rockOf(B.soil),beach=rockOf(B.sand);
    const F a=r.age+.05f*broad+.04f*grain,f=r.form+.16f*mid+.22f*grain;
    V rock=mix(face*V(.50f,.52f,.61f),face,smooth(.06f,.46f,a+.10f*f));
    rock=mix(rock,mix(earthy,face*1.12f,smooth(-.35f,.85f,f)),smooth(.45f,.88f,a));
    rock=mix(rock,burnt,.85f*smooth(.10f,.80f,.55f*f+.35f*broad+.30f*mid)*smooth(.10f,.32f,a)*smooth(1.f,.62f,a));
    if(alive>0.f){
        const F still=smooth(.45f,.15f,r.ash);
        rock=mix(rock,V(.485f,.505f,.440f),.55f*alive*still*smooth(.05f,.80f,.7f*f+.3f*grain-.2f*broad)*smooth(.20f,.36f,a)*smooth(.72f,.48f,a));
        rock=mix(rock,V(.300f,.385f,.150f),.85f*alive*still*smooth(.0f,.70f,.25f-.8f*f+.3f*broad)*smooth(.30f,.58f,a));
    }
    else{
        // Dry country: pale ash drifts into the hollows, the crests are swept to black clinker, rust where gas came through.
        const F old=smooth(.35f,.70f,a);
        rock=mix(rock,V(.375f,.364f,.358f),old*.85f*smooth(-.05f,.70f,-.75f*f+.45f*wide+.20f*broad));
        rock=mix(rock,face*V(.74f,.75f,.82f),old*.90f*smooth(.05f,.70f,.80f*f-.45f*wide-.15f*broad));
        rock=mix(rock,V(.430f,.270f,.215f),old*.60f*smooth(.22f,.65f,.60f*broad-.40f*mid-.2f*wide+.25f*grain));
    }
    const F loose=smooth(.14f,.58f,r.ash);
    V dust=mix(V(.215f,.211f,.219f),V(.408f,.398f,.389f),smooth(-.95f,.95f,f));dust=mix(dust,V(.440f,.365f,.285f),.4f*smooth(.55f,.95f,a));
    if(!(alive>0.f))dust=dust*V(.72f,.72f,.75f);      // on the hot world the ash is ground basalt, without rain to bleach it or to turn it brown
    rock=mix(rock,dust,loose);
    const F cinder=smooth(.80f,.88f,r.ash)*smooth(.985f,.955f,r.ash),sand=smooth(.955f,.99f,r.ash);
    V red=mix(V(.215f,.165f,.158f),V(.445f,.270f,.215f),smooth(-1.05f,.45f,f));red=mix(red,V(.520f,.385f,.310f),.55f*smooth(.45f,1.05f,f));
    rock=mix(rock,red,cinder);
    // Beds in a wall: hard dark lava sheets, red burnt tops, pale ash between them, each some metres thick, drawn only while a pixel can hold them.
    const F cut=wall(r,slope);
    if(any(cut>0.f)){
        // No two beds alike: every step of 26 and of 7 m has its own border and its own hardness; scree hides them in places.
        const F y=h+11.f*broad+4.f*mid,w1=smooth(9.f,3.f,footprint),w2=smooth(2.4f,.8f,footprint),b1=mix(F(.5f),beds(y*(1.f/26.f),footprint*(1.f/26.f)),w1),b2=mix(F(.5f),beds(y*(1.f/7.1f)+31.f,footprint*(1.f/7.1f)),w2);
        V bed=mix(face*V(.86f,.87f,.93f),V(.430f,.395f,.350f),smooth(.35f,.80f,.75f*b1+.25f*b2));bed=mix(bed,burnt,.75f*smooth(.55f,.95f,b2)*smooth(.75f,.35f,b1));
        rock=mix(rock,bed,cut*(.25f+.62f*smooth(-.45f,.35f,.8f*broad+.5f*mid+.3f*f)));
    }
    rock=mix(rock,beach*V(.66f,.67f,.71f),sand);
    // Sulphur is a crust in flakes: bleached and rusty ground round it, yellow only where gas comes through, white salts at the crack.
    if(any(r.sulphur>.02f)){
        const F near_=smooth(.03f,.30f,r.sulphur),q=lo(r.sulphur,F(.70f))+.42f*grain+.44f*fine+.34f*mid-.24f*f,vent=smooth(.22f,.72f,r.sulphur);      // washed down the gullies, pale at its rim
        rock=mix(rock,mix(V(.500f,.400f,.310f),V(.560f,.530f,.490f),smooth(-.4f,.5f,grain-.5f*mid)),near_*.60f*smooth(.05f,.40f,q));
        rock=mix(rock,V(.640f,.600f,.430f),near_*.55f*smooth(.42f,.86f,q));rock=mix(rock,V(.715f,.665f,.400f),vent*.66f*smooth(.78f,1.22f,q));rock=mix(rock,V(.820f,.805f,.710f),vent*.60f*smooth(1.12f,1.42f,q));
    }
    return rock*(1.f+.13f*grain+.12f*fine);
}
// Glow in a crack of a cooling crust. gap: distance to the border of two plates, w: half width, both in cells; cone: the pixel in cells; mean: the soft crack for far away.
inline F crack(F gap,F cone,F w,F jag,F mean){
    const F half=w*sat(.95f+jag),lip=hi(1.3f*cone,.07f*w),deep=sat(1.f-gap/hi(F(1e-6f),half));
    return mix(mean,sat(.5f+(half-gap)/lip)*(.50f+.50f*deep*(2.f-deep)),smooth(.45f,.10f,cone/hi(F(1e-6f),w)));
}
// Share of volcanic grains in the sand the shore code is about to colour. Written by the ground material of the same packet just before.
inline thread_local F blackSand,blackBed,openRock;      // openRock: share of bare young rock, where no turf, litter or soil crust lies
}
