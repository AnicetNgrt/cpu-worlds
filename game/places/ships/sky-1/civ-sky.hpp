#pragma once
// sky-1, 22 December 2026 14:26. For check pictures. Border steps 5.7 %, limit 1 %, being checked; test skies, not the engine's sky. This copy never changes; the next version gets a folder of its own.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <immintrin.h>
#include <vector>
// Open sky and the light of walls around, stored per world-fixed cell and read 8 pixels at a time. Not brightness: which part of the sky is open, so hour and weather stay the engine's.
// A value, 32 bits: open share o (cosine-weighted) 8 | mean open direction / o, x y z 6 each | light from walls, for a sky of brightness 1, square root, 6.
// For a sky of brightness A + B.w (w: direction) the light on white is exactly A*o + B.(o*mean direction) + (light from walls)*(mean brightness).
// A block has 8 x 8 cells of one plane, one side, one layer; it also holds the first row of its neighbours (9 x 9 nodes), so a pixel needs one block and borders cannot show.
// "more", if used: two words beside each value. Light off walls from sun 0 and sun 1, each for a beam of strength 1 and for the suns' places at baking, square root, 16 bits each; colour of the light off walls, brightness 1, 10 bits each up to 3.
// Even block: 4 corner nodes. Other block: 9 rows (9 bits "node exists", 7 bits place of the first) and the nodes that exist.
namespace peri::civ {
struct SkyStore {
    static constexpr int levels=5;static float size(int l){static const float s[levels]={.08f,.16f,.32f,.64f,1.28f};return s[l];}   // steps of two: 64 cm from about 105 m on
    static constexpr float shift=.37f;                                          // layers of thickness 2h begin beside round numbers, where floors and walls like to be
    float pixel=.001f,pixels=6.f;                                              // width of a pixel at 1 m, 2*tanHalf/height, so zoom is part of it; widest cell in pixels
    uint32_t street=pack(.45f,0,.6f,0,.1f);                                     // what is taken where nothing is loaded: never black
    struct Block {int64_t key;uint32_t at;uint16_t even,row[9];};               // at: first value in "value"
    std::vector<Block> block;std::vector<uint32_t> value,more;std::vector<int> table=std::vector<int>(1024,-1);
    static uint32_t pack(float o,float x,float y,float z,float a){const auto q=[](float v,int m){return uint32_t(std::clamp(int(v*m+.5f),0,m));};return q(o,255)|q(x*.5f+.5f,62)<<8|q(y*.5f+.5f,62)<<14|q(z*.5f+.5f,62)<<20|q(std::sqrt(std::max(0.f,a)),63)<<26;}   // 62: zero is a step of its own
    static void open(uint32_t v,float* f){f[0]=(v&255)*(1/255.f);f[1]=(v>>8&63)*(2/62.f)-1;f[2]=(v>>14&63)*(2/62.f)-1;f[3]=(v>>20&63)*(2/62.f)-1;const float a=(v>>26)*(1/63.f);f[4]=a*a;}
    static void packMore(const float* q,uint32_t* w){const auto root=[](float v){return uint32_t(std::clamp(int(std::sqrt(std::max(0.f,v))*65535.f+.5f),0,65535));};const auto tint=[](float v){return uint32_t(std::clamp(int(v*341.f+.5f),0,1023));};w[0]=root(q[0])|root(q[1])<<16;w[1]=tint(q[2])|tint(q[3])<<10|tint(q[4])<<20;}
    static void openMore(const uint32_t* w,float* q){const float a=(w[0]&65535)*(1/65535.f),b=(w[0]>>16)*(1/65535.f);q[0]=a*a;q[1]=b*b;for(int c=0;c<3;c++)q[2+c]=(w[1]>>(10*c)&1023)*(1/341.f);}
    static int64_t keyOf(int l,int face,int a,int b,int c){const auto q=[](int v){return int64_t(v&0x7ffff);};return int64_t(l)<<60|int64_t(face)<<57|q(a)<<38|q(b)<<19|q(c);}
    size_t slot(int64_t k)const{const size_t m=table.size()-1;size_t i=size_t(uint64_t(k)*0x9e3779b97f4a7c15ull>>32)&m;while(table[i]>=0&&block[table[i]].key!=k)i=(i+1)&m;return i;}
    int find(int64_t k)const{return table[slot(k)];}
    size_t bytes()const{return block.size()*sizeof(Block)+(value.size()+more.size())*4+table.size()*4;}
    // nodes: 81 values, there: which exist. limit: largest loss an even block may have (share of the whole sky)
    void add(int64_t k,const float (*node)[5],const bool* there,float limit,const float (*extra)[5]=nullptr){   // extra: for every block of a store or for none
        if(block.size()*2>=table.size()){table.assign(table.size()*2,-1);for(size_t n=0;n<block.size();n++)table[slot(block[n].key)]=int(n);}
        Block b{};b.key=k;b.at=uint32_t(value.size());float corner[4][5];if(!extra&&flat(node,there,limit,corner)){b.even=1;for(auto& c:corner)value.push_back(pack(c[0],c[1],c[2],c[3],c[4]));}
        else{int n=0;for(int j=0;j<9;j++){b.row[j]=uint16_t(n<<9);for(int i=0;i<9;i++)if(there[j*9+i]){b.row[j]|=uint16_t(1<<i);const float* f=node[j*9+i];value.push_back(pack(f[0],f[1],f[2],f[3],f[4]));if(extra){uint32_t w[2];packMore(extra[j*9+i],w);more.insert(more.end(),w,w+2);}n++;}}}
        table[slot(k)]=int(block.size());block.push_back(b);}
    // Four corners that say the same as every existing node: least squares, then checked with the packed corners
    static bool flat(const float (*node)[5],const bool* there,float limit,float (*corner)[5]){double M[4][9]{};int have=0;for(int n=0;n<81;n++)if(there[n]){const double x=n%9/8.,y=n/9/8.,w[4]={(1-x)*(1-y),x*(1-y),(1-x)*y,x*y};have++;for(int r=0;r<4;r++){for(int c=0;c<4;c++)M[r][c]+=w[r]*w[c];for(int c=0;c<5;c++)M[r][4+c]+=w[r]*node[n][c];}}if(!have)return true;double mean[5]{};for(int c=0;c<5;c++)for(int r=0;r<4;r++)mean[c]+=M[r][4+c]/have;
        for(int r=0;r<4;r++){M[r][r]+=1e-3;for(int c=0;c<5;c++)M[r][4+c]+=1e-3*mean[c];}for(int r=0;r<4;r++)for(int k=0;k<4;k++)if(k!=r){const double f=M[k][r]/M[r][r];for(int c=r;c<9;c++)M[k][c]-=f*M[r][c];}
        for(int r=0;r<4;r++){for(int c=0;c<5;c++)corner[r][c]=float(M[r][4+c]/M[r][r]);if(corner[r][0]<0||corner[r][0]>1||corner[r][4]<0)return false;for(int c=1;c<4;c++)if(std::fabs(corner[r][c])>1)return false;open(pack(corner[r][0],corner[r][1],corner[r][2],corner[r][3],corner[r][4]),corner[r]);}
        for(int n=0;n<81;n++)if(there[n]){const float x=n%9/8.f,y=n/9/8.f,w[4]={(1-x)*(1-y),x*(1-y),(1-x)*y,x*y};float g[5]{};for(int r=0;r<4;r++)for(int c=0;c<5;c++)g[c]+=w[r]*corner[r][c];if(std::fabs(g[0]-node[n][0])>limit||std::fabs(g[4]-node[n][4])>limit)return false;for(int c=1;c<4;c++)if(std::fabs(g[c]*g[0]-node[n][c]*node[n][0])>1.5f*limit+.012f)return false;}return true;}
    // ---- reading: 8 points at once -------------------------------------------------------------------------------------------------
    struct Memo {int64_t key=-1;const SkyStore* owner=nullptr;size_t many=0;int at=-1;};struct State {Memo memo[64];size_t packets=0,rounds=0,lost=0,coarse=0;};static State& state(){static thread_local State s;return s;}
    int look(State& s,int64_t k)const{Memo& m=s.memo[(uint64_t(k)*0x9e3779b97f4a7c15ull)>>58];if(m.key!=k||m.owner!=this||m.many!=block.size())m={k,this,block.size(),find(k)};return m.at;}
    struct Seen {__m256 o,x,y,z,a,sun[2],tint[3];};                              // open share; o * mean direction; light from walls; the last two only with "more"
    static constexpr int parts=10;static __m256* each(Seen& s){return &s.o;}int used()const{return more.empty()?5:parts;}
    static __m256 blend(__m256 a,__m256 b,__m256 m){return _mm256_blendv_ps(a,b,m);}
    static void add(Seen& s,__m256i v,__m256 w){const __m256i six=_mm256_set1_epi32(63);const auto f=[](__m256i q){return _mm256_cvtepi32_ps(q);};const __m256 o=_mm256_mul_ps(f(_mm256_and_si256(v,_mm256_set1_epi32(255))),_mm256_set1_ps(1/255.f)),wo=_mm256_mul_ps(w,o),two=_mm256_set1_ps(2/62.f),one=_mm256_set1_ps(1);
        const auto part=[&](int shift){return _mm256_mul_ps(wo,_mm256_sub_ps(_mm256_mul_ps(f(_mm256_and_si256(_mm256_srli_epi32(v,shift),six)),two),one));};const __m256 a=_mm256_mul_ps(f(_mm256_srli_epi32(v,26)),_mm256_set1_ps(1/63.f));
        s.o=_mm256_add_ps(s.o,wo);s.x=_mm256_add_ps(s.x,part(8));s.y=_mm256_add_ps(s.y,part(14));s.z=_mm256_add_ps(s.z,part(20));s.a=_mm256_add_ps(s.a,_mm256_mul_ps(w,_mm256_mul_ps(a,a)));}
    static void addMore(Seen& s,__m256i v,__m256i w,__m256 k){const auto f=[](__m256i q){return _mm256_cvtepi32_ps(q);};const __m256 u=_mm256_set1_ps(1/65535.f),a=_mm256_mul_ps(f(_mm256_and_si256(v,_mm256_set1_epi32(65535))),u),b=_mm256_mul_ps(f(_mm256_srli_epi32(v,16)),u);s.sun[0]=_mm256_add_ps(s.sun[0],_mm256_mul_ps(k,_mm256_mul_ps(a,a)));s.sun[1]=_mm256_add_ps(s.sun[1],_mm256_mul_ps(k,_mm256_mul_ps(b,b)));
        const __m256 t=_mm256_mul_ps(k,_mm256_set1_ps(1/341.f));const __m256i ten=_mm256_set1_epi32(1023);s.tint[0]=_mm256_add_ps(s.tint[0],_mm256_mul_ps(t,f(_mm256_and_si256(w,ten))));s.tint[1]=_mm256_add_ps(s.tint[1],_mm256_mul_ps(t,f(_mm256_and_si256(_mm256_srli_epi32(w,10),ten))));s.tint[2]=_mm256_add_ps(s.tint[2],_mm256_mul_ps(t,f(_mm256_and_si256(_mm256_srli_epi32(w,20),ten))));}
    // One level for the lanes in "todo". Returns the lanes that found a value.
    int read(State& s,__m256i level,const __m256* p,const __m256* n,int todo,Seen& out)const{
        const __m256 none=_mm256_set1_ps(-0.f),ax=_mm256_andnot_ps(none,n[0]),ay=_mm256_andnot_ps(none,n[1]),az=_mm256_andnot_ps(none,n[2]);const __m256 isx=_mm256_and_ps(_mm256_cmp_ps(ax,ay,_CMP_GT_OQ),_mm256_cmp_ps(ax,az,_CMP_GT_OQ)),isy=_mm256_andnot_ps(isx,_mm256_cmp_ps(ay,az,_CMP_GT_OQ));   // else z
        const __m256 na=blend(blend(n[2],n[1],isy),n[0],isx),pa=blend(blend(p[2],p[1],isy),p[0],isx),pu=blend(blend(p[0],p[2],isy),p[1],isx),pv=blend(blend(p[1],p[0],isy),p[2],isx),nu=blend(blend(n[0],n[2],isy),n[1],isx),nv=blend(blend(n[1],n[0],isy),n[2],isx);
        const __m256 inv=_mm256_i32gather_ps(inverse(),level,4),h=_mm256_i32gather_ps(sizes(),level,4),half=_mm256_set1_ps(.5f),x=_mm256_fmsub_ps(pu,inv,half),y=_mm256_fmsub_ps(pv,inv,half),eighth=_mm256_set1_ps(.125f);
        const __m256 bx=_mm256_floor_ps(_mm256_mul_ps(x,eighth)),by=_mm256_floor_ps(_mm256_mul_ps(y,eighth)),eight=_mm256_set1_ps(8),lx=_mm256_fnmadd_ps(bx,eight,x),ly=_mm256_fnmadd_ps(by,eight,y);
        (void)nu;(void)nv;(void)h;const __m256 bc=_mm256_floor_ps(_mm256_fmadd_ps(_mm256_mul_ps(pa,inv),half,_mm256_set1_ps(shift)));
        const __m256i ix=_mm256_cvtps_epi32(bx),iy=_mm256_cvtps_epi32(by),ic=_mm256_cvtps_epi32(bc),face=_mm256_or_si256(_mm256_castps_si256(blend(blend(_mm256_castsi256_ps(_mm256_set1_epi32(4)),_mm256_castsi256_ps(_mm256_set1_epi32(2)),isy),_mm256_setzero_ps(),isx)),_mm256_srli_epi32(_mm256_castps_si256(_mm256_cmp_ps(na,_mm256_setzero_ps(),_CMP_GT_OQ)),31)),what=_mm256_or_si256(_mm256_slli_epi32(level,3),face);
        alignas(32) int X[8],Y[8],C[8],W[8];_mm256_store_si256((__m256i*)X,ix);_mm256_store_si256((__m256i*)Y,iy);_mm256_store_si256((__m256i*)C,ic);_mm256_store_si256((__m256i*)W,what);int got=0;
        while(todo){const int i=__builtin_ctz(todo);const __m256i same=_mm256_and_si256(_mm256_and_si256(_mm256_cmpeq_epi32(ix,_mm256_set1_epi32(X[i])),_mm256_cmpeq_epi32(iy,_mm256_set1_epi32(Y[i]))),_mm256_and_si256(_mm256_cmpeq_epi32(ic,_mm256_set1_epi32(C[i])),_mm256_cmpeq_epi32(what,_mm256_set1_epi32(W[i]))));const int mine=_mm256_movemask_ps(_mm256_castsi256_ps(same))&todo;todo&=~mine;s.rounds++;
            const int at=look(s,keyOf(W[i]>>3,W[i]&7,X[i],Y[i],C[i]));if(at<0)continue;const Block& b=block[at];const uint32_t* v=value.data()+b.at;Seen r{};const __m256 one=_mm256_set1_ps(1);__m256 sum=one;
            if(b.even){const __m256 u=_mm256_mul_ps(lx,eighth),t=_mm256_mul_ps(ly,eighth),u1=_mm256_sub_ps(one,u),t1=_mm256_sub_ps(one,t);add(r,_mm256_set1_epi32(int(v[0])),_mm256_mul_ps(u1,t1));add(r,_mm256_set1_epi32(int(v[1])),_mm256_mul_ps(u,t1));add(r,_mm256_set1_epi32(int(v[2])),_mm256_mul_ps(u1,t));add(r,_mm256_set1_epi32(int(v[3])),_mm256_mul_ps(u,t));}
            else{const __m256 fx=_mm256_min_ps(_mm256_floor_ps(lx),_mm256_set1_ps(7)),fy=_mm256_min_ps(_mm256_floor_ps(ly),_mm256_set1_ps(7)),u=_mm256_sub_ps(lx,fx),t=_mm256_sub_ps(ly,fy),u1=_mm256_sub_ps(one,u),t1=_mm256_sub_ps(one,t);const __m256i cx=_mm256_cvtps_epi32(fx),cy=_mm256_cvtps_epi32(fy),in=_mm256_and_si256(same,_mm256_set1_epi32(-1));
                const __m256i rows=_mm256_mask_i32gather_epi32(_mm256_setzero_si256(),reinterpret_cast<const int*>(b.row),cy,in,2);sum=_mm256_setzero_ps();
                for(int j=0;j<2;j++){const __m256i row=j?_mm256_srli_epi32(rows,16):_mm256_and_si256(rows,_mm256_set1_epi32(0xffff)),bits=_mm256_and_si256(row,_mm256_set1_epi32(511)),below=_mm256_and_si256(bits,_mm256_sub_epi32(_mm256_sllv_epi32(_mm256_set1_epi32(1),cx),_mm256_set1_epi32(1)));
                    const __m256i few=_mm256_setr_epi8(0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4,0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4),low=_mm256_set1_epi32(15),cnt=_mm256_and_si256(_mm256_add_epi32(_mm256_shuffle_epi8(few,_mm256_and_si256(below,low)),_mm256_shuffle_epi8(few,_mm256_and_si256(_mm256_srli_epi32(below,4),low))),_mm256_set1_epi32(255));   // below has at most 7 bits
                    __m256i place=_mm256_add_epi32(_mm256_srli_epi32(row,9),cnt);for(int k=0;k<2;k++){const __m256i there=_mm256_and_si256(_mm256_cmpgt_epi32(_mm256_and_si256(_mm256_srlv_epi32(bits,k?_mm256_add_epi32(cx,_mm256_set1_epi32(1)):cx),_mm256_set1_epi32(1)),_mm256_setzero_si256()),in);const __m256 w=_mm256_and_ps(_mm256_mul_ps(k?u:u1,j?t:t1),_mm256_castsi256_ps(there));
                        add(r,_mm256_mask_i32gather_epi32(_mm256_setzero_si256(),reinterpret_cast<const int*>(v),place,there,4),w);if(!more.empty()){const int* e=reinterpret_cast<const int*>(more.data()+size_t(b.at)*2);addMore(r,_mm256_mask_i32gather_epi32(_mm256_setzero_si256(),e,_mm256_slli_epi32(place,1),there,4),_mm256_mask_i32gather_epi32(_mm256_setzero_si256(),e+1,_mm256_slli_epi32(place,1),there,4),w);}sum=_mm256_add_ps(sum,w);place=_mm256_sub_epi32(place,there);}}}
            const __m256 ok=_mm256_and_ps(_mm256_castsi256_ps(same),_mm256_cmp_ps(sum,_mm256_set1_ps(.02f),_CMP_GT_OQ)),q=_mm256_div_ps(one,_mm256_max_ps(sum,_mm256_set1_ps(.02f)));const int good=_mm256_movemask_ps(ok)&mine;got|=good;
            const __m256 m=_mm256_and_ps(ok,lanes(mine));out.o=blend(out.o,_mm256_mul_ps(r.o,q),m);out.x=blend(out.x,_mm256_mul_ps(r.x,q),m);out.y=blend(out.y,_mm256_mul_ps(r.y,q),m);out.z=blend(out.z,_mm256_mul_ps(r.z,q),m);out.a=blend(out.a,_mm256_mul_ps(r.a,q),m);if(!more.empty())for(int c=5;c<parts;c++)each(out)[c]=blend(each(out)[c],_mm256_mul_ps(each(r)[c],q),m);}
        return got;}
    static __m256 lanes(int m){return _mm256_castsi256_ps(_mm256_cmpgt_epi32(_mm256_and_si256(_mm256_set1_epi32(m),_mm256_setr_epi32(1,2,4,8,16,32,64,128)),_mm256_setzero_si256()));}
    static const float* sizes(){static const float s[levels]={.08f,.16f,.32f,.64f,1.28f};return s;}static const float* inverse(){static const float s[levels]={12.5f,6.25f,3.125f,1.5625f,.78125f};return s;}
    // One stored node, 0..8 in the block. False: does not exist
    bool node(const Block& b,int i,int j,float* f)const{const uint32_t* v=value.data()+b.at;if(b.even){const float x=i*.125f,y=j*.125f,w[4]={(1-x)*(1-y),x*(1-y),(1-x)*y,x*y};for(int c=0;c<5;c++)f[c]=0;for(int r=0;r<4;r++){float g[5];open(v[r],g);for(int c=0;c<5;c++)f[c]+=w[r]*g[c];}for(int c=5;c<parts;c++)f[c]=c>6;return true;}
        const int row=b.row[j],bits=row&511;if(!(bits>>i&1))return false;const int at=(row>>9)+__builtin_popcount(unsigned(bits&((1<<i)-1)));open(v[at],f);if(!more.empty())openMore(more.data()+(size_t(b.at)+at)*2,f+5);else for(int c=5;c<parts;c++)f[c]=c>6;return true;}
    // Few pixels, one at a time: thin parts whose own cell does not exist. First the nearest node whose face looks about the same way, then the darkest one around; false: nothing is loaded here
    bool rescue(State& s,const float* p,const float* n,int from,float* f)const{
        for(int pass=0;pass<2;pass++)for(int l=from;l<levels;l++){const float inv=inverse()[l];float best=1e9f;for(int a=0;a<3;a++)for(int side=0;side<2;side++){const float along=side?n[a]:-n[a];if(!pass&&along<.35f)continue;const int u=(a+1)%3,v=(a+2)%3,U=int(std::floor(p[u]*inv)),V=int(std::floor(p[v]*inv)),C=int(std::floor(std::fma(p[a]*inv,.5f,shift)));
                for(int c=-1;c<2;c++)for(int j=-1;j<2;j++)for(int i=-1;i<2;i++){const int at=look(s,keyOf(l,a*2+side,(U+i)>>3,(V+j)>>3,C+c));float g[parts];if(at<0||!node(block[at],(U+i)&7,(V+j)&7,g))continue;const float x=p[u]*inv-.5f-(U+i),y=p[v]*inv-.5f-(V+j),worth=pass?g[0]+g[4]:x*x+y*y+4*c*c+3*(1-along);if(worth<best){best=worth;std::memcpy(f,g,sizeof g);}}}
            if(best<1e8f)return true;}
        return false;}
    // p: metres in the city; n: true normal; far: plain distance from the eye in metres (the zoom is already in "pixel"). live: lanes wanted
    Seen at(const __m256* p,const __m256* n,__m256 far,int live)const{State& s=state();s.packets++;const __m256 wide=_mm256_mul_ps(far,_mm256_set1_ps(pixel*pixels));__m256i level=_mm256_setzero_si256();for(int l=1;l<levels;l++)level=_mm256_sub_epi32(level,_mm256_castps_si256(_mm256_cmp_ps(wide,_mm256_set1_ps(sizes()[l]),_CMP_GE_OQ)));
        float f[5];open(street,f);Seen r{_mm256_set1_ps(f[0]),_mm256_set1_ps(f[0]*f[1]),_mm256_set1_ps(f[0]*f[2]),_mm256_set1_ps(f[0]*f[3]),_mm256_set1_ps(f[4]),{_mm256_setzero_ps(),_mm256_setzero_ps()},{_mm256_set1_ps(1),_mm256_set1_ps(1),_mm256_set1_ps(1)}};int todo=live&~read(s,level,p,n,live,r);
        const __m256i last=_mm256_set1_epi32(levels-1);__m256i l=level;for(int k=1;k<levels&&todo;k++){s.coarse+=__builtin_popcount(todo);l=_mm256_min_epi32(_mm256_add_epi32(l,_mm256_set1_epi32(1)),last);todo&=~read(s,l,p,n,todo,r);}if(todo){alignas(32) float P_[3][8],N_[3][8],v[parts][8];alignas(32) int L[8];for(int c=0;c<3;c++)_mm256_store_ps(P_[c],p[c]),_mm256_store_ps(N_[c],n[c]);_mm256_store_si256((__m256i*)L,level);for(int c=0;c<parts;c++)_mm256_store_ps(v[c],each(r)[c]);int dim=-1;for(int i=0;i<8;i++)if((live&~todo)>>i&1&&(dim<0||v[0][i]+v[4][i]<v[0][dim]+v[4][dim]))dim=i;
            for(int i=0;i<8;i++)if(todo>>i&1){const float a[3]={P_[0][i],P_[1][i],P_[2][i]},b[3]={N_[0][i],N_[1][i],N_[2][i]};float g[parts];if(rescue(s,a,b,L[i],g)){for(int c=5;c<parts;c++)v[c][i]=g[c];v[0][i]=g[0];for(int c=1;c<4;c++)v[c][i]=g[0]*g[c];v[4][i]=g[4];}else if(dim>=0)for(int c=0;c<parts;c++)v[c][i]=v[c][dim];else s.lost++;}
            for(int c=0;c<parts;c++)each(r)[c]=_mm256_load_ps(v[c]);}
        // The last third of a level blends into the next, so no line shows where cells grow
        const __m256 rise=_mm256_mul_ps(_mm256_fmsub_ps(wide,_mm256_i32gather_ps(inverse(),level,4),_mm256_set1_ps(1.62f)),_mm256_set1_ps(1/.38f)),t=_mm256_min_ps(_mm256_set1_ps(1),rise);const int next=_mm256_movemask_ps(_mm256_and_ps(_mm256_cmp_ps(t,_mm256_setzero_ps(),_CMP_GT_OQ),_mm256_castsi256_ps(_mm256_cmpgt_epi32(last,level))))&live&~todo;
        if(next){Seen c=r;read(s,_mm256_min_epi32(_mm256_add_epi32(level,_mm256_set1_epi32(1)),last),p,n,next,c);const __m256 w=_mm256_and_ps(t,lanes(next));const auto mix=[&](__m256 a,__m256 b){return _mm256_fmadd_ps(_mm256_sub_ps(b,a),w,a);};for(int k=0;k<used();k++)each(r)[k]=mix(each(r)[k],each(c)[k]);}
        return r;}
};
}
