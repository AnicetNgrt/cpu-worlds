#pragma once
// Project each participating ellipsoid into the star's tangent plane.
// A median-split hierarchy bounds the illuminated footprint. Seven
// receivers per column integrate the finite star in linear energy.
// The oblate umbrella and the rising plume share the same kernel.
namespace igneous {
struct AshShadow {
    using D=shadeworld::D;
    struct Layer {
        float x,y,z;
        float u,v,scale,stretch,shift,invRadius,depth;
        float width,height,high;
    };
    struct Bounds {
        float x0=1.e30f,y0=1.e30f,x1=-1.e30f,y1=-1.e30f,z1=-1.e30f;
        int first=0,count=0,exit=0;
        void fit(const Layer& s){
            x0=std::min(x0,s.x-s.width);
            y0=std::min(y0,s.y-s.height);
            x1=std::max(x1,s.x+s.width);
            y1=std::max(y1,s.y+s.height);
            z1=std::max(z1,s.z+s.high);
        }
    };
    D sun=shadeworld::solar;
    D horizontal=sun.cross({0,1,0}).unit();
    D vertical=sun.cross(horizontal);
    std::vector<Layer> particles;
    std::vector<Bounds> nodes;
    void add(D p,D axis,double radius,double elongation,double attenuation){
        if(attenuation<=.000043)return;
        double u=axis.scalar(horizontal),v=axis.scalar(vertical),w=axis.scalar(sun);
        double x=p.scalar(horizontal),y=p.scalar(vertical),z=p.scalar(sun);
        double R2=radius*radius;
        double b=R2;
        double k=(elongation*elongation-1)*R2;
        double l=b+k*(u*u+v*v);
        double ratio=R2*elongation/std::sqrt(b*l);
        double basic=1./(elongation*elongation)-1;
        double along=1+basic*w*w;
        double broad=std::max(1.,elongation);
        particles.push_back({
            float(x),float(y),float(z),float(u),float(v),float(1./b),float(-k/l),
            float(basic*w/along),float(std::sqrt(along)/radius),float(attenuation*ratio),
            float(std::sqrt(b+k*u*u)*1.000061+.004),float(std::sqrt(b+k*v*v)*1.000061+.004),
            float(std::sqrt(b)*broad*1.000061+.004)
        });
    }
    void tree(int l,int r){
        Bounds node;
        int id=int(nodes.size());
        for(int i=l;i<r;++i)node.fit(particles[i]);
        node.first=l;node.count=r-l;
        nodes.push_back(node);
        if(node.count>4){
            bool xAxis=node.x1-node.x0>node.y1-node.y0;
            int m=l+node.count/2;
            auto mean=[&](const Layer& a,const Layer& b){
                return xAxis?a.x<b.x:a.y<b.y;
            };
            std::nth_element(particles.begin()+l,particles.begin()+m,particles.begin()+r,mean);
            nodes[id].count=0;
            tree(l,m);tree(m,r);
        }
        nodes[id].exit=int(nodes.size());
    }
    void prepare(){
        nodes.reserve(particles.size());
        if(!particles.empty())tree(0,int(particles.size()));
    }
    template<int count> inline F integrate(V ray,F metres)const{
        if(nodes.empty())return 1.f;
        F x=metres*dot(ray,V(horizontal.single()));
        F y=metres*dot(ray,V(vertical.single()));
        F z=metres*dot(ray,V(sun.single()));
        constexpr float radius=.00585f;
        constexpr float outer=.707106781187f*radius;
        F tau[count];
        for(auto& t:tau)t=0.f;
        int i=0;
        while(i<int(nodes.size())){
            const auto& node=nodes[i];
            F spread=(node.z1-z)*radius;
            auto overlap=(x>node.x0-spread)&(x<node.x1+spread)&(y>node.y0-spread)&(y<node.y1+spread)&(z<node.z1);
            if(!any(overlap)){
                i=node.exit;
                continue;
            }
            ++i;
            for(int j=node.first;j<node.first+node.count;++j){
                const auto& b=particles[j];
                F a=x-b.x,c=y-b.y,h=z-b.z;
                F width=(b.high-h)*radius;
                auto hit=(absF(a)<b.width+width)&(absF(c)<b.height+width)&(h<b.high);
                if(!any(hit))continue;
                // The solar disc's angular second moment is theta^2/4
                // per tangent axis. Integrate transmittance in linear
                // energy. Parallel rays are shifted at each ellipsoid.
                auto sample=[&](F u,F v,F& t){
                    F planar=u*b.u+v*b.v;
                    F radial=(sq(u)+sq(v)+b.stretch*sq(planar))*b.scale;
                    F chord=sqrtF(sat(1.f-radial));
                    F d=(h+b.shift*planar)*b.invRadius;
                    F s=hi(-1,lo(1,d/hi(.000001f,chord)));
                    F fraction=.5f-s*(.9375f+sq(s)*(-.625f+.1875f*sq(s)));
                    t=t+mask(b.depth*sq(sq(chord))*chord*fraction,hit);
                };
                if constexpr(count==1)sample(a,c,tau[0]);
                if constexpr(count==3){
                    F q=h*outer;
                    F p=q*.8660254038f;
                    sample(a-q,c,tau[0]);sample(a+.5f*q,c+p,tau[1]);sample(a+.5f*q,c-p,tau[2]);
                }
                if constexpr(count==4){
                    F q=h*outer;
                    sample(a-q,c,tau[0]);sample(a+q,c,tau[1]);
                    sample(a,c-q,tau[2]);sample(a,c+q,tau[3]);
                }
                if constexpr(count==7){
                    F q=h*(.763762616f*radius);
                    F p=q*.8660254038f;
                    sample(a,c,tau[0]);sample(a-q,c,tau[1]);sample(a+q,c,tau[2]);
                    sample(a+.5f*q,c+p,tau[3]);sample(a+.5f*q,c-p,tau[4]);
                    sample(a-.5f*q,c+p,tau[5]);sample(a-.5f*q,c-p,tau[6]);
                }
            }
        }
        F power=0;
        for(F t:tau)power=power+sq(sq(transmit(t*.25f)));
        return sqrtF(power*(1.f/count));
    }
    inline F project(V ray,F metres)const{return integrate<7>(ray,metres);}
};
}
