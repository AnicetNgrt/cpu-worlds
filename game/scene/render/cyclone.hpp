#pragma once
#include "climate.hpp"
#include "marine.hpp"
namespace peri {
// Condensation structure on scales below one cell of the moving 3D
// atmosphere. The fluid contributes water mass, solar optical depth,
// indirect light, temperature and aerosol content at every march step.
struct Cyclone {
    F cell,stream,front,cap,convergence,rough,cut,anvil,thunder,mottle;
    V advected;
    void prepare(V point,V offset,F footprint,F range,met::Column::UV uv) {
        V n=norm(point);
        auto mean=geo::climate::interpolate(uv.u,uv.v,n.y);
        convergence=mean.convergence;
        cap=smooth(.952f,.9996f,absF(n.y));
        // A zonal jet and several warm, oceanic pressure lows. Centres
        // are in the rotating planetary frame, selected from persistent
        // condensate above deep basins, independent of observer and sun.
        F t=offset.x;
        V advect(.029f*sine(t*3.1f),.011f*sine(t*1.4f),-.021f*sine(t*2.7f));
        advected=advect;
        V p=norm(n+advect);
        F eddy=noise(p*47.38f+V(-.71f,5.3f,.21f));
        F shatter=noise(p*131.3f+V(eddy,.613f*eddy,-.453f*eddy));
        rough=.71f*eddy+.58f*shatter;
        cut=lo(.012f,.086f*footprint+.00475f);
        V storm=p-V(-.83902f,-.178f,-.51415f);
        // The inflow scours the central eye. Centrifugal spreading at
        // altitude opens its top, with a convective wall on its rim.
        F r2=dot(storm,storm);
        thunder=smooth(.018f,.001f,r2);
        anvil=smooth(.001f,.00029f,r2);
        V field=p+V(.532f,-.79f,.348f)*(.00511f*rough);
        F air=noise(p*9.3f+V(.34f,7.17f,-11.3f));
        F jet=sine(10.3f*p.y+.74f*air)+.386f*sine(24.1f*p.y-.321f*air);
        V w=field+V(p.z,F(0),-p.x)*(.049f*jet);
        F rim=0;
        auto vortex=[&](V axis,float scale,float spin){
            V offset=field-axis;
            F r=dot(offset,offset);
            if(!any(r<scale))return;
            F inside=smooth(1.f,.073f,r/scale);
            F theta=spin*inside/(1+339.f*r);
            F a=sine(theta),b=sine(theta+1.570796327f)-1;
            V curl=cross(axis,field)*a+(field-axis*dot(axis,field))*b;
            w=mix(w,field+curl,inside);
            rim=hi(rim,inside);
        };
        vortex(V(-.83902f,-.178f,-.51415f),.036f,-5.24f);
        vortex(V(-.67821f,.54519f,-.49275f),.089f,2.63f);
        vortex(V(-.72260f,.178f,.66796f),.146f,1.71f);
        vortex(V(-.90187f,-.21698f,.37357f),.064f,-1.27f);
        F scallops=smooth(9.6f,2.6f,range)*smooth(.014f,.004f,footprint)*smooth(.073f,.51f,range);
        mottle=0.f;
        if(any(scallops>0.f)){
            F puffs=noise(p*614.8f+V(shatter*.27f,eddy*.43f,rough));
            F filament=noise(w*173.7f+V(shatter*.329f+puffs*.486f,eddy*.49f,rough+puffs*.392f));
            mottle=(.731f*puffs+.443f*filament)*scallops;
        }
        F a=noise(w*28.7f+V(7.5f,-3.9f,.4f));
        F b=noise(w*71.1f+V(a,.56f*a,-.41f*a));
        F c=noise(p*236.7f+V(.63f*b,-.41f*b,b))*smooth(.043f,.009f,footprint)+.41f*mottle;
        F lacy=1-sat(absF(a+.416f*b+.164f*c)*1.51f);
        stream=.331f*a+.237f*b+.18f*c+.119f*air+.214f*rough;
        F fold=.56f*noise(w*41.51f+V(.43f*air,7.91f,-5.6f))+.44f*b;
        cell=.53f*fold+.44f*c+.53f*rough;
        front=.256f*(convergence-.49f)+.293f*(lacy-.51f)*rim+.026f*rim;
        front=front+thunder*(.029f+.168f*fold+.191f*mottle)+.247f*anvil;
    }
    inline F shape(const met::Marine& gas,F h,V pos,V q) const {
        F eye=0,wall=0;
        if(any(thunder>0.f)){
            V drift=norm(pos+advected*10.f)-V(-.83902f,-.178f,-.51415f);
            F r=len(drift);
            F disturbance=.00067f*noise(q*121.f);
            F x=r+.00063f*rough+disturbance+.00037f*mottle;
            eye=(1-ease(sat(.5f+(x-.00281f-.00412f*sq(h))/cut)))*thunder;
            wall=bell((x-.0092f)/(.00521f+cut))*thunder;
        }
        F ice=smooth(.29f,.81f,h);
        F down=smooth(.31f,.12f,h);
        F anomaly=gas.heat;
        F veil=mix(stream,.35f*stream+.53f*cell,down);
        F mass=mix(gas.liquid,.49f+.156f*cell-.53f*ice,.904f*cap);
        F amount=mass*1.087f-.509f+front+.91f*veil+anomaly;
        F precip=noise(q*25.4f+V(veil,-.371f*cell,.341f*rough));
        amount=amount+.241f*precip;
        return amount+.42f*wall-1.31f*eye;
    }
};
}
