#pragma once
#include "parts.hpp"
    // Resolve the stony and partly molten fraction as convex fragments.
    // Motion stretches a fragment along its instantaneous velocity.
    // Preserve the second moment and renormalise the projected coverage.
    void fracture(D center,D speed,D east,D side,D up,double radius,
                  double weight,double phase,double elapsed,D color,D glow,double light){
        double spin=(2.76+8.411*phase)*elapsed+phase*6.28318530718;
        double angle=.381+phase*5.247;
        D x=east*std::cos(angle)+side*std::sin(angle);
        D y=east*(-std::sin(angle))+side*std::cos(angle);
        D b=(x*std::cos(spin)+up*std::sin(spin));
        D a=y;
        double dt=1./48.;
        double support=std::sqrt(radius*radius+(5./12.)*dt*dt*speed.scalar(speed));
        size_t count=parcels.size();
        add(center,speed,1.88*radius,1.88*support,weight,color,glow,light,-4,phase,elapsed);
        if(parcels.size()>count)
            parcels.back().facet={a.single(),b.single(),float(radius)};
    }
    IN_LOFT F breccia(int x,int y,V d,F pixel,V& color,F& depth)const
#ifdef PART_LOFT
    {
        const auto& group=rubble[(y/binHeight)*width+x/binWidth];
        if(group.empty())return 0;
        V front(0),back(0),sun=key();
        F stop=depth*1.e6f;
        F nearest=stop,rear=stop,coverage=0,second=0;
        for(unsigned id:group){
            const auto& p=parcels[id];
            if(x>=p.right||x+int(sizeof(F)/4)<=p.left||y<p.low||y>=p.high)continue;
            if(!any(stop>p.lower))continue;
            V source(p.center),axis(p.axis);
            F along=dot(axis,d);
            V ray=d+axis*(along*p.shift);
            V origin=source+axis*(p.back*p.shift);
            F inverse=1.f/dot(ray,ray);
            F center=dot(origin,ray)*inverse;
            V q=ray*center-origin;
            F gap=dot(q,q);
            F r=p.facet.radius;
            F cone=hi(.00001f,center*pixel);
            auto intersects=(gap<sq(p.radius))&(center> -p.extent)&(center<rear+p.extent);
            if(!any(intersects))continue;
            V a(p.facet.normal),b(p.facet.arm),c=cross(a,b);
            V face(0),gradientA(0),gradientB(0);
            F entry=-2*p.extent,exit=2*p.extent;
            auto cut=[&](V n,float span){
                F cosine=dot(ray,n),offset=dot(q,n);
                F inv=1/signCopy(hi(.000001f,absF(cosine)),cosine);
                F l=(-offset-signCopy(span*r,cosine))*inv;
                F h=(-offset+signCopy(span*r,cosine))*inv;
                face=sel(l>entry,n*(-signCopy(1,cosine)),face);
                gradientA=sel(l>entry,n*inv,gradientA);
                gradientB=sel(h<exit,n*inv,gradientB);
                entry=hi(entry,l);
                exit=lo(exit,h);
            };
            cut(a,.688f+.201f*p.phase);
            cut(b,.713f+.191f*p.phase);
            cut(c,.534f+.371f*p.phase);
            cut(a*.737f+b*.621f+c*.267f,.818f);
            cut(b*.639f-a*.519f+c*.564f,.891f);
            cut(c*.751f+a*.648f-b*.127f,.816f);
            cut(a*.339f+b*.477f-c*.811f,.618f+.336f*p.phase);
            cut(a*.733f-b*.677f-c*.058f,.97f-.321f*p.phase);
            F first=hi(0,center+entry),last=lo(center+exit,stop);
            V deriv=gradientA-gradientB;
            F edgeWidth=cone*sqrtF(hi(.31f,dot(deriv,deriv)));
            F sharp=smooth(-.62f,.62f,(last-first)/edgeWidth);
            F resolve=smooth(.41f,1.971f,r/cone);
            F area=sq(r)+sq(cone*1.21f);
            F point=sq(sat(1-gap/area))*(2.33f*sq(r)/area);
            F transmission=hi(.00001f,1+p.metric*sq(along));
            F alpha=mix(lo(1,point),sharp,resolve);
            alpha=mask(alpha*sat(p.depth*(1+p.shift)/sqrtF(transmission)*sq(p.radius/(1.88f*r))),
                       intersects&(last>0)&(first<rear));
            if(!any(alpha>0))continue;
            // Break the facets into glassy cleavage planes and darker
            // regolith pockets in coordinates attached to each stone.
            F detail=smooth(.489f,.089f,cone/r);
            F vein=0,basalt=0;
            if(any(detail>0)){
                V spot=(q+ray*entry)*(1/r);
                V local=V(dot(a,spot),dot(b,spot),dot(c,spot))*3.103f+V(p.phase*37.65f);
                F nx=noise(local);
                F ny=noise(V(local.y,local.z,local.x)+V(13.247f));
                F nz=noise(V(local.z,local.x,local.y)+V(67.134f));
                F micro=noise(local*3.47f)*smooth(.157f,.073f,cone/r);
                V tilt=(a*(nx+.327f*micro)+b*(ny-.187f*micro)+c*nz)*(.246f*detail);
                V n=norm(face+tilt-face*dot(tilt,face));
                face=sel(detail>0,n,face);
                vein=detail*smooth(.153f,.029f,absF(nz+.126f*micro));
                basalt=detail*(.551f*nx+.29f*micro+.24f*ny);
            }
            F mu=sat(-dot(face,d)),mu0=sat(dot(face,sun));
            F kernel=reflectDisk(.329f+.138f*p.phase,.66f,.224f,.061f,mu,mu0,dot(-d,sun));
            F irradiance=mix(.0736f,kernel,resolve);
            F coneAngle=sat(cone/r);
            F spec=skylight::solar(sun,-d,face,.317f+.261f*p.phase-.192f*vein,.126f*sq(coneAngle),.052f);
            float solar=visibility(id);
            V linear=V(p.flux)*((.034f+solar*irradiance)*hi(.22f,1+basalt+.31f*vein))+V(p.ambient)+V(1)*(spec*(resolve*solar*.37f));
            V object=regolith::response(linear);
            auto active=alpha>0;
            auto head=active&(first<nearest);
            rear=sel(head,nearest,sel(active,first,rear));
            second=sel(head,coverage,sel(active,alpha,second));
            back=sel(head,front,sel(active,object,back));
            nearest=sel(head,first,nearest);
            coverage=sel(head,alpha,coverage);
            front=sel(head,object,front);
        }
        color=mix(mix(color,back,second),front,coverage);
        F last=second*(1-coverage);
        F alpha=coverage+last;
        depth=mix(nearest,rear,last/hi(.00001f,alpha));
        return alpha;
    }
#else
    ;
#endif
