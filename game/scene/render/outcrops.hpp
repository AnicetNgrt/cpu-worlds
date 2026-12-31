#pragma once
#include "parts.hpp"
#include "joint.hpp"
#include "civ-opencut.hpp"
#include "screen-size.hpp"
#include <memory>
#include <vector>
namespace peri::geo::strata {
inline float scalar(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vec step(Vec a,Vec b,float t){return {a.x+b.x*t,a.y+b.y*t,a.z+b.z*t};}
struct Face {Vec axis;float bound,light,extent;};
#include "scission.hpp"
struct Block {
    Face planes[faces];
    Vec centre,up,east,north,bedding,jointAxis,splitAxis;
    float bed,dip,phase,bevel;
    uint8_t family;
    float scale,extent,seed,length,opacity,wear;
    Bounds screen,shade;
    void assign(const Polytope& q,D eye,float fade){
        D delta=q.center-eye;
        bedding=q.bedding.single();bed=float(q.bed);dip=float(q.dip);phase=float(q.phase);
        family=uint8_t(q.family);bevel=float(q.bevel);
        centre=delta.single();up=q.up.single();east=q.east.single();north=q.north.single();
        scale=float(q.scale);extent=float(q.extent);seed=float(sample01(q.hash+44));opacity=fade;
        // Cache the world-space normals of the two frozen partings.
        auto axis=[&](float x,float y,float z){
            return step(step(step({0,0,0},east,x),north,y),up,z);
        };
        jointAxis=axis(.861f,.283f,.36f+seed*.58f);
        splitAxis=axis(.163f,-.721f,.509f);
        for(int i=0;i<faces;i++){
            double b=delta.scalar(q.normals[i])+q.offsets[i];
            double d=q.normals[i].scalar(shadeworld::solar);
            float inv=float(1./std::copysign(std::max(.0000001,std::abs(d)),d));
            planes[i]={q.normals[i].single(),float(b),inv,float(q.offsets[i]/q.scale)};
        }
    }
    // The clipping planes form a conservative outer envelope. Erode it
    // with an object-space fracture field. Both the silhouette and its
    // light blocker use the same zero set.
    inline F cleft(V p,F rough)const{
        // Internal optical seams stay fixed to the oblique crystal axes.
        F u=dot(p,V(jointAxis))+.31f-.764f*seed+.053f*rough;
        F v=dot(p,V(splitAxis))+.79f*seed-.637f-.041f*rough;
        // A bridge of unbroken ice can arrest a split before it crosses
        // the whole prism. A second seam can fork near the widest point.
        F bridge=.118f*sat(.47f+.82f*rough-.67f*seed+.47f*v);
        F tongue=.141f*sat(.396f+.42f*absF(u)+.52f*rough-.27f*seed);
        return lo(absF(u)+bridge,absF(v)+tongue);
    }
    inline F spall(V p)const{return bevel*erosion(p);}
    inline F erosion(V p)const{
        V q=p+V(3.71f*seed,6.11f*seed,1.31f*seed);
        F a=noise(q*3.27f);
        F b=noise(q*8.92f+V(.34f*a,.28f*a,-.43f*a));
        if(wear<.5f){
            F crack=sat(1-10.34f*absF(.411f*a-.493f*b+.149f));
            return .014f+.031f*absF(a)+.0085f*absF(b)+.0067f*sq(crack);
        }
        if(wear<.9f){
            F crack=sat(.94f-16.f*absF(a+.35f*b));
            F vesicle=smooth(.21f,.62f,-b+.36f*a);
            return .027f+.064f*sat(.5f+.97f*a)+.038f*vesicle+.029f*sq(crack);
        }
        F seam=sat(1.f-8.6f*absF(a+.19f*b+.061f));
        return (.026f+.134f*sat(.456f+.69f*a)+.061f*sat(.42f+.863f*b)+.051f*sq(seam))*wear;
    }
    template<bool lit>
    inline void weather(V p,V d,F width,F& start,F end,F& opacity,V& normal,F* optical=nullptr)const{
        V q=p*(1.f/scale);
        F reach=(end-start)*(1.f/scale);
        F cone=hi(.000013f,width*(.68f/scale));
        // Project the physical star and the independent camera footprint
        // onto the actual fracture along this chord.
        F aperture=0;
        if constexpr(lit){
            aperture=width*(.515f/scale);
            cone=sqrtF(sq(aperture)+sq(start*(shadeworld::sourceRadius()/scale))+.00000000009f);
        }
        F height[faces],slope[faces];
        for(int i=0;i<faces;i++){
            const auto& face=planes[i];
            height[i]=dot(q,V(face.axis))-face.extent;
            slope[i]=dot(d,V(face.axis));
        }
        F shift=0,best=1.e6f,choice=0,previous=0,before=1;
        F loT=0,hiT=0,loS=1,hiS=-1;
        const F minimum=lit?hi(.0062f,lo(.032f,cone*.46f)):hi(0.00082f,lo(.014f,cone*0.025f));
        auto sample=[&](F t){
            F shell=height[0]+slope[0]*t;
            for(int i=1;i<faces;i++)shell=hi(shell,height[i]+slope[i]*t);
            return shell+spall(q+d*t);
        };
        auto found=F(0)>1;
        #pragma GCC unroll 1
        for(int it=0;it<(lit?79:325);it++){
            // An upper bound keeps the walk going until even the far
            // silhouette fully covers the source.
            F horizon=cone;
            if constexpr(lit)horizon=cone+choice*shadeworld::sourceRadius();
            auto active=(opacity>0)&(shift<reach)&(best> -horizon);
            if(!any(active))break;
            F r=sample(shift);
            auto better=active&(r<best);
            choice=sel(better,shift,choice);
            best=sel(better,r,best);
            auto inside=active&(r<0);
            if constexpr(!lit){
                loT=sel(found,loT,sel(inside,previous,loT));
                hiT=sel(found,hiT,sel(inside,shift,hiT));
                loS=sel(found,loS,sel(inside,before,loS));
                hiS=sel(found,hiS,sel(inside,r,hiS));
            }
            found=found|inside;
            previous=shift;before=r;
            F leap=hi(minimum,r*(lit?.577f:0.261f));
            // Once the first crossing is bracketed, only coverage of
            // the finite pixel cone remains. March this interior at
            // cone resolution without perturbing the first return.
            if constexpr(!lit)leap=sel(found,hi(0.0023f,lo(.052f,0.264f*cone)),leap);
            shift=shift+leap;
        }
        if constexpr(lit){
            // A narrow touch may fall halfway between two march samples.
            // Test the nearest pair only on the unresolved fringe.
            auto refine=(absF(best)<minimum*1.5f)&(opacity>0);
            if(any(refine)){
                F left=sample(hi(0.f,choice-minimum*.392f));
                F right=sample(lo(reach,choice+minimum*.392f));
                best=sel(refine,lo(best,lo(left,right)),best);
            }
            F guard=sqrtF(sq(aperture)+sq((start*(1.f/scale)+choice)*shadeworld::sourceRadius())+.00000000009f);
            auto segment=[](F gap){
                F p=hi(-1,lo(1,gap));
                F u=sq(p);
                return .5f+p*(.5f+(1-u)*(.13293457f+.05236816f*u));
            };
            opacity=opacity*segment(-best/guard);
            if(optical&&any(opacity>0.f)){
                // Integrate the weathered chord for a grazing stellar
                // path. The whole convex envelope can be metres thick
                // even when a ray just clips one chipped corner.
                constexpr int count=9;
                F stride=reach*(1.f/count);
                F blur=hi(.00043f,lo(.019f,.093f*stride));
                F passage=0;
                #pragma GCC unroll 1
                for(int j=0;j<count;j++){
                    F travel=stride*(j+.5f);
                    F angle=(start*(1.f/scale)+travel)*shadeworld::sourceRadius();
                    F footprint=sqrtF(sq(blur)+sq(aperture)+sq(angle));
                    passage=passage+smooth(1,-1,sample(travel)/footprint);
                }
                *optical=*optical*sat(passage*(1.f/count));
            }
        }else opacity=opacity*smooth(1,-1,best/cone);
        if constexpr(!lit){
            if(!any(opacity>0))return;
            // Keep the bracket through the first sign change. Refine the
            // zero crossing below the ray footprint for stable close contact.
            for(int j=0;j<6;j++){
                F u=lo(.89f,hi(.11f,loS/hi(.0000001f,loS-hiS)));
                F t=loT+(hiT-loT)*u;
                F a=sample(t);
                auto outside=a>0;
                loT=sel(outside,t,loT);loS=sel(outside,a,loS);
                hiT=sel(outside,hiT,t);hiS=sel(outside,hiS,a);
            }
            F entry=loT+(hiT-loT)*sat(loS/hi(.0000001f,loS-hiS));
            F hit=sel(found,entry,choice);
            start=start+hit*scale;
            V p=q+d*hit;
            F limit=-1.e6f;
            V raw=normal;
            for(int i=0;i<faces;i++){
                V n(planes[i].axis);
                F v=height[i]+slope[i]*hit;
                raw=sel(v>limit,n,raw);
                limit=hi(limit,v);
            }
            F epsilon=lo(.079f,.009f+cone*.84f);
            V tangent=norm(cross(raw,V(.159f,-.827f,.508f)));
            V other=cross(raw,tangent);
            F w=.5f/epsilon;
            F tx=(spall(p+tangent*epsilon)-spall(p-tangent*epsilon))*w;
            F ty=(spall(p+other*epsilon)-spall(p-other*epsilon))*w;
            normal=norm(raw+tangent*tx+other*ty);
        }
    }

    inline void cast(V d,F pixel,F bound,F& near,F& far,V& normal,F& cover,
                     F stop=F(1.e20f),F passed=F(0))const{
        V centre(this->centre);
        F t=dot(centre,d);
        V delta=centre-d*t;
        auto possible=(dot(delta,delta)<extent*extent)&(t> -extent)&(t<stop+extent)&(stop>0)&(t+extent>passed);
        cover=0;
        if(!any(possible))return;
        near=0;far=bound;
        F entry=1,exit=1;
        V n(0);
        for(const auto& plane:planes){
            V axis(plane.axis);
            F dir=dot(axis,d);
            F at=plane.bound/signCopy(hi(.0000001f,absF(dir)),dir);
            auto first=(dir<0)&(at>near);
            auto last=(dir>0)&(at<far);
            n=sel(first,axis,n);
            near=sel(first,at,near);far=sel(last,at,far);
            entry=sel(first,-dir,entry);exit=sel(last,dir,exit);
        }
        F span=lo(.67f*scale,hi(.000001f,near*pixel*(1/hi(.001f,entry)+1/hi(.001f,exit))));
        normal=n;
        cover=mask(sat(.5f+.5f*(far-near)/span)*opacity,possible&(far>near)&(near<stop)&(far>passed));
        if(any(cover>0))weather<false>(d*near-centre,d,near*pixel,near,far,cover,normal);
    }
    IN_ROCKS F shadow(V receiver,F pixelSize,F need=F(1))const
#ifdef PART_ROCKS
    {
        V delta=V(centre)-receiver;
        V sun=key();
        F along=dot(delta,sun);
        V ortho=delta-sun*along;
        float cap=extent*1.14f;
        auto active=(need>0)&(dot(ortho,ortho)<cap*cap)&(along> -extent)&(along<length+extent);
        if(!any(active))return 0;
        // The value noise is bounded by one. A convex inner shell is
        // guaranteed opaque even at the deepest possible spall. Shrink
        // it once more for the finite stellar disk and projected pixel.
        float loss=(wear<.5f?.06021f:wear<.9f?.1581f:.2721f*wear)*scale*bevel;
        F margin=loss+hi(0.f,along+extent)*(shadeworld::sourceRadius()+.00001f)+.519f*pixelSize;
        F a=0,b=length,inside=0,exit=length;
        for(const auto& plane:planes){
            F at=(plane.bound-dot(V(plane.axis),receiver))*plane.light;
            F tight=at-margin*plane.light;
            if(plane.light<0){a=hi(a,at);inside=hi(inside,tight);}
            else {b=lo(b,at);exit=lo(exit,tight);}
        }
        F weight=sat(1.f-(a-length*.77f)*(4.36f/length));
        F coverage=mask(weight*opacity,active&(b>a));
        V ignore(0);
        auto fringe=exit<inside;
        F path=hi(0,b-a);
        // Continue optical integration slightly inside the guaranteed
        // opaque core. A moving receiver then crosses the conservative
        // bound without a switch in the measured path length.
        auto probe=wear<.5f?exit<inside+.043f*scale:fringe;
        if(any((coverage>0)&probe)){
            F part=mask(coverage,probe);
            weather<true>(receiver+sun*a-V(centre),sun,pixelSize,a,b,part,ignore,
                          wear<.5f?&path:nullptr);
            coverage=sel(fringe,part,coverage);
        }
        if(wear<.5f&&any(coverage>0)){
            // Forward optical depth of the ice slab along the solar
            // segment. Thin shards pass appreciable light onto the bed.
            F boundary=smooth(-.043f,0.f,(inside-exit)*(1.f/scale));
            F tau=mix(hi(0,b-a),path,boundary)*(.412f+.327f*seed);
            coverage=coverage*(1-.879f*iceflow::extinction(tau));
        }
        return coverage;
    }
#else
    ;
#endif
};
#include "crownshade.hpp"
#include "basalt-flux.hpp"
#include "crystal.hpp"
#include "crystal-bed.hpp"
#include "outcropgrid.hpp"
struct Outcrops {
    static constexpr int binWidth=64,binHeight=32;
    struct Tile {std::vector<int> solids,shadows,local;};
    std::vector<undercut::Shelter> shelters;
    std::vector<Block> blocks;
    std::unique_ptr<effusion::Field[]> foundations;
    std::vector<Tile> bins;
    int stride=0;
    Camera view{};
    static bool overlaps(const Camera& c,Vec position,float r){
        float z=scalar(position,c.forward);
        float ty=c.tanHalf,tx=ty*float(c.w)/c.h;
        return z> -r&&std::abs(scalar(position,c.up))<=z*ty+r*std::sqrt(1+ty*ty)&&
             std::abs(scalar(position,c.right))<=z*tx+r*std::sqrt(1+tx*tx);
    }
    // Every possible receiver is in the capsule swept along the
    // reverse solar ray. Intersect that ray parameter against each
    // tile's expanded frustum. This rejects the empty corners of long
    // projected shadows before they reach the SIMD loop.
    struct Edge {float offset,norm,rate;};
    std::vector<Edge> vertical,horizontal;
    void frustum(const Camera& c){
        const Vec sun=shadeworld::solar.single();
        const float dz=scalar(c.forward,sun);
        auto edge=[&](int u,int span,Vec axis){
            float d=(2*u-span)*c.tanHalf/c.h;
            return Edge{d,std::sqrt(1+d*d),scalar(axis,sun)-d*dz};
        };
        for(int x=0;x<c.w+binWidth;x+=binWidth)vertical.push_back(edge(x,c.w,c.right));
        for(int y=0;y<c.h+binHeight;y+=binHeight)horizontal.push_back(edge(y,c.h,Vec{-c.up.x,-c.up.y,-c.up.z}));
    }
    inline bool intersects(int x,int y,const Block& b,Vec q)const{
        float low= -b.extent,high=b.length+b.extent;
        float cap=b.extent*1.142f+.000015f*(std::abs(q.z)+b.length);
        auto clip=[&](const Edge& e,float p,float side){
            float s=(p-e.offset*q.z)*side+cap*e.norm;
            float d=side*e.rate;
            if(d>0)high=std::min(high,s/d);
            if(d<0)low=std::max(low,s/d);
        };
        clip(horizontal[y],q.y,1);
        clip(horizontal[y+1],q.y,-1);
        clip(vertical[x],q.x,1);
        clip(vertical[x+1],q.x,-1);
        return high>=low;
    }
    void bin(const Bounds& b,int i,bool shadow){
        const Block& stone=blocks[i];
        Vec q{scalar(stone.centre,view.right),-scalar(stone.centre,view.up),scalar(stone.centre,view.forward)};
        for(int y=std::max(0,b.y0)/binHeight;y*binHeight<std::min(view.h,b.y1);y++)
            for(int x=std::max(0,b.x0)/binWidth;x*binWidth<std::min(view.w,b.x1);x++){
                if(shadow&&!intersects(x,y,stone,q))continue;
                auto& tile=bins[y*stride+x];
                (shadow?tile.shadows:tile.solids).push_back(i);
            }
    }
    void append(const Camera& c,const Polytope& q,D eye,double reach){
        D delta=q.center-eye;
        double distance=length(delta);
        if(distance>reach)return;
        if(opencut::gone(c.nearBody,q.center.x,q.center.y,q.center.z,.5*double(q.extent)))return;
        if(c.nearBody==3&&lakes::inside(q.center.x,q.center.y,q.center.z))return;
        float fade=float(smoothD((reach-distance)/(.307*reach)));
        Vec p=delta.single();
        float radius=float(q.extent)*1.018f;
        float elevation=float(shadeworld::solar.scalar(q.center.unit()));
        Vec sun=shadeworld::solar.single();
        float extent=radius*std::min(16.f,2.1f/std::max(.118f,elevation));
        Vec tail=step(p,sun,-extent);
        bool draw=overlaps(c,p,radius);
        bool cast=elevation>-.073f&&overlaps(c,step(p,sun,-.5f*extent),radius+extent*.5f);
        // Add diffuse supports independently of the solar frustum.
        // Taper at the far end of the range where a whole rock and
        // its penumbra occupy only a few receiver samples.
        float pixels=float(q.scale*c.h/(2*std::max(.0001,distance)*c.tanHalf));
        float covered=float(smoothD((pixels-3.1)/5.7));
        const float reachSky=radius+1.55f*float(q.scale);
        bool shade=c.nearBody!=4&&covered>0.f&&overlaps(c,p,reachSky);
        if(!draw&&!cast&&!shade)return;
        int i=int(blocks.size());
        blocks.emplace_back();
        Block& b=blocks.back();
        b.assign(q,eye,fade);
        b.wear=view.nearBody==4?.43f:view.nearBody==3?.76f:1.f;
        b.length=extent;
        if(shade){
            Bounds region=project(c,0,p,reachSky);
            if(scalar(p,c.forward)<=reachSky)region={0,0,c.w,0,c.h,0};
            int slot=int(shelters.size());
            shelters.emplace_back(i,b,covered);
            for(int y=std::max(0,region.y0)/binHeight;y*binHeight<std::min(view.h,region.y1);y++)
                for(int x=std::max(0,region.x0)/binWidth;x*binWidth<std::min(view.w,region.x1);x++)
                    bins[y*stride+x].local.push_back(slot);
        }
        auto start=project(c,0,p,radius);
        if(draw){
            b.screen=start;
            bin(b.screen,i,false);
        }
        if(cast){
            auto end=project(c,0,tail,radius);
            if(start.y1<=0&&end.y1<=0)return;
            // A segment crossing the eye plane has unbounded extent.
            // Clip its shadow cone to tiles even when one end is behind.
            Bounds box{0,std::min(start.x0,end.x0),std::max(start.x1,end.x1),
                        std::min(start.y0,end.y0),std::max(start.y1,end.y1),0};
            if(scalar(p,c.forward)<=radius||scalar(tail,c.forward)<=radius)
                box={0,0,c.w,0,c.h,0};
            b.shade=box;
            bin(box,i,true);
        }
    }
    // Every incoming render worker for an exposure may prepare its own
    // geodetic rows. Row order is independent of arrival order. The final
    // binning pass visits the original site, piece and shadow sequence.
    // The collector can also run to completion on just one caller.
    // put-stones.py: how many times farther than unzoomed the same stone fills the same pixels. 1 = the old path.
    static double gain(const Frame& f){
        static const bool on=screen::by("stones");
        return on&&f.projection>0.f?1./std::min(1.,double(f.pixelScale())):1.;
    }
    // Where the picture meets the ground, and which cells of the stone lattice lie there.
    struct Aimed {
        double u[75],v[75];int points=0,axis=0;bool positive=true;
        void add(D p,double r){
            const double q[3]={p.x,p.y,p.z};const double s=r/length(p);
            if((q[axis]<0)==positive||points>=75)return;
            u[points]=q[(axis+1)%3]*s;v[points++]=q[(axis+2)%3]*s;
        }
        // Width of the hull of all points inside one band of rows.
        bool span(double v0,double v1,double& a,double& b)const{
            a=1e300;b=-1e300;
            for(int i=0;i<points;i++)for(int j=i;j<points;j++){
                double y0=v[i],y1=v[j],x0=u[i],x1=u[j];
                if(y0>y1){std::swap(y0,y1);std::swap(x0,x1);}
                if(y1<v0||y0>v1)continue;
                double k=y1>y0?(x1-x0)/(y1-y0):0.;
                double p=y0<v0?x0+(v0-y0)*k:x0,q=y1>v1?x1-(y1-v1)*k:x1;
                a=std::min({a,p,q});b=std::max({b,p,q});
            }
            return b>=a;
        }
    };
    struct Assembly {
        using Page=OutcropPage;
        struct Group {const Polytope* head;int count;};
        struct Row {
            std::once_flag prepared;
            std::shared_ptr<Page> strip[10];
            std::vector<Group> groups;
            int k,i0,j0,row;
        };
        std::once_flag opened,finished;
        std::atomic<bool> ready{false};
        std::atomic<int> next{0};
        std::array<Row,63> rows;
        struct Wide {std::once_flag prepared;std::vector<std::shared_ptr<Page>> held;std::vector<Group> groups;int k,row,left,right;double reach;};
        std::unique_ptr<Wide[]> wide;
        double zoom=1.;
        int nRows=0,major;
        bool positive;
        D n,eye;
        Camera local;
        // Until the substrate is fetched, the site may lie anywhere
        // on its geocentric line. Intersect that line with all five
        // expanded camera planes before building any high-resolution
        // child terrain anchors. Include every possible shadow receiver
        // in append's solar capsule as well as the visible rock.
        D edge[5],sun;
        double weight[5],solar[5];
        bool calibrated=false;
        void aperture(const Camera& c){
            auto vec=[](Vec p){return D{p.x,p.y,p.z};};
            double ty=double(c.tanHalf),tx=ty*c.w/c.h;
            auto f=vec(c.forward),a=vec(c.up),b=vec(c.right);
            double ky=1./std::sqrt(1.+ty*ty),kx=1./std::sqrt(1.+tx*tx);
            sun=vec(shadeworld::solar.single());
            edge[0]=f;
            edge[1]=(f*ty+a)*ky;edge[2]=(f*ty-a)*ky;
            edge[3]=(f*tx+b)*kx;edge[4]=(f*tx-b)*kx;
            calibrated=true;
            for(int i=0;i<5;i++){
                weight[i]=length(edge[i]);
                solar[i]=std::max(0.,1.001-edge[i].scalar(sun));
                if(!(weight[i]<1.02))calibrated=false;
            }
        }
        // Test an entire unmaterialized page in the geodetic chart.
        // Raw site coordinates stay in the jittered cell. Normalizing
        // their radius moves either coordinate by at most .304 cell.
        // On this sphere patch the inverse projection has Lipschitz
        // constant 1/min(|major|), evaluated at the outermost corner.
        bool pageVisible(int col,int row,int i0,int j0,int count,
                         double cell,double range,double radius)const{
            auto bound=[&](int origin,int block){
                const int start=std::max(origin-count,block*Page::side);
                const int end=std::min(origin+count,(block+1)*Page::side-1);
                return std::pair<double,double>{(start-.165)*cell,(end+1.165)*cell};
            };
            auto [u0,u1]=bound(i0,col);
            auto [v0,v1]=bound(j0,row);
            const int a=(major+1)%3,b=(major+2)%3;
            const double site[3]={n.x*radius,n.y*radius,n.z*radius};
            const double x=site[a],y=site[b];
            const double dx=std::max({0.,u0-x,x-u1}),dy=std::max({0.,v0-y,y-v1});
            if(dx*dx+dy*dy>(range+cell)*(range+cell))return false;
            const double outer=radius*radius-std::max(u0*u0,u1*u1)-std::max(v0*v0,v1*v1);
            if(!(outer>0.))return true;
            const double du=(u1-u0)*.5,dv=(v1-v0)*.5;
            const double err=1.04*radius*std::sqrt((du*du+dv*dv)/outer)+.0001;
            const double u=u0+du,v=v0+dv;
            double xyz[3];
            xyz[a]=u;xyz[b]=v;
            xyz[major]=std::copysign(std::sqrt(radius*radius-u*u-v*v),positive?1.:-1.);
            D axis=D{xyz[0],xyz[1],xyz[2]}*(1./radius);
            return possible(axis,.256*cell,range,radius,err);
        }

        bool possible(D u,double R,double reach,double r,double extra=0.)const{
            if(!calibrated)return true;
            // Relative site projection and tangent offset. The farthest
            // child is <2.6 R across the tangent chart. At the smallest
            // planetary radius even a summit expands this by under 2%.
            double foot=eye.scalar(u);
            D tangent=u*foot-eye;
            double drift=2.78*R+.0002+extra;
            if(tangent.scalar(tangent)>(reach+drift)*(reach+drift))return false;
            double a=-reach,b=reach;
            // 4.1 R includes append's 1.018 multiplier, the 14-plane
            // envelope and its most strongly tapered ice keel. Projecting
            // a reverse sunlight capsule adds L(1-dot(sun,plane))/2.
            double margin=4.1*R+reach*.00001+.0003;
            double pole=sun.scalar(u)-drift/r-.00001;
            double tail=pole+2*drift/r<-.073-.00004?
                        0.:margin*std::min(8.01,1.052/std::max(.117,pole));
            for(int i=0;i<5;i++){
                // Also cover a lateral sky receiver, including
                // the 1.55 scale enlargement of its diffuse cone.
                double pad=margin+weight[i]*drift+std::max(1.64*R,solar[i]*tail);
                double start=tangent.scalar(edge[i])+pad;
                double rate=u.scalar(edge[i]);
                if(rate>0.)a=std::max(a,-start/rate);
                else if(rate<0.)b=std::min(b,-start/rate);
                else if(start<0.)return false;
                if(a>b)return false;
            }
            return true;
        }

        // The same pages as below, chosen where the picture meets the ground.
        void aim(const Camera& c,const Frame& f){
            auto vec=[](Vec p){return D{p.x,p.y,p.z};};
            const D F0=vec(c.forward),A=vec(c.up),B=vec(c.right);
            const double ty=double(c.tanHalf),tx=ty*c.w/c.h,far=802.5*45.*zoom;
            const double land=length(eye)-f.clearance;
            auto hit=[&](double x,double y,double& t){
                D d=(F0+B*(x*tx)+A*(y*ty)).unit();
                const double m=eye.scalar(d);
                double ground=land;t=far;
                for(int i=0;i<9;i++){
                    const double q=m*m-eye.scalar(eye)+ground*ground;
                    const bool met=q>0.&&-m-std::sqrt(q)>0.;
                    const double s=std::min(far,met?-m-std::sqrt(q):m<0.?-m:far),last=t;
                    t=i?.5*(s+t):s;
                    if(i&&std::abs(t-last)<.01*t*ty)break;
                    D p=eye+d*t;
                    ground=f.r+substrate(f.id,p.unit(),mixHash(uint32_t(i*977+int(x*8)*31+int(y*8)))^21371u);
                }
                return eye+d*t;
            };
            // First the middle of the picture (which side of the lattice), then 5 x 5 rays.
            double t=0;
            D middle=hit(0,0,t);
            Aimed at;
            major=std::abs(middle.x)>std::abs(middle.y)?(std::abs(middle.x)>std::abs(middle.z)?0:2):
                  (std::abs(middle.y)>std::abs(middle.z)?1:2);
            const double side[3]={middle.x,middle.y,middle.z};
            at.axis=major;at.positive=positive=!std::signbit(side[major]);
            D place[25];double away[25],nearest=1e300;
            for(int i=0;i<25;i++){
                place[i]=hit(i%5*.52-1.04,i/5*.52-1.04,away[i]);
                nearest=std::min(nearest,away[i]);
            }
            struct Strip {int k,row,left,right;double reach;};
            std::vector<Strip> strips;
            for(int k: {3,2,1,0,4,5,6}){
                const double cell=spacing[k];
                double reach=cell*(k>=4?38.:45.)*zoom;
                // At a flat angle the picture covers endless ground. A size
                // class then ends nearer; its far edge fades as always.
                for(int attempt=0;attempt<24&&nearest<=reach;attempt++,reach*=.8){
                    at.points=0;
                    double low=1e300,high=-1e300,left=1e300,right=-1e300;
                    for(int i=0;i<25;i++)
                        at.add(away[i]>reach?eye+(place[i]-eye)*(reach/away[i]):place[i],f.r);
                    if(!at.points)break;
                    for(int i=0;i<at.points;i++){
                        low=std::min(low,at.v[i]);high=std::max(high,at.v[i]);
                        left=std::min(left,at.u[i]);right=std::max(right,at.u[i]);
                    }
                    // Room for relief between the rays and for shadows and
                    // sky falling in from outside the picture.
                    const double room=5.*cell+.12*std::min(high-low,right-left);
                    const double page=cell*Page::side;
                    if((high-low+2*room)/page>3000.)continue;
                    std::vector<Strip> own;size_t total=0;
                    for(int row=int(std::floor((low-room)/page));row<=int(std::floor((high+room)/page));row++){
                        double a,b;
                        if(!at.span(row*page-room,(row+1)*page+room,a,b))continue;
                        Strip s{k,row,int(std::floor((a-room)/page)),int(std::floor((b+room)/page)),reach};
                        total+=size_t(s.right-s.left+1);own.push_back(s);
                        if(total>3000)break;
                    }
                    if(total>3000)continue;
                    strips.insert(strips.end(),own.begin(),own.end());break;
                }
            }
            nRows=int(strips.size());
            wide.reset(new Wide[std::max(1,nRows)]);
            for(int i=0;i<nRows;i++){
                auto& s=strips[i];auto& q=wide[i];
                q.k=s.k;q.row=s.row;q.left=s.left;q.right=s.right;q.reach=s.reach;
            }
        }
        void collect(const Frame& f,Wide& q){
            const double cell=spacing[q.k];
            for(int col=q.left;col<=q.right;col++){
                auto page=Page::acquire(f.id,q.k,major,positive,col,q.row,f.r);
                bool used=false;
                for(int loc=0;loc<page->begin[Page::side];loc++){
                    const Site& site=page->cells[loc].site;
                    D radial=(site.up-n)*f.r;
                    double limit=std::min(q.reach,site.radius*217.0*zoom);
                    if(radial.scalar(radial)>(limit+cell)*(limit+cell))continue;
                    if(!possible(site.up,site.radius,limit,f.r))continue;
                    q.groups.push_back({page->pieces(loc),site.count});used=true;
                }
                if(used)q.held.push_back(std::move(page));
            }
        }
        void open(const Camera& c,const Frame& f){
            eye={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
            n=eye.unit();
            const double centre[3]={n.x*f.r,n.y*f.r,n.z*f.r};
            major=std::abs(n.x)>std::abs(n.y)?(std::abs(n.x)>std::abs(n.z)?0:2):
                  (std::abs(n.y)>std::abs(n.z)?1:2);
            int a=(major+1)%3,b=(major+2)%3;
            positive=!std::signbit(centre[major]);
            local=c;local.pos={};aperture(c);
            zoom=gain(f);
            if(zoom>1.){aim(c,f);return;}
            // Each span is at most 95 cells, hence at most nine pages
            // including two partially covered end pages.
            static_assert(Page::side==12);
            for(int k: {3,2,1,0,4,5,6}){
                double cell=spacing[k],range=cell*(k>=4?38.:45.);
                if(f.clearance>range*2+8)continue;
                int i0=int(std::floor(centre[a]/cell)),j0=int(std::floor(centre[b]/cell));
                int count=k>=4?40:47;
                for(int row=Page::floor(j0-count);row<=Page::floor(j0+count);row++){
                    Row& q=rows[nRows++];
                    q.k=k;q.i0=i0;q.j0=j0;q.row=row;
                }
            }
        }
        void collect(const Frame& f,Row& q){
            const int k=q.k,i0=q.i0,j0=q.j0,row=q.row;
            const double cell=spacing[k],range=cell*(k>=4?38.:45.);
            const int count=k>=4?40:47;
            const int left=Page::floor(i0-count),right=Page::floor(i0+count);
            for(int col=left;col<=right;col++)
                if(pageVisible(col,row,i0,j0,count,cell,range,f.r))
                    q.strip[col-left]=Page::acquire(f.id,k,major,positive,col,row,f.r);
            int y0=std::max(0,j0-count-row*Page::side);
            int y1=std::min(Page::side-1,j0+count-row*Page::side);
            for(int y=y0;y<=y1;y++)for(int col=0;col<=right-left;col++){
                if(!q.strip[col])continue;
                auto& page=*q.strip[col];
                for(int loc=page.begin[y];loc<page.begin[y+1];loc++){
                    auto& entry=page.cells[loc];
                    if(entry.i<i0-count||entry.i>i0+count)continue;
                    const Site& site=entry.site;
                    D radial=(site.up-n)*f.r;
                    double limit=std::min(range,site.radius*217.0);
                    if(radial.scalar(radial)>(limit+cell)*(limit+cell))continue;
                    if(!overlaps(local,(radial-n*f.clearance).single(),float(1.33*length(radial)+cell*9.1)))continue;
                    if(!possible(site.up,site.radius,limit,f.r))continue;
                    q.groups.push_back({page.pieces(loc),site.count});
                }
            }
        }
        void contribute(Outcrops& result,const Camera& c,const Frame& f){
            if(ready.load(std::memory_order_acquire))return;
            ephemeris::Scope scope(c.nearBody,c.preciseTime());
            std::call_once(opened,[&]{open(c,f);});
            auto ensure=[&](Row& q){
                std::call_once(q.prepared,[&]{collect(f,q);});
            };
            for(;;){
                int i=next.fetch_add(1,std::memory_order_relaxed);
                if(i>=nRows)break;
                if(wide){std::call_once(wide[i].prepared,[&]{collect(f,wide[i]);});continue;}
                ensure(rows[i]);
            }
            // Calling ensure again lets the finisher complete a pending
            // claim even if its worker has not begun filling that row.
            std::call_once(finished,[&]{
                result.frustum(c);
                result.view=c;result.stride=(c.w+binWidth-1)/binWidth;
                result.bins.resize(result.stride*((c.h+binHeight-1)/binHeight));
                if(wide)for(int i=0;i<nRows;i++){
                    Wide& q=wide[i];
                    std::call_once(q.prepared,[&]{collect(f,q);});
                    for(auto group:q.groups)for(int t=0;t<group.count;t++){
                        const auto& p=group.head[t];
                        result.append(local,p,eye,std::min(q.reach,p.scale*217.0*zoom));
                    }
                    q.held.clear();q.groups.clear();
                }
                else for(int i=0;i<nRows;i++){
                    Row& q=rows[i];
                    ensure(q);
                    double range=spacing[q.k]*(q.k>=4?38.:45.);
                    for(auto group:q.groups)for(int t=0;t<group.count;t++){
                        const auto& p=group.head[t];
                        result.append(local,p,eye,std::min(range,p.scale*217.0));
                    }
                    // Release the immutable pages only after copying every
                    // member. Other readers of this row only touch its flag.
                    for(auto& page:q.strip)page.reset();
                    q.groups.clear();
                }
                // Keep one shared integration per visible footing.
                // Unseen members never touch the thermal sampler.
                if(f.id==3&&!result.blocks.empty())
                    result.foundations.reset(new effusion::Field[result.blocks.size()]);
                ready.store(true,std::memory_order_release);
            });
        }
    };

    IN_ROCKS static std::shared_ptr<Outcrops> get(const Camera& c,const Frame* frames)
#ifdef PART_ROCKS
    {
        if(c.nearBody<2||c.nearBody>4)return {};
        const auto& f=frames[c.nearBody];
        if(f.clearance>46000&&!(gain(f)>1.))return {};
        struct Entry {
            std::shared_ptr<Outcrops> value;
            std::shared_ptr<Assembly> ready;
            Camera view;
            uint64_t stamp=0;
        };
        static Entry cache[6];
        static std::mutex guard;
        static uint64_t counter=0;
        std::shared_ptr<Outcrops> out;
        std::shared_ptr<Assembly> flag;
        {
            std::lock_guard<std::mutex> hold(guard);
            Entry* chosen=&cache[0];
            bool known=false;
            for(auto& slot:cache){
                const auto& v=slot.view;
                if(slot.value&&((c.nearBody!=3&&!ephemeris::enabled())||
                    (v.preciseTime()==c.preciseTime()&&
                     (!ephemeris::enabled()||ephemeris::solarFrame(v).date(v.preciseTime())==
                                             ephemeris::solarFrame(c).date(c.preciseTime()))))&&
                    v.w==c.w&&v.h==c.h&&v.nearBody==c.nearBody&&v.tanHalf==c.tanHalf&&
                    !std::memcmp(v.nearEye,c.nearEye,sizeof(c.nearEye))&&
                    !std::memcmp(&v.forward,&c.forward,sizeof(Vec))&&
                    !std::memcmp(&v.up,&c.up,sizeof(Vec))&&!std::memcmp(&v.right,&c.right,sizeof(Vec))){
                    chosen=&slot;known=true;break;
                }
                if(slot.stamp<chosen->stamp)chosen=&slot;
            }
            if(!known){chosen->value=std::make_shared<Outcrops>();chosen->ready=std::make_shared<Assembly>();chosen->view=c;}
            chosen->stamp=++counter;out=chosen->value;flag=chosen->ready;
        }
        flag->contribute(*out,c,f);
        return out;
    }
#else
    ;
#endif
    inline V lithic(const Frame& f,const Horizon* h,V d,V normal,V local,V axis,F near,F far,F radius,F seed,
                  F alpha,F pixel,const Tile& tile,F owner,F time,F solarLoss,F diffuseLoss,bool shared)const{
        Ray ray(f,d,pixel);
        Point point=ray.at(near);
        Intersection contact{};
        contact.dp=point.dp;
        contact.up=norm(V(f.up)+point.dp*(1/f.r));
        contact.field.bed=point.delta+f.clearance;
        contact.coverage=alpha;
        contact.t=near*1.e-6f;
        shadeworld::Lighting light;
        if(f.id==2){
            F horizonWeight=smooth(-.159f,-.087f,dot(contact.up,key()));
            if(any(horizonWeight>0))
                light=shadeworld::blend({},shadeworld::query(f,contact,h),horizonWeight);
        }else light=shadeworld::query(f,contact,h);
        // Apply occlusion to the actual incident components before
        // Fresnel or volume transport. A primary shadow must leave a
        // companion, a warm crack and a local beacon untouched.
        light.vis=light.vis*(1.f-solarLoss);
        light.open=light.open*(1.f-diffuseLoss);
        F cone=near*pixel*(1/hi(radius,.0001f));
        scission::Origin section;
        effusion::Incident substrate;
        auto pending=owner>-.5f;
        for(int i:tile.solids){
            auto visible=absF(owner-float(i))<.5f;
            if(!any(visible))continue;
            const auto& b=blocks[i];
            section.east=sel(visible,V(b.east),section.east);
            section.bedding=sel(visible,V(b.bedding),section.bedding);
            section.family=sel(visible,float(b.family),section.family);
            if(b.family==3){
                // Apothem to edge ratio for an equant six-sided cell.
                // Four opposing bisectors give the local mean apothem.
                float edge=.288675135f*((b.planes[2].extent+b.planes[5].extent)
                                      +(b.planes[4].extent+b.planes[7].extent));
                section.edge=sel(visible,edge,section.edge);
                section.cap=sel(visible,b.planes[1].extent,section.cap);
            }
            section.phase=sel(visible,b.phase,section.phase);
            section.age=sel(visible,b.bed,section.age);
            if(f.id==3){
                auto& bed=foundations[i];
                std::call_once(bed.once,[&]{
                    float reach=std::sqrt(scalar(b.centre,b.centre));
                    float pixels=b.scale*view.h/(2*std::max(.0001f,reach)*view.tanHalf);
                    bed.weight=float(smoothD((pixels-3.1)/5.7));
                    if(bed.weight>0.f)bed.integrate(f,b);
                });
                if(b.family==3)
                    substrate.column(bed,visible,dot(axis,local)+b.planes[0].extent,dot(normal,axis));
                else substrate.gather(bed,visible);
            }
            pending=pending&(absF(owner-float(i))>.5f);
            if(!any(pending))break;
        }
        auto coat=scission::survey(f.id,section,local,axis,normal,d,radius,seed,cone);
        F coarse=coat.sheets,chips=coat.chip,fleck=coat.fleck,grain=coat.grain;
        F z=dot(local,axis);
        F joint=coat.crack,mineral=coat.weather;
        F steep=sat(dot(normal,axis));
        V n=coat.n;
        V k=key();
        F mu=sat(-dot(n,d)),day=sat(dot(n,k));
        F sky=sat(dot(contact.up,k)+.12f);
        F l=day*light.vis*smooth(-.115f,.047f,dot(contact.up,k));
        F cavity=sat(.93f-.47f*joint+.084f*fleck+.113f*grain+.21f*chips-.28f*sat(-z));
        V half=norm(k-d);
        F glint=pow4(pow4(sat(dot(half,n))));
        if(f.id==2){
            // A particulate disk response. Fresher exposed fragments
            // have higher single-scattering albedo than weathered mare.
            F dust=sat(.38f+.553f*steep+.14f*coarse+.176f*chips-.297f*joint);
            // The same exposed bed and ejecta history as the fines at
            // the foot of the block. Dust matures most rapidly on old
            // flat iron-rich surfaces. Fracture and freshly exposed
            // feldspar lift the albedo of the adjacent scar.
            F mare=.47f-.32f*section.age;
            F reset=.52f*coat.lens+.18f*section.age;
            F maturity=.36f;
            if(f.evolution.table||cinder::Land::on()){
                auto bed=uplands::read(f,contact.dp,contact.up);
                mare=bed.mare;
                reset=sat(reset+.83f*bed.fresh+.19f*bed.fault);
                maturity=bed.soil*bed.age+.42f*bed.iron;
            }
            F mature=maturity*(.38f+.62f*dust);
            F fresh=sat(.71f*reset+.43f*coat.lens+.306f*chips-.42f*mature);
            F lum=sat((.227f+.495f*mineral+.093f*dust+.253f*fresh+.109f*coat.lens+.068f*coarse)
                      *hi(.48f,1.153f-.204f*mare-.327f*mature));
            F w=.091f+.277f*lum+.306f*sq(lum);
            F backScatter=sat(.726f+.087f*fresh-.163f*mare+.042f*grain);
            F distribution=.247f+.056f*mare-.021f*fresh;
            F cosine=dot(n,k);
            F sigma=(.128f+.108f*dust+.073f*sat(cone*43.f))*sqrtF(sat(1-sq(cosine)));
            F incidence=.682f*day+.159f*(sat(cosine-1.732f*sigma)+sat(cosine+1.732f*sigma));
            F reflectance=reflectDisk(w,backScatter,distribution,.071f,mu,incidence,dot(-d,k));
            F sunlight=light.vis*smooth(-.115f,.047f,dot(contact.up,k));
            reflectance=reflectance*sunlight;
            V tint=mix(V(1.03f,.983f,.935f),V(.94f,.99f,1.075f),
                       sat(.319f-.503f*mature+.73f*fresh+.17f*coarse));
            F glimmer=.034f*sq(glint)*sat(fleck*3.f+.37f)*sunlight*(1-.83f*dust);
            F irradiance=sqrtF(hi(0,reflectance));
            float stamp;std::memcpy(&stamp,&time,sizeof(float));
            V returnLight=regolith::secondary(f,contact,h,d,n,f.level+contact.field.bed,w,backScatter,distribution,mu,
                                  .028f+.064f*dust,tint,light.open,stamp);
            V bulk=tint*lum;
            // The same disk irradiance reaches loose fragments and the
            // surrounding regolith. A down-facing facet also sees its
            // sunlit bed. Blend against terrain occlusion at the foot.
            F bed=sat(.49f-.49f*dot(n,contact.up));
            F skyView=sat(.28f+.72f*steep)*light.open;
            F cavityLight=light.hit+.521f*sky*bed*sunlight;
            V indirect=V(.0036f,.0047f,.0077f)*(skyView*sky)
                       +V(.373f,.319f,.271f)*hi(0,cavityLight)*shadeworld::watts();
            V direct=tint*(irradiance+glimmer)*shadeworld::displayGain();
            V through=lunarpass::transmission(contact.up,f.level+contact.field.bed);
            V baseLight=(direct*direct+bulk*bulk*indirect)*through+returnLight;
            if(shared)baseLight=baseLight+mineralLight::stone(d,near,n,.46f+.26f*dust,bulk*bulk);
            return regolith::response(baseLight)*(.547f+.453f*cavity);
        }
        {
            // Weathering follows the adjacent shield. Ash and oxide
            // accumulate in the cool, porous rind. Young vitreous faces
            // keep a lower diffuse albedo and a narrower return.
            F pores=smooth(.21f,.62f,-chips+.36f*coarse);
            F vesicles=hi(coat.lens,pores*sat(.28f+.31f*fleck+.16f*grain));
            F oxidation=section.age,clinker=.38f,source=.39f;
            if(f.evolution.table){
                auto rock=paleo::sample(*f.evolution.table,contact.up);
                oxidation=sat(.27f*section.age+.47f*(1.f-rock.snow)+.41f*rock.ridge-.18f*rock.trough);
                clinker=rock.strain;
                source=sat(.64f*rock.activity+.36f*rock.heat);
            }
            F ferric=smooth(.17f,.84f,oxidation+.317f*coarse-.131f*chips-.23f*coat.polish);
            V vitreous=mix(V(.037f,.054f,.084f),V(.191f,.205f,.232f),mineral);
            V russet=mix(V(.119f,.093f,.107f),V(.441f,.316f,.244f),mineral);
            V stone=mix(vitreous,russet,ferric);
            F worn=smooth(.14f,.72f,.624f*coarse-.34f*chips+.33f*fleck+.22f*grain+.31f*steep);
            stone=mix(stone,V(.487f,.371f,.267f),worn*sat(.426f*clinker+.317f*oxidation));
            stone=stone*hi(.34f,.877f+.246f*clinker-.376f*vesicles+.139f*fleck);
            F deposit=smooth(.666f,.957f,.44f*mineral+.336f*steep+.27f*clinker+.194f*chips);
            V albedo=mix(stone*stone,V(.196f,.172f,.126f),deposit*(1.f-source));
            F alpha=hi(.219f,.416f+.231f*vesicles+.143f*sat(cone*81.f)-.175f*coat.polish);
            F a2=sq(alpha);
            auto scatter=[&](V star){
                V centre=norm(star-d);
                F nl=sat(dot(n,star)),nh=sat(dot(n,centre));
                F nv=hi(.033f,mu);
                F nvProj=sqrtF(a2+(1.f-a2)*sq(nv));
                F nlProj=sqrtF(a2+(1.f-a2)*sq(nl));
                F visibility=.5f/hi(.005f,nl*nvProj+nv*nlProj);
                F grazing=1.f-sat(dot(star,centre));
                F fresnel=.038f+.962f*grazing*pow4(grazing);
                F normal=a2/sq(1.f+(a2-1.f)*sq(nh));
                F lens=normal*visibility*fresnel*(1.f-.651f*vesicles);
                return (albedo*(1.f-fresnel)+V(lens,lens,lens))*nl;
            };
            F altitude=f.level+contact.field.bed;
            F elevation=dot(contact.up,k);
            F current=smooth(-.115f,.047f,elevation);
            V direct=scatter(k)*(light.vis*current)*shadeworld::watts();
            F opening=light.open*sat(.5f+.5f*dot(n,contact.up));
            V shortwave=direct+albedo*((.073f*opening+.276f*light.hit)*current)*shadeworld::watts();
            if(volcanism::valid()){
                auto region=volcanism::sample(contact.up,f.now);
                auto m=spectral::Vesper::mixture(region);
                F hgt=hi(0.f,altitude*1.e-6f-spectral::Vesper::datum);
                V beam=spectral::Vesper::sunlight(m,hgt,elevation);
                V sky=spectral::Vesper::ambient().light(hgt,elevation);
                float tau=atmosphere::fields[0].fraction(f.now);
                auto gas=met::sphere<true>(atmosphere::fields[0],atmosphere::basalt,tau,contact.up,altitude*1.e-6f);
                V ambient=sky*(.781f*opening)+V(.035f,.023f,.019f)*light.hit;
                shortwave=direct*beam*(.154f+.958f*gas.light)+albedo*ambient*shadeworld::watts();
                V second=V(shadeworld::illumination(1).direction.single());
                F elev=dot(contact.up,second);
                F red=smooth(-.04f,.031f,elev);
                if(any((red>0.f)&(dot(n,second)>0.f))){
                    F shadow=smooth(.6f,.289f,elev)*red;
                    F visible=1.f;
                    if(any(shadow>0.f)){
                        auto geom=shadeworld::query(f,contact,h,1);
                        visible=mix(1.f,geom.vis*(.43f+.57f*geom.open),shadow);
                    }
                    V warm=spectral::Vesper::sunlight(m,hgt,elev)*V(.154f,.077f,.042f);
                    shortwave=shortwave+warm*scatter(second)*(visible*red)*shadeworld::companion();
                }
            }
            shortwave=shortwave+albedo*(nightfall::starlit(n,contact.up,3)+nightfall::skyglow(f,contact.dp,n,contact.up))*light.open;
            if(f.emitters)
                shortwave=shortwave+beacons::illuminate(f,-d,n,near,near*pixel,albedo,alpha);
            // The stellar losses were applied at incidence. A finite
            // lamp reaches this surface through its own visibility test.
            if(shared)shortwave=shortwave+mineralLight::stone(d,near,n,alpha,albedo);
            // The incident dust column attenuates only the shortwave
            // paths. Local thermal transport stays on this side of it.
            V patch=(n-contact.up*dot(n,contact.up))*(1.134f*radius);
            F footprint=hi(near*pixel,.236f*radius);
            auto main=igneous::tube(f,contact,n,footprint,altitude,time,8,patch);
            auto lower=igneous::tube(f,contact,n,footprint,altitude,time,10,patch);
            F radiant=hi(main.aperture*main.heat,lower.aperture*lower.heat);
            F exposure=sat(.177f+.46f*source+.178f*seed-.31f*z+.216f*chips+.491f*radiant);
            F heat=653.f+exposure*(757.f*coat.vent+93.f*grain+133.f*vesicles+307.f*radiant);
            V apron=substrate.receive(contact.up,n,d,mu,albedo,alpha,vesicles,cavity,heat);
            V glow=igneous::incandescent(heat);
            F floor=smooth(8680.f,7270.f,altitude)*sat(.49f-.49f*dot(n,contact.up));
            F energy=sqrtF(hi(0,floor*(.023f+sq(radiant))));
            V heated=igneous::incandescent(1238.f+201.f*radiant)*energy;
            V bounce=(main.indirect+lower.indirect)*V(1.41f,1.206f,.873f);
            // The analytic ribbons already resolve two narrow hot
            // sources in this hemisphere. Do not count them twice.
            V discrete=bounce*bounce;
            V ground=V(hi(discrete.x,apron.x),hi(discrete.y,apron.y),hi(discrete.z,apron.z));
            bounce=bounce+heated*V(.763f,.64f,.58f);
            V cool=skylight::display(shortwave*sq(cavity)+mix(bounce*bounce,ground,substrate.weight));
            return cool+glow*1.14f;
        }
    }
    inline V crystalFace(const Frame& f,const Horizon* h,V d,V normal,V local,V axis,F near,F far,F radius,F seed,
                  F alpha,F pixel,const Tile& tile,F owner,F time,F primary,V* deposited)const{
        Ray ray(f,d,pixel);
        Point point=ray.at(near);
        Intersection contact{};
        contact.dp=point.dp;
        contact.up=norm(V(f.up)+point.dp*(1/f.r));
        contact.field.bed=point.delta+f.clearance;
        contact.coverage=alpha;
        contact.t=near*1.e-6f;
        shadeworld::Lighting light;
        light=shadeworld::query(f,contact,h);
        light.vis=light.vis*primary;
        F cone=near*pixel*(1/hi(radius,.0001f));
        V p=local+V(seed*6.17f,seed*3.37f,seed*5.49f);
        F coarse=noise(p*2.83f);
        F chips=noise(p*12.61f)*smooth(.113f,.018f,cone);
        F fleck=noise(p*51.7f)*smooth(.026f,.006f,cone);
        F grain=noise(p*219.4f)*smooth(.0067f,.0015f,cone);
        F z=dot(local,axis);
        F rim=hi(.031f,3.8f*cone);
        F bed=z*2.37f+.191f*coarse+.073f*chips+.021f*fleck;
        F seam=absF(noise(p*2.917f+V(chips*.27f,coarse*.153f,grain*.071f))+.19f*fleck+.094f*chips);
        F joint=bell(seam/rim)*(.031f/rim);
        joint=joint*sat(.79f+.51f*coarse+.31f*chips);
        F mineral=sat(.26f+.37f*seed+.383f*coarse+.27f*chips+.17f*fleck+.21f*grain);
        F steep=sat(dot(normal,axis));
        V tangent=norm(cross(normal,V(.377f,-.932f,.223f)));
        V n=norm(normal+tangent*(.199f*chips+.233f*fleck+.14f*grain)+cross(normal,tangent)*(.19f*coarse-.139f*chips+.104f*grain));
        V k=key();
        F mu=sat(-dot(n,d)),day=sat(dot(n,k));
        F sky=sat(dot(contact.up,k)+.12f);
        F l=day*light.vis*smooth(-.115f,.047f,dot(contact.up,k));
        F cavity=sat(.93f-.47f*joint+.084f*fleck+.113f*grain+.21f*chips-.28f*sat(-z));
        V half=norm(k-d);
        F glint=pow4(pow4(sat(dot(half,n))));
        // Compact ice retains enough transparency for an actual second
        // interface to matter. Follow one internal reflection where a ray
        // exceeds the critical angle at the far side.
        V entry=norm(mix(normal,n,.243f));
        entry=sel(dot(entry,d)<-.001f,entry,normal);
        V inner=iceflow::inward(d,entry);
        crystal::Path path{local,d,entry,F(0),F(0),V(0)};
        F cleft=1;
        V scarSite=local+V(3.71f*seed,6.11f*seed,1.31f*seed);
        F scar=noise(scarSite*3.27f);
        for(int i:tile.solids){
            auto chosen=absF(owner-float(i))<.5f;
            if(!any(chosen))continue;
            auto pth=crystal::refract(blocks[i],local,inner,cone,mask(alpha,chosen));
            path.point=sel(chosen,pth.point,path.point);
            path.out=sel(chosen,pth.out,path.out);
            path.normal=sel(chosen,pth.normal,path.normal);
            path.metres=sel(chosen,pth.metres,path.metres);
            path.bounced=sel(chosen,pth.bounced,path.bounced);
            path.bands=sel(chosen,pth.bands,path.bands);
            cleft=sel(chosen,blocks[i].cleft(local,scar),cleft);
        }
        F terminator=smooth(-.162f,.088f,dot(contact.up,k));
        V across=norm(cross(axis,V(.822f,.29f,-.175f)));
        V transverse=cross(axis,across);
        V a=norm(axis*.256f+across+transverse*(seed-.5f));
        V b=norm(axis*.571f+transverse-across*(seed*.68f));
        F travel=path.metres/hi(.00001f,radius);
        F vein=crystal::stratum(local,inner,a,.397f*(seed-.5f),travel,cone,seed);
        F caps=crystal::stratum(local,inner,b,-.217f+.54f*seed,travel,cone,seed+.67f);
        F seamWidth=.013f+.53f*cone;
        F chink=smooth(.99f,.08f,cleft/seamWidth)*(.013f/seamWidth);
        F flake=smooth(.066f,.008f,cleft)*smooth(.18f,.049f,cone)*sat(.69f+.47f*chips+.41f*coarse);
        F fracture=sat(vein+.68f*caps+.687f*flake);
        F air=sat(.348f+.17f*seed+.31f*chips+.24f*fleck+.124f*grain+.271f*coarse+.47f*fracture);
        F buried=sat(.37f-seed-.62f*z+.3f*coarse);
        // Intersect the actual local bed beneath this face. The buried
        // brine and refrozen margins follow a sloping contact instead
        // of a horizontal band at a prescribed crystal height.
        F pixelSize=hi(.00007f,near*pixel);
        F floor=evaluate<false>(f,point.dp,near,pixelSize).bed;
        F gap=hi(0.f,contact.field.bed-floor)/hi(.00001f,radius);
        F contactBand=crystal::blendInterval(.163f+.089f*coarse+.036f*chips+cone,.002f,gap);
        F bond=crystal::blendInterval(.091f+cone,.005f,gap);
        F run=smooth(.69f,.058f,gap);
        F cut=dot(local,across),turn=dot(local,transverse);
        F coreBand=noise(V(2.51f*cut+seed,3.717f*turn-3.52f*seed,
                         8.19f*z+.62f*cut+.31f*coarse));
        F sheets=noise(V(4.5f*cut+.37f*chips,4.14f*turn-.62f*z,
                         32.7f*z+2.7f*cut+1.93f*coreBand))*smooth(.059f,.011f,cone);
        F chalk=sat(.153f+.63f*seed+.71f*coreBand+.282f*sheets+.239f*chips+.29f*fracture);
        F salt=.39f,stress=.52f;
        if(f.evolution.table){
            auto record=paleo::sample(*f.evolution.table,contact.up);
            salt=record.salt;stress=record.strain;
        }
        F snowMass=.65f;
        if(glaciology::valid()){
            auto cell=glaciology::sample(contact.up,f.now);
            snowMass=crystal::mantle(cell);
        }
        F old=sat(.115f+.655f*buried+.32f*salt+.21f*stress+.368f*run);
        F sediment=sat(smooth(.45f,.833f,old+.24f*coreBand+.13f*sheets)*(.19f+.81f*run)+.31f*joint);
        F bubbles=.023f+.612f*sq(air)+.568f*fracture+1.92f*sq(chalk)+.585f*contactBand;
        auto slab=iceflow::slab(bubbles,hi(.0001f,path.metres),.093f+.73f*old+1.42f*sediment);
        V rear=d*near+(path.point-local)*radius;
        F zenith=dot(contact.up,k);
        F skylight=sat(.53f+.47f*zenith)*terminator;
        F rimLight=sat(dot(path.normal,k))*light.vis*terminator*shadeworld::watts();
        F spread=.043f+.126f*air+.064f*path.bounced;
        F straight=hi(path.bands.x,hi(path.bands.y,path.bands.z))*smooth(.018f,.177f,slab.clear.z)*sat(alpha*4);
        V ambient=V(.156f,.237f,.341f)*(skylight*light.open)+V(.379f,.497f,.604f)*light.hit+V(.001f,.002f,.004f)*nightfall::left(dot(contact.up,k));
        if(ephemeris::enabled())ambient=ambient*shadeworld::watts();
        ambient=ambient+nightfall::starlit(n,contact.up,4)*light.open;
        V front=ambient+V(.916f,.982f,1.072f)*((.13f+.87f*day)*light.vis*terminator)*shadeworld::watts();
        V back=ambient+V(1.09f,1.023f,.923f)*rimLight;
        V incoming=crystal::outsideWorld(f,rear,contact.up,path.out,spread,near*pixel+spread*path.metres,
                                          terminator,skylight,straight);
        V direct=iceflow::linear(incoming);
        V bulk=slab.reflectance*front+(slab.transmittance-slab.clear)*back;
        V internal=mix(V(.193f,.482f,.607f),V(.552f,.672f,.697f),chalk)*mix(ambient*.66f,back,.328f);
        V exit=internal+(direct-internal)*path.bands;
        bulk=bulk+slab.clear*exit;
        // Fresnel return and a narrow lobe from prism faces. Forward
        // scattering is strongest in sun-facing inclusions.
        F cosine=sat(-dot(entry,d));
        V reflection=d-entry*(2*dot(d,entry));
        V dome=skylight::mirror(f,contact.dp,contact.up,entry,reflection,f.level+contact.field.bed,spread);
        V refl=mix(V(.438f,.568f,.681f)*(.037f+.963f*skylight),dome,smooth(-.32f,.21f,dot(reflection,contact.up)));
        F fres=iceflow::fresnel(cosine)/(1+.46f*air);
        V crystal=mix(bulk,iceflow::linear(refl),fres);
        F forward=sat(dot(d,k));
        F glow=pow4(forward)*terminator*light.vis*shadeworld::watts();
        crystal=crystal+V(.121f,.527f,.759f)*((fracture+.16f*joint)*(.17f*skylight+.63f*glow));
        F upward=dot(n,contact.up);
        F fold=smooth(-.32f,.14f,upward);
        F crust=sat(.31f+.46f*coreBand+.57f*chips+.213f*grain+.39f*joint+.19f*fleck);
        F shoulder=crystal::blendInterval(.036f,.12f+cone,gap)*crystal::blendInterval(.28f+.153f*coarse+cone,.041f,gap);
        F frost=sat(smooth(.297f,.907f,upward+.451f*crust+.26f*chalk-.13f)
                 +shoulder*(.237f+.549f*crust)+.137f*chalk*fold);
        V snow=V(.917f,.971f,1.021f)*front*(.886f+.14f*mineral+.103f*grain);
        F edge=sat(fracture*.83f+joint*.34f);
        V tint=mix(V(.632f,.764f,.927f),V(.987f,1.049f,.852f),smooth(.094f,.899f,seed+.24f*coreBand));
        tint=mix(tint,V(.861f,.92f,.984f),sat(.21f*chalk+.17f*fracture));
        V clean=crystal*tint;
        V grit=V(.601f,.465f,.324f)*(.41f*ambient+.31f*front);
        V silty=mix(clean,grit,sediment*.674f);
        F layer=smooth(.034f,.003f,cone)*smooth(.617f,.913f,absF(.72f*coreBand+.61f*sheets));
        V mixed=mix(silty,snow,hi(frost,hi(edge*.431f,.44f*layer)));
        // Pressure-packed firn creeps partway up the feet. Its exposed
        // edge varies with actual snow load and broken surface relief.
        F base=sat(.57f+.26f*seed+.48f*coarse+.47f*chips+.26f*fleck+.21f*sheets);
        F apron=(.089f+.221f*base)*(.37f+.914f*snowMass);
        F width0=.031f+.88f*cone;
        F wet=crystal::blendInterval(apron+width0,apron-width0,gap);
        F refrozen=sat(wet*(.92f+.25f*base-.36f*sediment));
        V crustLight=V(.814f,.918f,.994f)*(ambient+front*.652f)*(.97f+.283f*chips+.168f*fleck+.168f*grain);
        F brim=crystal::blendInterval(2.764f*width0,.33f*width0,absF(apron-gap));
        F dirty=brim*sat(.149f+.43f*sediment+.312f*chips+.214f*fleck);
        mixed=mix(mixed,V(.23f,.32f,.398f)*front,dirty);
        mixed=mix(mixed,crustLight,refrozen*.927f);
        mixed=mixed*(1.f-.145f*contactBand-.189f*bond-.49f*chink)
              *(.89f+.127f*cavity+.168f*coreBand+.131f*sheets);
        F hotspot=pow4(glint);
        V shine=V(.917f,.971f,1.052f)*(hotspot*(.208f+.881f*sq(hotspot))*l)*shadeworld::watts();
        V energy=mixed*(.87f+.13f*cavity)+shine;
        V unlit=iceflow::display(energy);
        if(!deposited)return unlit;
        V albedo=mineralLight::ice(hi(frost,hi(edge*.431f,.44f*layer)));
        V add=mineralLight::stone(d,near,n,.39f+.394f*frost,albedo);
        V lit=iceflow::display(energy+add*(.87f+.13f*cavity));
        *deposited=mineralLight::delta(unlit,lit);
        return lit;
    }
    inline F obstruction(const Tile& tile,int x,int y,V d,F pixel,F bound,F owner,F weight)const{
        if(tile.shadows.empty()||!any(weight>0.f))return F(0);
        F blocker=0,pixelSize=bound*pixel;
        V receiver=d*bound;
        for(int i:tile.shadows){
            const auto& b=blocks[i];
            if(!b.shade.row(y)||!b.shade.packet(x))continue;
            auto test=(blocker<1.f)&(weight>0.f)&(absF(owner-float(i))>.5f);
            if(!any(test))continue;
            F cover=b.shadow(receiver,pixelSize,mask(weight,test));
            blocker=hi(blocker,mask(cover,test));
        }
        return blocker;
    }
    inline F snowPass(int x,int y,V d,F pixel,F depth,F alpha)const{
        const auto& tile=bins[(y/binHeight)*stride+x/binWidth];
        return 1.f-obstruction(tile,x,y,d,pixel,depth*1.e6f,F(-1),alpha);
    }
    IN_ROCKS void draw(const Frame& frame,const Horizon* h,int x,int y,V d,F pixel,V& color,F& depth,F time)const
#ifdef PART_ROCKS
    {
        const auto& tile=bins[(y/binHeight)*stride+x/binWidth];
        if(tile.solids.empty()&&tile.shadows.empty()&&tile.local.empty())return;
        const bool shared=metropolis::worldLamps(frame.id);
        V kept(0);
        if(shared)kept=mineralLight::bedPower(depth);
        F terrain=depth*1.e6f;
        if(frame.id==4&&!tile.solids.empty()){
            crystal::Apron apron;
            V ground=d*terrain;
            for(int i:tile.solids){
                const auto& b=blocks[i];
                if(!b.screen.row(y)||!b.screen.packet(x))continue;
                apron.receive(b,frame,ground,terrain*pixel);
            }
            if(apron.sampled&&any(apron.activity()>0.f)){
                const bool built=crystal::Built::known;
                color=built?sel(crystal::Built::bare>.5f,apron.light(color),color):apron.light(color);
                F lift=apron.advance(d,terrain);if(built)lift=lift*crystal::Built::bare;
                terrain=terrain-lift;
                depth=sel(lift>0.f,terrain*1.e-6f,depth);
            }
        }
        auto diffuse=[&](F bound,V normal,F owner,F weight){
            F horizon=0;
            if(tile.local.empty()||!any(weight>0.f))return horizon;
            V receiver=d*bound;
            for(int i:tile.local){
                auto& cap=shelters[i];
                auto& b=blocks[cap.index];
                horizon=hi(horizon,cap.portion(b,receiver,normal,pixel*bound,weight,owner));
            }
            return horizon;
        };
        auto obscured=[&](F bound,F owner,F weight){
            return obstruction(tile,x,y,d,pixel,bound,owner,weight);
        };
        auto shadowed=[&](V input,F bound,F owner,F weight,V local){
            if(!any(weight>0.f))return input;
            F blocker=obscured(bound,owner,weight);
            F horizon=diffuse(bound,V(frame.up),owner,weight);
            if(!any((blocker>0.f)|(horizon>0.f)))return input;
            // Where a mountain hides the primary star, keep indirect light.
            Ray ray(frame,d,pixel);
            F where=lo(bound,68000.f);
            auto q=ray.at(where);
            Intersection hit{};
            hit.dp=q.dp;
            hit.up=norm(V(frame.up)+q.dp*(1/frame.r));
            hit.field.bed=q.delta+frame.clearance;
            hit.t=where*1.e-6f;
            // A diffuse-only obstruction still needs the terrain's
            // direct visibility to estimate the unblocked fraction.
            hit.coverage=hi(blocker,horizon);
            auto sky=shadeworld::query(frame,hit,h);
            F exposure=smooth(-.11f,.087f,dot(hit.up,key()));
            V cut=frame.id==2?V(.846f,.813f,.77f):V(.504f,.614f,.651f);
            // The final terrain receiver includes all refracted and
            // uncovered light. The layer sweep has already assigned its
            // correct surviving fraction. Do not mask coverage twice.
            V pass=V(1)-cut*(blocker*sky.vis*exposure);
            // The underlying slope has already integrated both stars,
            // sky and surrounding rock. Estimate its diffuse share
            // from the exposed incidence, keeping forward light
            // through ice and local emission on the volcanic floor.
            F lit=sat(dot(hit.up,key()))*(1.f-blocker)*sky.vis*exposure;
            F opacity=frame.id==2?F(.95f):frame.id==3?F(.59f):F(.71f);
            F diffuseShare=opacity/(1.f+1.77f*lit);
            F skyPass=sqrtF(hi(0.f,1.f-horizon*diffuseShare));
            V swept=(input*pass)*skyPass;
            if(!shared)return swept;
            // Keep the finite lamp independent of both the direct
            // stellar cut and the reduction in visible diffuse sky.
            V preserved=mineralLight::filter(input,pass*skyPass,local);
            return sel((local.x+local.y+local.z)>0.f,preserved,swept);
        };
        // Distance and silhouette coverage leave part of the footprint
        // open. March from the front until each pixel is opaque or the
        // next receiver is terrain. A barely present flake cannot replace
        // a fully covered ledge. Each receiver sees its own occluders.
        F lower=0,transmission=1,previous=-1;
        V sum(0);
        for(size_t layer=0;layer<tile.solids.size();++layer){
            V normal(0,1,0),local(0),axis(0,1,0);
            F distance=terrain,exit=1,alpha=0,radius=1,seed=0,owner=-1;
            for(int i:tile.solids){
                const auto& b=blocks[i];
                if(!b.screen.row(y)||!b.screen.packet(x))continue;
                F enter=0,far=0,cover;V surface(0);
                // A layer can never see its own previous entrance as
                // a second surface. Do not weather its entire ray twice.
                F end=distance;
                if(layer){
                    auto open=(lower<terrain)&(absF(previous-float(i))>.5f);
                    if(!any(open))continue;
                    end=mask(end,open);
                }
                b.cast(d,pixel,terrain,enter,far,surface,cover,end,lower);
                auto visible=(cover>0)&(enter>lower)&(enter<distance);
                if(!any(visible))continue;
                distance=sel(visible,enter,distance);exit=sel(visible,far,exit);
                alpha=sel(visible,cover,alpha);owner=sel(visible,float(i),owner);
                seed=sel(visible,b.seed,seed);radius=sel(visible,b.scale,radius);
                normal=sel(visible,surface,normal);axis=sel(visible,V(b.up),axis);
                V p=(d*enter-V(b.centre))*(1.f/b.scale);
                local=sel(visible,p,local);
            }
            if(!any(alpha>0.f))break;
            distance=sel(alpha>0,distance,1.f);
            F weight=transmission*alpha;
            V lit;
            if(frame.id==4){
                V part(0);
                F through=1.f-obscured(distance,owner,weight);
                lit=crystalFace(frame,h,d,normal,local,axis,distance,exit,radius,seed,alpha,pixel,tile,owner,time,
                                through,shared?&part:nullptr);
            }else{
                F primary=obscured(distance,owner,weight);
                F skylight=diffuse(distance,normal,owner,weight);
                lit=lithic(frame,h,d,normal,local,axis,distance,exit,radius,seed,alpha,pixel,tile,owner,time,
                           primary,skylight,shared);
            }
            sum=sum+sel(weight>0.f,lit*weight,V(0));
            F residual=transmission*(1.f-alpha);
            depth=sel((transmission>std::nextafter(.52f,0.f))&(residual<.52f),distance*1.e-6f,depth);
            transmission=residual;
            auto again=(alpha>0.f)&(transmission>0.f);
            if(!any(again))break;
            lower=sel(again,distance,terrain);previous=owner;
        }
        // Glacia already included the transmitted beam in its material.
        V background=frame.id==4?color:shadowed(color,terrain,-1.f,transmission,kept);
        color=sum+background*transmission;
    }
#else
    ;
#endif
};
} // namespace peri::geo::strata

