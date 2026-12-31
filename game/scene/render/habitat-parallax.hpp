#pragma once
#include "parts.hpp"
#include "habitat-craft.hpp"
#include <cstdint>
#include <cstdlib>
#include <memory>
namespace peri::yard {
// Orthographic projection is used only to accelerate directed queries.
// An actual blocker is still the analytic pressure hull, curved vessel,
// suit or beam. The active stellar aperture is shared with irradiance.hpp.
namespace umbra {
inline bool active(){
    static const bool result=[](){
        const auto* s="1";
        return !s||(s[0]=='1'&&!s[1]);
    }();
    return result;
}
struct Plane {
    float x,y,d;
    F eval(F u,F v)const{return u*x+v*y+d;}
};
struct Screen {
    double x,y;
    Screen operator-(Screen v)const{return {x-v.x,y-v.y};}
    Screen operator+(Screen v)const{return {x+v.x,y+v.y};}
    Screen operator*(double k)const{return {x*k,y*k};}
    double dp(Screen v)const{return x*v.x+y*v.y;}
    double cp(Screen v)const{return x*v.y-y*v.x;}
    double len()const{return std::sqrt(dp(*this));}
};
struct Frame {
    Pt a,b,l,origin;
    Screen xy(Pt p)const{return {a.dp(p),b.dp(p)};}
};
struct Lens {
    float ox,oy,z,ex,ey,ez,maxBlur,halfWidth;
    unsigned offset;
    int type;
    std::uint16_t edges,tops;
    float cover=1;
};
struct Lathe {
    // Radial coordinates after normalizing the solid, together with the
    // clipped cap and depth coordinate. All polynomials are in metres.
    float ax,ay,bx,by,hx,hy,cx,cy,radius,half,reach,cap,slope;
};
struct Table {
    using U=uint32_t;
    Frame frame;
    std::vector<Lens> lens;
    struct Outline {
        colonies::Cambium field;
        Vec u,v,d;
        float cap;
        Outline(const Frame& f,const Form& s):field(s.section){
            auto project=[&](Pt r){
                return Vec{float(r.dp(s.u)/s.half.x),float(r.dp(s.v)/s.half.y),float(r.dp(s.w)/s.half.z)};
            };
            u=project(f.a);v=project(f.b);d=project(f.l);
            cap=1.f/std::max(1.e-20f,std::abs(d.y));
        }
        inline void hit(F x,F y,F& top,F& edge,F& nx,F& ny,F& tangentDepth)const{
            V a(u),b(v),p=field.local(a*x+b*y),beam=field.local(V(d));
            F inv=field.reciprocal(beam),mid=field.project(p,beam,inv);
            F base=-p.y*std::copysign(cap,d.y);
            const bool tangent=std::abs(d.y)<=1.e-12f;
            F cut=tangent?mid:hi(base-cap,lo(mid,base+cap));
            tangentDepth=cut;
            V q=p+beam*cut;
            F support=field.inside(q);
            V g=field.gradient(q);
            // At either clipped latitude, differentiate along the end
            // cap itself so the penumbra follows the exact oval perimeter.
            if(!tangent)g.y=sel(absF(mid-base)>cap,g.y-dot(g,V(d))*(1.f/d.y),g.y);
            nx=dot(g,a);ny=dot(g,b);
            F magnitude=sqrtF(hi(1.e-17f,sq(nx)+sq(ny)));
            edge=support*(.5f/magnitude);
            top=mid+sqrtF(sq(mid-cut)+inv*hi(0.f,support));
            if(tangent){
                F margin=(1.f-absF(p.y))/hi(.0000001f,sqrtF(sq(a.y)+sq(b.y)));
                auto clipped=margin<edge;
                nx=sel(clipped,a.y*signCopy(1.f,p.y),nx);
                ny=sel(clipped,b.y*signCopy(1.f,p.y),ny);
                edge=lo(edge,margin);
            }else top=lo(base+cap,top);
        }
    };
    struct Frond {
        Vec a,b,d,scale;
        float tag;
        Frond(const Frame& f,const Form& s):scale(s.half.f()),tag(s.origin){
            auto project=[&](Pt r){
                return Vec{float(r.dp(s.u)/s.half.x),float(r.dp(s.v)/s.half.y),float(r.dp(s.w)/s.half.z)};
            };
            a=project(f.a);b=project(f.b);d=project(f.l);
        }
    };
    std::vector<Frond> sprays;
    std::vector<Outline> quadrics;
    std::vector<Lathe> curves;
    std::vector<Plane> planes;
    std::vector<U> spans,items;
    // Store four conservative bounds per reference in dense cells. Two
    // fit one word of the existing support buffer. Saturating byte
    // subtraction tests 8 (AVX2) or 16 (AVX-512) casters at once.
    // The result is a candidate list. No illumination is quantized.
    std::vector<uint64_t> support;
    static unsigned maskPolicy(){
        static const unsigned mode=[]{
            const char* p=std::getenv("PERI_CAST_MASK");
            return p?unsigned(std::atoi(p)&7):3u;
        }();
        return mode;
    }
    static constexpr unsigned dense=32;
    static inline unsigned clip(float a){
        return unsigned(std::clamp(a,0.f,255.f));
    }
    static inline unsigned bounds(float x0,float x1,float y0,float y1){
        return clip(x0)|(clip(x1)<<8)|(clip(y0)<<16)|(clip(y1)<<24);
    }
    static float depth(const Lens& k){return k.z+k.ez;}
    void partition(){
        if(!graduated||!ordered||!(maskPolicy()&1)||!(blockers()&2))return;
        const bool silhouettes=maskPolicy()&2;
        const float scale=256.f*density;
        const float guard=.005f+1.19e-7f*side*gap;
        for(U j=0;j+1<spans.size();j++){
            U firstHit=spans[j],end=spans[j+1];
            if(end-firstHit<dense)continue;
            // The final unaligned vector may read up to 15 unused words.
            if(support.empty())support.resize((items.size()+17)/2);
            const float left=(float(firstColumn+j%columns)-.5f*side)*gap;
            const float top=(float(first+j/columns)-.5f*side)*gap;
            // Split angle*(caster-receiver) at the median depth. Each
            // receiver adds the remaining cone width and its own pixel
            // footprint. The two sides can have either sign.
            const float base=depth(lens[items[firstHit+(end-firstHit)/2]]);
            for(U k=firstHit;k<end;k++){
                const auto& o=lens[items[k]];
                float x=o.ox-left,y=o.oy-top;
                const float projected=float(sunAngle)*(depth(o)-base)+guard;
                float x0=x-o.ex-projected,x1=x+o.ex+projected;
                float y0=y-o.ey-projected,y1=y+o.ey+projected;
                // Long, rotated roof outlines can cross a cell with only
                // a corner. Bound each plane over the opposite axis,
                // retaining all points within the full allowed penumbra.
                if(silhouettes&&(o.type==0||o.type==3)&&(o.ex+o.ey)>.64f*gap){
                    const float h=.501f*gap;
                    const float u=.5f*gap-x,v=.5f*gap-y;
                    const auto* p=planes.data()+o.offset;
                    for(unsigned e=0;e<o.edges;e++){
                        auto a=p[e];
                        float toward=u*a.x+v*a.y;
                        if(!o.type&&toward>0){toward=-toward;a.x=-a.x;a.y=-a.y;}
                        float high=toward+a.d+guard+o.maxBlur;
                        float dx=h*std::abs(a.x),dy=h*std::abs(a.y);
                        if(high< -dx-dy){x0=y0=gap;x1=y1=0.f;break;}
                        if(high<dx-dy){
                            float t=.5f*gap-(high+dy)/a.x;
                            if(a.x>0)x0=std::max(x0,t);else x1=std::min(x1,t);
                        }else if(high<dy-dx){
                            float t=.5f*gap-(high+dx)/a.y;
                            if(a.y>0)y0=std::max(y0,t);else y1=std::min(y1,t);
                        }
                    }
                }
                auto dest=reinterpret_cast<unsigned char*>(support.data())+4*k;
                unsigned packed=bounds(x0*scale,256.f-x1*scale,y0*scale,256.f-y1*scale);
                __builtin_memcpy(dest,&packed,sizeof(packed));
            }
        }
    }
    using Test=decltype(F(0)<F(1));
    struct Envelope{
        float low,high;
        static inline Envelope range(Test live,F p){
#ifdef __AVX512F__
            return {_mm512_mask_reduce_min_ps(live,p.v),_mm512_mask_reduce_max_ps(live,p.v)};
#else
            F a=sel(live,p,1.e30f),b=sel(live,p,-1.e30f);
            __m128 lower=_mm_min_ps(_mm512_castps256_ps128(a.v),_mm512_extractf128_ps(a.v,1));
            __m128 upper=_mm_max_ps(_mm512_castps256_ps128(b.v),_mm512_extractf128_ps(b.v,1));
            lower=_mm_min_ps(lower,_mm_movehl_ps(lower,lower));upper=_mm_max_ps(upper,_mm_movehl_ps(upper,upper));
            lower=_mm_min_ss(lower,_mm_shuffle_ps(lower,lower,85));upper=_mm_max_ss(upper,_mm_shuffle_ps(upper,upper,85));
            return {_mm_cvtss_f32(lower),_mm_cvtss_f32(upper)};
#endif
        }
    };
    static inline unsigned select(const uint64_t* src,unsigned start,unsigned bounds){
        auto p=reinterpret_cast<const unsigned char*>(src)+4*start;
#ifdef __AVX512F__
        auto limits=_mm512_loadu_si512(p);
        auto miss=_mm512_subs_epu8(limits,_mm512_set1_epi32(bounds));
        return _mm512_cmpeq_epi32_mask(miss,_mm512_setzero_si512());
#else
        auto limits=_mm512_loadu_si512(reinterpret_cast<const __m512i*>(p));
        auto miss=_mm512_subs_epu8(limits,_mm512_set1_epi32(bounds));
        return unsigned(_mm512_movemask_ps(_mm512_castsi256_ps(_mm512_cmpeq_epi32(miss,_mm512_setzero_si512()))));
#endif
    }
    unsigned side=0;
    float density=0,gap=0,margin=0;
    bool ordered=false,graduated=false;
    static unsigned blockers(){
        static const unsigned mode=[]{
            const char* p=std::getenv("PERI_FABRIC_BLOCKERS");
            return p?unsigned(std::atoi(p)&3):3u;
        }();
        return mode;
    }
    // A shadow test in a camera-relative hull frame accumulates precision
    // loss both on the incoming ray and in the projection onto the station.
    // City charts have fixed site coordinates, with their original floor.
    float extent=1.f,clearanceFloor=.00072f;
    bool profiles=false;
    static bool trim(){
        static const bool result=[](){
            const char* p="1";
            return !p||(p[0]=='1'&&!p[1]);
        }();
        return result;
    }
    // The true angular radius enters both the conservative projection
    // and the physical penumbra of each individual occluding surface.
    double sunAngle=.0055;
    // The projected shadows are independent by receiver row, including
    // curved silhouettes and blockers that straddle a partition. Keep a
    // single ordering inside each row to give the serial result exactly.
    static constexpr unsigned sectors=3;
    std::unique_ptr<Table[]> pieces;
    double stepMetres=0;
    unsigned first=0,last=0,firstColumn=0,columns=0;
    const void* provider=nullptr;
    const void* survey=nullptr;
        Test (*sunlit)(const void*,V)=nullptr;
        F (*remote)(const void*,V,V,F,F)=nullptr;
    // The projected shapes stay alive for exactly one cell lookup,
    // even if another worker immediately evicts the resident entry.
    using Lease=std::shared_ptr<const void>;
    const Table& (*fetch)(const void*,unsigned,unsigned)=nullptr;
    bool (*probe)(const void*,unsigned,unsigned,V,F,F,Test)=nullptr;
    const Table& (*slabs)(const void*,unsigned,unsigned,float,Lease&)=nullptr;
    float chartFade=0.f;
    float minimum=-1.e28f;
    std::vector<uint8_t> region;
    void divide(const std::vector<Form>& scene,Frame view,unsigned n,double step){
        frame=view;side=n;density=1./step;gap=step;stepMetres=step;
        std::vector<unsigned> cost(n);
        unsigned total=0;
        // A sparse sample of the actual geometry locates the heavier
        // strips as the pilot approaches either the convoy or the wheel.
        for(size_t j=0;j<scene.size();j+=3){
            unsigned y=slot(view.b.dp(scene[j].mid-view.origin));
            ++cost[y];++total;
        }
        pieces=std::make_unique<Table[]>(sectors);
        region.resize(n);
        unsigned y=0,sum=0;
        for(unsigned j=0;j<sectors;++j){
            auto& part=pieces[j];
            part.first=y;part.sunAngle=sunAngle;
            unsigned stop=n-(sectors-j-1);
            do{
                sum+=cost[y];region[y++]=uint8_t(j);
            }while(y<stop&&(j==sectors-1||sum*sectors<total*(j+1)));
            part.last=y;
        }
    }
    void construct(unsigned part,const std::vector<Form>& scene){
        pieces[part].build(scene,frame,side,stepMetres,-1.62);
    }

