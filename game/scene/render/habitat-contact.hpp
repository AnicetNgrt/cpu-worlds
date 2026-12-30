#pragma once
#include "parts.hpp"
#include "habitat-rays.hpp"
#include <atomic>
#include <memory>

namespace peri::yard::paths {
// A near receiver integrates the solid angle of the *actual* surrounding
// solids. Only their identities are cached. Neighbouring receivers may
// share a list across an edge but never a normal, distance or visibility.
struct NearField {
    static constexpr float reach=1.24f,pitch=1.f;
    struct Shape {
        Vec center,extent;
        float radius;
        Vec u,v,w,half,tint;
        float falloff,alpha;
        int kind;
        unsigned octants;
        const colonies::Loft* profile;
    };
    struct Bin {
        std::atomic<uint64_t> tag{0};
        std::vector<Shape> list;
    };
    static constexpr unsigned size=32768;
    std::unique_ptr<Bin[]> cells;
    NearField():cells(new Bin[size]){}
    struct Gather {
        Vec point;
        Bin& bin;
        const Scene& scene;
        static void group(void* context,const Tree& tree,Vec base,float overlap){
            auto& g=*static_cast<Gather*>(context);
            Vec center{g.point.x-base.x,g.point.y-base.y,g.point.z-base.z};
            constexpr float rad=reach+.5f*pitch+.002f;
            Range local{{center.x-rad,center.y-rad,center.z-rad},
                        {center.x+rad,center.y+rad,center.z+rad}};
            for(unsigned i=0;i<tree.nodes.size();){
                const auto& node=tree.nodes[i];
                if(!Scene::overlaps(node.range,local)){
                    i=node.count?i+1:node.offset;
                    continue;
                }
                for(unsigned j=0;j<node.count;j++){
                    const auto& b=tree.leaves[node.offset+j];
                    // A clear conservatory is an optical interface. Its
                    // structural frame still contributes to the aperture.
                    if((b.origin<0?-1.f-b.origin:b.origin)==5925374.f)continue;
                    Vec h=b.size;
                    float area=std::max(h.x*h.y,std::max(h.y*h.z,h.x*h.z));
                    if(area<.000021f)continue;
                    float r=std::min(reach,5.75f*std::sqrt(area));
                    Vec q{b.p.x-center.x,b.p.y-center.y,b.p.z-center.z};
                    auto axis=[](Vec v,float len){return Vec{v.x*len,v.y*len,v.z*len};};
                    Vec u=axis(b.u,h.x),v=axis(b.v,h.y),w=axis(b.w,h.z);
                    auto distance=[&](Vec n,float a){
                        float t=std::abs(q.x*n.x+q.y*n.y+q.z*n.z);
                        float spread=.5f*pitch*(std::abs(n.x)+std::abs(n.y)+std::abs(n.z));
                        return std::max(0.f,t-a-spread-.002f);
                    };
                    float a=distance(u,h.x),d=distance(v,h.y),c=distance(w,h.z);
                    if(a*a+d*d+c*c>r*r)continue;
                    float opacity=b.type>1&&colonies::nursery::leaves(b.origin)?.31f:1.f;
                    // A retiring rib or fitting covers the same fraction
                    // of a neighbour's hemisphere as of the primary film.
                    // Stable walls and fixed meshes keep full support.
                    if(b.origin<0.f){
                        opacity*=1.f-overlap;
                        if(!(opacity>0.f))continue;
                    }
                    auto extent=[&](float x,float y,float z){
                        return std::abs(x)*h.x+std::abs(y)*h.y+std::abs(z)*h.z;
                    };
                    Vec box{extent(u.x,v.x,w.x),extent(u.y,v.y,w.y),extent(u.z,v.z,w.z)};
                    Vec tint=g.scene.pigment?g.scene.pigment(b.skin):Vec{.19f,.19f,.19f};
                    // Cull subgroups of a dense fixture or a moving
                    // articulated body before touching its orientation.
                    // Only three axis separators are needed to bound
                    // all eight half-metre subcells of this bin.
                    auto half=[&](float x,float h,unsigned high){
                        float bound=h+r+.0002f;
                        return x>bound?high:x< -bound?255u^high:255u;
                    };
                    unsigned octants=half(q.x,box.x,0xaa)&half(q.y,box.y,0xcc)&half(q.z,box.z,0xf0);
                    g.bin.list.push_back({q,box,r+.0001f,u,v,w,h,tint,1.f/(r*r),opacity,b.type,octants,&b.section});
                }
                ++i;
            }
        }
        void collect(){
            constexpr float h=reach+.5f*pitch+.004f;
            Range box{{point.x-h,point.y-h,point.z-h},{point.x+h,point.y+h,point.z+h}};
            scene.near(box,this,group);
        }
    };
    const Bin& request(const Scene& scene,int x,int y,int z,Vec center,Bin& scratch)const{
        // Signed integral metre coordinates. A full table or an in-flight
        // neighbour changes only the cost, never which primitives contribute.
        constexpr uint64_t mask=(1u<<20)-1;
        uint64_t key=(((uint64_t(x)&mask)<<40)|((uint64_t(y)&mask)<<20)|(uint64_t(z)&mask))+1;
        unsigned at=unsigned((key^(key>>29))*0xd6e8feb86659fd93ULL>>49);
        for(unsigned j=0;j<12;j++){
            auto& cell=cells[(at+j)&(size-1)];
            uint64_t tag=cell.tag.load(std::memory_order_acquire);
            if(!tag&&cell.tag.compare_exchange_strong(tag,key*2,std::memory_order_acq_rel)){
                Gather{center,cell,scene}.collect();
                cell.tag.store(key*2+1,std::memory_order_release);
                return cell;
            }
            if(tag==key*2+1)return cell;
            if(tag==key*2)break;
        }
        Gather{center,scratch,scene}.collect();
        return scratch;
    }
    static F arc(F s,F c){
        F x=absF(c),r=lo(s,x)/hi(1.e-16f,hi(s,x)),p=r*r;
        F q=r*(.999866f+p*(-.3302995f+p*(.180141f+p*(-.085133f+p*.0208351f))));
        q=sel(s>x,1.570796327f-q,q);
        return sel(c<0,3.141592654f-q,q);
    }
    // Clip each spherical edge to the receiver horizon before summing
    // its oriented integral. In rectangle coordinates the horizon is
    // nx*x + ny*y + nz*z = 0. Its tangent parameter nx*y - ny*x has
    // closest-approach depth z after cancelling the same sqrt(nx²+ny²)
    // from numerator and denominator. Close with one arc parallel to n.
    __attribute__((noinline)) static V clipped(F z,V axis,F x,V u,F a,F y,V v,F b,V n){
        F nx=dot(n,u),ny=dot(n,v),nz=dot(n,axis);
        F s=nx*x+ny*y+nz*z,c=nx*a,d=ny*b;
        if(all(s>absF(c)+absF(d))){
            // Every edge lies within the aperture. Keep identical
            // endpoint arithmetic in mixed and fully visible packets.
            auto uncut=[&](F value,F t,F half){
                F start=value-half,end=value+half;
                F h=sqrtF(sq(t)+sq(z));
                return arc(hi(0,end-start)*h,sq(h)+start*end)/h;
            };
            F l=uncut(y,x-a,b),r=uncut(y,x+a,b),down=uncut(x,y-b,a),up=uncut(x,y+b,a);
            F f=(x+a)*r-(x-a)*l+(y+b)*up-(y-b)*down;
            return (u*(z*(l-r))+v*(z*(down-up))+axis*f)*.15915494309f;
        }
        F low=1.e10f,high=-1.e10f;
        auto edge=[&](F s,F t,F half,F l,F r,bool horizontal){
            F split=s-half+2.f*half*sat(l/signCopy(hi(.000000001f,absF(l-r)),l-r));
            auto crosses=((l>0)&(r<1.e-37f))|((r>0)&(l<1.e-37f));
            F distance=horizontal?nx*t-ny*split:nx*split-ny*t;
            low=sel(crosses,lo(low,distance),low);
            high=sel(crosses,hi(high,distance),high);
            F start=sel(l>0,s-half,split),end=sel(r>0,s+half,split);
            F h=sqrtF(sq(t)+sq(z));
            return arc(hi(0,end-start)*h,sq(h)+start*end)/h;
        };
        F l=edge(y,x-a,b,s-c-d,s-c+d,false);
        F r=edge(y,x+a,b,s+c-d,s+c+d,false);
        F down=edge(x,y-b,a,s-c-d,s+c-d,true);
        F up=edge(x,y+b,a,s-c+d,s+c+d,true);
        F f=(x+a)*r-(x-a)*l+(y+b)*up-(y-b)*down;
        F closure=mask(arc(z*hi(0,high-low),sq(z)+low*high),high>low);
        return (u*(z*(l-r))+v*(z*(down-up))+axis*f+n*closure)*.15915494309f;
    }
    // Approximate clipping of a spherical cap by the receiver horizon.
    // R is sin(angular radius). Match the horizon value and slope as well
    // as the exactly visible and fully hidden limits. Preserve reciprocity
    // A(mu)-A(-mu)=mu*R^2 even for a hemisphere-sized nearby blocker.
    static F projected(F mu,F r2){
        F r=sqrtF(r2),q=sat(1.f-absF(mu)/hi(.00001f,r));
        F k=1.35619449f*sqrtF(hi(0,1-r2));
        F cut=.5f*r*sq(q)/hi(.00001f,q+k);
        return r2*(hi(0,mu)+cut);
    }
    struct Field {
        F openness=1.f,gloss=1.f,profile=0.f;
        V direction=V(0),diffuse=V(0),sunlit=V(0);
    };
    IN_GLAZE Field query(const Scene& scene,V p,V n,V reflected,
                                           F rough,F extent,F valid,V key,V second,V primary,V companion)const
#ifdef PART_GLAZE
    {
        Field f;
        F sum=0.f,largest=0.f,self=0.f,aperture=0.f;
        auto used=valid>.0001f;
        V q=mask(p,used);
        F locationError=.00072f+2.4e-7f*maxComp(absV(q));
        F blur=hi(.002f,sq(sq(rough))*2.f);
        auto glossLanes=used&(rough<.675f);
        bool glossy=any(glossLanes);
        V horizon=absV(n);
        F ix=floorF(q.x*(1/pitch)),iy=floorF(q.y*(1/pitch)),iz=floorF(q.z*(1/pitch));
        auto bits=umbra::Table::bits;
        unsigned pending=bits(used);
        while(pending){
            unsigned lane=unsigned(__builtin_ctz(pending));
            int x=int(ix.v[lane]),y=int(iy.v[lane]),z=int(iz.v[lane]);
            auto selected=used&(absF(ix-float(x))<.5f)&(absF(iy-float(y))<.5f)&(absF(iz-float(z))<.5f);
            pending&=~bits(selected);
            Vec center{pitch*(x+.5f),pitch*(y+.5f),pitch*(z+.5f)};
            V local=q-V(center);
            Bin scratch;
            const auto& bin=request(scene,x,y,z,center,scratch);
            unsigned octants=255;
            if(bin.list.size()>24){
                unsigned active=bits(selected);
                auto half=[&](F x,unsigned high){
                    unsigned above=bits(x>0)&active;
                    return !above?255u^high:above==active?high:255u;
                };
                octants=half(local.x,0xaa)&half(local.y,0xcc)&half(local.z,0xf0);
            }
            for(const auto& b:bin.list){
                if(!(b.octants&octants))continue;
                V c=V(b.center)-local;
                V box(b.extent);
                auto close=selected&(maxComp(absV(c)-box)<b.radius)&(dot(c,n)+dot(horizon,box)>.00071f);
                if(!any(close))continue;
                V u(b.u),v(b.v),w(b.w),h(b.half);
                V offset(dot(c,u),dot(c,v),dot(c,w));
                F chamfer=0.f;
                if(b.kind==3){
                    // Slice a taper at the receiver elevation, retaining
                    // its lateral offset and all four diagonal setbacks.
                    const auto& section=*b.profile;
                    F level=lo(1.f,hi(-1.f,-offset.y/b.half.y));
                    F x=level*(b.half.x*section.ox),z=level*(b.half.z*section.oz);
                    c=c+u*x+w*z;
                    offset.x=offset.x+x;offset.z=offset.z+z;
                    h.x=b.half.x*(section.x+level*section.dx);
                    h.z=b.half.z*(section.z+level*section.dz);
                    chamfer=hi(0.f,section.cut+level*section.dc);
                }
                V side=absV(offset)-h;
                V outside(hi(0,side.x),hi(0,side.y),hi(0,side.z));
                F d2=dot(outside,outside),bevel=0.f;
                float span=1.f;
                if(b.kind==1||b.kind==2){
                    // Inside the bounding box, the curved wall still
                    // has nonzero clearance. Reject only actual interior
                    // points and the emitting surface itself.
                    V inverse(1.f/b.half.x,b.kind==1?0.f:1.f/b.half.y,1.f/b.half.z);
                    V q=offset*inverse,g=q*inverse;
                    F m=sqrtF(dot(q,q));
                    F radial=sq(hi(0.f,m-1.f)*m)/hi(.0000001f,dot(g,g));
                    d2=hi(d2,radial+(b.kind==1?sq(outside.y):F(0)));
                }
                if(b.kind==3){
                    span=std::sqrt(b.half.x*b.half.x+b.half.z*b.half.z);
                    bevel=(side.x*b.half.z+side.z*b.half.x+chamfer*(b.half.x*b.half.z))/span;
                    d2=hi(d2,sq(hi(0.f,bevel))+sq(outside.y));
                }
                F fade=1.f-d2*b.falloff;
                F bias=locationError+2.4e-7f*maxComp(h);
                auto live=close&(fade>0)&(d2>sq(bias));
                if(!any(live))continue;
                V cosine(dot(n,u),dot(n,v),dot(n,w));
                F top=dot(c,n)+dot(absV(cosine),h);
                live=live&(top>.0008f);
                if(!any(live))continue;
                V flux(0);
                if(b.kind==0||b.kind==3){
                    auto panel=[&](F z,F dist,V axis,F x,V a,F r,F y,V b,F s){
                        auto front=live&(dist>.00001f);
                        if(any(front))
                            flux=flux+mask(clipped(hi(.00001f,dist),axis*signCopy(1.f,z),x,a,r,y,b,s,n),front);
                    };
                    panel(offset.x,side.x,u,offset.y,v,h.y,offset.z,w,hi(.00001f,h.z-chamfer*b.half.z));
                    panel(offset.y,side.y,v,offset.z,w,h.z,offset.x,u,h.x);
                    panel(offset.z,side.z,w,offset.x,u,hi(.00001f,h.x-chamfer*b.half.x),offset.y,v,h.y);
                    if(b.kind==3&&any(live&(bevel>.00001f)&(chamfer>.00001f))){
                        V x=u*signCopy(1.f,offset.x),z=w*signCopy(1.f,offset.z);
                        V axis=(x*b.half.z+z*b.half.x)*(1.f/span);
                        V along=(x*b.half.x-z*b.half.z)*(1.f/span);
                        F centre=(side.x*b.half.x-side.z*b.half.z+
                            chamfer*(.5f*(b.half.x*b.half.x-b.half.z*b.half.z)))/span;
                        panel(F(1.f),mask(bevel,chamfer>.00001f),axis,centre,along,chamfer*(span*.5f),offset.y,v,h.y);
                    }
                }else if(b.kind==1||b.kind==4){
                    // Boundary integral of the two circular rims and the
                    // two tangent generators. If the receiver sees an
                    // end face, the near arc cancels against the cap and
                    // its complementary arc completes the silhouette.
                    V radial=u*offset.x+w*offset.z;
                    F rho=hi(.00001f,len(radial));
                    float r=std::sqrt(b.half.x*b.half.z);
                    F plus=rho+r,minus=rho-r;
                    F tangent=sqrtF(hi(0.f,plus*minus));
                    F y0=offset.y-b.half.y,y1=offset.y+b.half.y;
                    F turn=arc(tangent*(2.f*b.half.y),sq(tangent)+y0*y1);
                    F beta=arc(tangent,F(r));
                    F x=mask((r/rho)*turn,minus>0),z=0;
                    auto rim=[&](F y,float sign){
                        auto cap=y*sign<0;
                        F a=sq(minus)+sq(y),b=sq(plus)+sq(y);
                        F d=hi(.00000001f,sqrtF(a*b));
                        F angle=arc(sqrtF(hi(0.f,minus*b)),sqrtF(plus*a));
                        F cut=sel(cap,F(3.141592654f),F(0));
                        F m=(2.f*angle-cut)/d;
                        F sum=sq(rho)+sq(y)+r*r;
                        F q=.5f*(sum*m-(beta-cut));
                        // Rationalize the nearly cancelling axial limit.
                        q=sel(minus>0,q,-cut*(2.f*r*r*sq(rho))/hi(1.e-19f,d*(sum+d)));
                        x=x+sign*y*q/rho;
                        z=z+sign*(r*r*m-q);
                    };
                    rim(y1,1.f);rim(y0,-1.f);
                    flux=(radial*(x/rho)+v*z)*.31830988618f;
                }else{
                    // The cap has the projected area of the ellipsoid
                    // in the far field. At contact it covers a hemisphere
                    // around the inward normal. Spheres are exact.
                    Vec a=b.half;
                    F radius=hi(.000001f,dot(offset,offset));
                    V area=offset*V(a.y*a.z,a.x*a.z,a.x*a.y);
                    V gradient=offset*V(1.f/(a.x*a.x),1.f/(a.y*a.y),1.f/(a.z*a.z));
                    F plane=sqrtF(dot(area,area)/radius);
                    F tail=radius*(1.f-1.f/hi(1.f,dot(gradient,offset)));
                    F factor=plane/hi(.00000001f,plane+tail);
                    V along=unitOrZero(mix(offset*(1.f/sqrtF(radius)),unitOrZero(gradient),factor));
                    flux=(u*along.x+v*along.y+w*along.z)*factor;
                }
                F m=sqrtF(dot(flux,flux));
                V omega=flux*(1/hi(1.e-7f,m));
                F r2=lo(1.f,m);
                // The broad transfer already accounts for the distant
                // part of every ray. Its complementary radial kernel is
                // evaluated at closest approach, then reduced for the
                // longer chords near the horizon of an extended object.
                F t2=d2*(1.f/(reach*reach));
                F t=sqrtF(t2);
                F size=hi(r2,lo(.87f,maxComp(h)*(.87f/reach)));
                F window=sq(1.f-t2)*sat(1.f-(2.35f-t)*t*size)*ease(sat(2.f*fade));
                F weight=mask(window*b.alpha*valid*ease(sat((top-.0008f)/(.0027f+extent*.1f))),live);
                F mu=dot(omega,n);
                F a=weight*sat((b.kind==0||b.kind==3)?dot(flux,n):projected(mu,r2));
                // Third moment of an uncut spherical cap, divided by
                // its projected area. A cap at the zenith subtends a
                // uniform disk whose mean 2 mu^2 - 1 equals 1-r^2.
                F radial=(2.f-2.5f*r2)*sq(mu)+1.5f*r2-1.f;
                // A vertical silhouette rising from the horizon spans
                // a band of elevations. At fixed azimuth its projected
                // measure is uniform in squared sine of elevation. Fit
                // the endpoints and account for the longer upper rays.
                F low=hi(0.f,2.f*dot(c,n)-top);
                if(b.kind!=2){
                    F range=sq(top)+d2,inv=1.f/hi(1.e-12f,top*range);
                    F upper=sq(top)*top*inv;
                    F band=upper*(1.f-t)-1.f;
                    radial=mix(band,radial,sat(4.f*low*range*inv));
                }
                f.profile=f.profile+a*radial;
                self=self+a*a;
                aperture=aperture+a*r2;
                sum=sum+a;largest=hi(largest,a);
                f.direction=f.direction+omega*a;
                f.diffuse=f.diffuse+V(b.tint)*a;
                // Intersect the centroid of the angular polygon with its
                // emitter. Evaluate the light from each star at that face,
                // with its own projected aperture and occlusion. Grazing
                // contributions fade before their extra visibility query.
                float pigment=std::max(b.tint.x,std::max(b.tint.y,b.tint.z));
                if(b.kind==0&&any((a>.004f)&(a*pigment>.00053f))){
                    V ray(dot(omega,u),dot(omega,v),dot(omega,w));
                    V t(side.x/hi(.00001f,absF(ray.x)),side.y/hi(.00001f,absF(ray.y)),
                        side.z/hi(.00001f,absF(ray.z)));
                    V axis=sel(t.x>t.y,sel(t.x>t.z,u,w),sel(t.y>t.z,v,w));
                    V normal=axis*signCopy(1.f,-dot(omega,axis));
                    F length=hi(0,maxComp(t));
                    F power=a*smooth(.004f,.024f,a)*smooth(2.8f,1.4f,length)*.96f;
                    power=power*smooth(.00053f,.002f,a*pigment);
                    V from=p+omega*mask(length,power>0);
                    F width=extent+mask(length,power>0)*.195f;
                    V energy(0);
                    auto receive=[&](V beam,V light,bool fill){
                        F k=power*sat(dot(normal,beam));
                        F amount=k*(pigment*maxComp(light));
                        auto active=amount>.00012f;
                        if(!any(active))return;
                        V face=mask(normal,active);
                        F vis=fill?scene.companion(from,face,width):scene.visibility(from,face,width);
                        energy=energy+light*mask(k*vis*smooth(.00012f,.00053f,amount),active);
                    };
                    receive(key,primary,false);receive(second,companion,true);
                    f.sunlit=f.sunlit+energy*V(b.tint);
                }
                // The angular support of a reflected GGX lobe widens
                // with alpha. Only the unresolved lobe uses this term.
                if(glossy){
                    F angle=hi(0,2.f*(1.f-dot(reflected,omega)));
                    F width=blur+2.f*(1.f-sqrtF(hi(0,1-r2)));
                    f.gloss=f.gloss*(1.f-mask(weight,glossLanes)*sat(r2/width)*smooth(1.6f,.4f,angle/width));
                }
            }
        }
        if(!any(sum>0))return f;
        // The chord variance uses full 3D directions. Concentric parts
        // of a raised shoe occlude the same sky even at the zenith.
        F pairs=hi(0.f,sq(sum)-self),spread=hi(0.f,sq(sum)-dot(f.direction,f.direction));
        F floor=largest+lo(largest,sum-largest)*sat(spread/hi(.000001f,pairs));
        // Effective area from the projected second moment. Limit
        // the overlap of diverse silhouettes. Identical repeated
        // footprints reduce to one and never multiply the darkness.
        F cone=lo(aperture+.05f*sum,self+8.f*(sum*largest-self+spread));
        F area=cone*sum+.8f*spread;
        F estimate=sum*area/hi(1.e-12f,area+1.05f*pairs*sum);
        F covered=lo(sat(sum),hi(floor,estimate));
        F scale=covered/hi(.000001f,sum);
        f.openness=1.f-covered;
        // A projected set covering fraction A of a cosine disk has
        // absolute first axial moment at most A(1-A), attained by a
        // concentric disk or its complement.
        F limit=covered*f.openness;
        f.profile=lo(limit,hi(-limit,f.profile*scale));
        f.direction=f.direction*scale;
        f.diffuse=f.diffuse*scale;
        f.sunlit=f.sunlit*scale;
        return f;
    }
#else
    ;
#endif
};
}
