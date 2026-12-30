#pragma once
#include "parts.hpp"
#include <cstring>
#include "habitat-crew.hpp"
#include "habitat-rays.hpp"
#include "habitat-causeway.hpp"
#include "habitat-return.hpp"
#include "metal.hpp"
#include "habitat-lamp.hpp"
#include "habitat-light-beams.hpp"
#include "habitat-silhouette.hpp"
#include "habitat-signs.hpp"
#include "metro-cabin.hpp"

namespace peri::metropolis {
// Prismatic strips, worklights and signs are emitters on actual built
// surfaces. Light units are relative to the local unoccluded white star.
// The grid stores *sources*, never a cached or interpolated hit mask.
struct Lanterns {
    struct Lamp {
        Vec at,tangent,normal,power;
        float half,depth,soft,reach;
        float focus,edge,peak,breadth=0.f;
        bool road=false,dipped=false,glazing=false,riser=false;
    };
    // The same circuit setting drives the projected emitter and its
    // optical face. Keep the archived lamp representation unchanged.
    struct Meter { Vec center;float reach,drive; };
    std::vector<Meter> meters;
    static bool controlled(const Lamp& l){
        return l.road||(!l.dipped&&(l.focus==-.74f||l.focus==-.43f||l.riser));
    }
    template<class Mask> F level(V point,Mask selected,F fallback)const{
        if(meters.empty()||!any(selected))return fallback;
        F gap=1.e8f,value=fallback;
        for(const auto& q:meters){
            V d=point-V(q.center);
            F r=dot(d,d);
            auto better=selected&(r<gap)&(r<q.reach);
            gap=sel(better,r,gap);
            value=sel(better,F(q.drive),value);
        }
        return value;
    }
    static constexpr int side=52,plane=side*side,cells=plane*side;
    static constexpr float pitch=4.f,outer=96.f;
    static_assert(side*pitch<256.f);
    std::vector<Lamp> bulbs;
    std::vector<unsigned> spans,items;
    std::shared_ptr<LightBeams> beams;
    LampReturn reflected;
    Vec corner{};
    const yard::paths::Scene* local=nullptr;
    float exposure=1.f;
    unsigned finite=0;
    static unsigned quality(){
        static const unsigned estimate=[](){
            const char* p=std::getenv("PERI_HABITAT_PENUMBRA");
            return p?unsigned(std::clamp(std::atoi(p),0,4)):2u;
        }();
        return estimate;
    }
    static bool active(){
        static const bool result=[](){
            const char* p="1";
            return !p||(p[0]=='1'&&!p[1]);
        }();
        return result;
    }
    template<class T>
    static auto tenant(float origin,Pt& tint,int)->decltype(T::tenant(origin)){
        if(!T::tenant(origin))return false;
        tint=T::shopTint(origin);return true;
    }
    template<class T> static bool tenant(float,Pt&,long){return false;}
    void install(const Form& q,Pt eye){
        mount(q,eye,local!=nullptr,bulbs);
    }
    static void mount(const Form& q,Pt eye,bool local,std::vector<Lamp>& bulbs){
        const int id=q.skin&63;
        if(id==warm&&std::abs(q.origin-Causeway::marker)<1.5f)return;
        bool vehicle=id==polymer&&Carriage::lamp(q.origin);
        if(id!=warm&&id!=cool&&id!=stop&&id!=worklight&&id!=letter&&!vehicle)return;
        Pt delta=q.mid-eye;
        if(delta.dp(delta)>174.*174.)return;
        if(vehicle){
            // Pulled from the moving housing itself. +Z is the outside
            // of either end of the vehicle. The lens follows the grade.
            bool red=q.origin==Carriage::code(Carriage::taillight);
            bool rail=q.origin==Carriage::code(Carriage::headlight);
            float reach=red?3.5f:rail?21.f:18.5f;
            if(delta.dp(delta)>(outer+reach+1)*(outer+reach+1))return;
            float power=red?.118f:rail?6.62f:4.83f;
            Pt tint=red?Pt{1,.065,.014}:rail?Pt{1,.699,.379}:Pt{.712,.861,1};
            bulbs.push_back({q.mid.f(),q.u.f(),q.w.f(),(tint*power).f(),
                float(q.half.x),float(q.half.z)+.002f,red?.017f:.108f,reach,
                red?-.86f:.94f,red?.24f:.61f,power,float(q.half.y),false,!red});
            return;
        }
        const double half[]={q.half.x,q.half.y,q.half.z};
        const Pt axis[]={q.u,q.v,q.w};
        int lo=0,hi=0;
        for(int i=1;i<3;i++){
            if(half[i]<half[lo])lo=i;
            if(half[i]>half[hi])hi=i;
        }
        // A recessed marker occupies the lower lip of a real riser.
        // Its asymmetric prism directs a bright strip onto the next
        // tread. No reverse source behind the concrete or step edge.
        if(q.origin==6356995.f&&(id==warm||id==cool)){
            double h=q.half.z,w=q.half.y;
            double power=std::min(.063,4*h*w*2.83);
            Pt hue=id==cool?Pt{.306,.772,1.}:Pt{1.,.61,.297};
            bulbs.push_back({q.mid.f(),q.w.f(),(q.u*-1.).f(),(hue*power).f(),
                float(h),float(q.half.x+.002),.000716f,1.72f,
                -.405f,.026f,float(power),float(w),false,false,false,true});
            return;
        }
        const bool gallery=(q.origin==5925362.f||q.origin==5925363.f)&&(id==warm||id==cool);
        const bool terrace=(q.origin==5925364.f||q.origin==5925365.f)&&(id==warm||id==cool);
        const bool panel=(q.origin==6356996.f||q.origin==6356997.f)&&(id==warm||id==cool);
        if(id==worklight||id==letter||panel)lo=2;
        if(gallery||terrace)lo=1;
        if(hi==lo)hi=(lo+1)%3;
        const int mid=3-lo-hi;
        if(half[hi]<half[mid])hi=mid;
        if(terrace)hi=2;
        const double width=half[3-lo-hi]*2;
        const double area=width*2*half[hi];
        if(!(area>.00063&&area<20.&&half[hi]<32.))return;
        const bool spot=id==worklight,small=area<.003;
        double power=std::min(2.97,area*2.52);
        Pt tint=id==warm?Pt{1.,.595,.296}:id==cool?Pt{.244,.736,1.}:Pt{1.,.235,.097};
        if(id==stop)power*=.31;
        if(id==letter){
            power=std::min(.53,area*.182);
            tint=q.origin<.5||q.origin>4.5?Pt{.782,.903,1.}:Pt{1.,.546,.201};
            if(tenant<Signs>(q.origin,tint,0)){
                // A glyph covers only a fraction of its opaque plate.
                power=std::min(.194,area*.041);
            }
        }
        if(spot){
            tint={.774,.918,1.};
            power=std::min(2.82,area*64.);
        }
        // The channel is inset into opaque furniture. The lit aperture
        // of a sign faces the reader. A suspended troffer points down.
        bool sign=id==letter;
        bool trough=!panel&&(id==warm||id==cool)&&std::abs(axis[lo].y)>.61&&
                    (half[hi]>.261||gallery)&&q.type==0;
        Pt n=axis[lo];
        if(trough&&n.y>0)n=n*-1.;
        if(panel&&q.origin==6356996.f)n=n*-1.;
        // Tall rectangular diffusers feed the street across a half
        // space. Size the supported path from the actual light output
        // and orientation, independently of any route or camera.
        const bool road=(q.origin==5925360.f||q.origin==5925361.f||terrace)&&trough;
        // The curb head has the nominal output of a 7.35 m
        // arterial mast. The covered-walkway strips and smaller
        // gallery heads retain their own ratings.
        if(road)power*=terrace?1.13:q.origin==5925361.f?3.05:9.02;
        bool wall=local&&!spot&&!sign&&(id==warm||id==cool)&&
                  q.type==0&&std::abs(axis[lo].y)<.28&&width>.176&&area>.026;
        // A wall diffuser illuminates only its exposed face.
        // Match a glazed or recessed one-sided fixture at any range.
        if(panel){
            power=std::min(1.94,area*2.39);
            tint=id==warm?Pt{1.,.648,.391}:Pt{.514,.789,1.};
        }else if(wall)power*=1.68;
        double scale=panel?7.46:wall?13.09:spot?9.:sign?(local?6.85:4.7):6.16;
        const float reach=road?(q.origin==5925361.f?15.7f:18.75f):
            std::clamp(float(scale*std::sqrt(power)),.65f,spot?17.2f:12.5f);
        double h=q.type?0.:half[hi];
        const double support=outer+h+reach+half[lo]+1.;
        if(delta.dp(delta)>support*support)return;
        const float radius=std::max(.034f,float(.35*width));
        const Pt tangent=terrace&&q.origin==5925365.f?axis[hi]*-1.:axis[hi];
        bulbs.push_back({q.mid.f(),tangent.f(),n.f(),(tint*power).f(),
            float(h),float(half[lo])+.002f,radius*radius,reach,
            spot?(small?.948f:.967f):road?-1.f:trough?-.74f:panel?-.43f:sign?-.67f:0.f,
            spot?(small?.789f:.86f):road?.105f:trough?.23f:panel?.067f:.26f,float(power),q.type?0.f:float(width*.5),road});
    }
    void prepare(Pt eye,const std::vector<Form>& fixed,const std::vector<Form>& moving,unsigned level=0){
        if(!active())return;
        finite=level;
        for(const auto& q:fixed)install(q,eye);
        for(const auto& q:moving)install(q,eye);
        if(bulbs.empty())return;
        if(level){
            static const bool cache=[](){const char* q="1";return !q||*q!='0';}();
            if(cache)beams=std::shared_ptr<LightBeams>(new LightBeams);
        }
        auto base=[](double v){return float(std::floor(v/pitch)-side/2);};
        corner={base(eye.x),base(eye.y),base(eye.z)};
        static const bool packed=[](){
            const char* text="1";
            return text&&*text=='1'&&!text[1];
        }();
        auto visit=[&](auto apply){
            for(unsigned id=0;id<bulbs.size();id++){
                const auto& l=bulbs[id];
                // Only near street heads can return light above
                // the opaque housing. Match both grid builders here.
                const bool upper=local&&l.road&&
                    double(l.at.x)*l.at.x+double(l.at.y)*l.at.y+double(l.at.z)*l.at.z<57.*57.;
                auto span=[&](float v,float u,float o,int& a,int& b){
                    float spread=(l.reach+l.depth+.04f+std::abs(u)*l.half)/pitch;
                    a=std::max(0,int(std::floor(v/pitch-o-spread)));
                    b=std::min(side-1,int(std::floor(v/pitch-o+spread)));
                };
                int x0,x1,y0,y1,z0,z1;
                span(l.at.x,l.tangent.x,corner.x,x0,x1);
                span(l.at.y,l.tangent.y,corner.y,y0,y1);
                span(l.at.z,l.tangent.z,corner.z,z0,z1);
#if defined(__AVX512F__) && (defined(__GNUC__) || defined(__clang__))
                const int nx=x1-x0+1,ny=y1-y0+1,nz=z1-z0+1;
                if(nx<=0||ny<=0||nz<=0)continue;
                const int width=nx*nz*ny;
                if(packed&&width>=8){
                    // Decompose ordinal addresses in exact integer order.
                    // The largest is 52^3-1. Including reciprocal and
                    // product rounding, the quotient error is less than
                    // .018 of one address, within the .25 cell offset.
                    auto splat=[](float x){return _mm512_set1_ps(x);};
                    auto n=[](int x){return _mm512_set1_epi32(x);};
                    const auto sx=splat(1.f/nx),sy=splat(1.f/(nx*nz));
                    const float r=l.depth+.871f*pitch;
                    auto location=[&](__m512i p,float start,float base){
                        const auto i=_mm512_cvtepi32_ps(p);
                        return ((i+splat(.5f))+splat(start))*splat(pitch)-splat(base);
                    };
                    const auto tx=splat(l.tangent.x),ty=splat(l.tangent.y),tz=splat(l.tangent.z);
                    const auto bound=splat((l.reach+r)*(l.reach+r));
                    auto ordinal=_mm512_setr_epi32(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15);
                    for(int i=0;i<width;i+=16,ordinal=_mm512_add_epi32(ordinal,n(16))){
                        const auto f=_mm512_cvtepi32_ps(ordinal)+splat(.25f);
                        const auto j=_mm512_cvttps_epi32(f*sx),k=_mm512_cvttps_epi32(f*sy);
                        const auto x=_mm512_add_epi32(n(x0),_mm512_sub_epi32(ordinal,_mm512_mullo_epi32(j,n(nx))));
                        const auto z=_mm512_add_epi32(n(z0),_mm512_sub_epi32(j,_mm512_mullo_epi32(k,n(nz))));
                        const auto y=_mm512_add_epi32(n(y0),k);
                        auto X=location(x,corner.x,l.at.x),Y=location(y,corner.y,l.at.y),Z=location(z,corner.z,l.at.z);
                        auto dot=X*tx+Y*ty+Z*tz;
                        auto t=_mm512_min_ps(splat(l.half),_mm512_max_ps(splat(-l.half),dot));
                        auto a=X-tx*t,b=Y-ty*t,c=Z-tz*t;
                        auto range2=a*a+b*b+c*c;
                        auto select=_mm512_cmplt_epi32_mask(ordinal,n(width));
                        select&=~_mm512_cmp_ps_mask(range2,bound,_CMP_GT_OQ);
                        if(l.focus!=0&&!upper){
                            auto ahead=X*splat(l.normal.x)+Y*splat(l.normal.y)+Z*splat(l.normal.z);
                            auto range=_mm512_sqrt_ps(range2);
                            select&=~_mm512_cmp_ps_mask(ahead+splat(r),splat(l.edge)*(range-splat(r)),_CMP_LT_OQ);
                        }
                        auto key=_mm512_add_epi32(x,_mm512_add_epi32(_mm512_mullo_epi32(z,n(side)),_mm512_mullo_epi32(y,n(plane))));
                        alignas(64) unsigned selected[16];
                        _mm512_mask_compressstoreu_epi32(selected,select,key);
                        const unsigned live=unsigned(_mm_popcnt_u32(select));
                        for(unsigned u=0;u<live;u++)apply(selected[u],id);
                    }
                    continue;
                }
#endif
                for(int y=y0;y<=y1;y++)for(int z=z0;z<=z1;z++)
                    for(int x=x0;x<=x1;x++){
                        float X=(x+.5f+corner.x)*pitch-l.at.x;
                        float Y=(y+.5f+corner.y)*pitch-l.at.y;
                        float Z=(z+.5f+corner.z)*pitch-l.at.z;
                        const float dot=X*l.tangent.x+Y*l.tangent.y+Z*l.tangent.z;
                        const float t=std::clamp(dot,-l.half,l.half);
                        float a=X-l.tangent.x*t,b=Y-l.tangent.y*t,c=Z-l.tangent.z*t;
                        const float r=l.depth+.871f*pitch;
                        float range2=a*a+b*b+c*c;
                        if(range2>(l.reach+r)*(l.reach+r))continue;
                        // Light reflected from the street reaches upper
                        // walls behind the housing's direct cutoff.
                        if(l.focus!=0&&!upper){
                            float ahead=X*l.normal.x+Y*l.normal.y+Z*l.normal.z;
                            float range=std::sqrt(range2);
                            if(ahead+r<l.edge*(range-r))continue;
                        }
                        apply(x+z*side+y*plane,id);
                    }
            }
        };
        spans.resize(cells+1);
        // Keep only current-build addresses. When the scratch limit
        // is reached the ordinary second visit remains exact.
        static constexpr unsigned limit=1u<<18;
        constexpr unsigned addressBits=18;
        static_assert(cells<1<<addressBits);
        static thread_local std::unique_ptr<unsigned[]> entries;
        bool store=packed&&bulbs.size()<=(1u<<(32-addressBits));
        if(store&&!entries)entries.reset(new unsigned[limit]);
        unsigned used=0;
        if(store){
            auto* next=entries.get();
            visit([&](unsigned key,unsigned id){
                ++spans[key];
                if(used<limit)next[used++]=key|(id<<addressBits);
            });
        }else visit([&](unsigned key,unsigned){++spans[key];});
        unsigned count=0;
#if defined(__AVX512F__) && (defined(__GNUC__) || defined(__clang__))
        if(packed){
            static_assert(cells%16==0);
            auto acc=_mm512_setzero_si512();
            for(unsigned i=0;i<cells;i+=16){
                auto* d=spans.data()+i;
                auto p=_mm512_loadu_si512(d);
                p=_mm512_add_epi32(p,_mm512_maskz_alignr_epi32(0xfffe,p,p,15));
                p=_mm512_add_epi32(p,_mm512_maskz_alignr_epi32(0xfffc,p,p,14));
                p=_mm512_add_epi32(p,_mm512_maskz_alignr_epi32(0xfff0,p,p,12));
                p=_mm512_add_epi32(p,_mm512_maskz_alignr_epi32(0xff00,p,p,8));
                p=_mm512_add_epi32(acc,p);
                _mm512_storeu_si512(d,p);
                acc=_mm512_permutexvar_epi32(_mm512_set1_epi32(15),p);
            }
            count=spans[cells]+=spans[cells-1];
        }else
#endif
        for(auto& n:spans){count+=n;n=count;}
        items.resize(count);
        if(store&&used==count){
            auto* next=entries.get();
            for(unsigned i=0;i<used;i++){
                unsigned p=next[i];
                items[--spans[p&((1u<<addressBits)-1)]]=p>>addressBits;
            }
        }else visit([&](unsigned key,unsigned id){items[--spans[key]]=id;});
    }
    // First two integrated moments of a uniformly radiating strip.
    // Coordinate x is the receiver projected onto the strip axis, b
    // the perpendicular distance. After the two cosine factors, the
    // diffuse integrand is affine in z times 1/((x-z)^2+b^2)^2.
    // Thus its value and centroid can use the same angular primitive.
    // This form avoids subtraction of close arctangents near grazing.
    static F strip(F x,F b2,float h,F& anchor){
        F A=sq(x-h)+b2,B=sq(x+h)+b2,R=sqrtF(A*B);
        F D=sq(x)+b2-h*h;
        // g = cos(angle subtended by the two ends / 2).
        F g2=sel(D>0,.5f*(1.f+D/R),2*b2*sq(F(h))/(R*hi(.0000001f,R-D)));
        F g=sqrtF(g2);
        // Chebyshev fit to g * (angle/sin(angle)-cos(angle)) /
        // (1-cos(angle)). Error under 0.00054 relative on [0,1].
        F factor=.78497734f+g*(.02150099f+g*(.98627941f+g*(-.65274333f+g*.19351917f)));
        F u=(h*h)*factor/(R*g*g2);
        anchor=x*(u/(1+u));
        return (1+u)/(A*B);
    }
    // Oriented solid-angle vector of a rectangular diffuser. The line
    // moment above is its distant limit. Close to a broad pane, use the
    // four spherical edges so an observer approaching glass still sees
    // a bounded half-space radiance and the correct incident direction.
    __attribute__((noinline)) static F panel(V center,V axis,V normal,float a,float b,V& ray){
        V vertical=cross(axis,normal);
        F x=dot(center,axis),y=dot(center,vertical),z=dot(center,normal);
        normal=normal*signCopy(1.f,z);
        z=hi(.00001f,absF(z));
        auto arc=[](F s,F c){
            F x=absF(c);
            F r=lo(s,x)/hi(1.e-19f,hi(s,x));
            // atan(r) = 2 atan(r/(1+sqrt(1+r^2))). The reduced argument
            // stays below sqrt(2)-1 including at an aperture corner.
            F t=r/(1.f+sqrtF(1.f+sq(r))),q=sq(t);
            F alpha=2.f*t*(1.f-q*(1.f/3-q*(1.f/5-q*(1.f/7-q*(1.f/9-q*(1.f/11-q*(1.f/13)))))));
            alpha=sel(s>x,1.570796327f-alpha,alpha);
            return sel(c<0,3.141592654f-alpha,alpha);
        };
        auto edge=[&](F x,F y,float half){
            F k=sqrtF(sq(y)+sq(z));
            return arc(2.f*half*k,sq(x)+sq(k)-half*half)/k;
        };
        F left=edge(y,x-a,b),right=edge(y,x+a,b),down=edge(x,y-b,a),up=edge(x,y+b,a);
        F u=z*(left-right),v=z*(down-up);
        F w=(x+a)*right-(x-a)*left+(y+b)*up-(y-b)*down;
        V flow=axis*u+vertical*v+normal*w;
        F magnitude=len(flow);
        ray=flow*(1.f/hi(magnitude,1.e-15f));
        return magnitude*(.125f/(a*b));
    }
    using Tree=yard::paths::Tree;
    // A repeat may start with a previous occluder's leaf, but the
    // index is a hint only. The current occupants of the current
    // tree still have to stop every ray on this new segment.
    static unsigned hint(const Lamp& source){
        unsigned x,z;
        std::memcpy(&x,&source.at.x,sizeof(x));
        std::memcpy(&z,&source.at.z,sizeof(z));
        return x+z*0xc38f619du;
    }
    // The light test only needs to know whether the segment is empty.
    // Keep an active distance in each lane. Retire a lane as soon as the
    // segment enters a solid, and stop if all lanes are in shadow.
    __attribute__((noinline)) static F shadowOf(const yard::paths::Scene& scene,V p,V d,F t,unsigned seed=0){
        static thread_local unsigned lastLeaf[2048]{};
        unsigned& witness=lastLeaf[(seed*0x9e3779b9u)>>21];
        auto inv=[](F x){return 1/signCopy(hi(absF(x),1.e-16f),x);};
        V scale(inv(d.x),inv(d.y),inv(d.z));
        V pad=(absV(p)+absV(d)*(t+1.f))*(1.f/1048576.f);
        V base=(-p-pad)*scale,tip=(-p+pad)*scale;
        auto mul=[](F a,F b,F c){
#ifdef __AVX512F__
            return F(_mm512_fmadd_ps(a.v,b.v,c.v));
#else
            return F(_mm512_fmadd_ps(a.v,b.v,c.v));
#endif
        };
        auto endpoint=[&](Vec q,V c){
            return V(mul(q.x,scale.x,c.x),mul(q.y,scale.y,c.y),mul(q.z,scale.z,c.z));
        };
        for(auto tree:{scene.architecture,scene.actors})for(;tree;tree=tree->upper){
            if(witness&&witness<=tree->nodes.size()){
                const auto& test=tree->nodes[witness-1];
                V a=endpoint(test.range.low,base);
                V z=endpoint(test.range.high,tip);
                F enter=hi(.00072f,hi(lo(a.x,z.x),hi(lo(a.y,z.y),lo(a.z,z.z))));
                F leave=lo(hi(a.x,z.x),lo(hi(a.y,z.y),hi(a.z,z.z)));
                if(any(enter<lo(t,leave))){
                    F through=t;
                    for(unsigned j=0;j<test.count;j++)
                        through=colonies::Surface::transmit(tree->leaves[test.offset+j],p,d,through);
                    if(!any(through>0))return through;
                }
                witness=0;
            }
            for(unsigned i=0;i<tree->nodes.size();){
                const auto& node=tree->nodes[i];
                V a=endpoint(node.range.low,base);
                V z=endpoint(node.range.high,tip);
                F first=hi(.00072f,hi(lo(a.x,z.x),hi(lo(a.y,z.y),lo(a.z,z.z))));
                F last=lo(hi(a.x,z.x),lo(hi(a.y,z.y),hi(a.z,z.z)));
                if(!any(first<lo(t,last))){
                    i=node.count?i+1:node.offset;
                    continue;
                }
                if(node.count){
                    for(unsigned j=0;j<node.count;j++)
                        t=colonies::Surface::transmit(tree->leaves[node.offset+j],p,d,t);
                    if(!any(t>0)){witness=i+1;return t;}
                }
                ++i;
            }
        }
        return t;
    }
    // Every sample of an extended light lies inside the same finite
    // cone. Grow each dimension from the receiver to the panel, so
    // an object grazing the source does not loosen the entire segment.
    // The test rejects boxes only. Actual intersections still use the
    // identical finite rays against the original primitive records.
    struct Bundle {
        using Primitive=colonies::Primitive;
        const Primitive* forms[LightBeams::limit];
        // A divergent packet can touch many more solids than any one
        // receiver sees. Grow storage only. Changing the integration
        // rule here would make penumbrae depend on the neighbouring rays.
        std::vector<const Primitive*> extra;
        unsigned count=0;
        const Primitive* at(unsigned index)const{
            return index<LightBeams::limit?forms[index]:extra[index-LightBeams::limit];
        }
        F live=0;
        struct Cone {
            V ip,im;
            static F inv(F v){return 1.f/signCopy(hi(absF(v),1.e-17f),v);}
            static V scale(V d){return V(inv(d.x),inv(d.y),inv(d.z));}
            Cone(V d,V r):ip(scale(d+r)),im(scale(d-r)){}
            static inline void slice(F delta0,F delta1,F far,F near,F& first,F& last){
                F a=delta0*far,z=delta1*near;
                first=hi(first,hi(sel(far>0,a,F(-1)),sel(near<0,z,F(-1))));
                last=lo(last,lo(sel(far<0,a,F(2)),sel(near>0,z,F(2))));
            }
            inline auto meets(V x,V y,F end)const{
                F first=0,last=end;
                slice(x.x,y.x,ip.x,im.x,first,last);
                slice(x.y,y.y,ip.y,im.y,first,last);
                slice(x.z,y.z,ip.z,im.z,first,last);
                return first<last;
            }
        };
        bool candidate(const Primitive& b,V p,V offset,V u,V v,F end){
            if(!b.type&&colonies::pressurePane(b.origin))return false;
            V ax(b.u),ay(b.v),az(b.w);
            auto local=[&](V a){return V(dot(a,ax),dot(a,ay),dot(a,az));};
            V q=local(p-V(b.p)),d=local(offset);
            V extent=absV(local(u))+absV(local(v));
            V margin=(absV(q)+absV(d)+extent+V(1))*.000003f;
            V low=V(-1)-q,high=V(1)-q;
            auto hit=Cone(d,extent+margin).meets(low-margin,high+margin,live);
            if(!any(hit))return false;
            if(!b.type){
                V free=(absV(q)-V(1)-margin)*V(b.size);
                auto outside=maxComp(free)>.00076f;
                auto full=Cone(d,-extent-margin).meets(low+margin,high-margin,end);
                live=sel(full&outside,F(0),live);
                if(any(live>0)&&!any(hit&(live>0)))return false;
            }
            return true;
        }
        template<unsigned threshold=0>
        void collect(const yard::paths::Scene& scene,V p,V offset,V u,V v,V normal,F active,LightBeams::Run run){
            live=active;
            F end=1.f-.0022f/hi(.001f,absF(dot(offset,normal)));
            if(run.list){
                for(unsigned j=0;j<run.count;j++){
                    const auto& fixed=run.list[j];
                    if(!any((live>0)&(dot(V(fixed.normal),p)<fixed.plane)))continue;
                    auto b=fixed.body;
                    if(!candidate(*b,p,offset,u,v,end))continue;
                    if(!any(live>0)){count=0;return;}
                    forms[count++]=b;
                    if constexpr(threshold)if(count>=threshold)return;
                }
                return;
            }
            V radius=absV(u)+absV(v);
            V margin=(absV(p)+absV(offset)+radius+V(1))*.000003f;
            Cone cone(offset,radius+margin);
            for(auto tree:{scene.architecture,scene.actors})for(;tree;tree=tree->upper)
            for(unsigned i=0;i<tree->nodes.size();){
                const auto& node=tree->nodes[i];
                auto hit=cone.meets(V(node.range.low)-p-margin,V(node.range.high)-p+margin,live);
                if(!any(hit)){
                    i=node.count?i+1:node.offset;
                    continue;
                }
                if(node.count){
                    for(unsigned j=0;j<node.count;j++){
                        auto& b=tree->leaves[node.offset+j];
                        if(!candidate(b,p,offset,u,v,end))continue;
                        if(!any(live>0)){count=0;return;}
                        if(count<LightBeams::limit)forms[count]=&b;
                        else extra.push_back(&b);
                        ++count;
                        if constexpr(threshold)if(count>=threshold)return;
                    }
                }
                ++i;
            }
        }
        F trace(V p,V d,F t)const{
            for(unsigned i=0;i<count;i++){
                t=colonies::Surface::transmit(*at(i),p,d,t);
                if((i&3)==2&&!any(t>0))return F(0);
            }
            return t;
        }
    };
    // Trace an angular footprint through the actual leaf structure. Its
    // diameter grows with distance along the segment, so near twigs
    // remain crisp and distant overlapping leaflets transmit part of
    // the same panel instead of rejecting an entire stratum.
    static F foliage(const colonies::Primitive& b,V p,V ray,F distance,float radius,F live){
        V ax(b.u),ay(b.v),az(b.w);
        auto local=[&](V a){return V(dot(a,ax),dot(a,ay),dot(a,az));};
        V q=local(p-V(b.p)),d=local(ray);
        F at=-dot(q,d)/hi(1.e-19f,dot(d,d));
        F size=hi(.00001f,radius*sat(at/hi(.00001f,distance)));
        auto hit=colonies::nursery::Spray::trace<true,true>(b.size,b.origin,q,d,.00072f,
            mask(distance-.002f,live>0),size);
        return sat(hit.opacity);
    }
    // A fitted window can have dozens of overlapping rails, trusses
    // and furnishings. Trace their union directly on a fixed lattice
    // over the source. Sample the long dimension in solid angle, with
    // x / sqrt(x*x+b2) as the strip CDF at each height.
    __attribute__((noinline)) F opening(const yard::paths::Scene& scene,V p,
            const Lamp& source,V offset,V axis,V normal,F active,const Bundle* subset,bool cache)const{
        constexpr int rays=32,chart=16;
        V across=cross(axis,normal)*source.breadth;
        // Source rays leave the very same receiver. Its coordinates
        // in each surviving blocker chart are independent of ordinate.
        V origins[8];
        if(subset)for(unsigned j=0;j<subset->count;j++)
            origins[j]=colonies::Surface::relative(*subset->at(j),p);
        F along=dot(axis,offset);
        V base=offset-axis*along;
        const unsigned lane=unsigned(__builtin_ctz(yard::umbra::Table::bits(active>0)));
        const unsigned lamp=cache?unsigned(&source-bulbs.data()):~0u;
        const unsigned key=hint(source)*33u;
        const float band=2*source.half/chart,width=band*.79f;
        Vec origin{corner.x*pitch,corner.y*pitch,corner.z*pitch};
        F face=-dot(offset,normal);
        unsigned where=cache?LightBeams::receiver(source,p,face,active,origin):~0u;
        F sum=0,passed=0;
        for(int i=0;i<rays;i++){
            float x=(i+.5f)/rays;
            float v=(i+.5f)*.618033988749895f;
            float y=2.f*(v-std::floor(v))-1.f;
            V vertical=base+across*y;
            F b2=dot(vertical,vertical)+source.soft;
            F l=along-source.half,h=along+source.half;
            F a=l/sqrtF(sq(l)+b2),b=h/sqrtF(sq(h)+b2);
            F s=a+x*(b-a);
            F horizontal=s*sqrtF(b2/hi(1.e-10f,1.f-s*s));
            F X=horizontal-along;
            V ray=vertical+axis*horizontal;
            F r=hi(.00001f,dot(ray,ray));
            F weight=(b-a)/b2*sqrtF(1.f+source.soft/r);
            F distance=sqrtF(r);
            V direction=ray*(1.f/distance);
            F end=mask(distance-.002f,active>0);
            sum=sum+weight;
            if(!cache){
                F visible=end;
                if(subset){
                    for(unsigned j=0;j<subset->count&&any(visible>0);j++)
                        visible=colonies::Surface::transmit<true>(*subset->at(j),origins[j],direction,visible);
                }else visible=shadowOf(scene,p,direction,end,key+unsigned(i));
                passed=passed+mask(weight,visible>0);
                continue;
            }
            // Each chart caches the geometry of a conservative ray
            // bundle only. Every receiver traces its own true endpoint.
            unsigned bin=unsigned(std::clamp(int((X.v[lane]+source.half)/band),0,chart-1));
            float center=band*(bin+.5f)-source.half;
            if(beams&&lamp<524288u&&!any((active>0)&(absF(X-center)>width))){
                unsigned id=0x80000000u|(lamp<<12)|(bin<<6)|unsigned(i);
                auto run=beams->chart(scene,source,id,where,p,face,axis*width,active,origin,axis,center,across,y);
                if(run.list){
                    if(!run.count){passed=passed+mask(weight,active>0);continue;}
                    F through=end;
                    for(unsigned j=0;j<run.count;j++){
                        auto& entry=run.list[j];
                        if(!any((active>0)&(dot(V(entry.normal),p)<entry.plane)))continue;
                        through=colonies::Surface::transmit(*entry.body,p,direction,through);
                        if((j&1)&&!any(through>0))break;
                    }
                    passed=passed+mask(weight,through>0);
                    continue;
                }
            }
            passed=passed+mask(weight,shadowOf(scene,p,direction,end,key+unsigned(i))>0);
        }
        return passed/hi(1.e-9f,sum);
    }

