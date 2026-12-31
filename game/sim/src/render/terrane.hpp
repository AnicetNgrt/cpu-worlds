#pragma once
// Hypsometry of raised interior platforms. Included inside peri::geo.
// Express trend and tectonic position in planetary, camera-independent
// coordinates. Values are metres above or below the unmodified bed.
namespace terrane {
inline double latitude(double x,double y,double z){
    return y+.074*x-.053*z+.147*x*z+.068*y*(x*x-z*z);
}
inline double smooth01(double x){
    x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);
}
inline double depth(double band,double plate){
    double t=std::abs(band);
    double climate=std::min((t-.191)/.166,(.775-t)/.174);
    return smooth01(climate)*(1800.*smooth01((plate-.046)/.257)-790.);
}
inline double height(double x,double y,double z,double plate){
    return depth(latitude(x*1.e-7,y*1.e-7,z*1.e-7),plate);
}

// Evaluate two nearby smoothstep values as a divided difference. Even
// millimetre steps in a high camera basis retain a height increment.
inline F increment(F a,F dx,F b){
    F l=sat(a),r=sat(b);
    auto clipped=(a<0)|(a>1)|(b<0)|(b>1);
    F span=sel(clipped,r-l,dx);
    return span*(3*(l+r)-2*(l*l+l*r+r*r));
}
struct Rise {
    Vec latitudeGradient;
    float band,plate,cut;
    double init(double x,double y,double z,double position){
        x*=1.e-7;y*=1.e-7;z*=1.e-7;
        double l=latitude(x,y,z);
        band=float(l);plate=float((position-.046)/.257);
        latitudeGradient={float(.074+.147*z+.136*y*x),float(1+.068*(x*x-z*z)),
                          float(-.053+.147*x-.136*y*z)};
        cut=float(std::max(.191-std::abs(l),std::abs(l)-.775)*5.8e6);
        return depth(l,position);
    }
    template<bool shading> inline F change(V up,V p,F drift,V plateGradient,V& normal)const{
        V d=p*1.e-7f;
        F x=up.x+d.x,y=up.y+d.y,z=up.z+d.z;
        F xy=d.x*(x+up.x)-d.z*(z+up.z);
        F dy=dot(d,V(latitudeGradient))+.147f*d.x*d.z+
             .068f*(up.y*(sq(d.x)-sq(d.z))+d.y*xy);
        F start=band,end=start+dy;
        F a0=(absF(start)-.191f)*(1.f/.166f),b0=(.775f-absF(start))*(1.f/.174f);
        F delta=sel(start*end<0,absF(end)-absF(start),band<0?-dy:dy);
        F da=delta*(1.f/.166f),db=-delta*(1.f/.174f);
        F a=a0+da,b=b0+db;
        F q0=lo(a0,b0),q=lo(a,b);
        F dq=sel((a0-b0)*(a-b)<0,q-q0,sel(a<b,da,db));
        F dc=increment(q0,dq,q);
        F dp=drift*float(basinRange/.257),position=plate+dp;
        F dt=increment(plate,dp,position);
        F climate=ease(sat(q));
        F t=sat(plate);
        if constexpr(shading){
            F angle=sat(q);
            F latitudeSlope=sel(end<0,-1.f,1.f)*sel(a<b,1.f/.166f,-1.f/.174f);
            F derivative=6*angle*(1-angle)*latitudeSlope*1.e-7f;
            V climateSlope(.074f+.147f*z+.136f*y*x,1+.068f*(sq(x)-sq(z)),
                           -.053f+.147f*x-.136f*y*z);
            F m=sat(position);
            F pressure=6*m*(1-m)*float(1800.*basinRange/.257);
            normal=normal+climateSlope*(derivative*(1800*ease(m)-790))+
                   plateGradient*(pressure*climate);
        }
        return dc*(1800*ease(t)-790)+1800*dt*climate;
    }
};
}
