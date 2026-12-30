#pragma once
#include "metal.hpp"
#include "habitat-material.hpp"

namespace peri::metropolis::skins {
using Selection=decltype(F(0)<F(1));
// Metres in the hit primitive, shared by primary, transmission and bounce
// rays. A single chart axis is enough to reconstruct the frame even when
// the incident ray is exactly normal, and follows a moving cabin or door.
struct Chart {
    V t,b;
    F u,v,hu,hv,dx,dy,pixel;
    template<class Surface>
    Chart(const Surface& s,V ray,F width,F x,F y,F arc,F perimeter){
        auto top=absF(s.normal.y)>.97f,side=absF(s.normal.x)>.64f;
        V normal=unitOrZero(s.n);
        F flip=sel(arc>.5f,F(1.f),sel(top,-signCopy(1.f,s.normal.y),
                          sel(side,-signCopy(1.f,s.normal.x),signCopy(1.f,s.normal.z))));
        // The box chart is already face-forward, whereas a continuous
        // swept shell stores its exterior gradient at both intersections.
        flip=sel((s.exit>.5f)&(s.kind>.5f)&((absF(s.normal.y)<.97f)|(s.kind>2.5f)),-flip,flip);
        t=unitOrZero(cross(s.chartV,normal))*flip;
        b=cross(normal,t)*flip;
        u=x-sel(arc>.5f,perimeter*.5f,F(0));v=y;
        hu=sel(arc>.5f,perimeter*.5f,sel(side,s.extents.z,s.extents.x));
        hv=sel(top,s.extents.z,s.extents.y);
        F w=hi(.00037f,width);
        F slope=1.f/hi(.048f,absF(dot(ray,normal)));
        dx=w*sqrtF(1+sq(dot(ray,t)*slope));
        dy=w*sqrtF(1+sq(dot(ray,b)*slope));
        pixel=hi(dx,dy);
    }
};
// Compact C1 relief with analytic partials. The two axes are nonperiodic
// integer addresses. Heights are centred so a filtered-out band has no
// pigment bias. Units of the derivatives are per generating cell.
struct Height { F h,du,dv; };
inline I address(F i,F j){
    return addi(muli(toI(i),433381701),muli(toI(j),718396007));
}
inline Height strata(F x,F z){
    F i=floorF(x),j=floorF(z);
    F u=x-i,v=z-j,a=ease(u),b=ease(v);
    I cell=address(i,j);
    auto h=[](I q){
        return toF(muli(xori(q,shr(q,15)),0x27d4eb2d))*0x1p-32f;
    };
    F aa=h(cell),ab=h(addi(cell,ivec(718396007)));
    F ba=h(addi(cell,ivec(433381701))),bb=h(addi(cell,ivec(1151777708)));
    F low=mix(aa,ba,a),high=mix(ab,bb,a);
    return {mix(low,high,b),mix(ba-aa,bb-ab,b)*(6*u*(1-u)),(high-low)*(6*v*(1-v))};
}
inline F stamp(F i,F j){return rand(address(i,j));}
inline F resolution(F span){return smooth(.83f,.18f,span);}
// Box-integrated recessed profile. The derivative is the difference of
// the two chamfer coverages, with no sign flip when both share one pixel.
inline F strip(F x,F full,F inv){
    return lo(full*inv,sat(.5f+(.5f*full-absF(x))*inv));
}
struct Joint {
    F bed,slope;
    Joint(F d,F pitch,F gap,F edge,F pixel){
        F inv=1.f/pixel;
        F fine=resolution(pixel/pitch);
        F seat=.5f*(gap+edge);
        F a=strip(d+seat,edge,inv),b=strip(d-seat,edge,inv);
        bed=mix((gap+.5f*edge)/pitch,strip(d,gap,inv)+.25f*(a+b),fine);
        slope=(a-b)*fine;
    }
};
// Small open vesicles in cast aggregate, each with its own falling
// edge and clear centre. Each elliptical pit stays in its support cell.
struct Pits {
    F fraction,du,dv;
    Pits(F x,F y,F pixel){
        F i=floorF(x),j=floorF(y);
        I bits=hash(address(i,j));
        F a=toF(shr(muli(bits,718396007),24))*(1.f/255.f);
        F r=.037f+.179f*a*a;
        F u=x-i-.5f-(toF(shr(bits,24))*(2.f/255.f)-1.f)*(.47f-r);
        F v=y-j-.5f-(toF(shr(muli(bits,135167),24))*(2.f/255.f)-1.f)*(.47f-r);
        F q=sq(u)+1.55f*sq(v);
        F dist=sqrtF(q);
        F w=hi(.033f,pixel);
        F k=sat(.5f+(r-dist)/w);
        F coverage=lo(1.f,2.52f*sq(r/w))*smooth(.384f,.731f,a);
        fraction=k*coverage;
        F grad=coverage*(4*k*(1-k))*(.072f/(.031f+dist));
        du=-u*grad;dv=-1.55f*v*grad;
    }
};
struct Plate {
    F du=0,dv=0,dirt=0,tint=0;
    // Pressure deflection of a lite supported on four edges. Its
    // gradient vanishes at the centre, changing reflection direction
    // by milliradians. Do not bend the ray used to address the room.
    void bow(F x,F y,F w,F h,F batch,F panel,F width,Selection valid){
        F a=2*frac(x)-1,b=2*frac(y)-1;
        F active=mask(resolution(width/hi(.12f,lo(w,h)))*resolution(width*.53f),valid);
        F sag=active*lo(1.7f,lo(w,h))*(.00068f+.00083f*(batch-.5f)+.00031f*(panel-.5f));
        du=du+4*sag*a*(1-sq(b))/hi(.11f,w);
        dv=dv+4*sag*b*(1-sq(a))/hi(.11f,h);
        F edge=lo((1-absF(a))*w,(1-absF(b))*h);
        F seal=smooth(.137f,.034f,edge);
        F low=smooth(.16f,.028f,(1+b)*h);
        dirt=dirt+active*resolution(width*9.f)*(.476f*seal+.41f*low);
        tint=tint+active*(.67f*(batch-.5f)+.33f*(panel-.5f));
    }
};
// Coordinates, slopes and extra subpixel slope variance of the finish.
// Colour parameters use the same square-root encoding as Coatings.
struct Layer {
    F du=0,dv=0,variance=0,water=0,stretch=0,vertical=0;
    V paint;
    F rough,metal;
    Layer(V color,F r,F m):paint(color),rough(r),metal(m){}
    void bend(F x,F y,F amplitude){du=du+x*amplitude;dv=dv+y*amplitude;}
    void unresolved(F amount,F weight){variance=variance+amount*(1-sq(weight));}
    // Laminated furniture. Take a volumetric cut through each board
    // around its pith, then bend the annual layers around branch collars.
    // The thin ends and the broad faces share the very same radius.
    template<class Surface>
    __attribute__((noinline)) void timber(const Surface& s,const Chart& c,F seed,Selection valid){
        auto top=absF(s.normal.y)>.97f,side=absF(s.normal.x)>.64f;
        V p=s.coordinates,q=s.extents;
        auto longX=(q.x>q.y)&(q.x>q.z);
        auto longY=(q.y>q.x)&(q.y>q.z);
        F h=sel(longX,p.x,sel(longY,p.y,p.z));
        // Lay up the boards along their broadest remaining dimension.
        F r=sel(longX,p.z,p.x),z=sel(longY,p.z,p.y);
        F rh=sel(longX,q.z,q.x),zh=sel(longY,q.z,q.y);
        auto swap=rh<zh;
        F crosscut=sel(top,mask(1.f,longY),sel(side,mask(1.f,longX),mask(1.f,(q.z>q.x)&(q.z>q.y))));
        auto upright=sel(top,mask(1.f,(q.z>q.x)&(q.z>q.y)),mask(1.f,longY))>.5f;
        F pitch=hi(.02f,2*hi(rh,zh));
        pitch=pitch/hi(1.f,floorF(pitch/(.149f+.052f*seed)+.5f));
        F across=lo(2*hi(rh,zh)-.00001f,hi(.00001f,sel(swap,z,r)+hi(rh,zh)));
        F board=floorF(across/pitch);
        F radial=(frac(across/pitch)-.5f)*pitch;
        F depth=sel(swap,r,z);
        F dye=stamp(board,seed*4731.f);
        F wx=sel(upright,c.dx,c.dy),wy=sel(upright,c.dy,c.dx);
        F near=resolution(c.pixel*3.51f);
        F branch=floorF(h*.713f+dye);
        F s0=stamp(branch,board+floorF(181.f*seed));
        F xx=(frac(h*.713f+dye)-.5f)*1.4025f+.387f*(s0-.5f);
        F yy=radial-.097f*(frac(s0*27.f)-.5f);
        F collar=sat(1.f-sq(xx*5.6f)-sq(yy*10.4f));
        F knot=sq(collar)*smooth(.21f,.54f,s0);
        auto wave=strata(h*1.83f+dye*23.f,board+.43f);
        auto figure=strata(h*7.93f+2.49f*dye,radial*14.79f+board);
        F curl=.024f*wave.h+.004f*figure.h-.026f*knot;
        F K=radial+.217f*(dye-.5f)+curl;
        F L=depth+.027f+.071f*seed+.039f*wave.h+.043f*knot;
        F radius=sqrtF(.000001f+sq(K)+sq(L));
        F freq=151.f+101.f*dye;
        F step=lo(1.f,absF(K)/radius+.102f+crosscut);
        F age=radius*freq;
        auto season=strata(.417f*age+dye*17.f,board+.139f);
        F phase=age+.732f*season.h+.212f*figure.h;
        F ringWidth=hi(.153f,freq*hi(wx*step,wy*(.093f+.416f*knot)));
        F ring=resolution(ringWidth);
        F late=(strip(frac(phase+.5f)-.5f,.183f,1.f/ringWidth)-.183f)*ring;
        auto fibre=strata((radial+curl)*183.f,9.1f*h+dye*23.f);
        F fine=resolution(hi(wx*183.f,wy*9.1f));
        F streak=fibre.h*fine;
        auto pores=strata((radial+curl)*381.f,47.87f*h);
        F vessel=resolution(hi(wx*381.f,wy*47.87f))*smooth(.117f,.453f,pores.h);
        F dark=smooth(.916f,.982f,knot);
        F joint=mask(1.f,(across>.00002f)&(across<2*hi(rh,zh)-.00002f));
        F split=joint*resolution(wx/pitch)*strip(absF(radial)-.5f*pitch,.0018f,1.f/wx);
        F tone=1.f+near*(.257f*(dye-.5f)+.199f*wave.h-.38f*dark-.094f*knot)
              -.196f*late+.276f*streak-.441f*split-.097f*crosscut
              +.244f*season.h*resolution(.419f*ringWidth)-.194f*vessel;
        paint=sel(valid,paint*V(tone,tone-.096f*late,tone-.143f*late),paint);
        F relief=mask(.046f*fibre.du*fine+.024f*late+.087f*vessel*pores.du,valid);
        bend(sel(upright,relief,F(0)),sel(upright,F(0),relief),F(1));
        rough=sel(valid,.377f+.094f*late+.14f*split+.093f*streak+.091f*crosscut,rough);
        metal=sel(valid,F(.008f),metal);
        stretch=sel(valid,(1-crosscut)*.627f*near,stretch);
        vertical=sel(valid,mask(1.f,upright),vertical);
        unresolved(mask(.00028f,valid),fine);
    }
};
}
