#pragma once
#include "parts.hpp"
#include "kestrel-dust.hpp"
#include "particulate.hpp"
#include "screen-size.hpp"
#include <vector>
#include <memory>
namespace peri::swarm {
using kestrel::XYZ;
inline bool spatialEye(){
    static const bool enabled=[]{
        const char* text="1";
        return text&&std::strcmp(text,"1")==0;
    }();
    return enabled;
}
// PERI_BY_PIXEL: no limit in metres. Rocks and gas parcels smaller than a pixel keep their share of the light, spread over the pixels they touch.
inline bool byPixel(){static const bool on=screen::by("kestrel");return on;}
inline XYZ observer(const Camera& c){
    // Free space in Meridian's sector carries the absolute eye in its
    // double suffix. Reject local-body offsets and mismatched charts.
    const double* p=c.nearEye;
    if(spatialEye()&&(c.nearBody==-21||c.nearBody==-1)
       &&float(p[0])==c.pos.x&&float(p[1])==c.pos.y&&float(p[2])==c.pos.z
       &&std::isfinite(p[0])&&std::isfinite(p[1])&&std::isfinite(p[2]))
        return {(p[0]-kestrel::origin[0])*1.e6,(p[1]-kestrel::origin[1])*1.e6,(p[2]-kestrel::origin[2])*1.e6};
    return {(c.pos.x-kestrel::origin[0])*1.e6,(c.pos.y-kestrel::origin[1])*1.e6,(c.pos.z-kestrel::origin[2])*1.e6};
}
inline float peerRadius(Vec p){
    if(!kestrel::timeline.used)return shipSize;
    const auto delta=XYZ{p.x-kestrel::origin[0],p.y-kestrel::origin[1],p.z-kestrel::origin[2]};
    const double u=std::clamp((delta.length()-.111)/.49,0.,1.);
    return float(shipSize*(.00057+(.235-.00057)*u*u*(3-2*u))/.235);
}
inline Vec vector(XYZ v){return {float(v.x),float(v.y),float(v.z)};}
struct RockFrame{
    Vec xx,yy,zz,eye,light,fill,other,stretch;
    float radius,inv,variation,otherRadius,ambient,amount,detail;
    float outerRadius,excavation,mainFlux,amberFlux,mainAngle,amberAngle;
    bool average=false;
    V local(V p)const{return V(dot(p,V(xx)),dot(p,V(yy)),dot(p,V(zz)));}
    template<class Cut> static inline void planes(V p,Cut cut){
        cut(.697f*p.y-.717f*p.x-.807f,V(-.717f,.697f,0));
        cut(p.z+.22f*p.y-.63f,V(0,.22f,1));
        cut(.251f*p.x-.685f*p.y-.566f*p.z-.65f,V(.251f,-.685f,-.566f));
        cut(p.x+.32f*p.z-.875f,V(1,0,.32f));
    }
    // Match the vent field. The derivative accompanies the value at a
    // visible contact only, replacing four complete offset evaluations.
    template<bool slope=false>
    inline F shape(V pos,V* gradient=nullptr,V* filtered=nullptr,F footprint=0)const{
        V p=pos*V(stretch);
        V da=V((p.x+.207f)*1.264f,p.y*1.315f,(p.z-.028f)*1.434f);
        V db=V((p.x-.408f)*1.49f,(p.y+.104f)*1.78f,(p.z+.091f)*1.69f);
        F la=len(da),lb=len(db);
        F a=la-.94f,b=lb-.863f+excavation;
        F h=sat(.5f+(b-a)*2.12f);
        F f=(mix(b,a,h)-.236f*h*(1-h))*.71f;
        V g(0),face;
        F cone,aperture;
        if constexpr(slope){
            V first=da*V(1.264f,1.315f,1.434f)*(1/hi(1.e-6f,la));
            V next=db*V(1.49f,1.78f,1.69f)*(1/hi(1.e-6f,lb));
            F active=sat(1.e5f*h*(1-h));
            F u=h-active*2.12f*(a-b-.236f*(1-2*h));
            g=mix(next,first,u)*.71f;
            face=g;
            cone=filtered?footprint*(.738f/outerRadius):F(0);
            aperture=1/hi(1.e-6f,cone);
        }
        auto cut=[&](F value,V normal){
            if constexpr(slope){
                face=mix(face,normal,sat(.5f+(value-f)*aperture));
                g=sel(value>f,normal,g);
            }
            f=hi(f,value);
        };
        planes(p,cut);
        auto excavate=[&](V d,float r){
            F distance=len(d);
            V normal(0);
            if constexpr(slope)normal=d*(-1/hi(1.e-6f,distance));
            cut(r-distance,normal);
        };
        excavate(p-V(-.46f,.599f,-.639f),.402f);
        excavate(p-V(.634f,-.572f,.283f),.283f);
        V q=p+V(variation,variation*2.176f,.14f);
        if constexpr(slope){
            auto r=particulate::grain(q*4.4f),v=particulate::grain(q*12.7f);
            // Keep the true derivative for visibility. Filter the two
            // relief bands separately for shading, in stretched cells.
            V coarse=r.slope*(.076f*4.4f),fine=v.slope*(.020f*12.7f);
            *gradient=(g+coarse+fine)*V(stretch);
            if(filtered)*filtered=(face+coarse*smooth(.91f,.19f,cone*4.4f)
                                       +fine*smooth(.91f,.19f,cone*12.7f))*V(stretch);
            return f+.076f*r.value+.020f*v.value;
        }
        return f+.076f*noise(q*4.4f)+.020f*noise(q*12.7f);
    }
    // A population of clipped stone inclusions inside the dusty matrix.
    // Each support fits in one cell. There are no wrapped texture indices.
    struct Inclusion {F stone,pit;V slope;};
    static inline Inclusion clasts(V p,F cone,int seed){
        F cover=smooth(.74f,.081f,cone);
        if(!any(cover>0))return {0,0,V(0)};
        V cell(floorF(p.x),floorF(p.y),floorF(p.z));
        I ix=addi(muli(toI(cell.x),501125321),muli(toI(cell.y),1136930381));
        I id=hash(addi(ix,addi(muli(toI(cell.z),1720413743),ivec(seed))));
        auto q=[&](int bit){return toF(_mm512_and_si512(shr(id,bit),ivec(255)))*(1.f/255.f);};
        V x=p-cell-V(.388f)-V(q(0),q(8),q(16))*.224f;
        F radius=.217f+.159f*q(24);
        F length=len(x);
        F dist=length-radius;
        V slope=x*(1/hi(.00001f,length));
        auto chip=[&](V axis,F breadth){
            F t=dot(axis,x);
            F plane=absF(t)-breadth*radius;
            slope=sel(plane>dist,axis*signCopy(1,t),slope);
            dist=hi(dist,plane);
        };
        chip(V(.72f,-.39f,.572f),.51f+.38f*q(4));
        chip(V(.411f,.82f,-.395f),.62f+.31f*q(14));
        F aperture=.03f+.65f*cone;
        F fraction=cover*ease(sat(.5f-dist/aperture));
        F pit=cover*bell(dist/(.043f+.37f*cone));
        return {fraction,pit,slope*fraction};
    }
    inline V lightRock(V hit,V dir,F width,F footprint=0)const{
        V gradient,filtered;
        shape<true>(hit,&gradient,&filtered,footprint);
        V base=norm(gradient+V(1.e-8f));
        V l(light),second(fill);
        V eyePoint=hit+base*(.0017f+.46f*width);
        V ext=V(other)-hit;
        auto shadow=[&](V incident,float aperture,int steps){
            F mu=dot(base,incident);
            F visibility=smooth(-.21f,.083f,mu);
            // Once the ray leaves both expanded lobes, even the most
            // negative relief cannot reduce this light. Bound smooth
            // union, two noise octaves and the largest sampled penumbra.
            F stop=0;
            if(any(visibility>.0001f)){
                F margin=.0591f+(.0978f+.36f*width+2.278f*aperture)*(1/.71f);
                auto exit=[&](V offset,V metric,F radius){
                    V e=(eyePoint*V(stretch)+offset)*metric,v=incident*V(stretch)*metric;
                    F inv=1/dot(v,v),t=-dot(e,v)*inv;
                    V h=e+v*t;
                    F disc=(sq(radius+margin)-dot(h,h))*inv;
                    stop=sel(disc>0,hi(stop,t+sqrtF(disc)),stop);
                };
                exit(V(.207f,0,-.028f),V(1.264f,1.315f,1.434f),.94f);
                exit(V(-.408f,.104f,.091f),V(1.49f,1.78f,1.69f),.863f-excavation);
                stop=lo(stop,2.278f);
            }
            F t=.0024f;
            for(int i=0;i<steps;++i){
                auto active=(t<stop)&(visibility>.0001f);
                if(!any(active))break;
                F z=shape(eyePoint+incident*t);
                F cone=.0017f+.36f*width+aperture*t;
                F v=sat(.5f+z*(.5f/cone));
                visibility=sel(active,lo(visibility,v),visibility);
                t=t+hi(.004f,z*.817f)+.0018f*i;
            }
            F along=dot(ext,incident);
            F penumbra=aperture*hi(0,along)+width;
            F clear=sat(.5f+.5f*(len(ext-incident*along)-otherRadius)/penumbra);
            return visibility*sel(along>0,clear,F(1));
        };
        F clear=shadow(l,mainAngle,12)*mainFlux;
        F twin=amberFlux>0?shadow(second,amberAngle,7)*amberFlux:F(0);
        F occlusion=sat(.23f+4.4f*shape(hit+base*.048f)+1.9f*shape(hit+base*.146f)+.87f*shape(hit+base*.39f));
        V p=hit+V(variation,.317f,0);
        V face=norm(filtered+V(1.e-8f));
        auto crust=particulate::fracture(p*6.92f,face,width*6.92f,variation*(1.f/12));
        auto blocks=clasts(p*14.23f,width*14.23f,0x62119);
        auto gravel=clasts(p*54.73f,width*54.73f,0x6ab93);
        V slope=blocks.slope*.63f+gravel.slope*.48f;
        V n=norm(crust.n+slope-face*dot(slope,face)+V(1.e-7f));
        F facing=sat(dot(n,l)),eyeCos=sat(-dot(n,dir)),rim=sat(dot(n,second));
        F band=smooth(.91f,.19f,footprint*8.15f);
        F fault=any(band>0)?noise(p*8.15f)*band:F(0);
        F veins=crust.vein*(.27f+.73f*sat(.5f+fault));
        F crown=blocks.stone+.63f*gravel.stone;
        F cavity=sat(.39f*blocks.pit+.22f*gravel.pit+.45f*crust.cavity);
        F minerals=sat(.36f+.38f*fault+.38f*crust.facet+.142f*crown);
        F frost=smooth(.44f,1.07f,minerals+.465f*veins+.173f*crust.grit-.27f*facing);
        F albedo=hi(.08f,(.91f+.25f*crust.facet+.29f*crust.grit-.17f*fault+.19f*crown)*(1-.68f*cavity));
        V dust=mix(V(.109f,.082f,.067f),V(.31f,.263f,.232f),minerals);
        V material=mix(dust,V(.532f,.613f,.702f),frost*.68f+veins*.289f)*albedo;
        F secondary=sat(dot(n,ext)/hi(.001f,len(ext)));
        F planet=sat(.5f-.5f*dot(ext,l)/hi(.001f,len(ext)));
        F returnFlux=secondary*sat(sq(otherRadius)/hi(.001f,dot(ext,ext)))*planet*mainFlux;
        V ambient=V(.017f,.022f,.031f)+V(.231f,.177f,.139f)*returnFlux;
        // A granular, low-albedo surface with a diffuse and a
        // Lommel-Seeliger term. Bright frost has its own rough glint.
        F opposition=.81f+.21f*sat(-dot(dir,l));
        F sun=clear*opposition*(.46f*facing+.854f*facing/(.093f+eyeCos+facing));
        F warm=twin*(.46f*rim+.854f*rim/(.093f+eyeCos+rim));
        F facet=sat(dot(n,norm(l-dir+V(1.e-6f))));
        // Unresolved frost scatters into a wider lobe at a lower peak.
        F lobe=pow8(facet);
        F glint=mix(lobe*(9.f/17.f),sq(lobe),band)*(.035f+.23f*frost)*clear*facing;
        V flux=ambient+V(1,.944f,.875f)*sun+V(1,.644f,.322f)*warm;
        V energy=(material*flux+V(.828f,.894f,.968f)*glint)*(.235f+.765f*occlusion);
        return V(sqrtF(energy.x),sqrtF(energy.y),sqrtF(energy.z));
    }