    bool relative=false;
    U slot(float x)const{return U(std::clamp(x*density+.5f*side,0.f,float(side-1)));}
    // The three dual box directions share the same light. Evaluate
    // them as fixed columns independent of the ray packet width. Keep
    // the scalar path's normalization, dot order and axial fallback.
    void rectangle(Lens& k,const Form& s){
        using Column=double __attribute__((vector_size(32)));
        using Value=float __attribute__((vector_size(16)));
        const Column sx{s.u.x,s.v.x,s.w.x,0.}, sy{s.u.y,s.v.y,s.w.y,0.}, sz{s.u.z,s.v.z,s.w.z,0.};
        const Column zero{},one{1.,1.,1.,1.};
        auto narrow=[](Column x){return __builtin_convertvector(x,Value);};
        auto abs4=[](Column x){return x<0.?-x:x;};
        const auto l=frame.l;
        auto x=sz*l.y-sy*l.z;
        auto y=sx*l.z-sz*l.x;
        auto z=sy*l.x-sx*l.y;
        auto norm=x*x+y*y+z*z;
        auto polar=norm<1.e-20;
        auto g=polar?one:norm;
        auto inv=1./Column{std::sqrt(g[0]),std::sqrt(g[1]),std::sqrt(g[2]),1.};
        x*=inv;y*=inv;z*=inv;
        auto dot=[&](Pt q){return x*q.x+y*q.y+z*q.z;};
        auto h=abs4(dot(s.u))*s.half.x+abs4(dot(s.v))*s.half.y+abs4(dot(s.w))*s.half.z;
        auto a=narrow(polar?zero:dot(frame.a));
        auto b=narrow(polar?zero:dot(frame.b));
        auto d=narrow(polar?one*1.e15:h);
        auto width=narrow(polar?one*double(k.halfWidth):h);
        // Orient the axis before each dot, as in the scalar plane.
        // Reversing after cancellation would change signed zero.
        auto light=sx*l.x+sy*l.y+sz*l.z;
        auto sign=light<0.?-one:one;
        auto fit=light*sign>1.e-10;
        auto div=fit?light*sign:one;
        auto X=sx*sign,Y=sy*sign,Z=sz*sign;
        auto upper=[&](Pt q){return narrow(-(X*q.x+Y*q.y+Z*q.z)/div);};
        auto u=upper(frame.a),v=upper(frame.b);
        auto top=narrow(Column{s.half.x,s.half.y,s.half.z,0.}/div);
        for(unsigned j=0;j<3;j++){
            planes.push_back({a[j],b[j],d[j]});
            k.halfWidth=std::min(k.halfWidth,width[j]);
        }
        k.edges=3;
        for(unsigned j=0;j<3;j++)if(fit[j])planes.push_back({u[j],v[j],top[j]});
        while(planes.size()<k.offset+6)planes.push_back({0,0,1e15f});
    }
    // Each of the eight side panels has one silhouette edge on
    // either the upper or lower ring. Crossing from one ring to
    // another adds their common longitudinal edge. Use that cyclic
    // walk only on regular projections. The ordinary convex hull
    // resolves on-axis, tangent and submillimetre clipped corners.
    static int perimeter(const Frame& frame,const Form& s,Screen* v,Screen* p){
        auto& f=s.section;
        const auto light=frame.a.cp(frame.b);
        const double y=light.dp(s.w.cp(s.u))/s.half.y;
        const double x=light.dp(s.v.cp(s.w))/s.half.x-y*f.ox;
        const double z=light.dp(s.u.cp(s.v))/s.half.z-y*f.oz;
        const double l=-x-y*f.dx,r=x-y*f.dx,b=-z-y*f.dz,t=z-y*f.dz,e=f.dc*y;
        double scale=1.+std::abs(x)+std::abs(y)+std::abs(z);
        double threshold=1.e-10*scale;
        if(std::abs(y)<threshold)return 0;
        const double face[]{l+b+e,l,l+t+e,t,r+t+e,r,r+b+e,b};
        unsigned mask=0;
        double least=std::abs(face[0]);
        for(unsigned j=0;j<8;++j){
            mask|=unsigned(face[j]>0.)<<j;
            least=std::min(least,std::abs(face[j]));
        }
        // Twice the area of a projected cap or tapered wall triangle
        // is the edge width times the projected length of the other
        // side in that face. Keep the original sweep near its turn
        // tolerance, including nearly collinear hidden-ring vertices.
        const double trim=double(f.cut)-std::abs(double(f.dc));
        const double width=std::min(double(f.x)-f.cut-std::abs(double(f.dx)-f.dc),
                                    double(f.z)-f.cut-std::abs(double(f.dz)-f.dc));
        const auto h=s.half;
        const double corner=2.*h.x*h.y*h.z*std::min(trim,width);
        const double area=corner*std::min(least,std::abs(y)*width);
        if(least<threshold||trim<=0.||width<=0.||
           area<=1.e-10+4.e-14*h.dp(h))return 0;
        if(y>0)mask^=255u;
        struct Route {unsigned char n,at[16];};
        static constexpr auto route=[](){
            std::array<Route,256> path{};
            constexpr unsigned id[8]={0,1,3,2,6,7,5,4};
            for(unsigned k=0;k<256;k++){
                auto& q=path[k];
                unsigned last=k>>7;
                for(unsigned j=0;j<8;j++){
                    unsigned side=(k>>j)&1;
                    if(side!=last)q.at[q.n++]=id[j]+8*last;
                    q.at[q.n++]=id[j]+8*side;
                    last=side;
                }
            }
            return path;
        }();
        const auto& q=route[mask];
        unsigned n=q.n,first=0;
        Screen initial=v[q.at[0]],prev=v[q.at[n-1]],next=v[q.at[n-2]];
        double lo=1.e30,hi=-1.e30;
        for(unsigned j=0;j<n;++j){
            auto a=v[q.at[j]];
            double bend=(prev-next).cp(a-prev);
            lo=std::min(lo,bend);hi=std::max(hi,bend);
            if(a.x<initial.x||(a.x==initial.x&&a.y<initial.y)){initial=a;first=j;}
            next=prev;prev=a;
        }
        if(lo>1.e-9){
            for(unsigned j=0;j<n;j++){
                p[j]=v[q.at[first]];
                if(++first==n)first=0;
            }
        }else if(hi< -1.e-9){
            for(unsigned j=0;j<n;j++){
                p[j]=v[q.at[first]];
                if(!first)first=n;
                --first;
            }
        }else return 0;
        p[n]=p[0];return n+1;
    }
    void addEdges(Lens& k,const Form& s){
        auto plane=[&](Pt normal,double h){
            double dot=frame.l.dp(normal);
            if(dot<=1.e-10)return;
            planes.push_back({float(-frame.a.dp(normal)/dot),float(-frame.b.dp(normal)/dot),float(h/dot)});
        };
        auto& f=s.section;
        if(!s.type){
            rectangle(k,s);
        }else{
            // The projected silhouette is the convex hull of sixteen
            // corners. Trace the boundary before the first sample.
            Screen v[16],p[33];
            int i=0;
            for(double d:{-1.,1.}){
                const auto centre=s.v*(s.half.y*d)+s.u*(f.ox*s.half.x*d)+s.w*(f.oz*s.half.z*d);
                for(double u:{-1.,1.})for(double w:{-1.,1.}){
                    const auto X=s.u*(u*s.half.x),Z=s.w*(w*s.half.z);
                    auto a=centre+X*(f.x+d*f.dx)+Z*(f.z+d*f.dz);
                    v[i++]=frame.xy(a-X*(f.cut+f.dc*d));
                    v[i++]=frame.xy(a-Z*(f.cut+f.dc*d));
                }
            }
            int r=perimeter(frame,s,v,p);
            if(!r){
                std::sort(v,v+16,[](Screen a,Screen b){return a.x==b.x?a.y<b.y:a.x<b.x;});
                r=0;
                auto append=[&](int limit,Screen q){
                    while(r>limit&&(p[r-1]-p[r-2]).cp(q-p[r-2])<=1.e-11)r--;
                    p[r++]=q;
                };
                for(int j=0;j<16;++j)append(1,v[j]);
                int half=r;
                for(int j=14;j>=0;--j)append(half,v[j]);
            }
            for(int j=0;j+1<r;j++){
                Screen e=p[j+1]-p[j];double mag=e.len();
                if(mag<1.e-9)continue;
                Screen n{-e.y/mag,e.x/mag};
                planes.push_back({float(n.x),float(n.y),float(-n.dp(p[j]))});
            }
            k.edges=int(planes.size()-k.offset);
            Pt U=s.u*(1./s.half.x),V=s.v*(1./s.half.y),W=s.w*(1./s.half.z);
            plane(V,1.);plane(V*(-1.),1.);
            for(double x:{-1.,1.}){
                plane(U*x-V*(f.dx+f.ox*x),f.x);
                plane(W*x-V*(f.dz+f.oz*x),f.z);
                for(double z:{-1.,1.})plane(U*x+W*z-V*(f.dx+f.dz-f.dc+f.ox*x+f.oz*z),f.x+f.z-f.cut);
            }
        }
        k.tops=int(planes.size()-k.offset-k.edges);
    }
    void addLathe(Lens& k,const Form& s){
        k.offset=U(curves.size());
        const auto U=s.u*(1./s.half.x),V=s.v*(1./s.half.y),W=s.w*(1./s.half.z);
        const Pt d{frame.l.dp(U),frame.l.dp(V),frame.l.dp(W)};
        Pt a,b,h,c{0,0,0};
        double height=0,reach=0,cap=1.e20;
        if(s.type==2){
            const auto v=d.unit();
            auto x=v.cp(std::abs(v.y)<.8?alongY:alongX).unit(),y=v.cp(x);
            auto world=[&](Pt e){return U*e.x+V*e.y+W*e.z;};
            reach=1./d.size();
            a=world(x);b=world(y);
            h=world(v)*(-reach);
        }else{
            // In the unit cylinder, project a circle and sweep the cap
            // along the projected axis. Clamp only the swept coordinate.
            const double len=std::hypot(d.x,d.z);
            if(len<1.e-9){
                a=U;b=W;h=c=Pt{0,0,0};reach=0;
                cap=1/std::abs(d.y);
            }else{
                reach=1./len;
                a=(U*d.z-W*d.x)*reach;
                h=(U*d.x+W*d.z)*(-reach*reach);
                double y=std::copysign(std::max(std::abs(d.y),1.e-8*len),d.y);
                cap=1./std::abs(y);
                height=len*cap;
                c=V*(-1./y);
                b=(V+h*d.y)*height;
            }
        }
        k.halfWidth=std::min(k.halfWidth,float(1./a.size()));
        curves.push_back({
            float(frame.a.dp(a)),float(frame.b.dp(a)),
            float(frame.a.dp(b)),float(frame.b.dp(b)),
            float(frame.a.dp(h)),float(frame.b.dp(h)),
            float(frame.a.dp(c)),float(frame.b.dp(c)),
            float(1./a.size()),float(height),float(reach),float(cap),float(1./std::max(1.e-12,std::hypot(frame.a.dp(b),frame.b.dp(b))))
        });
    }
    template<class Scene=std::vector<Form>,bool preserveStrip=false>
    void build(const Scene& scene,Frame view,unsigned n,double step,double pad,float border=0,
               const std::vector<unsigned>* allowed=nullptr,const Table* strip=nullptr){
        frame=view;side=n;density=1./step;gap=step;margin=border;
        profiles=pad<0&&n<=1024&&trim();
        ordered=n>=1800;
        if(!last)last=n;
        if(!columns)columns=n;
        // A tile cut from a moving chart must clip in the very same
        // coordinates as the untiled strip. Keep the offset of its first
        // cell until writing the final local address.
        const unsigned rowZero=preserveStrip?strip->first:first;
        const unsigned colZero=preserveStrip?0u:firstColumn;
        const unsigned base=(first-rowZero)*columns+firstColumn-colZero;
        spans.resize(size_t(columns)*(last-first)+1,0);
        unsigned count=allowed?unsigned(allowed->size()):unsigned(scene.size());
        size_t capacity=allowed||last-first==n?count:count/2;
        if constexpr(!std::is_same_v<Scene,std::vector<Form>>)capacity=count;
        lens.reserve(capacity);planes.reserve(capacity*4);curves.reserve(capacity/3);
        struct Bounds{
            U l,r,t,b;
            float offset=0,slope=0,half=0;
            inline bool clip(unsigned row,unsigned& left,unsigned& right)const{
                left=l;right=r;
                if(half>0){
                    float x=offset+slope*row;
                    int a=int(x-half),b=int(x+half);
                    if(a>int(r)||b<int(l))return false;
                    left=std::max(int(l),a);right=std::min(int(r),b);
                }
                return true;
            }
        };
        std::vector<Bounds> indices;indices.reserve(capacity);
        for(unsigned local=0;local<count;++local){
            const auto& s=scene[allowed?(*allowed)[local]:local];
            // Transparent conservatory panes pass the sun. The roof,
            // pressure ribs and all cultivated crowns remain blockers.
            if(!s.type&&colonies::pressurePane(s.origin))continue;
            Pt rel=s.mid-frame.origin;
            const Screen o=frame.xy(rel);
            const auto extent=[&](Pt n){
                return std::abs(n.dp(s.u))*s.half.x+std::abs(n.dp(s.v))*s.half.y+std::abs(n.dp(s.w))*s.half.z;
            };
            const double ez=extent(frame.l);
            if(graduated&&float(frame.l.dp(rel))+float(ez)+.002f<minimum)continue;
            const double ex=extent(frame.a),ey=extent(frame.b);
            const double blur=pad<0?-pad:std::min(pad,.47+sunAngle*std::max(0.,s.mid.y+extent(alongY))/std::max(.10,std::abs(frame.l.y)));
            const double w=ex+blur,h=ey+blur;
            if(std::abs(o.x)>w+.5*n*step||std::abs(o.y)>h+.5*n*step)continue;
            U rowStart=std::max(slot(o.y-h),first),rowEnd=std::min(slot(o.y+h),last-1);
            U begin=std::max(slot(o.x-w),firstColumn),end=std::min(slot(o.x+w),firstColumn+columns-1);
            if(rowStart>rowEnd||begin>end)continue;
            Lens k{float(o.x),float(o.y),float(frame.l.dp(rel)),float(ex),float(ey),float(ez),float(blur),float(std::min(ex,ey)),U(planes.size()),s.type,0,0};
            if(s.type>1&&colonies::nursery::leaves(s.origin)){
                k.type=5;k.offset=U(sprays.size());
                if(s.origin<0)k.cover=1.f+s.section.dx;
                sprays.emplace_back(frame,s);
            }else if(s.type==4){
                k.offset=U(quadrics.size());
                quadrics.emplace_back(frame,s);
            }else if(s.type==1||s.type==2)addLathe(k,s);
            else addEdges(k,s);
            if(graduated&&s.origin<0&&s.origin>=-1)k.cover=1.f+s.origin;
            lens.push_back(k);
            U left=begin-colZero,right=end-colZero,top=rowStart-rowZero,bottom=rowEnd-rowZero;
            Bounds limits{left,right,top,bottom};
            // Orthographic passages for long trusses and pipes can
            // span many empty cells. Keep the primary blocker equations
            // and trim only outside a constraining support plane with
            // its complete maximum penumbra, plus round-off guard.
            U width=right-left,height=bottom-top;
            if constexpr(preserveStrip){
                width=slot(o.x+w)-slot(o.x-w);
                height=std::min(slot(o.y+h),strip->last-1)-std::max(slot(o.y-h),strip->first);
            }
            if(profiles&&width&&height){
                auto narrow=[&](float a,float b,float radius){
                    if(std::abs(a)*128.f<=std::abs(b))return;
                    double slope=-double(b)/a;
                    double half=(double(radius)+k.maxBlur+.01)*density/std::abs(a)+.5*std::abs(slope);
                    if(!(half<(width+1.)*.61))return;
                    double mx=k.ox*density+.5*side-colZero;
                    double my=k.oy*density+.5*side-rowZero;
                    limits.offset=float(mx+slope*(.5-my));
                    limits.slope=float(slope);limits.half=float(half+.037);
                };
                if(k.type==1){
                    const auto& c=curves[k.offset];
                    narrow(c.ax*c.radius,c.ay*c.radius,c.radius);
                }else if(!k.type){
                    int j=s.half.y>s.half.x?(s.half.y>s.half.z?1:2):(s.half.x>s.half.z?0:2);
                    const auto& c=planes[k.offset+j];
                    narrow(c.x,c.y,c.d);
                }
            }
            indices.push_back(limits);
            for(U j=top;j<=bottom;j++){
                unsigned l,r;
                if(limits.clip(j,l,r))for(U i=l;i<=r;i++)spans[j*columns+i-base]++;
            }
        }
        // A single table first holds cumulative ends, then final starts.
        // Walk references backwards into their reserved ranges to keep
        // overlap order exactly identical with no second n*n index.
        U sum=0;
        for(auto& c:spans){sum+=c;c=sum;}
        items.resize(sum);
        auto insert=[&](unsigned j){
            const auto& b=indices[j];
            for(U t=b.t;t<=b.b;t++){
                unsigned l,r;
                if(b.clip(t,l,r))for(U s=l;s<=r;s++){
                    auto& end=spans[t*columns+s-base];
                    items[--end]=j;
                }
            }
        };
        if(!ordered){
            for(size_t j=indices.size();j;j--)insert(unsigned(j-1));
        }else if(graduated&&minimum>-1.e27f){
            // Preserve source order for coplanar faces. A receiver can
            // share a table built with a lower cutoff without shifting
            // any pair of casters ahead of that depth.
            static thread_local std::vector<uint64_t> permutation;
            permutation.resize(lens.size());
            for(unsigned k=0;k<permutation.size();k++){
                float d=depth(lens[k])+0.f;
                uint32_t bits;std::memcpy(&bits,&d,4);
                bits^=(0u-(bits>>31))|0x80000000u;
                permutation[k]=(uint64_t(~bits)<<32)|k;
            }
            std::sort(permutation.begin(),permutation.end());
            for(size_t j=permutation.size();j;j--)insert(unsigned(permutation[j-1]));
            if(permutation.capacity()>200000)std::vector<uint64_t>().swap(permutation);
            partition();
        }else{
            std::vector<unsigned> order(lens.size());
            for(unsigned k=0;k<order.size();k++)order[k]=k;
            std::sort(order.begin(),order.end(),[&](unsigned i,unsigned j){
                return lens[i].z+lens[i].ez>lens[j].z+lens[j].ez;
            });
            for(size_t j=order.size();j;j--)insert(order[j-1]);
            partition();
        }
    }
    static inline unsigned bits(decltype(F(0)<F(1)) test){
#ifdef __AVX512F__
        return test;
#else
        return _mm512_movemask_ps(test.v);
#endif
    }
    static inline F coverage(F edge,F radius){
        // For x in [0,1] the smaller segment is
        // (acos(x)-x*sqrt(1-x*x))/pi. Factor its (1-x)^(3/2) endpoint
        // before fitting the residual on 10,001 uniformly spaced offsets.
        // Maximum error below 0.000030 with zero value and slope at the rim.
        F x=lo(1.f,absF(edge/radius)),z=1.f-x;
        F cap=(z*sqrtF(z))*(.5f+x*(.11268937f-.01334685f*x));
        return sel(edge<0,cap,1.f-cap);
    }
    // The solar disc cut by a single broad silhouette is a circular
    // segment. Taking the maximum over such segments leaks a bright seam
    // wherever two solids hide opposite parts of the source. Keep a
    // signed chord per receiver, then integrate crossing chords in closed
    // form. If t is their relative angle, d and e their signed offsets,
    // the rate of change of the union area is (1-|intersection|^2)/2.
    struct Aperture {
        F throughput=1;
        bool started=false;
        F x,y,d,area,loss,fade;
        static inline F join(F a,F b,F A,F B,F cosine){
            F c=lo(1.f,hi(-1.f,cosine)),s2=hi(0.f,1.f-sq(c));
            F r=sq(a-b*c)+sq(b)*s2;
            F small=hi(A,B),large=lo(1.f,A+B);
            F result=sel(c>a*b,small,large);
            auto cross=r<s2;
            if(any(cross)){
                F f=absF(c);
                // Minimax acos on the positive semicircle, completed
                // by symmetry. Its contribution is below 1.1e-5.
                F theta=sqrtF(1-f)*(1.5707288f+f*(-.2121144f+f*(.0742610f-.0187293f*f)));
                theta=sel(c<0,3.14159265f-theta,theta);
                F s=sqrtF(hi(1.e-12f,s2));
                F arc=theta+c*(r/s)-2.f*a*b*s;
                F both=(A+B)*.5f+.159154943f*arc;
                result=sel(cross,lo(large,hi(small,both)),result);
            }
            return result;
        }
        __attribute__((noinline)) F combine(const Lens& k,const Plane* p,F u,F v,F edge,F radius,F areaNow,F prior,Test open){
            F nx=0,ny=0,first=1.e30f,second=1.e30f;
            if(!k.edges){
                // The outward gradient of a conic gives its supporting
                // chord. Near the axis the contact is a strip or point.
                F inverse=1.f/sqrtF(hi(1.e-17f,sq(u)+sq(v)));
                nx=u*inverse;ny=v*inverse;
            }else for(int i=0;i<k.edges;i++){
                F value=u*p[i].x+v*p[i].y;
                F m=k.type?F(-1):signCopy(1.f,value);
                F distance=k.type?p[i].d+value:p[i].d-absF(value);
                auto nearer=distance<first;
                nx=sel(nearer,m*p[i].x,nx);
                ny=sel(nearer,m*p[i].y,ny);
                second=lo(second,hi(distance,first));
                first=lo(first,distance);
            }
            // Near a corner a second edge clips the tangent segment.
            // Suppress any extra occlusion that could depend on that cut,
            // including the opposite edge of a strip narrower than the sun.
            F spare=lo(second,2.f*k.halfWidth-edge);
            F missing=coverage(-spare,radius);
            if(!k.edges){
                // First-order area between a circular arc and its
                // tangent across a diameter is radius/(3*pi*curvatureRadius).
                // Fade the correction once the diameter is unresolved.
                F ratio=radius/k.halfWidth;
                missing=hi(missing,.1061033f*ratio+.4f*sat(2.f*ratio-1.f));
            }
            F offset=lo(1.f,hi(-1.f,edge/radius));
            F w=mask(k.cover,open);
            if(!started){
                started=true;
                x=nx;y=ny;d=offset;loss=missing;fade=w;area=mask(areaNow,open);
                return prior;
            }
            auto pair=open&(fade>0);
            if(any(pair)){
                F both=join(d,offset,area,areaNow,x*nx+y*ny);
                F gain=hi(0.f,both-hi(area,areaNow)-loss-missing);
                // Only the shared fraction of retiring details can
                // contribute to the extra coverage from both edges.
                F updated=hi(area*fade,areaNow*w)+gain*lo(fade,w);
                prior=lo(prior,1.f-mask(sat(updated),pair));
            }
            auto replace=areaNow*w>area*fade;
            x=sel(replace,nx,x);y=sel(replace,ny,y);
            d=sel(replace,offset,d);loss=sel(replace,missing,loss);
            fade=sel(replace,w,fade);area=sel(replace,areaNow,area);
            return prior;
        }
    };
    F blocker(const Lens& k,F x,F y,F z,F footprint,F bias,F previous,Test live,Aperture& disc)const{
        F u=x-k.ox,v=y-k.oy,w=z-k.z;
        F xBorder=k.ex-absF(u),yBorder=k.ey-absF(v);
        F maximum=lo(k.maxBlur,float(sunAngle)*hi(0,k.ez-w)+footprint);
        F soft=lo(xBorder,yBorder);
        if(!any(live&(soft>-maximum)&(w<k.ez-bias)))return previous;
        // Polygons report their centre-relative light-plane coordinates.
        // Curves instead supply the outward gradient at the silhouette.
        F chordX=u,chordY=v;
        F edge,top,tangentDepth=k.ez;
        if(k.type==5){
            if(!any(live&(soft>-.0002f)))return previous;
            auto& q=sprays[k.offset];
            V p=V(q.a)*u+V(q.b)*v;
            auto hit=colonies::nursery::Spray::trace<true,true>(q.scale,q.tag,p,V(q.d),w+bias,F(k.ez),maximum);
            // Leaf packets already integrate their own geometry. Further
            // crowns and intervening opaque walls attenuate the surviving beam.
            disc.throughput=disc.throughput*(1.f-mask(hit.opacity*k.cover,live));
            return mask(previous,disc.throughput>0);
        }
        if(k.type==0){
            const Plane* a=planes.data()+k.offset;
            auto contact=[&](int i){return a[i].d-absF(u*a[i].x+v*a[i].y);};
            edge=lo(contact(0),lo(contact(1),contact(2)));
            top=lo(a[3].eval(u,v),lo(a[4].eval(u,v),a[5].eval(u,v)));
        }else if(k.type==4){
            quadrics[k.offset].hit(u,v,top,edge,chordX,chordY,tangentDepth);
        }else if(k.type==3){
            const Plane* a=planes.data()+k.offset;
            edge=soft;
            auto cut=[&](unsigned i){return a[i].eval(u,v);};
            if(k.edges==6){
                edge=lo(edge,lo(lo(cut(0),cut(1)),lo(cut(2),cut(3))));
                edge=lo(edge,lo(cut(4),cut(5)));
            }else{
                for(int i=0;i<k.edges;i++)edge=lo(edge,cut(i));
            }
            if(!any(live&(edge>-maximum)))return previous;
            top=k.ez;a+=k.edges;
            if(k.tops==5)top=lo(top,lo(lo(cut(0),cut(1)),lo(cut(2),lo(cut(3),cut(4)))));
            else for(int i=0;i<k.tops;i++)top=lo(top,cut(i));
        }else{
            const auto& q=curves[k.offset];
            F A=u*q.ax+v*q.ay,B=u*q.bx+v*q.by;
            F C=signCopy(hi(0.f,absF(B)-q.half),B);
            F d=1.f-sq(A)-sq(C);
            if(!any(live&((1.f-absF(A))*q.radius>-maximum)&(((1.f+q.half)-absF(B))*q.slope>-maximum)))return previous;
            F nx=q.ax*A+q.bx*C,ny=q.ay*A+q.by*C;
            F g=sq(nx)+sq(ny);
            F radial=sqrtF(hi(.00013f,1.f-d));
            edge=d*radial/((1+radial)*sqrtF(hi(.000001f,g)));
            edge=lo(edge,lo((1.f-absF(A))*q.radius,((1.f+q.half)-absF(B))*q.slope));
            F h=u*q.hx+v*q.hy;
            if(k.type==1){
                F axis=u*q.cx+v*q.cy;
                F cap=axis+q.cap;
                tangentDepth=q.reach==0?cap:lo(cap,hi(axis-q.cap,h));
                top=lo(q.reach==0?cap:h+q.reach*sqrtF(1.f-sq(A)),cap);
            }else{
                tangentDepth=h;
                top=h+q.reach*sqrtF(d);
            }
            chordX=nx;chordY=ny;
        }
        F delta=lo(top,k.ez)-w;
        auto pass=(delta>bias)&(soft>-maximum)&(edge>-maximum);
        if(!any(live&pass))return previous;
        edge=lo(edge,k.halfWidth);
        if(!any(live&pass&(edge<maximum)))
            return lo(previous,sel(pass,1.f-k.cover,1.f));
        // The far exit determines whether the solid blocks the ray.
        // The tangent, often much closer on a pipe or curved vessel,
        // determines how far the silhouette spreads over the receiver.
        F distance=hi(0.f,lo(delta,tangentDepth-w));
        F radius=lo(k.maxBlur,sqrtF(sq(footprint)+sq(distance*float(sunAngle))));
        F area=coverage(edge,radius);
        if(any(radius>k.halfWidth)){
            // Limit loss behind very narrow supports. The far side of the
            // strip also cuts the angular disc when the umbra disappears.
            area=area-mask(coverage(edge-2*k.halfWidth,radius),radius>k.halfWidth);
        }
        F result=lo(previous,sel(pass,1-area*k.cover,1.f));
        if(k.cover>0.f){
            auto open=live&pass&(edge<radius)&(edge>-radius)&(result>0);
            if(any(open))result=disc.combine(k,k.edges?planes.data()+k.offset:nullptr,
                                            chordX,chordY,edge,radius,area,result,open);
        }
        return result;
    }
    IN_YARD F visibility(V hit,V normal,F size,F fallback=1.f)const
#ifdef PART_YARD
    {
        if(!side)return fallback;
        if(sunlit){
                auto lit=dot(normal,V(frame.l.f()))>0;
                if(!any(lit))return fallback;
                auto visible=lit&sunlit(survey,hit);
                if(!any(visible))return fallback;
                normal=sel(visible,normal,V(0));
            }
        // The area integral already replaces chart receivers over the
        // final part of the survey. Keep the two original shadow solvers
        // and their near blend everywhere outside this transition.
        const bool fading=chartFade>.0001f;
        const float limit=chartFade*(1.f/128.f);
        const bool fine=fading&&(1.f-chartFade)<1.5f*limit;
        if(remote&&any(size>(fine?.625f:2.f))){
            auto lit=dot(normal,V(frame.l.f()))>0;
            if(!any(lit))return fallback;
            F weight=smooth(2.f,6.f,size);
            if(fading){
                // Bound the weight of the projected term after the chart
                // blend. When small, hand off to the same physical disk
                // rays. Retain the smallest receivers even at the far
                // end of the survey.
                F contribution=(1.f-weight)*(1.f-chartFade);
                F release=smooth(1.5f*limit,limit,contribution);
                F coarse=smooth(.625f,1.875f,size);
                weight=sel(release>0.f,mix(weight,coarse,release),weight);
            }
            auto first=lit&(weight<1.f),last=lit&(weight>0.f);
            F far=remote(provider,hit,sel(last,normal,V(0)),size,fallback);
            if(!any(first))return far;
            F close=projected(hit,sel(first,normal,V(0)),size,fallback);
            return sel(first,mix(close,far,weight),far);
        }
        return projected(hit,normal,size,fallback);
    }
#else
    ;
#endif
    // A single, completely opaque silhouette can prove zero radiance
    // independent of source order. The proof uses the same far exit
    // and every edge of the rendered solid. Partial silhouettes never
    // constitute a proof. In that case run the ordinary full integral.
    Test covered(V point,F width,F bias,Test lit,Test blocked)const{
        F x=point.x,y=point.y,z=point.z;
        for(const auto& s:lens){
            if(s.type!=3||s.cover!=1.f)continue;
            F u=x-s.ox,v=y-s.oy,w=z-s.z;
            F soft=lo(s.ex-absF(u),s.ey-absF(v));
            F guard=lo(s.maxBlur,float(sunAngle)*hi(0,s.ez-w)+width)+.00003f;
            auto hit=lit&(guard<soft)&(guard<s.halfWidth)&(w<s.ez-bias)&(z<s.z+s.ez+.002f);
            if(!any(hit))continue;
            const auto* p=planes.data()+s.offset;
            F margin=soft;
            for(unsigned i=0;i<s.edges;++i)margin=lo(margin,p[i].eval(u,v));
            hit=hit&(guard<margin);
            if(!any(hit))continue;
            p+=s.edges;
            F top=s.ez;
            for(unsigned i=0;i<s.tops;++i)top=lo(top,p[i].eval(u,v));
            blocked=blocked|(hit&(top-w>bias));
            if(bits(blocked)==bits(lit))break;
        }
        return blocked;
    }

