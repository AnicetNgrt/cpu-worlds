// Included in peri after the sphere projector and pressure renderer.
// Treat suspended particles in the lower port air as a finite column.
// The position, illumination and water supply use planet coordinates.
#pragma once
#include "parts.hpp"
#include "retirement.hpp"
namespace peri::colonies {
struct PortAir {
    Bounds box{};
    V offset=V(0),scale=V(0),lamp=V(0),sun=V(0),sky=V(0),fill=V(0),companion=V(0);
    F extinction=0;
    bool enabled=false;
    V orient(V d)const{return box.id==0?coastLocal(d):local(d);}
    IN_RAIL void prepare(int id,const Camera& c,int x0,int x1,int y0,int y1)
#ifdef PART_RAIL
    {
        if(retirement::portsClosed())return;
        const bool giant=id==1;
        const Pt reference=giant?Up*(16.+altitude):civic::haven::up*10.00779;
        const Pt center=point(world[id].pos)+reference;
        Camera observerCamera=c;
        if(c.nearBody!=id){
            Pt rel=point(c.pos)-point(world[id].pos);
            observerCamera.nearBody=id;
            observerCamera.nearEye[0]=rel.x;
            observerCamera.nearEye[1]=rel.y;
            observerCamera.nearEye[2]=rel.z;
        }
        Pt eye=observer(observerCamera);
        // The equivalent isotropic variance of an antialiased pixel
        // broadens the spheroid without changing its total optical mass.
        float sigma=float(1.7320508*eye.size()*c.tanHalf/c.h);
        const float rx=giant?6240.f:4510.f,ry=giant?1090.f:750.f,rz=giant?5170.f:3870.f;
        const float a=std::sqrt(rx*rx+sigma*sigma);
        const float b=std::sqrt(ry*ry+sigma*sigma);
        const float e=std::sqrt(rz*rz+sigma*sigma);
        const float volume=(rx*ry*rz)/(a*b*e);
        if(volume<.000002f)return;
        // The extinction is supported by this ellipsoid even beyond
        // the range of a district acceleration structure.
        box=project(c,id,center.f(),(a+3050.f)*1.e-6f);
        if(box.x1<=x0||box.x0>=x1||box.y1<=y0||box.y0>=y1)return;
        const V axis(reference.unit().f());
        V velocity(0);
        F water=.43f;
        // A body-fixed source independent of the range or presence of
        // district geometry. Use the same column at any approach angle.
        radiometry::Context air;
        air.body=id;
        air.eye=V(reference.f());
        air.seconds=c.preciseTime();
        if(giant&&atmosphere::fields[1].valid()){
            auto cell=air.giant(axis,len(air.eye)-16.f);
            water=sat(cell.liquid*3.1f);
        }else if(!giant&&airflow::valid()){
            auto gust=airflow::sample(id,axis,air.seconds);
            V east=norm(V(axis.z,0,-axis.x));
            velocity=orient(east*gust.u+cross(axis,east)*gust.v+axis*gust.w);
            water=sat(gust.q);
        }
        V drift=velocity*(14.f/(1.f+len(velocity)*.008f));
        scale=V(1/a,1/b,1/e);
        offset=(V(eye.f())-V(0,giant?213.f:98.f,0)-drift)*scale;
        extinction=volume*(giant?0.0001425000f:0.0000885000f)*(1.f+.77f*water*water);
        sun=orient(key());
        companion=orient(sunlight());
        if(giant){
            air.floorColor=V(.58f,.377f,.24f);
            auto above=air.radiance(air.eye,axis,axis,.121f);
            auto below=air.radiance(air.eye,-axis,-axis,.121f);
            lamp=above.key;
            fill=above.secondary;
            sky=above.diffuse*.78f+below.diffuse*.23f;
        }else{
            const auto& f=atmosphere::fields[0];
            if(f.valid())air.eclipse.prepare(air.eye,key(),.00779f,10.f,air.seconds,f.preciseFraction(air.seconds));
            auto white=radiometry::sample<0>(axis,F(7790.f),key(),air.seconds,false,&air.eclipse);
            auto amber=radiometry::sample<0>(axis,F(7790.f),sunlight(),air.seconds,true,&air.eclipse);
            lamp=white.direct;
            fill=amber.direct;
            sky=(white.diffuse+amber.diffuse)*.78f+(white.bounce+amber.bounce)*.23f;
        }
        // The beam term is normal irradiance. Divide by four to
        // express the phase-weighted source in Lambertian units.
        F albedo=.844f+.129f*water;
        lamp=lamp*(albedo*.25f);
        fill=fill*(albedo*.25f);
        sky=sky*albedo;
        enabled=true;
    }
#else
    ;
#endif
    inline void transport(int x,int y,V dir,F end,V& color)const{
        if(!enabled||!box.row(y)||!box.packet(x))return;
        V d=orient(dir),ray=d*scale;
        F i=1/sqrtF(dot(ray,ray));
        V direction=ray*i;
        F nearest=-dot(direction,offset);
        V centre=offset+direction*nearest;
        F area=hi(0,1-dot(centre,centre));
        F half=sqrtF(area);
        F first=hi(-half,-nearest),last=lo(half,end*(1.e6f/i)-nearest);
        auto hit=last>first;
        if(!any(hit))return;
        // Integrate (1-r^2)^2 between the first intersection of
        // the ellipsoid and the nearer of its exit or opaque depth.
        auto at=[&](F s){return s*(sq(area)+sq(s)*(-.666666667f*area+.2f*sq(s)));};
        F tau=hi(0,mask((at(last)-at(first))*i*extinction,hit));
        F cover=1-sq(sq(transmit(tau*.25f)));
        // Single scattering from both stars and the diffuse hemisphere.
        // Henyey-Greenstein phase, g=.54, normalized to unit mean.
        auto phase=[&](V axis){
            F den=hi(.21f,1.2916f-1.08f*dot(d,axis));
            return .7084f/(den*sqrtF(den));
        };
        V L=sky+lamp*phase(sun)+fill*phase(companion);
        V haze=sqrt3(mix(color*color,L,cover));
        color=sel(hit,haze,color);
    }
};
}
