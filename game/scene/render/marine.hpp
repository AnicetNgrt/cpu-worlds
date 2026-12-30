#pragma once
#include "voxel.hpp"
#include <cstring>
namespace peri::met {
// A shared central angle and two projected determinants locate the
// eight atmospheric samples in a ray column on the rotating planet.
struct Column {
    F x0,y0,height,south,axis,crossing,north;
    decltype(F(0)>F(0)) polar;
    struct UV {
        F u,v;
        UV()=default;
        // Even a masked-out ray issues the packet's gathers. Clip after
        // seam wrapping, preserving the last vertex and both polar rows.
        UV(F x,F y):u(sat(x)),v(sat(y)){}
    };
    void prepare(V at,V d,F extent){
        axis=sq(at.x)+sq(at.z);
        height=sqrtF(axis);
        south=at.y;
        crossing=d.x*at.z-d.z*at.x;
        north=d.x*at.x+d.z*at.z;
        x0=angle(at.x,at.z);
        y0=angle(at.y,height);
        polar=(height<2.22f)|(extent>.64f);
    }
    inline UV centre()const{
        return {frac(.5f+x0*.15915494309f),sat(.5f+y0*.31830988618f)};
    }
    inline UV sample(V point,F travel)const{
        // Add the small angular deviation to the central direction. The
        // fifth-order series truncation is below 0.0000004 radians for
        // |tan(delta)| < .16. Use full atan2 near poles and the limb.
        F r=sqrtF(sq(point.x)+sq(point.z));
        auto arc=[](F t){
            F z=sq(t);
            return t*(1-z*(.33333333f-.2f*z));
        };
        F x=x0+arc((travel*crossing)/hi(.01f,axis+travel*north));
        F y=y0+arc((point.y*height-south*r)/hi(.01f,point.y*south+height*r));
        if(any(polar)){
            x=sel(polar,angle(point.x,point.z),x);
            y=sel(polar,angle(point.y,r),y);
        }
        return {frac(.5f+x*.15915494309f),sat(.5f+y*.31830988618f)};
    }
};
// Preblend the fluid states per vertex before spatial interpolation in
// the near field. Cache all 16 source words to handle arbitrary camera
// order, buffer recycling and the active field switching between jobs.
struct Marine {
    F liquid,light,heat,indirect;
    Marine lerp(Marine other,F t)const{
        return {mix(liquid,other.liquid,t),mix(light,other.light,t),
                mix(heat,other.heat,t),mix(indirect,other.indirect,t)};
    }
    template<class T> struct Point{
        T q,l,t,b;
        Point lerp(Point other,T u)const{
            return {q+(other.q-q)*u,l+(other.l-l)*u,t+(other.t-t)*u,b+(other.b-b)*u};
        }
    };
    static Point<float> unpack(uint32_t v){
        return {float(v&255),float((v>>8)&255),float((v>>16)&63)*(.061f/63.f)+
                      float((v>>22)&31)*(.098f*.72f/31.f),float(v>>27)};
    }
    static Point<F> unpack(I v){
        return {toF(v&ivec(255)),toF(shr(v,8)&ivec(255)),
               toF(shr(v,16)&ivec(63))*(.061f/63.f)+toF(shr(v,22)&ivec(31))*(.098f*.72f/31.f),
               toF(shr(v,27))};
    }
    struct Slab{
        Point<float> corners[8];
        float age=-1;
        uint32_t words[16]{};
        inline Marine lookup(F x,F y,F z)const{
            auto node=[&](int i){
                const auto& c=corners[i];
                return Marine{c.q,c.l,c.t,c.b};
            };
            auto line=[&](int i){return node(i).lerp(node(i+1),x);};
            auto face=[&](int i){return line(i).lerp(line(i+2),y);};
            return face(0).lerp(face(4),z);
        }
    };
    // Condensate stores two absolute endpoints in Slab. Keep the
    // Pelagos cell, with one endpoint and a difference, a distinct
    // type so the two cache layouts cannot be read interchangeably.
    struct SeaSlab{
        Point<float> edges[8];
        float age=-1;
        uint32_t words[16]{};
        inline Marine lookup(F x,F y,F z)const{
            auto line=[&](int i){
                const auto& c=edges[i];
                const auto& d=edges[i+1];
                return Marine{F(c.q)+x*d.q,F(c.l)+x*d.l,F(c.t)+x*d.t,F(c.b)+x*d.b};
            };
            auto face=[&](int i){return line(i).lerp(line(i+2),y);};
            return face(0).lerp(face(4),z);
        }
    };
    static inline Marine read(float tau,Column::UV uv,F h,bool local){
        constexpr auto s=atmosphere::sea;
        F x=uv.u*s.w,y=uv.v*(s.h-1);
        if(!local){
            auto a=grid(atmosphere::fields[0],s,tau,x,y,h);
            return {a.liquid,a.light,.098f*(a.heat-.5f)+.061f*(a.tint-.56f),a.indirect};
        }
        const auto& f=atmosphere::fields[0];
        F z=sat((h*1000-s.z0)*(1.f/(s.z1-s.z0)))*(s.d-1);
        F i=lo(floorF(x),s.w-1),j=lo(floorF(y),s.h-2),k=lo(floorF(z),s.d-2);
        I base=addi(addi(toI(i),muli(toI(j),s.stride())),muli(toI(k),s.plane()));
        int row=0;
        std::memcpy(&row,&base,sizeof(int));
        F u=x-i,v=y-j,w=z-k;
        Marine out;
        if(all(absF(toF(base)-float(row))<.5f)){
            thread_local SeaSlab cache[512];
            auto& box=cache[row&511];
            uint32_t words[16];
            auto copy=[&](const uint32_t *source,uint32_t* dst){
                auto pair=[&](int k,int at){std::memcpy(dst+k,source+row+at,2*sizeof(uint32_t));};
                pair(0,0);pair(2,s.stride());pair(4,s.plane());pair(6,s.plane()+s.stride());
            };
            copy(f.current.data(),words);
            if(tau<1.f)copy(f.past.data(),words+8);
            int size=tau<1.f?64:32;
            if(box.age!=tau||std::memcmp(words,box.words,size)){
                std::memcpy(box.words,words,size);box.age=tau;
                for(int l=0;l<8;l++){
                    auto a=unpack(words[l]);
                    if(tau<1.f)a=unpack(words[l+8]).lerp(a,tau);
                    // Preserve the time blend at both vertices. The
                    // rounded spatial difference is constant for this
                    // age and remains valid under the full word check.
                    if(l&1){
                        const auto& b=box.edges[l-1];
                        a={a.q-b.q,a.l-b.l,a.t-b.t,a.b-b.b};
                    }
                    box.edges[l]=a;
                }
            }
            out=box.lookup(u,v,w);
        }else{
            auto node=[&](int offset){
                I index=addi(base,ivec(offset));
                auto q=unpack(word(f.current.data(),index));
                if(tau<1.f)q=unpack(word(f.past.data(),index)).lerp(q,tau);
                return Marine{q.q,q.l,q.t,q.b};
            };
            auto line=[&](int i){return node(i).lerp(node(i+1),u);};
            auto face=[&](int i){return line(i).lerp(line(i+s.stride()),v);};
            out=face(0).lerp(face(s.plane()),w);
        }
        constexpr float inv=1.f/255.f;
        return {sq(out.liquid*inv),out.light*inv,out.heat-(.56f*.061f+.34f*.098f),sq(out.indirect*(1.f/31.f))};
    }
};
}