    void draw(V ray,F pixel,V& col,F& depth)const{
        const V from=V(eye);
        F center=dot(-from,ray);
        V near=from+ray*center;
        F sqr=dot(near,near),dx=hi(.000013f,pixel*absF(center));
        F radius2=average?sq(1.16f+1.1f*dx):sq(1.16f+.64f*dx);
        auto mask=(sqr<radius2)&(center> -1.16f)&(center<depth*inv+1.16f);
        if(!any(mask))return;
        V base=col;
        if(detail==0){
            // Smaller than two pixels. The cone of one pixel's radius has the volume 1.047, the disc the area pi outer^2: the light of all pixels
            // together stays that of the rock, wherever it stands between them. Mixed as light, not as signal.
            const F outer=outerRadius,rho=sqrtF(sqr),tiny=average?smooth(1.f,2.f,dx):F(0);
            const F cover=mix(sat(.5f+(outer-rho)/dx)*sat(1.76f/(dx*dx)),sat(1-rho/dx)*sat(3*sq(outer/dx)),tiny);
            V q=near*mix(F(1),outer/dx,tiny);                  // the whole disc turned to us, not only its middle
            q=q-ray*sqrtF(sq(outer)-dot(q,q));
            const V localN=local(q*(1/sqrtF(hi(.01f,dot(q,q)))));
            const F f=sat(dot(localN,V(light)))*mainFlux,warm=sat(dot(localN,V(fill)))*amberFlux;
            const V lit=V(.066f,.071f,.082f)+(V(.432f,.392f,.354f)*sqrtF(f)+V(.23f,.16f,.093f)*sqrtF(warm))*ambient;
            const F t=center-sqrtF(sq(outer)-sqr),layer=sel(mask&(t>0)&(t*radius<depth),cover*amount,0);
            const V square=mix(col*col,lit*lit,layer);
            col=mix(mix(col,lit,layer),V(sqrtF(square.x),sqrtF(square.y),sqrtF(square.z)),tiny);
            depth=sel(layer>.5f,t*radius,depth);return;
        }
        V d=local(ray),start=local(near);
        // Intersect both enlarged analytic lobes before entering the
        // full SDF. Add .059 for smooth union, .096/.71 for relief and
        // .045/.71 for antialias support. Cuts can only shrink this bound.
        F lower=2,upper=-2;
        struct Rim{V slope;F gap,t;};
        Rim first{},next{};
        auto envelope=[&](V offset,V metric,float radius,Rim& rim){
            V e=(start*V(stretch)+offset)*metric,v=d*V(stretch)*metric;
            F inv=1/dot(v,v),t=-dot(e,v)*inv;
            V h=e+v*t;
            F h2=dot(h,h),disc=(radius*radius-h2)*inv;
            if(detail<1){
                // Reuse the closest point on this ray. Linearise the
                // lobe distance at its nominal rim, before padding.
                const float r=radius-.259f;
                rim={h*metric*(1/r),(h2-r*r)*(.5f/r),t};
            }
            F reach=sqrtF(disc);
            lower=sel(disc>0,lo(lower,t-reach),lower);
            upper=sel(disc>0,hi(upper,t+reach),upper);
        };
        envelope(V(.207f,0,-.028f),V(1.264f,1.315f,1.434f),1.199f,first);
        envelope(V(-.408f,.104f,.091f),V(1.49f,1.78f,1.69f),1.122f-excavation,next);
        if(detail<1){
            // Blend the two projected lobes with the same smooth
            // union. The geometric mean stretch is .738 / outerRadius.
            // At zero detail the outline and normals match the tiny disc.
            const F outer=outerRadius,resolve=detail*(2-detail);
            const float scale=.71f*outerRadius*(1/.738f);
            F h=sat(.5f+(next.gap-first.gap)*2.12f);
            F gap=(mix(next.gap,first.gap,h)-.236f*h*(1-h))*scale;
            F edge=mix(sqr-sq(outer),2*outer*gap,resolve);
            F density=1/dx,t=center-sqrtF(sq(outer)-sqr);
            F cover=sat(.5f+(outer-sqrtF(sq(outer)+edge))*density)*sat(1.76f*sq(density));
            // Average squared chord over one pixel straddling the limb.
            F cap=hi(0,outer*dx-absF(edge));
            F reach=sqrtF(hi(0,-edge)+resolve*sq(cap)*density*(.25f/outerRadius));
            V flank=mix(next.slope,first.slope,h)*V(stretch)*scale;
            V g=mix(start,flank*outer,resolve)-d*reach;
            V p=(start+d*(mix(next.t,first.t,h)-reach))*V(stretch);
            F aperture=density*(outerRadius/.738f);
            planes(p,[&](F value,V normal){
                g=mix(g,normal*V(stretch)*(outerRadius*outerRadius/.738f),
                      resolve*sat(.5f+value*aperture));
            });
            g=g-d*hi(0,dot(g,d));
            V localN=g*(1/sqrtF(hi(.01f,dot(g,g))));
            F f=sqrtF(sat(dot(localN,V(light)))*mainFlux);
            F warm=sqrtF(sat(dot(localN,V(fill)))*amberFlux);
            V lit=V(.066f,.071f,.082f)+(V(.432f,.392f,.354f)*f+V(.23f,.16f,.093f)*warm)*ambient;
            F layer=sel(mask&(t>0)&(t*radius<depth),cover*amount*(1-detail),0);
            col=mix(col,lit,layer);
        }
        F bound=sqrtF(1.34f-sqr);
        F x=hi(-center,hi(-bound,lower)),stop=lo(lo(bound,upper),depth*inv-center);
        F best=2,bestAt=x;
        auto work=mask&(x<stop);
        F fp=lo(.08f,dx),hit=hi(.000025f,lo(.00086f,fp*.031f));
        for(int iter=0;iter<48&&any(work);iter++){
            const V p=start+d*x;
            F s=shape(p);
            auto better=work&(s<best);
            bestAt=sel(better,x,bestAt);
            best=sel(better,s,best);
            x=sel(work,x+hi(s*(.651f/std::max({stretch.x,stretch.y,stretch.z})),hit),x);
            work=work&(s>hit)&(x<stop);
        }
        F t=(center+bestAt)*radius;
        auto render=mask&(best<hi(.000195f,.53f*fp))&(t<depth)&(t>0);
        if(!any(render))return;
        V hitPoint=start+d*bestAt;
        F a=sel(render,sat(1-hi(0,best-hit)*2.12f/dx)*amount,0);
        col=col+(lightRock(hitPoint,d,fp,dx)-base)*(a*detail);
        depth=sel(a>.5f,t,depth);
    }
};
struct Vapor{
    Vec eye;
    float inv,tau,sun,amber,front;
    // Abel integral of a compact radial kernel. Clip both ends at the
    // eye and the nearest solid to retain self-occlusion inside jets.
    inline void draw(V d,F depth,F& optical,F& lit,F& fill)const{
        if(all(depth<front))return;
        V p(eye);F t=dot(-p,d);
        V q=p+d*t;
        F h2=hi(0,1-dot(q,q)),h=sqrtF(h2);
        if(!any((h2>0)&(t+h>0)&(t-h<depth*inv)))return;
        auto whole=(t>h)&(t+h<depth*inv);
        F body=sq(h2)*h*tau;
        if(all(whole)){
            optical=optical+body;lit=lit+body*sun;fill=fill+body*amber;
            return;
        }
        F a=lo(h,hi(-h,-t)),b=lo(h,hi(-h,depth*inv-t));
        auto integral=[&](F z){return z*(h2*h2+sq(z)*(-.6666667f*h2+sq(z)*.2f));};
        F absorb=sel(whole,body,hi(0,(integral(b)-integral(a))*(tau*.9375f)));
        optical=optical+absorb;lit=lit+absorb*sun;fill=fill+absorb*amber;
    }
};
struct Field{
    using Segment=kestrel::Ephemeris::Segment;
    static constexpr int total=kestrel::count+kestrel::grains;
    Camera camera{};
    unsigned generation=0;
    int pitch=0;
    Bounds extent{};
    RockFrame rocks[kestrel::count];
    Vapor mist[kestrel::grains];
    std::vector<std::vector<uint16_t>> buckets;
    // Every visible body and gas parcel covers a rectangle in the exact
    // 32 x 16 pixel bins. Project once per axis and recover the same
    // ordered IDs by intersecting the two occupancy sets at draw time.
    // The full sensor no longer needs a copy for every overlapped tile.
    struct Band {
        static constexpr int words=(total+63)/64;
        static_assert(words<=64);
        uint64_t groups=0,bits[words]{};
    };
    std::vector<Band> columns,rows;
    static void mark(std::vector<Band>& axis,int lo,int hi,int id){
        const int word=id>>6;
        const uint64_t bit=uint64_t(1)<<(id&63);
        axis[lo].bits[word]^=bit;
        if(size_t(hi)<axis.size())axis[hi].bits[word]^=bit;
    }
    static void sweep(std::vector<Band>& axis){
        Band active{};
        for(auto& q:axis){
            for(int i=0;i<Band::words;++i){
                active.bits[i]^=q.bits[i];
                q.bits[i]=active.bits[i];
                if(q.bits[i])q.groups|=uint64_t(1)<<i;
            }
        }
    }
    template<class Emit> void visit(int x,int y,Emit emit)const{
        auto& a=columns[x>>5];
        auto& b=rows[y>>4];
        for(uint64_t groups=a.groups&b.groups;groups;groups&=groups-1){
            int k=__builtin_ctzll(groups);
            for(uint64_t q=a.bits[k]&b.bits[k];q;q&=q-1)
                emit(64*k+__builtin_ctzll(q));
        }
    }