    inline F projected(V hit,V normal,F size,F fallback)const{
        F incidence=dot(normal,V(frame.l.f()));
        if(!any(incidence>0))return fallback;
        V offset=hit-V(frame.origin.f());
        F x=dot(offset,V(frame.a.f())),y=dot(offset,V(frame.b.f())),z=dot(offset,V(frame.l.f()));
        F clearance=clearanceFloor;
        if(relative)clearance=hi(clearance,1.31e-6f*len(hit)+2.32e-7f*len(offset));
        F bias=clearance/hi(.042f,incidence);
        F width=lo(.46f,hi(.000071f,.549f*size));
        F ix=floorF(x*density+.5f*side),iy=floorF(y*density+.5f*side);
        F id=iy*float(side)+ix;
        auto inside=(ix>-.5f)&(ix<float(side))&(iy>-.5f)&(iy<float(side))&(incidence>0);
        unsigned pending=bits(inside);
        F output=fallback;
        while(pending){
            unsigned lane=unsigned(__builtin_ctz(pending));
            F focus=id.v[lane];
            const unsigned key=unsigned(id.v[lane]);
            auto selected=absF(id-focus)<.5f;
            pending&=~bits(selected);
            unsigned row=unsigned(iy.v[lane]),col=unsigned(ix.v[lane]);
            if(probe&&probe(provider,col,row,V(x,y,z),width,bias,selected&inside)){
                output=sel(selected&inside,F(0),output);
                continue;
            }
            Lease lease;
            const auto& table=slabs?slabs(provider,col,row,Envelope::range(selected&inside,z).low,lease):
                fetch?fetch(provider,col,row):pieces?pieces[region[row]]:*this;
            unsigned index=(slabs||fetch)?(row-table.first)*table.columns+col-table.firstColumn:key-table.first*side;
            const auto first=table.spans[index],end=table.spans[index+1];
            F value=1.f;
            Aperture disc;
            // A packet often addresses several aperture cells. Only
            // this cell's receivers can affect the final coverage here.
            auto live=(table.profiles||((slabs||fetch)&&(blockers()&2)))?(selected&inside):F(1)>F(0);
            auto visit=[&](unsigned j){
                const auto& piece=table.lens[table.items[j]];
                if(ordered&&!any(live&(z<piece.z+piece.ez+.002f)))return false;
                if(table.profiles&&!any(live&((z-piece.z)<(piece.ez-bias))))return true;
                value=table.blocker(piece,x,y,z,width,bias,value,live&(value>0),disc);
                return any(live&(value>0));
            };
            if(end-first>=dense&&!table.support.empty()){
                const float left=(float(col)-.5f*side)*gap,top=(float(row)-.5f*side)*gap;
                const float base=depth(table.lens[table.items[first+(end-first)/2]]);
                const float scale=256.f*density;
                auto a=Envelope::range(live,x-left),b=Envelope::range(live,y-top);
                float r=std::max(0.f,Envelope::range(live,width+float(sunAngle)*(base-z)).high);
                const unsigned packet=bounds((a.high+r)*scale,256.f-(a.low-r)*scale,
                                             (b.high+r)*scale,256.f-(b.low-r)*scale);
                bool more=true;
                for(auto start=first;more&&start<end;start+=sizeof(F)/4){
                    unsigned candidates=select(table.support.data(),start,packet);
                    while(candidates){
                        unsigned k=start+unsigned(__builtin_ctz(candidates));
                        if(k>=end||!visit(k)){more=false;break;}
                        candidates&=candidates-1;
                    }
                }
            }else{
                for(auto j=first;j<end;++j)if(!visit(j))break;
            }
            output=sel(selected&inside,value*disc.throughput,output);
        }
        if(extent<1.f)output=mix(fallback,output,extent);
        if(margin>0){
            F nearest=.5f*side*gap-hi(absF(x),absF(y));
            F f=smooth(0.f,margin,nearest);
            return sel(f>.999999f,output,mix(fallback,output,f));
        }
        return output;
    }
};
}
}
