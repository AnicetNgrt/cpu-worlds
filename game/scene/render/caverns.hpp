#pragma once
#include "parts.hpp"
#include "void-store.hpp"
// The exterior and interior use a single signed volume. The ordinary
// terrain is its basement. Subtracting the hydraulic void preserves
// the far landscape and skylight seen through a natural arch.
namespace peri::caverns {
// Directional single scattering in the voxel cells. The largest
// projection of the stellar vector chooses a face-to-face sweep.
// This field is fixed in world coordinates and reused for all views.

// The zero set of a trilinearly interpolated distance cell is a cubic
// along the ray. Enumerate only cells crossed by that set, then group
// conservative projected boxes by worker packet. There is no meshing:
// both sides of each wall retain the same scalar field as collision.
struct Face {
    float x,y,z;
    float base,dx,dy,dz,xy,xz,yz,xyz;
};
struct Slab {
    struct Bound {
        int index,left,right,top,bottom;
        float start;
    };
    struct Candidate { float start; int index; int y0,y1; };
    int cols=0;
    std::vector<std::vector<Candidate>> bins;
    std::vector<Bound> bounds;
    std::vector<Face> cells;
    Vec front{};
    const Face* faces=nullptr;
    void build(const uint32_t* volume){
        cells.clear();
        for(int y=0;y<ny-1;y++)for(int z=0;z<nz-1;z++)for(int x=0;x<nx-1;x++){
            const uint32_t* layer=volume+y*slice+z*nx+x;
            auto at=[&](int k){return int(layer[k]&65535)-32768;};
            int a=at(0);
            if(a>772||a< -772)continue;
            int b=at(1),c=at(slice),e=at(slice+1),d=at(nx),f=at(nx+1),g=at(nx+slice),h=at(nx+slice+1);
            if(std::min(std::min(std::min(a,b),std::min(c,d)),std::min(std::min(e,f),std::min(g,h)))>0||
               std::max(std::max(std::max(a,b),std::max(c,d)),std::max(std::max(e,f),std::max(g,h)))<0)continue;
            cells.push_back({float(x),float(y),float(z),float(a),float(b-a),float(c-a),float(d-a),
                float(a-b-c+e),float(a-b-d+f),float(a-c-d+g),float(h-e-f-g+b+c+d-a)});
        }
    }
    void project(const Camera& view,const Site& q,Vec o,int left,int right,int first,int last,const std::vector<Face>& cells){
        faces=cells.data();
        cols=(view.w+15)/16;
        bins.resize(cols*((view.h+7)/8));
        for(auto& bin:bins)bin.clear();
        bounds.clear();
        front=view.forward;
        auto map=[&](Vec r){
            auto dot3=[&](const double* m){return float(m[0]*r.x+m[1]*r.y+m[2]*r.z);};
            float h=dot3(q.b);
            return Vec{dot3(q.a)+h*float(q.rise),h,dot3(q.c)+h*float(q.cross)};
        };
        Vec u=map(view.right),v=map(view.up),w=map(view.forward);
        auto radius=[](Vec r){return .500011f*(std::abs(r.x)+std::abs(r.y)+std::abs(r.z))+.00037f;};
        float rw=radius(w),ru=radius(u),rv=radius(v);
        float fx=.5f*view.h/view.tanHalf,x0=.5f*view.w,y0=.5f*view.h;
        float ll=(left-x0-1)/fx,rr=(right-x0+1)/fx;
        float tt=(y0-first+1)/fx,bb=(y0-last-1)/fx;
        for(int i=0;i<int(cells.size());i++){
            const auto& c=cells[i];
            float dx=c.x+.5f-o.x,dy=c.y+.5f-o.y,dz=c.z+.5f-o.z;
            auto loc=[&](Vec k){return dx*k.x+dy*k.y+dz*k.z;};
            float z=loc(w),near=z-rw,far=z+rw;
            if(far<=0.f)continue;
            float x=loc(u),y=loc(v);
            if(x-ru>std::max(rr*near,rr*far)||x+ru<std::min(ll*near,ll*far)||
               y-rv>std::max(tt*near,tt*far)||y+rv<std::min(bb*near,bb*far))continue;
            near=std::max(.000001f,near);
            float a=fx/near,b=fx/std::max(far,.000001f);
            float xl=x0+(x-ru)*(x-ru<0?a:b);
            float xr=x0+(x+ru)*(x+ru<0?b:a);
            float yt=y0-(y+rv)*(y+rv<0?b:a);
            float yb=y0-(y-rv)*(y-rv<0?a:b);
            int l=int(std::clamp(xl-1.f,float(left),float(right))),r=int(std::clamp(xr+2.f,float(left),float(right)));
            int t=int(std::clamp(yt-1.f,float(first),float(last))),bottom=int(std::clamp(yb+2.f,float(first),float(last)));
            if(l<r&&t<bottom)bounds.push_back({i,l,r,t,bottom,near});
        }
        // Increasing entry depth gives deterministic traversal and early exit.
        std::sort(bounds.begin(),bounds.end(),[](const auto& a,const auto& b){
            return a.start<b.start||(a.start==b.start&&a.index<b.index);
        });
        for(const auto& item:bounds){
            for(int j=item.top/8;j<=(item.bottom-1)/8;j++)
                for(int i=item.left/16;i<=(item.right-1)/16;i++)
                    bins[i+j*cols].push_back({item.start,item.index,item.top,item.bottom});
        }
    }
    inline F first(int x,int y,V p,V r,V d,F far)const{
        auto& bin=bins[(x/16)+(y/8)*cols];
        F limit=far;
        F speed=dot(d,V(front));
        auto inverse=[](F a){return 1.f/signCopy(hi(.0000001f,absF(a)),a);};
        V inv(inverse(r.x),inverse(r.y),inverse(r.z));
        V l(lo(inv.x,0.f),lo(inv.y,0.f),lo(inv.z,0.f));
        V h(hi(inv.x,0.f),hi(inv.y,0.f),hi(inv.z,0.f));
        for(const auto& item:bin){
            if(!any(limit*speed>item.start-.003f))break;
            if(y<item.y0||y>=item.y1)continue;
            const auto& q=faces[item.index];
            V rel=p-V(q.x,q.y,q.z);
            V t0=V(0)-rel*inv;
            V low=t0+l,high=t0+h;
            F start=hi(.0001f,hi(low.x,hi(low.y,low.z)));
            F end=lo(limit,lo(high.x,lo(high.y,high.z)));
            auto crossing=start<end;
            if(!any(crossing))continue;
            V s=rel+r*start,t=r*(end-start);
            F fxy=q.xy+q.xyz*s.z,fxz=q.xz+q.xyz*s.y,fyz=q.yz+q.xyz*s.x;
            F dx=q.dx+s.y*fxy+s.z*q.xz;
            F dy=q.dy+s.x*fxy+s.z*q.yz;
            F dz=q.dz+s.x*fxz+s.y*q.yz;
            F c0=q.base+s.x*dx+s.y*(q.dy+s.z*q.yz)+s.z*q.dz;
            F c1=dx*t.x+dy*t.y+dz*t.z;
            F c2=t.x*(t.y*fxy+t.z*fxz)+t.y*t.z*fyz;
            F c3=t.x*t.y*t.z*q.xyz;
            auto gap=[&](F a){return c0+a*(c1+a*(c2+a*c3));};
            F a=0,b=1;
            F loGap=c0,hiGap=gap(1.f);
            // A grazing ray may enter and leave through positive faces
            // of one saddle. Include the local minimum if it is inside.
            F discr=c2*c2-3.f*c3*c1;
            F root=sqrtF(discr);
            F denominator=sel(c2>0.f,root+c2,3.f*c3);
            F u=sel(c2>0.f,-c1,root-c2)*inverse(denominator);
            auto critical=(discr>0.f)&(u>0.f)&(u<1.f);
            F atU=gap(u);
            critical=critical&(atU<.000003f);
            hiGap=sel(critical,atU,hiGap);
            b=sel(critical,u,b);
            crossing=crossing&((loGap<.000003f)|(hiGap<.000003f));
            if(!any(crossing))continue;
            // Keep a bracketing pair. A final secant reaches a smooth
            // root even when the interval is split by a cell boundary.
            for(int k=0;k<8;k++){
                F mid=(a+b)*.5f;
                F val=gap(mid);
                auto outside=val>0.f;
                a=sel(outside,mid,a);b=sel(outside,b,mid);
                loGap=sel(outside,val,loGap);hiGap=sel(outside,hiGap,val);
            }
            F fraction=mix(a,b,sat(loGap/hi(.000001f,loGap-hiGap)));
            fraction=sel(c0<.000003f,0.f,fraction);
            F distance=mix(start,end,fraction);
            limit=sel(crossing,lo(limit,distance),limit);
        }
        return limit;
    }
};
// The directional field through the volume intentionally blurs over
// long paths. For cast shadows use the foremost occluder in a separate
// orthographic chart. The two chart axes follow the least oblique
// voxel faces. Projection, depth and support are independent of eye.
struct Sundial {
    static constexpr int scale=2;
    static constexpr float reach=413.f;
    int width=0,height=0;
    Vec u{},v{},z{};
    float bu=0,bv=0;
    std::vector<uint32_t> blockers;
    void warm(const std::vector<Face>& faces,Vec direction){
        float s[3]={direction.x,direction.y,direction.z};
        int k=0;
        for(int i=1;i<3;i++)if(std::abs(s[i])>std::abs(s[k]))k=i;
        int a=(k+1)%3,b=(k+2)%3;
        float length[3]={nx-1,ny-1,nz-1};
        float inv=1.f/std::max(.00001f,std::abs(s[k]));
        float sign=s[k]>0?1.f:-1.f;
        float du=s[a]*inv,dv=s[b]*inv;
        float u0=std::max(0.f,sign*du*length[k])+4.6f;
        float v0=std::max(0.f,sign*dv*length[k])+4.6f;
        bu=u0*scale;bv=v0*scale;
        width=10*scale+int(std::ceil((length[a]+std::abs(du)*length[k])*scale));
        height=10*scale+int(std::ceil((length[b]+std::abs(dv)*length[k])*scale));
        blockers.assign(size_t(width)*height,0u);
        auto axis=[&](int axis,float factor,float shear){
            float g[3]={};
            g[axis]=factor;g[k]=shear;
            return Vec{g[0],g[1],g[2]};
        };
        u=axis(a,scale,-sign*du*scale);v=axis(b,scale,-sign*dv*scale);
        z=axis(k,0,sign);
        // z increases toward the star. Within a voxel, the trilinear
        // scalar field along the beam is the same cubic used by Slab.
        // Isolate its first zero including tangencies at saddle points.
        auto hit=[&](const Face& q,float x,float y,float l,float h){
            float pos[3]{},step[3]{};
            pos[k]=sign*h;pos[a]=x+du*h;pos[b]=y+dv*h;
            step[k]=sign*(l-h);step[a]=du*(l-h);step[b]=dv*(l-h);
            float X=pos[0]-q.x,Y=pos[1]-q.y,Z=pos[2]-q.z;
            float S=step[0],T=step[1],U=step[2];
            float xy=q.xy+q.xyz*Z,xz=q.xz+q.xyz*Y,yz=q.yz+q.xyz*X;
            float dx=q.dx+Y*xy+Z*q.xz,dy=q.dy+X*xy+Z*q.yz,dz=q.dz+X*xz+Y*q.yz;
            float c0=q.base+X*dx+Y*(q.dy+Z*q.yz)+Z*q.dz;
            if(c0<=0.f)return h;
            float c1=dx*S+dy*T+dz*U;
            float c2=S*(T*xy+U*xz)+T*U*yz,c3=S*T*U*q.xyz;
            auto at=[&](float t){return c0+t*(c1+t*(c2+t*c3));};
            float lo=0,hi=1,pl=c0,ph=at(1.f);
            float discr=c2*c2-3.f*c3*c1;
            if(discr>0.f){
                float root=std::sqrt(discr);
                float den=c2>0.f?root+c2:3.f*c3;
                if(std::abs(den)>1e-10f){
                    float t=(c2>0.f?-c1:root-c2)/den;
                    if(t>0.f&&t<1.f&&at(t)<=0.f){hi=t;ph=at(t);}
                }
            }
            if(ph>0.f)return -256.f;
            for(int i=0;i<4;i++){
                float mid=(lo+hi)*.5f,y=at(mid);
                if(y>0.f){lo=mid;pl=y;}else{hi=mid;ph=y;}
            }
            float t=lo+(hi-lo)*(pl/std::max(1e-9f,pl-ph));
            return h+(l-h)*t;
        };
        auto interval=[](float d,float p,float& first,float& last){
            if(std::abs(d)<1e-7f)return p>=0.f&&p<=1.f;
            float a=-p/d,b=(1.f-p)/d;
            first=std::max(first,std::min(a,b));last=std::min(last,std::max(a,b));
            return first<last;
        };
        const float ox=1.f/scale;
        for(auto& q:faces){
            float base[3]={q.x,q.y,q.z};
            float l=sign>0?base[k]:-base[k]-1.f,h=l+1.f;
            int x0=int(std::ceil((base[a]+u0-std::max(du*l,du*h))*scale));
            int x1=int(std::floor((base[a]+1.f+u0-std::min(du*l,du*h))*scale));
            int y0=int(std::ceil((base[b]+v0-std::max(dv*l,dv*h))*scale));
            int y1=int(std::floor((base[b]+1.f+v0-std::min(dv*l,dv*h))*scale));
            uint32_t ceiling=uint32_t((h+256.f)*512.f+.5f);
            for(int j=y0;j<=y1;j++){
                float y=j*ox-v0,lo=l,hi=h;
                if(!interval(dv,y-base[b],lo,hi))continue;
                uint32_t* row=blockers.data()+size_t(j)*width;
                for(int i=x0;i<=x1;i++){
                    if(row[i]>=ceiling)continue;
                    float x=i*ox-u0,first=lo,last=hi;
                    if(!interval(du,x-base[a],first,last))continue;
                    float d=hit(q,x,y,first,last);
                    row[i]=std::max(row[i],uint32_t((d+256.f)*512.f+.5f));
                }
            }
        }
    }
    // The projected circular primary is an ellipse in the shadow
    // coordinates. Cholesky factors below preserve its local Jacobian,
    // including the shear that fits each formation to its hillside.
    float unitDistance=1,xx=1,yx=0,yy=1,cap=1;
    int pitch=0;
    std::vector<uint32_t> high,low;
    void aperture(const Site& q,Vec direction){
        float ax=u.x-u.y*float(q.rise),az=u.z-u.y*float(q.cross);
        float bx=v.x-v.y*float(q.rise),bz=v.z-v.y*float(q.cross);
        xx=std::sqrt(ax*ax+u.y*u.y+az*az);
        yx=(ax*bx+u.y*v.y+az*bz)/xx;
        yy=std::sqrt(std::max(.0001f,bx*bx+v.y*v.y+bz*bz-yx*yx));
        cap=6.91f/std::max(xx,std::sqrt(yx*yx+yy*yy));
        unitDistance=1.f/std::max({std::abs(direction.x),std::abs(direction.y),std::abs(direction.z)});
        // Coherent 8x8 cells with entirely bright or dark neighbours
        // normally need no further work. Store both near and far depth.
        pitch=(width+7)/8;
        int n=(height+7)/8;
        std::vector<uint32_t> a(n*pitch,~0u),b(n*pitch);
        for(int j=0;j<height;j++)for(int i=0;i<width;i++){
            int t=i/8+(j/8)*pitch;
            uint32_t f=blockers[i+j*width];
            a[t]=std::min(a[t],f);b[t]=std::max(b[t],f);
        }
        low.resize(n*pitch);high.resize(n*pitch);
        for(int y=0;y<n;y++)for(int x=0;x<pitch;x++){
            uint32_t l=~0u,h=0;
            for(int j=std::max(0,y-1);j<=std::min(n-1,y+1);j++)
            for(int i=std::max(0,x-1);i<=std::min(pitch-1,x+1);i++){
                l=std::min(l,a[i+j*pitch]);h=std::max(h,b[i+j*pitch]);
            }
            low[x+y*pitch]=l;
            high[x+y*pitch]=h;
        }
    }
    inline F coverage(V p,F cone)const{
        F x=dot(p,V(u))+bu,y=dot(p,V(v))+bv;
        F plane=dot(p,V(z));
        auto active=(x>0)&(x<width-1)&(y>0)&(y<height-1)&(plane>-145.f-reach)&(plane<145.f);
        if(!any(active))return F(0);
        const F base=plane+256.f;
        I tile=addi(toI(lo(width-1,hi(0,x))*.125f),muli(toI(lo(height-1,hi(0,y))*.125f),pitch));
        F top=toF(geo::ecology::word(high.data(),tile))*(1.f/512.f);
        F far=top-base;
        auto possible=active&(top>0)&(far>.018f);
        if(!any(possible))return F(0);
        F bottom=toF(geo::ecology::word(low.data(),tile))*(1.f/512.f);
        F near=bottom-base;
        auto total=(bottom>0)&(near>.412f)&(far<reach*.7f);
        const auto middle=possible&((bottom<.01f)|(near<.413f)|(far>reach*.699f));
        F dark=mask(F(1),total&possible);
        if(!any(middle))return dark;
        auto at=[&](F i,F j){
            i=lo(width-1.001f,hi(0.f,i));j=lo(height-1.001f,hi(0.f,j));
            I a=toI(i),b=toI(j);
            I q=addi(a,muli(b,width));
            auto tap=[&](int add){
                F h=toF(geo::ecology::word(blockers.data()+add,q))*(1.f/512.f);
                F d=h-base;
                F s=smooth(.018f,.412f,d)*smooth(reach,reach*.7f,d);
                return mask(s,h>0.f);
            };
            F u=i-toF(a),v=j-toF(b);
            return mix(mix(tap(0),tap(1),u),mix(tap(width),tap(width+1),u),v);
        };
        F s=at(x,y);
        // 0.0055 radians is the angular radius in LightTransport.
        // Match the second moment of the solar disc with six off-axis
        // probes and one central sample. Include the pixel footprint.
        // Interpolate a conservative blocker distance between tiles.
        F a=lo(pitch-1.001f,hi(0.f,x*.125f-.5f));
        F b=lo((height+7)/8-1.001f,hi(0.f,y*.125f-.5f));
        I ix=toI(a),iy=toI(b),k=addi(ix,muli(iy,pitch));
        F dx=a-toF(ix),dy=b-toF(iy);
        auto limit=[&](int i){
            F stamp=toF(geo::ecology::word(high.data()+i,k))*(1.f/512.f);
            return mask(hi(0.f,stamp-base),stamp>0);
        };
        F dist=mix(mix(limit(0),limit(1),dx),mix(limit(pitch),limit(pitch+1),dx),dy);
        F r2=sq(geo::shadeworld::sourceRadius()*unitDistance*dist)+sq(.472f*cone);
        if(any(middle&(r2>.007f))){
            F r=lo(cap,sqrtF(r2)*.764f);
            F x0=r*xx,y0=r*yx;
            F x1=.5f*x0,y1=.5f*y0+.8660254f*yy*r;
            F x2=-x1,y2=y1-y0;
            F sum=at(x+x0,y+y0)+at(x-x0,y-y0)+at(x+x1,y+y1)+at(x-x1,y-y1)+at(x+x2,y+y2)+at(x-x2,y-y2);
            s=mix(s,(s+sum)*(1.f/7.f),smooth(.007f,.041f,r2));
        }
        return sel(middle,s,dark);
    }
};
struct Optical {
    Sundial shadow;
    Slab slab;
    const Site* site=nullptr;
    Vec source{};
    bool matches(const Site& q,Vec d)const{
        return site==&q&&source.x==d.x&&source.y==d.y&&source.z==d.z;
    }
    std::vector<uint32_t> packed;
    void warm(const Site& q,const uint32_t* sdf,Vec direction){
        if(matches(q,direction))return;
        source=direction;
        slab.build(sdf);
        shadow.warm(slab.cells,direction);
        shadow.aperture(q,direction);
        packed.resize(volume);
        float component[3]={direction.x,direction.y,direction.z};
        int axis=0;
        for(int i=1;i<3;i++)if(std::abs(component[i])>std::abs(component[axis]))axis=i;
        int other=(axis+1)%3,third=(axis+2)%3;
        int stride[3]={1,slice,nx},size[3]={nx,ny,nz};
        int sign=component[axis]>0.f?1:-1;
        float major=std::max(.0001f,std::abs(component[axis]));
        float du=component[other]/major,dv=component[third]/major;
        int iu=int(std::floor(du)),iv=int(std::floor(dv));
        float fu=du-iu,fv=dv-iv;
        int w=size[other],h=size[third];
        std::vector<float> prev(w*h,1.f),curr(w*h);
        auto blend=[](float a,float b,float t){return a+(b-a)*t;};
        auto distance=[&](int i){return int(sdf[i]&65535)-32768;};
        auto pack=[](float f){return uint32_t(std::clamp(int(128.5f+113.f*f),0,255));};
        for(int k=0;k<size[axis];k++){
            int plane=(sign==1?size[axis]-k-1:k)*stride[axis];
            for(int j=0;j<h;j++)for(int i=0;i<w;i++){
                int m=plane+j*stride[third]+i*stride[other];
                auto at=[&](int x,int y){
                    return unsigned(x)>=unsigned(w)||unsigned(y)>=unsigned(h)?1.f:prev[y*w+x];
                };
                int x=i+iu,y=j+iv;
                float light=blend(blend(at(x,y),at(x+1,y),fu),blend(at(x,y+1),at(x+1,y+1),fu),fv);
                int d=distance(m);
                curr[i+j*w]=light*std::clamp(.476f+float(d)*.0042f,0.f,1.f);
                uint32_t value=uint32_t(255.f*light+.5f)<<24;
                if(std::abs(d)<1060&&k>0&&k+1<size[axis]&&i>0&&i+1<w&&j>0&&j+1<h){
                    auto g=[&](int a){return float(distance(m+a)-distance(m-a))*(1.f/512.f);};
                    value|=pack(g(1))|(pack(g(slice))<<8)|(pack(g(nx))<<16);
                }else value|=0x808080u;
                packed[m]=value;
            }
            curr.swap(prev);
        }
        site=&q;
    }
};


// Scanline jobs for one worker share the same fixed optical field and
// camera bins. Keep previous slots alive while a concurrent reader
// retains its plan. Only share optics along the same stellar direction.
struct Plan {
    std::shared_ptr<const Optical> field;
    Slab slab;
    Camera camera{};
    geo::GardenBand range{};
    bool matches(const Camera& v,geo::GardenBand band)const{
        auto same=[](Vec a,Vec b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
        return v.w==camera.w&&v.h==camera.h&&v.tanHalf==camera.tanHalf&&
               v.nearEye[0]==camera.nearEye[0]&&v.nearEye[1]==camera.nearEye[1]&&v.nearEye[2]==camera.nearEye[2]&&
               same(camera.right,v.right)&&same(camera.forward,v.forward)&&same(camera.up,v.up)&&range.same(band);
    }
    static std::shared_ptr<const Plan> acquire(const Camera& view,const Site& q,const uint32_t* grid,
                                               Vec sun,Vec origin,int l,int r,int a,int b){
        auto band=geo::gardenBand.clipped(view.h,view.w);
        band.left=std::min(band.left,l);band.right=std::max(band.right,r);
        band.first=std::min(band.first,a);band.last=std::max(band.last,b);
        static std::mutex lock;
        static std::shared_ptr<Plan> keep[4];
        static unsigned head=0;
        std::lock_guard<std::mutex> hold(lock);
        std::shared_ptr<const Optical> light;
        for(auto& slot:keep)if(slot&&slot->field->matches(q,sun)){
            if(slot->matches(view,band))return slot;
            light=slot->field;
        }
        if(!light){
            auto next=std::make_shared<Optical>();
            next->warm(q,grid,sun);
            light=next;
        }
        auto now=std::make_shared<Plan>();
        now->field=light;
        now->slab.project(view,q,origin,band.left,band.right,band.first,band.last,light->slab.cells);
        now->camera=view;now->range=band;
        keep[head++&3]=now;
        return now;
    }
};
struct Sample { F value,sky,damp,beam;V normal; };
struct View {
    const uint32_t* grid=nullptr;
    const uint32_t* optics=nullptr;
    const Slab* slab=nullptr;
    std::shared_ptr<const Plan> memory;
    Vec a{},b{},c{},up{},origin{};
    float cell=1,fade=1,beamFraction=1;
    Bounds box{},shadowBox{};
    IN_LOFT void init(const Camera& view,int left,int right,int first,int last)
#ifdef PART_LOFT
    {
        if(!atlas.words||view.nearBody!=0)return;
        double eye[3]={view.nearEye[0]*1.e6,view.nearEye[1]*1.e6,view.nearEye[2]*1.e6};
        double radial=eye[0]*eye[0]+eye[1]*eye[1]+eye[2]*eye[2];
        if(radial<9998000.*9998000.||radial>10020100.*10020100.)return;
        double best=7890.*7890.;
        const Site* site=nullptr;
        // Cover the search radius plus the displacement of the mean
        // radial shell. Site separation exceeds two search radii.
        int bin=std::clamp(int((eye[0]/10009000.+1.)*8192.),0,16383);
        for(int k=std::max(0,bin-10);k<=std::min(16383,bin+10);k++)
        for(int j=atlas.first[k];j>=0;j=atlas.next[j]){
            const auto& q=atlas.places[j];
            double d0=eye[0]-q.p[0],d1=eye[1]-q.p[1],d2=eye[2]-q.p[2];
            double d=d0*d0+d1*d1+d2*d2;
            if(d<best){site=&q;best=d;}
        }
        if(!site)return;
        const auto& q=*site;
        auto get=[](const double* p){return Vec{float(p[0]),float(p[1]),float(p[2])};};
        cell=float(q.cell);up=get(q.b);a=get(q.a);c=get(q.c);
        auto h=[&](int i){return q.b[i]-q.a[i]*q.rise-q.c[i]*q.cross;};
        b={float(h(0)),float(h(1)),float(h(2))};
        Vec p={float(eye[0]-q.p[0]),float(eye[1]-q.p[1]),float(eye[2]-q.p[2])};
        Camera local=view;local.pos={};
        box=project(local,0,{-p.x,-p.y,-p.z},cell*158.f);
        shadowBox=project(local,0,{-p.x,-p.y,-p.z},cell*(158.f+1.754f*Sundial::reach));
        if(shadowBox.x1<=0||shadowBox.x0>=view.w||shadowBox.y1<=0||shadowBox.y0>=view.h)return;
        auto dot3=[&](Vec v){return p.x*v.x+p.y*v.y+p.z*v.z;};
        origin={.5f*(nx-1)+dot3(a)/cell,datum+dot3(b)/cell,.5f*(nz-1)+dot3(c)/cell};
        grid=atlas.words+int(q.key)*volume;

        auto sun=key();V ds=this->local(sun);
        // Use the cloud column over the formation. A pilot in another
        // valley viewing this same site receives an identical passage
        // of light over the exposed wall and the shadowed floor.
        float level=float(std::sqrt(q.p[0]*q.p[0]+q.p[1]*q.p[1]+q.p[2]*q.p[2])*1.e-6-10.);
        if(nimbus::water()){
            auto sample=nimbus::Stack(view.time).query(nimbus::uv(V(up)),F(level));
            float vis=nimbus::Stack::direct(sample.overhead,dot(V(up),sun)).v[0];
            beamFraction=std::clamp(.142f+vis*.858f,.142f,1.f);
        }else if(atmosphere::fields[0].valid()){
            float t=atmosphere::fields[0].fraction(view.time);
            float vis=met::planet(0,t,V(up),F(level)).light.v[0];
            beamFraction=std::clamp(.142f+vis*.858f,.142f,1.f);
        }
        memory=Plan::acquire(view,q,grid,Vec{ds.x.v[0],ds.y.v[0],ds.z.v[0]},origin,left,right,first,last);
        optics=memory->field->packed.data();

        slab=&memory->slab;
        float t=std::clamp(float((7890.-std::sqrt(best))/2600.),0.f,1.f);
        fade=t*t*(3-2*t);
    }
#else
    ;
#endif
    inline V local(V d)const{return {dot(d,V(a)),dot(d,V(b)),dot(d,V(c))};}
    inline V world(V p)const{return V(a)*p.x+V(b)*p.y+V(c)*p.z;}
    template<bool full,bool receiveOnly=false> inline Sample sample(V point)const{
        F x=lo(nx-1.001f,hi(0.f,point.x)),y=lo(ny-1.001f,hi(0.f,point.y)),z=lo(nz-1.001f,hi(0.f,point.z));
        I ix=toI(x),iy=toI(y),iz=toI(z);
        I index=addi(ix,addi(muli(iy,slice),muli(iz,nx)));
        F u=x-toF(ix),v=y-toF(iy),w=z-toF(iz);
        I t0=geo::ecology::word(grid,index),t1=geo::ecology::word(grid+1,index);
        I t2=geo::ecology::word(grid+nx,index),t3=geo::ecology::word(grid+nx+1,index);
        I t4=geo::ecology::word(grid+slice,index),t5=geo::ecology::word(grid+slice+1,index);
        I t6=geo::ecology::word(grid+slice+nx,index),t7=geo::ecology::word(grid+slice+nx+1,index);
        Sample result{};
        auto interp=[&](int shift,int bits){
            auto get=[&](I c){return toF(shr(c,shift)&ivec((1<<bits)-1));};
            F a=get(t0),b=get(t1),c=get(t2),d=get(t3);
            F e=get(t4),f=get(t5),g=get(t6),h=get(t7);
            F r0=mix(a,b,u),r1=mix(c,d,u),r2=mix(e,f,u),r3=mix(g,h,u);
            F p0=mix(r0,r1,w),p1=mix(r2,r3,w);
            return mix(p0,p1,v);
        };
        result.value=interp(0,16)*(1.f/256.f)-128.f;
        if constexpr(full||receiveOnly)result.sky=interp(16,8)*(1.f/255.f);
        if constexpr(full){
            result.damp=interp(24,8)*(1.f/255.f);
            t0=geo::ecology::word(optics,index);t1=geo::ecology::word(optics+1,index);
            t2=geo::ecology::word(optics+nx,index);t3=geo::ecology::word(optics+nx+1,index);
            t4=geo::ecology::word(optics+slice,index);t5=geo::ecology::word(optics+slice+1,index);
            t6=geo::ecology::word(optics+slice+nx,index);t7=geo::ecology::word(optics+slice+nx+1,index);
            F gx=interp(0,8),gy=interp(8,8),gz=interp(16,8);
            result.normal=V(gx-128.f,gy-128.f,gz-128.f)*(1.f/113.f);
            result.beam=interp(24,8)*(1.f/255.f);
        }
        return result;
    }
    // The true receiver may be outside the rock bounds, for example
    // when an overhang lies behind the camera and its shadow lies in
    // front. Transfer the solar obstruction along the whole light ray
    // and apply the embedded 24-direction sky integral near contact.
    template<class LaneSet> inline void receive(V p,F cone,LaneSet valid,V& color)const{
        auto close=valid&(absF(p.x-.5f*nx)<nx*.5f+Sundial::reach)&
                         (absF(p.y-.5f*ny)<ny*.5f+Sundial::reach)&
                         (absF(p.z-.5f*nz)<nz*.5f+Sundial::reach);
        if(!any(close))return;
        F height=dot(V(up),key());
        F day=smooth(-.027f,.186f,height);
        F shade=memory->field->shadow.coverage(p,cone);
        F sky=1.f,contact=1.f;
        F seam=lo(lo(p.x,nx-1-p.x),lo(lo(p.z,nz-1-p.z),lo(p.y,ny-1-p.y)));
        auto inside=close&(seam>0.f);
        if(any(inside)){
            const auto q=sample<false,true>(p);
            F amount=mask(smooth(0.f,7.f,seam),inside);
            sky=1.f-.742f*amount*(1.f-sqrtF(q.sky));
            contact=1.f-.453f*amount*smooth(1.84f,-.243f,q.value);
        }
        // Direct illumination carries more red and less blue than the
        // diffuse sky. A small warm return survives even in deep shadow.
        F gain=day*(.814f+.181f*sat(height))*beamFraction;
        V fraction=V(.798f,.736f,.623f)*gain;
        V energy=V(sky,sky,sky)+fraction*(1.f-sky-shade);
        V returned=V(.053f,.042f,.032f)*((1.f-sky)*(1.f+day));
        V t=energy*contact+returned;
        V transfer=V(sqrtF(t.x),sqrtF(t.y),sqrtF(t.z));
        color=mix(color,color*transfer,mask(F(fade),close));
    }
    IN_LOFT void draw(int x,int y,V d,F pixel,V& color,F& depth)const
#ifdef PART_LOFT
    {
        if(!grid||!shadowBox.row(y)||!shadowBox.packet(x))return;
        V p=origin,r=local(d);
        F first=.001f,bound=depth*(1.e6f/cell),last=bound;
        auto limit=[&](F o,F t,float boundary){
            F inv=1.f/signCopy(hi(.000001f,absF(t)),t);
            F a=-o*inv,b=(boundary-o)*inv;
            first=hi(first,lo(a,b));last=lo(last,hi(a,b));
        };
        F t=last;
        if(box.row(y)&&box.packet(x)){
            limit(p.x,r.x,nx-1);limit(p.y,r.y,ny-1);limit(p.z,r.z,nz-1);
            t=any(first<last)?slab->first(x,y,p,r,d,last):last;
        }
        auto hit=t<last;
        auto visible=depth<.0106f;
        if(fade>=1.f)visible=visible&(t>last-.00001f);
        if(any(visible))receive(p+r*bound,pixel*bound,visible,color);
        if(!any(hit))return;
        V pos=p+r*t;
        auto q=sample<true>(pos);
        V smoothG=world(q.normal);
        smoothG=smoothG*(1.f/sqrtF(hi(.000001f,dot(smoothG,smoothG))));
        F eye=sat(.49f+.51f*dot(smoothG,V(up)));
        F coarse=noise(pos*.209f);
        F bedding=pos.y+.128f*pos.x+.084f*pos.z+.462f*coarse;
        F seam=noise(V(pos.x*.069f+pos.z*.019f,bedding*1.217f,pos.z*.081f));
        F weather=noise(pos*.77f);
        F grain=noise(pos*6.37f)*smooth(.67f,.013f,pixel*t);
        F fine=noise(pos*34.7f)*smooth(.088f,.011f,pixel*t);
        F dark=noise(V(pos.x*1.27f,bedding*3.81f,pos.z*1.37f));
        F layer=absF(noise(V(pos.x*.173f+.114f*weather,bedding*1.692f+.131f*grain,pos.z*.063f)));
        F rim=smooth(.151f,.038f,layer)*smooth(1.f,.1f,pixel*t);
        V rough=world(V(.129f*grain+.117f*dark,.117f*dark+.172f*seam-.253f*rim,.129f*fine-.181f*grain));
        V normal=norm(smoothG+rough);
        F incidence=dot(normal,key()),ndv=sat(-dot(normal,d));
        F day=smooth(-.151f,.112f,dot(V(up),key()));
        F sky=sqrtF(q.sky);
        F direct=day*beamFraction*sqrtF(hi(.0f,incidence))*smooth(.063f,.819f,q.beam)*geo::shadeworld::displayGain();
        // Reflected energy entering the portal travels farther along
        // the bedding cavity than the hemispherical sky term. The wall
        // opposite a portal sees the brightest secondary reflection.
        F along=sat(1.f-absF(pos.z-56.f)*.014f);
        F fromWest=smooth(101.f,12.f,pos.x)*along*sat(.331f-dot(normal,V(a)));
        F fromEast=smooth(39.f,128.f,pos.x)*along*sat(.331f+dot(normal,V(a)));
        F portals=sat(fromWest+fromEast)*smooth(41.f,17.f,pos.y);
        F bleed=(1.f-sky)*(.171f+.286f*portals)*day*(.66f+.34f*beamFraction);
        V bounce=mix(V(1.047f,.799f,.56f),V(.651f,.791f,1.091f),eye);
        F exposure=.129f+.101f*eye+.137f*sky+.307f*sky*eye;

        V stone=V(.714f,.657f,.552f),limestone=V(.282f,.211f,.178f);
        F stain=sat(.131f+.34f*q.damp+.216f*seam+.192f*coarse+.192f*weather+.142f*dark);
        V albedo=mix(stone,limestone,stain);
        F mineral=smooth(.3f,.93f,.41f+.292f*grain-.37f*seam+.283f*weather);
        albedo=mix(albedo,V(.894f,.793f,.684f),.273f*mineral);
        F moss=smooth(.22f,.771f,eye)*smooth(.07f,.46f,q.sky)*smooth(.271f,.814f,q.damp+.249f*weather+.24f*grain);
        albedo=mix(albedo,V(.147f,.261f,.083f),moss*.866f);
        V ambient=V(.778f,.874f,1.093f)*exposure*(.173f+.827f*day)+bounce*bleed;
        V body=albedo*(ambient+V(.886f,.831f,.761f)*direct)*hi(.24f,.897f+.146f*weather+.147f*grain+.144f*fine+.083f*dark-.251f*rim);
        body=body+V(.061f,.081f,.112f)*sat(.11f+q.sky)*sq(1.f-ndv);
        F mist=smooth(720.f,6610.f,t*cell);
        body=mix(body,V(.223f,.337f,.514f),mist*.473f);
        F alpha=mask(F(fade),hit);
        color=mix(color,body,alpha);
        F contact=t*(cell*1.e-6f);
        if(fade>=1.f)depth=sel(hit,contact,depth);
        else if(fade>0.f){
            // Preserve a smooth optical column at the survey far edge.
            // Convert expected opacity through the unoccluded air path
            // into a finite equivalent receiver distance.
            F beyond=lo(depth,contact+(.014f*(1.f-fade)/(fade+.000001f)));
            depth=sel(hit,mix(beyond,contact,alpha),depth);
        }
    }
#else
    ;
#endif
};
}
