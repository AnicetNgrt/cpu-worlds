#pragma once
#include "../render/spindle-state.hpp"

namespace spindle {
// A load-bearing hypothetical filament composite. All constitutive parameters
// are simulation assumptions. None are claimed for existing terrestrial ropes.
struct String {
    static constexpr double density=1460.,E=914.e9,merit=14.75e6;
    static constexpr double preload=merit*density;
    static constexpr double baseArea=.95;
    static constexpr double cabMass=960000.;
    struct Node {double y,m;Vec p,v;};
    struct Edge {double area,rest,stiffness,force;};
    Node site[count+1]{};
    Edge rope[count]{};
    double t=0;
    uint64_t ticks=0;
    double wind=0;
    static double potential(double r){
        return -muA/r-muB/(D-r)-omega2*.5*(r-centre)*(r-centre);
    }
    static Vec gravity(Vec q){
        Vec fromA={q.x,q.y+sea,q.z},fromB=fromA-Vec{0,D,0};
        auto g=[](Vec r,double mu){
            double s=r.dot(r);
            return r*(-mu/(s*std::sqrt(s)));
        };
        return g(fromA,muA)+g(fromB,muB)+Vec{q.x*omega2,(fromA.y-centre)*omega2,0};
    }
    static Vec inertial(Vec p,Vec v){
        return gravity(p)+Vec{2*omega*v.y,-2*omega*v.x,0};
    }
    String(){
        for(int i=0;i<=count;i++){
            double y=position(i);
            site[i]={y,0,{0,y,0},{}};
        }
        // T' = -rho A g and T/A = sigma. Sample the resulting
        // exponential taper at edge midpoints. Then balance each
        // discrete nodal mass exactly by integrating its body force.
        for(int i=0;i<count;i++){
            const double a=site[i].y,b=site[i+1].y;
            double A=baseArea*std::exp((potential(sea+.5*(a+b))-potential(sea))/merit);
            double m=.5*density*A*(b-a);
            site[i].m+=m;site[i+1].m+=m;
            rope[i].area=A;
        }
        double tension=rope[0].area*preload;
        for(int i=0;i<count;i++){
            auto& e=rope[i];
            if(i)tension-=site[i].m*gravity(site[i].p).y;
            e.force=tension;
            minForce=std::min(minForce,tension);
            maxStress=std::max(maxStress,tension/e.area);
            e.rest=(site[i+1].y-site[i].y)/(1+tension/(e.area*E));
            e.stiffness=e.area*E/e.rest;
        }
    }
    double minForce=1.e30,maxStress=0;
    void advance(bool drive=true){
        constexpr double h=.125;
        Vec f[count+1]{};
        for(int i=1;i<count;i++){
            const auto& q=site[i];
            f[i]=inertial(q.p,q.v)*q.m;
            // Small distributed dampers remove transverse normal-mode
            // energy slowly. Axial damping is handled at each element.
            f[i]=f[i]-q.v*(q.m/18400.);
        }
        for(int i=0;i<count;i++){
            auto& e=rope[i];
            const Vec d=site[i+1].p-site[i].p,dv=site[i+1].v-site[i].v;
            const double length=d.length();
            const Vec u=d*(1./length);
            e.force=e.stiffness*std::max(0.,length-e.rest+.091*dv.dot(u));
            minForce=std::min(minForce,e.force);
            maxStress=std::max(maxStress,e.force/e.area);
            f[i]=f[i]+u*e.force;f[i+1]=f[i+1]-u*e.force;
        }
        if(drive){
            // A load moving in a rotating guideway transfers its weight,
            // acceleration and the transverse Coriolis reaction to the line.
            for(int j=0;j<shuttles;j++){
                const auto cab=schedule(j,t);
                int i=0,k=count;
                while(k-i>1){
                    int m=(k+i)/2;
                    if(cab.s<site[m].y)k=m;else i=m;
                }
                const auto& a=site[i];const auto& b=site[k];
                const double r=std::clamp((cab.s-a.y)/(b.y-a.y),0.,1.);
                const Vec q=a.p*(1-r)+b.p*r;
                const Vec u=(b.p-a.p)*(1/(b.y-a.y));
                const Vec v=a.v*(1-r)+b.v*r+u*cab.v;
                Vec reaction=(inertial(q,v)-u*cab.a)*cabMass;
                f[i]=f[i]+reaction*(1-r);
                f[k]=f[k]+reaction*r;
            }
            // Integrate dynamic pressure over a vertical air column;
            // this forcing is a test wind until live boundary samples arrive.
            const double ramp=std::min(1.,t/320.);
            wind=21.+14*std::sin(.00111*t)+4.2*std::sin(.0327*t+.69);
            for(int i=1;i<=9;i++){
                double z=site[i].y,dz=.5*(site[i+1].y-site[i-1].y);
                Vec v={wind*ramp+18.*ramp*std::sin(.000153*z+.0038*t),0,
                       18*ramp*std::cos(.001*t-.000079*z)};
                v=v-site[i].v;
                f[i]=f[i]+v*(.5*1.225*std::exp(-z/8600.)*v.length()*dz*12.);
            }
        }
        for(int i=1;i<count;i++){
            auto& q=site[i];
            q.v=q.v+f[i]*(h/q.m);
            q.p=q.p+q.v*h;
        }
        t=++ticks*h;
    }
    Snapshot capture(uint32_t seq)const{
        Snapshot raw{magic,seq,1,count+1,t,maxStress*1e-9,0,rope[0].force,rope[count-1].force,wind,{}};
        for(int i=0;i<=count;i++){
            auto& s=site[i];auto& r=rope[std::min(i,count-1)];
            raw.p[i]={float(s.p.x),float(s.p.y-s.y),float(s.p.z),float(s.v.x),float(s.v.y),float(s.v.z),
                      float(r.area),float(r.force/r.area*1e-9)};
            raw.deflection=std::max(raw.deflection,std::hypot(s.p.x,s.p.z));
        }
        return raw;
    }
};
}
