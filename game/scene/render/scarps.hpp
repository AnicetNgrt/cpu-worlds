#pragma once
// Inserted inside peri::geo after the common lattice interpolation.
// An inherited lava conduit can lose its roof. A fraction of the crust
// rides up the adjacent slab at a contractional scarp. Material away
// from either structure has the older, more rounded angular relief.
namespace scarp {
// A rubble joint transmits displacement over a finite width. Write the
// six linear tetrahedra as a sum of first, second and third differences
// of the corner samples. A meeting of two coordinate planes contributes
// their minimum. Round just these minima, leaving the stress profile and
// the undisturbed parts of each slab intact.
namespace talus {
// The geological record preserves two old lunar surveys. Carry the
// same footprints through the joint reconstruction, before the next
// impact takes its strike from this level. x,y,z are body coordinates.
template<class T> struct Record {
    T x,y,z,dx=0,dy=0,dz=0;
    template<bool grad> inline void condition(T old,T a,T b,T c,T& q,T& u,T& v,T& w){
        using shelves::pick;
        const auto& g=terrace::sites[0];
        const double r=g.radius/std::sqrt(457.);
        T ax=x-T(g.radius*g.up[0]),ay=y-T(g.radius*g.up[1]),az=z-T(g.radius*g.up[2]);
        T bx=x+T(12*r),by=y+T(13*r),bz=z-T(12*r);
        T ra=ax*ax+ay*ay+az*az,rb=bx*bx+by*by+bz*bz;
        auto first=ra<53600.*53600.;
        auto valid=first|(rb<68000.*68000.);
        if constexpr(std::is_same_v<T,double>){if(!valid)return;}
        else if(!any(valid))return;
        // The two protected neighborhoods do not intersect.
        T d=impactRoot(pick(first,ra,rb));
        T rate=pick(first,T(1./45600.),T(1./32000.));
        T s=impactSat((d-pick(first,T(8000.),T(36000.)))*rate);
        T fade=s*s*(3-2*s);
        if constexpr(grad){
            T layer=pick(valid,(q-old)*(6*s*(1-s))*rate/pick(d>0,d,T(1)),T(0));
            dx=pick(first,ax,bx)*layer;
            dy=pick(first,ay,by)*layer;
            dz=pick(first,az,bz)*layer;
            u=pick(valid,a+(u-a)*fade,u);
            v=pick(valid,b+(v-b)*fade,v);
            w=pick(valid,c+(w-c)*fade,w);
        }
        q=pick(valid,old+(q-old)*fade,q);
    }
};

template<class T> struct Joint {T h,x,y;};
constexpr double band=.03125;
template<bool grad,class T> inline Joint<T> meet(T x,T y){
    using shelves::pick;
    T t=x+y;
    T end=impactSat((t*(2-t))*(.25/band));
    // At a face the radius is at most the distance to the joint.
    // Thus meet(x,0)=0 and meet(x,1)=x, also for the nested meeting.
    T width=(band*end)*(2-end),dist=impactAbs(x-y);
    T s=impactSat(1-dist/pick(width>0,width,T(1)));
    T cut=s*s;
    T m=pick(x>y,y,x)-(width*(1./6.)*cut)*s;
    if constexpr(!grad)return {m,T(0),T(0)};
    T drift=(1-end)*(1-t)*(cut*(.5-s*(1./3.)));
    T w=pick(x>y,.5*cut,1-.5*cut);
    return {m,w-drift,1-w-drift};
}
template<class T> struct Face {T h,d;};
template<bool grad,class T> inline Face<T> edge(T x){
    T sign=impactSign(.5-x);
    T d=shelves::pick(x>.5,1-x,x);
    T s=impactSat(1-d*(1./band));
    T u=x-(sign*d*s)*(s*s);
    if constexpr(!grad)return {u,T(0)};
    return {u,1+s*s*(3-4*s)};
}
template<bool grad,class T> inline void slide(T a,T b,T c,T d,T e,T f,T g,T h,
        T x,T y,T z,T& block,T& tx,T& ty,T& tz){
    using shelves::pick;
    auto active=(impactAbs(x-.5)>.5-band)|(impactAbs(y-.5)>.5-band)|
        (impactAbs(z-.5)>.5-band)|(impactAbs(x-y)<band)|
        (impactAbs(y-z)<band)|(impactAbs(z-x)<band);
    if constexpr(std::is_same_v<T,double>){if(!active)return;}
    else if(!any(active))return;
    auto i=edge<grad>(x),j=edge<grad>(y),k=edge<grad>(z);
    auto ij=meet<grad>(i.h,j.h),ik=meet<grad>(i.h,k.h),jk=meet<grad>(j.h,k.h);
    auto p=meet<grad>(ij.h,k.h);
    T u=b-a,v=c-a,w=e-a;
    T uv=(d-c)-u,uw=(f-e)-u,vw=(g-e)-v,uvw=(h-g)-(f-e)-uv;
    block=pick(active,a+u*i.h+v*j.h+w*k.h+uv*ij.h+uw*ik.h+vw*jk.h+uvw*p.h,block);
    if constexpr(grad){
        T mixed=uv+uvw*p.x;
        tx=pick(active,i.d*(u+mixed*ij.x+uw*ik.x),tx);
        ty=pick(active,j.d*(v+mixed*ij.y+vw*jk.x),ty);
        tz=pick(active,k.d*(w+uw*ik.y+vw*jk.y+uvw*p.y),tz);
    }
}
}

template<bool grad,class T> inline shelves::Shape<T> fault(int kind,T a,T b,T c,T d,T e,T f,T g,T h,
              T x,T y,T z,T value,T ux,T uy,T uz,talus::Record<T>* record=nullptr){
    using shelves::pick;
    auto xy=x>y,xz=x>z,yz=y>z;
    T tx=pick(xy,pick(xz,b-a,f-e),pick(xz,d-c,h-g));
    T ty=pick(xy,pick(yz,d-b,h-f),pick(yz,c-a,g-e));
    T tz=pick(xz,pick(yz,h-d,f-b),pick(yz,g-c,e-a));
    T block=a+x*tx+y*ty+z*tz;
    if(kind==-8){
        T old=block,ox=tx,oy=ty,oz=tz;
        talus::slide<grad>(a,b,c,d,e,f,g,h,x,y,z,block,tx,ty,tz);
        if(record)record->template condition<grad>(old,ox,oy,oz,block,tx,ty,tz);
    }
    T height,dq,ds;
    T sharp=kind==-6?.055:kind==-7?.127:kind==-8?.311:.713;
    T q=value+(block-value)*sharp;
    T r=impactSat(.381+1.784*(block-value)+.173*value);
    T stress=r*r*(3-2*r);
    if(kind==-6){
        // A collapsed conduit with a broken inner bench and shoulders
        // rising more slowly outside the cavity. Strongest where the
        // crystalline basement departs from its eroded shape.
        T u=q+.267,t=impactAbs(u);
        auto wall=ramp(t,.0034,.0211);
        auto bench=ramp(t,.0093,.0159);
        auto roof=ramp(t,.0159,.0387);
        T pit=1-(.607*wall.h+.233*bench.h+.16*roof.h);
        T width=.044+.793*stress;
        height=.986*q-width*pit;
        if constexpr(grad){
            dq=.986+width*impactSign(u)*(.607*wall.g+.233*bench.g+.16*roof.g);
            ds=-.793*pit;
        }
    }else if(kind==-7){
        // Thrust fault. A sharp facing slope falls away into an apron
        // of brecciated footwall. The raised slab tapers to zero height.
        auto face=ramp(q,.324,.399),back=ramp(q,.399,.675);
        T step=face.h-back.h;
        T slip=.029+.467*stress;
        T soft=impactRoot(.0016+q*q);
        height=.749*q-.539*soft+.129+slip*step;
        if constexpr(grad){
            dq=.749-.539*q/soft+slip*(face.g-back.g);
            ds=.467*step;
        }
    }else if(kind==-8){
        // Gravitational spreading on both sides of the head scarp.
        auto edge=ramp(q,.422,.523),toe=ramp(q,.523,.887);
        T apron=edge.h-toe.h;
        T slip=.073+.311*stress;
        T soft=impactRoot(.0016+q*q);
        height=.558-1.527*soft-slip*apron;
        if constexpr(grad){
            dq=-1.527*q/soft-slip*(edge.g-toe.g);
            ds=-.311*apron;
        }
    }else{
        auto broken=ramp(q,-.218,-.141);
        T flank=broken.h-.55;
        T slip=.057+.271*stress;
        T dist=impactRoot(.0025+q*q);
        height=.609*q-.452*dist+.109+slip*flank;
        if constexpr(grad){
            dq=.609-.452*q/dist+slip*broken.g;
            ds=.271*flank;
        }
    }
    if constexpr(!grad)return {height,0.,0.,0.};
    ds=ds*(6*r*(1-r));
    T hard=dq*sharp+ds*1.784;
    if(kind==-8&&record){
        record->dx=record->dx*hard;
        record->dy=record->dy*hard;
        record->dz=record->dz*hard;
    }
    T soft=dq*(1-sharp)+ds*(.173-1.784);
    return {height,hard*tx+soft*ux,hard*ty+soft*uy,hard*tz+soft*uz};
}
}
