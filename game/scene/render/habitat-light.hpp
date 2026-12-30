#pragma once
#include "habitat-deck.hpp"
namespace peri::colonies {
// Immutable local light-space depth. The atmosphere and direct BRDF still
// use the physical light direction. This caches the static occlusion test.
struct Sun {
    static constexpr int side=2112;
    static constexpr float frequency=1.26f;
    float slopeX,slopeZ;
    std::vector<float> grid;
    Pt light(Pt p)const{
        return {(p.x-p.y*slopeX)*frequency+.5*side,
                (p.z-p.y*slopeZ)*frequency+.5*side,p.y};
    }
    void tri(Pt a,Pt b,Pt c){
        double det=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
        if(std::abs(det)<1.e-7)return;
        int x0=std::max(0,int(std::ceil(std::min({a.x,b.x,c.x}))));
        int y0=std::max(0,int(std::ceil(std::min({a.y,b.y,c.y}))));
        int x1=std::min(side-1,int(std::floor(std::max({a.x,b.x,c.x}))));
        int y1=std::min(side-1,int(std::floor(std::max({a.y,b.y,c.y}))));
        Pt d=b-a,e=c-a;
        for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
            double t1=((x-a.x)*e.y-(y-a.y)*e.x)/det;
            double t2=(d.x*(y-a.y)-d.y*(x-a.x))/det;
            if(t1>=-1.e-8&&t2>=-1.e-8&&t1+t2<=1.00000001){
                auto& slot=grid[y*side+x];
                slot=std::max(slot,float(a.z+d.z*t1+e.z*t2));
            }
        }
    }
    explicit Sun(const Workshop& town):grid(size_t(side)*side,-1.e6f){
        Pt s=local(Pt{-.82,.34,-.085});
        slopeX=float(s.x/s.y);slopeZ=float(s.z/s.y);
        for(auto& q:town.objects){
            if(q.mid.size()>1290||q.half.size()<.35)continue;
            int n=!q.type?4:q.half.x>24?40:14;
            int rows=q.type==2?9:1;
            auto at=[&](int i,int j){
                double a=(i+(q.type==0?.5:0))*6.28318530718/n;
                double b=(double(j)/rows-.5)*3.14159265359;
                double r=q.type==0?1.414213562373095:q.type==1?1.:std::cos(b);
                return light(q.mid+q.v*(q.half.y*std::sin(b))+q.u*(std::sin(a)*r*q.half.x)+q.w*(std::cos(a)*r*q.half.z));
            };
            for(int j=0;j<rows;j++){
                Pt a=at(0,j),b=at(0,j+1);
                for(int i=1;i<=n;i++){
                    Pt c=at(i,j),d=at(i,j+1);
                    tri(a,b,c);tri(c,b,d);
                    if(q.type!=2){tri(b,d,light(q.mid+q.v*q.half.y));tri(a,c,light(q.mid-q.v*q.half.y));}
                    a=c;b=d;
                }
            }
        }
    }
    F visibility(V q,F nl)const{
        F a=(q.x-slopeX*q.y)*frequency+float(side/2);
        F b=(q.z-slopeZ*q.y)*frequency+float(side/2);
        auto inside=(a>0)&(a<side-1)&(b>0)&(b<side-1);
        F x=lo(side-2,hi(0,floorF(a))),y=lo(side-2,hi(0,floorF(b)));
        I p=toI(y*side+x);
        auto sample=[&](int k){
            const auto* v=grid.data()+k;
#ifdef __AVX512F__
            return F(_mm512_i32gather_ps(p,v,4));
#else
            return F(_mm512_i32gather_ps(v,p,4));
#endif
        };
        F edge=q.y+.7f+.93f*(1-nl);
        auto test=[&](int j){return sat((edge-sample(j))*1.74f);};
        F visible=mix(mix(test(0),test(1),a-x),mix(test(side),test(side+1),a-x),b-y);
        return sel(inside,visible,F(1));
    }
};
struct Town:Workshop {
    std::unique_ptr<Sun> light;
    Town(){
        fixed();
        light=std::make_unique<Sun>(*this);
    }
    static const Town& get(){static const Town model;return model;}
};
inline V illuminate(const Surface& s,V p,V d,F footprint,const Deck& tile){
    V n=unitOrZero(s.n),sun=local(key()),amber=local(sunlight());
    F tilt=sat(dot(n,sun)),view=sat(-dot(d,n)),fresnel=pow5(1-view);
    V r=d+n*(2*view);
    F vis=Town::get().light->visibility(p,tilt);
    auto is=[&](int k){return absF(s.skin-float(k+1))<.5f;};
    V base(.82f,.842f,.815f);
    F metal=.21f,rough=.314f;
    auto paint=[&](int k,V col,float m,float a){
        auto use=is(k);
        base=sel(use,col,base);metal=sel(use,m,metal);rough=sel(use,a,rough);
    };
    paint(h_shell,V(.58f,.67f,.733f),.41f,.319f);
    paint(h_keel,V(.097f,.158f,.21f),.56f,.29f);
    paint(h_steel,V(.28f,.351f,.42f),.72f,.28f);
    paint(h_brass,V(.944f,.538f,.229f),.73f,.24f);
    paint(h_roof,V(.477f,.541f,.558f),.23f,.58f);
    paint(h_red,V(.812f,.176f,.079f),.36f,.25f);
    paint(h_jade,V(.071f,.472f,.417f),.32f,.38f);
    paint(h_saffron,V(.986f,.446f,.088f),.18f,.31f);
    paint(h_fabric,V(.17f,.203f,.312f),.05f,.53f);
    paint(h_rubber,V(.047f,.051f,.071f),.05f,.77f);
    paint(h_white,V(.954f,.99f,1.01f),.16f,.21f);
    paint(h_slate,V(.27f,.345f,.388f),.215f,.58f);
    paint(h_glass,V(.073f,.171f,.238f),.92f,.127f);
    paint(h_facade,V(.096f,.258f,.329f),.78f,.193f);
    paint(h_atrium,V(.096f,.223f,.267f),.67f,.211f);
    paint(h_promenade,V(.498f,.524f,.572f),.27f,.513f);
    paint(h_landing,V(.173f,.257f,.296f),.23f,.597f);
    F fw=hi(.002f,footprint);
    auto line=[&](F value,float w){return sat(.5f+(w-absF(value))/fw);};
    auto family=[&](F a,float m,float width){
        F x=(frac(a*(1.f/m)+.5f)-.5f)*m;
        return mix(line(x,width),2*width/m,smooth(m*.32f,m*.86f,fw));
    };
    V emission(0);
    // Evaluate the cylindrical chart exactly once for the winning ray.
    // The octant reduction has a maximum error under a quarter degree.
    F uv=s.u;
    if(any(s.curve>0)){
        F a=absF(s.u),b=absF(s.v),q=lo(a,b)/hi(.00001f,hi(a,b));
        F phi=q*(.7853981634f+.273f*(1.f-q));
        phi=sel(a>b,1.570796327f-phi,phi);
        phi=sel(s.v<0,3.141592654f-phi,phi);
        uv=sel(s.curve>0,signCopy(phi,s.u)*s.curve,uv);
    }
    auto plated=(s.area>7)&(is(h_porcelain)|is(h_shell)|is(h_slate)|is(h_keel)|
                    is(h_steel)|is(h_brass)|is(h_saffron))&(absF(n.y)<.98f);
    if(any(plated)){
        // Insulated access plates, flush inspection seams, local heat and
        // repair variation. The finish is fixed to each piece, not the eye.
        F row=floorF(s.h/2.95f);
        F u=uv+.31f+frac(row*.5f)*3.1f;
        F seams=hi(family(u,6.2f,.029f),family(s.h,2.95f,.024f));
        F broad=hi(family(u,24.8f,.061f),family(s.h,11.8f,.056f));
        F trim=family(s.h+.057f,2.95f,.019f);
        I seed=addi(muli(toI(row),81173),toI(floorF(u/6.2f)));
        F service=rand(seed);
        F rain=rand(addi(muli(toI(floorF(s.h/11.8f)),57413),toI(floorF(u*1.786f))));
        F paintAge=.142f*(service-.5f)+.041f*(rain-.5f)*(1.f-smooth(.16f,.71f,fw));
        F threshold=line((frac(u/6.2f)-.15f)*6.2f,.347f);
        F vent=threshold*line((frac(s.h/2.95f)-.52f)*2.95f,.46f)*smooth(.82f,.86f,service);
        F hatch=vent*(.47f+.36f*family(s.h,.164f,.042f));
        F wear=paintAge-.34f*seams-.25f*broad+.117f*trim-hatch;
        F shade=sat((2.3f-s.h)*.435f);
        F lower=.11f*shade*sat((14.f-p.y)*.0833f);
        base=base*(1+mask(wear-lower,plated));
        rough=rough+mask(.064f*seams+.085f*(service-.5f),plated);
    }
    if(any(is(h_promenade)|is(h_roof)|is(h_landing))){
        F seam=hi(family(p.x,2.f,.012f),family(p.z,4.f,.012f));
        F broad=hi(family(p.x,14.f,.037f),family(p.z,12.f,.029f));
        F amount=mask(1,is(h_promenade)|is(h_roof)|is(h_landing));
        F minor=rand(addi(muli(toI(floorF(p.x*.5f)),227),toI(floorF(p.z*.25f))));
        base=base*(1+amount*(-.41f*seam-.36f*broad+.087f*(minor-.5f)));
        // Painted exclusion zone, lane centre, flush ground guidance.
        auto freight=(p.x>440)&(p.x<736)&is(h_roof)&(p.z>110)&
                     ((absF(p.y)<.2f)|(absF(p.y-224)<.2f));
        if(any(freight)){
            F du=absF(frac((p.x-428)*.0125f)-.5f)*80.f;
            F dv=sel(p.y>100,p.z-1088,p.z-153);
            F edge=hi(line(du-17.71f,.116f)*line(dv,18.f),
                      line(absF(dv)-11.25f,.096f)*line(du,17.7f));
            F hazard=line(du-12.47f,.284f)*line(dv,13.4f);
            F hatch=family(p.x+p.z,1.43f,.371f);
            F middle=family(p.z,2.4f,.79f)*line(dv,21)*line(du,.074f);
            F target=line(sqrtF(du*du+dv*dv)-9.46f,.128f);
            base=mix(base,V(.064f,.106f,.183f),mask(hazard,freight));
            base=mix(base,V(1,.63f,.083f),mask(hi(edge,hazard*hatch),freight));
            base=mix(base,V(.972f,.945f,.813f),mask(hi(middle,target),freight));
        }
        F lane=line(absF(p.x)-11.1f,.117f);
        lane=hi(lane,line(absF(p.x)-12.1f,.087f)*family(p.z,2.4f,.812f));
        F band=line(absF(p.z-256)-25,.13f);
        F paintLine=mask(hi(band,lane),is(h_promenade));
        base=mix(base,V(.984f,.695f,.203f),paintLine);
        F dx=absF(p.x)-61,dz=p.z-263,radius=sqrtF(dx*dx+dz*dz);
        F landing=hi(line(radius-16,.34f),hi(line(absF(dx)-3,.48f)*line(dz,5.1f),line(dx,3)*line(dz,.57f)));
        base=mix(base,V(.92f,.917f,.791f),mask(landing,is(h_landing)));
        F arc=line(radius-12,.274f)*hi(family(dx,3,.78f),family(dz,3,.78f));
        base=mix(base,V(1,.572f,.088f),mask(arc,is(h_landing)));
    }
    auto apron=is(h_promenade)|is(h_landing)|is(h_roof);
    F moving=1;
    if(any(apron)){
        moving=sel(apron,tile.visibility(p),F(1));
        vis=vis*sel(apron,sat(1.33f*moving-.33f),F(1));
    }
    F glazing=mask(1,is(h_facade)|is(h_atrium));
    F trans=mask(1,is(h_glass));
    if(any(glazing>0)){
        F a=uv;
        F pair=hi(family(s.h,3.6f,.283f),family(a,2.7f,.083f));
        F fins=family(a,10.8f,.149f);
        pair=hi(pair,fins);
        F bright=family(s.h-.36f,3.6f,.068f);
        F local=rand(addi(muli(toI(floorF(s.h/3.6f)),818289),toI(floorF(a/2.7f))));
        F blinds=glazing*(1-pair);
        F shade=frac(s.h/3.6f),top=1.f-smooth(.64f,.89f,shade);
        F office=rand(addi(muli(toI(floorF(s.h/3.6f)),7159),toI(floorF(a/16.2f))));
        base=mix(base,V(.379f,.422f,.479f),pair*glazing);
        base=base*(1+blinds*(.34f*(local-.5f)-.23f*shade));
        V lamps=mix(V(1.05f,.535f,.236f),V(.657f,.933f,1.14f),smooth(.779f,.881f,local));
        F warm=blinds*smooth(.554f,.759f,.62f*office+.38f*local)*(.177f+.56f*top);
        emission=emission+lamps*warm;
        emission=emission+V(.725f,.965f,1.13f)*(glazing*bright*.419f*(.36f+.64f*office));
        trans=trans+blinds;
    }
    F trim=sat(.5f+(.042f-s.bevel)/fw);
    base=base*(1+.125f*trim);
    Metal finish(n,d,base,metal,rough,.003f);
    V radiance=finish.light(sun)*V(1.13f,.978f,.817f)*(.067f+.933f*vis)+
        finish.light(amber)*V(.12f,.079f,.037f)+finish.ambient(V(0,1,0));
    V reflected=mix(V(.671f,.373f,.201f),V(.104f,.234f,.361f),smooth(-.23f,.213f,r.y));
    reflected=reflected+V(.959f,.698f,.43f)*bell(19.f*r.y);
    F facing=.25f+.75f*sat(.5f+.5f*n.y);
    radiance=radiance+base*base*(V(.129f,.078f,.044f)*(.95f-.7f*facing)+
              V(.069f,.103f,.164f)*facing)*(.66f+.34f*vis);
    radiance=radiance+reflected*(.035f*metal+.31f*trans)*(.29f+.71f*fresnel)*(.62f+.38f*vis);
    emission=sel(is(h_amber),V(1.92f,.772f,.218f),emission);
    emission=sel(is(h_signal),V(.128f,1.12f,1.28f),emission);
    // A very thin amber haze of industrial condensate. It attenuates
    // locally lit surfaces over the port's own scale. The full volumetric
    // atmosphere still integrates between this depth and the camera.
    F haze=sat(1.f-1.f/(1.f+s.t*.000132f));
    haze=haze*sat(1.f-absF(p.y-30.f)*.0012f);
    V localLight=displayMetal(radiance)*(.53f+.47f*moving)+emission;
    V aerosol=mix(V(.64f,.565f,.534f),V(.739f,.868f,.985f),sat(.63f+.54f*d.y));
    return mix(localLight,aerosol,haze);
}
}
