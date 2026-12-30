#pragma once
// Included inside peri::geo after terrain primitives and terrace.hpp.
// The nine cells of a quadratic tensor spline blend with nonnegative
// weights. At the pilot we keep its exact local polynomial to retain
// submillimetre changes across kilometre-scale elevations.
namespace paleo {
inline I fetch(I index,const uint32_t* data){
#ifdef __AVX512F__
    return _mm512_i32gather_epi32(index,data,4);
#else
    return _mm512_i32gather_epi32(reinterpret_cast<const int*>(data),index,4);
#endif
}
inline F channel(I word,int shift){
    return toF(shr(muli(word,int(1u<<(24-shift))),24))*(1.f/255.f);
}
struct Polynomial {
    float a,b,c,d,e,f,g,h;
    static double base(double l,double m,double r){return (l+r)*.125+m*.75;}
    static double slope(double l,double,double r){return (r-l)*.5;}
    static double curve(double l,double m,double r){return (l+r)*.5-m;}
    template<class T>
    double load(const uint32_t* words,unsigned pitch,double x,double y,T read){
        // Translate both quadratic bases to the exact subcell origin.
        auto row=[](double t,double a,double b,double c,double* result){
            double s=slope(a,b,c),q=curve(a,b,c);
            result[0]=base(a,b,c)+t*(s+t*q);
            result[1]=s+(2.*t)*q;
            result[2]=q;
        };
        double v[3][3],u[3][3];
        for(int k=0;k<3;k++){
            const uint32_t* w=words+pitch*k;
            row(x,read(w[0],0,k),read(w[1],1,k),read(w[2],2,k),v[k]);
        }
        for(int k=0;k<3;k++)row(y,v[0][k],v[1][k],v[2][k],u[k]);
        a=float(u[1][0]);b=float(u[2][0]);c=float(u[0][1]);d=float(u[0][2]);
        e=float(u[1][1]);f=float(u[1][2]);g=float(u[2][1]);h=float(u[2][2]);
        return u[0][0];
    }
    template<bool grad> inline F change(F x,F y,F& dx,F& dy)const{
        F p=a+y*(e+y*f),q=b+y*(g+y*h);
        if constexpr(grad){
            dx=p+(2*x)*q;
            dy=c+x*(e+x*g)+(2*y)*(d+x*(f+x*h));
        }
        return x*(p+x*q)+y*(c+y*d);
    }
};
struct Basis {
    F a,b,c;
    explicit Basis(F x):a(sq(.5f-x)*.5f),b(.75f-x*x),c(sq(.5f+x)*.5f){}
    F value(F p,F q,F r)const{return p*a+q*b+r*c;}
    static F deriv(F x,F p,F q,F r){return .5f*(r-p)+x*(p+r-2*q);}
};
struct Pair {F altitude,weight;};
// A damaged patch exposes part of the buried relief. Its indurated
// fraction retains the profile of the unburied rock. The remainder
// has the solver's attenuated relief. Mix before reconstruction so
// the polynomial, its derivatives, and the missing moments agree.
// The top byte is cut slope on Cinder, scarp on Vesper, ice damage on
// Glacia. Coefficients match the server's geodetic contact in paleo.mjs.
struct Unroofing {
    double offset,damage,exposed;
    // The lunar tether lies on the opposite hemisphere from the graded
    // landing strip. Its direction (-12,-13,12) maps to (6/37,31/37).
    // Taper at spline control centres, including the 3x3 support, so
    // contact, derivatives and distant camera packets coincide.
    bool tidal;
    static Unroofing forBody(int body){
        if(body==2)return {.017,.626,1.,true};
        if(body==3)return {0.,.467,1.148,false};
        return {.048,.771,1.074,false};
    }
    double weight(uint32_t word,int i,int j,int n)const{
        double r=.185+1.062*double((word>>16)&255u)/255.;
        double area=offset+damage*double(word>>24)/255.;
        if(tidal){
            double x=i-.5-6.*n/37.,z=j-.5-31.*n/37.;
            double inner=2.25+.009*n,outer=inner+.008*n;
            double q=std::clamp((x*x+z*z-inner*inner)/(outer*outer-inner*inner),0.,1.);
            area*=q*q*(3.-2.*q);
        }
        return r+area*(exposed-r);
    }
    F weight(I word,F coverage=1.f)const{
        F r=.185f+1.062f*channel(word,16);
        F area=(float(offset)+float(damage/255.)*toF(shr(word,24)))*coverage;
        return r+area*(float(exposed)-r);
    }
};
struct Reading {
    Pair base,du,dv;
    template<bool grad> void read(const Archive& table,I first,F x,F y,const Unroofing& rock,F xi,F zi){
        const auto* words=table.geometry;
        Basis a(x),b(y);
        Pair rows[3],delta[3];
        F cx=xi-(.5f+6.f*table.n/37.f),cz=zi-(.5f+31.f*table.n/37.f);
        float inner=2.25f+.009f*table.n,outer=inner+.008f*table.n;
        bool protect=rock.tidal&&any(sq(cx)+sq(cz)<(outer+3.f)*(outer+3.f));
        for(int r=0;r<3;r++){
            I i=fetch(first,words+r*table.stride);
            I j=fetch(first,words+r*table.stride+1);
            I k=fetch(first,words+r*table.stride+2);
            F p=toF(shr(muli(i,65536),16))-32768.f;
            F q=toF(shr(muli(j,65536),16))-32768.f;
            F s=toF(shr(muli(k,65536),16))-32768.f;
            F f,g,h;
            if(protect){
                F zz=sq(cz+float(r));
                auto coverage=[&](F u){return smooth(inner*inner,outer*outer,sq(u)+zz);};
                f=rock.weight(i,coverage(cx));
                g=rock.weight(j,coverage(cx+1.f));
                h=rock.weight(k,coverage(cx+2.f));
            }else{
                f=rock.weight(i);g=rock.weight(j);h=rock.weight(k);
            }
            rows[r]={a.value(p,q,s),a.value(f,g,h)};
            if constexpr(grad)
                delta[r]={Basis::deriv(x,p,q,s),Basis::deriv(x,f,g,h)};
        }
        base={.25f*b.value(rows[0].altitude,rows[1].altitude,rows[2].altitude),
              b.value(rows[0].weight,rows[1].weight,rows[2].weight)};
        if constexpr(grad){
            du={.25f*b.value(delta[0].altitude,delta[1].altitude,delta[2].altitude),
                b.value(delta[0].weight,delta[1].weight,delta[2].weight)};
            dv={.25f*Basis::deriv(y,rows[0].altitude,rows[1].altitude,rows[2].altitude),
                Basis::deriv(y,rows[0].weight,rows[1].weight,rows[2].weight)};
        }
    }
};
struct Front {
    static constexpr double inner=8000.,outer=53600.;
    const Archive* table=nullptr;
    Unroofing rock{};
    Polynomial altitude,roughness;
    int i=0,j=0;
    float x0=0,y0=0,startHeight=0,startRatio=0,amplitude=0,startGain=0;
    Vec du{},dv{},ds{},origin{},reserve{},startSide{};
    float a0=0,c0=0,d0=0;
    float localCut=0,guard=0;double tall=0;
    double init(int id,double x,double y,double z,double ground,const Archive* from=nullptr){
        table=from?from:archive(id);
        if(!table)return ground;
        auto& lot=terrace::sites[id-2];
        double rr=1./(std::abs(x)+std::abs(y)+std::abs(z));
        double fold=std::max(0.,-y);
        double a=x<0?-1:1,b=y<0?-1:1,c=z<0?-1:1;
        double u=(x+a*fold)*rr,v=(z+c*fold)*rr;
        int n=int(table->n);
        double t=(1.+u)*(.5*n),w=(1.+v)*(.5*n);
        i=std::clamp(int(t),0,n-1);j=std::clamp(int(w),0,n-1);
        t-=i+.5;w-=j+.5;
        x0=float(t);y0=float(w);
        double l=.5*n*rr;
        du={float((1.-u*a)*l),float(((y<0?-a:0)-u*b)*l),float(-u*c*l)};
        dv={float(-v*a*l),float(((y<0?-c:0)-v*b)*l),float((1.-v*c)*l)};
        ds={float(a*rr),float(b*rr),float(c*rr)};
        origin={float(x),float(y),float(z)};
        startSide={float(a),float(b),float(c)};a0=float(std::abs(u));c0=float(std::abs(v));d0=float(rr);
        double dx=x-lot.up[0]*lot.radius,dy=y-lot.up[1]*lot.radius,dz=z-lot.up[2]*lot.radius;
        reserve={float(dx),float(dy),float(dz)};
        double dist=std::sqrt(dx*dx+dy*dy+dz*dz);
        guard=float(std::max(0.,dist-outer-32.));
        double fade=std::clamp((dist-inner)/(outer-inner),0.,1.);
        double gain=fade*fade*(3.-2.*fade);
        const uint32_t* words=table->geometry+i+j*table->stride;
        double h=altitude.load(words,table->stride,t,w,[](uint32_t m,int,int){return double(int(m&65535u)-32768)*.25;});
        rock=Unroofing::forBody(id);
        double r=roughness.load(words,table->stride,t,w,[this,n](uint32_t m,int x,int z){return rock.weight(m,i+x,j+z,n);});
        double relief=ground-planets[id][1];
        amplitude=float(relief);
        tall=h;startHeight=float(h);startRatio=float(r);startGain=float(gain);
        // Conservative lower bound on distance to a chart fold or the
        // next polynomial. Filter with the exact geometric offset below.
        double bound=std::min({std::abs(x),std::abs(y),std::abs(z),
            (.5-std::abs(t))/(3.*l),(.5-std::abs(w))/(3.*l)});
        localCut=float(std::max(0.,bound-.25));
        return ground+gain*(h+(r-1.)*relief);
    }
    // Height and roughness against the point under the eye, and their slopes along the two axes of the chart.
    template<bool grad> inline void reach(V p,F& rise,F& ratio,V& ex,V& ez,F& hu,F& hv,F& ru,F& rv)const{
        F linear=1/hi(.01f,1+dot(V(ds),p));
        F u=dot(V(du),p)*linear,v=dot(V(dv),p)*linear;
        rise=altitude.change<grad>(u,v,hu,hv);
        ratio=roughness.change<grad>(u,v,ru,rv);
        if constexpr(grad){
            ex=(V(du)-V(ds)*u)*linear;
            ez=(V(dv)-V(ds)*v)*linear;
        }
        F d2=dot(p,p);
        if(any(d2>localCut*localCut)){
            V world=V(origin)+p;
            V side(startSide);
            auto flipX=world.x*side.x<0,flipZ=world.z*side.z<0;
            auto same=(world.x*side.x>-1.e-14f)&(world.y*side.y>-1.e-14f)&(world.z*side.z>-1.e-14f);
            F rx=x0+u,rz=y0+v;
            auto direct=same&(absF(rx)<.5f)&(absF(rz)<.5f);
            if(!all(direct)){
                F sx=sel(world.x<0,-1.f,1.f),sy=sel(world.y<0,-1.f,1.f),sz=sel(world.z<0,-1.f,1.f);
                F inv=1/hi(1.f,absF(world.x)+absF(world.y)+absF(world.z));
                F neg=hi(0,-world.y);
                F nx=(world.x+sx*neg)*inv,nz=(world.z+sz*neg)*inv;
                float scale=.5f*table->n;
                // Use magnitudes while crossing an octant. Subtract the
                // camera's local origin before floating point projection,
                // then mirror the integer indices on the new chart. This
                // keeps a centimetre move across the date fold continuous.
                F a=rx+.5f,b=rz+.5f;
                if(!all(same)){
                    F dx=p.x*side.x+2*hi(0,-side.x*world.x);
                    F dy=p.y*side.y+2*hi(0,-side.y*world.y);
                    F dz=p.z*side.z+2*hi(0,-side.z*world.z);
                    F amount=dx+dy+dz;
                    F dn=.5f*(dy-p.y);
                    F jacobian=(scale*d0)/hi(.03125f,1+d0*amount);
                    a=sel(same,a,x0+.5f+side.x*((dx+dn)-amount*a0)*jacobian);
                    b=sel(same,b,y0+.5f+side.z*((dz+dn)-amount*c0)*jacobian);
                }
                F x=lo(int(table->n)-1-i,hi(-i,floorF(a)));
                F z=lo(int(table->n)-1-j,hi(-j,floorF(b)));
                F xi=sel(flipX,float(table->n-1-i)-x,x+i),zi=sel(flipZ,float(table->n-1-j)-z,z+j);
                I first=addi(toI(xi),muli(toI(zi),table->stride));
                Reading r;
                F ta=lo(.5f,hi(-.5f,a-x-.5f)),tb=lo(.5f,hi(-.5f,b-z-.5f));
                r.read<grad>(*table,first,sel(flipX,-ta,ta),sel(flipZ,-tb,tb),rock,xi,zi);
                rise=sel(direct,rise,r.base.altitude-startHeight);
                ratio=sel(direct,ratio,r.base.weight-startRatio);
                if constexpr(grad){
                    V signs(sx,sy,sz);
                    V dx=(V(1,sel(world.y<0,-sx,0),0)-signs*nx)*(inv*scale);
                    V dz=(V(0,sel(world.y<0,-sz,0),1)-signs*nz)*(inv*scale);
                    ex=sel(same,ex,dx);ez=sel(same,ez,dz);
                    hu=sel(direct,hu,r.du.altitude);hv=sel(direct,hv,r.dv.altitude);
                    ru=sel(direct,ru,r.du.weight);rv=sel(direct,rv,r.dv.weight);
                }
            }
        }
    }
    template<bool grad> inline void apply(V p,float raw,F& layer,V& g,V& bed,F& variance,F& rough)const{
        if(!table)return;
        F rise,ratio,hu=0,hv=0,ru=0,rv=0;V ex(0),ez(0);
        reach<grad>(p,rise,ratio,ex,ez,hu,hv,ru,rv);
        const F d2=dot(p,p);
        F gain=1.f;V blend(0);
        if(guard==0||any(d2>guard*guard)){
            V d=p+V(reserve);
            F r=sqrtF(dot(d,d));
            F t=sat((r-float(inner))*(1.f/float(outer-inner)));
            gain=t*t*(3-2*t);
            if constexpr(grad)blend=d*((6.f/float(outer-inner))*t*(1-t)/hi(1,r));
        }
        F weight=startRatio+ratio-1;
        F old=layer-raw;
        F magnitude=1+gain*weight;
        F diff=gain*(rise+ratio*amplitude)+(gain-startGain)*(startHeight+(startRatio-1)*amplitude);
        layer=layer+gain*weight*old+diff;
        if constexpr(grad){
            F bedrock=amplitude+old;
            V ground=(ex*(hu+bedrock*ru)+ez*(hv+bedrock*rv))*gain+
                     blend*(startHeight+rise+bedrock*weight);
            g=g*magnitude+ground;
            bed=bed*magnitude+ground;
            variance=variance*sq(magnitude);
            rough=rough*sq(magnitude);
        }
    }
};

// Continuous fields from the thermomechanical solve. Each component
// represents the mean over a mesh cell. Interpolation also transports
// the signs of accumulation, unloading and compressive ridging.
struct Chemistry { F salt,ridge,trough,snow,heat,activity,scour,strain; };
inline Chemistry sample(const Archive& table,V n){
    F inv=1/hi(1.e-6f,absF(n.x)+absF(n.y)+absF(n.z));
    F pad=hi(0,-n.y),u=(n.x+sel(n.x<0,-pad,pad))*inv,v=(n.z+sel(n.z<0,-pad,pad))*inv;
    F x=(1+u)*(.5f*table.m)+.5f,y=(1+v)*(.5f*table.m)+.5f;
    F i=floorF(x),j=floorF(y);
    I first=addi(toI(i),muli(toI(j),table.across));
    F tx=x-i,ty=y-j;
    auto read=[&](const uint32_t* words,F& p,F& q,F& r,F& s){
        I a=fetch(first,words),b=fetch(first,words+1);
        I c=fetch(first,words+table.across),d=fetch(first,words+table.across+1);
        auto band=[&](int bit){
            return mix(mix(channel(a,bit),channel(b,bit),tx),mix(channel(c,bit),channel(d,bit),tx),ty);
        };
        p=band(0);q=band(8);r=band(16);s=band(24);
    };
    Chemistry result;
    read(table.texture,result.salt,result.ridge,result.trough,result.snow);
    read(table.state,result.heat,result.activity,result.scour,result.strain);
    return result;
}
} // namespace paleo
