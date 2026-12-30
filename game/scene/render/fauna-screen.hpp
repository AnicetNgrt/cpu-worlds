#pragma once
#include "fauna-shapes.hpp"
#include <cstring>

namespace peri::fauna {
struct Bounds {
    int l=0,r=0,t=0,b=0;
    bool empty()const{return l>=r||t>=b;}
    bool meets(Bounds other)const{
        return !empty()&&other.l<r&&l<other.r&&other.t<b&&t<other.b;
    }
    void unite(Bounds a){
        if(a.empty())return;
        if(empty()){*this=a;return;}
        l=std::min(l,a.l);r=std::max(r,a.r);
        t=std::min(t,a.t);b=std::max(b,a.b);
    }
    bool packet(int x,int y)const{
        return x<r&&x+int(sizeof(F)/sizeof(float))>l&&t<=y&&y<b;
    }
};
struct Lens {
    D eye,right,up,forward,pole;
    int w,h;
    bool soil;
    double focal,altitude;
    D aperture[5];
    Bounds parcel;
    explicit Lens(const Camera& c){
        // Natural beds with a separate atmospheric diffuse component.
        soil=c.nearBody==0||c.nearBody==3||c.nearBody==4;
        eye={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
        pole=eye.unit();
        right=wide(c.right);up=wide(c.up);forward=wide(c.forward);
        w=c.w;h=c.h;focal=.5*h/c.tanHalf;
        altitude=eye.length()-radial[c.nearBody];
        window(0,w,0,h);
    }
    // Clip only the world survey and the construction of whole actors.
    // Every arm, whisker, wake, shadow caster and shadow ray for a
    // participating actor is still evaluated in its original frame.
    void window(int left,int rightEdge,int top,int bottom){
        parcel={left,rightEdge,top,bottom};
        aperture[0]=forward;
        aperture[1]=(forward*((.5*w-left+6.)/focal)+right).unit();
        aperture[2]=(forward*((rightEdge-.5*w+6.)/focal)-right).unit();
        aperture[3]=(forward*((bottom-.5*h+6.)/focal)+up).unit();
        aperture[4]=(forward*((.5*h-top+6.)/focal)-up).unit();
    }
    // Clip a vertical survey column against the five inside half spaces
    // before constructing its ground, climate and all future footsteps.
    // A passing column is always solved in full. An animal's position
    // never depends on which columns are needed by the viewer.
    bool possible(const Address& cell,double fade,D sun,D other={})const{
        const D n=cell.up;
        D q=n*n.dp(eye)-eye;
        const bool land=cell.cell.layer==0;
        const int id=cell.cell.body;
        double radius,shadow=0;
        if(land){
            // A swimming school ranges farther than a walking group.
            radius=id==0?26.:std::max(9.4,.198*cell.pitch);
            if(n.dp(sun)>.002||n.dp(other)>.002)shadow=7.*1.41*1.35;
        }else if(id==1)radius=.189*cell.pitch+2.254*64.;
        else radius=.167*cell.pitch+(id==3?26.4:6.46*2.83);
        const double gap=std::max(0.,q.length()-radius);
        if(gap>fade)return false;
        const double vertical=std::sqrt(std::max(0.,fade*fade-gap*gap));
        double lo=-vertical,hi=vertical;
        for(D plane:aperture){
            const double cos=n.dp(plane);
            // Shadows may start just outside the image. Include swept
            // support in the opposite direction from the key star.
            const double margin=(land?4.3:0.)+shadow*std::max({0.,-sun.dp(plane),-other.dp(plane)});
            const double distance=q.dp(plane)+radius+margin;
            if(cos>1.e-10)lo=std::max(lo,-distance/cos);
            else if(cos<-1.e-10)hi=std::min(hi,-distance/cos);
            else if(distance<-.002)return false;
            if(lo>hi)return false;
        }
        return true;
    }
    Bounds screen(D p,double ex,double ey,double ez)const{
        double depth=p.dp(forward),near=depth-ez;
        if(depth+ez<.002)return {};
        double x=p.dp(right),y=-p.dp(up);
        double slope=(depth+ez)*.5/focal;
        if(std::abs(x)>slope*(w+8)+ex||std::abs(y)>slope*(h+8)+ey)return {};
        if(near<.002)return {0,w,0,h};
        double a=x*focal/depth,b=y*focal/depth;
        double rx=(ex*focal+std::abs(a)*ez)/near+2.,ry=(ey*focal+std::abs(b)*ez)/near+2.;
        auto clip=[](double n,int bound){return int(std::clamp(n,0.,double(bound)));};
        return {clip(.5*w+a-rx,w),clip(.5*w+a+rx+1,w),clip(.5*h+b-ry,h),clip(.5*h+b+ry+1,h)};
    }
    Bounds sphere(D p,double r)const{return screen(p,r,r,r);}
    Bounds ellipsoid(D p,Basis axes,D radius)const{
        auto extent=[&](D n){
            D q{axes.u.dp(n)*radius.x,axes.v.dp(n)*radius.y,axes.w.dp(n)*radius.z};
            return q.length();
        };
        return screen(p,extent(right),extent(up),extent(forward));
    }
};
#include "fauna-breach.hpp"
#include "fauna-spray.hpp"
// Each shape is stored in double-subtracted eye space. Transforming the
// ray at the closest point avoids t*t minus |origin|^2 cancellation at
// long range, even for a pupil only a few millimetres across.
struct Part {
    Vec center,u,v,w,color;
    float radius,invWide,blend;
    Bounds clip;
    Tissue mat;
    Envelope hull;
    float nap=0.f;
    uint32_t flex=0;
    V local(V p)const{return {dot(p,V(u)),dot(p,V(v)),dot(p,V(w))};}
    V gradient(V p)const{return V(u)*p.x+V(v)*p.y+V(w)*p.z;}
    struct Sample {
        F near,area;
        V normal,point;
    };
    // At a contour the central ray can miss the compact hide but strike
    // the outer layer of guard hairs. Filter two lengths of growth on
    // the same moving chart. At more than a pixel per tuft the resolved
    // shell converges on the original integrated coat.
    F coatArea(F base,F margin,F width,V at)const{
        if(!(nap>0.f))return base;
        auto edge=(width<nap)&(absF(margin)<nap+width);
        if(!any(edge))return base;
        V q=sel(edge,at,V(0));
        float rise=1.f/(1.f+hull.half);
        V chart(q.x*rise,q.y+.12f*q.z,q.z-.22f*q.y);
        F patch=noise(chart*V(14,32,28));
        F w=smooth(nap,.13f*nap,width);
        F t=smooth(.41f*nap,.04f*nap,width);
        F locks=noise(chart*V(37,111,126)+V(.84f,.446f,.324f)*patch);
        F variation=(.397f*patch+.105f)*w+.422f*locks*t;
        F film=hi(width,.061f*nap*(.46f+.66f*w));
        F soft=sat(.5f+(margin+variation*nap)/film);
        return sel(edge,soft,base);
    }
    template<class M> __attribute__((noinline))
    void muscle(V p,V q,F pivot,F upper,F pixel,M active,Sample& dst,F lower)const{
        Envelope::Beam beam(hull,p,q);
        V edge=gradient(beam.closestPoint());
        F width=hi(.00001f,pixel*hi(.001f,pivot+beam.base+beam.u*beam.projection));
        F scaled=hi(1.e-6f,hi(len(edge),beam.radial*invWide)*width);
        F area=sat(.5f-beam.gap*(.5f/scaled))*sat((2.f*beam.radial)/hi(.000001f,width*invWide));
        if(nap>0.f)area=coatArea(area,-.5f*beam.gap*(width/scaled),width,
                     beam.closestPoint()+V(beam.u,0,0));
        auto alive=active&(area>.00003f);
        if(!any(alive))return;
        F offset=beam.root<false>();
        auto inside=alive&(pivot+offset<lower);
        if(any(inside))offset=sel(inside,beam.root<true>(),offset);
        F near=pivot+offset;
        V limb;
        F r;
        hull.field(p+q*offset,limb,r);
        V n=gradient(limb);
        dst.near=near;
        dst.normal=n*(1.f/sqrtF(hi(1.e-14f,dot(n,n))));
        dst.point=limb*(1.f/hi(.00001f,r));
        dst.point.x=(p.x+q.x*offset)*(1.f/(1.f+hull.half));
        dst.area=mask(area,alive&(near>lower)&(near<upper));
    }
    // Rays under a wave have their own start and direction. An optical
    // ray's virtual origin is offset so that its parameter continues to
    // report the full path length from the eye for filtering.
    template<bool water=false>
    void intersect(V d,F pixel,F upper,Sample& dst,V offset=V(0),F lower=F(.002f))const{
        V relative=water?V(center)-offset:V(center);
        F depth=dot(relative,d);
        auto alive=(depth+radius>lower)&(depth-radius<upper);
        if(!any(alive))return;
        V q=local(d);
        F a=dot(q,q),inv=1.f/hi(1.e-14f,a);
        V p=local(d*depth-relative);
        if(hull.half>0.f){muscle(p,q,depth,upper,pixel,alive,dst,lower);return;}
        F adjust=-dot(p,q)*inv;
        V closest=p+q*adjust;
        F dist=dot(closest,closest);
        V gradientAtEdge=gradient(closest);
        F cone=hi(.00001f,pixel*hi(.001f,depth+adjust));
        F edge=hi(.00001f,cone*hi(invWide,sqrtF(dot(gradientAtEdge,gradientAtEdge))));
        // The chord through a conic goes to zero at its silhouette.
        // Fall back to an area estimate below one sample in diameter.
        F proximity=len(d*(depth+adjust)-relative);
        F weight=sat(.5f+(1.f-dist)*(.5f/edge))*sat((2.f*radius)/cone)*
                 sat(.5f+(radius-proximity)/cone);
        if(nap>0.f)weight=coatArea(weight,.5f*(1.f-dist)*(cone/edge),cone,closest);
        auto test=alive&(weight>.00003f);
        if(!any(test))return;
        F reach=sqrtF((1.f-dist)*inv);
        F centerDepth=depth+adjust;
        F delta=sel(centerDepth-reach>lower,-reach,reach);
        F near=centerDepth+delta;
        V localPoint=closest+q*delta;
        V n=gradient(localPoint);
        dst.near=near;
        dst.normal=n*(1.f/sqrtF(hi(1.e-14f,dot(n,n))));
        dst.area=mask(weight,test&(near>lower)&(near<upper));
        dst.point=localPoint;
    }
    F cast(V from,V ray,F width,F bias)const{
        V to=V(center)-from;
        F along=dot(to,ray);
        V perpendicular=to-ray*along;
        F limb=radius+width+.0055f*hi(0.f,along);
        auto test=(along+radius>bias)&(dot(perpendicular,perpendicular)<sq(limb));
        if(!any(test))return 0;
        V orig=local(ray*along-to),dir=local(ray);
        if(hull.half>0.f){
            Envelope::Beam beam(hull,orig,dir);
            F t=along+beam.base+beam.u*beam.projection;
            F edge=hi(.0001f,hi(beam.radial*invWide,len(gradient(beam.closestPoint())))*
                               (width+.0055f*hi(0.f,t)));
            F last=t+sqrtF(hi(0.f,-beam.gap*beam.invQ));
            return mask(sat(.5f-beam.gap*(.5f/edge)),test&(last>bias));
        }
        F inv=1.f/hi(1.e-12f,dot(dir,dir));
        F t=-dot(orig,dir)*inv;
        V close=orig+dir*t;
        F d2=dot(close,close);
        V g=gradient(close);
        F edge=hi(.0001f,hi(invWide,len(g))*(width+.0055f*hi(0.f,along+t)));
        F last=along+t+sqrtF(inv*(1.f-d2));
        return mask(sat(.5f+(1.f-d2)*(.5f/edge)),test&(last>bias));
    }
};
// Conservatively enclose all caster spheres in the plane normal
// to the incident beam. For an offset q from the subject, the angular
// spread splits by max(0,z+qz) <= max(0,z)+max(0,qz). The first term
// follows the receiver. The second can be folded into each bound once.
struct SolarFrame {
    Vec east,north,beam;
    explicit SolarFrame(D key):beam(key.f32()){
        const auto basis=Basis::tangent(key.unit(),0.);
        east=basis.u.f32();north=basis.w.f32();
    }
    bool aligned(V direction)const{
        V dv=direction-V(beam);
        return !any((absF(dv.x)>0.f)|(absF(dv.y)>0.f)|(absF(dv.z)>0.f));
    }
};
struct SolarBounds {
    float x=0,y=0,w=0,h=0;
    void fit(const SolarFrame& chart,Vec root,const Part* parts,int begin,int end){
        double xl=1.e9,xr=-1.e9,yl=1.e9,yr=-1.e9;
        for(int i=begin;i<end;i++){
            D here=wide(parts[i].center)-wide(root);
            double f=parts[i].radius+.0055*std::max(0.,here.dp(wide(chart.beam)));
            double u=here.dp(wide(chart.east)),v=here.dp(wide(chart.north));
            xl=std::min(xl,u-f);xr=std::max(xr,u+f);
            yl=std::min(yl,v-f);yr=std::max(yr,v+f);
        }
        double pad=.000014+.00000191*wide(root).length();
        x=float(.5*(xl+xr));y=float(.5*(yl+yr));
        w=float(.5*(xr-xl)+pad);h=float(.5*(yr-yl)+pad);
    }
};
struct SolarQuery {
    F x,y,r;
    SolarQuery(const SolarFrame& chart,V from,F along,F width){
        x=dot(from,V(chart.east));y=dot(from,V(chart.north));
        r=width+.0055f*hi(0.f,along);
    }
    bool possible(const SolarBounds& q)const{
        return any((absF(x-q.x)<q.w+r)&(absF(y-q.y)<q.h+r));
    }
};
// A branch encloses several adjacent anatomical pieces. Keep exact
// primitive order for translucent edges and tangent accumulation.
struct Branch {
    Bounds clip;
    Vec center;
    SolarBounds umbra;
    float reach=0.f,growth=0.f;
    int first,last;
    Branch(const Part* pieces,int begin,int end):first(begin),last(end){
        D c{};
        for(int i=first;i<last;i++)c=c+wide(pieces[i].center);
        center=(c*(1./double(last-first))).f32();
        for(int i=first;i<last;i++){
            auto& member=pieces[i];
            clip.unite(member.clip);
            float distance=float((wide(member.center)-wide(center)).length());
            reach=std::max(reach,distance+member.radius);
            if(member.blend>0.f)growth=std::max(growth,distance+member.radius+member.blend);
        }
        float margin=.00001f+.00000076f*float(wide(center).length());
        reach+=margin;
        if(growth>0.f)growth+=margin;
    }
    auto overlaps(V p,V d,F footprint,F bias)const{
        V to=V(center)-p;
        F along=dot(to,d);
        V cross=to-d*along;
        F radius=1.006f*reach+footprint+.0055f*hi(0.f,along);
        return (along+reach>bias)&(dot(cross,cross)<sq(radius));
    }
    bool casts(V p,V d,F footprint,F bias)const{
        return any(overlaps(p,d,footprint,bias));
    }
    bool touches(V p)const{
        V from=p-V(center);
        return growth>0.f&&any(dot(from,from)<growth*growth);
    }
};
// A sphere contained in a posed part hides a projected fraction
// cos(theta)*r²/d² of a diffuse hemisphere. At the receiver horizon
// the positive part is a lower bound for the clipped spherical cap.
struct Contact {
    Vec center;
    float radius2;
    F cover(V p,V normal,F spread,F present)const{
        V to=V(center)-p;
        F dist=hi(radius2,dot(to,to));
        if(!any(present*(dist+spread)<radius2))return present;
        F rise=dot(to,normal);
        F solid=radius2/(dist+spread);
        return hi(present,solid*sat(rise/sqrtF(dist)));
    }
};
struct ContactSet {
    Vec center;
    float reach2=0.f,largest2=0.f;
    int start=0,end=0;
    bool possible(V p,F spread,F present)const{
        // Every contained centre is within 'reach' of this pivot.
        // For each distance d to a ball, |pivot - p|² <= 2(d²+reach²).
        V v=V(center)-p;
        return any(present*(.5f*dot(v,v)-reach2+spread)<largest2);
    }
};
struct Subject {
    Vec center,axis,up,cross;
    Vec head,brow,crest,side;
    float radius,size,alpha,gene,young,freeboard=0,understory=0;
    int first,last,branches,stop,beginWake,endWake;
    int startContact=0,endContact=0;
    bool grounded,whiteCast=false,amberCast=false;
    Species kind;
    Bounds clip,shadow,swim;
    SolarBounds umbra;
    V local(V p)const{
        V o=p-V(center);
        return V(dot(o,V(axis)),dot(o,V(up)),dot(o,V(cross)))*(1.f/size);
    }
    V skull(V p)const{
        V d=p-V(head);
        return {dot(d,V(brow)),dot(d,V(crest)),dot(d,V(side))};
    }
};
struct Hit {
    V normal=V(0,1,0),tint=V(0),part=V(0),body=V(0);
    V axis=V(1,0,0),rim=V(0,0,1);
    F t=1.e7f,alpha=0.f,opacity=0.f,who=-1,material=0,invSize=1,mark=0;
    F family=0,young=0,understory=0;
    bool found=false;
    F index=-1.f,bond=0.f;
    template<bool water=false>
    void add(const Part::Sample& hit,const Part& p,const Subject& subject,int owner,int number,
             V d,const Flex* frames,V origin=V(0)){
        auto front=hit.near<t;
        auto solid=hit.area>.49999f;
        auto use=(hit.area>.00001f)&((front&(solid|(opacity<.5f)))|((opacity<.5f)&(hit.area>opacity)));
        F opacity2=hit.area*subject.alpha;
        alpha=hi(alpha,opacity2);
        if(!any(use))return;
        found=true;
        t=sel(use,hit.near,t);
        opacity=sel(use,hit.area,opacity);
        normal=sel(use,hit.normal,normal);
        tint=sel(use,V(p.color),tint);
        part=sel(use,hit.point,part);
        axis=sel(use,V(p.u)*(1.f/(1.f+p.hull.half)),axis);
        rim=sel(use,V(p.w),rim);
        family=sel(use,float(subject.kind),family);
        young=sel(use,subject.young,young);
        understory=sel(use,subject.understory,understory);
        V chart=subject.local(water?origin+d*hit.near:d*hit.near);
        if(p.mat==Tissue::cheek)chart=subject.skull(chart);
        if(p.flex){
            const auto& f=frames[p.flex-1];
            if(p.mat==Tissue::ribbon)
                chart=V(chart.x,f.c*chart.y-f.s*chart.z+f.du,f.s*chart.y+f.c*chart.z+f.dv);
            else chart=V(f.c*chart.x-f.s*chart.y+f.du,f.s*chart.x+f.c*chart.y+f.dv,chart.z);
        }
        body=sel(use,chart,body);
        material=sel(use,float(p.mat),material);
        invSize=sel(use,1.f/subject.size,invSize);
        mark=sel(use,subject.gene,mark);
        who=sel(use,float(owner),who);
        index=sel(use,float(number),index);
        bond=sel(use,p.blend,bond);
    }
};
struct Roll {
    // Most occupied packets contain one animal or one small family.
    // Keep their ordered indices directly in the packet, without
    // allocating a separate heap block for each projection cell.
    struct Members {
        static constexpr unsigned initial=4;
        std::unique_ptr<uint32_t[]> extra;
        uint32_t first[initial];
        unsigned count=0;
        const uint32_t* begin()const{return extra?extra.get():first;}
        const uint32_t* end()const{return begin()+count;}
        bool empty()const{return !count;}
        void push_back(uint32_t value){
            if(count<initial){first[count++]=value;return;}
            if(!(count&(count-1))){
                std::unique_ptr<uint32_t[]> more(new uint32_t[count*2]);
                std::copy_n(begin(),count,more.get());
                extra=std::move(more);
            }
            extra[count++]=value;
        }
    };
    struct Bin {
        Members members;
        int bead=-1,wake=-1,last=-1;
        bool basin=false,echo=false,air=false,casts=false;
    };
    struct Stream {int index,next;};
    static constexpr float visibleWater=11.f;
    bool school=false;
    std::vector<Part> parts;
    std::vector<Contact> contactBalls;
    std::vector<ContactSet> contactSets;
    std::vector<Flex> charts;
    std::vector<Branch> branches;
    std::vector<Subject> subjects;
    std::vector<Breach> waves;
    std::vector<Bead> drops;
    std::vector<Stream> streams,channels;
    std::vector<Bin> bins;
    static constexpr int binWidth=32,binHeight=12;
    int stride=0,base=0;
    Lens lens;
    D solar,companion;
    SolarFrame light;
    bool inhabited()const{return !subjects.empty();}
    const Bin& packet(int x,int y)const{return bins[(y/binHeight)*stride+x/binWidth-base];}
    explicit Roll(const Camera& c,D beam,D other={}):lens(c),solar(beam),companion(other),light(beam){}
    // Only the packet index is local. Pose, geometry, occlusion,
    // solar direction and the receiver halo retain full coordinates.
    void startIndex(){
        auto b=lens.parcel;
        int x0=b.l/binWidth,y0=b.t/binHeight;
        stride=(b.r+binWidth-1)/binWidth-x0;
        base=y0*stride+x0;
        bins.resize(stride*((b.b+binHeight-1)/binHeight-y0));
    }
    template<class Op> void visit(Bounds b,Op apply){
        const auto& port=lens.parcel;
        if(!b.meets(port))return;
        int left=std::max(b.l,port.l)/binWidth,right=(std::min(b.r,port.r)-1)/binWidth;
        int top=std::max(b.t,port.t)/binHeight,bottom=(std::min(b.b,port.b)-1)/binHeight;
        for(int y=top;y<=bottom;++y)
            for(int x=left;x<=right;++x)apply(bins[y*stride+x-base]);
    }
    void cover(uint64_t* occupied,int y)const{
        for(auto& actor:subjects){
            Bounds box=actor.clip;box.unite(actor.shadow);box.unite(actor.swim);
            if(y<box.t||y>=box.b)continue;
            int first=box.l>>4,last=(box.r-1)>>4;
            for(int j=first>>6;j<=(last>>6);j++){
                int a=std::max(0,first-j*64),b=std::min(63,last-j*64);
                occupied[j]|=(~uint64_t(0)<<a)&(~uint64_t(0)>>(63-b));
            }
        }
    }
    void add(const Home& home,const Pose& a,double alpha,int slot=0){
        const auto center=a.origin-lens.eye;
        const double s=a.size;
        const bool grounded=home.legs!=0;
        const double radius=(grounded?2.16:.977)*s;
        Bounds screen=lens.sphere(center,radius),shadow,swim;
        int wakeStart=int(waves.size()),dropStart=int(drops.size());
        if(a.kind==Species::tidal){
            // A refracted path can reach a swimmer even if the primary
            // ray and the image rectangle both miss its dry silhouette.
            swim=lens.sphere(center,radius+visibleWater+.02);
            for(int sign:{-1,1}){
                Breach crossing;
                if(crossing.solve(lens,home,a,slot,sign,alpha)){
                    swim.unite(crossing.clip);
                    waves.push_back(crossing);
                    Spray::form(crossing,lens,[&](const Bead& bead){
                        swim.unite(bead.clip);
                        drops.push_back(bead);
                    });
                }
            }
        }
        // The diffuse contact aperture belongs to the natural bed.
        // It is still present when neither star casts a beam.
        const bool contact=grounded&&lens.soil;
        if(contact)shadow.unite(screen);
        auto cast=[&](D beam){
            double length=std::min(7.,1.62/std::max(.014,beam.dp(home.axes.v)))*s;
            shadow.unite(lens.sphere(center,radius));
            for(int i=1;i<=3;i++)
                shadow.unite(lens.sphere(center-beam*(length*i/3.),radius));
        };
        const bool whiteCast=grounded&&solar.dp(home.axes.v)>.002;
        const bool amberCast=grounded&&companion.dp(home.axes.v)>.002;
        if(whiteCast)cast(solar);
        if(amberCast)cast(companion);
        if(!screen.meets(lens.parcel)&&!shadow.meets(lens.parcel)&&!swim.meets(lens.parcel)){
            waves.resize(wakeStart);drops.resize(dropStart);
            return;
        }
        Subject actor{};
        actor.beginWake=wakeStart;actor.endWake=int(waves.size());
        actor.center=center.f32();actor.grounded=grounded;
        actor.whiteCast=whiteCast;actor.amberCast=amberCast;
        actor.axis=a.axes.u.f32();actor.up=a.axes.v.f32();actor.cross=a.axes.w.f32();
        actor.radius=float(radius);actor.size=float(s);actor.alpha=float(alpha);
        actor.gene=float(a.genome.draw(3));
        actor.young=float(a.young);
        actor.understory=a.kind==Species::reedrunner?float(a.understory):0.f;
        if(home.legs==4){
            Portrait head(a);
            actor.head=head.skull.f32();actor.brow=head.face.u.f32();
            actor.crest=head.face.v.f32();actor.side=head.face.w.f32();
        }
        actor.kind=a.kind;
        actor.first=int(parts.size());actor.shadow=shadow;actor.swim=swim;
        int kept=int(contactBalls.size()),group=-2;
        actor.startContact=int(contactSets.size());
        auto vec=[&](D p){return a.axes.xyz(p.x,p.y,p.z);};
        auto append=[&](const Shape& q){
            const D p=center+vec(q.center)*s;
            Basis frame{vec(q.axes.u),vec(q.axes.v),vec(q.axes.w)};
            D r=q.scale*s;
            bool oval=q.hull.half==0.f&&(q.mat==Tissue::mantle||q.mat==Tissue::inset);
            if(contact&&(oval||(home.legs==4&&q.mat==Tissue::keratin))){
                int id=-1;
                double nearest=(p-center).sq();
                for(int i=0;i<home.legs;i++){
                    double d2=(p-center-a.foot[i]).sq();
                    if(d2<nearest){nearest=d2;id=i;}
                }
                if(group!=id){
                    group=id;
                    ContactSet set;
                    set.center=(id<0?center:center+a.foot[id]).f32();
                    set.start=set.end=int(contactBalls.size());
                    contactSets.push_back(set);
                }
                // The smaller semiaxis fits completely inside the oval.
                // Tapered calluses are the envelope of two scaled balls.
                auto ball=[&](double k){
                    double small=std::min({r.x,r.y,r.z})*(1.+q.hull.slope*k);
                    contactBalls.push_back({(p+frame.u*(r.x*k)).f32(),float(small*small)});
                    auto& set=contactSets.back();
                    const auto& item=contactBalls.back();
                    double reach=(wide(item.center)-wide(set.center)).sq();
                    set.largest2=std::max(set.largest2,item.radius2);
                    set.reach2=std::max(set.reach2,float(reach));
                    ++set.end;
                };
                ball(q.hull.half);
                if(q.hull.half>0.f)ball(-q.hull.half);
            }
            double root=q.mat==Tissue::cheek?.0048:q.mat==Tissue::limb?.0064:.012;
            double reach=root*(a.kind==Species::snowhoof?1.69:1.);
            double hair=furred(q.mat)?std::min(s*reach,.139*std::min({r.x,r.y,r.z})):0.;
            Bounds clip;
            double radius=std::max({r.x,r.y,r.z});
            if(q.hull.half>0.f){
                D offset=frame.u*(r.x*q.hull.half);
                double slope=q.hull.half*q.hull.slope;
                auto extent=[&](D n){
                    D a{frame.u.dp(n)*r.x,frame.v.dp(n)*r.y,frame.w.dp(n)*r.z};
                    return std::abs(n.dp(offset))+(1.+std::abs(slope))*a.length()+hair;
                };
                clip=lens.screen(p,extent(lens.right),extent(lens.up),extent(lens.forward));
                radius=radius*(1.+std::abs(slope))+r.x*q.hull.half;
            }else clip=lens.ellipsoid(p,frame,hair?r*1.14:r);
            actor.clip.unite(clip);
            double fillet=q.mat==Tissue::bladder?.946:q.mat==Tissue::ribbon?.747:
                          q.mat==Tissue::skin?.98:q.mat==Tissue::fin?.846:
                          q.mat==Tissue::hair?.738:q.mat==Tissue::mantle?.842:
                          q.mat==Tissue::cheek?.628:q.mat==Tissue::antler?.364:
                          q.mat==Tissue::pinion?.361:q.mat==Tissue::limb?.867:
                          q.mat==Tissue::carapace?.358:q.mat==Tissue::inset?.479:0.;
            double bond=fillet*std::min({r.x,r.y,r.z});
            uint32_t flex=0;
            if(q.flex.active()){
                charts.push_back(q.flex);
                flex=uint32_t(charts.size());
            }
            parts.push_back({p.f32(),(frame.u*(1./r.x)).f32(),(frame.v*(1./r.y)).f32(),
                (frame.w*(1./r.z)).f32(),q.tint.f32(),float(radius+hair),
                float(1./std::max({r.x,r.y,r.z})),float(bond),clip,q.mat,q.hull,float(hair),flex});
        };
        Anatomy<decltype(append)>(a,home,append).compose();
        actor.last=int(parts.size());
        actor.endContact=int(contactSets.size());
        // A broad, screened hull includes the entire stroke and any
        // adjacent foam. Optical tests need only today's tight body.
        if(a.kind==Species::tidal){
            double support=0.,top=-1.e6;
            for(int i=actor.first;i<actor.last;i++){
                const D relative=wide(parts[i].center)-wide(actor.center);
                support=std::max(support,relative.length()+parts[i].radius);
                top=std::max(top,relative.dp(home.axes.v)+parts[i].radius);
            }
            actor.radius=std::min(actor.radius,float(support*1.011+.096));
            actor.freeboard=float(top+.048);
        }
        Bounds total=actor.clip;total.unite(shadow);total.unite(swim);
        if(!total.meets(lens.parcel)){
            parts.resize(actor.first);
            contactBalls.resize(kept);
            contactSets.resize(actor.startContact);
            return;
        }
        constexpr int perBranch=6;
        actor.branches=int(branches.size());
        for(int i=actor.first;i<actor.last;i+=perBranch)
            branches.emplace_back(parts.data(),i,std::min(i+perBranch,actor.last));
        actor.stop=int(branches.size());
        actor.umbra.fit(light,actor.center,parts.data(),actor.first,actor.last);
        for(int i=actor.branches;i<actor.stop;i++){
            auto& g=branches[i];
            g.umbra.fit(light,actor.center,parts.data(),g.first,g.last);
        }
        unsigned index=unsigned(subjects.size());
        subjects.push_back(actor);
        if(bins.empty())startIndex();
        visit(total,[&](Bin& bin){bin.members.push_back(index);});
        visit(actor.clip,[](Bin& bin){bin.air=true;});
        if(!shadow.empty())visit(shadow,[](Bin& bin){bin.casts=true;});
        if(!swim.empty()){
            school=true;
            bool nearAir=(a.origin-home.point).dp(home.axes.v)>-1.08*s-1.4;
            visit(swim,[&](Bin& bin){
                bin.basin=true;
                bin.echo|=nearAir;
            });
            // Write a chain for each packet touched by an impulse.
            // Proximity of an underwater animal alone does not require
            // a surface wave evaluation on every ray in its water hull.
            for(int i=wakeStart;i<int(waves.size());i++){
                Bounds b=waves[i].plane;
                if(b.empty())continue;
                b.l=std::max(0,b.l-15);
                visit(b,[&](Bin& bin){
                    int j=int(channels.size());
                    channels.push_back({i,-1});
                    if(bin.last<0)bin.wake=j;
                    else channels[bin.last].next=j;
                    bin.last=j;
                });
            }
            for(int i=dropStart;i<int(drops.size());i++){
                Bounds b=drops[i].clip;
                if(b.empty())continue;
                b.l=std::max(0,b.l-15);
                visit(b,[&](Bin& bin){
                    streams.push_back({i,bin.bead});
                    bin.bead=int(streams.size())-1;
                });
            }
        }
    }
    bool mist(const Bin& bin,int x,int y,V ray,F pixel,F upper,Hit& hit)const{
        if(bin.bead<0)return false;
        F area=0,range=0;
        V moment(0);
        F centers;
        alignas(64) float lanes[sizeof(F)/sizeof(float)];
        for(unsigned j=0;j<sizeof(F)/sizeof(float);++j)lanes[j]=float(x+j)+.5f;
        std::memcpy(&centers,lanes,sizeof(centers));
        for(int i=bin.bead;i>=0;i=streams[i].next){
            const auto& bead=drops[streams[i].index];
            const auto& b=bead.clip;
            if(!b.packet(x,y))continue;
            auto live=(centers>float(b.l))&(centers<float(b.r));
            bead.gather(ray,upper*1.e6f,pixel,mask(F(1),live),area,moment,range);
        }
        auto visible=area>.000025f;
        if(!any(visible))return false;
        hit.found=true;
        hit.t=sel(visible,range/hi(.00001f,area),F(.07f));
        hit.alpha=mask(area,visible);hit.opacity=hit.alpha;
        hit.material=float(Tissue::spray);
        hit.tint=V(.737f,.836f,.853f);
        V m=moment-ray*(.316f*area);
        hit.normal=sel(visible,norm(m),-ray);
        return true;
    }
    Admission acceptance()const{
        return {this,[](const void* item,const Address& seed,const Habitat& site,double r){
            const auto& roll=*static_cast<const Roll*>(item);
            D center=seed.up*(r+site.elevation)-roll.lens.eye;
            double radius=std::max(9.4,.225*seed.pitch),low=-2.4,high=5.;
            bool ground=!seed.cell.layer;
            bool aquatic=seed.cell.body==0&&site.water;
            if(!ground){
                double orbit=seed.pitch*.146;
                bool ash=seed.cell.body==3;
                double base=aquatic?12.:ash?19.:41.;
                // Surveyed vertical swing of the thermal, the flock
                // formation, bank and wing tip at maximum deployment.
                low=base-.122*orbit-5.;
                high=base+22.+2.13*orbit+12.;
                if(ash){low-=6.;high+=.27*orbit+4.;}
                radius=1.135*orbit+(seed.cell.body==3?27.:21.);
            }else if(aquatic)radius=29.;
            for(D plane:roll.lens.aperture){
                double slope=plane.dp(seed.up);
                double edge=radius+std::max(low*slope,high*slope);
                if(ground&&!aquatic)edge+=13.48*std::max({0.,-plane.dp(roll.solar),-plane.dp(roll.companion)});
                if(center.dp(plane)+edge<-.054)return false;
            }
            return true;
        }};
    }
    template<class Visit> void collect(const Camera& c,double clearance,Visit candidate){
        const int id=c.nearBody;
        const auto low=ground(id),high=sky(id);
        parts.reserve(1056);
        branches.reserve(224);
        subjects.reserve(14);
        auto fill=[&](const Range& r,int layer,double level){
            const double range=r.fade+.32*r.pitch+8.;
            auto visit=[&](const Address& seed){
                if(!lens.possible(seed,r.fade,solar,companion))return;
                if(Home::possible(seed))candidate(seed,r);
            };
            scan(id,lens.eye,lens.pole,r.pitch,range,layer,level,visit);
        };
        if(id==1){
            int zone=int(std::floor(lens.altitude/high.pitch));
            for(int k=zone-3;k<=zone+3;k++)fill(high,1000+k,k*high.pitch);
            return;
        }
        if(std::abs(clearance)<low.fade*2.35)fill(low,0,0.);
        if(id!=2&&std::abs(clearance)<high.fade*2.55)fill(high,1,0.);
    }
    void submit(const std::shared_ptr<const Home>& h,const Range& r,double seconds){
        if(!h->inhabited())return;
        double keyDistance=(h->point-lens.eye+h->axes.v*h->anchor).length();
        if(keyDistance>r.fade+.30*r.pitch)return;
        for(auto n=h.get();n;n=n->next.get())for(int i=0,count=flight::count(*n);i<count;++i){
            Pose pose(*n,i,seconds);
            double distance=(pose.origin-lens.eye).length();
            double fade=ease((r.fade-distance)/(r.fade-r.start));
            if(fade>.00001)add(*n,pose,fade,i);
        }
    }
    template<class Survey> void populate(const Camera& c,const Survey& terrain,double clearance){
        const auto filter=acceptance();
        const double seconds=c.preciseTime();
        collect(c,clearance,[&](const Address& seed,const Range& r){
            submit(survey(seed,terrain,&filter),r,seconds);
        });
    }
    // A row outside every projected bin incurs no per-actor work.
    bool trace(const Bin& bin,int x,int y,V d,F pixel,F depth,Hit& result)const{
        // A very thin vane can have a large analytic blur estimate along
        // its long axis. Individual support uses actual pixel centres,
        // independent of whether the SIMD packet has 8 or 16 lanes.
        F centers;
        alignas(64) float lanes[sizeof(F)/sizeof(float)];
        for(unsigned j=0;j<sizeof(F)/sizeof(float);++j)lanes[j]=float(x+j)+.5f;
        std::memcpy(&centers,lanes,sizeof(centers));
        for(auto j:bin.members){
            auto& actor=subjects[j];
            if(!actor.clip.packet(x,y))continue;
            F upper=depth*1.e6f;
            for(int g=actor.branches;g<actor.stop;g++){
              auto& span=branches[g];if(!span.clip.packet(x,y))continue;
              for(int i=span.first;i<span.last;i++){
                auto& part=parts[i];if(!part.clip.packet(x,y))continue;
                Part::Sample sample{};
                F cap=upper;
                if(result.found){
                    auto thin=(result.opacity<.5f)|(result.alpha<actor.alpha);
                    cap=sel(thin,upper,result.t);
                }
                part.intersect(d,pixel,cap,sample);
                sample.area=mask(sample.area,(centers>float(part.clip.l))&(centers<float(part.clip.r)));
                if(any(sample.area>.00001f))result.add(sample,part,actor,j,i,d,charts.data());
              }
            }
        }
        if(result.found&&any(result.bond>pixel*result.t*.388f))
            tangent(bin,d*result.t,pixel*result.t,result);
        return result.found;
    }
    // At an overlap stitch the visible skin across its adjoining muscles
    // using the three-dimensional ellipsoid field, including neighbours
    // whose silhouette the camera ray misses. This keeps both directions
    // through an intersection identical. Spines, claws and eyes stay hard.
    void tangent(const Bin& bin,V p,F footprint,Hit& hit)const{
        V slope=hit.normal,tint=hit.tint;
        F total=1.f;
        for(auto j:bin.members){
            auto own=(absF(hit.who-float(j))<.5f)&(hit.bond>footprint*.388f);
            if(!any(own))continue;
            auto& shape=subjects[j];
            for(int g=shape.branches;g<shape.stop;g++){
              auto& span=branches[g];if(!span.touches(p))continue;
              for(int i=span.first;i<span.last;i++){
                const Part& part=parts[i];if(part.blend==0.f)continue;
                auto close=own&(absF(hit.index-float(i))>.5f);
                if(furred(part.mat))
                    close=close&((absF(hit.material-float(Tissue::hair))<.5f)|
                                 (absF(hit.material-float(Tissue::mantle))<.5f)|
                                 (absF(hit.material-float(Tissue::cheek))<.5f)|
                                 (absF(hit.material-float(Tissue::limb))<.5f));
                else close=close&(absF(hit.material-float(part.mat))<.5f);
                V from=p-V(part.center);
                float r=part.radius+part.blend;
                close=close&(dot(from,from)<r*r);if(!any(close))continue;
                V q=part.local(from);
                if(part.hull.half>0.f){
                    V v;F radius;
                    part.hull.field(q,v,radius);q=v*(1.f/hi(.000001f,radius));
                }
                F sqr=dot(q,q);
                if(!any(close&(sqr<4.f)))continue;
                V g=part.gradient(q);
                F inv=1.f/sqrtF(hi(1.e-16f,dot(g,g)));
                V n=g*inv;
                F dist=absF(sqr-sqrtF(hi(.00001f,sqr)))*inv;
                F width=hi(.000001f,lo(hit.bond,part.blend));
                F weight=smooth(1.f,0.f,dist/width)*smooth(-.94f,-.5f,dot(hit.normal,n));
                weight=mask(weight*smooth(.388f,1.15f,width/hi(1.e-7f,footprint)),close&(sqr<4.f));
                slope=slope+n*weight;
                tint=tint+V(part.color)*weight;
                total=total+weight;
              }
            }
        }
        auto soften=total>1.00001f;
        hit.normal=sel(soften,slope*(1.f/sqrtF(hi(1.e-7f,dot(slope,slope)))),hit.normal);
        hit.tint=sel(soften,tint*(1.f/total),hit.tint);
    }
    F self(const Bin& bin,const Hit& hit,V p,V direction,F footprint)const{
        F blocked=0.f;
        for(auto j:bin.members){
            auto own=absF(hit.who-float(j))<.5f;
            if(!any(own))continue;
            auto& animal=subjects[j];
            F offset=hi(.0006f*animal.size,.14f*footprint);
            V start=p+hit.normal*offset;
            F opacity=0.f;
            bool keyed=light.aligned(direction);
            V q=start-V(animal.center);
            SolarQuery reach(light,q,-dot(q,direction),footprint*.61f);
            for(int g=animal.branches;g<animal.stop;g++){
                auto& span=branches[g];
                if(keyed?!reach.possible(span.umbra):!span.casts(start,direction,footprint*.61f,offset))continue;
                for(int i=span.first;i<span.last;i++)
                    opacity=hi(opacity,parts[i].cast(start,direction,footprint*.61f,offset));
                if(!any(own&(opacity<1.f)))break;
            }
            blocked=sel(own,opacity,blocked);
        }
        return 1.f-blocked;
    }
    template<bool secondary=false>
    F shade(const Bin& bin,int x,int y,V d,F pixel,F depth,V beam)const{
        F blocked=0.f,metres=depth*1.e6f;
        V p=d*metres;
        for(auto j:bin.members){
            auto& actor=subjects[j];
            if(!(secondary?actor.amberCast:actor.whiteCast)||!actor.shadow.packet(x,y))continue;
            V to=V(actor.center)-p;
            F along=dot(to,beam);
            V cross=to-beam*along;
            float radius=actor.radius;
            auto active=(along+radius>0.f)&(along<7.f*actor.size)&(dot(cross,cross)<radius*radius);
            if(!any(active))continue;
            SolarQuery reach(light,-to,along,pixel*metres*.61f);
            if(!secondary&&!reach.possible(actor.umbra))continue;
            F opacity=0;
            for(int g=actor.branches;g<actor.stop;g++){
                auto& span=branches[g];
                if(secondary?!span.casts(p,beam,pixel*metres*.61f,.001f*actor.size):!reach.possible(span.umbra))continue;
                for(int i=span.first;i<span.last;i++)
                    opacity=hi(opacity,parts[i].cast(p,beam,pixel*metres*.61f,.001f*actor.size));
                if(!any(active&(opacity<1.f)))break;
            }
            F fade=smooth(7.f,4.4f,along*(1.f/actor.size));
            blocked=hi(blocked,mask(opacity*fade*actor.alpha,active));
        }
        return blocked;
    }
};
}
