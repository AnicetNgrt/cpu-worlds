#pragma once
#include "habitat-worklight.hpp"

namespace peri::yard {
// Two recessed beacons share the feeder clock. Every power value is in
// the local metal light units. The signed aperture is that of the actual
// 11.6 m signal behind the horizontal louvre in Exchange::apron.
struct CargoLight:WorkLight {
    double tail=0;
    Axes accumulator{};
    bool stationLamps=false,carrierLamps=false;
    void transferDeck(const Axes& hub){
        const auto end=hub.shift({192.,0.,-1002.44});
        if(end.base.size()>5500.)return;
        accumulator=end;
        stationLamps=true;
        carrierLamps=present;
        present=true;
    }
    int status[8]{};
    void port(const Axes& ship,double half,const fleet::Track& track,double t){
        WorkLight::port(ship,half,track,t);
        tail=1.44*half+1720.;
        for(int i=0;i<8;i++){
            const auto p=fleet::passage(track,t,i);
            status[i]=p.feed>.995?2:p.position>.94?1:0;
        }
    }
    // Marine-white lamps sit below the transfer beam and outside the
    // two accumulator housings. Compute their angular spread in the
    // receiver frame. Equipment between lamp and receiver blocks light.
    __attribute__((noinline)) V service(V point,Metal& finish,V checked,const paths::Scene* scene)const{
        V out(0);
        auto shines=[&](const Axes& axes,V local,Pt at,Pt facing,V power,float gain,float radius,float reach){
            V delta=V(at.f())-local;
            F square=dot(delta,delta);
            if(!any(square<reach*reach))return;
            F d=sqrtF(hi(.00001f,square));
            V dir=delta*(1/d);
            V ray=V(axes.x.f())*dir.x+V(axes.y.f())*dir.y+V(axes.z.f())*dir.z;
            F energy=mask(smooth(.08f,.78f,-dot(dir,V(facing.f())))*smooth(reach,.83f*reach,d)*
                (gain/(square+radius*radius)),dot(ray,finish.n)>.001f);
            auto lit=energy>.00013f;
            if(!any(lit))return;
            energy=mask(energy,lit);
            if(scene&&scene->ready()){
                Surface visibility(mask(d-.038f,lit));
                scene->trace(visibility,point+checked*.014f,ray);
                energy=mask(energy,visibility.skin<.5f);
            }
            F a=finish.alpha2;
            finish.alpha2=lo(1.f,a+radius*radius/(16.f*square+radius*radius));
            out=out+finish.light(ray)*energy*power;
            finish.alpha2=a;
        };
        V p=accumulator.local(point-V(accumulator.base.f()));
        if(any((absF(p.x)<68)&(absF(p.z)<57)&(p.y<11.69f)))for(double side:{-1.,1.})
            shines(accumulator,p,{side*11.4,11.69,0.},{-.524*side,-.851,0.},
                side<0?V(.52f,.81f,1):V(1,.594f,.326f),172.f,1.56f,56.f);
        if(carrierLamps){
            const auto dock=frame.shift({-637.,-69.,180.});
            V q=dock.local(point-V(dock.base.f()));
            if(any((absF(q.x)<96)&(absF(q.z)<116)&(q.x>-38.69f)))for(double side:{-1.,1.})
                shines(dock,q,{-38.69,11.,side*24.},{.745,-.36,-.562*side},V(.54f,.8f,1),367.f,2.24f,89.f);
        }
        return out;
    }
    __attribute__((noinline)) V deck(V point,Metal& finish,V checked,const paths::Scene* scene)const{
        V result=(!stationLamps||carrierLamps)?WorkLight::deck(point,finish,checked,scene):V(0);
        if(stationLamps)result=result+service(point,finish,checked,scene);
        if(!visiting)return result;
        V p=local(point);
        F u=2263.7f-absF(p.x),v=p.y+1480.f,w=p.z+float(tail);
        auto active=(u>0)&(u<128.f)&(absF(v)<608.f)&(absF(w)<187.f);
        if(!any(active))return result;
        F s=signCopy(1.f,p.x);
        F row=hi(0,lo(3,floorF(v*(1.f/317.f)+2.f)));
        F lane=2.f*row+sel(p.x>0,F(1),F(0));
        V power(0);
        const V tints[]={V(.423f,.733f,1.f),V(1.f,.445f,.102f),V(.107f,1.f,.484f)};
        for(int i=0;i<8;i++)
            power=sel(absF(lane-float(i))<.5f,tints[status[i]],power);
        v=v-317.f*(row-1.5f);
        for(float side:{-58.f,58.f}){
            // A pair of symmetric aperture samples between the slats.
            // Their variance broadens the GGX highlight at short range.
            for(float strip:{-3.35f,3.35f}){
                V delta(s*u,strip-v,side-w);
                F d2=dot(delta,delta);
                if(!any(active&(d2<16384.f)))continue;
                F r=sqrtF(hi(1.e-6f,d2));
                V ray=along(delta*(1/r));
                F gain=mask(248.f*smooth(.06f,.74f,u/r)*smooth(128.f,99.f,r)/(34.f+d2),
                            active&(dot(finish.n,ray)>.001f));
                auto live=gain>.00013f;
                if(!any(live))continue;
                gain=mask(gain,live);
                if(scene&&scene->ready()){
                    Surface clear(mask(r-.046f,live));
                    scene->trace(clear,point+checked*.014f,ray);
                    gain=mask(gain,clear.skin<.5f);
                }
                F original=finish.alpha2;
                finish.alpha2=lo(1.f,original+2.1025f/(d2+2.1025f));
                result=result+finish.light(ray)*power*gain;
                finish.alpha2=original;
            }
        }
        return result;
    }
};
}
