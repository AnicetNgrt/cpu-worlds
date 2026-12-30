#pragma once
// HEAD. One closed surface from a control net: 24 columns round the head, 36 rows from the crown to inside the neck. Rows run along brow, crease,
// both lid margins, nose, lips and jaw, so that eyes and mouth have their loops. The net is given as places ON the skin (average measures of the human
// head, nobody's likeness) and smoothed as a bicubic surface, the same as subdivision without end. Then baked: distance in 3 mm cells for the whole
// head, in 1 mm cells for the face. People differ by shifts of the same points. Head frame of people.hpp: x to the right, y up, face along -z; metres.
#include <array>
#include <atomic>
#include <mutex>
#include "people.hpp"
#include "lanes.hpp"
#include <vector>
namespace civ::life {
struct Net {
    static constexpr int R=36,C=24;V p[R][C];
    // Right half of the face in millimetres, midline first, then outwards to the front of the temple. Rows: forehead to under the jaw.
    static const float (*face())[8][3]{static const float F[31][8][3]={
        {{0,92,-72},{8,92,-71.6f},{16.5f,92,-69.5f},{25,91.5f,-65.5f},{32.5f,91,-59.5f},{40.5f,90,-50.5f},{48.5f,89,-39},{57,88,-19}},
        {{0,74,-86.5f},{9,74,-86},{18,74,-84},{27,74,-80.5f},{34.5f,73.5f,-75},{43.5f,73,-66},{52,72,-53},{62,70,-31}},
        {{0,54,-93},{9,54,-92.7f},{18,54,-91},{27,54,-88},{36,54,-83},{46,54,-74.5f},{56,54,-62},{67,53,-41}},
        {{0,38,-94.2f},{9,38,-94},{18,38.5f,-93.2f},{27,39,-90.8f},{36,40,-86.6f},{47,40,-79},{57,39,-67.5f},{69,37,-47}},
        {{0,26,-94.4f},{8.5f,26,-94.5f},{17.5f,27,-94.7f},{27,29,-93.4f},{36,30.5f,-90.2f},{46,30,-84},{55.5f,27,-74},{68,26,-51}},                 // brow
        {{0,15,-92.4f},{7.3f,16,-91.4f},{14.5f,18,-89.5f},{23,20.5f,-90},{32,22,-89.2f},{42,21.5f,-83.8f},{51.5f,18.5f,-74.5f},{66.5f,17,-51.5f}},     // root of the nose, under the brow
        {{0,8,-91.8f},{6.4f,9.5f,-88.8f},{13.6f,9.7f,-82.2f},{22,12.6f,-84.8f},{31.5f,13.9f,-86.6f},{41,12.8f,-82.6f},{49,9,-74.8f},{65.5f,9,-51.5f}},  // crease of the upper lid
        {{0,4,-93.4f},{6.4f,6,-89.4f},{14.6f,6,-80.4f},{23,8.9f,-84.9f},{31.5f,10.6f,-87.2f},{40.5f,9.6f,-84.1f},{47.6f,6.4f,-75.8f},{65.2f,6,-51.5f}},
        {{0,1.5f,-95.2f},{6.5f,3.5f,-90.8f},{15.6f,2.6f,-79.8f},{22.5f,6.1f,-85.3f},{31.5f,8.3f,-88},{40,6.9f,-85.5f},{46.4f,4.4f,-77.4f},{65,4,-51.5f}},   // upper margin, front edge
        {{0,.3f,-95.8f},{6.6f,2.6f,-91.2f},{16,2.4f,-79},{22.6f,5.7f,-83},{31.5f,7.9f,-86.3f},{39.9f,6.5f,-83.3f},{46.1f,4.2f,-76.6f},{65,3,-51.5f}},       // on the ball
        {{0,-1,-96.4f},{6.7f,1.6f,-91.6f},{17,1.9f,-77.2f},{23,3.5f,-74},{31.5f,3.5f,-73},{40,3.8f,-74},{45.4f,3.6f,-74.8f},{65,2,-51.5f}},              // behind the ball's front
        {{0,-2.4f,-97.2f},{6.8f,.4f,-92.2f},{16,1.4f,-79},{23,-.6f,-82.3f},{31.5f,-1.4f,-85.7f},{40.3f,-.4f,-82},{46.1f,3,-76.6f},{65,0,-51.5f}},
        {{0,-4,-98.2f},{6.9f,-.8f,-92.8f},{15.6f,1,-79.9f},{22.9f,-1.1f,-84.3f},{31.5f,-1.9f,-87.2f},{40.4f,-.9f,-84.1f},{46.4f,2.6f,-77.4f},{65,-2,-51.5f}},   // lower margin, front edge
        {{0,-8,-100.2f},{7.1f,-6,-94.2f},{14.3f,-4,-84},{22.5f,-6,-86},{31.5f,-7.2f,-87.4f},{41,-6,-84},{50,-3,-76},{65.5f,-6,-52}},
        {{0,-15,-104.5f},{7.4f,-13,-97},{14.8f,-13,-87.6f},{23.5f,-14,-88},{32.5f,-15,-87.2f},{42.5f,-14,-83.2f},{53,-11.5f,-75},{67,-14,-52}},
        {{0,-22,-109.3f},{7,-21,-102.6f},{15,-22,-90.4f},{24.5f,-23,-89.4f},{34,-24,-87.2f},{44.5f,-23.5f,-82},{54.5f,-21,-73},{67.5f,-22,-50}},              // cheekbone
        {{0,-28,-111.8f},{7.8f,-28.5f,-106.4f},{16.4f,-29,-97.6f},{20.8f,-31,-89.4f},{33.5f,-33,-87},{45,-33,-80.5f},{55,-31,-69.5f},{66.5f,-32,-45.5f}},           // tip
        {{0,-34,-109},{7.2f,-35.2f,-104.6f},{17,-34.6f,-98},{21,-38,-89.8f},{33,-42,-86.2f},{44.5f,-42,-78.2f},{54,-41,-66},{64.5f,-42,-41.5f}},
        {{0,-38.5f,-99.5f},{6.4f,-38.8f,-98.5f},{15.2f,-38.8f,-95},{21.6f,-44.5f,-90.2f},{32.5f,-49,-84.8f},{43.5f,-49.5f,-75.4f},{52.5f,-49,-62.5f},{62.5f,-50,-37.5f}},   // base of the nose
        {{0,-47,-97.6f},{5.2f,-47,-99.8f},{12.8f,-47.5f,-96.4f},{21.5f,-51,-90.4f},{31.5f,-55.5f,-83.2f},{42,-56.5f,-72.4f},{51,-56.5f,-59},{60.5f,-58,-33.5f}},
        {{0,-54.4f,-100.4f},{5.2f,-52.6f,-101.6f},{12.6f,-55.8f,-97.6f},{20.5f,-59.5f,-90},{30.5f,-61.5f,-82},{40.5f,-63,-69.8f},{49.5f,-63.5f,-55.5f},{58.5f,-65,-30.5f}},       // edge of the upper lip
        {{0,-59.3f,-102.2f},{5.5f,-58.8f,-101.6f},{13,-59.9f,-97},{20.8f,-62,-88.2f},{29.8f,-65,-81.2f},{39.5f,-67.5f,-67.8f},{48,-69,-53},{56.5f,-71,-28}},
        {{0,-63,-94.6f},{6,-62.6f,-94.2f},{13.2f,-62.9f,-90.8f},{21.8f,-64.1f,-84.8f},{29.4f,-67.5f,-80.7f},{38.6f,-71,-66.4f},{46.5f,-74,-51},{54.5f,-76.5f,-26}},             // where the lips meet
        {{0,-67,-101},{6,-67,-100.4f},{13.4f,-66.5f,-95.6f},{20.8f,-66.4f,-87.4f},{28.8f,-70.5f,-80.4f},{37.6f,-75,-65.4f},{45.5f,-79,-49.5f},{55,-82,-24.5f}},
        {{0,-72.6f,-98.2f},{6,-72.4f,-97.6f},{13,-71.2f,-93.2f},{20,-71,-87},{28,-75,-79.5f},{36,-80,-64.4f},{44.2f,-85,-48},{54,-88,-23}},
        {{0,-79,-90.4f},{6.5f,-79,-90},{13,-78.5f,-88.2f},{19.8f,-78.5f,-84},{27,-82,-77},{34.8f,-87,-62.4f},{42.8f,-91.5f,-46.5f},{52,-94.5f,-22}},                      // hollow over the chin
        {{0,-90,-94},{7,-90,-93},{13.6f,-90,-89.5f},{19.5f,-89.5f,-83.5f},{25.5f,-91.5f,-75},{33,-95,-60.8f},{40.8f,-98,-45},{49,-99.5f,-21.5f}},
        {{0,-101,-89.5f},{7,-101,-88.5f},{13,-100.5f,-84.5f},{18.5f,-99.5f,-78},{24,-100,-69},{30.5f,-102,-55},{37.5f,-104,-41},{45.5f,-106,-19.5f}},
        {{0,-107.5f,-79},{6.5f,-107.5f,-78},{12,-107,-74},{17,-106,-67},{22,-106,-58.5f},{28.5f,-107,-46},{35.5f,-109,-33},{43.5f,-112,-15}},
        {{0,-109,-58},{6,-109.5f,-57},{12,-110,-54},{17.5f,-110.5f,-49},{23,-111.5f,-42},{30,-113.5f,-33},{37,-117,-21},{44,-121,-6}},
        {{0,-118,-42},{7,-118,-41.5f},{14,-119,-40},{20.5f,-120,-37},{27,-121,-32.5f},{34,-123,-25},{41,-127,-13},{47.5f,-131,2}}};return F;}
    static float eyes(float g,float y){return ease(6.f,14.f,g)*(1-ease(48.f,64.f,g))*ease(-28.f,-9.f,y)*(1-ease(15.f,34.f,y));}      // 1 round the eyes, 0 away from them
    // Widest half, its place and the back of the head at a height, millimetres.
    static V round(float y){static const float K[13][4]={{119,3,12,16},{107,43,13,67},{91,61,13,86.5f},{74,70.5f,13,97},{54,74.5f,12,103},{38,75.5f,12,105},{20,75.5f,13,105},{0,73,15,100},{-20,69.5f,17,91},{-40,64.5f,18,79},{-60,60,17,69},{-90,57,14,61},{-135,55,10,57}};
        int i=0;while(i<11&&y<K[i+1][0])++i;const float t=sat((K[i][0]-y)/(K[i][0]-K[i+1][0]));return {mix(K[i][1],K[i+1][1],t),mix(K[i][2],K[i+1][2],t),mix(K[i][3],K[i+1][3],t)};}
    // Everything the net is made from. A new value used below belongs in here too.
    static std::array<float,18> from(const Who& w){return {w.age,w.shape,w.full,w.mood,w.fold,w.bridge,w.noseL,w.noseW,w.jaw,w.chin,w.lip,w.eye,w.gap,w.brow,w.cheek,w.slant,w.crook,0.f};}
    explicit Net(const Who& w){
        static const float turn[13]={0,8,16,25,34,45,57,73,83,96,125,153,180},back[31]={92,74,54,38,28,20,14,11,9,7.5f,6,4.5f,3,-2,-8,-15,-22,-29,-35,-42,-48,-53,-58,-63,-69,-76,-84,-92,-99,-107,-116};
        const auto f=face();const float man=1-(w.shape+1)/2,old=ease(45,80,w.age),fat=w.full,kid=w.young();
        const auto soft=[](float a,float n){return (a<0?-1.f:1.f)*same::pow(std::abs(a),2/n);};
        for(int c=0;c<=12;++c){V q[R];q[0]={0,119,17};const float a=turn[c]*.0174533f,s=soft(same::sin(a),2.2f),k=soft(same::cos(a),2.2f);
            q[1]={21*s,117.2f,16-(k>0?28.f:22.f)*k};q[2]={45*s,107.5f,14-(k>0?58.f:52.f)*k};
            for(int r=0;r<31;++r){if(c<8){q[r+3]={f[r][c][0],f[r][c][1],f[r][c][2]};continue;}
                const float u[5]={.2f,.4f,.65f,.85f,1},y=mix(f[r][7][1],back[r],u[c-8]);const V e=round(y);q[r+3]=c==8?V{mix(f[r][7][0],e.x,.62f)+1.2f,y,mix(f[r][7][2],e.y,.52f)}:V{e.x*(c==9?1:c==10?.82f:c==11?.44f:0),y,e.y+(e.z-e.y)*(c==9?0:c==10?.66f:c==11?.92f:1)};}
            q[34]={q[33].x*.55f,-112,mix(q[33].z,8.f,.45f)};q[35]={0,-100,8};
            for(int r=0;r<R;++r){V v=q[r];const float g=std::abs(v.x),up=v.y,ahead=sat((-v.z-30)/40);
                // Shifts: bones, sex, age, weight. Millimetres at full strength; small sums of smooth hills, so no dent can appear.
                const auto hill=[&](float x,float y,float wx,float wy){return same::exp(-(g-x)*(g-x)/(wx*wx)-(up-y)*(up-y)/(wy*wy))*ahead;};
                const float nose=same::exp(-g*g/170)*ease(16.f,-24.f,up)*ease(-43.f,-36.f,up)*ahead;v.z-=nose*(w.noseL-1)*22;v.x*=1+(w.noseW-1)*.8f*hill(10,-32,13,11);
                v.z-=hill(27,29,17,12)*(2.f*man-.6f+3.f*(w.brow-1));v.z-=hill(0,8,11,13)*w.bridge;v.z-=hill(0,-92,20,15)*(3*man-1+15*(w.chin-1));v.y-=ease(-55.f,-105.f,up)*((w.chin-1)*22+2*man-1);
                const float low=ease(-35.f,-85.f,up)*ease(18.f,42.f,g);v.x*=1+low*(.34f*(w.jaw-1)+.05f*man-.02f+.05f*fat);v.x*=1+.20f*(w.cheek-1)*same::exp(-(up+18)*(up+18)/500)*ease(30.f,60.f,g);
                const float lips=same::exp(-(up+63)*(up+63)/60)*ease(24.f,14.f,g)*ahead;v.z-=lips*(w.lip-1)*5;v.y=v.y+lips*(up+63)*(w.lip-1)*.55f;
                {const float side=ease(-20.f,-42.f,v.z)*ease(-86.f,-70.f,v.z),out=g>1?1.f:0.f;const auto at=[&](float y,float wide){return same::exp(-(up-y)*(up-y)/(wide*wide))*ease(44.f,58.f,g)*side*out;};      // hollow temple, cheekbone, hollow under it
                    v.x+=-5.5f*at(27,20)*(1-.5f*fat)+2.4f*at(-17,11)-3.f*at(-48,15)*(1-kid)*(1-fat);v.z+=man*3.5f*ease(42.f,92.f,up)*ahead;}
                {const float m=w.mood,x2=std::min(1.4f,g*g/506.f),row=same::exp(-(up+64)*(up+64)/130);v.y+=4.5f*m*x2*row*ease(46.f,24.f,g)*ahead;v.x+=(g>1?1:0)*2.2f*m*hill(23,-64,9,9);v.z+=1.3f*m*hill(23,-64,8,9);v.z-=2.4f*m*hill(35,-30,13,12);v.y+=1.6f*m*hill(35,-32,14,13);}
                const float puff=hill(42,-45,17,24);v.z-=puff*(5*fat-1.5f+7*kid-3*old);v.y+=kid*9.f*ease(-74.f,-104.f,up);v.z-=kid*3.f*hill(24,-52,16,16);
                // A child: high round forehead, so that the features sit lower; full cheeks, small jaw, short chin, small nose, thin neck.
                if(kid>0){v.y+=kid*5.f*ease(26.f,95.f,up);v.z-=kid*2.f*hill(0,58,40,24);v.x*=1-kid*(.075f*low+.10f*ease(-96.f,-112.f,up));v.z+=kid*2.5f*nose;v.x*=1-.07f*kid*hill(10,-32,13,11);v.x+=(g>1?1:0)*kid*2.f*puff;}
                v.x+=puff*(2.5f*fat-1)*(g>1?1:0);v.z+=hill(24,-8,12,7)*1.6f*old;
                // The eyes sit where this person's eyeballs are (w.gap); lids by age, opening, slant and fold. Moved lids stay on the ball.
                if(ahead>0){const float at=eyes(g,up);v.x+=at*(w.gap-1)*31.5f*(g>1?1:0);const int e=r-3;if(e>=6&&e<=12&&c>=2&&c<=6){static const float hi[7]={.45f,.75f,1,1,0,0,0},lo[7]={0,0,0,0,0,1,1};const float side=c==2||c==6?.3f:1,x=g-31.5f,was=v.y;
                        v.y+=side*(hi[e-6]*(.15f+4.5f*(w.eye-1)-1.3f*old)+lo[e-6]*(.35f+.45f*w.mood-2.f*(w.eye-1)-.5f*old))+x*(w.slant-.03f)*.8f;if(e>=8&&e!=10){const auto ball=[&](float y){return std::sqrt(std::max(20.f,13.5f*13.5f-x*x-(y-4)*(y-4)));};v.z+=(ball(was)-ball(v.y))*side;}
                        if(e==6)v.z-=side*(2.2f*w.fold+.8f*old);if(e==7)v.z-=side*1.f*w.fold;}}
                p[r][c]=v;if(c>0&&c<12){p[r][C-c]={-v.x,v.y,v.z};}}}
        // Nobody is the same on both sides.
        for(auto& r:p)for(V& v:r){const float a=sat((-v.z-20)/60);const float calm=1-.85f*eyes(std::abs(v.x),v.y);v.x+=calm*a*w.crook*(1.1f*same::sin(v.y*.028f+w.crook*3)+.5f);v.y+=calm*a*w.crook*.022f*v.x;}
        for(auto& r:p)for(V& v:r)v=v*.001f;}
    V at(const V (&q)[R][C],int r,int c)const{c=(c%C+C)%C;return r<0?q[-r][(c+C/2)%C]:r>=R?q[2*R-2-r][(c+C/2)%C]:q[r][c];}
    // Points on the skin become points of the net: a few rounds of taking back what the smoothing moved.
    void settle(){static thread_local V want[R][C],now[R][C];for(int r=0;r<R;++r)for(int c=0;c<C;++c)want[r][c]=p[r][c];
        for(int n=0;n<6;++n){for(int r=0;r<R;++r)for(int c=0;c<C;++c)now[r][c]=place(r,c,0,0);for(int r=1;r<R-1;++r)for(int c=0;c<C;++c)p[r][c]=p[r][c]+(want[r][c]-now[r][c])*.8f;}}
    V place(int r,int c,float u,float v)const{const auto B=[](float t,float (&b)[4]){const float s=1-t;b[0]=s*s*s/6;b[1]=(3*t*t*t-6*t*t+4)/6;b[2]=(3*s*s*s-6*s*s+4)/6;b[3]=t*t*t/6;};float a[4],b[4];B(u,a);B(v,b);V s;for(int i=0;i<4;++i)for(int j=0;j<4;++j)s=s+at(p,r-1+i,c-1+j)*(a[i]*b[j]);return s;}
};
// Distance to the surface in cells, hundredths of a millimetre.
struct Cells {
    V o;float h=.003f;int nx=0,ny=0,nz=0;std::vector<int16_t> d;
    void make(V lo,V hi,float cell){o=lo;h=cell;nx=int((hi.x-lo.x)/h)+2;ny=int((hi.y-lo.y)/h)+2;nz=int((hi.z-lo.z)/h)+2;}
    F8 at(W q)const{const F8 zero(0.f),x=min_(max_((q.x-o.x)*F8(1/h),zero),F8(nx-1.001f)),y=min_(max_((q.y-o.y)*F8(1/h),zero),F8(ny-1.001f)),z=min_(max_((q.z-o.z)*F8(1/h),zero),F8(nz-1.001f)),ix=floor_(x),iy=floor_(y),iz=floor_(z),u=x-ix,v=y-iy,w=z-iz;
        const __m256i i=_mm256_add_epi32(_mm256_cvtps_epi32(ix.v),_mm256_mullo_epi32(_mm256_set1_epi32(nx),_mm256_add_epi32(_mm256_cvtps_epi32(iy.v),_mm256_mullo_epi32(_mm256_set1_epi32(ny),_mm256_cvtps_epi32(iz.v)))));
        const auto pair=[&](int more){const __m256i g=_mm256_i32gather_epi32(reinterpret_cast<const int*>(d.data()+more),i,2);const F8 a=_mm256_cvtepi32_ps(_mm256_srai_epi32(_mm256_slli_epi32(g,16),16)),b=_mm256_cvtepi32_ps(_mm256_srai_epi32(g,16));return a+(b-a)*u;};
        const F8 a=pair(0),b=pair(nx),c=pair(nx*ny),e=pair(nx*ny+nx),f=a+(b-a)*v,g=c+(e-c)*v;return (f+(g-f)*w)*F8(1e-5f);}
};
struct Head {
    Cells all,fine;double ms=0;
    std::vector<V> skin,dir;int rows=0,cols=0;                                      // the fine surface itself, only when asked for (headhit.cpp)
    // Later: only what the head is made from; made by the first who reads it, everybody else waits for that one. The values are the same either way.
    struct Later {};
    explicit Head(const Who& w,bool keep=false):from(w){build(w,keep);ready.store(true,std::memory_order_release);}
    Head(const Who& w,Later):from(w){}
    void need()const{if(__builtin_expect(!ready.load(std::memory_order_acquire),0))finish();}
    bool unasked()const{return !asked.load(std::memory_order_relaxed)&&!ready.load(std::memory_order_relaxed);}
    bool mark()const{return !asked.exchange(true,std::memory_order_relaxed);}
private:
    Who from;mutable std::once_flag once;mutable std::atomic<bool> ready{false},asked{false};
    void finish()const{std::call_once(once,[&]{const_cast<Head*>(this)->build(from,false);ready.store(true,std::memory_order_release);});}
    void build(const Who& w,bool keep){
        static thread_local Net n(w);n=Net(w);n.settle();constexpr int S=8,U=Net::C*S,L=(Net::R-1)*S+1;std::vector<V> p(size_t(U*L)),m(size_t(U*L));
        for(int i=0;i<L;++i)for(int j=0;j<U;++j)p[size_t(i*U+j)]=n.place(std::min(i/S,Net::R-2),j/S,i==L-1?1.f:(i%S)/float(S),(j%S)/float(S));
        for(int e:{0,L-1}){V c;for(int j=0;j<U;++j)c=c+p[size_t(e*U+j)]*(1.f/U);for(int j=0;j<U;++j)p[size_t(e*U+j)]=c;}                      // both ends closed
        const auto P=[&](int i,int j){return p[size_t(i*U+(j+U)%U)];};for(int i=0;i<L;++i)for(int j=0;j<U;++j){const V a=P(std::min(L-1,i+1),j)-P(std::max(0,i-1),j),b=P(i,j+1)-P(i,j-1);V q=cross(a,b);const float l=len(q);m[size_t(i*U+j)]=l>1e-12f?q*(1/l):V{0,i?-1.f:1.f,0};}
        {const int i=2*S,j=0;if(m[size_t(i*U+j)].y<0)for(V& q:m)q=q*-1.f;}m[0]={0,1,0};for(int j=0;j<U;++j)m[size_t(j)]={0,1,0};
        if(keep){skin=p;dir=m;rows=L;cols=U;}
        V lo{1,1,1},hi{-1,-1,-1};for(V q:p){lo={std::min(lo.x,q.x),std::min(lo.y,q.y),std::min(lo.z,q.z)};hi={std::max(hi.x,q.x),std::max(hi.y,q.y),std::max(hi.z,q.z)};}const V e{.012f,.012f,.012f};all.make(lo-e,hi+e,.003f);fine.make({-.054f,-.084f,-.120f},{.054f,.032f,-.064f},.001f);
        for(Cells* g:{&all,&fine}){std::vector<float> d(size_t(g->nx)*g->ny*g->nz,1e9f);const float band=2.6f*g->h;const std::vector<float> most=near_to(*g,p,band);
            for(int i=0;i+1<L;++i)for(int j=0;j<U;++j)for(int k=0;k<2;++k){const int A=i*U+j,B=(i+1)*U+(j+1)%U,D=k?i*U+(j+1)%U:(i+1)*U+j;put(*g,d,p[size_t(A)],p[size_t(B)],p[size_t(D)],m[size_t(A)],m[size_t(B)],m[size_t(D)],band,most);}
            // Inside or outside: how often the closed surface is crossed on the way along z. Directions near a sharp edge (lids, lips) cannot tell.
            struct Cross {float z;int way;};std::vector<std::vector<Cross>> line(size_t(g->nx)*g->ny);
            for(int i=0;i+1<L;++i)for(int j=0;j<U;++j)for(int k=0;k<2;++k){const V a=p[size_t(i*U+j)],b=p[size_t((i+1)*U+(j+1)%U)],c=p[size_t(k?i*U+(j+1)%U:(i+1)*U+j)];const double ax=(double(a.x)-g->o.x)/g->h-1.37e-4,ay=(double(a.y)-g->o.y)/g->h-2.11e-4,bx=(double(b.x)-g->o.x)/g->h-1.37e-4,by=(double(b.y)-g->o.y)/g->h-2.11e-4,cx=(double(c.x)-g->o.x)/g->h-1.37e-4,cy=(double(c.y)-g->o.y)/g->h-2.11e-4,area=((bx-ax)*(cy-ay)-(by-ay)*(cx-ax))*(k?-1:1);if(area==0)continue;
                const int x0=std::max(0,int(std::ceil(std::min({ax,bx,cx})))),x1=std::min(g->nx-1,int(std::floor(std::max({ax,bx,cx})))),y0=std::max(0,int(std::ceil(std::min({ay,by,cy})))),y1=std::min(g->ny-1,int(std::floor(std::max({ay,by,cy}))));
                for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){const double A=(bx-x)*(cy-y)-(by-y)*(cx-x),B=(cx-x)*(ay-y)-(cy-y)*(ax-x),C=(ax-x)*(by-y)-(ay-y)*(bx-x);if(!((A>0&&B>0&&C>0)||(A<0&&B<0&&C<0)))continue;const double s=1/(A+B+C);line[size_t(x+g->nx*y)].push_back({float((A*a.z+B*b.z+C*c.z)*s),area>0?1:-1});}}
            const auto sign=[&](bool all_){for(int y=0;y<g->ny;++y)for(int x=0;x<g->nx;++x){const auto& q=line[size_t(x+g->nx*y)];for(int z=0;z<g->nz;++z){float& v=d[size_t(x+g->nx*(y+g->ny*z))];if(!all_&&std::abs(v)>1e8f)continue;const float at=g->o.z+z*g->h;int n=0;for(const Cross& e:q)if(e.z<at)n+=e.way;v=n?-std::abs(v):std::abs(v);}}};
            sign(false);spread(*g,d);sign(true);g->d.assign(d.size()+2,0);for(size_t i=0;i<d.size();++i)g->d[i]=int16_t(std::clamp(d[i]*1e5f,-32000.f,32000.f));}}
    // fast-carve: how far each cell is from the nearest point of the net at most; only points in whose band it lies, so one of their triangles is measured there.
public:
    static std::vector<float> near_to(const Cells& g,const std::vector<V>& p,float band){std::vector<float> r(size_t(g.nx)*g.ny*g.nz+8,1e9f);const __m256 step8=_mm256_setr_ps(0,1,2,3,4,5,6,7);const float b=band*.999f;
        for(const V& q:p){const auto lo=[&](float x,float o){return std::max(0,int(std::ceil((x-b-o)/g.h)));};const auto hi=[&](float x,float o,int n){return std::min(n-1,int(std::floor((x+b-o)/g.h)));};const int x0=lo(q.x,g.o.x),x1=hi(q.x,g.o.x,g.nx),y0=lo(q.y,g.o.y),y1=hi(q.y,g.o.y,g.ny),z0=lo(q.z,g.o.z),z1=hi(q.z,g.o.z,g.nz);
            for(int z=z0;z<=z1;++z)for(int y=y0;y<=y1;++y)for(int X=x0;X<=x1;X+=8){const float ey=g.o.y+float(y)*g.h-q.y,ez=g.o.z+float(z)*g.h-q.z;const __m256 in=_mm256_cmp_ps(step8,_mm256_set1_ps(float(x1-X+1)),_CMP_LT_OQ),ex=_mm256_add_ps(_mm256_mul_ps(_mm256_add_ps(_mm256_set1_ps(float(X)),step8),_mm256_set1_ps(g.h)),_mm256_set1_ps(g.o.x-q.x));
                float* at=&r[size_t(X+g.nx*(y+g.ny*z))];const __m256 was=_mm256_loadu_ps(at),far=_mm256_add_ps(_mm256_mul_ps(ex,ex),_mm256_set1_ps(ey*ey+ez*ez));_mm256_storeu_ps(at,_mm256_blendv_ps(was,_mm256_min_ps(was,far),in));}}
        for(float& v:r)v=v<1e8f?std::sqrt(v)+1e-5f:1e9f;return r;}
    static void put(const Cells& g,std::vector<float>& d,V a,V b,V c,V na,V nb,V nc,float band,const std::vector<float>& most){const V ab=b-a,ac=c-a;
        const auto lo=[&](float x,float y,float z,float o){return std::max(0,int(std::ceil((std::min({x,y,z})-band-o)/g.h)));};const auto hi=[&](float x,float y,float z,float o,int n){return std::min(n-1,int(std::floor((std::max({x,y,z})+band-o)/g.h)));};
        const int x0=lo(a.x,b.x,c.x,g.o.x),x1=hi(a.x,b.x,c.x,g.o.x,g.nx),y0=lo(a.y,b.y,c.y,g.o.y),y1=hi(a.y,b.y,c.y,g.o.y,g.ny),z0=lo(a.z,b.z,c.z,g.o.z),z1=hi(a.z,b.z,c.z,g.o.z,g.nz);
        // fast-carve: only cells that this triangle can bring nearer. Ball round the triangle, a hundredth of a millimetre too large against rounding.
        const V mid=(a+b+c)*(1.f/3);const float ball=std::max({len(a-mid),len(b-mid),len(c-mid)})+1e-5f;const __m256 step8=_mm256_setr_ps(0,1,2,3,4,5,6,7);
        for(int z=z0;z<=z1;++z)for(int y=y0;y<=y1;++y)for(int X=x0;X<=x1;X+=8){const int n8=std::min(8,x1-X+1);const float ey=g.o.y+float(y)*g.h-mid.y,ez=g.o.z+float(z)*g.h-mid.z;
          const __m256 held=_mm256_maskload_ps(&d[size_t(X+g.nx*(y+g.ny*z))],_mm256_castps_si256(_mm256_cmp_ps(step8,_mm256_set1_ps(float(n8)),_CMP_LT_OQ))),ex=_mm256_add_ps(_mm256_mul_ps(_mm256_add_ps(_mm256_set1_ps(float(X)),step8),_mm256_set1_ps(g.h)),_mm256_set1_ps(g.o.x-mid.x)),
              room=_mm256_add_ps(_mm256_min_ps(_mm256_andnot_ps(_mm256_set1_ps(-0.f),held),_mm256_loadu_ps(&most[size_t(X+g.nx*(y+g.ny*z))])),_mm256_set1_ps(ball)),away=_mm256_add_ps(_mm256_mul_ps(ex,ex),_mm256_set1_ps(ey*ey+ez*ez));
          const unsigned todo=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(away,_mm256_mul_ps(room,room),_CMP_LE_OQ)))&((1u<<n8)-1);if(!todo)continue;
          // The nearest place on the triangle for eight cells at once: the same steps in the same order and precision as for one (nothing is fused in this build), so the same numbers. Signs come later, sign().
          const auto set=[](float v){return _mm256_set1_ps(v);};const __m256 px=_mm256_add_ps(set(g.o.x),_mm256_mul_ps(_mm256_add_ps(set(float(X)),step8),set(g.h))),py=set(g.o.y+float(y)*g.h),pz=set(g.o.z+float(z)*g.h);
          __m256 fv,fw,fine_;{__m128 v4[2],w4[2],ok[2];for(int k=0;k<2;++k){
            const auto cut=[&](__m256 q){return _mm256_cvtps_pd(k?_mm256_extractf128_ps(q,1):_mm256_castps256_ps128(q));};
            const auto dt=[&](V e,V from){const auto one=[&](float c,__m256 q,float o){return _mm256_mul_pd(_mm256_set1_pd(double(c)),cut(_mm256_sub_ps(q,set(o))));};return _mm256_add_pd(_mm256_add_pd(one(e.x,px,from.x),one(e.y,py,from.y)),one(e.z,pz,from.z));};
            const auto mul=[](__m256d a,__m256d b){return _mm256_mul_pd(a,b);};const auto sub=[](__m256d a,__m256d b){return _mm256_sub_pd(a,b);};const auto add=[](__m256d a,__m256d b){return _mm256_add_pd(a,b);};const auto div=[](__m256d a,__m256d b){return _mm256_div_pd(a,b);};
            const __m256d O=_mm256_setzero_pd(),I=_mm256_set1_pd(1);const auto le=[](__m256d a,__m256d b){return _mm256_cmp_pd(a,b,_CMP_LE_OQ);};const auto both=[](__m256d a,__m256d b){return _mm256_and_pd(a,b);};const auto pick=[](__m256d m,__m256d a,__m256d b){return _mm256_blendv_pd(b,a,m);};
            const __m256d d1=dt(ab,a),d2=dt(ac,a),d3=dt(ab,b),d4=dt(ac,b),d5=dt(ab,c),d6=dt(ac,c),vc=sub(mul(d1,d4),mul(d3,d2)),vb=sub(mul(d5,d2),mul(d1,d6)),va=sub(mul(d3,d6),mul(d5,d4));
            const __m256d q=div(I,add(add(va,vb),vc));__m256d v=mul(vb,q),w=mul(vc,q);
            {const __m256d e=sub(d4,d3),f=sub(d5,d6),m=both(le(va,O),both(le(O,e),le(O,f))),t=div(e,add(e,f));w=pick(m,t,w);v=pick(m,sub(I,t),v);}
            {const __m256d m=both(le(vb,O),both(le(O,d2),le(d6,O)));v=pick(m,O,v);w=pick(m,div(d2,sub(d2,d6)),w);}
            {const __m256d m=both(le(O,d6),le(d5,d6));v=pick(m,O,v);w=pick(m,I,w);}
            {const __m256d m=both(le(vc,O),both(le(O,d1),le(d3,O)));v=pick(m,div(d1,sub(d1,d3)),v);w=pick(m,O,w);}
            {const __m256d m=both(le(O,d3),le(d4,d3));v=pick(m,I,v);w=pick(m,O,w);}
            {const __m256d m=both(le(d1,O),le(d2,O));v=pick(m,O,v);w=pick(m,O,w);}
            const __m256d good=both(both(le(O,v),le(O,w)),le(add(v,w),_mm256_set1_pd(1.000001)));v4[k]=_mm256_cvtpd_ps(v);w4[k]=_mm256_cvtpd_ps(w);ok[k]=_mm_castsi128_ps(_mm256_castsi256_si128(_mm256_permutevar8x32_epi32(_mm256_castpd_si256(good),_mm256_setr_epi32(0,2,4,6,0,2,4,6))));}
            fv=_mm256_set_m128(v4[1],v4[0]);fw=_mm256_set_m128(w4[1],w4[0]);fine_=_mm256_set_m128(ok[1],ok[0]);}
          const auto off=[&](__m256 q,float A,float B,float C){return _mm256_sub_ps(q,_mm256_add_ps(_mm256_add_ps(set(A),_mm256_mul_ps(set(B),fv)),_mm256_mul_ps(set(C),fw)));};const __m256 rx=off(px,a.x,ab.x,ac.x),ry=off(py,a.y,ab.y,ac.y),rz=off(pz,a.z,ab.z,ac.z);
          const __m256 l=_mm256_sqrt_ps(_mm256_add_ps(_mm256_add_ps(_mm256_mul_ps(rx,rx),_mm256_mul_ps(ry,ry)),_mm256_mul_ps(rz,rz))),less=_mm256_and_ps(fine_,_mm256_cmp_ps(l,_mm256_andnot_ps(set(-0.f),held),_CMP_LT_OQ));
          const unsigned take=unsigned(_mm256_movemask_ps(less))&todo;if(!take)continue;alignas(32) float L8[8];_mm256_store_ps(L8,l);for(unsigned t=take;t;t&=t-1){const int k=__builtin_ctz(t);d[size_t(X+k+g.nx*(y+g.ny*z))]=L8[k];}}}
    // Away from the surface: steps through the cells, a little short, so that a ray never jumps through.
    static void spread(const Cells& g,std::vector<float>& d){      // fast-carve
        const int nx=g.nx,ny=g.ny,nz=g.nz,wide=nx+16;const size_t row=size_t(wide),plane=row*size_t(ny+2);std::vector<float> near_(plane*size_t(nz+2),1e9f);std::vector<char> exact(d.size());std::vector<float> best(row);
        const auto at=[&](int y,int z){return near_.data()+plane*size_t(z+1)+row*size_t(y+1)+8;};for(int z=0;z<nz;++z)for(int y=0;y<ny;++y){float* q=at(y,z);for(int x=0;x<nx;++x){const size_t i=size_t(x+nx*(y+ny*z));q[x]=std::abs(d[i]);exact[i]=q[x]<1e8f;}}
        const float one=.92f*g.h*std::sqrt(1.f),two=.92f*g.h*std::sqrt(2.f),three=.92f*g.h*std::sqrt(3.f);const __m256 L1=_mm256_set1_ps(one),L2=_mm256_set1_ps(two),L3=_mm256_set1_ps(three);
        for(int pass=0;pass<4;++pass){bool moved=false;for(int way=0;way<2;++way){const int s=way?-1:1;for(int k=0;k<nz;++k)for(int j=0;j<ny;++j){const int y=way?ny-1-j:j,z=way?nz-1-k:k;float* me=at(y,z);const char* e=&exact[size_t(nx*(y+ny*z))];
            const float *A=at(y-s,z),*B=at(y-s,z-s),*C=at(y,z-s),*D=at(y+s,z-s);
            for(int x=0;x<nx;x+=8){const auto get=[&](const float* q,int o,__m256 l){return _mm256_add_ps(_mm256_loadu_ps(q+x+o),l);};const auto low=[](__m256 a,__m256 b){return _mm256_min_ps(a,b);};
                const __m256 a=low(low(get(A,-1,L2),get(A,1,L2)),get(A,0,L1)),b=low(low(get(B,-1,L3),get(B,1,L3)),get(B,0,L2)),c=low(low(get(C,-1,L2),get(C,1,L2)),get(C,0,L1)),f=low(low(get(D,-1,L3),get(D,1,L3)),get(D,0,L2));_mm256_storeu_ps(&best[size_t(x)],low(low(a,b),low(c,f)));}
            for(int i=0;i<nx;++i){const int x=way?nx-1-i:i;if(e[x])continue;const float l=std::min(best[size_t(x)],me[x-s]+one);if(l<me[x]){me[x]=l;moved=true;}}}}
            if(!moved)break;}
        for(int z=0;z<nz;++z)for(int y=0;y<ny;++y){const float* q=at(y,z);for(int x=0;x<nx;++x)d[size_t(x+nx*(y+ny*z))]=q[x];}}
    F8 at(W q)const{need();const W a=W(all.o)+W(F8(.0005f),F8(.0005f),F8(.0005f)),b=W(all.o)+W(F8((all.nx-1)*all.h-.0005f),F8((all.ny-1)*all.h-.0005f),F8((all.nz-1)*all.h-.0005f)),c{min_(max_(q.x,a.x),b.x),min_(max_(q.y,a.y),b.y),min_(max_(q.z,a.z),b.z)};const F8 off=len(q-c);const auto out=off>F8(1e-5f);
        F8 d=all.at(c);d=sel(out,sqrt_(off*off+d*d),d);      // the surface lies inside the box, a convex body: it is at least this far. (Before: off + 6 mm, which the beard took for the skin and hung in the air.)
        const W lo(fine.o),hi=lo+W(F8((fine.nx-1)*fine.h),F8((fine.ny-1)*fine.h),F8((fine.nz-1)*fine.h));const F8 in=min_(min_(min_(q.x-lo.x,hi.x-q.x),min_(q.y-lo.y,hi.y-q.y)),min_(q.z-lo.z,hi.z-q.z)),k=sat(in*F8(1/.004f));if(any(k>F8(0.f)))d=mix(d,fine.at(q),k);return d;}
    float at(V q)const{return at(W(q)).at(0);}
    size_t bytes()const{return (all.d.size()+fine.d.size())*2;}
};
}
