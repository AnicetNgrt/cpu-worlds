#pragma once
#include "parts.hpp"
#include "catalogue.hpp"

namespace peri::stellar {
// Immutable Morton clusters and their direction-space bounding balls.
// A cluster is 16 sources, with a second SIMD test over 16 balls at once.
// The ordering here is never the order of the radiance accumulation.
struct SphereGroups {
    using D=ephemeris::Vector;
    static constexpr int lanes=sizeof(F)/sizeof(float);
    struct Ball {
        V dir{0};F support{0};
        void set(int j,D p,float reach){
            dir.x.v[j]=float(p.x);
            dir.y.v[j]=float(p.y);
            dir.z.v[j]=float(p.z);
            support.v[j]=reach;
        }
    };
    struct Batch:Ball {uint32_t id[lanes]{};};
    std::vector<Batch> groups;
    std::vector<Ball> clusters;
    // The survey and groups share the lifetime of the sky catalogue.
    const std::vector<Sample>& catalogue;
    explicit SphereGroups(const Sky& sky):catalogue(sky.census.objects){
        const auto& survey=catalogue;
        const int n=int(survey.size());
        std::vector<std::pair<int,int>> sort(n);
        auto spread=[](int x){
            x=(x|(x<<8))&0x00ff00ff;
            x=(x|(x<<4))&0x0f0f0f0f;
            x=(x|(x<<2))&0x33333333;
            return (x|(x<<1))&0x55555555;
        };
        auto get=[&](int i){auto p=survey[i].direction;return D{p.x,p.y,p.z};};
        for(int i=0;i<n;++i){
            auto p=survey[i].direction;
            int k=Index::cell(p.x,p.y,p.z);
            int morton=(k/Index::faceSize)<<18;
            morton|=spread(k%Index::side)|2*spread(k%Index::faceSize/Index::side);
            sort[i]={morton,i};
        }
        std::sort(sort.begin(),sort.end());
        groups.resize((n+lanes-1)/lanes);
        clusters.resize((groups.size()+lanes-1)/lanes);
        for(int k=0;k<int(groups.size());++k){
            const int count=std::min(n-k*lanes,lanes);
            auto& g=groups[k];
            D sum{};
            for(int j=0;j<count;++j){
                int i=sort[k*lanes+j].second;
                g.set(j,get(i),survey[i].support);
                g.id[j]=i;sum=sum+get(i);
            }
            const D p=sum.length()>.1?sum.unit():get(g.id[0]);
            double radius=0.;
            for(int j=0;j<count;++j)
                radius=std::max(radius,(get(g.id[j])-p).length()+survey[g.id[j]].support);
            clusters[k/lanes].set(k%lanes,p,float(radius));
        }
    }
};
struct StarRaster {
    static constexpr int rows=1;
    using D=ephemeris::Vector;
    static constexpr int lanes=SphereGroups::lanes;
    struct Span { int x0,x1,y0,y1;uint32_t star; };
    struct Window {
        int left,right,top,bottom,width,height;
    };
    // Solve once for the point on the pinhole detector. Treat the
    // recorded camera basis as given, including its rounding error.
    // Fractional offsets keep their precision at high magnification.
    struct Response {
        Vec direction,energy;
        float test,inverse,wing;
        int x0,y0;
        float horizontal[4],vertical[4];
        static inline int response(double centre,float* weight){
            const double pixel=std::floor(centre);
            const double t=centre-pixel,u=1.-t;
            weight[0]=float(u*u*u/6.);
            weight[1]=float((4.+t*t*(3.*t-6.))/6.);
            weight[2]=float((4.+u*u*(3.*u-6.))/6.);
            weight[3]=float(t*t*t/6.);
            return int(pixel)-1;
        }
        inline void prepare(const Sample& star,double focal,int width,int height,
                            const D& H,const D& Vt,const D& W,double determinant){
            direction=star.direction;
            energy=star.energy;
            const float rho=std::max(star.support,2.829f/float(focal));
            test=rho*rho;
            inverse=1.f/(star.support*star.support);
            constexpr float a2=.00145f*.00145f;
            wing=(a2/float(pi))*(1+a2*inverse);
            const D p=D{direction.x,direction.y,direction.z}.unit();
            const double front=std::max(1.e-5,W.dot(p)),scale=focal/front;
            x0=response(.5*(width-1)+scale*H.dot(p),horizontal);
            y0=response(.5*(height-1)-scale*Vt.dot(p),vertical);
            // Reciprocal solid angle at the source. Normalization of
            // the detector ray contributes the third power of front.
            const float peak=float(scale*scale/(std::abs(determinant)*front));
            for(float& w:vertical)w*=peak;
        }
        inline bool reaches(int x,int y)const{
            return unsigned(y-y0)<4u&&x0<x+lanes&&x0+4>x;
        }
        inline F row(int x,int y)const{
            if(!reaches(x,y))return F(0);
            F sample;
#if defined(__AVX512F__)
            const I k=_mm512_setr_epi32(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15);
            const I offsets=addi(k,ivec(x-x0));
            const auto inside=_mm512_cmp_epu32_mask(offsets,ivec(4),_MM_CMPINT_LT);
            const F weights=_mm512_broadcast_f32x4(_mm_loadu_ps(horizontal));
            sample=_mm512_maskz_permutexvar_ps(inside,offsets,weights.v);
#else
            sample=F(0);
            for(int i=std::max(0,x0-x);i<std::min(lanes,x0+4-x);++i)
                sample.v[i]=horizontal[x+i-x0];
#endif
            return sample*vertical[y-y0];
        }
    };
    std::vector<Response> response;
    bool calibrated=false;
    static bool projective(){
        static const bool on=[](){
            const char* p="1";
            return p&&p[0]=='1'&&p[1]==0;
        }();
        return on;
    }
    Window box{};
    int stride=0;
    std::vector<Span> spans;
    std::vector<uint32_t> offsets,ids,next;
    IN_GIANT bool build(const SphereGroups& sphere,const Detector& camera,Window bounds,
               const Camera* source=nullptr,int chart=5)
#ifdef PART_GIANT
    {
        const float f=camera.focal;
        if(!(f>=256.f&&f<500000.f))return false;
        box=bounds;
        const int left=bounds.left,right=bounds.right,top=bounds.top,bottom=bounds.bottom,w=bounds.width,h=bounds.height;
        if(left%lanes||right%lanes||left<0||right>w||top<0||bottom>h||right<=left||bottom<=top||w>4096||h>4096)return false;
        auto get=[](V v){return D{v.x.v[0],v.y.v[0],v.z.v[0]};};
        D r=get(camera.side),u=get(camera.up),d=get(camera.forward);
        double focal=f;
        calibrated=source&&projective();
        if(calibrated){
            // Carry the simulation's local camera through the original
            // rotation in double precision. An intermediate float frame
            // is resolvable as a position error at narrow fields of view.
            const auto& axes=ephemeris::axes(chart,source->preciseTime());
            auto rotate=[&](Vec p){return axes.forward(D{p.x,p.y,p.z});};
            r=rotate(source->right);
            u=rotate(source->up);
            d=rotate(source->forward);
            focal=.5*h/double(source->tanHalf);
        }
        const double det=r.dot(u.cross(d));
        if(!(std::abs(std::abs(det)-1.)<.001))return false;
        // Project the sphere into the dual basis of the detector. For
        // a pixel slope u, its unit ray satisfies (H-uW).ray = 0.
        // If a source s is within chord rho of that ray then
        // |(H-uW).s| <= rho*|H-uW|. The largest norm on a strip
        // is at an endpoint. This bounds all possible contributors
        // including wings, rotated detectors and peripheral rays.
        const D H=u.cross(d)*(1./det),Vt=d.cross(r)*(1./det),W=r.cross(u)*(1./det);
        if(std::max({H.length(),Vt.length(),W.length()})>1.001)return false;
        const float xlo=(left-w*.5f)/f,xhi=(right-w*.5f)/f;
        const float ylo=(h*.5f-bottom)/f,yhi=(h*.5f-top)/f;
        auto maxDistance=[&](D a,double x,double y){
            return float(std::max((a-W*x).length(),(a-W*y).length()));
        };
        const V X=lightVector(H),Y=lightVector(Vt),Z=lightVector(W);
        const F dx=maxDistance(H,xlo,xhi),dy=maxDistance(Vt,ylo,yhi);
        const F core=2.829f/f;
        const int n=((bottom-top)+rows-1)/rows;
        stride=(right-left)/lanes;
        int cells=n*stride;
        offsets.assign(cells+1,0);
        spans.clear();
        auto project=[&](const SphereGroups::Batch& g){
            const F sz=dot(g.dir,Z),sy=dot(g.dir,Y);
            const F reach=hi(core,g.support)+.000004f;
            const F padY=reach*dy;
            auto hit=(sz>0)&(sy+padY>sz*ylo)&(sy-padY<sz*yhi);
            if(any(hit)){
                const F sx=dot(g.dir,X),padX=reach*dx;
                unsigned mask=unsigned(hit&(sx+padX>sz*xlo)&(sx-padX<sz*xhi));
                if(mask){
                    const F scale=F(f)/hi(.001f,sz);
                    const I x0=toI(hi(left,w*.5f+(sx-padX)*scale));
                    const I x1=toI(lo(right-1,w*.5f+(sx+padX)*scale));
                    const I y0=toI(hi(top,h*.5f-(sy+padY)*scale));
                    const I y1=toI(lo(bottom-1,h*.5f-(sy-padY)*scale));
                    alignas(64) int a[lanes],b[lanes],c[lanes],e[lanes];
                    std::memcpy(a,&x0,sizeof a);std::memcpy(b,&x1,sizeof b);
                    std::memcpy(c,&y0,sizeof c);std::memcpy(e,&y1,sizeof e);
                    for(;mask;mask&=mask-1){
                        const int j=__builtin_ctz(mask);
                        if(a[j]>b[j]||c[j]>e[j])continue;
                        const Span s{(a[j]-left)/lanes,(b[j]-left)/lanes,(c[j]-top)/rows,(e[j]-top)/rows,g.id[j]};
                        spans.push_back(s);
                        for(int y=s.y0;y<=s.y1;y++)for(int x=s.x0;x<=s.x1;x++)offsets[y*stride+x+1]++;
                    }
                }
            }
        };
        int base=0;
        const F swell=std::max(0.f,2.829f/f-.0031f)+.000008f;
        for(const auto& group:sphere.clusters){
            F ex=group.support+swell,sz=dot(group.dir,Z),sy=dot(group.dir,Y),sx=dot(group.dir,X);
            F px=ex*dx,py=ex*dy;
            unsigned hits=unsigned((1.001f*ex+sz>0)&(group.support>0)&(sx+px>sz*xlo)&(sx-px<sz*xhi)&
                                   (sy+py>sz*ylo)&(sy-py<sz*yhi));
            for(;hits;hits&=hits-1)project(sphere.groups[base+__builtin_ctz(hits)]);
            base+=lanes;
        }
        // Restore the exact catalogue order before making the packet lists.
        std::sort(spans.begin(),spans.end(),[](auto a,auto b){return a.star<b.star;});
        for(int i=1;i<=cells;i++)offsets[i]+=offsets[i-1];
        ids.resize(offsets.back());next=offsets;
        if(calibrated)response.resize(spans.size());
        for(uint32_t j=0;j<spans.size();++j){
            const auto& s=spans[j];
            if(calibrated)response[j].prepare(sphere.catalogue[s.star],focal,w,h,H,Vt,W,det);
            for(int y=s.y0;y<=s.y1;y++)for(int x=s.x0;x<=s.x1;x++)ids[next[y*stride+x]++]=calibrated?j:s.star;
        }
        return true;
    }
#else
    ;
#endif
    inline V render(const Sky& sky,V d,F cone,const Detector& camera,int x,int y)const{
        const int address=(x-box.left)/lanes+((y-box.top)/rows)*stride;
        const uint32_t first=offsets[address],last=offsets[address+1];
        if(first==last)return V(0);
        if(!calibrated)return sky.points(d,cone,ids.data()+first,ids.data()+last,&camera);
        constexpr float a2=.00145f*.00145f;
        V sum(0);
        for(uint32_t j=first;j<last;++j){
            const auto& star=response[ids[j]];
            const V dif=d-V(star.direction);
            const F chord2=dot(dif,dif);
            if(!any(chord2<F(star.test))&&!star.reaches(x,y))continue;
            const F core=star.row(x,y);
            const F wing=star.wing*smooth(1,.75f,chord2*star.inverse)/sq(a2+chord2);
            sum=sum+V(star.energy)*(.985f*core+.015f*wing);
        }
        return sum;
    }
};

struct StarStrip {
    StarRaster::Window region;
    const Camera& source;
    int chart;
    bool pending;
    const StarRaster* data=nullptr;
    static bool enabled(){
        static const bool on=[](){
            const char* p="1";
            return p&&p[0]=='1'&&p[1]==0;
        }();
        return on;
    }
    StarStrip(const Camera& c,int left,int right,int y0,int y1):
        region{left,right,y0,y1,c.w,c.h},source(c),chart(ephemeris::body()),
        pending(enabled()&&ephemeris::travelling()&&ephemeris::enabled()){}
    // No setup cost on strips whose sky is wholly occluded. Only
    // storage is reused across calls, never pixels, poses or radiance.
    __attribute__((noinline)) void prepare(const Detector& detector){
        pending=false;
        static const SphereGroups groups(field());
        static thread_local StarRaster raster;
        if(raster.build(groups,detector,region,&source,chart))data=&raster;
    }
    inline const StarRaster* get(const Detector& detector){
        if(pending)prepare(detector);
        return data;
    }
};
}