    float opacity=1;
    Vec mainStar{},amberStar{};
    float keyFlux=1,fillFlux=0;
    static double blend(double v){v=std::clamp(v,0.,1.);return v*v*(3.-2*v);}
    // Is any of it inside the picture, and large enough together to change a pixel? The ball round everything there is at this moment decides.
    static bool visible(const Camera& c,XYZ eye,double distance){
        thread_local unsigned known=0;thread_local double when=-1,reach=0;
        const double now=c.preciseTime();
        if(known!=kestrel::timeline.used||when!=now){
            const auto poses=kestrel::timeline.segment(now);reach=0;
            for(const auto* s:{poses.a,poses.b}){
                for(const auto& p:s->solids)reach=std::max(reach,XYZ{p.x,p.y,p.z}.length()+1.16*p.r);
                for(const auto& p:s->dust)if(p.tau>0)reach=std::max(reach,XYZ{p.x,p.y,p.z}.length()+p.r);
            }
            reach*=1.05;known=kestrel::timeline.used;when=now;
        }
        if(distance<=reach)return true;
        if(screen::radius(c,reach,distance)<.0005)return false;    // brighter than its ground by less than a thousandth of white, even at full light
        const double ahead=-(eye.x*c.forward.x+eye.y*c.forward.y+eye.z*c.forward.z),edge=c.tanHalf*std::hypot(1.,double(c.w)/c.h);
        return std::sqrt(std::max(0.,distance*distance-ahead*ahead))<ahead*edge+(reach+3*screen::metres(c,distance))*std::hypot(1.,edge);
    }
    IN_GIANT void reset(const Camera& c,XYZ eye,double distance,Segment poses,bool binned=false)
#ifdef PART_GIANT
    {
        camera=c;generation=kestrel::timeline.used;
        extent={0,c.w,0,c.h,0,0};
        const bool average=byPixel();
        opacity=average?1.f:float(blend((5.6e6-distance)/2.8e6));
        pitch=(c.w+31)/32;
        if(binned){
            columns.assign(pitch,Band{});rows.assign((c.h+15)/16,Band{});
        }else{
            columns.clear();rows.clear();
            buckets.resize(pitch*((c.h+15)/16));
            for(auto& bin:buckets)bin.clear();
        }
        Camera relative=c;relative.pos={};
        auto cover=[&](XYZ delta,double radius,int index){
            auto b=project(relative,index,vector(delta),float(radius));
            const int x0=std::max(0,b.x0),x1=std::min(c.w,b.x1),y0=std::max(0,b.y0),y1=std::min(c.h,b.y1);
            if(x0>=x1||y0>=y1)return false;
            if(binned){
                mark(columns,x0/32,(x1+31)/32,index);
                mark(rows,y0/16,(y1+15)/16,index);
            }else{
                for(int y=y0/16;y<=(y1-1)/16;y++)for(int x=x0/32;x<=(x1-1)/32;x++)
                    buckets[y*pitch+x].push_back(uint16_t(index));
            }
            extent.x0=std::min(extent.x0,x0);extent.y0=std::min(extent.y0,y0);
            extent.x1=std::max(extent.x1,x1);extent.y1=std::max(extent.y1,y1);
            return true;
        };
        const double pixel=2*c.tanHalf/c.h;
        XYZ primary=poses.position(0),secondary=poses.position(1);
        auto lamps=ephemeris::at(5,c.preciseTime());
        XYZ light=ephemeris::enabled()?XYZ{lamps.key.x,lamps.key.y,lamps.key.z}:kestrel::star;
        XYZ amber{lamps.amber.x,lamps.amber.y,lamps.amber.z};
        mainStar=vector(light);amberStar=vector(amber);
        keyFlux=float(lamps.mainFlux);fillFlux=ephemeris::enabled()?.112f*float(lamps.amberFlux):0;

        for(int i=0;i<kestrel::count;i++){
            auto& o=rocks[i];
            const auto& object=poses.a->solids[i];
            XYZ center=poses.position(i);
            XYZ delta=center-eye;
            const double r=object.r,proj=pixel*delta.length()/r;
            const float amount=average?(proj<9000?1.f:0.f):float(blend((16-proj)/10.))*opacity;
            if(amount<.0002f||!cover(delta,r*1.16+pixel*delta.length()*(average?1.15:.7),i))continue;
            const kestrel::Basis axes(i,poses.time());
            o.xx=vector(axes.x);o.yy=vector(axes.y);o.zz=vector(axes.z);
            o.eye=vector(delta*(-1./r));o.radius=float(r*1.e-6);o.inv=1.f/o.radius;
            auto aggregate=kestrel::aggregate(i);
            o.stretch=vector(aggregate.scale);o.excavation=float(aggregate.excavation);
            o.outerRadius=.738f/std::cbrt(o.stretch.x*o.stretch.y*o.stretch.z);
            o.light=vector(axes.local(light));o.fill=vector(axes.local(amber));
            o.mainFlux=keyFlux;o.amberFlux=fillFlux;
            o.mainAngle=float(lamps.mainAngle);o.amberAngle=float(lamps.amberAngle);
            o.variation=float(kestrel::sample(421+i*12))*12;
            o.other=vector(axes.local(((i?primary:secondary)-center)/r));
            o.otherRadius=float((i?poses.a->solids[0].r:poses.a->solids[1].r)*.873/r);
            o.ambient=.64f+.53f*float(kestrel::sample(8107+i*83));
            o.amount=amount;o.detail=float(blend((.542-proj)/.377));o.average=average;
        }
        const kestrel::Plume plume(poses);
        for(int i=0;i<kestrel::grains;i++){
            auto parcel=plume.parcel(i);
            if(!(parcel.tau>0))continue;
            const XYZ delta=parcel.center-eye;
            const double round=parcel.radius;
            if(average){                                        // no narrower than a pixel can hold, with the same light in all
                parcel.radius=std::hypot(round,1.5*pixel*delta.length());parcel.tau*=round*round/(parcel.radius*parcel.radius);
                if(parcel.tau<1.e-8)continue;
            }
            if(!cover(delta,parcel.radius,kestrel::count+i))continue;
            auto& cloud=mist[i];cloud.eye=vector(delta*(-1./parcel.radius));
            cloud.inv=float(1e6/parcel.radius);cloud.tau=float(parcel.tau)*opacity;
            // Entire projected parcels can lie behind a resolved solid.
            // Pad the nearest distance for single-precision ray arithmetic.
            cloud.front=float((.99999*delta.length()-1.0001*parcel.radius-.01)*1.e-6);
            cloud.sun=float(parcel.shade);cloud.amber=0;
            if(ephemeris::enabled()){
                auto clear=[&](XYZ source,double angle){
                    double amount=1.;
                    for(int j=0;j<2;++j){
                        XYZ delta=(j?secondary:primary)-parcel.center;
                        amount*=1-kestrel::Plume::occluded(delta,source,angle,
                                                           .797*poses.a->solids[j].r,round);
                    }
                    return float(amount);
                };
                cloud.sun=clear(light,lamps.mainAngle);
                cloud.amber=clear(amber,lamps.amberAngle);
            }
        }
        if(binned){sweep(columns);sweep(rows);}
    }
#else
    ;
#endif
    // A render task covers a few scanlines. Reuse projections for subsequent
    // tasks on the same thread, and invalidate them on new ephemerides.
    static Field* get(const Camera& c){
        if(!kestrel::timeline.used)return nullptr;
        XYZ eye=observer(c);
        const double distance=eye.length();
        if(byPixel()?!visible(c,eye,distance):distance>=5.6e6)return nullptr;
        thread_local std::unique_ptr<Field> prev;
        if(!prev)prev=std::make_unique<Field>();
        if(prev->generation!=kestrel::timeline.used||std::memcmp(&prev->camera,&c,offsetof(Camera,count))
           ||prev->camera.preciseTime()!=c.preciseTime()
           ||(spatialEye()&&(prev->camera.nearBody!=c.nearBody||
                             std::memcmp(prev->camera.nearEye,c.nearEye,sizeof c.nearEye)))
           ||(ephemeris::enabled()&&ephemeris::solarFrame(prev->camera).date(c.preciseTime())
                                     !=ephemeris::solarFrame(c).date(c.preciseTime())))
            prev->reset(c,eye,distance,kestrel::timeline.segment(c.preciseTime()));
        return prev->extent.y0<prev->extent.y1?prev.get():nullptr;
    }
    IN_GIANT void draw(int x,int y,V ray,F pixel,V& color,F& depth)const
#ifdef PART_GIANT
    {
        F tau=0,shine=0,warm=0;
        auto draw=[&](int id){
            if(id<kestrel::count)rocks[id].draw(ray,pixel,color,depth);
            else mist[id-kestrel::count].draw(ray,depth,tau,shine,warm);
        };
        if(!columns.empty())visit(x,y,draw);
        else{
            auto& bin=buckets[(y>>4)*pitch+(x>>5)];
            if(bin.empty())return;
            for(int id:bin)draw(id);
        }
        if(!any(tau>0))return;
        // Optically thin, predominantly forward scattering with a broad
        // backscatter lobe. Ratios preserve flux when parcel support grows.
        auto scatter=[&](Vec source){
            F mu=dot(ray,V(source)),g=1.36f-1.2f*mu;
            return lo(2.42f,.39f+.56f/(g*sqrtF(g))+.084f*sat(-mu));
        };
        F t=1/(1+tau*(1+tau*(.5f+.169f*tau)));
        V energy=V(.573f,.611f,.648f)*(keyFlux*scatter(mainStar)*shine)
                +V(.648f,.417f,.264f)*(fillFlux*scatter(amberStar)*warm);
        V light=V(.062f,.081f,.107f)+energy*(1/hi(tau,1.e-13f));
        color=mix(light,color,t);
    }
#else
    ;
#endif
};
}
