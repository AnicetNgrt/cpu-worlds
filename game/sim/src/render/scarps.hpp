#pragma once
// Inserted inside peri::geo after the common lattice interpolation.
// An inherited lava conduit can lose its roof. A fraction of the crust
// rides up the adjacent slab at a contractional scarp. Material away
// from either structure has the older, more rounded angular relief.
namespace scarp {
template<bool grad,class T> inline shelves::Shape<T> fault(int kind,T a,T b,T c,T d,T e,T f,T g,T h,
              T x,T y,T z,T value,T ux,T uy,T uz){
    using shelves::pick;
    auto xy=x>y,xz=x>z,yz=y>z;
    T tx=pick(xy,pick(xz,b-a,f-e),pick(xz,d-c,h-g));
    T ty=pick(xy,pick(yz,d-b,h-f),pick(yz,c-a,g-e));
    T tz=pick(xz,pick(yz,h-d,f-b),pick(yz,g-c,e-a));
    T block=a+x*tx+y*ty+z*tz;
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
    T soft=dq*(1-sharp)+ds*(.173-1.784);
    return {height,hard*tx+soft*ux,hard*ty+soft*uy,hard*tz+soft*uz};
}
}