    // The projected silhouette operates on the whole aperture. Keep
    // explicit 4x4 / 8x8 rays for validation.
    IN_GLAZE F aperture(const yard::paths::Scene& scene,V p,
            const Lamp& source,V offset,V axis,V normal,V center,F distance,F active,
            unsigned index=~0u,bool paged=false)const
#ifdef PART_GLAZE
    {
        auto alive=active>.5f;
        auto central=[&]{return mask(1.f,shadowOf(scene,p,center,mask(distance-.002f,alive),hint(source))>0);};
        float a=source.half,b=source.breadth;
        if(!finite)return central();
        V along=axis*a,across=cross(axis,normal)*b;
        Bundle bundle;
        LightBeams::Run run;
        if(!paged&&beams&&(index==~0u||!any(alive&(maxComp(absV(p-scene.eye))>outer)))){
            unsigned id=index==~0u?unsigned(&source-bulbs.data()):unsigned(bulbs.size())+index;
            run=beams->get(scene,source,id,p,-dot(offset,normal),along,across,active,
                           {corner.x*pitch,corner.y*pitch,corner.z*pitch});
        }
        if(std::max(a,b)<.03125f){
            // A compact source still shares the receiver's beam. Trace
            // the actual centre segment through every admitted body.
            if(!run.list)return central();
            F through=mask(distance-.002f,alive);
            for(unsigned j=0;j<run.count;j++){
                auto& entry=run.list[j];
                if(!any((through>0)&(dot(V(entry.normal),p)<entry.plane)))continue;
                through=colonies::Surface::transmit(*entry.body,p,center,through);
                if(!any(through>0))break;
            }
            return mask(1.f,through>0);
        }
        if(source.glazing&&finite<3){
            // Sparse cones test the culled solids. In a crowded
            // opening take the identical finite rays through the tree.
            // Packet width and neighboring lanes change the work only.
            constexpr unsigned limit=8;
            bundle.collect<limit>(scene,p,offset,along,across,normal,active,run);
            if(!bundle.count)return bundle.live;
            bool use=run.warm;
            use=use&&bundle.count>=limit&&index==~0u&&!paged&&beams;
            return opening(scene,p,source,offset,axis,normal,bundle.live,bundle.count<limit?&bundle:nullptr,use);
        }
        bundle.collect(scene,p,offset,along,across,normal,active,run);
        if(!bundle.count)return bundle.live;
        if(finite<3){
            // Integrate the projected blockers. The first derivatives of
            // the solid-angle kernel preserve the brighter end of a
            // strip; the limiter keeps the weight nonnegative everywhere.
            F inverse=-3.f/hi(.00001f,dot(offset,offset)+source.soft);
            F du=dot(along,offset)*inverse,dv=dot(across,offset)*inverse;
            F slope=1.f/hi(1.f,absF(du)+absF(dv));
            F end=1.f-.002f/hi(.003f,len(offset));
            F transmission=bundle.live;
            LampSilhouette screen,first;
            LampSilhouette::BlockedArea sections;
            F prior=0.f;
            bool slats=source.half>source.breadth*2.5f;
            for(unsigned j=0;j<bundle.count;j++){
                auto b=bundle.at(j);
                if((b->type==1||b->type==2||b->type==4)&&
                        (b->type==1||!colonies::nursery::leaves(b->origin))){
                    V ax(b->u),ay(b->v),az(b->w);
                    auto local=[&](V a){return V(dot(a,ax),dot(a,ay),dot(a,az));};
                    V u=local(along),v=local(across);
                    V q=local(p-V(b->p)),d=local(offset);
                    // A slender object or a horizontal edge spanning
                    // the lamp can move between two sampled rows.
                    // Estimate its aspect and height at closest
                    // approach in object space. Blend back to its
                    // continuous clipped outline through that range.
                    bool axial=b->type==1&&!any((sq(u.x)+sq(u.z))>1.e-10f);
                    F weight=1.f;
                    F xx=dot(u,u),yy=dot(v,v);
                    if(!axial&&any((yy>9.f)|(xx<0.2116f*yy))){
                        F at=sat(-dot(q,d)/hi(1.e-14f,dot(d,d)));
                        // Remove the displacement along the line of sight.
                        // A thin disk seen face-on spans a wide opening,
                        // even though its axial scale is very small.
                        V plane=cross(d,u);
                        F tilt=hi(1.e-15f,dot(plane,plane));
                        yy=lo(yy,sq(dot(v,plane))/tilt);
                        F density=sq(at)*yy;
                        F flat=smooth(.34f*.34f,.46f*.46f,xx/hi(1.e-14f,yy));
                        F spans=(1.f-flat)*(1.f-smooth(.16f,.64f,sq(at)*xx));
                        F factor=1.f-(1.f-spans)*(1.f-smooth(9.0f,25.0f,density));
                        if(any((factor>0)&(transmission>0))){
                            F block=screen.shape(*b,p,offset,along,across,end,
                                mask(1.f,transmission>0),du*slope,dv*slope);
                            F open=1.f-factor*block;
                            transmission=transmission*open;
                            // Divide the residual width by the open
                            // fraction. For an isolated body the two
                            // terms then form a linear area blend.
                            weight=sat((1.f-factor)/hi(.00001f,open));
                            if(!any((weight>0)&(transmission>0)))continue;
                        }
                    }
                    if(!any((absF(u.y)+absF(v.y))>0.f)){
                        LampSilhouette::ParallelSections body;
                        body.init(q,d,u,v,end,transmission,b->type,b->section);
                        if(any(body.live>0))sections.add(body,weight);
                        continue;
                    }
                    if(!axial){
                        LampSilhouette::TiltedSections body;
                        body.init(q,d,u,v,end,transmission,b->type,b->section);
                        if(any(body.live>0))sections.add(body,weight);
                        continue;
                    }
                }
                bool leaf=b->type>1&&colonies::nursery::leaves(b->origin);
                F block=leaf?
                    foliage(*b,p,center,distance,.87f*(source.half+source.breadth),transmission):
                    screen.shape(*b,p,offset,along,across,end,mask(1.f,transmission>0),du*slope,dv*slope);
                if(!slats&&!leaf&&(!b->type||b->type==3)){
                    auto partial=(block>0)&(block<1);
                    transmission=mask(transmission,block<1);
                    if(!any(transmission>0))break;
                    auto firstHit=partial&(mask(1.f,prior>0)<.5f);
                    auto next=partial&(prior>0);
                    if(any(firstHit)){
                        first.remember(screen,firstHit);
                        prior=sel(firstHit,block,prior);
                    }
                    if(any(next))sections.wall(screen,mask(block,next),du*slope,dv*slope);
                    continue;
                }
                F open=1.f-block;
                if(slats&&!b->type&&bundle.count>1){
                    // For a linear lamp, two narrow struts commonly
                    // remove distinct parts of a single luminous line.
                    // Inclusion-exclusion prevents doubled shadows and
                    // light leaks between nearly coincident shutters.
                    auto partial=(block>.00001f)&(block<.99999f);
                    auto save=partial&(prior<.00001f);
                    auto overlap=partial&(prior>.00001f)&(prior<.99999f);
                    if(any(save)){
                        first.remember(screen,save);
                        prior=sel(save,block,prior);
                    }
                    if(any(overlap)){
                        F both=screen.intersection(first,overlap,du*slope,dv*slope);
                        F combined=sat((1.f-prior-block+both)/hi(.00001f,1.f-prior));
                        open=sel(overlap,combined,open);
                        prior=sel(overlap,F(1),prior);
                    }
                }
                transmission=transmission*open;
                if(!any(transmission>0))break;
            }
            if(!slats&&any(prior>0)){
                // Keep the analytic single-plate path until another
                // silhouette really crosses this lane of the aperture.
                auto joined=sections.active(sections.occupied)&(prior>0);
                if(any(joined))sections.wall(first,mask(prior,joined),du*slope,dv*slope);
                transmission=transmission*sel(joined,F(1),1.f-prior);
            }
            return transmission*(1.f-sections.covered(du*slope,dv*slope));
        }
        alive=alive&(bundle.live>.5f);
        F visible=0.f,weights=0.f;
        int side=finite==4?8:4;
        for(int j=0;j<side;j++)for(int i=0;i<side;i++){
            float x=(i+.5f+(j&1?.161f:-.161f))*(2.f/side)-1.f;
            float y=(j+.5f-(i&1?.161f:-.161f))*(2.f/side)-1.f;
            V q=offset+along*x+across*y;
            F d=sqrtF(hi(.00001f,dot(q,q)));
            V direction=q*(1/d);
            // Solid angle of an equal patch at this particular receiver.
            F w=mask(absF(dot(direction,normal))/(d*d+source.soft),alive);
            auto clear=bundle.trace(p,direction,mask(d-.002f,alive))>0;
            visible=visible+mask(w,clear);
            weights=weights+w;
        }
        return visible/hi(1.e-11f,weights);
    }
#else
    ;
#endif
    struct RoadSight {
        const Lanterns* area;
        F operator()(const yard::paths::Scene& scene,V p,V ray,F distance,const Causeway::Lamp& l,
                     unsigned index,F active)const{
            if(!area||area->finite==0)
                return mask(1.f,shadowOf(scene,p,ray,mask(distance-.004f,active>0))>0);
            Lamp lamp{l.aperture,l.axis,{0,-1,0},l.power,.423f,0,.019f,Causeway::reach,
                      -1.f,.105f,l.power.x,.2005f,true};
            return area->aperture(scene,p,lamp,V(l.aperture)-p,V(l.axis),V(0,-1,0),
                                  ray,distance,active,index);
        }
    };
    __attribute__((noinline)) V illuminate(Metal& m,const colonies::Surface& s,
                                              const yard::paths::Scene& world,
                                              const yard::paths::Contact* bounce=nullptr,V* indirect=nullptr)const{
        const auto& scene=local?*local:world;
        V relative=bounce?bounce->point-world.eye:m.ray*mask(s.t,s.skin>.5f);
        F distance=bounce?len(relative):s.t;
        auto hit=(s.skin>.5f)&(distance<outer);
        if(bulbs.empty()||!any(hit))return V(0);
        F t=mask(distance,hit);
        V n=unitOrZero(s.n);
        V p=scene.eye+mask(relative,hit)+n*(.00164f+t*.00000072f);
        return collect<false>(m,scene,p,n,t,hit,nullptr,indirect).front;
    }
    LampFlux incident(V point,V normal,const yard::paths::Scene& world,
                     const Causeway* roads=nullptr,float night=0.f)const{
        auto& scene=local?*local:world;
        F dist=dot(point,point);
        auto hit=(dist<sq(F(outer)))&(dist>1.e-10f);
        bool street=roads&&night>0&&!roads->sources.empty();
        if((bulbs.empty()&&!street)||!any(hit))return {};
        V p=scene.eye+sel(hit,point,V(0));
        V n=sel(hit,normal,V(0));
        Metal leaf(n,V(0),V(1),0,1,0);
        F t=sqrtF(mask(dist,hit));
        LampFlux flux=bulbs.empty()?LampFlux{}:collect<true>(leaf,scene,p,n,t,hit);
        if(street){
            V back(0);
            V front=roads->lighting<true>(scene,p,n,leaf,RoadSight{this},&back);
            F gain=mask(night*smooth(outer,outer*.65f,t),hit);
            flux.front=flux.front+front*gain;flux.back=flux.back+back*gain;
        }
        return flux;
    }
    template<bool leaf,class Mask>
    __attribute__((noinline)) LampFlux collect(Metal& m,const yard::paths::Scene& scene,
                                              V p,V n,F t,Mask hit,
                                              const std::vector<Lamp>* parcel=nullptr,V* indirect=nullptr)const{
        F id=0;
        if(!parcel){
            V c=p*(1.f/pitch)-V(corner);
            id=floorF(c.x)+side*floorF(c.z)+plane*floorF(c.y);
        }
        auto inside=hit&(id>-.5f)&(id<cells);
        auto bits=yard::umbra::Table::bits;
        unsigned pending=bits(inside);
        F fade=smooth(outer,outer*.65f,t);
        if(parcel)fade=(1.f-fade)*smooth(3400.f,2080.f,t);
        V result(0),back(0),returned(0);
        bool receive=indirect&&!parcel&&!reflected.patches.empty()&&any(inside&(t<49.f));
        while(pending){
            unsigned lane=unsigned(__builtin_ctz(pending)),key=unsigned(id.v[lane]);
            auto selected=inside&(absF(id-float(key))<.5f);
            pending&=~bits(selected);
            unsigned end=parcel?unsigned(parcel->size()):spans[key+1]-spans[key];
            for(unsigned j=0;j<end;++j){
                const auto& l=parcel?(*parcel)[j]:bulbs[items[spans[key+1]-1-j]];
                V rel=V(l.at)-p;
                V axis(l.tangent),normal(l.normal);
                F side=-dot(rel,normal);
                F cosine=absF(side)-l.depth;
                // The reflector can be in front of a receiver even
                // when the luminaire itself is behind its tangent.
                if(receive) returned=returned+reflected.gather(l,p,m.n,rel,axis,side,
                    selected,unsigned(&l-bulbs.data()));
                if(l.focus>0&&!any(selected&(side>l.depth+.003f)&(sq(side)>sq(F(l.edge))*dot(rel,rel))))continue;
                if(l.focus<0&&!any(selected&(side>l.depth+.0008f)))continue;
                F x=-dot(rel,axis);
                V offset=rel+normal*signCopy(l.depth,side);
                V pin=offset+axis*lo(l.half,hi(-l.half,x));
                F nearest2=dot(pin,pin);
                auto possible=selected&(nearest2<sq(F(l.reach)))&(cosine>.0008f);
                if(l.focus<0){
                    float cutoff=l.road?0.f:l.edge;
                    possible=possible&(side>l.depth+.0008f)&(sq(cosine)>nearest2*sq(F(cutoff)));
                }
                if constexpr(leaf){
                    if(!any(possible))continue;
                }else if(!any(possible&(dot(n,offset)+absF(dot(n,axis))*l.half>-.0008f)))continue;
                F a=0,integral=1/(nearest2+l.soft);
                if(l.half>.099f){
                    V along=offset+axis*x;
                    integral=strip(x,dot(along,along)+l.soft,l.half,a);
                }
                V delta=offset+axis*a;
                F r2=dot(delta,delta),distance=sqrtF(hi(.00001f,r2));
                V ray=delta*(1/distance);
                F distribution=l.focus>0?smooth(l.edge,l.focus,(side-l.depth)/distance):sat(cosine/distance);
                if(l.dipped){
                    // Fan the lens across the lane, with a soft cut
                    // below the local horizon. Limit the steep forefoot
                    // so inverse-square gain cannot pool under the axle.
                    F down=dot(ray,cross(normal,axis));
                    F across=dot(ray,axis);
                    F fan=1.f/(1.f+sq(sq(across*2.83f))+sq(sq(down*5.87f)));
                    distribution=distribution*fan*smooth(.007f,.056f,down)*smooth(.66f,.29f,down);
                }else if(l.road)distribution=Causeway::optics(distribution,-dot(ray,axis));
                else if(l.focus<0)distribution=distribution*smooth(l.edge,-l.focus,(side-l.depth)/distance);
                F falloff=l.half>.099f?integral*r2:integral;
                F energy=distribution*falloff;
                if(l.focus<=0&&l.half>.021f&&l.breadth>.014f){
                    F broad=smooth(236.f,65.f,nearest2/(l.breadth*l.breadth));
                    if(any(possible&(broad>0))){
                        V direction;
                        F sheet=panel(offset,axis,normal,l.half,l.breadth,direction);
                        if(l.road){
                            F mu=sat(-dot(direction,normal));
                            sheet=sheet*Causeway::optics(mu,-dot(direction,axis))/hi(.00001f,mu);
                        }else if(l.focus<0)sheet=sheet*smooth(l.edge,-l.focus,-dot(direction,normal));
                        energy=mix(energy,sheet,broad);
                        V blend=mix(ray,direction,broad);
                        ray=sel(broad>0,unitOrZero(blend),ray);
                    }
                }
                F gain=energy*smooth(l.reach,l.reach*.64f,distance);
                F nl=dot(m.n,ray);
                if(l.riser)gain=gain*(.16f+2.68f*smooth(.06f,.46f,ray.y));
                V luminous=V(l.power);
                F peak=l.peak;
                if(l.road){
                    luminous=CrossBeam::power(l,sat(-dot(ray,normal)),-dot(ray,axis));
                    peak=maxComp(luminous);
                }
                F importance=gain*peak*(.209f+.791f*sat(leaf?absF(nl):nl));
                gain=gain*fade;
                float cutoff=local?.00127f:.00284f;
                auto live=possible&(importance>cutoff)&(distance>.012f);
                if constexpr(!leaf)live=live&(dot(n,ray)>0)&(nl>0);
                if(!any(live))continue;
                if constexpr(leaf){
                    F through;
                    if(finite)through=aperture(scene,p,l,offset,axis,normal,ray,distance,mask(1.f,live));
                    else through=mask(1.f,shadowOf(scene,p,ray,mask(distance-.002f,live))>0);
                    V power=luminous*(gain*through*smooth(cutoff,local?.002743f:.0074f,importance));
                    result=result+power*sat(nl);
                    back=back+power*sat(-nl);
                    continue;
                }
                if(finite){
                    F visible=aperture(scene,p,l,offset,axis,normal,ray,distance,mask(1.f,live),~0u,parcel!=nullptr);
                    if(!any(visible>0))continue;
                    gain=gain*smooth(cutoff,local?.002743f:.0074f,importance);
                    V profile=m.rectangle(ray,axis,l.half,l.breadth,r2);
                    result=result+profile*luminous*(gain*visible);
                }else{
                    auto visible=shadowOf(scene,p,ray,mask(distance-.002f,live))>0;
                    if(!any(visible))continue;
                    gain=gain*smooth(.00284f,.0074f,importance);
                    result=result+m.light(ray)*luminous*mask(gain,visible);
                }
            }
        }
        if(receive)*indirect=returned*(exposure*smooth(49.f,31.f,t));
        return {result*exposure,back*exposure};
    }
};
}
