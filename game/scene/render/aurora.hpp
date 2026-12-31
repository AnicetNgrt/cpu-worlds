#pragma once
#include "parts.hpp"
#include "ephemeris.hpp"
#include "crew-pieces.hpp"
#include <mutex>
// Exact line integrals of overlapping ion emission volumes. Each
// scattering column resolves a radial coordinate, a magnetic meridian,
// and the eastward tangent of the current sheet. The lower and upper
// layers are projected separately along dipole field lines.
namespace peri::aurora {
struct Curtains {
    using D=geo::shadeworld::D;
    static constexpr double R=11.00741,latitude=.91636273,arc=.400349033;
    static constexpr auto ring=atmosphere::oval;
    static constexpr int W=ring.w;
    static constexpr int tx=32,ty=16;
    static constexpr double pi=3.141592653589793;
    static D point(Vec v){return {v.x,v.y,v.z};}
    static const D& axis(){
        static const D n=D{-.339191011,-.80499817,-.486751895}.unit();
        return n;
    }
    struct Coil {D horizontal,east;};
    struct Meridian {
        double x[W],y[W];
        Meridian(){
            for(int i=0;i<W;i++){
                double p=i*(2*pi/W);
                x[i]=std::cos(p);
                y[i]=std::sin(p);
            }
        }
    };
    struct Cloud {
        Vec center,s,e,h,color;
        float min,max;
        int left,right,top,bottom;
    };
    struct Column {float x,w,v,g,r,b,energy,drift,gate;};
    static Column sample(const uint32_t* p){
        auto a=*p,b=p[ring.plane()],c=p[2*ring.plane()];
        constexpr float u=1.f/255.f;
        auto sq=[](float v){return v*v;};
        return {float(a&65535)*(1.024f/65535.f)-.512f,float((a>>16)&255)*(.024f*u),
                (float(a>>24)*u-.5f)*.0012f,
                64.f*sq(float(b&255)*u),64.f*sq(float((b>>8)&255)*u),48.f*sq(float((b>>16)&255)*u),
                float(b>>24)*(16.f*u),(float((c>>16)&255)*u-.5f)*2.5f,float(c>>24)*u};
    }
    static Column column(int index,float t){
        const auto& f=atmosphere::fields[0];
        auto b=sample(f.current.data()+index);
        if(t>=1.f)return b;
        auto a=sample(f.past.data()+index);
        float w=t*t*(3-2*t);
        float x=a.x+(b.x-a.x)*w+t*(1-t)*256.f*((1-t)*a.v-t*b.v);
        auto blend=[&](float a,float b){return a+(b-a)*t;};
        return {x,blend(a.w,b.w),blend(a.v,b.v),blend(a.g,b.g),blend(a.r,b.r),
                blend(a.b,b.b),blend(a.energy,b.energy),blend(a.drift,b.drift),blend(a.gate,b.gate)};
    }
    Camera view{};
    uint32_t generation=0;
    float alpha=0;
    D eye,right,up,front;
    std::once_flag prepared;
    int stride=0;
    std::vector<std::vector<unsigned>> bins;
    std::vector<Cloud> cells;
    double footprint=0;
    float dark=0;      // how much of the view no sun lights. Sunlit snow is many thousand times brighter than an aurora, and an eye or a camera that holds it sees none
    // One run of columns of one ring, made by one thread.
    struct Lean {double drift,start,finish;};
    struct Part {std::vector<Cloud> cells;std::vector<Lean> lean;};
    static constexpr int run=64,runs=(W+run-1)/run;
    std::vector<Part> parts;
    D noon,dawn,toSun;
    pieces::Crew crew;
    void add(Part& part,const Coil& site,D pole,float offset,float height,float width,
             float sigma,float length,float slope,Vec source){
        double r=R+height;
        double m=latitude-offset*(arc/R);
        double sine=std::sqrt((1-m*m)*r/R),cosine=std::sqrt(1-sine*sine);
        D vertical=pole*cosine+site.horizontal*sine;
        D center=vertical*r-eye;
        D across=site.horizontal*cosine-pole*sine;
        D east=site.east;
        double beam=std::sqrt(center.scalar(center));
        double circle=beam*footprint;
        auto expand=[&](double v){return std::sqrt(v*v+circle*circle);};
        // The separable camera cone broadens the optical volume
        // before projection. Preserve integrated power in three axes.
        double l=expand(length),w=expand(width),h=expand(sigma);
        double bend=sine/(2*cosine);
        D ax=(east+across*slope)*l,ay=across*w,az=(vertical+across*bend)*h;
        double support=std::sqrt(ax.scalar(ax)+ay.scalar(ay)+az.scalar(az));
        double z=center.scalar(front);
        if(z+support<=0)return;
        // A witness sphere below the lowest possible ice surface.
        // Test a conservative enclosing ball on the chord from the eye.
        double q=-eye.scalar(center)/(center.scalar(center)+1.e-24);
        if(q>0&&q<1){
            D p=eye+center*q;
            double bound=10.946-q*support;
            if(p.scalar(p)<bound*bound)return;
        }
        auto transform=[&](D d){return D{d.scalar(ax),d.scalar(ay),d.scalar(az)};};
        D f=transform(front);
        double A=z*z-f.scalar(f),scale=.5*view.h/view.tanHalf;
        auto limits=[&](D direction,int count,int& low,int& high){
            double x=direction.scalar(center);
            D u=transform(direction);
            double edge=.5*count/scale;
            low=0;high=count;
            if(z<=0||A<=1.e-11){
                D a=u-f*edge,b=u+f*edge;
                if(x-z*edge>std::sqrt(a.scalar(a))||-x-z*edge>std::sqrt(b.scalar(b)))return false;
                return true;
            }
            // Tangent planes in the dual quadric of this ellipsoid.
            double m=x*z-u.scalar(f);
            double root=std::sqrt(std::max(0.,m*m-A*(x*x-u.scalar(u))));
            double y0=.5*count+scale*(m-root)/A-1;
            double y1=.5*count+scale*(m+root)/A+2;
            if(y1<=0||y0>=count)return false;
            low=int(std::max(0.,y0));high=int(std::min(double(count),y1));
            return low<high;
        };
        int left,end,top,bottom;
        if(!limits(right,view.w,left,end)||!limits(up*(-1),view.h,top,bottom))return;
        double mass=(length/l)*(width/w)*(sigma/h);
        // Scaled inverse basis of the ellipsoid. One coordinate is a
        // sheared coordinate, so this also represents a bent curtain.
        D along=east*(1/l),normal=(across-east*slope-vertical*bend)*(1/w),dv=vertical*(1/h);
        part.cells.push_back({center.single(),along.single(),normal.single(),dv.single(),
                         (point(source)*mass).single(),float(beam-support)-.00002f,float(beam+support)+.00002f,
                         left,end,top,bottom});
        // A projected sheet near the eye can span many almost empty
        // tiles along a diagonal. A second pair of tangent planes
        // bounds x-m*y over each tile row in the same dual quadric.
        double drift=0,start=0,finish=0;
        if((end-left)*(bottom-top)>4096&&A>1.e-10&&z>0){
            double line=az.scalar(front);
            double dx=az.scalar(right)*z-line*center.scalar(right);
            double dy=-az.scalar(up)*z+line*center.scalar(up);
            if(std::abs(dy)>std::abs(dx)*.11&&std::abs(dx)>std::abs(dy)*.076){
                drift=std::clamp(dx/dy,-7.,7.);
                int size=view.w+int(std::ceil(std::abs(drift)*view.h))+8;
                int low,high;
                if(limits(right+up*drift,size,low,high)){
                    double bias=.5*(view.w-size-drift*view.h);
                    start=low+bias-1.6;
                    finish=high+bias+1.6;
                }else drift=0;
            }
        }
        part.lean.push_back({drift,start,finish});
    }
    void sort(const Cloud& q,const Lean& way,unsigned id){
        const double drift=way.drift,start=way.start,finish=way.finish;
        const int left=q.left,end=q.right,top=q.top,bottom=q.bottom;
        for(int y=top/ty;y<=(bottom-1)/ty;y++){
            int u=left,v=end;
            if(drift!=0){
                double a=(y*ty)*drift,b=((y+1)*ty)*drift;
                u=std::max(u,int(std::floor(start+std::min(a,b))));
                v=std::min(v,int(std::ceil(finish+std::max(a,b))));
            }
            if(v>u)for(int i=u/tx;i<=(v-1)/tx;i++)bins[y*stride+i].push_back(id);
        }
    }
    static float lerp(float a,float b,float t){return a+(b-a)*t;}
    static float span(float a){float w=std::clamp(a,0.f,1.f);return w*w*(3-2*w);}
    struct Flow {
        float a,b,left,right;
        unsigned index;
        explicit Flow(float time){
            constexpr float life=6.291f;
            int k=int(std::floor(double(time)/life));
            index=unsigned(k);
            a=float(double(time)-double(k)*life);
            b=a-life;
            float w=span(a/life)*1.570796327f;
            left=std::cos(w);
            right=std::sin(w);
        }
        static float field(float position,unsigned seed,int frequency){
            int i=int(std::floor(position));
            auto tap=[&](int n){
                uint32_t v=unsigned(n)&(frequency*W-1);
                v=v*0x781a49b3u+seed*0xac83ad51u;
                v=(v^(v>>16))*0x7feb352du;
                v=(v^(v>>15))*0x846ca68bu;
                return float(int32_t(v^(v>>16)))*4.65661287e-10f;
            };
            return lerp(tap(i),tap(i+1),span(position-i));
        }
        float wave(float sector,float drift,int frequency,int row)const{
            float speed=drift*(frequency*.451f);
            unsigned salt=index+unsigned(row)*0x91c12eb1u;
            return left*field(sector*frequency-a*speed,salt,frequency)+
                   right*field(sector*frequency-b*speed,salt+1u,frequency);
        }
    };
    static double solarDate(const Camera& c){
        const auto clock=ephemeris::solarFrame(c);
        return clock.rate==1.&&clock.offset==0.?double(c.time):clock.date(c.preciseTime());
    }
    static const Meridian& meridian(){static const Meridian basis;return basis;}
    void begin(){
        if(view.nearBody==4)eye={view.nearEye[0],view.nearEye[1],view.nearEye[2]};
        else eye=point(view.pos)-point(world[4].pos);
        front=point(view.forward);up=point(view.up);right=point(view.right);
        stride=(view.w+tx-1)/tx;
        bins.resize(stride*((view.h+ty-1)/ty));
        footprint=view.tanHalf*2.081/view.h;
        // The electrojet is indexed by magnetic local time. Rebuild
        // noon in body coordinates for this observation. Only angular
        // weights are invariant between workers and exposure times.
        (void)meridian();
        D sun=geo::shadeworld::solar;
        if(ephemeris::enabled()){
            const auto v=ephemeris::atSolar(4,solarDate(view)).key;
            sun={v.x,v.y,v.z};
        }
        dawn=axis().cross(sun).unit();
        noon=dawn.cross(axis());
        toSun=sun;
        const double far=std::sqrt(eye.scalar(eye)),low=std::min(1.,R/far),wide=.12+.88*std::sqrt(1-low*low);      // from the ground the sun's height decides, from far away the part of the disc in daylight
        dark=1-span(float((eye.scalar(sun)/far+wide)/(2*wide)));dark*=dark;dark*=dark;
        parts.clear();parts.resize(size_t(6*runs));
    }
    // The columns of one run, in their order.
    void construct(int piece){
        if(dark<.002f)return;
        const Meridian& basis=meridian();
        const D sun=toSun,east=dawn;
        Part& part=parts[size_t(piece)];
        constexpr double ds=2*pi*R*arc/W;
        double distance=std::sqrt(eye.scalar(eye));
        D companion=axis();
        Flow field(view.time);
        {
            const int j=piece/runs,first=piece%runs*run,stop=std::min(W,first+run);
            D pole=companion*(j<3?1.:-1.);
            int row=ring.offset+j*ring.stride();
            if(eye.scalar(pole)<-1.6&&distance<12.5)return;
            Column last=column(row+(first?first:W)-1,alpha);
            Column here=column(row+first,alpha);
            for(int i=first;i<stop;i++){
                auto next=column(row+i+1,alpha);
                auto q=here;
                float gradient=float((next.x-last.x)/(2*ds));
                here=next;last=q;
                const Coil site{noon*basis.x[i]+east*basis.y[i],east*basis.x[i]-noon*basis.y[i]};
                double m=latitude-q.x*(arc/R);
                double l=std::sqrt(1-m*m);
                D level=pole*m+site.horizontal*l;
                D base=level*(R+.153)-eye;
                double z=base.scalar(front);
                double dx=std::abs(base.scalar(right)),dy=std::abs(base.scalar(up));
                double horizontal=view.tanHalf*view.w/view.h;
                if(z<-.364||dx>horizontal*z+1.24||dy>view.tanHalf*z+.66)continue;
                double range2=base.scalar(base);
                double t=-eye.scalar(base)/(range2+1.e-24);
                if(t>0&&t<1){
                    D p=eye+base*t;
                    double bound=10.946-t*.423;
                    if(p.scalar(p)<bound*bound)continue;
                }
                double beam=std::sqrt(range2);
                float close=span(float((.00371-beam*footprint)*362.31));
                float activity=field.wave(float(i),q.drift,1,j);
                float x=q.x+q.w*(.341f*activity);
                float exposure=dark*(.139f+1.336f*span(float((.49-level.scalar(sun))/.648)));
                float shift=.128f-.00157f*q.energy+.00381f*activity;
                float s=q.g*exposure,r=q.r*exposure,b=q.b*exposure;
                Vec green{.018f*s+.137f*b,s,.221f*s+.394f*b};
                Vec red{.067f*r,.0037f*r,.078f*r};
                float gain=(.46f+.09f*close)*(.763f+.443f*span(.57f+.6f*activity));
                green=(point(green)*gain).single();
                add(part,site,pole,x,shift,q.w*1.871f,.073f,float(ds*2.261),gradient,green);
                add(part,site,pole,x,.219f-.00233f*q.energy,q.w*3.94f,.121f,float(ds*2.47),gradient,red);
                // Most of the oval's light is no arc: electrons that waves shake out of the whole belt make a soft glow some hundreds of km wide, and the arcs stand in it.
                if(i%4==0){
                    const float wide=.145f+.35f*q.w,much=3.4f*q.w*1.871f/wide;
                    add(part,site,pole,q.x,.131f,wide,.034f,float(ds*4*2.261),gradient,(point(green)*(.62*much)).single());
                    add(part,site,pole,q.x,.224f,wide*1.25f,.085f,float(ds*4*2.261),gradient,(point(red)*much).single());
                }
                if(close<=0)continue;
                constexpr int count=4;
                // The solver carries the cell-integrated energy. Resolve
                // the bright precipitating filaments as a moving subgrid
                // of narrow folded columns on the same field lines.
                for(int n=0;n<count;n++){
                    float a=float(n)/count;
                    float coord=float(i)+a;
                    float drift=lerp(q.drift,next.drift,a);
                    float v=field.wave(coord,drift,2,j+9);
                    float knot=field.wave(coord,drift,8,j+47);
                    float w0=field.wave(coord,drift,1,j);
                    float width=lerp(q.w,next.w,a);
                    float fold=.513f*w0+.431f*v+.158f*knot;
                    float path=lerp(q.x,next.x,a)+width*fold;
                    float energy=lerp(q.energy,next.energy,a);
                    float incident=span(.43f+.41f*v+.537f*knot+.287f*lerp(q.gate,next.gate,a));
                    float intensity=exposure*close*(.247f+4.71f*incident*incident);
                    float fg=lerp(q.g,next.g,a)*intensity;
                    float fb=lerp(q.b,next.b,a)*intensity;
                    float pale=.74f+.74f*incident;
                    Vec color{.043f*fg+.548f*fb,fg,.218f*fg+.877f*fb};
                    int coilIndex=(i+1)&(W-1);
                    const Coil other{noon*basis.x[coilIndex]+east*basis.y[coilIndex],east*basis.x[coilIndex]-noon*basis.y[coilIndex]};
                    Coil coil{site.horizontal*(1-a)+other.horizontal*a,site.east*(1-a)+other.east*a};
                    float baseHeight=.1221f-.00193f*energy+.0053f*v;
                    add(part,coil,pole,path,baseHeight,width*.468f,.0497f*pale,float(ds*1.863/count),gradient,color);
                }
            }
        }
    }
    // All runs behind each other: the numbers and the lists of one thread.
    void join(){
        size_t all=0;for(const Part& p:parts)all+=p.cells.size();
        cells.reserve(all);
        for(const Part& p:parts)for(size_t i=0;i<p.cells.size();i++){
            sort(p.cells[i],p.lean[i],unsigned(cells.size()));
            cells.push_back(p.cells[i]);
        }
        parts.clear();parts.shrink_to_fit();
    }
    bool same(const Camera& c,uint32_t version,float t)const{
        auto equal=[](Vec a,Vec b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
        return version==generation&&alpha==t&&view.w==c.w&&view.h==c.h&&view.time==c.time&&view.tanHalf==c.tanHalf&&
            (!ephemeris::enabled()||solarDate(view)==solarDate(c))&&
               equal(view.pos,c.pos)&&equal(view.up,c.up)&&equal(view.right,c.right)&&equal(view.forward,c.forward)&&
               view.nearBody==c.nearBody&&(!std::memcmp(view.nearEye,c.nearEye,sizeof(c.nearEye)));
    }
    IN_LOFT static std::shared_ptr<const Curtains> get(const Camera& c)
#ifdef PART_LOFT
    {
        const auto& f=atmosphere::fields[0];
        if(!f.valid()||f.current.size()<atmosphere::boreal)return nullptr;
        float t=f.past.size()>=atmosphere::boreal?f.fraction(c.time):1;
        struct Slot{std::shared_ptr<Curtains> p;uint64_t used=0;};
        static Slot slots[8];
        static std::mutex guard;
        static uint64_t clock=0;
        std::shared_ptr<Curtains> p;
        {
            std::lock_guard<std::mutex> hold(guard);
            Slot* next=slots;
            for(auto& slot:slots){
                if(slot.p&&slot.p->same(c,f.active,t)&&!slot.p->crew.failed()){next=&slot;break;}
                if(slot.used<next->used)next=&slot;
            }
            if(!next->p||!next->p->same(c,f.active,t)||next->p->crew.failed()){
                next->p=std::make_shared<Curtains>();
                next->p->view=c;next->p->generation=f.active;next->p->alpha=t;
            }
            next->used=++clock;
            p=next->p;
        }
        std::call_once(p->prepared,[&]{p->begin();});
        p->crew.run(6*runs,[&](int i){p->construct(i);},[&]{p->join();});
        return p;
    }
#else
    ;
#endif
    static F integral(F z){
        F x=hi(-1,lo(1,z)),q=sq(x);
        return x*(1+q*(-4.f/3+q*(6.f/5+q*(-4.f/7+q*(1.f/9)))));
    }
    static V illuminate(V color,V extra){
        return sel(maxComp(extra)>0,spectral::root(color*color+extra),color);
    }
    IN_LOFT V draw(int x,int y,V d,F depth,V& color)const
#ifdef PART_LOFT
    {
        const auto& idx=bins[(y/ty)*stride+x/tx];
        if(idx.empty())return V(0);
        V foreground(0),distant(0);
        F transition=-dot(V(eye.single()),d);
        for(unsigned id:idx){
            const auto& p=cells[id];
            if(p.left>=x+int(sizeof(F)/4)||x>=p.right||y<p.top||y>=p.bottom)continue;
            if(!any(depth>p.min))continue;
            V a(p.s),b(p.e),h(p.h),c(p.center);
            F base=dot(c,d);
            V q=d*base-c;
            V v(dot(a,d),dot(b,d),dot(h,d));
            V m(dot(a,q),dot(b,q),dot(h,q));
            F inv=1/dot(v,v);
            F s=-dot(v,m)*inv;
            V o=m+v*s;
            F r=hi(0,1-dot(o,o));
            if(!any(r>0))continue;
            F center=base+s;
            F half=sqrtF(r*inv);
            F weight=pow4(r)*half;
            // Many filaments lie wholly on one side of the atmosphere.
            // Avoid all three polynomial evaluations on complete chords.
            if(p.min>1.e-6f&&all(depth>p.max)){
                F value=weight*(integral(1.f)-integral(-1.f));
                if(all(transition>p.max)){
                    foreground=foreground+V(p.color)*value;
                    continue;
                }
                if(all(transition<p.min)){
                    distant=distant+V(p.color)*value;
                    continue;
                }
            }
            F reciprocal=1/hi(1.e-9f,half);
            F start=integral(-center*reciprocal);
            F end=integral((depth-center)*reciprocal);
            F split=integral((transition-center)*reciprocal);
            F front=hi(0,lo(end,split)-start);
            F back=hi(0,end-hi(split,start));
            foreground=foreground+V(p.color)*(weight*front);
            distant=distant+V(p.color)*(weight*back);
        }
        color=illuminate(color,distant);
        return foreground;
    }
#else
    ;
#endif
};
}
